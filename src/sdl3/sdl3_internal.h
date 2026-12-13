/* sdl3_internal.h -- what the files of src/sdl3/ share (the game's units include sdl3_platform.h only). */
#ifndef SDL3_INTERNAL_H
#define SDL3_INTERNAL_H
#include <windows.h>
#include <SDL3/SDL.h>

extern SDL_Window *sdl3_Window; /* the game window (sdl3_CreateWindow) */
extern HWND sdl3_Hwnd;          /* its Win32 handle, the game's main_Window */

/* one event of SDL's queue as the game takes it: quit, focus (main_ActivateApp) */
void sdl3_HandleEvent(const SDL_Event *e);

/* an input event to the keyboard / mouse records (sdl3_input.c; sdl3_HandleEvent passes every event) */
void sdl3_InputEvent(const SDL_Event *e);

/* where the last frame went in the client area (empty before the first and after a movie) and its size */
void sdl3_GetFrame(RECT *r, int *w, int *h);

#endif
