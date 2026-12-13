#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_haptic.h>
#include <SDL3/SDL_joystick.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dows::input {

using DeviceId = SDL_JoystickID;

struct Counts
{
    int axes = 0, buttons = 0, hats = 0;
};

struct DeviceInfo
{
    DeviceId id = 0;
    std::string name;
    std::string path;
    uint16_t vid = 0, pid = 0, version = 0;
    std::array<uint8_t, 16> guid{};
    SDL_JoystickType joystick_type = SDL_JOYSTICK_TYPE_UNKNOWN;
    std::optional<SDL_GamepadType> gamepad_type; /* engaged iff the device is a mapped gamepad */
    std::optional<Counts> counts;                /* engaged for gamepads, or after first activation */
    bool connected = true;

    bool is_gamepad() const { return gamepad_type.has_value(); }
};

enum class EffectType
{
    none,
    sine,
    constant_force,
    ramp
};

struct EffectParams
{
    EffectType effect_type = EffectType::none;
    uint16_t duration = 0; /* ms, 0xffff is infinite */
    uint16_t start_delay = 0;
    uint16_t trigger_button = 0xffff;
    uint16_t trigger_repeat_interval = 0;
    uint8_t gain_percent = 100;
    int32_t direction[2] = {0, 0}; /* spherical, 1/100 degree */
    struct
    {
        int16_t magnitude = 0, offset = 0;
        uint16_t phase = 0, period = 0; /* period in ms */
    } periodic;
    struct
    {
        int16_t magnitude = 0;
    } constant_force;
    struct
    {
        int16_t ramp_start = 0, ramp_end = 0;
    } ramp_force;
};

enum class EffectControl
{
    start,
    start_solo,
    stop
};

constexpr size_t MaxEffects = 256;

void start();
uint32_t generation();

std::vector<DeviceInfo> list();
std::optional<DeviceInfo> info(DeviceId);

using HotplugCallback = std::function<void(bool connected, const DeviceInfo &device)>;
uint64_t subscribe_hotplug(HotplugCallback callback);
void unsubscribe_hotplug(uint64_t token);

class Device
{
public:
    Device() = default;
    Device(Device &&) noexcept;
    Device &operator=(Device &&) noexcept;
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;
    ~Device();

    static Device acquire(DeviceId id);

    explicit operator bool() const { return impl_ != nullptr; }
    bool connected() const;
    SDL_Joystick *joystick() const;
    SDL_Gamepad *gamepad() const; // nullable!
    bool is_gamecube() const;

    void set_event(HANDLE event);

    void rumble(uint16_t low, uint16_t high, std::chrono::milliseconds duration);
    void rumble_stop();
    bool supports_rumble() const;

    bool effects_supported() const;
    uint32_t supported_effect_types() const; /* mask of 1 << EffectType */
    int haptic_axes() const;
    void effect_update(uint8_t index, const EffectParams &params);
    void effect_control(uint8_t index, EffectControl control, uint8_t iterations);
    void effect_destroy(uint8_t index);
    bool effect_playing(uint8_t index);
    void haptic_set_gain(uint8_t percent);

    struct Impl;

private:
    explicit Device(std::shared_ptr<Impl> impl);
    std::shared_ptr<Impl> impl_;
    uint64_t token_ = 0;
};

} // namespace dows::input
