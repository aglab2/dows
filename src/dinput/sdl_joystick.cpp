/*
 * DirectInput joystick backend on top of the dows input service (see docs/input-service-spec.md).
 * Replaces the HID based joystick_hid.c: the device layout is derived from SDL's own view of the
 * device (a fixed layout for mapped gamepads, SDL's axis/hat/button counts for raw joysticks).
 *
 * Copyright 2021 Rémi Bernon for CodeWeavers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "sdl_joystick_private.hpp"

#include "initguid.h"
#include "devguid.h"

#include <cmath>
#include <memory>
#include <new>
#include <optional>

WINE_DEFAULT_DEBUG_CHANNEL(dinput);

extern "C" DWORD ntdll_umbstowcs( const char *src, DWORD srclen, WCHAR *dst, DWORD dstlen );

namespace dinput_sdl {

using namespace dows::input;

std::wstring to_wide(const std::string &utf8)
{
    std::wstring wide(utf8.size() + 1, L'\0'); /* a multibyte sequence is never shorter than its characters */
    ntdll_umbstowcs( utf8.c_str(), utf8.size() + 1, wide.data(), wide.size() );
    wide.resize(std::wcslen(wide.c_str()));
    return wide;
}

namespace {

constexpr USHORT gamepad_axis_usages[] =
{
    HID_USAGE_GENERIC_X, HID_USAGE_GENERIC_Y, HID_USAGE_GENERIC_RX,
    HID_USAGE_GENERIC_RY, HID_USAGE_GENERIC_Z, HID_USAGE_GENERIC_RZ,
};
constexpr int gamepad_buttons = 14;

/* ---- device layout ------------------------------------------------------------------------- */

Kind kind_of(const DeviceInfo &info)
{
    if (info.is_gamepad()) return Kind::gamepad;
    switch (info.joystick_type)
    {
    case SDL_JOYSTICK_TYPE_WHEEL: return Kind::wheel;
    case SDL_JOYSTICK_TYPE_FLIGHT_STICK:
    case SDL_JOYSTICK_TYPE_THROTTLE: return Kind::flight;
    case SDL_JOYSTICK_TYPE_GAMEPAD: return Kind::raw_gamepad;
    default: return Kind::joystick;
    }
}

/* SDL hat bits (up 1, right 2, down 4, left 8) to 0 or 1..8 clockwise from up */
int hat_from_xy(int x, int y)
{
    static constexpr int table[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}}; /* [y + 1][x + 1] */
    return table[y + 1][x + 1];
}

int hat_from_sdl(Uint8 value)
{
    return hat_from_xy((value & SDL_HAT_RIGHT ? 1 : 0) - (value & SDL_HAT_LEFT ? 1 : 0),
                       (value & SDL_HAT_DOWN ? 1 : 0) - (value & SDL_HAT_UP ? 1 : 0));
}

struct JoystickLock
{
    JoystickLock() { SDL_LockJoysticks(); }
    ~JoystickLock() { SDL_UnlockJoysticks(); }
    JoystickLock(const JoystickLock &) = delete;
    JoystickLock &operator=(const JoystickLock &) = delete;
};

/* ---- instances ----------------------------------------------------------------------------- */

DWORD device_type_for_version(DWORD type, DWORD version)
{
    if (version >= 0x0800) return type;

    switch (GET_DIDEVICE_TYPE( type ))
    {
    case DI8DEVTYPE_JOYSTICK:
        if (GET_DIDEVICE_SUBTYPE( type ) == DI8DEVTYPEJOYSTICK_LIMITED)
            return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_UNKNOWN << 8) | DIDEVTYPE_HID;
        return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_TRADITIONAL << 8) | DIDEVTYPE_HID;
    case DI8DEVTYPE_GAMEPAD:
        return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_GAMEPAD << 8) | DIDEVTYPE_HID;
    case DI8DEVTYPE_DRIVING:
        return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_WHEEL << 8) | DIDEVTYPE_HID;
    case DI8DEVTYPE_FLIGHT:
        return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_FLIGHTSTICK << 8) | DIDEVTYPE_HID;
    case DI8DEVTYPE_SUPPLEMENTAL:
        return DIDEVTYPE_JOYSTICK | (DIDEVTYPEJOYSTICK_UNKNOWN << 8) | DIDEVTYPE_HID;
    default:
        return DIDEVTYPE_DEVICE | DIDEVTYPE_HID;
    }
}

