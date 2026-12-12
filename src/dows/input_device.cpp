#include "input_internal.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(hid);

namespace dows::input {

namespace {

std::atomic<uint64_t> next_token{1};

} // namespace

/* ---- service thread lifecycle -------------------------------------------------------------- */

void Device::Impl::device_open()
{
    const DeviceId id = info.id;
    SDL_Joystick *js = SDL_OpenJoystick(id);
    SDL_Gamepad *pad = nullptr;

    if (!js)
    {
        WARN("unable to open sdl device %u: %s\n", (unsigned)id, SDL_GetError());
        return;
    }
    if (info.is_gamepad() && !(pad = SDL_OpenGamepad(id)))
        WARN("unable to open sdl gamepad %u: %s\n", (unsigned)id, SDL_GetError());

    joystick = js;
    gamepad = pad;
    /* Do some guesswork for the gamecube adapter... */
    gamecube = pad && SDL_GetGamepadType(pad) == SDL_GAMEPAD_TYPE_GAMECUBE &&
               SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_MISC3) &&
               SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_MISC4) &&
               !SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);

    counts = {SDL_GetNumJoystickAxes(js), SDL_GetNumJoystickButtons(js), SDL_GetNumJoystickHats(js)};
    if (!pad) Service::instance().record_counts(info, counts);
    open = true;
    TRACE("opened device %u, %d axes %d buttons %d hats\n", (unsigned)id, counts.axes, counts.buttons,
          counts.hats);
}

void Device::Impl::device_close()
{
    haptic_close();
    if (gamepad) SDL_CloseGamepad(gamepad);
    if (joystick) SDL_CloseJoystick(joystick);
    gamepad = nullptr;
    joystick = nullptr;
    gamecube = false;
    open = false;
    TRACE("closed device %u\n", (unsigned)info.id);
}

void Device::Impl::device_reconcile()
{
    Service &service = Service::instance();
    const bool want = service.referenced(*this);
    if (want && !open) device_open();
    else if (!want && open) device_close();
    if (!want) service.prune(info.id);
}

/* ---- Device -------------------------------------------------------------------------------- */

Device acquire(DeviceId id)
{
    Service &service = Service::instance();
    std::shared_ptr<Device::Impl> impl;

    service.run([] {}); /* make sure the service is up and the table is populated */
    impl = service.find(id);
    if (!impl) return {};
    if (!service.ref(*impl)) return {};

    service.run([&] { impl->device_reconcile(); });

    if (!impl->open)
    {
        service.unref(*impl);
        service.post([impl] { impl->device_reconcile(); });
        return {};
    }

    Device device;
    device.impl_ = impl;
    device.token_ = next_token++;
    return device;
}

Device::Device(Device &&other) noexcept : impl_(std::move(other.impl_)), token_(other.token_)
{
    other.token_ = 0;
}

Device &Device::operator=(Device &&other) noexcept
{
    if (this != &other)
    {
        this->~Device();
        impl_ = std::move(other.impl_);
        token_ = other.token_;
        other.token_ = 0;
    }
    return *this;
}

Device::~Device()
{
    if (!impl_) return;
    set_event(nullptr);
    Service &service = Service::instance();
    service.unref(*impl_);
    service.post([impl = impl_] { impl->device_reconcile(); });
    impl_.reset();
}

DeviceId Device::id() const { return impl_->info.id; }

bool Device::connected() const
{
    return Service::instance().connected(*impl_);
}

SDL_Joystick *Device::joystick() const { return impl_->joystick; }
SDL_Gamepad *Device::gamepad() const { return impl_->gamepad; }
bool Device::is_gamecube() const { return impl_->gamecube; }
Counts Device::counts() const { return impl_->counts; }

void Device::set_event(HANDLE event)
{
    std::lock_guard<std::mutex> lock(impl_->events_mutex);
    if (event) impl_->events[token_] = event;
    else impl_->events.erase(token_);
}

bool gamepad_button(const Device &device, SDL_GamepadButton button)
{
    SDL_Gamepad *gamepad = device.gamepad();
    if (!gamepad) return false;

    if (device.is_gamecube())
    {
        /* 'Fun' remapping to handle GC controllers. For 'XInput' we would like to actually see the
         * triggers as buttons, yet it is impossible to do because MISC* buttons are dropped.
         * Move MISC* on triggers, move Right Shoulder (aka Z) to Back. */
        switch (button)
        {
        case SDL_GAMEPAD_BUTTON_BACK:
            return SDL_GetGamepadButton(gamepad, button) || SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
            return SDL_GetGamepadButton(gamepad, button) || SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_MISC3);
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_MISC4);
        default: break;
        }
    }
    return SDL_GetGamepadButton(gamepad, button);
}

