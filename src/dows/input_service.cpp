#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* dladdr */
#endif

#include "audio_endpoint.h"
#include "input_internal.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <vector>

#include <ctype.h>
#include <dlfcn.h>
#include <glob.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hid);

extern "C" void dows_thread_init();

namespace dows::input {

namespace {

/* ---- keyboard companion filter ------------------------------------------------------------ */

/* Keyboards often expose a second USB interface which SDL (through udev) reports as a
 * joystick, with vendor specific axes and buttons. Such an interface has no gamepad buttons of
 * its own, so we detect it by looking for a sibling interface of the same USB device that has
 * keyboard keys, using the sysfs capability bitmaps. A device with BTN_GAMEPAD buttons is a real
 * controller and is never filtered, even if its USB device also has a keyboard interface, as
 * with 8BitDo controllers. */
constexpr unsigned SysfsKeyABit = 30;        /* KEY_A */
constexpr unsigned SysfsBtnGamepadBit = 0x130; /* BTN_GAMEPAD */
constexpr unsigned SysfsBtnGamepadLast = 0x13f;

/* Sysfs prints the key bitmap as space separated hex words, most significant word first. */
std::vector<unsigned long long> read_key_caps(const char *caps_path)
{
    std::vector<unsigned long long> words;
    char line[4096], *save = nullptr;
    FILE *f;

    if (!(f = fopen(caps_path, "r"))) return words;
    if (fgets(line, sizeof(line), f))
        for (char *tok = strtok_r(line, " \n", &save); tok; tok = strtok_r(nullptr, " \n", &save))
            words.push_back(strtoull(tok, nullptr, 16));
    fclose(f);
    return words;
}

bool key_bit_set(const std::vector<unsigned long long> &words, unsigned bit)
{
    size_t index = bit / 64;
    if (index >= words.size()) return false;
    return (words[words.size() - 1 - index] >> (bit % 64)) & 1;
}

bool sysfs_key_caps_has_key_a(const char *caps_path)
{
    return key_bit_set(read_key_caps(caps_path), SysfsKeyABit);
}

bool sysfs_key_caps_has_gamepad_button(const char *caps_path)
{
    auto words = read_key_caps(caps_path);
    for (unsigned bit = SysfsBtnGamepadBit; bit <= SysfsBtnGamepadLast; bit++)
        if (key_bit_set(words, bit)) return true;
    return false;
}

bool is_usb_device_dirname(const char *name)
{
    return isdigit((unsigned char)name[0]) && strchr(name, '-') && !strchr(name, ':');
}

bool has_keyboard_companion(const char *evdev_path)
{
    char sys_path[PATH_MAX], usb_dir[PATH_MAX], caps_path[PATH_MAX + 32], pattern[PATH_MAX + 64], *slash;
    bool found = false, ret = false;
    const char *name;
    glob_t globbuf;

    if (!evdev_path || strncmp(evdev_path, "/dev/input/event", 16) != 0 || !(name = strrchr(evdev_path, '/')))
        return false;

    snprintf(sys_path, sizeof(sys_path), "/sys/class/input%s/device", name);
    if (!realpath(sys_path, usb_dir)) return false;

    snprintf(caps_path, sizeof(caps_path), "%s/capabilities/key", usb_dir);
    if (sysfs_key_caps_has_gamepad_button(caps_path)) return false;

    while (!found && (slash = strrchr(usb_dir, '/')) && slash != usb_dir)
    {
        *slash = 0;
        found = is_usb_device_dirname(strrchr(usb_dir, '/') + 1);
    }
    if (!found) return false;

    snprintf(pattern, sizeof(pattern), "%s/*:*/*/input/input*/capabilities/key", usb_dir);
    if (glob(pattern, 0, nullptr, &globbuf) != 0) return false;
    for (size_t i = 0; !ret && i < globbuf.gl_pathc; i++) ret = sysfs_key_caps_has_key_a(globbuf.gl_pathv[i]);
    globfree(&globbuf);
    return ret;
}

void load_gamecontrollerdb()
{
    char path[PATH_MAX];
    Dl_info dl;
    const char *slash;
    int count;

    if (!dladdr((void *)&load_gamecontrollerdb, &dl) || !dl.dli_fname)
    {
        WARN("could not locate libdows.so, gamecontrollerdb.txt not loaded\n");
        return;
    }

    slash = strrchr(dl.dli_fname, '/');
    snprintf(path, sizeof(path), "%.*s/gamecontrollerdb.txt", slash ? (int)(slash - dl.dli_fname) : 1,
             slash ? dl.dli_fname : ".");

    if ((count = SDL_AddGamepadMappingsFromFile(path)) < 0)
        WARN("could not load gamepad database %s: %s\n", debugstr_a(path), SDL_GetError());
    else
        TRACE("loaded %d gamepad mappings from %s\n", count, debugstr_a(path));
}

BOOL CALLBACK request_close(HWND hwnd, LPARAM)
{
    if (IsWindowVisible(hwnd) && IsWindowEnabled(hwnd) && !GetWindow(hwnd, GW_OWNER))
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    return TRUE;
}

void close_windows()
{
    dows_thread_init();
    EnumWindows(request_close, 0);
}

} // namespace

/* ---- Service: lifecycle and service thread ------------------------------------------------- */

Service &Service::instance()
{
    static Service *service = new Service;
    return *service;
}

void Service::spawn()
{
    std::call_once(spawned_, [this] { std::thread([this] { main_loop(); }).detach(); });
}

void Service::start()
{
    spawn();
}

void Service::wait_ready()
{
    if (service_ready_.load(std::memory_order_acquire)) return;
    spawn();
    if (std::this_thread::get_id() == thread_id_.load(std::memory_order_relaxed)) return;
    std::unique_lock<std::mutex> lock(ready_mutex_);
    ready_cv_.wait(lock, [this] { return ready_; });
    service_ready_ = true;
}

void Service::main_loop()
{
    thread_id_.store(std::this_thread::get_id(), std::memory_order_relaxed);

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    bool ok = SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC);
    if (!ok) 
        abort();