DWORD device_type_of(const Layout &layout)
{
    switch (layout.kind)
    {
    case Kind::gamepad:
    case Kind::raw_gamepad:
        return DI8DEVTYPE_GAMEPAD |
               ((layout.has_counts && layout.buttons < 6 ? DI8DEVTYPEGAMEPAD_LIMITED : DI8DEVTYPEGAMEPAD_STANDARD) << 8);
    case Kind::wheel:
        return DI8DEVTYPE_DRIVING | (DI8DEVTYPEDRIVING_LIMITED << 8);
    case Kind::flight:
        return DI8DEVTYPE_FLIGHT | (DI8DEVTYPEFLIGHT_STICK << 8);
    case Kind::joystick:
        break;
    }

    if (layout.has_counts && layout.axes < 2) return DI8DEVTYPE_SUPPLEMENTAL | (DI8DEVTYPESUPPLEMENTAL_UNKNOWN << 8);
    if (layout.has_counts && (layout.buttons < 5 || layout.axes < 3 || !layout.hats))
        return DI8DEVTYPE_JOYSTICK | (DI8DEVTYPEJOYSTICK_LIMITED << 8);
    return DI8DEVTYPE_JOYSTICK | (DI8DEVTYPEJOYSTICK_STANDARD << 8);
}

GUID make_instance_guid(const DeviceInfo &info)
{
    uint32_t hash = 2166136261u;
    GUID guid;

    std::memcpy(&guid, info.guid.data(), sizeof(guid));
    for (unsigned char c : info.path) hash = (hash ^ c) * 16777619u;
    guid.Data1 ^= hash;
    return guid;
}

DIDEVICEINSTANCEW make_instance(const DeviceInfo &info)
{
    const Layout layout = layout_of(info);
    const std::wstring name = to_wide(info.name);
    DIDEVICEINSTANCEW instance{};

    instance.dwSize = sizeof(instance);
    instance.guidInstance = make_instance_guid(info);
    instance.guidProduct = dinput_pidvid_guid;
    instance.guidProduct.Data1 = MAKELONG(info.vid, info.pid);
    instance.guidFFDriver = GUID_NULL;
    instance.wUsagePage = HID_USAGE_PAGE_GENERIC;
    instance.wUsage = (layout.kind == Kind::gamepad || layout.kind == Kind::raw_gamepad) ? HID_USAGE_GENERIC_GAMEPAD : HID_USAGE_GENERIC_JOYSTICK;
    copy_wide(instance.tszInstanceName, name);
    copy_wide(instance.tszProductName, name);
    instance.dwDevType = device_type_for_version(device_type_of(layout), 0x0800) | DIDEVTYPE_HID;
    return instance;
}

/* ---- device lookup ------------------------------------------------------------------------- */

struct FoundInstance
{
    DIDEVICEINSTANCEW instance;
    DeviceId sdl_id;
};

std::vector<FoundInstance> enumerate_devices()
{
    std::vector<FoundInstance> devices;

    for (const DeviceInfo &info : dows::input::list())
    {
        const DIDEVICEINSTANCEW instance = make_instance( info );
        BOOL override;

        if (device_instance_is_disabled( instance.tszInstanceName, &override )) continue;
        devices.push_back({instance, info.id});
    }

    return devices;
}

HRESULT find_instance(const GUID &guid, FoundInstance &found)
{
    for (const FoundInstance &device : enumerate_devices())
    {
        if (!same_guid(device.instance.guidProduct, guid) && !same_guid(device.instance.guidInstance, guid)) continue;

        found = device;
        return DI_OK;
    }

    WARN( "guid %s not found\n", debugstr_guid( &guid ) );
    return DIERR_DEVICENOTREG;
}

/* ---- force feedback state ------------------------------------------------------------------ */

FfbCaps query_ffb(const Device &device)
{
    FfbCaps caps;
    if (!device.effects_supported()) return caps;
    caps.supported = true;
    caps.type_mask = device.supported_effect_types();
    caps.axes = device.haptic_axes();
    return caps;
}

void update_ffb_state(Joystick &joystick)
{
    DWORD state = joystick.force_feedback_state & DIGFFS_EMPTY;
    if (joystick.ffb_paused) state |= DIGFFS_PAUSED;
    state |= joystick.ffb_actuators_on ? DIGFFS_ACTUATORSON : DIGFFS_ACTUATORSOFF;
    joystick.force_feedback_state = state;
}

