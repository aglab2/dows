/*
 * Starts the dows input service (see docs/input-service-spec.md) for the dinput joystick backend,
 * implemented in sdl_joystick.cpp.
 */
#ifndef __DOWS_DINPUT_SDL_JOYSTICK_H
#define __DOWS_DINPUT_SDL_JOYSTICK_H

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the input service in the background, so that the first enumeration does not wait for it. */
void sdl_joystick_start(void);

#ifdef __cplusplus
}
#endif

#endif
