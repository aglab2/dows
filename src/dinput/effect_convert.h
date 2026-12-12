/*
 * DirectInput effect -> dows input service effect conversion (units of the former HID PID layer).
 */
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "dinput.h"

#include <span>

#include "../dows/input.h"

namespace dinput_sdl {

/* The DirectInput side of one effect: what the application set and which parts changed. */
struct EffectSource
{
    dows::input::EffectType type = dows::input::EffectType::none;
    DWORD modified = 0, flags = 0;
    const DIEFFECT *params = nullptr;
    const DIPERIODIC *periodic = nullptr;
    std::span<const DICONDITION> condition;
    const DICONSTANTFORCE *constant_force = nullptr;
    const DIRAMPFORCE *ramp_force = nullptr;
    const DIENVELOPE *envelope = nullptr;
    unsigned int direction_count = 0;
};

/* Updates the parts of `out` that changed. Returns the modification bits left unhandled. */
DWORD convert_effect(dows::input::EffectParams &out, const EffectSource &src);

/* Converts the direction of `in` to the coordinate system selected by out.dwFlags. */
void convert_directions(const DIEFFECT &in, DIEFFECT &out);
void convert_directions_to_spherical(const DIEFFECT &in, DIEFFECT &out);

} // namespace dinput_sdl