/* ---- objects ------------------------------------------------------------------------------- */

void add_object(Joystick &joystick, ObjectKind kind, USHORT usage, LONG logical_min, LONG logical_max, USHORT bits)
{
    joystick.objects.push_back({kind, usage, logical_min, logical_max, bits});
    switch (kind)
    {
    case ObjectKind::axis: joystick.axis_count++; break;
    case ObjectKind::pov: joystick.pov_count++; break;
    case ObjectKind::button: joystick.button_count++; break;
    }
}

void build_objects(Joystick &joystick)
{
    const Layout &layout = joystick.layout;

    if (layout.kind == Kind::gamepad)
    {
        for (size_t i = 0; i < std::size(gamepad_axis_usages); i++)
            add_object(joystick, ObjectKind::axis, gamepad_axis_usages[i], i >= 4 ? 0 : -32768, 32767, 16);
    }
    else for (int i = 0; i < layout.axes; i++)
        add_object(joystick, ObjectKind::axis, absolute_axis_usages[i], -32768, 32767, 16);

    for (int i = 0; i < layout.hats; i++)
        add_object(joystick, ObjectKind::pov, HID_USAGE_GENERIC_HATSWITCH, 1, 8, 4);
    for (int i = 0; i < layout.buttons; i++)
        add_object(joystick, ObjectKind::button, i + 1, 0, 1, 1);
}

const GUID &object_guid(ObjectKind kind, USHORT usage)
{
    if (kind == ObjectKind::button) return GUID_Button;
    if (kind == ObjectKind::pov) return GUID_POV;
    switch (usage)
    {
    case HID_USAGE_GENERIC_X: return GUID_XAxis;
    case HID_USAGE_GENERIC_Y: return GUID_YAxis;
    case HID_USAGE_GENERIC_Z: return GUID_ZAxis;
    case HID_USAGE_GENERIC_RX: return GUID_RxAxis;
    case HID_USAGE_GENERIC_RY: return GUID_RyAxis;
    case HID_USAGE_GENERIC_RZ: return GUID_RzAxis;
    case HID_USAGE_GENERIC_SLIDER:
    case HID_USAGE_GENERIC_DIAL: return GUID_Slider;
    }
    return GUID_Unknown;
}

const WCHAR *object_name(USHORT usage)
{
    switch (usage)
    {
    case HID_USAGE_GENERIC_HATSWITCH: return L"Hat Switch";
    case HID_USAGE_GENERIC_RX: return L"X Rotation";
    case HID_USAGE_GENERIC_RY: return L"Y Rotation";
    case HID_USAGE_GENERIC_RZ: return L"Z Rotation";
    case HID_USAGE_GENERIC_X: return L"X Axis";
    case HID_USAGE_GENERIC_Y: return L"Y Axis";
    case HID_USAGE_GENERIC_Z: return L"Z Axis";
    case HID_USAGE_GENERIC_SLIDER: return L"Slider";
    case HID_USAGE_GENERIC_DIAL: return L"Dial";
    default: return nullptr;
    }
}

/* the force feedback axes are the first ones of the absolute axis list, like the PID axes of winebus */
bool is_ffb_axis(const Joystick &joystick, USHORT usage)
{
    const auto axes = absolute_axis_usages.begin();
    return std::find(axes, axes + joystick.ffb_axes(), usage) != axes + joystick.ffb_axes();
}

/* gives the instance number of axes: the first six are the X, Y, Z, RX, RY, RZ usages, then in order of appearance */
void set_axis_type(DIDEVICEOBJECTINSTANCEW &instance, std::array<bool, 6> &seen, DWORD index, DWORD &extra_count)
{
    if (!seen[index]) instance.dwType = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE( index );
    else instance.dwType = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE( 6 + extra_count++ );
    seen[index] = true;
}

bool matches_filter(const DIPROPHEADER &filter, DWORD flags, const DIDEVICEOBJECTINSTANCEW &instance)
{
    if (flags != DIDFT_ALL && !(flags & DIDFT_GETTYPE( instance.dwType ))) return false;

    switch (filter.dwHow)
    {
    case DIPH_DEVICE:
        return true;
    case DIPH_BYOFFSET:
        return filter.dwObj == instance.dwOfs;
    case DIPH_BYID:
        return (filter.dwObj & 0x00ffffff) == (instance.dwType & 0x00ffffff);
    case DIPH_BYUSAGE:
        return HIWORD( filter.dwObj ) == instance.wUsagePage && LOWORD( filter.dwObj ) == instance.wUsage;
    default:
        abort();
        return false;
    }
}

