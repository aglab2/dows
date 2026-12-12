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

/* Four slots, lowest free slot at first sight, kept while the device exists. */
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

/* Locks the slot and activates its device. Returns false (unlocked) if there is no usable device. */
bool slot_lock(DWORD index, std::unique_lock<std::mutex> &lock)
{
    refresh_slots();
    Slot &slot = slots[index];
    lock = std::unique_lock<std::mutex>(slot.mutex);
    if (!slot.id) return false;
    if (!slot.device)
    {
        slot.device = dows::input::acquire(slot.id);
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

XINPUT_STATE read_state(const Device &device)
{
    using dows::input::gamepad_axis;
    using dows::input::gamepad_button;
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
        if (gamepad_button(device, entry.button)) pad.wButtons |= entry.mask;
    pad.sThumbLX = gamepad_axis(device, SDL_GAMEPAD_AXIS_LEFTX);
    pad.sThumbLY = gamepad_axis(device, SDL_GAMEPAD_AXIS_LEFTY);
    pad.sThumbRX = gamepad_axis(device, SDL_GAMEPAD_AXIS_RIGHTX);
    pad.sThumbRY = gamepad_axis(device, SDL_GAMEPAD_AXIS_RIGHTY);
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
    if (!slot.vibration.wLeftMotorSpeed && !slot.vibration.wRightMotorSpeed) slot.device.rumble_stop();
    else slot.device.rumble(slot.vibration.wLeftMotorSpeed, slot.vibration.wRightMotorSpeed, RumbleDuration);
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
        dows::input::start(); /* discover the devices in the background */
    }
    return TRUE;
}

extern "C" {

void WINAPI DECLSPEC_HOTPATCH XInputEnable(BOOL enable)
{
    TRACE("enable %d.\n", enable);

    /* Setting to false will stop messages from XInputSetState being sent to the controllers.
     * Setting to true will send the last vibration value (sent to XInputSetState) to the
     * controller and allow messages to be sent */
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

/* Some versions of SteamOverlayRenderer hot-patch XInputGetStateEx() and call
 * XInputGetState() in the hook, so we need a wrapper. */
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

} // extern "C"

namespace {

const int JS_STATE_OFF = 0;
const int JS_STATE_LOW = 1;
const int JS_STATE_HIGH = 2;

int joystick_state(const SHORT value)
{
    if (value > 20000) return JS_STATE_HIGH;
    if (value < -20000) return JS_STATE_LOW;
    return JS_STATE_OFF;
}

WORD js_vk_offs(const int x, const int y)
{
    if (y == JS_STATE_OFF)
    {
        /*if (x == JS_STATE_OFF) shouldn't get here */
        if (x == JS_STATE_LOW) return 3; /* LEFT */
        /*if (x == JS_STATE_HIGH)*/ return 2; /* RIGHT */
    }
    if (y == JS_STATE_HIGH)
    {
        if (x == JS_STATE_OFF) return 0; /* UP */
        if (x == JS_STATE_LOW) return 4; /* UPLEFT */
        /*if (x == JS_STATE_HIGH)*/ return 5; /* UPRIGHT */
    }
    /*if (y == JS_STATE_LOW)*/
    {
        if (x == JS_STATE_OFF) return 1; /* DOWN */
        if (x == JS_STATE_LOW) return 7; /* DOWNLEFT */
        /*if (x == JS_STATE_HIGH)*/ return 6; /* DOWNRIGHT */
    }
}

DWORD check_joystick_keystroke(const DWORD index, XINPUT_KEYSTROKE *keystroke, const SHORT *cur_x, const SHORT *cur_y,
                               SHORT *last_x, SHORT *last_y, const WORD base_vk)
{
    int cur_vk = 0, cur_x_st, cur_y_st;
    int last_vk = 0, last_x_st, last_y_st;

    cur_x_st = joystick_state(*cur_x);
    cur_y_st = joystick_state(*cur_y);
    if (cur_x_st || cur_y_st) cur_vk = base_vk + js_vk_offs(cur_x_st, cur_y_st);

    last_x_st = joystick_state(*last_x);
    last_y_st = joystick_state(*last_y);
    if (last_x_st || last_y_st) last_vk = base_vk + js_vk_offs(last_x_st, last_y_st);

    if (cur_vk != last_vk)
    {
        if (last_vk)
        {
            /* joystick was set, and now different. send a KEYUP event, and set
             * last pos to centered, so the appropriate KEYDOWN event will be
             * sent on the next call. */
            keystroke->VirtualKey = last_vk;
            keystroke->Unicode = 0; /* unused */
            keystroke->Flags = XINPUT_KEYSTROKE_KEYUP;
            keystroke->UserIndex = index;
            keystroke->HidCode = 0;

            *last_x = 0;
            *last_y = 0;

            return ERROR_SUCCESS;
        }

        /* joystick was unset, send KEYDOWN. */
        keystroke->VirtualKey = cur_vk;
        keystroke->Unicode = 0; /* unused */
        keystroke->Flags = XINPUT_KEYSTROKE_KEYDOWN;
        keystroke->UserIndex = index;
        keystroke->HidCode = 0;

        *last_x = *cur_x;
        *last_y = *cur_y;

        return ERROR_SUCCESS;
    }

    *last_x = *cur_x;
    *last_y = *cur_y;

    return ERROR_EMPTY;
}

BOOL trigger_is_on(const BYTE value)
{
    return value > 30;
}

DWORD check_for_keystroke(const DWORD index, XINPUT_KEYSTROKE *keystroke)
{
    const XINPUT_GAMEPAD *cur;
    DWORD ret = ERROR_EMPTY;

    static const struct
    {
        int mask;
        WORD vk;
    } buttons[] = {
        { XINPUT_GAMEPAD_DPAD_UP, VK_PAD_DPAD_UP },
        { XINPUT_GAMEPAD_DPAD_DOWN, VK_PAD_DPAD_DOWN },
        { XINPUT_GAMEPAD_DPAD_LEFT, VK_PAD_DPAD_LEFT },
        { XINPUT_GAMEPAD_DPAD_RIGHT, VK_PAD_DPAD_RIGHT },
        { XINPUT_GAMEPAD_START, VK_PAD_START },
        { XINPUT_GAMEPAD_BACK, VK_PAD_BACK },
        { XINPUT_GAMEPAD_LEFT_THUMB, VK_PAD_LTHUMB_PRESS },
        { XINPUT_GAMEPAD_RIGHT_THUMB, VK_PAD_RTHUMB_PRESS },
        { XINPUT_GAMEPAD_LEFT_SHOULDER, VK_PAD_LSHOULDER },
        { XINPUT_GAMEPAD_RIGHT_SHOULDER, VK_PAD_RSHOULDER },
        { XINPUT_GAMEPAD_A, VK_PAD_A },
        { XINPUT_GAMEPAD_B, VK_PAD_B },
        { XINPUT_GAMEPAD_X, VK_PAD_X },
        { XINPUT_GAMEPAD_Y, VK_PAD_Y },
        /* note: guide button does not send an event */
    };

    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;
    Slot &slot = slots[index];
    update_state(slot);

    cur = &slot.state.Gamepad;

    /*** buttons ***/
    for (const auto &entry : buttons)
    {
        if ((cur->wButtons & entry.mask) ^ (slot.last_keystroke.wButtons & entry.mask))
        {
            keystroke->VirtualKey = entry.vk;
            keystroke->Unicode = 0; /* unused */
            if (cur->wButtons & entry.mask)
            {
                keystroke->Flags = XINPUT_KEYSTROKE_KEYDOWN;
                slot.last_keystroke.wButtons |= entry.mask;
            }
            else
            {
                keystroke->Flags = XINPUT_KEYSTROKE_KEYUP;
                slot.last_keystroke.wButtons &= ~entry.mask;
            }
            keystroke->UserIndex = index;
            keystroke->HidCode = 0;
            return ERROR_SUCCESS;
        }
    }

    /*** triggers ***/
    if (trigger_is_on(cur->bLeftTrigger) ^ trigger_is_on(slot.last_keystroke.bLeftTrigger))
    {
        keystroke->VirtualKey = VK_PAD_LTRIGGER;
        keystroke->Unicode = 0; /* unused */
        keystroke->Flags = trigger_is_on(cur->bLeftTrigger) ? XINPUT_KEYSTROKE_KEYDOWN : XINPUT_KEYSTROKE_KEYUP;
        keystroke->UserIndex = index;
        keystroke->HidCode = 0;
        slot.last_keystroke.bLeftTrigger = cur->bLeftTrigger;
        return ERROR_SUCCESS;
    }

    if (trigger_is_on(cur->bRightTrigger) ^ trigger_is_on(slot.last_keystroke.bRightTrigger))
    {
        keystroke->VirtualKey = VK_PAD_RTRIGGER;
        keystroke->Unicode = 0; /* unused */
        keystroke->Flags = trigger_is_on(cur->bRightTrigger) ? XINPUT_KEYSTROKE_KEYDOWN : XINPUT_KEYSTROKE_KEYUP;
        keystroke->UserIndex = index;
        keystroke->HidCode = 0;
        slot.last_keystroke.bRightTrigger = cur->bRightTrigger;
        return ERROR_SUCCESS;
    }

    /*** joysticks ***/
    ret = check_joystick_keystroke(index, keystroke, &cur->sThumbLX, &cur->sThumbLY, &slot.last_keystroke.sThumbLX,
                                   &slot.last_keystroke.sThumbLY, VK_PAD_LTHUMB_UP);
    if (ret == ERROR_SUCCESS) return ret;

    return check_joystick_keystroke(index, keystroke, &cur->sThumbRX, &cur->sThumbRY, &slot.last_keystroke.sThumbRX,
                                    &slot.last_keystroke.sThumbRY, VK_PAD_RTHUMB_UP);
}

} // namespace

extern "C" {

DWORD WINAPI DECLSPEC_HOTPATCH XInputGetKeystroke(DWORD index, DWORD reserved, PXINPUT_KEYSTROKE keystroke)
{
    TRACE("index %lu, reserved %lu, keystroke %p.\n", index, reserved, keystroke);

    if (index >= XUSER_MAX_COUNT && index != XUSER_INDEX_ANY) return ERROR_BAD_ARGUMENTS;

    if (index == XUSER_INDEX_ANY)
    {
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
            if (check_for_keystroke(i, keystroke) == ERROR_SUCCESS) return ERROR_SUCCESS;
        return ERROR_EMPTY;
    }

    return check_for_keystroke(index, keystroke);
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
    FIXME("index %lu, render_guid %s, capture_guid %s stub!\n", index, debugstr_guid(render_guid),
          debugstr_guid(capture_guid));

    if (index >= XUSER_MAX_COUNT || !render_guid || !capture_guid) return ERROR_BAD_ARGUMENTS;
    std::unique_lock<std::mutex> lock;
    if (!slot_lock(index, lock)) return ERROR_DEVICE_NOT_CONNECTED;

    return ERROR_NOT_SUPPORTED;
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
