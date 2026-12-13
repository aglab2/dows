#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdarg.h>

#include <algorithm>
#include <atomic>
#include <vector>
#include <mutex>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winuser.h"
#include "xinput.h"

#include "wine/debug.h"

#include "../dows/input.h"

/* Not defined in the headers, used only by XInputGetStateEx */
#define XINPUT_GAMEPAD_GUIDE 0x0400

WINE_DEFAULT_DEBUG_CHANNEL(xinput);

namespace {

using dows::input::Device;
using dows::input::DeviceId;

/* "Continuous" rumble: SDL needs a duration, it is refreshed by the next XInputSetState. */
constexpr auto RumbleDuration = std::chrono::milliseconds(0x7fffffff);

struct Slot
{
    std::mutex mutex;
    DeviceId id = 0;   /* 0 if the slot is empty */
    Device device;     /* activated lazily by the first call that targets the slot */
    bool enabled = true;
    bool vibration_sent = false;
    XINPUT_VIBRATION vibration = {};
    XINPUT_STATE state = {};
    XINPUT_GAMEPAD last_keystroke = {};
};

Slot slots[XUSER_MAX_COUNT];
std::mutex slots_mutex;
std::atomic<uint32_t> seen_generation{0};
std::atomic<bool> first_scan{true};

void refresh_slots()
{
    uint32_t generation = dows::input::generation();
    if (generation == seen_generation.load(std::memory_order_acquire) && !first_scan.load()) return;

    std::lock_guard<std::mutex> lock(slots_mutex);
    generation = dows::input::generation();
    std::vector<dows::input::DeviceInfo> gamepads;
    for (auto &info : dows::input::list())
        if (info.is_gamepad()) gamepads.push_back(std::move(info));

    for (auto &slot : slots)
    {
        std::lock_guard<std::mutex> slot_lock(slot.mutex);
        if (!slot.id) continue;
        auto it = std::find_if(gamepads.begin(), gamepads.end(), [&](auto &info) { return info.id == slot.id; });
        if (it != gamepads.end()) continue;
        TRACE("gamepad %u removed\n", (unsigned)slot.id);
        slot.device = Device();
        slot.id = 0;
    }

    for (auto &info : gamepads)
    {
        bool found = std::any_of(std::begin(slots), std::end(slots), [&](Slot &slot) { return slot.id == info.id; });
        if (found) continue;
        for (auto &slot : slots)
        {
            std::lock_guard<std::mutex> slot_lock(slot.mutex);
            if (slot.id) continue;
            TRACE("gamepad %u '%s' goes to slot %d\n", (unsigned)info.id, info.name.c_str(), (int)(&slot - slots));
            slot.id = info.id;
            slot.enabled = true;
            slot.vibration = {};
            slot.vibration_sent = false;
            slot.state = {};
            slot.last_keystroke = {};
            break;
        }
    }

    first_scan = false;
    seen_generation.store(generation, std::memory_order_release);
}

void release_all_slots_impl()
{
    for (auto &slot : slots)
    {
        std::lock_guard<std::mutex> slot_guard(slot.mutex);
        slot.device = Device();
        slot.id = 0;
        slot.enabled = true;
        slot.vibration = {};
        slot.vibration_sent = false;
        slot.state = {};
        slot.last_keystroke = {};
    }
    seen_generation.store(0, std::memory_order_release);
    first_scan = true;
}

void release_all_slots()
{
    std::lock_guard<std::mutex> lock(slots_mutex);
    release_all_slots_impl();
}

bool slot_lock(DWORD index, std::unique_lock<std::mutex> &lock)
{
    refresh_slots();
    Slot &slot = slots[index];
    lock = std::unique_lock<std::mutex>(slot.mutex);
    if (!slot.id) return false;
    if (!slot.device)
    {
        slot.device = dows::input::Device::acquire(slot.id);
        if (!slot.device) return false;
        slot.vibration_sent = false;
    }
    if (!slot.device.connected()) return false;
    return true;
}

LONG scale_trigger(int value)
{
    return (value * 255 + 16383) / 32767;
}

/* GameCube adapter remapping, XInput only. XInput has no way to show the digital triggers (MISC3/MISC4),
 * so they are moved onto the shoulders, and Right Shoulder (aka Z) is moved to Back. */
bool pad_button(const Device &device, SDL_GamepadButton button)
{
    SDL_Gamepad *gamepad = device.gamepad();
    if (device.is_gamecube())
    {
        switch (button)
        {
        case SDL_GAMEPAD_BUTTON_BACK:
            return SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
            return SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_MISC3);
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
            return SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_MISC4);
        default: break;
        }
    }
    return SDL_GetGamepadButton(gamepad, button);
}