BOOL init_object_properties(dinput_device *device, UINT index, hid_value_caps *, const DIDEVICEOBJECTINSTANCEW *instance, void *)
{
    Joystick &joystick = *static_cast<Joystick *>(device);

    if (index == static_cast<UINT>(-1)) return DIENUM_STOP;

    const Object &object = joystick.objects[index];
    object_properties &properties = device->object_properties[index];

    properties.bit_size = object.bit_size;
    properties.physical_min = object.logical_min;
    properties.physical_max = object.logical_max;
    properties.logical_min = object.logical_min;
    properties.logical_max = object.logical_max;
    properties.range_min = 0;
    properties.range_max = 65535;

    if (!(instance->dwType & DIDFT_AXIS))
    {
        properties.range_max = 36000;
        const LONG span = object.logical_max - object.logical_min;
        if (span > 0) properties.range_max -= 36000 / (span + 1);
    }

    properties.saturation = 10000;
    properties.granularity = 1;
    return DIENUM_CONTINUE;
}

/* ---- device methods ------------------------------------------------------------------------ */

void destroy(IDirectInputDevice8W *iface)
{
    TRACE( "iface %p.\n", iface );

    Joystick *joystick = joystick_from(iface);
    CloseHandle( joystick->read_event );
    std::destroy_at( joystick );
}

bool is_property(DWORD property, const GUID &id)
{
    return property == reinterpret_cast<DWORD_PTR>(&id);
}

HRESULT get_property(IDirectInputDevice8W *iface, DWORD property, DIPROPHEADER *header, const DIDEVICEOBJECTINSTANCEW *)
{
    Joystick &joystick = *joystick_from(iface);

    if (is_property(property, DIPROP_PRODUCTNAME))
    {
        lstrcpynW( reinterpret_cast<DIPROPSTRING *>(header)->wsz, joystick.instance.tszProductName, MAX_PATH );
        return DI_OK;
    }
    if (is_property(property, DIPROP_INSTANCENAME))
    {
        lstrcpynW( reinterpret_cast<DIPROPSTRING *>(header)->wsz, joystick.instance.tszInstanceName, MAX_PATH );
        return DI_OK;
    }
    if (is_property(property, DIPROP_VIDPID))
    {
        if (!joystick.info.vid || !joystick.info.pid) return DIERR_UNSUPPORTED;
        reinterpret_cast<DIPROPDWORD *>(header)->dwData = MAKELONG( joystick.info.vid, joystick.info.pid );
        return DI_OK;
    }
    if (is_property(property, DIPROP_GUIDANDPATH))
    {
        DIPROPGUIDANDPATH *value = reinterpret_cast<DIPROPGUIDANDPATH *>(header);
        value->guidClass = GUID_DEVCLASS_HIDCLASS;
        copy_wide(value->wszPath, to_wide("sdl:" + joystick.info.path));
        return DI_OK;
    }
    if (is_property(property, DIPROP_FFLOAD))
    {
        if (!(joystick.caps.dwFlags & DIDC_FORCEFEEDBACK)) return DIERR_UNSUPPORTED;
        if (!is_exclusively_acquired(joystick)) return DIERR_NOTEXCLUSIVEACQUIRED;
        reinterpret_cast<DIPROPDWORD *>(header)->dwData = 0;
        return DI_OK;
    }

    return DIERR_UNSUPPORTED;
}

HRESULT send_force_feedback_command(IDirectInputDevice8W *iface, DWORD command, BOOL unacquire);

BOOL CALLBACK unload_effect_object(IDirectInputEffect *effect, void *)
{
    IDirectInputEffect_Unload( effect );
    return DIENUM_CONTINUE;
}

HRESULT send_device_gain(IDirectInputDevice8W *iface, LONG device_gain)
{
    Joystick &joystick = *joystick_from(iface);

    TRACE( "iface %p, gain %ld.\n", iface, device_gain );

    if (!joystick.device || !joystick.ffb.supported) return DI_OK;
    joystick.device.haptic_set_gain( static_cast<uint8_t>( std::clamp<LONG>( device_gain, 0, 10000 ) / 100 ) );
    return DI_OK;
}

