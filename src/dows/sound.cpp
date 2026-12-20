#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdlib.h>
#include <wchar.h>

#include <mutex>
#include <string>

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_timer.h>

#include "windef.h"
#include "winbase.h"
#include "mmsystem.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(winmm);

namespace {

std::mutex g_mutex;
SDL_AudioStream *g_stream = nullptr;

void stop_current_locked()
{
    if (g_stream) {
        SDL_DestroyAudioStream(g_stream);
        g_stream = nullptr;
    }
}

} // namespace

extern "C" void dows_sound_init()
{
    SDL_InitSubSystem(SDL_INIT_AUDIO);
}

extern "C" BOOL WINAPI PlaySoundW(LPCWSTR sound, HMODULE, DWORD flags)
{
    std::unique_lock<std::mutex> lock(g_mutex);

    if (!sound) {
        stop_current_locked();
        return TRUE;
    }

    if (flags & (SND_MEMORY | SND_RESOURCE)) {
        abort();
    }
    if ((flags & SND_ALIAS) && !(flags & SND_FILENAME))
        abort();

    if ((flags & SND_NOSTOP) && g_stream && SDL_GetAudioStreamQueued(g_stream) > 0)
        return FALSE;

    size_t len = wcstombs(nullptr, sound, 0);
    if (len == (size_t)-1) return FALSE;
    std::string path(len, '\0');
    wcstombs(path.data(), sound, len + 1);

    SDL_AudioSpec spec;
    Uint8 *buf = nullptr;
    Uint32 buflen = 0;
    if (!SDL_LoadWAV(path.c_str(), &spec, &buf, &buflen)) {
        WARN("cannot load %s: %s\n", path.c_str(), SDL_GetError());
        return FALSE;
    }

    stop_current_locked();
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!stream) {
        WARN("cannot open audio stream: %s\n", SDL_GetError());
        SDL_free(buf);
        return FALSE;
    }

    bool ok = SDL_PutAudioStreamData(stream, buf, (int)buflen)
           && SDL_FlushAudioStream(stream)
           && SDL_ResumeAudioStreamDevice(stream);
    SDL_free(buf);
    if (!ok) {
        SDL_DestroyAudioStream(stream);
        return FALSE;
    }

    if (flags & SND_ASYNC) {
        g_stream = stream;
        return TRUE;
    }

    abort();
}
