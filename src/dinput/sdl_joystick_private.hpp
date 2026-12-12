#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef CINTERFACE
#define CINTERFACE
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windows.h>
#include "dinput.h"
#include "hidusage.h"
#include "wine/debug.h"

extern "C" {
#include "dinput_private.h"
#include "device_private.h"
}

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "../dows/input.h"
#include "sdl_joystick.h"

namespace dinput_sdl {

using DeviceInfo = dows::input::DeviceInfo;
using dows::input::Device;
using dows::input::EffectType;

/* ---- helpers ------------------------------------------------------------------------------- */

inline bool same_guid(const GUID &a, const GUID &b)
{
    return std::memcmp(&a, &b, sizeof(GUID)) == 0;
}

std::wstring to_wide(const std::string &utf8);

template <size_t N>
void copy_wide(WCHAR (&dst)[N], std::wstring_view src)
{
    const size_t length = std::min(src.size(), N - 1);
    std::copy_n(src.data(), length, dst);
    dst[length] = 0;
}

class CritSect
{
public:
    explicit CritSect(CRITICAL_SECTION &cs) : cs_(cs) { EnterCriticalSection(&cs_); }
    ~CritSect() { LeaveCriticalSection(&cs_); }
    CritSect(const CritSect &) = delete;
    CritSect &operator=(const CritSect &) = delete;

private:
    CRITICAL_SECTION &cs_;
};

/* ---- device layout ------------------------------------------------------------------------- */

enum class Kind
{
    joystick,    /* any other raw joystick */
    gamepad,     /* mapped gamepad, visible to xinput as well */
    wheel,
    flight,
    raw_gamepad, /* unmapped joystick that SDL says is a gamepad */
};

/* The objects of a device, in the dinput order: axes, hats, buttons. */
struct Layout
{
    Kind kind = Kind::joystick;
    bool has_counts = false; /* raw joysticks: unknown until the first activation */
    int axes = 0, hats = 0, buttons = 0;
};

/* the absolute axes of a raw joystick, in SDL order */
constexpr std::array<USHORT, 8> absolute_axis_usages =
{
    HID_USAGE_GENERIC_X, HID_USAGE_GENERIC_Y, HID_USAGE_GENERIC_Z, HID_USAGE_GENERIC_RX,
    HID_USAGE_GENERIC_RY, HID_USAGE_GENERIC_RZ, HID_USAGE_GENERIC_SLIDER, HID_USAGE_GENERIC_DIAL,
};

Layout layout_of(const DeviceInfo &info);

/* The state of an active device in the dinput object layout.
 * gamepad: axes X, Y, RX, RY, Z (left trigger), RZ (right trigger), one hat, 14 buttons;
 * joystick: axes, hats and buttons in SDL order. Hats are 0 (centered) or 1..8 clockwise from up. */
struct RawState
{
    std::vector<int> axes, hats;
    std::vector<uint8_t> buttons;
};

/* false if the device is gone */
bool read_raw_state(const Device &device, const Layout &layout, RawState &state);

/* ---- device -------------------------------------------------------------------------------- */

enum class ObjectKind { axis, pov, button };

struct Object
{
    ObjectKind kind;
    USHORT usage;
    LONG logical_min, logical_max;
    USHORT bit_size;
};

struct FfbCaps
{
    bool supported = false;    /* the device has haptic effects (not just rumble) */
    uint32_t type_mask = 0;    /* 1 << EffectType */
    int axes = 0;
};

struct Effect;

struct Joystick : dinput_device
{
    DeviceInfo info;
    Layout layout;
    Device device; /* the active device, only while acquired */

    std::vector<Object> objects;
    unsigned int axis_count = 0, pov_count = 0, button_count = 0;
    RawState raw; /* scratch of read() */

    FfbCaps ffb;
    std::bitset<dows::input::MaxEffects> effect_in_use; /* slot 0 is not an effect */
    std::vector<Effect *> effects;
    bool ffb_paused = false, ffb_actuators_on = false;

    IDirectInputDevice8W *iface() { return &IDirectInputDevice8W_iface; }
    unsigned int ffb_axes() const;
};

Joystick *joystick_from(IDirectInputDevice8W *iface);
bool is_exclusively_acquired(const Joystick &joystick);

/* Calls `callback` on the objects matching the filter, DIENUM_STOP or DIENUM_CONTINUE as it answers. */
HRESULT enum_joystick_objects(IDirectInputDevice8W *iface, const DIPROPHEADER *filter, DWORD flags,
                              enum_object_callback callback, void *data);

/* ---- force feedback (sdl_effect.cpp) ------------------------------------------------------- */

HRESULT get_effect_info(IDirectInputDevice8W *iface, DIEFFECTINFOW *info, const GUID *guid);
HRESULT create_effect(IDirectInputDevice8W *iface, IDirectInputEffect **out);
HRESULT enum_created_effect_objects(IDirectInputDevice8W *iface, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback,
                                    void *context, DWORD flags);

} // namespace dinput_sdl