HRESULT send_force_feedback_command(IDirectInputDevice8W *iface, DWORD command, BOOL unacquire)
{
    Joystick &joystick = *joystick_from(iface);
    HapticControl control;

    TRACE( "iface %p, command %#lx.\n", iface, command );

    switch (command)
    {
    case DISFFC_RESET: control = HapticControl::reset; break;
    case DISFFC_STOPALL: control = HapticControl::stop_all; break;
    case DISFFC_PAUSE: control = HapticControl::pause; break;
    case DISFFC_CONTINUE: control = HapticControl::continue_; break;
    case DISFFC_SETACTUATORSON: control = HapticControl::enable_actuators; break;
    case DISFFC_SETACTUATORSOFF: control = HapticControl::disable_actuators; break;
    default: return DIERR_INVALIDPARAM;
    }

    if (!joystick.device) return DIERR_INPUTLOST;

    if (command == DISFFC_RESET)
    {
        IDirectInputDevice8_EnumCreatedEffectObjects( iface, unload_effect_object, nullptr, 0 );
        joystick.force_feedback_state = DIGFFS_STOPPED | DIGFFS_EMPTY;
    }
    else if (command == DISFFC_PAUSE) joystick.ffb_paused = true;
    else if (command == DISFFC_CONTINUE) joystick.ffb_paused = false;
    else if (command == DISFFC_SETACTUATORSON) joystick.ffb_actuators_on = true;
    else if (command == DISFFC_SETACTUATORSOFF) joystick.ffb_actuators_on = false;

    joystick.device.haptic_control( control );
    if (command != DISFFC_RESET) update_ffb_state( joystick );

    if (!unacquire && command == DISFFC_RESET)
    {
        if (joystick.autocenter == DIPROPAUTOCENTER_OFF)
            send_force_feedback_command( iface, DISFFC_STOPALL, FALSE );
        send_device_gain( iface, joystick.device_gain );
    }

    return DI_OK;
}

HRESULT acquire(IDirectInputDevice8W *iface)
{
    Joystick &joystick = *joystick_from(iface);

    if (joystick.device) return DI_OK;
    if (!(joystick.device = dows::input::acquire( joystick.info.id ))) return DIERR_UNPLUGGED;

    joystick.device.set_event( joystick.read_event );
    /* SDL emits no event for a state that already holds (a held button), read it right away */
    SetEvent( joystick.read_event );

    IDirectInputDevice8_SendForceFeedbackCommand( iface, DISFFC_RESET );
    return DI_OK;
}

HRESULT unacquire(IDirectInputDevice8W *iface)
{
    Joystick &joystick = *joystick_from(iface);

    if (!joystick.device) return DI_NOEFFECT;
    if ((joystick.caps.dwFlags & DIDC_FORCEFEEDBACK) && is_exclusively_acquired( joystick ))
        send_force_feedback_command( iface, DISFFC_RESET, TRUE );
    joystick.device = Device{}; /* clears the event */
    return DI_OK;
}

LONG scale_value(LONG value, const object_properties &properties)
{
    const LONG log_min = properties.logical_min, log_max = properties.logical_max;
    const LONG phy_min = properties.range_min, phy_max = properties.range_max;

    if (log_min > value || log_max < value) return -1; /* invalid / null value */
    return phy_min + MulDiv( value - log_min, phy_max - phy_min, log_max - log_min );
}

LONG scale_axis_value(LONG value, const object_properties &properties)
{
    LONG log_min = properties.logical_min, log_max = properties.logical_max;
    LONG phy_min = properties.range_min, phy_max = properties.range_max;
    const LONG phy_ctr = phy_min == 0 ? phy_max >> 1 : std::lround( (phy_min + phy_max) / 2.0 );
    const LONG log_ctr = log_min == 0 ? log_max >> 1 : std::lround( (log_min + log_max) / 2.0 );

    value -= log_ctr;
    if (value <= 0)
    {
        log_max = MulDiv( log_min - log_ctr, properties.deadzone, 10000 );
        log_min = MulDiv( log_min - log_ctr, properties.saturation, 10000 );
        phy_max = phy_ctr;
    }
    else
    {
        log_min = MulDiv( log_max - log_ctr, properties.deadzone, 10000 );
        log_max = MulDiv( log_max - log_ctr, properties.saturation, 10000 );
        phy_min = phy_ctr;
    }

    if (value <= log_min) return phy_min;
    if (value >= log_max) return phy_max;
    return phy_min + MulDiv( value - log_min, phy_max - phy_min, log_max - log_min );
}

