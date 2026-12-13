/* sdl3_platform.h -- the game window and its message loop on SDL3 (src/sdl3/sdl3_platform.c; -Dsdl3, REA_SDL3,
   the TL only so far). The window's Win32 handle stays main_Window, so Direct3D 8, DirectInput, DirectSound and
   the rest of the game use it unchanged; SDL3's events are turned into calls of the game's own main_WindowProc.
   No SDL types here: main.c and sv.c include it without SDL's headers. */
#ifndef SDL3_PLATFORM_H
#define SDL3_PLATFORM_H

#include <windows.h>

/* initialises SDL3's video and creates the game window: a borderless always-on-top window for the full screen
   mode, else a captioned one, at (x, y), w x h (main_CreateWindow sizes it to the client area afterwards); its
   Win32 handle, 0 on failure */
HWND sdl3_CreateWindow(const char *title, int fullscreen, int x, int y, int w, int h);

/* destroys the window and shuts SDL3 down */
void sdl3_DestroyWindow(void);

/* sv_PumpMessages's loop: SDL3's events, the window closed sets main_QuitProgram, focus gained / lost is the
   game's WM_ACTIVATEAPP; returns 1 */
int sdl3_PumpEvents(void);

#endif