/* Axis in XUSB / GIP convention: the Y axes are inverted, up is positive. */
SHORT pad_axis(const Device &device, SDL_GamepadAxis axis)
{
    SDL_Gamepad *gamepad = device.gamepad();
    if (!gamepad) return 0;
    int value = SDL_GetGamepadAxis(gamepad, axis);
    if (axis == SDL_GAMEPAD_AXIS_LEFTY || axis == SDL_GAMEPAD_AXIS_RIGHTY) value = -value - 1;
    return value;
}

XINPUT_STATE read_state(const Device &device)
{
    XINPUT_STATE state = {};
    XINPUT_GAMEPAD &pad = state.Gamepad;

    static const struct
    {
        SDL_GamepadButton button;
        WORD mask;
    } buttons[] = {
        {SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A},
        {SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B},
        {SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X},
        {SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK},
        {SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB},
        {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT},
        {SDL_GAMEPAD_BUTTON_GUIDE, XINPUT_GAMEPAD_GUIDE},
    };

    SDL_LockJoysticks();
    for (const auto &entry : buttons)
        if (pad_button(device, entry.button)) pad.wButtons |= entry.mask;
    pad.sThumbLX = pad_axis(device, SDL_GAMEPAD_AXIS_LEFTX);
    pad.sThumbLY = pad_axis(device, SDL_GAMEPAD_AXIS_LEFTY);
    pad.sThumbRX = pad_axis(device, SDL_GAMEPAD_AXIS_RIGHTX);
    pad.sThumbRY = pad_axis(device, SDL_GAMEPAD_AXIS_RIGHTY);
    pad.bLeftTrigger = scale_trigger(std::max<int>(0, SDL_GetGamepadAxis(device.gamepad(), SDL_GAMEPAD_AXIS_LEFT_TRIGGER)));
    pad.bRightTrigger = scale_trigger(std::max<int>(0, SDL_GetGamepadAxis(device.gamepad(), SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)));
    SDL_UnlockJoysticks();
    return state;
}

/* Reads the live state and bumps the packet number when it changed. */
void update_state(Slot &slot)
{
    XINPUT_STATE state = read_state(slot.device);
    if (memcmp(&state.Gamepad, &slot.state.Gamepad, sizeof(state.Gamepad)))
    {
        state.dwPacketNumber = slot.state.dwPacketNumber + 1;
        slot.state = state;
    }
}

DWORD apply_vibration(Slot &slot)
{
    if (!slot.enabled) return ERROR_SUCCESS;
    if (!slot.vibration.wLeftMotorSpeed && !slot.vibration.wRightMotorSpeed)
        slot.device.rumble_stop();
    else
        slot.device.rumble(slot.vibration.wLeftMotorSpeed, slot.vibration.wRightMotorSpeed, RumbleDuration);

    slot.vibration_sent = true;
    return ERROR_SUCCESS;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    TRACE("inst %p, reason %lu, reserved %p.\n", inst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(inst);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        release_all_slots_impl();
    }
    return TRUE;
}