    {
        command_event_ = SDL_RegisterEvents(1);
        SDL_SetJoystickEventsEnabled(true);
        SDL_SetGamepadEventsEnabled(true);
        load_gamecontrollerdb();

        int count = 0;
        if (SDL_JoystickID *ids = SDL_GetJoysticks(&count))
        {
            for (int i = 0; i < count; i++) add_device(ids[i], false);
            SDL_free(ids);
        }
    }

    {
        std::lock_guard<std::mutex> lock(ready_mutex_);
        ready_ = true;
    }
    ready_cv_.notify_all();
    if (!ok) return;

    for (;;)
    {
        SDL_Event event;
        if (SDL_WaitEventTimeout(&event, 100) && event.type != command_event_) handle_event(event);
        drain_commands();
    }
}

void Service::drain_commands()
{
    for (;;)
    {
        std::function<void()> fn;
        {
            std::lock_guard<std::mutex> lock(command_mutex_);
            if (commands_.empty()) return;
            fn = std::move(commands_.front());
            commands_.pop_front();
        }
        fn();
    }
}

void Service::handle_event(const SDL_Event &event)
{
    if (event.type == SDL_EVENT_JOYSTICK_ADDED)
        add_device(event.jdevice.which, true);
    else if (event.type == SDL_EVENT_JOYSTICK_REMOVED)
        remove_device(event.jdevice.which);
    else if (event.type == SDL_EVENT_AUDIO_DEVICE_ADDED || event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED)
        audio::refresh_endpoints();
    else if (event.type == SDL_EVENT_QUIT)
        std::thread(close_windows).detach();
    else if ((event.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION && event.type <= SDL_EVENT_JOYSTICK_UPDATE_COMPLETE) ||
             (event.type >= SDL_EVENT_GAMEPAD_AXIS_MOTION && event.type <= SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED))
    {
        /* every joystick and gamepad event starts with the same header + `which` */
        if (auto impl = find(event.jaxis.which))
            impl->signal_events();
    }
}

void Service::notify_hotplug(bool connected, const DeviceInfo &info)
{
    std::lock_guard<std::mutex> lock(hotplug_mutex_);
    for (auto &entry : hotplug_callbacks_) entry.second(connected, info);
}

void Service::add_device(DeviceId id, bool announce)
{
    DeviceInfo info;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (table_.count(id)) return;
    }

    const char *path = SDL_GetJoystickPathForID(id);
    if (has_keyboard_companion(path))
    {
        TRACE("ignoring sdl device %u, its USB device also exposes a keyboard\n", (unsigned)id);
        return;
    }

    info.id = id;
    info.path = path ? path : "";
    info.joystick_type = SDL_GetJoystickTypeForID(id);
    const char *name = nullptr;
    if (SDL_IsGamepad(id) && info.joystick_type != SDL_JOYSTICK_TYPE_WHEEL && info.joystick_type != SDL_JOYSTICK_TYPE_FLIGHT_STICK)
    {
        info.gamepad_type = SDL_GetGamepadTypeForID(id);
        name = SDL_GetGamepadNameForID(id);
        info.counts = Counts{SDL_GAMEPAD_AXIS_COUNT, SDL_GAMEPAD_BUTTON_COUNT, 0};
    }
    if (!name) name = SDL_GetJoystickNameForID(id);
    info.name = name ? name : "Joystick";
    info.vid = SDL_GetJoystickVendorForID(id);
    info.pid = SDL_GetJoystickProductForID(id);
    info.version = SDL_GetJoystickProductVersionForID(id);
    SDL_GUID guid = SDL_GetJoystickGUIDForID(id);
    memcpy(info.guid.data(), guid.data, sizeof(guid.data));
    info.connected = true;

    auto impl = std::make_shared<Device::Impl>(info);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        table_.emplace(id, std::move(impl));
        generation_++;
    }
    TRACE("added device %u %s %04x:%04x\n", (unsigned)id, info.name.c_str(), info.vid, info.pid);
    if (announce) notify_hotplug(true, info);
}