HRESULT read(IDirectInputDevice8W *iface)
{
    Joystick &joystick = *joystick_from(iface);
    CritSect lock( joystick.crit );

    if (!joystick.device) return DI_OK; /* unacquired in the meantime */
    if (!read_raw_state( joystick.device, joystick.layout, joystick.raw )) return DIERR_INPUTLOST; /* unplugged */

    const DIDATAFORMAT &format = joystick.device_format;
    const DWORD time = GetCurrentTime();
    const DWORD seq = joystick.dinput->evsequence++;
    std::array<BYTE, DEVICE_STATE_MAX_SIZE> old_state;
    std::copy_n( joystick.device_state, format.dwDataSize, old_state.begin() );

    size_t value_ofs = 0, button_ofs = (joystick.axis_count + joystick.pov_count) * sizeof(LONG);
    size_t axis = 0, pov = 0, button = 0;

    for (UINT i = 0; i < joystick.objects.size(); i++)
    {
        const object_properties &properties = joystick.object_properties[i];
        LONG value, old_value;

        switch (joystick.objects[i].kind)
        {
        case ObjectKind::axis: value = scale_axis_value( joystick.raw.axes[axis++], properties ); break;
        case ObjectKind::pov: value = scale_value( joystick.raw.hats[pov++], properties ); break;
        case ObjectKind::button: value = joystick.raw.buttons[button++]; break;
        }

        if (joystick.objects[i].kind == ObjectKind::button)
        {
            old_value = old_state[button_ofs];
            joystick.device_state[button_ofs++] = value;
        }
        else
        {
            std::memcpy( &old_value, &old_state[value_ofs], sizeof(old_value) );
            std::memcpy( joystick.device_state + value_ofs, &value, sizeof(value) );
            value_ofs += sizeof(LONG);
        }
        if (old_value != value) queue_event( iface, i, value, time, seq );
    }

    if (joystick.hEvent && !std::equal( old_state.begin(), old_state.begin() + format.dwDataSize, joystick.device_state ))
        SetEvent( joystick.hEvent );

    return DI_OK;
}

const dinput_device_vtbl joystick_vtbl =
{
    .destroy = destroy,
    .poll = nullptr,
    .read = read,
    .acquire = acquire,
    .unacquire = unacquire,
    .enum_objects = enum_joystick_objects,
    .get_property = get_property,
    .get_effect_info = get_effect_info,
    .create_effect = create_effect,
    .send_force_feedback_command = send_force_feedback_command,
    .send_device_gain = send_device_gain,
    .enum_created_effect_objects = enum_created_effect_objects,
};

} // namespace

/* ---- exported to the other translation unit ------------------------------------------------ */

Layout layout_of(const DeviceInfo &info)
{
    Layout layout;
    layout.kind = kind_of(info);

    if (layout.kind == Kind::gamepad)
    {
        layout.has_counts = true;
        layout.axes = static_cast<int>(std::size(gamepad_axis_usages));
        layout.hats = 1;
        layout.buttons = gamepad_buttons;
    }
    else if (info.counts)
    {
        constexpr int state_size = DEVICE_STATE_MAX_SIZE;
        layout.has_counts = true;
        layout.axes = std::min<int>(info.counts->axes, static_cast<int>(absolute_axis_usages.size()));
        layout.hats = std::min<int>(info.counts->hats, state_size / static_cast<int>(sizeof(LONG)) - layout.axes);
        layout.buttons = std::min<int>(info.counts->buttons,
                                       state_size - (layout.axes + layout.hats) * static_cast<int>(sizeof(LONG)));
    }
    return layout;
}

