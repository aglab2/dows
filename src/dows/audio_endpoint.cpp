#include "audio_endpoint.h"

#include <dows.h>

#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <utility>

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(mmdevapi);

namespace dows::audio {

namespace {

std::wstring widen(const char *text)
{
    int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (size <= 1) return {};
    std::wstring out(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out.data(), size);
    out.resize(size - 1);
    return out;
}

class Table
{
public:
    static Table &instance()
    {
        static Table *table = new Table;
        return *table;
    }

    void refresh()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        refresh_locked();
    }

    std::vector<Endpoint> list()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        refresh_locked();
        std::vector<Endpoint> out;
        for (auto &[id, endpoint] : by_id_) out.push_back(*endpoint);
        return out;
    }

    uint64_t subscribe(EndpointCallback callback)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        refresh_locked();
        callbacks_.emplace(next_token_, std::move(callback));
        return next_token_++;
    }

    void unsubscribe(uint64_t token)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callbacks_.erase(token);
    }

private:
    void refresh_locked()
    {
        int count = 0;
        std::unique_ptr<SDL_AudioDeviceID, decltype(&SDL_free)> devices(SDL_GetAudioPlaybackDevices(&count), SDL_free);
        std::set<SDL_AudioDeviceID> present(devices.get(), devices.get() + (devices ? count : 0));

        for (auto it = by_device_.begin(); it != by_device_.end();)
        {
            auto [device, endpoint] = *it;
            if (present.count(device))
            {
                ++it;
                continue;
            }
            TRACE("lost %s, sdl id %u\n", debugstr_w(endpoint->id.c_str()), device);
            it = by_device_.erase(it);
            by_id_.erase(endpoint->id);
            notify(EndpointEvent::removed, *endpoint);
        }

        for (SDL_AudioDeviceID device : present)
        {
            if (by_device_.count(device)) continue;
            if (const char *name = SDL_GetAudioDeviceName(device)) connect(device, widen(name));
        }
    }

    /* Devices sharing a name are numbered: "name", "name (2)", ... */
    void connect(SDL_AudioDeviceID device, const std::wstring &name)
    {
        std::wstring id = name;
        for (int n = 2; by_id_.count(id); n++) id = name + L" (" + std::to_wstring(n) + L")";

        auto endpoint = std::make_shared<Endpoint>(Endpoint{id, device});
        by_id_[id] = endpoint;
        by_device_[device] = endpoint;
        TRACE("added %s, sdl id %u\n", debugstr_w(id.c_str()), device);
        notify(EndpointEvent::added, *endpoint);
    }

    void notify(EndpointEvent event, const Endpoint &endpoint)
    {
        for (auto &callback : callbacks_) callback.second(event, endpoint);
    }

    /* held while the callbacks run, so unsubscribe can wait for them */
    std::mutex mutex_;
    std::map<std::wstring, std::shared_ptr<Endpoint>> by_id_;
    std::map<SDL_AudioDeviceID, std::shared_ptr<Endpoint>> by_device_;
    std::map<uint64_t, EndpointCallback> callbacks_;
    uint64_t next_token_ = 1;
};

} // namespace

std::vector<Endpoint> endpoints()
{
    return Table::instance().list();
}

std::optional<Endpoint> find_endpoint(const std::wstring &id)
{
    for (auto &endpoint : endpoints())
        if (endpoint.id == id) return endpoint;
    return std::nullopt;
}

uint64_t subscribe_endpoints(EndpointCallback callback)
{
    return Table::instance().subscribe(std::move(callback));
}

void unsubscribe_endpoints(uint64_t token)
{
    Table::instance().unsubscribe(token);
}

void refresh_endpoints()
{
    Table::instance().refresh();
}

} // namespace dows::audio

extern "C" uint32_t dows_audio_endpoint_sdl_id(const WCHAR *endpoint_id)
{
    auto endpoint = dows::audio::find_endpoint(endpoint_id);
    return endpoint ? endpoint->device : 0;
}
