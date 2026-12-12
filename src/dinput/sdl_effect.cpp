/*
 * DirectInput force feedback effects of the joystick backend (sdl_joystick.cpp): the IDirectInputEffect
 * objects keep what the application set and hand the converted effect to the dows input service.
 *
 * Copyright 2022 Rémi Bernon for CodeWeavers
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

#include <new>

#include "effect_convert.h"

WINE_DEFAULT_DEBUG_CHANNEL(dinput);

namespace dinput_sdl {

using namespace dows::input;

struct Effect : IDirectInputEffect
{
    LONG ref = 1;
    EffectType type = EffectType::none;
    ULONG index = 0; /* slot of the device, 0 when not downloaded */
    Joystick &joystick;

    std::vector<DWORD> axes;
    std::vector<LONG> directions;
    std::vector<DICONDITION> condition; /* one per axis */
    DICONSTANTFORCE constant_force{};
    DIRAMPFORCE ramp_force{};
    DIENVELOPE envelope{};
    DIPERIODIC periodic{};
    DIEFFECT params{};
    DWORD modified = ~0u;
    DWORD flags = 0;

    EffectParams pid; /* what was sent to the service, updated with what changed */

    explicit Effect(Joystick &joystick);
};

namespace {

struct EffectName
{
    EffectType type;
    const GUID &guid;
    const WCHAR *name;
};

const EffectName effect_names[] =
{
    {EffectType::custom, GUID_CustomForce, L"GUID_CustomForce"},
    {EffectType::constant_force, GUID_ConstantForce, L"GUID_ConstantForce"},
    {EffectType::ramp, GUID_RampForce, L"GUID_RampForce"},
    {EffectType::square, GUID_Square, L"GUID_Square"},
    {EffectType::sine, GUID_Sine, L"GUID_Sine"},
    {EffectType::triangle, GUID_Triangle, L"GUID_Triangle"},
    {EffectType::sawtooth_up, GUID_SawtoothUp, L"GUID_SawtoothUp"},
    {EffectType::sawtooth_down, GUID_SawtoothDown, L"GUID_SawtoothDown"},
    {EffectType::spring, GUID_Spring, L"GUID_Spring"},
    {EffectType::damper, GUID_Damper, L"GUID_Damper"},
    {EffectType::inertia, GUID_Inertia, L"GUID_Inertia"},
    {EffectType::friction, GUID_Friction, L"GUID_Friction"},
};

EffectType effect_type_of(const GUID &guid)
{
    for (const EffectName &entry : effect_names)
        if (same_guid(entry.guid, guid)) return entry.type;
    return EffectType::none;
}

const EffectName *find_effect_name(EffectType type)
{
    for (const EffectName &entry : effect_names)
        if (entry.type == type) return &entry;
    return nullptr;
}

bool is_periodic(EffectType type)
{
    switch (type)
    {
    case EffectType::sine:
    case EffectType::square:
    case EffectType::triangle:
    case EffectType::sawtooth_up:
    case EffectType::sawtooth_down:
        return true;
    default:
        return false;
    }
}

bool is_condition(EffectType type)
{
    switch (type)
    {
    case EffectType::spring:
    case EffectType::damper:
    case EffectType::inertia:
    case EffectType::friction:
        return true;
    default:
        return false;
    }
}

bool is_effect_type_supported(const Joystick &joystick, EffectType type)
{
    return joystick.ffb.supported && type > EffectType::none && type < EffectType::custom &&
           (joystick.ffb.type_mask & (1u << static_cast<unsigned int>(type)));
}

Effect &effect_from(IDirectInputEffect *iface)
{
    return *static_cast<Effect *>(iface);
}

DIPROPHEADER make_filter(DWORD how, DWORD object)
{
    DIPROPHEADER filter{};
    filter.dwSize = sizeof(DIPROPHEADER);
    filter.dwHeaderSize = sizeof(DIPROPHEADER);
    filter.dwHow = how;
    filter.dwObj = object;
    return filter;
}

/* ---- object lookups ------------------------------------------------------------------------ */

BOOL get_parameters_object_id(dinput_device *, UINT, hid_value_caps *, const DIDEVICEOBJECTINSTANCEW *instance, void *data)
{
    *static_cast<DWORD *>(data) = instance->dwType;
    return DIENUM_STOP;
}

BOOL get_parameters_object_ofs(dinput_device *device, UINT, hid_value_caps *, const DIDEVICEOBJECTINSTANCEW *instance, void *data)
{
    DIDATAFORMAT &device_format = device->device_format, &user_format = device->user_format;

    if (!user_format.rgodf) return DIENUM_CONTINUE;

    DIOBJECTDATAFORMAT *user_obj = user_format.rgodf + device_format.dwNumObjs;
    DIOBJECTDATAFORMAT *device_obj = device_format.rgodf + device_format.dwNumObjs;
    while (user_obj-- > user_format.rgodf && device_obj-- > device_format.rgodf)
    {
        if (!user_obj->dwType) continue;
        if (device_obj->dwType == instance->dwType) break;
    }
    if (user_obj < user_format.rgodf) return DIENUM_CONTINUE;

    *static_cast<DWORD *>(data) = user_obj->dwOfs;
    return DIENUM_STOP;
}

BOOL set_parameters_object(dinput_device *, UINT, hid_value_caps *, const DIDEVICEOBJECTINSTANCEW *instance, void *data)
{
    *static_cast<DWORD *>(data) = MAKELONG( instance->wUsage, instance->wUsagePage );
    return DIENUM_STOP;
}

BOOL enum_objects(Effect &effect, const DIPROPHEADER &filter, DWORD flags, enum_object_callback callback, void *data)
{
    return enum_joystick_objects( effect.joystick.iface(), &filter, flags, callback, data );
}

/* ---- IDirectInputEffect -------------------------------------------------------------------- */

HRESULT WINAPI effect_QueryInterface(IDirectInputEffect *iface, REFIID iid, void **out)
{
    TRACE( "iface %p, iid %s, out %p\n", iface, debugstr_guid( &iid ), out );

    if (same_guid( iid, IID_IUnknown ) || same_guid( iid, IID_IDirectInputEffect ))
    {
        IDirectInputEffect_AddRef( iface );
        *out = iface;
        return S_OK;
    }

    FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( &iid ) );
    *out = nullptr;
    return E_NOINTERFACE;
}

