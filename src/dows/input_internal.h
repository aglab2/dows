#pragma once

#include "input.h"

#include <SDL3/SDL_haptic.h>

#include <SDL3/SDL_events.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace dows::input {

enum class RumbleBackend : uint8_t
{
    none,
    joystick,         /* SDL_RumbleJoystick / SDL_RumbleJoystickTriggers */
    haptic_leftright, /* SDL_HAPTIC_LEFTRIGHT effect on the haptic device */
    haptic_rumble,    /* SDL_PlayHapticRumble on the haptic device */
};

constexpr uint32_t SupportPhysical = SDL_HAPTIC_CONSTANT | SDL_HAPTIC_RAMP | SDL_HAPTIC_SINE;

struct Device::Impl
{
    explicit Impl(DeviceInfo info) : info_(std::move(info)) {}

    const DeviceInfo &info() const { return info_; }
    bool connected() const { return info_.connected; }
    void mark_disconnected() { info_.connected = false; }
    int refs() const { return refs_; }
    void add_ref() { ++refs_; }
    void drop_ref() { --refs_; }

    bool open() const { return open_; }
    SDL_Joystick *joystick() const { return joystick_; }
    SDL_Gamepad *gamepad() const { return gamepad_; }
    bool gamecube() const { return gamecube_; }

    SDL_Haptic *haptic() const { return haptic_; }
    uint32_t effect_support() const { return effect_support_; }
    RumbleBackend rumble() const { return rumble_; }

    void set_event(uint64_t token, HANDLE event);

    void signal_events();

    void device_open();
    void device_close();
    void device_reconcile();

    void haptic_close();
    void haptic_ensure();
    void haptic_rumble(uint16_t low, uint16_t high, unsigned duration_ms);
    void haptic_rumble_stop();
    void haptic_set_gain(uint8_t percent);
    void haptic_effect_update(uint8_t index, const EffectParams &params);
    void haptic_effect_control(uint8_t index, EffectControl control, uint8_t iterations);
    void haptic_effect_destroy(uint8_t index);
    bool haptic_effect_playing(uint8_t index);

    static bool haptic_build_effect(const EffectParams &params, SDL_HapticEffect &effect);

private:
    DeviceInfo info_;
    int refs_ = 0;

    bool open_ = false;
    SDL_Joystick *joystick_ = nullptr;
    SDL_Gamepad *gamepad_ = nullptr;
    bool gamecube_ = false;
    Counts counts_;

    SDL_Haptic *haptic_ = nullptr;
    bool haptic_probed_ = false;
    uint32_t effect_support_ = 0;
    RumbleBackend rumble_ = RumbleBackend::none;
    int haptic_effect_id_ = 0;
    int effect_ids_[MaxEffects] = {};

    std::mutex events_mutex_;
    std::map<uint64_t, HANDLE> events_;
};

class Service
{
public:
    static Service &instance();

    void start();
    void run(std::function<void()> fn);
    void post(std::function<void()> fn);

    uint32_t generation();
    std::vector<DeviceInfo> list();
    std::optional<DeviceInfo> info(DeviceId id);

    uint64_t subscribe_hotplug(HotplugCallback callback);
    void unsubscribe_hotplug(uint64_t token);

    std::shared_ptr<Device::Impl> find(DeviceId id);
    void prune(DeviceId id);
    void record_counts(const DeviceInfo &info, const Counts &counts);
    bool ref(Device::Impl &impl);
    void unref(Device::Impl &impl);
    bool connected(const Device::Impl &impl);
    bool referenced(const Device::Impl &impl);

private:
    Service() = default;

    void spawn();
    void wait_ready();
    void main_loop();
    /* announce is false for the initial scan: devices that were there before anyone subscribed
     * do not count as arrivals */
    void add_device(DeviceId id, bool announce);
    void remove_device(DeviceId id);
    void handle_event(const SDL_Event &event);
    void drain_commands();
    void notify_hotplug(bool connected, const DeviceInfo &info);

    DeviceInfo snapshot(const Device::Impl &impl);

    std::mutex mutex_;
    std::map<DeviceId, std::shared_ptr<Device::Impl>> table_;
    std::map<std::array<uint8_t, 16>, Counts> counts_cache_;
    std::atomic<uint32_t> generation_{0};

    /* held while the callbacks run, so unsubscribe can wait for them */
    std::mutex hotplug_mutex_;
    std::map<uint64_t, HotplugCallback> hotplug_callbacks_;
    uint64_t next_hotplug_token_ = 1;

    std::mutex command_mutex_;
    std::deque<std::function<void()>> commands_;
    Uint32 command_event_ = 0;

    std::once_flag spawned_;
    std::atomic<bool> service_ready_{false};
    std::atomic<std::thread::id> thread_id_{};
    std::mutex ready_mutex_;
    std::condition_variable ready_cv_;
    bool ready_ = false;
};

} // namespace dows::input
