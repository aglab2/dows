/*
 * DirectInput effect -> dows input service effect conversion, see effect_convert.h.
 *
 * Copyright 2022 Rémi Bernon for CodeWeavers (the original report building, joystick_hid.c)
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

#include "effect_convert.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "hidusage.h"

namespace dinput_sdl {

using dows::input::EffectParams;
using dows::input::EffectType;

namespace {

constexpr DWORD direction_flags = DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL;

/* The logical (report field) and physical (DirectInput) range of one PID usage. */
struct Range
{
    LONG log_min, log_max, phy_min, phy_max;
};

/* descriptor values of winebus hid_device_add_physical, with the physical ranges joystick_hid.c set */
constexpr Range range_gain{0, 100, 0, 10000};
constexpr Range range_magnitude{0, 0x7fff, 0, 10000};
constexpr Range range_signed{-32768, 32767, -10000, 10000};
constexpr Range range_level{0, 0x7fff, 0, 10000};
constexpr Range range_phase{0, 35900, 0, 35900};
constexpr Range range_direction{0, 35900, 0, 35900};
constexpr Range range_saturation{0, 65535, 0, 10000};
constexpr Range range_time{0, 0x7fff, 0, 0}; /* ms, no physical range */

LONG scale_to_logical(LONG value, const Range &r)
{
    if (!r.phy_max && !r.phy_min) return value;
    if (value > r.phy_max || value < r.phy_min) return -1;
    return r.log_min + (value - r.phy_min) * (r.log_max - r.log_min) / (r.phy_max - r.phy_min);
}

LONG clamp_to_physical(LONG value, const Range &r)
{
    return std::clamp(value, r.phy_min, r.phy_max);
}

LONG value_clamp(LONG value, const Range &r)
{
    return scale_to_logical(clamp_to_physical(value, r), r);
}

LONG value_noclamp(LONG value, const Range &r)
{
    return scale_to_logical(value, r);
}

/* durations are microseconds in DirectInput, milliseconds in the report (unit exponent -3) */
LONG value_us(LONG value)
{
    if (static_cast<DWORD>(value) == INFINITE) return range_time.phy_min - 1;
    return scale_to_logical(value / 1000, range_time);
}

double to_radians(LONG hundredths_of_degree)
{
    return hundredths_of_degree * std::numbers::pi / 18000;
}

LONG wrap_degrees(LONG value)
{
    value %= 36000;
    return value < 0 ? value + 36000 : value;
}

void convert_directions_from_spherical(const DIEFFECT &in, DIEFFECT &out)
{
    switch (out.dwFlags & direction_flags)
    {
    case DIEFF_CARTESIAN:
        out.rglDirection[0] = 10000;
        for (DWORD i = 1; i <= in.cAxes; ++i)
        {
            LONG tmp = std::cos(to_radians(in.rglDirection[i - 1])) * 10000;
            for (DWORD j = 0; j < i; ++j)
                out.rglDirection[j] = std::lround(out.rglDirection[j] * tmp / 10000.0);
            if (i < in.cAxes) out.rglDirection[i] = std::sin(to_radians(in.rglDirection[i - 1])) * 10000;
        }
        out.cAxes = in.cAxes;
        break;
    case DIEFF_POLAR:
        out.rglDirection[0] = wrap_degrees(in.rglDirection[0] + 9000);
        out.rglDirection[1] = 0;
        out.cAxes = 2;
        break;
    case DIEFF_SPHERICAL:
        for (DWORD i = 0; i < in.cAxes; ++i) out.rglDirection[i] = wrap_degrees(in.rglDirection[i]);
        out.cAxes = in.cAxes;
        break;
    }
}

bool is_axis_usage_enabled(const DIEFFECT &params, USHORT usage)
{
    return std::any_of(params.rgdwAxes, params.rgdwAxes + params.cAxes,
                       [usage](DWORD axis) { return LOWORD(axis) == usage; });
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

} // namespace

void convert_directions_to_spherical(const DIEFFECT &in, DIEFFECT &out)
{
    switch (in.dwFlags & direction_flags)
    {
    case DIEFF_CARTESIAN:
        for (DWORD i = 1; i < in.cAxes; ++i)
        {
            double tmp = in.rglDirection[0];
            for (DWORD j = 1; j < i; ++j) tmp = std::hypot(tmp, static_cast<double>(in.rglDirection[j]));
            tmp = std::atan2(static_cast<double>(in.rglDirection[i]), tmp);
            out.rglDirection[i - 1] = tmp * 18000 / std::numbers::pi;
            if (out.rglDirection[i - 1] < 0) out.rglDirection[i - 1] += 36000;
        }
        if (in.cAxes) out.rglDirection[in.cAxes - 1] = 0;
        out.cAxes = in.cAxes;
        break;
    case DIEFF_POLAR:
        out.rglDirection[0] = (in.rglDirection[0] % 36000) - 9000;
        if (out.rglDirection[0] < 0) out.rglDirection[0] += 36000;
        for (DWORD i = 1; i < in.cAxes; ++i) out.rglDirection[i] = 0;
        out.cAxes = in.cAxes;
        break;
    case DIEFF_SPHERICAL:
    {
        DWORD i = 0;
        for (; in.cAxes && i < in.cAxes - 1; ++i) out.rglDirection[i] = wrap_degrees(in.rglDirection[i]);
        out.rglDirection[i] = 0;
        out.cAxes = in.cAxes;
        break;
    }
    }
}