int16_t gamepad_axis(const Device &device, SDL_GamepadAxis axis)
{
    SDL_Gamepad *gamepad = device.gamepad();
    if (!gamepad) return 0;
    int value = SDL_GetGamepadAxis(gamepad, axis);
    if (axis == SDL_GAMEPAD_AXIS_LEFTY || axis == SDL_GAMEPAD_AXIS_RIGHTY) value = -value - 1; /* match XUSB / GIP protocol */
    return value;
}

/* ---- output -------------------------------------------------------------------------------- */

void Device::rumble(uint16_t low, uint16_t high, std::chrono::milliseconds duration)
{
    Service::instance().post([impl = impl_, low, high, ms = (unsigned)duration.count()] {
        if (impl->open) impl->haptic_rumble(low, high, ms);
    });
}

void Device::rumble_triggers(uint16_t left, uint16_t right, std::chrono::milliseconds duration)
{
    Service::instance().post([impl = impl_, left, right, ms = (unsigned)duration.count()] {
        if (impl->open) impl->haptic_rumble_triggers(left, right, ms);
    });
}

void Device::rumble_stop()
{
    Service::instance().post([impl = impl_] {
        if (impl->open) impl->haptic_rumble_stop();
    });
}

bool Device::supports_rumble() const
{
    bool ret = false;
    Service::instance().run([&] {
        if (!impl_->open) return;
        impl_->haptic_ensure();
        ret = impl_->rumble != RumbleBackend::none;
    });
    return ret;
}

bool Device::effects_supported() const
{
    bool ret = false;
    Service::instance().run([&] {
        if (!impl_->open) return;
        impl_->haptic_ensure();
        ret = impl_->haptic && (impl_->effect_support & SupportPhysical);
    });
    return ret;
}

uint32_t Device::supported_effect_types() const
{
    uint32_t mask = 0;
    Service::instance().run([&] {
        if (!impl_->open) return;
        impl_->haptic_ensure();
        const uint32_t s = impl_->effect_support;
        auto set = [&](EffectType t, uint32_t flag) { if (s & flag) mask |= 1u << (unsigned)t; };
        set(EffectType::sine, SDL_HAPTIC_SINE);
        set(EffectType::triangle, SDL_HAPTIC_TRIANGLE);
        set(EffectType::sawtooth_up, SDL_HAPTIC_SAWTOOTHUP);
        set(EffectType::sawtooth_down, SDL_HAPTIC_SAWTOOTHDOWN);
        set(EffectType::spring, SDL_HAPTIC_SPRING);
        set(EffectType::damper, SDL_HAPTIC_DAMPER);
        set(EffectType::inertia, SDL_HAPTIC_INERTIA);
        set(EffectType::friction, SDL_HAPTIC_FRICTION);
        set(EffectType::constant_force, SDL_HAPTIC_CONSTANT);
        set(EffectType::ramp, SDL_HAPTIC_RAMP);
    });
    return mask;
}

int Device::haptic_axes() const
{
    int axes = 2;
    Service::instance().run([&] {
        if (!impl_->open) return;
        impl_->haptic_ensure();
        if (impl_->haptic && (axes = SDL_GetNumHapticAxes(impl_->haptic)) < 0) axes = 2;
    });
    return axes;
}

void Device::effect_update(uint8_t index, const EffectParams &params)
{
    Service::instance().post([impl = impl_, index, params] {
        if (impl->open) impl->haptic_effect_update(index, params);
    });
}

void Device::effect_control(uint8_t index, EffectControl control, uint8_t iterations)
{
    Service::instance().post([impl = impl_, index, control, iterations] {
        if (impl->open) impl->haptic_effect_control(index, control, iterations);
    });
}

void Device::effect_destroy(uint8_t index)
{
    Service::instance().post([impl = impl_, index] {
        if (impl->open) impl->haptic_effect_destroy(index);
    });
}

bool Device::effect_playing(uint8_t index)
{
    bool ret = false;
    Service::instance().run([&] {
        if (impl_->open) ret = impl_->haptic_effect_playing(index);
    });
    return ret;
}

void Device::haptic_control(HapticControl control)
{
    Service::instance().post([impl = impl_, control] {
        if (impl->open) impl->haptic_control(control);
    });
}

void Device::haptic_set_gain(uint8_t percent)
{
    Service::instance().post([impl = impl_, percent] {
        if (impl->open) impl->haptic_set_gain(percent);
    });
}

void Device::haptic_set_autocenter(uint8_t percent)
{
    Service::instance().post([impl = impl_, percent] {
        if (impl->open) impl->haptic_set_autocenter(percent);
    });
}

} // namespace dows::input
