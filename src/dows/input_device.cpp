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
    const DeviceId id = info_.id;
    SDL_Joystick *js = SDL_OpenJoystick(id);
    SDL_Gamepad *pad = nullptr;

    if (!js)
    {
        WARN("unable to open sdl device %u: %s\n", (unsigned)id, SDL_GetError());
        return;
    }
    if (info_.is_gamepad() && !(pad = SDL_OpenGamepad(id)))
        WARN("unable to open sdl gamepad %u: %s\n", (unsigned)id, SDL_GetError());

    joystick_ = js;
    gamepad_ = pad;
    /* Do some guesswork for the gamecube adapter... */
    gamecube_ = pad && SDL_GetGamepadType(pad) == SDL_GAMEPAD_TYPE_GAMECUBE &&
                SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_MISC3) &&
                SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_MISC4) &&
                !SDL_GamepadHasButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);

    counts_ = {SDL_GetNumJoystickAxes(js), SDL_GetNumJoystickButtons(js), SDL_GetNumJoystickHats(js)};
    if (!pad) Service::instance().record_counts(info_, counts_);
    open_ = true;
    TRACE("opened device %u, %d axes %d buttons %d hats\n", (unsigned)id, counts_.axes, counts_.buttons,
          counts_.hats);
}

void Device::Impl::device_close()
{
    haptic_rumble_stop();
    haptic_close();
    if (gamepad_) SDL_CloseGamepad(gamepad_);
    if (joystick_) SDL_CloseJoystick(joystick_);
    gamepad_ = nullptr;
    joystick_ = nullptr;
    gamecube_ = false;
    open_ = false;
    TRACE("closed device %u\n", (unsigned)info_.id);
}

void Device::Impl::device_reconcile()
{
    Service &service = Service::instance();
    const bool want = service.referenced(*this);
    if (want && !open_) device_open();
    else if (!want && open_) device_close();
    if (!want) service.prune(info_.id);
}

void Device::Impl::set_event(uint64_t token, HANDLE event)
{
    std::lock_guard<std::mutex> lock(events_mutex_);
    if (event) events_[token] = event;
    else events_.erase(token);
}

void Device::Impl::signal_events()
{
    std::lock_guard<std::mutex> lock(events_mutex_);
    for (auto &entry : events_) SetEvent(entry.second);
}

/* ---- Device -------------------------------------------------------------------------------- */

Device Device::acquire(DeviceId id)
{
    Service &service = Service::instance();
    std::shared_ptr<Device::Impl> impl;

    impl = service.find(id);
    if (!impl) return {};
    if (!service.ref(*impl)) return {};

    service.run([&] { impl->device_reconcile(); });

    if (!impl->open())
    {
        service.unref(*impl);
        service.post([impl] { impl->device_reconcile(); });
        return {};
    }

    return Device(std::move(impl));
}

Device::Device(std::shared_ptr<Impl> impl) : impl_(std::move(impl)), token_(next_token++) {}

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

bool Device::connected() const
{
    return Service::instance().connected(*impl_);
}

SDL_Joystick *Device::joystick() const { return impl_->joystick(); }
SDL_Gamepad *Device::gamepad() const { return impl_->gamepad(); }
bool Device::is_gamecube() const { return impl_->gamecube(); }

void Device::set_event(HANDLE event)
{
    impl_->set_event(token_, event);
}

/* ---- output -------------------------------------------------------------------------------- */

void Device::rumble(uint16_t low, uint16_t high, std::chrono::milliseconds duration)
{
    Service::instance().post([impl = impl_, low, high, ms = (unsigned)duration.count()] {
        if (impl->open()) impl->haptic_rumble(low, high, ms);
    });
}

void Device::rumble_stop()
{
    Service::instance().post([impl = impl_] {
        if (impl->open()) impl->haptic_rumble_stop();
    });
}

bool Device::supports_rumble() const
{
    bool ret = false;
    Service::instance().run([&] {
        if (!impl_->open()) return;
        impl_->haptic_ensure();
        ret = impl_->rumble() != RumbleBackend::none;
    });
    return ret;
}

bool Device::effects_supported() const
{
    bool ret = false;
    Service::instance().run([&] {
        if (!impl_->open()) return;
        impl_->haptic_ensure();
        ret = impl_->haptic() && (impl_->effect_support() & SupportPhysical);
    });
    return ret;
}

uint32_t Device::supported_effect_types() const
{
    uint32_t mask = 0;
    Service::instance().run([&] {
        if (!impl_->open()) return;
        impl_->haptic_ensure();
        const uint32_t s = impl_->effect_support();
        auto set = [&](EffectType t, uint32_t flag) { if (s & flag) mask |= 1u << (unsigned)t; };
        set(EffectType::sine, SDL_HAPTIC_SINE);
        set(EffectType::constant_force, SDL_HAPTIC_CONSTANT);
        set(EffectType::ramp, SDL_HAPTIC_RAMP);
    });
    return mask;
}

int Device::haptic_axes() const
{
    int axes = 2;
    Service::instance().run([&] {
        if (!impl_->open()) return;
        impl_->haptic_ensure();
        if (impl_->haptic() && (axes = SDL_GetNumHapticAxes(impl_->haptic())) < 0) axes = 2;
    });
    return axes;
}

void Device::effect_update(uint8_t index, const EffectParams &params)
{
    Service::instance().post([impl = impl_, index, params] {
        if (impl->open()) impl->haptic_effect_update(index, params);
    });
}

void Device::effect_control(uint8_t index, EffectControl control, uint8_t iterations)
{
    Service::instance().post([impl = impl_, index, control, iterations] {
        if (impl->open()) impl->haptic_effect_control(index, control, iterations);
    });
}

void Device::effect_destroy(uint8_t index)
{
    Service::instance().post([impl = impl_, index] {
        if (impl->open()) impl->haptic_effect_destroy(index);
    });
}

bool Device::effect_playing(uint8_t index)
{
    bool ret = false;
    Service::instance().run([&] {
        if (impl_->open()) ret = impl_->haptic_effect_playing(index);
    });
    return ret;
}

void Device::haptic_set_gain(uint8_t percent)
{
    Service::instance().post([impl = impl_, percent] {
        if (impl->open()) impl->haptic_set_gain(percent);
    });
}

} // namespace dows::input