void convert_directions(const DIEFFECT &in, DIEFFECT &out)
{
    const DWORD from = in.dwFlags & direction_flags, to = out.dwFlags & direction_flags;

    if (!from || !to) return;

    if (from == to && from != DIEFF_SPHERICAL)
    {
        std::copy_n(in.rglDirection, in.cAxes, out.rglDirection);
        out.cAxes = in.cAxes;
        return;
    }

    if (from == DIEFF_SPHERICAL && to != DIEFF_SPHERICAL)
    {
        convert_directions_from_spherical(in, out);
        return;
    }

    if (to == DIEFF_SPHERICAL)
    {
        convert_directions_to_spherical(in, out);
        return;
    }

    /* cartesian <-> polar goes through the spherical representation */
    std::vector<LONG> directions(std::max<DWORD>(in.cAxes, 1));
    DIEFFECT spherical{};
    spherical.rglDirection = directions.data();
    convert_directions_to_spherical(in, spherical);
    convert_directions_from_spherical(spherical, out);
}

DWORD convert_effect(EffectParams &out, const EffectSource &src)
{
    const DIEFFECT &params = *src.params;
    DWORD modified = src.modified;
    const EffectType type = src.type;

    out.effect_type = type;

    if (modified & DIEP_TYPESPECIFICPARAMS)
    {
        if (is_periodic(type))
        {
            out.periodic.magnitude = value_clamp(src.periodic->dwMagnitude, range_magnitude);
            out.periodic.period = value_us(src.periodic->dwPeriod);
            out.periodic.phase = value_clamp(src.periodic->dwPhase, range_phase);
            out.periodic.offset = value_clamp(src.periodic->lOffset, range_signed);
            modified &= ~DIEP_TYPESPECIFICPARAMS;
        }
        else if (is_condition(type))
        {
            const size_t count = std::min<size_t>({params.cbTypeSpecificParams / sizeof(DICONDITION),
                                                   src.condition.size(), std::size(out.condition)});
            for (size_t i = 0; i < count; ++i)
            {
                const DICONDITION &in = src.condition[i];
                out.condition[i].center_point_offset = value_clamp(in.lOffset, range_signed);
                out.condition[i].positive_coefficient = value_clamp(in.lPositiveCoefficient, range_signed);
                out.condition[i].negative_coefficient = value_clamp(in.lNegativeCoefficient, range_signed);
                /* testing shows that saturation values are not clamped, any out-of-range values becomes -1 */
                out.condition[i].positive_saturation = value_noclamp(in.dwPositiveSaturation, range_saturation);
                out.condition[i].negative_saturation = value_noclamp(in.dwNegativeSaturation, range_saturation);
                out.condition[i].dead_band = value_clamp(in.lDeadBand, range_saturation);
                out.condition_count = std::max<int>(out.condition_count, i + 1);
            }
            modified &= ~DIEP_TYPESPECIFICPARAMS;
        }
        else if (type == EffectType::constant_force)
        {
            out.constant_force.magnitude = value_clamp(src.constant_force->lMagnitude, range_signed);
            modified &= ~DIEP_TYPESPECIFICPARAMS;
        }
        else if (type == EffectType::ramp)
        {
            out.ramp_force.ramp_start = value_clamp(src.ramp_force->lStart, range_signed);
            out.ramp_force.ramp_end = value_clamp(src.ramp_force->lEnd, range_signed);
            modified &= ~DIEP_TYPESPECIFICPARAMS;
        }
    }

    if ((is_periodic(type) || type == EffectType::constant_force || type == EffectType::ramp) &&
        (src.flags & DIEP_ENVELOPE) && (modified & DIEP_ENVELOPE))
    {
        out.envelope.attack_level = value_clamp(src.envelope->dwAttackLevel, range_level);
        out.envelope.attack_time = value_us(src.envelope->dwAttackTime);
        out.envelope.fade_level = value_clamp(src.envelope->dwFadeLevel, range_level);
        out.envelope.fade_time = value_us(src.envelope->dwFadeTime);
        modified &= ~DIEP_ENVELOPE;
    }

    if (modified)
    {
        out.duration = value_us(params.dwDuration);
        out.gain_percent = value_clamp(params.dwGain, range_gain);
        out.start_delay = value_us(params.dwStartDelay);
        out.trigger_repeat_interval = value_us(params.dwTriggerRepeatInterval);

        std::vector<LONG> directions(std::max<DWORD>(params.cAxes, 1));
        DIEFFECT spherical{};
        spherical.rglDirection = directions.data();
        convert_directions_to_spherical(params, spherical);

        /* as far as the test cases go, directions are only written if either X or Y axes are enabled */
        if (is_axis_usage_enabled(params, HID_USAGE_GENERIC_X) || is_axis_usage_enabled(params, HID_USAGE_GENERIC_Y))
        {
            const size_t count = std::min<size_t>(src.direction_count, spherical.cAxes);
            for (size_t i = 0; i < count; ++i)
            {
                const DWORD angle = directions[i] + (i == 0 ? 9000 : 0);
                /* the direction slots are laid out in reverse order in the report */
                const size_t slot = src.direction_count - i - 1;
                if (slot < std::size(out.direction))
                    out.direction[slot] = clamp_to_physical(angle % 36000, range_direction);
            }
        }

        /* the usage of the trigger button is written, truncated to the 8 bits of the field */
        const BYTE trigger = static_cast<BYTE>(params.dwTriggerButton);
        out.trigger_button = trigger == 0xff ? 0 : trigger;
    }

    return modified;
}

} // namespace dinput_sdl
