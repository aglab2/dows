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
