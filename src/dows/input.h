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

/* Parameters of one haptic effect, in the units wine's PID layer used (see input_haptic.cpp). */
enum class EffectType
{
    none,
    sine,
    square,
    triangle,
    sawtooth_up,
    sawtooth_down,
    spring,
    damper,
    inertia,
    friction,
    constant_force,
    ramp,
    custom
};

struct EffectCondition
{
    int16_t center_point_offset = 0;
    int16_t positive_coefficient = 0;
    int16_t negative_coefficient = 0;
    uint16_t positive_saturation = 0;
    uint16_t negative_saturation = 0;
    uint16_t dead_band = 0;
};

struct EffectParams
{
    EffectType effect_type = EffectType::none;
    uint16_t duration = 0; /* ms, 0xffff is infinite */
    uint16_t start_delay = 0;
    uint16_t trigger_button = 0xffff;
    uint16_t trigger_repeat_interval = 0;
    uint8_t gain_percent = 100;
    int32_t direction[2] = {0, 0}; /* 1/100 degree, PID polar space */
    struct
    {
        uint16_t attack_level = 0, attack_time = 0, fade_level = 0, fade_time = 0;
    } envelope;
    struct
    {
        int16_t magnitude = 0, offset = 0;
        uint16_t phase = 0, period = 0;
    } periodic;
    struct
    {
        int16_t magnitude = 0;
    } constant_force;
    struct
    {
        int16_t ramp_start = 0, ramp_end = 0;
    } ramp_force;
    EffectCondition condition[3];
    int condition_count = 0;
};

enum class HapticControl
{
    enable_actuators,
    disable_actuators,
    stop_all,
    reset,
    pause,
    continue_
};

enum class EffectControl
{
    start,
    start_solo,
    stop
};

constexpr size_t MaxEffects = 256;

/* Starts the service in the background without waiting for the initial device scan. Every other
 * function starts it as needed and waits for the scan; call this early to hide the latency. */
void start();

/* Number bumped on every add/remove. */
uint32_t generation();

std::vector<DeviceInfo> list();
std::optional<DeviceInfo> info(DeviceId);

/* Optional event signalled on each device add/remove. */
void set_hotplug_event(HANDLE event);

/* An active device: move-only RAII reference. The destructor releases it (see spec §4).
 * An empty Device (default-constructed, moved-from, or a failed acquire()) is only valid for
 * operator bool, move and destruction. Every other member dereferences the handle and crashes
 * on an empty one, on purpose: calling it without checking operator bool is a bug. */
class Device
{
public:
    Device() = default;
    Device(Device &&) noexcept;
    Device &operator=(Device &&) noexcept;
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;
    ~Device();

    explicit operator bool() const { return impl_ != nullptr; }
    DeviceId id() const;
    bool connected() const;
    SDL_Joystick *joystick() const; /* valid while *this is alive */
    SDL_Gamepad *gamepad() const;   /* nullptr if unmapped */
    bool is_gamecube() const;
    Counts counts() const;

    /* signalled on every SDL event for this device and on removal */
    void set_event(HANDLE event);

    /* output: executed on the service thread */
    void rumble(uint16_t low, uint16_t high, std::chrono::milliseconds duration);
    void rumble_triggers(uint16_t left, uint16_t right, std::chrono::milliseconds duration);
    void rumble_stop();
    bool supports_rumble() const;

    /* haptic effects, mirror of the PID layer; blocks until executed */
    bool effects_supported() const;
    uint32_t supported_effect_types() const; /* mask of 1 << EffectType */
    int haptic_axes() const;
    void effect_update(uint8_t index, const EffectParams &params);
    void effect_control(uint8_t index, EffectControl control, uint8_t iterations);
    void effect_destroy(uint8_t index);
    bool effect_playing(uint8_t index);
    void haptic_control(HapticControl control);
    void haptic_set_gain(uint8_t percent);
    void haptic_set_autocenter(uint8_t percent);

    struct Impl; /* opaque, defined by the service */

private:
    friend Device acquire(DeviceId);
    std::shared_ptr<Impl> impl_;
    uint64_t token_ = 0;
};

/* Gamepad state helpers shared by the xinput and dinput views, so both agree on the GameCube
 * adapter remapping. The device must be an active mapped gamepad.
 * gamepad_button: the logical button state; on a GameCube adapter the digital triggers (MISC3/MISC4)
 * become left/right shoulder and Z (right shoulder) becomes back.
 * gamepad_axis: the axis in XUSB/GIP convention (the Y axes inverted, up is positive). */
bool gamepad_button(const Device &device, SDL_GamepadButton button);
int16_t gamepad_axis(const Device &device, SDL_GamepadAxis axis);

/* Empty Device on failure. */
Device acquire(DeviceId);

} // namespace dows::input
