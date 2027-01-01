#ifndef __DOWS_H
#define __DOWS_H

#include <stdint.h>

#include <windef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Initializes dows for the executable 'module' (its &__ImageBase) and runs fn.
 * Call it from main() and do not use any of the Win32 API before fn is entered.
 *
 * On macOS fn runs in a secondary thread, the main one is left for Cocoa. There this
 * function never returns: the process exits with the result of fn. */
int dows_run_main( HMODULE module, int (*fn)( int argc, char **argv ), int argc, char **argv );

/* Translates the id of a playback endpoint to the SDL_AudioDeviceID to open it with.
 *
 * endpoint_id is the string from IMMDevice::GetId. It stays the same when the device is
 * connected again, so it is the one to save. Devices with the same name get " (2)", " (3)"
 * in the order they were connected, these can swap after a reconnect or a restart.
 *
 * The result is only valid for the current connection of the device: a returning device gets
 * a new one. Do not save it, call this function before every open. SDL does not reuse it for
 * another device, so if the device is lost before the open, the open fails.
 *
 * Returns 0 if the endpoint is unknown or not connected. Treat it as an error: FAudio takes 0
 * as the default device. To open the default device do not call this function.
 *
 * endpoint_id must not be NULL. Can be called from any thread. */
uint32_t dows_audio_endpoint_sdl_id( const WCHAR *endpoint_id );

#ifdef __cplusplus
}
#endif

#endif /* __DOWS_H */