extern "C" {

// Custom dows API to allow explicitly teardown XInput to release all the devices.
void WINAPI DECLSPEC_HOTPATCH XInputShutdown()
{
    release_all_slots();
}

void WINAPI DECLSPEC_HOTPATCH XInputEnable(BOOL enable)
{
    TRACE("enable %d.\n", enable);

    for (DWORD index = 0; index < XUSER_MAX_COUNT; index++)
    {
        std::unique_lock<std::mutex> lock;
        if (!slot_lock(index, lock)) continue;
        Slot &slot = slots[index];
        if (enable == slot.enabled) continue;
        if (enable)
        {
            slot.enabled = TRUE;
            apply_vibration(slot);
        }
        else
        {
            slot.device.rumble_stop();
            slot.enabled = FALSE;
        }
    }
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputSetState(DWORD index, XINPUT_VIBRATION *vibration)
{
    TRACE("index %lu, vibration %p.\n", index, vibration);

    if (index >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;
    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;
    Slot &slot = slots[index];

    if (!slot.device.supports_rumble()) return ERROR_SUCCESS;

    bool changed = !slot.vibration_sent || slot.vibration.wLeftMotorSpeed != vibration->wLeftMotorSpeed ||
                   slot.vibration.wRightMotorSpeed != vibration->wRightMotorSpeed;
    slot.vibration = *vibration;
    if (!changed) return ERROR_SUCCESS;
    return apply_vibration(slot);
}

static DWORD xinput_get_state(DWORD index, XINPUT_STATE *state)
{
    if (!state) return ERROR_BAD_ARGUMENTS;
    if (index >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;

    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;
    update_state(slots[index]);
    *state = slots[index].state;
    return ERROR_SUCCESS;
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetState(DWORD index, XINPUT_STATE *state)
{
    DWORD ret;

    TRACE("index %lu, state %p.\n", index, state);

    ret = xinput_get_state(index, state);
    if (ret != ERROR_SUCCESS) return ret;

    /* The main difference between this and the Ex version is the media guide button */
    state->Gamepad.wButtons &= ~XINPUT_GAMEPAD_GUIDE;

    return ERROR_SUCCESS;
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetStateEx(DWORD index, XINPUT_STATE *state)
{
    TRACE("index %lu, state %p.\n", index, state);

    return xinput_get_state(index, state);
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetKeystroke(DWORD index, DWORD reserved, PXINPUT_KEYSTROKE keystroke)
{
    abort();
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetCapabilitiesEx(DWORD unk, DWORD index, DWORD flags, XINPUT_CAPABILITIES_EX *caps)
{
    TRACE("unk %lu, index %lu, flags %#lx, capabilities %p.\n", unk, index, flags, caps);

    if (index >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;

    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;
    Slot &slot = slots[index];

    auto info = dows::input::info(slot.id);
    if (!info) return ERROR_DEVICE_NOT_CONNECTED;

    XINPUT_CAPABILITIES &out = caps->Capabilities;
    memset(&out, 0, sizeof(out));
    out.Type = XINPUT_DEVTYPE_GAMEPAD;
    out.SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
    out.Gamepad.wButtons = 0xffff;
    out.Gamepad.bLeftTrigger = 255;
    out.Gamepad.bRightTrigger = 255;
    out.Gamepad.sThumbLX = (SHORT)0xffc0;
    out.Gamepad.sThumbLY = (SHORT)0xffc0;
    out.Gamepad.sThumbRX = (SHORT)0xffc0;
    out.Gamepad.sThumbRY = (SHORT)0xffc0;
    if (slot.device.supports_rumble())
    {
        out.Flags |= XINPUT_CAPS_FFB_SUPPORTED;
        out.Vibration.wLeftMotorSpeed = 255;
        out.Vibration.wRightMotorSpeed = 255;
    }
    caps->VendorId = info->vid;
    caps->ProductId = info->pid;
    caps->VersionNumber = info->version;
    return ERROR_SUCCESS;
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetCapabilities(DWORD index, DWORD flags, XINPUT_CAPABILITIES *capabilities)
{
    XINPUT_CAPABILITIES_EX caps_ex;
    DWORD ret;

    ret = XInputGetCapabilitiesEx(1, index, flags, &caps_ex);

    if (!ret) *capabilities = caps_ex.Capabilities;

    return ret;
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetDSoundAudioDeviceGuids(DWORD index, GUID *render_guid, GUID *capture_guid)
{
    abort();
}

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetBatteryInformation(DWORD index, BYTE type, XINPUT_BATTERY_INFORMATION *battery)
{
    int percent = -1;

    TRACE("index %lu, type %u, battery %p.\n", index, type, battery);

    if (index >= XUSER_MAX_COUNT || !battery) return ERROR_BAD_ARGUMENTS;
    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;

    battery->BatteryType = BATTERY_TYPE_DISCONNECTED;
    battery->BatteryLevel = BATTERY_LEVEL_EMPTY;
    if (type != BATTERY_DEVTYPE_GAMEPAD) return ERROR_SUCCESS; /* no headset */

    switch (SDL_GetGamepadPowerInfo(slots[index].device.gamepad(), &percent))
    {
    case SDL_POWERSTATE_ON_BATTERY:
        battery->BatteryType = BATTERY_TYPE_UNKNOWN;
        battery->BatteryLevel = percent < 0 ? BATTERY_LEVEL_MEDIUM : percent < 15 ? BATTERY_LEVEL_EMPTY
                              : percent < 40 ? BATTERY_LEVEL_LOW : percent < 75 ? BATTERY_LEVEL_MEDIUM : BATTERY_LEVEL_FULL;
        break;
    case SDL_POWERSTATE_CHARGING:
    case SDL_POWERSTATE_CHARGED:
    case SDL_POWERSTATE_NO_BATTERY:
        battery->BatteryType = BATTERY_TYPE_WIRED;
        battery->BatteryLevel = BATTERY_LEVEL_FULL;
        break;
    default:
        return ERROR_NOT_SUPPORTED;
    }
    return ERROR_SUCCESS;
}

} // extern "C"