bool read_raw_state(const Device &device, const Layout &layout, RawState &state)
{
    state.axes.assign(layout.axes, 0);
    state.hats.assign(layout.hats, 0);
    state.buttons.assign(layout.buttons, 0);
    if (!device.connected()) return false;

    JoystickLock lock;
    if (SDL_Gamepad *gamepad = device.gamepad())
    {
        static constexpr SDL_GamepadButton buttons[gamepad_buttons] =
        {
            SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
            SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK,
            SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
            SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
            SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        };

        state.axes[0] = gamepad_axis(device, SDL_GAMEPAD_AXIS_LEFTX);
        state.axes[1] = gamepad_axis(device, SDL_GAMEPAD_AXIS_LEFTY);
        state.axes[2] = gamepad_axis(device, SDL_GAMEPAD_AXIS_RIGHTX);
        state.axes[3] = gamepad_axis(device, SDL_GAMEPAD_AXIS_RIGHTY);
        state.axes[4] = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        state.axes[5] = SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        for (int i = 0; i < gamepad_buttons; i++) state.buttons[i] = gamepad_button(device, buttons[i]) ? 0x80 : 0;

        const int x = gamepad_button(device, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) - gamepad_button(device, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
        const int y = gamepad_button(device, SDL_GAMEPAD_BUTTON_DPAD_DOWN) - gamepad_button(device, SDL_GAMEPAD_BUTTON_DPAD_UP);
        state.hats[0] = hat_from_xy(x, y);
    }
    else
    {
        SDL_Joystick *joystick = device.joystick();
        for (int i = 0; i < layout.axes; i++) state.axes[i] = SDL_GetJoystickAxis(joystick, i);
        for (int i = 0; i < layout.hats; i++) state.hats[i] = hat_from_sdl(SDL_GetJoystickHat(joystick, i));
        for (int i = 0; i < layout.buttons; i++) state.buttons[i] = SDL_GetJoystickButton(joystick, i) ? 0x80 : 0;
    }
    return true;
}

unsigned int Joystick::ffb_axes() const
{
    return std::clamp<int>(ffb.axes, 0, static_cast<int>(absolute_axis_usages.size()));
}

Joystick *joystick_from(IDirectInputDevice8W *iface)
{
    return static_cast<Joystick *>(CONTAINING_RECORD( iface, dinput_device, IDirectInputDevice8W_iface ));
}

bool is_exclusively_acquired(const Joystick &joystick)
{
    return joystick.status == STATUS_ACQUIRED && (joystick.dwCoopLevel & DISCL_EXCLUSIVE);
}

HRESULT enum_joystick_objects(IDirectInputDevice8W *iface, const DIPROPHEADER *filter, DWORD flags,
                              enum_object_callback callback, void *data)
{
    Joystick &joystick = *joystick_from(iface);
    DIDEVICEOBJECTINSTANCEW instance{};
    instance.dwSize = sizeof(instance);

    DWORD axis = 0, button = 0, pov = 0, value_ofs = 0;
    DWORD button_ofs = (joystick.axis_count + joystick.pov_count) * sizeof(LONG);
    std::array<bool, 6> seen_axis{};

    for (UINT i = 0; i < joystick.objects.size(); i++)
    {
        const Object &object = joystick.objects[i];

        instance.dwOfs = object.kind == ObjectKind::button ? button_ofs : value_ofs;
        instance.wUsagePage = object.kind == ObjectKind::button ? HID_USAGE_PAGE_BUTTON : HID_USAGE_PAGE_GENERIC;
        instance.wUsage = object.usage;
        instance.guidType = object_guid(object.kind, object.usage);
        instance.wReportId = 0;
        instance.wCollectionNumber = 0;
        instance.dwFlags = 0;

        switch (object.kind)
        {
        case ObjectKind::axis:
            if (object.usage >= HID_USAGE_GENERIC_X && object.usage <= HID_USAGE_GENERIC_RZ)
                set_axis_type( instance, seen_axis, object.usage - HID_USAGE_GENERIC_X, axis );
            else
                instance.dwType = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE( 6 + axis++ );
            instance.dwFlags = DIDOI_ASPECTPOSITION;
            if (const WCHAR *name = object_name( object.usage )) lstrcpynW( instance.tszName, name, MAX_PATH );
            else swprintf( instance.tszName, MAX_PATH, L"Unknown %u", static_cast<UINT>( DIDFT_GETINSTANCE( instance.dwType ) ) );
            break;
        case ObjectKind::pov:
            instance.dwType = DIDFT_POV | DIDFT_MAKEINSTANCE( pov++ );
            lstrcpynW( instance.tszName, L"Hat Switch", MAX_PATH );
            break;
        case ObjectKind::button:
            instance.dwType = DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE( button++ );
            swprintf( instance.tszName, MAX_PATH, L"Button %u", static_cast<UINT>( DIDFT_GETINSTANCE( instance.dwType ) ) );
            break;
        }

        if (joystick.ffb.supported)
        {
            if (object.kind == ObjectKind::axis && is_ffb_axis( joystick, object.usage ))
            {
                instance.dwType |= DIDFT_FFACTUATOR;
                instance.dwFlags |= DIDOI_FFACTUATOR;
            }
            else if (object.kind == ObjectKind::button)
            {
                instance.dwType |= DIDFT_FFEFFECTTRIGGER;
                instance.dwFlags |= DIDOI_FFEFFECTTRIGGER;
            }
        }

        if (matches_filter( *filter, flags, instance ))
        {
            const BOOL ret = callback( &joystick, i, nullptr, &instance, data );
            if (ret != DIENUM_CONTINUE) return ret;
        }

        if (object.kind == ObjectKind::button) button_ofs++;
        else value_ofs += sizeof(LONG);
    }

    return DIENUM_CONTINUE;
}

} // namespace dinput_sdl

