/* sdl3_internal.h -- what the files of src/sdl3/ share (the game's units include sdl3_platform.h only). */
#ifndef SDL3_INTERNAL_H
#define SDL3_INTERNAL_H
#include <windows.h>
#include <SDL3/SDL.h>

extern SDL_Window *sdl3_Window; /* the game window (sdl3_CreateWindow) */
extern HWND sdl3_Hwnd;          /* its Win32 handle, the game's main_Window */

/* one event of SDL's queue as the game takes it: quit, focus (main_ActivateApp) */
void sdl3_HandleEvent(const SDL_Event *e);

#endif
