#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "dinput.h"

#include "../dows/input.h"

namespace dinput_sdl {

struct EffectSource
{
    dows::input::EffectType type = dows::input::EffectType::none;
    DWORD modified = 0;
    const DIEFFECT *params = nullptr;
    const DIPERIODIC *periodic = nullptr;
    const DICONSTANTFORCE *constant_force = nullptr;
    const DIRAMPFORCE *ramp_force = nullptr;
    unsigned int direction_count = 0;
};

// return modified flags for DIEP_*
DWORD convert_effect(dows::input::EffectParams &out, const EffectSource &src);

} // namespace dinput_sdl
