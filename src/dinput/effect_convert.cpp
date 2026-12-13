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
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

#include "hidusage.h"

namespace dinput_sdl {

using dows::input::EffectParams;
using dows::input::EffectType;

namespace {

constexpr DWORD direction_flags = DIEFF_CARTESIAN | DIEFF_POLAR | DIEFF_SPHERICAL;

struct Range
{
    LONG log_min, log_max, phy_min, phy_max;
};

constexpr Range range_gain{0, 100, 0, 10000};
constexpr Range range_magnitude{0, 0x7fff, 0, 10000};
constexpr Range range_signed{-32768, 32767, -10000, 10000};
constexpr Range range_phase{0, 35900, 0, 35900};
constexpr Range range_direction{0, 35900, 0, 35900};
constexpr Range range_time{0, 0x7fff, 0, 0};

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

// durations are microseconds in DirectInput, milliseconds in the report
LONG value_us(LONG value)
{
    if (static_cast<DWORD>(value) == INFINITE) return range_time.phy_min - 1;
    return scale_to_logical(value / 1000, range_time);
}

bool is_axis_usage_enabled(const DIEFFECT &params, USHORT usage)
{
    return std::any_of(params.rgdwAxes, params.rgdwAxes + params.cAxes,
                       [usage](DWORD axis) { return LOWORD(axis) == usage; });
}

void convert_directions_to_spherical(const DIEFFECT &in, DIEFFECT &out)
{
    const DWORD flags = in.dwFlags & direction_flags;

    if (flags & (DIEFF_POLAR | DIEFF_SPHERICAL))
        abort();
    if (!flags) return;

    for (DWORD i = 1; i < in.cAxes; ++i)
    {
        double tmp = in.rglDirection[0];
        for (DWORD j = 1; j < i; ++j)
            tmp = std::hypot(tmp, static_cast<double>(in.rglDirection[j]));

        tmp = std::atan2(static_cast<double>(in.rglDirection[i]), tmp);
        out.rglDirection[i - 1] = tmp * 18000 / std::numbers::pi;
        if (out.rglDirection[i - 1] < 0)
            out.rglDirection[i - 1] += 36000;
    }
    if (in.cAxes) out.rglDirection[in.cAxes - 1] = 0;
    out.cAxes = in.cAxes;
}

} // namespace

DWORD convert_effect(EffectParams &out, const EffectSource &src)
{
    const DIEFFECT &params = *src.params;
    DWORD modified = src.modified;
    const EffectType type = src.type;

    out.effect_type = type;

    if (modified & DIEP_TYPESPECIFICPARAMS)
    {
        if (type == EffectType::sine)
        {
            out.periodic.magnitude = value_clamp(src.periodic->dwMagnitude, range_magnitude);
            out.periodic.period = value_us(src.periodic->dwPeriod);
            out.periodic.phase = value_clamp(src.periodic->dwPhase, range_phase);
            out.periodic.offset = value_clamp(src.periodic->lOffset, range_signed);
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

        if (is_axis_usage_enabled(params, HID_USAGE_GENERIC_X) || is_axis_usage_enabled(params, HID_USAGE_GENERIC_Y))
        {
            const size_t count = std::min<size_t>(src.direction_count, spherical.cAxes);
            for (size_t i = 0; i < count; ++i)
            {
                const DWORD angle = directions[i] + (i == 0 ? 9000 : 0);
                const size_t slot = src.direction_count - i - 1;
                if (slot < std::size(out.direction))
                    out.direction[slot] = clamp_to_physical(angle % 36000, range_direction);
            }
        }

        const BYTE trigger = static_cast<BYTE>(params.dwTriggerButton);
        out.trigger_button = trigger == 0xff ? 0 : trigger;
    }

    return modified;
}

} // namespace dinput_sdl