/* ---- the interface of sdl_joystick.h ------------------------------------------------------- */

using namespace dinput_sdl;

extern "C" {

void sdl_joystick_start(void)
{
    dows::input::start();
}

void hid_joystick_enum_devices(DWORD version, hid_joystick_enum_callback callback, void *context)
{
    for (FoundInstance device : enumerate_devices())
    {
        device.instance.dwDevType = device_type_for_version( device.instance.dwDevType, version ) | DIDEVTYPE_HID;
        if (!callback( &device.instance, context )) return;
    }
}

HRESULT hid_joystick_create_device(struct dinput *dinput, const GUID *guid, IDirectInputDevice8W **out)
{
    static constexpr DIPROPHEADER filter =
    {
        .dwSize = sizeof(DIPROPHEADER),
        .dwHeaderSize = sizeof(DIPROPHEADER),
        .dwHow = DIPH_DEVICE,
    };
    FoundInstance found;
    HRESULT hr;

    TRACE( "dinput %p, guid %s, out %p\n", dinput, debugstr_guid( guid ), out );

    *out = nullptr;

    if (FAILED(hr = find_instance( *guid, found ))) return hr;

    /* the axis/button/hat counts of a raw joystick are only known once SDL opened it, and so are
     * its haptic capabilities */
    FfbCaps ffb;
    {
        Device probe = dows::input::acquire( found.sdl_id );
        if (!probe) return DIERR_UNPLUGGED;
        ffb = query_ffb( probe );
    }

    std::optional<DeviceInfo> info = dows::input::info( found.sdl_id );
    if (!info || !info->connected) return DIERR_DEVICENOTREG;
    const Layout layout = layout_of( *info );
    if (!layout.has_counts) return DIERR_DEVICENOTREG;

    /* dinput frees the device with free(), see Joystick's destroy */
    void *memory = calloc( 1, sizeof(Joystick) );
    if (!memory) return E_OUTOFMEMORY;
    Joystick *joystick = new (memory) Joystick();

    dinput_device_init( joystick, &joystick_vtbl, guid, dinput );
    joystick->crit.DebugInfo->Spare[0] = (DWORD_PTR)(__FILE__ ": Joystick.crit");
    joystick->dwCoopLevel = DISCL_NONEXCLUSIVE | DISCL_BACKGROUND;
    joystick->read_event = CreateEventW( nullptr, FALSE, FALSE, nullptr ); /* auto reset, signalled by the service */
    joystick->info = *info;
    joystick->layout = layout;
    joystick->ffb = ffb;

    joystick->instance = found.instance;
    joystick->instance.dwDevType = device_type_for_version( device_type_of( layout ), dinput->dwVersion ) | DIDEVTYPE_HID;
    joystick->caps.dwDevType = joystick->instance.dwDevType;
    if (ffb.supported)
    {
        joystick->caps.dwFlags |= DIDC_FORCEFEEDBACK | DIDC_STARTDELAY | DIDC_FFATTACK | DIDC_FFFADE |
                                  DIDC_SATURATION | DIDC_DEADBAND;
        joystick->caps.dwFFSamplePeriod = 1000000;
        joystick->caps.dwFFMinTimeResolution = 1000000;
        joystick->caps.dwHardwareRevision = 1;
        joystick->caps.dwFFDriverVersion = 1;
    }
    build_objects( *joystick );

    if (FAILED(hr = dinput_device_init_device_format( joystick->iface() )))
    {
        IDirectInputDevice8_Release( joystick->iface() );
        return hr;
    }
    enum_joystick_objects( joystick->iface(), &filter, DIDFT_AXIS | DIDFT_POV, init_object_properties, nullptr );

    *out = joystick->iface();
    return DI_OK;
}

} // extern "C"
