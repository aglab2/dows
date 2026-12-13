#include "input_internal.h"

#include <string.h>

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hid);

namespace dows::input {

void Device::Impl::haptic_close()
{
    if (haptic) SDL_CloseHaptic(haptic);
    haptic = nullptr;
    haptic_probed = false;
    effect_support = 0;
    rumble = RumbleBackend::none;
    haptic_effect_id = 0;
    memset(effect_ids, 0, sizeof(effect_ids));
}

void Device::Impl::haptic_ensure()
{
    if (haptic_probed || !open) return;
    haptic_probed = true;
    effect_support = 0;
    rumble = RumbleBackend::none;

    if (SDL_IsJoystickHaptic(joystick) && (haptic = SDL_OpenHapticFromJoystick(joystick)))
        effect_support = SDL_GetHapticFeatures(haptic);

    /* Priority: joystick rumble, then LEFTRIGHT effect, then haptic rumble. */
    if (SDL_RumbleJoystick(joystick, 0, 0, 0)) /* zero-strength probe; stops nothing we started */
        rumble = RumbleBackend::joystick;
    else if (haptic && (effect_support & SDL_HAPTIC_LEFTRIGHT))
        rumble = RumbleBackend::haptic_leftright;
    else if (haptic && SDL_HapticRumbleSupported(haptic) && SDL_InitHapticRumble(haptic))
        rumble = RumbleBackend::haptic_rumble;
}

void Device::Impl::haptic_rumble(uint16_t low, uint16_t high, unsigned duration_ms)
{
    haptic_ensure();

    if (rumble == RumbleBackend::joystick)
        SDL_RumbleJoystick(joystick, low, high, duration_ms);
    else if (rumble == RumbleBackend::haptic_leftright)
    {
        SDL_HapticEffect effect;

        memset(&effect, 0, sizeof(effect));
        effect.type = SDL_HAPTIC_LEFTRIGHT;
        effect.leftright.length = duration_ms;
        effect.leftright.large_magnitude = low;
        effect.leftright.small_magnitude = high;

        if (haptic_effect_id != 0) SDL_DestroyHapticEffect(haptic, haptic_effect_id);
        haptic_effect_id = SDL_CreateHapticEffect(haptic, &effect);
        if (haptic_effect_id != 0) SDL_RunHapticEffect(haptic, haptic_effect_id, 1);
    }
    else if (rumble == RumbleBackend::haptic_rumble)
    {
        float magnitude = (low + high) / 2.0 / 32767.0;
        SDL_PlayHapticRumble(haptic, magnitude, duration_ms);
    }
}

void Device::Impl::haptic_rumble_triggers(uint16_t left, uint16_t right, unsigned duration_ms)
{
    haptic_ensure();
    if (rumble == RumbleBackend::joystick)
        SDL_RumbleJoystickTriggers(joystick, left, right, duration_ms);
}

void Device::Impl::haptic_rumble_stop()
{
    haptic_ensure();
    if (rumble == RumbleBackend::joystick)
    {
        SDL_RumbleJoystick(joystick, 0, 0, 0);
        SDL_RumbleJoystickTriggers(joystick, 0, 0, 0);
    }
    else if (rumble == RumbleBackend::haptic_leftright) SDL_StopHapticEffects(haptic);
    else if (rumble == RumbleBackend::haptic_rumble) SDL_StopHapticRumble(haptic);
}

void Device::Impl::haptic_set_gain(uint8_t percent)
{
    haptic_ensure();
    if (haptic) SDL_SetHapticGain(haptic, percent);
}

void Device::Impl::haptic_set_autocenter(uint8_t percent)
{
    haptic_ensure();
    if (haptic) SDL_SetHapticAutocenter(haptic, percent);
}

void Device::Impl::haptic_effect_control(uint8_t index, EffectControl control, uint8_t iterations)
{
    haptic_ensure();
    if (!haptic) return;
    int id = effect_ids[index];
    if (id == 0) return;

    switch (control)
    {
    case EffectControl::start_solo:
        SDL_StopHapticEffects(haptic);
        [[fallthrough]];
    case EffectControl::start:
        SDL_RunHapticEffect(haptic, id, (iterations == 0xff ? SDL_HAPTIC_INFINITY : iterations));
        break;
    case EffectControl::stop: SDL_StopHapticEffect(haptic, id); break;
    }
}

void Device::Impl::haptic_effect_destroy(uint8_t index)
{
    if (!haptic || effect_ids[index] == 0) return;
    SDL_StopHapticEffect(haptic, effect_ids[index]);
    SDL_DestroyHapticEffect(haptic, effect_ids[index]);
    effect_ids[index] = 0;
}

bool Device::Impl::haptic_effect_playing(uint8_t index)
{
    if (!haptic || effect_ids[index] == 0) return false;
    if (!(effect_support & SDL_HAPTIC_STATUS)) return true;
    return SDL_GetHapticEffectStatus(haptic, effect_ids[index]);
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
     * remove 90° to make it match SDL spherical coordinates. */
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

    /* According to the SDL documentation, ramp effect doesn't support SDL_HAPTIC_INFINITY. */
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
    if (!haptic) return;

    int id = effect_ids[index];
    SDL_HapticEffect effect;
    if (!haptic_build_effect(params, effect)) return;

    if (id == 0) effect_ids[index] = SDL_CreateHapticEffect(haptic, &effect);
    else SDL_UpdateHapticEffect(haptic, id, &effect);
}

} // namespace dows::input