/* service thread */
void Service::remove_device(DeviceId id)
{
    std::shared_ptr<Device::Impl> impl;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = table_.find(id);
        if (it == table_.end()) return;
        impl = it->second;
        impl->mark_disconnected();
        /* a referenced device stays until its last release; SDL keeps the handles valid */
        if (!impl->refs()) table_.erase(it);
        generation_++;
    }
    TRACE("removed device %u\n", (unsigned)id);
    impl->signal_events();
    notify_hotplug(false, impl->info());
}

/* ---- Service: table ------------------------------------------------------------------------ */

std::shared_ptr<Device::Impl> Service::find(DeviceId id)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = table_.find(id);
    return it == table_.end() ? nullptr : it->second;
}

void Service::prune(DeviceId id)
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = table_.find(id);
    if (it != table_.end() && !it->second->connected() && !it->second->refs()) table_.erase(it);
}

void Service::record_counts(const DeviceInfo &device, const Counts &counts)
{
    std::lock_guard<std::mutex> lock(mutex_);
    counts_cache_[device.guid] = counts;
}

bool Service::ref(Device::Impl &impl)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (!impl.connected()) return false;
    impl.add_ref();
    return true;
}

void Service::unref(Device::Impl &impl)
{
    std::lock_guard<std::mutex> lock(mutex_);
    impl.drop_ref();
}

bool Service::connected(const Device::Impl &impl)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return impl.connected();
}

bool Service::referenced(const Device::Impl &impl)
{
    std::lock_guard<std::mutex> lock(mutex_);
    return impl.refs() > 0;
}

DeviceInfo Service::snapshot(const Device::Impl &impl)
{
    DeviceInfo out = impl.info();
    if (!out.counts)
    {
        auto it = counts_cache_.find(out.guid);
        if (it != counts_cache_.end()) out.counts = it->second;
    }
    return out;
}

/* ---- Service: commands --------------------------------------------------------------------- */

void Service::post(std::function<void()> fn)
{
    if (std::this_thread::get_id() == thread_id_.load(std::memory_order_relaxed))
    {
        fn();
        return;
    }
    {
        std::lock_guard<std::mutex> lock(command_mutex_);
        commands_.push_back(std::move(fn));
    }
    SDL_Event event = {};
    event.type = command_event_;
    SDL_PushEvent(&event);
}

void Service::run(std::function<void()> fn)
{
    if (std::this_thread::get_id() == thread_id_.load(std::memory_order_relaxed))
    {
        fn();
        return;
    }

    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    post([&] {
        fn();
        std::lock_guard<std::mutex> lock(m);
        done = true;
        cv.notify_one();
    });
    std::unique_lock<std::mutex> lock(m);
    cv.wait(lock, [&] { return done; });
}

/* ---- Service: public API backing ----------------------------------------------------------- */

uint32_t Service::generation()
{
    wait_ready();
    return generation_.load();
}

std::vector<DeviceInfo> Service::list()
{
    wait_ready();
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<DeviceInfo> out;
    for (auto &entry : table_)
        if (entry.second->connected()) out.push_back(snapshot(*entry.second));
    return out;
}

std::optional<DeviceInfo> Service::info(DeviceId id)
{
    wait_ready();
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = table_.find(id);
    if (it == table_.end()) return std::nullopt;
    return snapshot(*it->second);
}

uint64_t Service::subscribe_hotplug(HotplugCallback callback)
{
    std::lock_guard<std::mutex> lock(hotplug_mutex_);
    uint64_t token = next_hotplug_token_++;
    hotplug_callbacks_.emplace(token, std::move(callback));
    return token;
}

void Service::unsubscribe_hotplug(uint64_t token)
{
    std::lock_guard<std::mutex> lock(hotplug_mutex_);
    hotplug_callbacks_.erase(token);
}

/* ---- public API ---------------------------------------------------------------------------- */

void start()
{
    Service::instance().start();
}

uint32_t generation()
{
    return Service::instance().generation();
}

std::vector<DeviceInfo> list()
{
    return Service::instance().list();
}

std::optional<DeviceInfo> info(DeviceId id)
{
    return Service::instance().info(id);
}

uint64_t subscribe_hotplug(HotplugCallback callback)
{
    return Service::instance().subscribe_hotplug(std::move(callback));
}

void unsubscribe_hotplug(uint64_t token)
{
    Service::instance().unsubscribe_hotplug(token);
}

} // namespace dows::input
