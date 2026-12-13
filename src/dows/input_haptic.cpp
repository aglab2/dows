#include "input_internal.h"

#include <string.h>

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hid);

namespace dows::input {

void Device::Impl::haptic_close()
{
    if (haptic_) SDL_CloseHaptic(haptic_);
    haptic_ = nullptr;
    haptic_probed_ = false;
    effect_support_ = 0;
    rumble_ = RumbleBackend::none;
    haptic_effect_id_ = 0;
    memset(effect_ids_, 0, sizeof(effect_ids_));
}

void Device::Impl::haptic_ensure()
{
    if (haptic_probed_ || !open_) return;
    haptic_probed_ = true;
    effect_support_ = 0;
    rumble_ = RumbleBackend::none;

    if (SDL_IsJoystickHaptic(joystick_) && (haptic_ = SDL_OpenHapticFromJoystick(joystick_)))
        effect_support_ = SDL_GetHapticFeatures(haptic_);

    /* Priority: joystick rumble, then LEFTRIGHT effect, then haptic rumble. */
    if (SDL_RumbleJoystick(joystick_, 0, 0, 0)) /* zero-strength probe; stops nothing we started */
        rumble_ = RumbleBackend::joystick;
    else if (haptic_ && (effect_support_ & SDL_HAPTIC_LEFTRIGHT))
        rumble_ = RumbleBackend::haptic_leftright;
    else if (haptic_ && SDL_HapticRumbleSupported(haptic_) && SDL_InitHapticRumble(haptic_))
        rumble_ = RumbleBackend::haptic_rumble;
}

void Device::Impl::haptic_rumble(uint16_t low, uint16_t high, unsigned duration_ms)
{
    haptic_ensure();

    if (rumble_ == RumbleBackend::joystick)
        SDL_RumbleJoystick(joystick_, low, high, duration_ms);
    else if (rumble_ == RumbleBackend::haptic_leftright)
    {
        SDL_HapticEffect effect;

        memset(&effect, 0, sizeof(effect));
        effect.type = SDL_HAPTIC_LEFTRIGHT;
        effect.leftright.length = duration_ms;
        effect.leftright.large_magnitude = low;
        effect.leftright.small_magnitude = high;

        if (haptic_effect_id_ != 0) SDL_DestroyHapticEffect(haptic_, haptic_effect_id_);
        haptic_effect_id_ = SDL_CreateHapticEffect(haptic_, &effect);
        if (haptic_effect_id_ != 0) SDL_RunHapticEffect(haptic_, haptic_effect_id_, 1);
    }
    else if (rumble_ == RumbleBackend::haptic_rumble)
    {
        float magnitude = (low + high) / 2.0 / 32767.0;
        SDL_PlayHapticRumble(haptic_, magnitude, duration_ms);
    }
}

void Device::Impl::haptic_rumble_stop()
{
    haptic_ensure();
    if (rumble_ == RumbleBackend::joystick)
    {
        SDL_RumbleJoystick(joystick_, 0, 0, 0);
        SDL_RumbleJoystickTriggers(joystick_, 0, 0, 0);
    }
    else if (rumble_ == RumbleBackend::haptic_leftright) SDL_StopHapticEffects(haptic_);
    else if (rumble_ == RumbleBackend::haptic_rumble) SDL_StopHapticRumble(haptic_);
}

void Device::Impl::haptic_set_gain(uint8_t percent)
{
    haptic_ensure();
    if (haptic_) SDL_SetHapticGain(haptic_, percent);
}

void Device::Impl::haptic_effect_control(uint8_t index, EffectControl control, uint8_t iterations)
{
    haptic_ensure();
    if (!haptic_) return;
    int id = effect_ids_[index];
    if (id == 0) return;

    switch (control)
    {
    case EffectControl::start_solo:
        SDL_StopHapticEffects(haptic_);
        [[fallthrough]];
    case EffectControl::start:
        SDL_RunHapticEffect(haptic_, id, (iterations == 0xff ? SDL_HAPTIC_INFINITY : iterations));
        break;
    case EffectControl::stop: SDL_StopHapticEffect(haptic_, id); break;
    }
}

void Device::Impl::haptic_effect_destroy(uint8_t index)
{
    if (!haptic_ || effect_ids_[index] == 0) return;
    SDL_StopHapticEffect(haptic_, effect_ids_[index]);
    SDL_DestroyHapticEffect(haptic_, effect_ids_[index]);
    effect_ids_[index] = 0;
}

bool Device::Impl::haptic_effect_playing(uint8_t index)
{
    if (!haptic_ || effect_ids_[index] == 0) return false;
    if (!(effect_support_ & SDL_HAPTIC_STATUS)) return true;
    return SDL_GetHapticEffectStatus(haptic_, effect_ids_[index]);
}

bool Device::Impl::haptic_build_effect(const EffectParams &params, SDL_HapticEffect &effect)
{
    int32_t direction;

    effect = {};
    switch (params.effect_type)
    {
    case EffectType::none: return false;
    case EffectType::sine: effect.type = SDL_HAPTIC_SINE; break;
    case EffectType::constant_force: effect.type = SDL_HAPTIC_CONSTANT; break;
    case EffectType::ramp: effect.type = SDL_HAPTIC_RAMP; break;
    }

    /* The first direction we get from PID is in polar coordinate space, so we need to
     * remove 90 degrees to make it match SDL spherical coordinates. */
    direction = (params.direction[0] + 27000) % 36000;

    const Uint32 length = (params.duration == 0xffff ? SDL_HAPTIC_INFINITY : params.duration);

    switch (params.effect_type)
    {
    case EffectType::none: return false;

    case EffectType::sine:
        effect.periodic.length = length;
        effect.periodic.delay = params.start_delay;
        effect.periodic.button = params.trigger_button;
        effect.periodic.interval = params.trigger_repeat_interval;
        effect.periodic.direction.type = SDL_HAPTIC_SPHERICAL;
        effect.periodic.direction.dir[0] = direction;
        effect.periodic.direction.dir[1] = params.direction[1];
        effect.periodic.period = params.periodic.period;
        effect.periodic.magnitude = (params.periodic.magnitude * params.gain_percent) / 100;
        effect.periodic.offset = params.periodic.offset;
        effect.periodic.phase = params.periodic.phase;
        break;

    case EffectType::constant_force:
        effect.constant.length = length;
        effect.constant.delay = params.start_delay;
        effect.constant.button = params.trigger_button;
        effect.constant.interval = params.trigger_repeat_interval;
        effect.constant.direction.type = SDL_HAPTIC_SPHERICAL;
        effect.constant.direction.dir[0] = direction;
        effect.constant.direction.dir[1] = params.direction[1];
        effect.constant.level = (params.constant_force.magnitude * params.gain_percent) / 100;
        break;

    case EffectType::ramp:
        effect.ramp.length = params.duration;
        effect.ramp.delay = params.start_delay;
        effect.ramp.button = params.trigger_button;
        effect.ramp.interval = params.trigger_repeat_interval;
        effect.ramp.direction.type = SDL_HAPTIC_SPHERICAL;
        effect.ramp.direction.dir[0] = direction;
        effect.ramp.direction.dir[1] = params.direction[1];
        effect.ramp.start = (params.ramp_force.ramp_start * params.gain_percent) / 100;
        effect.ramp.end = (params.ramp_force.ramp_end * params.gain_percent) / 100;
        break;
    }

    return true;
}

void Device::Impl::haptic_effect_update(uint8_t index, const EffectParams &params)
{
    haptic_ensure();
    if (!haptic_) return;

    int id = effect_ids_[index];
    SDL_HapticEffect effect;
    if (!haptic_build_effect(params, effect)) return;

    if (id == 0) effect_ids_[index] = SDL_CreateHapticEffect(haptic_, &effect);
    else SDL_UpdateHapticEffect(haptic_, id, &effect);
}

} // namespace dows::input
