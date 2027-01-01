#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <SDL3/SDL_audio.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace dows::audio {

struct Endpoint
{
    std::wstring id;
    SDL_AudioDeviceID device = 0;
};

enum class EndpointEvent
{
    added,
    removed,
};

using EndpointCallback = std::function<void(EndpointEvent, const Endpoint &)>;

std::vector<Endpoint> endpoints();
std::optional<Endpoint> find_endpoint(const std::wstring &id);

/* Callbacks run under the table lock, possibly on the input service thread:
 * they must not block or call back into this API */
uint64_t subscribe_endpoints(EndpointCallback callback);
void unsubscribe_endpoints(uint64_t token);

void refresh_endpoints();

} // namespace dows::audio