ULONG WINAPI effect_AddRef(IDirectInputEffect *iface)
{
    ULONG ref = InterlockedIncrement( &effect_from( iface ).ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

ULONG WINAPI effect_Release(IDirectInputEffect *iface)
{
    Effect &effect = effect_from( iface );
    ULONG ref = InterlockedDecrement( &effect.ref );

    TRACE( "iface %p, ref %lu.\n", iface, ref );

    if (!ref)
    {
        Joystick &joystick = effect.joystick;

        IDirectInputEffect_Unload( iface );
        {
            CritSect lock( joystick.crit );
            if (effect.index) joystick.effect_in_use.reset( effect.index ); /* Unload failed, not exclusive */
            std::erase( joystick.effects, &effect );
        }
        dinput_device_internal_release( &joystick );
        delete &effect;
    }
    return ref;
}

HRESULT WINAPI effect_Initialize(IDirectInputEffect *iface, HINSTANCE inst, DWORD version, REFGUID guid)
{
    Effect &effect = effect_from( iface );

    TRACE( "iface %p, inst %p, version %#lx, guid %s\n", iface, inst, version, debugstr_guid( &guid ) );

    if (!inst) return DIERR_INVALIDPARAM;

    const EffectType type = effect_type_of( guid );
    if (!is_effect_type_supported( effect.joystick, type )) return DIERR_DEVICENOTREG;

    if (is_periodic( type )) effect.params.lpvTypeSpecificParams = &effect.periodic;
    else if (is_condition( type )) effect.params.lpvTypeSpecificParams = effect.condition.data();
    else if (type == EffectType::constant_force) effect.params.lpvTypeSpecificParams = &effect.constant_force;
    else if (type == EffectType::ramp) effect.params.lpvTypeSpecificParams = &effect.ramp_force;

    effect.type = type;
    effect.pid.effect_type = type;
    return DI_OK;
}

HRESULT WINAPI effect_GetEffectGuid(IDirectInputEffect *iface, GUID *guid)
{
    TRACE( "iface %p, guid %p.\n", iface, guid );

    if (!guid) return E_POINTER;
    const EffectName *entry = find_effect_name( effect_from( iface ).type );
    *guid = entry ? entry->guid : GUID_Unknown;
    return DI_OK;
}

HRESULT WINAPI effect_GetParameters(IDirectInputEffect *iface, DIEFFECT *params, DWORD flags)
{
    Effect &effect = effect_from( iface );
    DIPROPHEADER filter = make_filter( DIPH_BYUSAGE, 0 );
    BOOL ret;

    TRACE( "iface %p, params %p, flags %#lx.\n", iface, params, flags );

    if (!params) return DI_OK;
    if (params->dwSize != sizeof(DIEFFECT_DX6) && params->dwSize != sizeof(DIEFFECT_DX5)) return DIERR_INVALIDPARAM;
    ULONG capacity = params->cAxes;
    const DWORD object_flags = params->dwFlags & (DIEFF_OBJECTIDS | DIEFF_OBJECTOFFSETS);
    const DWORD direction_flags = params->dwFlags & (DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL);

    if (flags & DIEP_AXES)
    {
        if (!object_flags) return DIERR_INVALIDPARAM;
        params->cAxes = effect.params.cAxes;
        if (capacity < effect.params.cAxes) return DIERR_MOREDATA;

        for (ULONG i = 0; i < effect.params.cAxes; ++i)
        {
            if (!params->rgdwAxes) return DIERR_INVALIDPARAM;
            filter.dwObj = effect.params.rgdwAxes[i];
            ret = enum_objects( effect, filter, DIDFT_AXIS,
                                (object_flags & DIEFF_OBJECTIDS) ? get_parameters_object_id : get_parameters_object_ofs,
                                &params->rgdwAxes[i] );
            if (ret != DIENUM_STOP) params->rgdwAxes[i] = 0;
        }
    }

    if (flags & DIEP_DIRECTION)
    {
        if (!direction_flags) return DIERR_INVALIDPARAM;

        const ULONG count = params->cAxes = effect.params.cAxes;
        if (!count) params->dwFlags &= ~(DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL);
        if ((direction_flags & DIEFF_POLAR) && count != 2) return DIERR_INVALIDPARAM;
        if (capacity < params->cAxes) return DIERR_MOREDATA;

        if (!count) params->rglDirection = nullptr;
        else if (!params->rglDirection) return DIERR_INVALIDPARAM;
        else convert_directions( effect.params, *params );
    }

    if (flags & DIEP_TYPESPECIFICPARAMS)
    {
        capacity = params->cbTypeSpecificParams;
        params->cbTypeSpecificParams = effect.params.cbTypeSpecificParams;
        if (capacity < effect.params.cbTypeSpecificParams) return DIERR_MOREDATA;
        if (effect.params.lpvTypeSpecificParams)
        {
            if (!params->lpvTypeSpecificParams) return E_POINTER;
            std::memcpy( params->lpvTypeSpecificParams, effect.params.lpvTypeSpecificParams,
                         effect.params.cbTypeSpecificParams );
        }
    }

    if (flags & DIEP_ENVELOPE)
    {
        if (!params->lpEnvelope) return E_POINTER;
        if (params->lpEnvelope->dwSize != sizeof(DIENVELOPE)) return DIERR_INVALIDPARAM;
        if (!effect.params.lpEnvelope) params->lpEnvelope = nullptr;
        else std::memcpy( params->lpEnvelope, effect.params.lpEnvelope, sizeof(DIENVELOPE) );
    }

    if (flags & DIEP_DURATION) params->dwDuration = effect.params.dwDuration;
    if (flags & DIEP_GAIN) params->dwGain = effect.params.dwGain;
    if (flags & DIEP_SAMPLEPERIOD) params->dwSamplePeriod = effect.params.dwSamplePeriod;
    if (flags & DIEP_STARTDELAY)
    {
        if (params->dwSize != sizeof(DIEFFECT_DX6)) return DIERR_INVALIDPARAM;
        params->dwStartDelay = effect.params.dwStartDelay;
    }
    if (flags & DIEP_TRIGGERREPEATINTERVAL) params->dwTriggerRepeatInterval = effect.params.dwTriggerRepeatInterval;

    if (flags & DIEP_TRIGGERBUTTON)
    {
        if (!object_flags) return DIERR_INVALIDPARAM;

        filter.dwObj = effect.params.dwTriggerButton;
        ret = enum_objects( effect, filter, DIDFT_BUTTON,
                            (object_flags & DIEFF_OBJECTIDS) ? get_parameters_object_id : get_parameters_object_ofs,
                            &params->dwTriggerButton );
        if (ret != DIENUM_STOP) params->dwTriggerButton = -1;
    }

    return DI_OK;
}

/* the size of the type specific parameters of the effect, or an error */
HRESULT check_type_specific_params(const Effect &effect, const DIEFFECT &params)
{
    switch (effect.type)
    {
    case EffectType::sine:
    case EffectType::square:
    case EffectType::triangle:
    case EffectType::sawtooth_up:
    case EffectType::sawtooth_down:
        return params.cbTypeSpecificParams == sizeof(DIPERIODIC) ? DI_OK : DIERR_INVALIDPARAM;
    case EffectType::spring:
    case EffectType::damper:
    case EffectType::inertia:
    case EffectType::friction:
        if (params.cbTypeSpecificParams > effect.condition.size() * sizeof(DICONDITION)) return DIERR_INVALIDPARAM;
        if (params.cbTypeSpecificParams != sizeof(DICONDITION) && effect.params.cAxes &&
            params.cbTypeSpecificParams != effect.params.cAxes * sizeof(DICONDITION))
            return DIERR_INVALIDPARAM;
        return DI_OK;
    case EffectType::constant_force:
        return params.cbTypeSpecificParams == sizeof(DICONSTANTFORCE) ? DI_OK : DIERR_INVALIDPARAM;
    case EffectType::ramp:
        return params.cbTypeSpecificParams == sizeof(DIRAMPFORCE) ? DI_OK : DIERR_INVALIDPARAM;
    case EffectType::custom:
        FIXME( "custom force data not implemented!\n" );
        return DIERR_UNSUPPORTED;
    case EffectType::none:
        break;
    }
    return DIERR_NOTINITIALIZED;
}

HRESULT WINAPI effect_SetParameters(IDirectInputEffect *iface, const DIEFFECT *params, DWORD flags)
{
    Effect &effect = effect_from( iface );
    DIEFFECT &mine = effect.params;
    DIPROPHEADER filter = make_filter( DIPH_BYUSAGE, 0 );
    BOOL ret;

    TRACE( "iface %p, params %p, flags %#lx.\n", iface, params, flags );

    if (!params) return E_POINTER;
    if (params->dwSize != sizeof(DIEFFECT_DX6) && params->dwSize != sizeof(DIEFFECT_DX5)) return DIERR_INVALIDPARAM;
    const DWORD object_flags = params->dwFlags & (DIEFF_OBJECTIDS | DIEFF_OBJECTOFFSETS);
    const DWORD direction_flags = params->dwFlags & (DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL);

    filter.dwHow = (object_flags & DIEFF_OBJECTIDS) ? DIPH_BYID : DIPH_BYOFFSET;

    if (flags & DIEP_AXES)
    {
        if (!object_flags) return DIERR_INVALIDPARAM;
        if (!params->rgdwAxes) return DIERR_INVALIDPARAM;
        if (mine.cAxes) return DIERR_ALREADYINITIALIZED;
        if (params->cAxes > effect.joystick.ffb_axes()) return DIERR_INVALIDPARAM;

        mine.cAxes = params->cAxes;
        for (ULONG i = 0; i < params->cAxes; ++i)
        {
            filter.dwObj = params->rgdwAxes[i];
            ret = enum_objects( effect, filter, DIDFT_AXIS, set_parameters_object, &mine.rgdwAxes[i] );
            if (ret != DIENUM_STOP) mine.rgdwAxes[i] = 0;
        }

        effect.modified |= DIEP_AXES;
    }

    if (flags & DIEP_DIRECTION)
    {
        if (!direction_flags) return DIERR_INVALIDPARAM;
        if (!params->rglDirection) return DIERR_INVALIDPARAM;

        const ULONG count = mine.cAxes;
        if (params->cAxes < count) return DIERR_INVALIDPARAM;
        if ((direction_flags & DIEFF_POLAR) && count != 2) return DIERR_INVALIDPARAM;
        if ((direction_flags & DIEFF_CARTESIAN) && params->cAxes != count) return DIERR_INVALIDPARAM;

        mine.dwFlags &= ~(DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL);
        mine.dwFlags |= direction_flags;
        if (!std::equal( params->rglDirection, params->rglDirection + count, mine.rglDirection ))
            effect.modified |= DIEP_DIRECTION;
        std::copy_n( params->rglDirection, count, mine.rglDirection );
    }

    if (flags & DIEP_TYPESPECIFICPARAMS)
    {
        if (!params->lpvTypeSpecificParams) return E_POINTER;
        if (HRESULT hr = check_type_specific_params( effect, *params ); FAILED(hr)) return hr;

        if (std::memcmp( mine.lpvTypeSpecificParams, params->lpvTypeSpecificParams, params->cbTypeSpecificParams ))
            effect.modified |= DIEP_TYPESPECIFICPARAMS;
        std::memcpy( mine.lpvTypeSpecificParams, params->lpvTypeSpecificParams, params->cbTypeSpecificParams );
        mine.cbTypeSpecificParams = params->cbTypeSpecificParams;
    }

    if (!(flags & DIEP_ENVELOPE))
        TRACE( "Keeping previous effect envelope\n" );
    else if (params->lpEnvelope)
    {
        if (params->lpEnvelope->dwSize != sizeof(DIENVELOPE)) return DIERR_INVALIDPARAM;
        mine.lpEnvelope = &effect.envelope;
        if (std::memcmp( mine.lpEnvelope, params->lpEnvelope, sizeof(DIENVELOPE) )) effect.modified |= DIEP_ENVELOPE;
        std::memcpy( mine.lpEnvelope, params->lpEnvelope, sizeof(DIENVELOPE) );
    }
    else
    {
        flags &= ~DIEP_ENVELOPE;
        effect.flags &= ~DIEP_ENVELOPE;
        effect.modified &= ~DIEP_ENVELOPE;
        mine.lpEnvelope = nullptr;
    }

    if (flags & DIEP_DURATION)
    {
        effect.modified |= DIEP_DURATION;
        mine.dwDuration = params->dwDuration;
    }
    if (flags & DIEP_GAIN)
    {
        if (mine.dwGain != params->dwGain) effect.modified |= DIEP_GAIN;
        mine.dwGain = params->dwGain;
    }
    if (flags & DIEP_SAMPLEPERIOD)
    {
        if (mine.dwSamplePeriod != params->dwSamplePeriod) effect.modified |= DIEP_SAMPLEPERIOD;
        mine.dwSamplePeriod = params->dwSamplePeriod;
    }
    if (flags & DIEP_STARTDELAY)
    {
        if (params->dwSize != sizeof(DIEFFECT_DX6)) return DIERR_INVALIDPARAM;
        if (mine.dwStartDelay != params->dwStartDelay) effect.modified |= DIEP_STARTDELAY;
        mine.dwStartDelay = params->dwStartDelay;
    }
    if (flags & DIEP_TRIGGERREPEATINTERVAL)
    {
        if (mine.dwTriggerRepeatInterval != params->dwTriggerRepeatInterval)
            effect.modified |= DIEP_TRIGGERREPEATINTERVAL;
        mine.dwTriggerRepeatInterval = params->dwTriggerRepeatInterval;
    }

    if (flags & DIEP_TRIGGERBUTTON)
    {
        if (!object_flags) return DIERR_INVALIDPARAM;

        filter.dwObj = params->dwTriggerButton;
        const DWORD old_value = mine.dwTriggerButton;
        ret = enum_objects( effect, filter, DIDFT_BUTTON, set_parameters_object, &mine.dwTriggerButton );
        if (ret != DIENUM_STOP) mine.dwTriggerButton = -1;
        if (mine.dwTriggerButton != old_value) effect.modified |= DIEP_TRIGGERBUTTON;
    }

    effect.flags |= flags;

    if (flags & DIEP_NODOWNLOAD) return DI_DOWNLOADSKIPPED;
    HRESULT hr = (flags & DIEP_START) ? IDirectInputEffect_Start( iface, 1, 0 ) : IDirectInputEffect_Download( iface );
    if (hr == DIERR_NOTEXCLUSIVEACQUIRED) return DI_DOWNLOADSKIPPED;
    if (FAILED(hr)) return hr;
    return DI_OK;
}

HRESULT find_next_effect_id(Joystick &joystick, ULONG &index)
{
    for (size_t i = 1; i < joystick.effect_in_use.size(); ++i)
    {
        if (joystick.effect_in_use.test( i )) continue;
        joystick.effect_in_use.set( i );
        index = i;
        return DI_OK;
    }
    return DIERR_DEVICEFULL;
}

HRESULT WINAPI effect_Download(IDirectInputEffect *iface)
{
    static constexpr DWORD complete_mask = DIEP_AXES | DIEP_DIRECTION | DIEP_TYPESPECIFICPARAMS;
    Effect &effect = effect_from( iface );
    Joystick &joystick = effect.joystick;

    TRACE( "iface %p\n", iface );

    CritSect lock( joystick.crit );
    HRESULT hr = effect.modified ? DI_OK : DI_NOEFFECT;

    if (!is_exclusively_acquired( joystick ))
        hr = DIERR_NOTEXCLUSIVEACQUIRED;
    else if ((effect.flags & complete_mask) != complete_mask)
        hr = DIERR_INCOMPLETEEFFECT;
    else if (!effect.index && SUCCEEDED(hr = find_next_effect_id( joystick, effect.index )))
        hr = DI_OK;

    if (hr == DI_OK)
    {
        EffectSource source;
        source.type = effect.type;
        source.modified = effect.modified;
        source.flags = effect.flags;
        source.params = &effect.params;
        source.periodic = &effect.periodic;
        source.condition = effect.condition;
        source.constant_force = &effect.constant_force;
        source.ramp_force = &effect.ramp_force;
        source.envelope = &effect.envelope;
        source.direction_count = joystick.ffb.axes;

        convert_effect( effect.pid, source );
        effect.modified = 0;
        joystick.device.effect_update( static_cast<uint8_t>( effect.index ), effect.pid );
        joystick.force_feedback_state &= ~DIGFFS_EMPTY;
    }

    return hr;
}

HRESULT WINAPI effect_Start(IDirectInputEffect *iface, DWORD iterations, DWORD flags)
{
    Effect &effect = effect_from( iface );
    Joystick &joystick = effect.joystick;
    HRESULT hr;

    TRACE( "iface %p, iterations %lu, flags %#lx.\n", iface, iterations, flags );

    if ((flags & ~(DIES_NODOWNLOAD|DIES_SOLO))) return DIERR_INVALIDPARAM;

    CritSect lock( joystick.crit );
    if (!is_exclusively_acquired( joystick ))
        hr = DIERR_NOTEXCLUSIVEACQUIRED;
    else if ((flags & DIES_NODOWNLOAD) && !effect.index)
        hr = DIERR_NOTDOWNLOADED;
    else if ((flags & DIES_NODOWNLOAD) || SUCCEEDED(hr = IDirectInputEffect_Download( iface )))
    {
        joystick.device.effect_control( static_cast<uint8_t>( effect.index ),
                                        (flags & DIES_SOLO) ? EffectControl::start_solo : EffectControl::start,
                                        static_cast<uint8_t>( iterations ) );
        hr = DI_OK;
    }

    return hr;
}

HRESULT WINAPI effect_Stop(IDirectInputEffect *iface)
{
    Effect &effect = effect_from( iface );
    Joystick &joystick = effect.joystick;

    TRACE( "iface %p.\n", iface );

    CritSect lock( joystick.crit );
    if (!is_exclusively_acquired( joystick )) return DIERR_NOTEXCLUSIVEACQUIRED;
    if (!effect.index) return DIERR_NOTDOWNLOADED;

    joystick.device.effect_control( static_cast<uint8_t>( effect.index ), EffectControl::stop, 0 );
    return DI_OK;
}

HRESULT WINAPI effect_GetEffectStatus(IDirectInputEffect *iface, DWORD *status)
{
    Effect &effect = effect_from( iface );
    Joystick &joystick = effect.joystick;

    TRACE( "iface %p, status %p.\n", iface, status );

    if (!status) return E_POINTER;
    *status = 0;

    CritSect lock( joystick.crit );
    if (!is_exclusively_acquired( joystick )) return DIERR_NOTEXCLUSIVEACQUIRED;
    if (!effect.index) return DIERR_NOTDOWNLOADED;

    if (joystick.device.effect_playing( static_cast<uint8_t>( effect.index ) )) *status = DIEGES_PLAYING;
    return DI_OK;
}

HRESULT WINAPI effect_Unload(IDirectInputEffect *iface)
{
    Effect &effect = effect_from( iface );
    Joystick &joystick = effect.joystick;
    HRESULT hr;

    TRACE( "iface %p\n", iface );

    CritSect lock( joystick.crit );
    if (!effect.index) return DI_NOEFFECT;
    if (FAILED(hr = IDirectInputEffect_Stop( iface ))) return hr;

    joystick.device.effect_destroy( static_cast<uint8_t>( effect.index ) );
    joystick.effect_in_use.reset( effect.index );
    effect.modified = ~0u;
    effect.index = 0;

    const bool any_downloaded = std::any_of( joystick.effects.begin(), joystick.effects.end(),
                                             [](const Effect *other) { return other->index != 0; } );
    if (!any_downloaded) joystick.force_feedback_state |= DIGFFS_EMPTY;
    return DI_OK;
}

HRESULT WINAPI effect_Escape(IDirectInputEffect *iface, DIEFFESCAPE *escape)
{
    FIXME( "iface %p, escape %p stub!\n", iface, escape );
    return DIERR_UNSUPPORTED;
}

const IDirectInputEffectVtbl effect_vtbl =
{
    /*** IUnknown methods ***/
    effect_QueryInterface,
    effect_AddRef,
    effect_Release,
    /*** IDirectInputEffect methods ***/
    effect_Initialize,
    effect_GetEffectGuid,
    effect_GetParameters,
    effect_SetParameters,
    effect_Start,
    effect_Stop,
    effect_GetEffectStatus,
    effect_Download,
    effect_Unload,
    effect_Escape,
};

} // namespace

Effect::Effect(Joystick &joystick_) : joystick(joystick_)
{
    const size_t axis_capacity = std::max<size_t>(joystick.ffb_axes(), 1);

    lpVtbl = &effect_vtbl;
    axes.resize(axis_capacity);
    directions.resize(axis_capacity);
    condition.resize(axis_capacity);

    envelope.dwSize = sizeof(DIENVELOPE);
    params.dwSize = sizeof(DIEFFECT);
    params.rgdwAxes = axes.data();
    params.rglDirection = directions.data();
    params.dwTriggerButton = -1;
}

/* ---- device side --------------------------------------------------------------------------- */

HRESULT get_effect_info(IDirectInputDevice8W *iface, DIEFFECTINFOW *info, const GUID *guid)
{
    const Joystick &joystick = *joystick_from( iface );
    const EffectType effect = effect_type_of( *guid );

    if (!is_effect_type_supported( joystick, effect )) return DIERR_DEVICENOTREG;

    /* every field of the PID reports winebus exposes exists, see hid_device_add_physical */
    info->dwDynamicParams = DIEP_TYPESPECIFICPARAMS | DIEP_AXES | DIEP_DURATION | DIEP_GAIN | DIEP_SAMPLEPERIOD |
                            DIEP_STARTDELAY | DIEP_DIRECTION;

    ULONG type;
    if (is_periodic( effect )) type = DIEFT_PERIODIC;
    else if (is_condition( effect )) type = DIEFT_CONDITION | DIEFT_SATURATION | DIEFT_DEADBAND;
    else if (effect == EffectType::constant_force) type = DIEFT_CONSTANTFORCE;
    else type = DIEFT_RAMPFORCE;
    type |= DIEFT_STARTDELAY;

    if (DIEFT_GETTYPE( type ) != DIEFT_CONDITION)
    {
        info->dwDynamicParams |= DIEP_ENVELOPE | DIEP_TRIGGERBUTTON | DIEP_TRIGGERREPEATINTERVAL;
        type |= DIEFT_FFATTACK | DIEFT_FFFADE;
    }

    info->guid = *guid;
    info->dwEffType = type;
    info->dwStaticParams = info->dwDynamicParams;
    lstrcpynW( info->tszName, find_effect_name( effect )->name, MAX_PATH );
    return DI_OK;
}

HRESULT create_effect(IDirectInputDevice8W *iface, IDirectInputEffect **out)
{
    Joystick &joystick = *joystick_from( iface );

    Effect *effect = new (std::nothrow) Effect( joystick );
    if (!effect) return DIERR_OUTOFMEMORY;

    dinput_device_internal_addref( &joystick );
    {
        CritSect lock( joystick.crit );
        joystick.effects.push_back( effect );
    }

    *out = effect;
    return DI_OK;
}

HRESULT enum_created_effect_objects(IDirectInputDevice8W *iface, LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback,
                                    void *context, DWORD flags)
{
    Joystick &joystick = *joystick_from( iface );
    std::vector<Effect *> effects;

    TRACE( "iface %p, callback %p, context %p, flags %#lx.\n", iface, callback, context, flags );

    {
        /* the callback may release effects, keep them all alive until the end */
        CritSect lock( joystick.crit );
        effects = joystick.effects;
        for (Effect *effect : effects) IDirectInputEffect_AddRef( effect );
    }

    for (Effect *effect : effects)
        if (callback( effect, context ) != DIENUM_CONTINUE) break;

    for (Effect *effect : effects) IDirectInputEffect_Release( effect );
    return DI_OK;
}

} // namespace dinput_sdl
