/* Internal declarations shared by the input service translation units. */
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

/* Which API delivers simple rumble for a device. Kept separate from SDL's SDL_HAPTIC_* feature mask
 * so that SDL adding new feature bits can never collide with our state. */
enum class RumbleBackend : uint8_t
{
    none,
    joystick,        /* SDL_RumbleJoystick / SDL_RumbleJoystickTriggers */
    haptic_leftright, /* SDL_HAPTIC_LEFTRIGHT effect on the haptic device */
    haptic_rumble,   /* SDL_PlayHapticRumble on the haptic device */
};

/* Only SDL's own feature bits, referenced by name; never OR anything of ours into this mask. */
constexpr uint32_t SupportPhysical = SDL_HAPTIC_CONSTANT | SDL_HAPTIC_RAMP | SDL_HAPTIC_SINE | SDL_HAPTIC_TRIANGLE |
                                     SDL_HAPTIC_SAWTOOTHUP | SDL_HAPTIC_SAWTOOTHDOWN | SDL_HAPTIC_SPRING |
                                     SDL_HAPTIC_DAMPER | SDL_HAPTIC_INERTIA | SDL_HAPTIC_FRICTION | SDL_HAPTIC_CUSTOM;

/* One device table entry; also the shared state behind every Device handle. */
struct Device::Impl
{
    /* protected by the Service table lock; access through Service methods */
    DeviceInfo info;
    int refs = 0;

    /* written on the service thread under the Service table lock; stable while refs > 0 */
    bool open = false;
    SDL_Joystick *joystick = nullptr;
    SDL_Gamepad *gamepad = nullptr;
    bool gamecube = false;
    Counts counts;

    /* service thread only (see input_haptic.cpp) */
    SDL_Haptic *haptic = nullptr;
    bool haptic_probed = false;
    uint32_t effect_support = 0;             /* SDL_GetHapticFeatures() result, SDL bits only */
    RumbleBackend rumble = RumbleBackend::none;
    int haptic_effect_id = 0;
    int effect_ids[MaxEffects] = {};

    /* event delivery */
    std::mutex events_mutex;
    std::map<uint64_t, HANDLE> events;

    /* input_device.cpp: service-thread lifecycle. Service thread, mutex not held. */
    void device_open();
    void device_close();
    void device_reconcile();
    /* Signals every registered event of this device. Service thread. */
    void signal_events();
    /* input_haptic.cpp: service-thread haptic code. */
    void haptic_close();
    void haptic_ensure();
    void haptic_rumble(uint16_t low, uint16_t high, unsigned duration_ms);
    void haptic_rumble_triggers(uint16_t left, uint16_t right, unsigned duration_ms);
    void haptic_rumble_stop();
    void haptic_control(HapticControl control);
    void haptic_set_gain(uint8_t percent);
    void haptic_set_autocenter(uint8_t percent);
    void haptic_effect_update(uint8_t index, const EffectParams &params);
    void haptic_effect_control(uint8_t index, EffectControl control, uint8_t iterations);
    void haptic_effect_destroy(uint8_t index);
    bool haptic_effect_playing(uint8_t index);
    /* The EffectParams -> SDL_HapticEffect mapping alone (false when the effect cannot be played). */
    static bool haptic_build_effect(const EffectParams &params, SDL_HapticEffect &effect);
};

/* The input service: device table, SDL event thread and command queue. A single instance that is
 * never destroyed. Its state is private and guarded by one lock that never leaves this class, so
 * callers cannot hold it across a call that takes it again. */
class Service
{
public:
    static Service &instance();

    /* Starts the service thread if it is not running yet. */
    void start();
    /* Runs fn on the service thread and waits for it (inline when already there). */
    void run(std::function<void()> fn);
    /* Queues fn on the service thread without waiting (inline when already there). */
    void post(std::function<void()> fn);

    /* Public API backing. */
    uint32_t generation();
    std::vector<DeviceInfo> list();
    std::optional<DeviceInfo> info(DeviceId id);
    void set_hotplug_event(HANDLE event);

    /* Table access for Device handles. Each call takes the lock itself. */
    std::shared_ptr<Device::Impl> find(DeviceId id);
    /* Drops a disconnected, unreferenced entry from the table. */
    void prune(DeviceId id);
    void record_counts(const DeviceInfo &info, const Counts &counts);
    /* Takes a reference; false when the device is disconnected. */
    bool ref(Device::Impl &impl);
    void unref(Device::Impl &impl);
    bool connected(const Device::Impl &impl);
    bool referenced(const Device::Impl &impl);

private:
    Service() = default;

    void ensure_started();
    void spawn();
    void main_loop();
    void add_device(DeviceId id);
    void remove_device(DeviceId id);
    void handle_event(const SDL_Event &event);
    void drain_commands();
    void notify_hotplug();
    /* Caller holds mutex_. */
    DeviceInfo snapshot(const Device::Impl &impl);

    std::mutex mutex_;
    std::map<DeviceId, std::shared_ptr<Device::Impl>> table_;
    std::map<std::array<uint8_t, 16>, Counts> counts_cache_;
    std::atomic<uint32_t> generation_{0};

    std::mutex hotplug_mutex_;
    HANDLE hotplug_event_ = nullptr;

    std::mutex command_mutex_;
    std::deque<std::function<void()>> commands_;
    Uint32 command_event_ = 0;

    std::once_flag spawned_;
    std::atomic<bool> service_ready_{false};
    std::thread::id thread_id_;
    std::mutex ready_mutex_;
    std::condition_variable ready_cv_;
    bool ready_ = false;
};

} // namespace dows::input
