/* sdl3_platform.h -- the game window and its event loop on SDL3 (src/sdl3/sdl3_platform.c). The window's Win32
   handle is main_Window, so Direct3D 8, DirectDraw, DirectInput, DirectSound and the game's own window calls use
   it as the original's window. No SDL types here: main.c and sv.c include it without SDL's headers. */
#ifndef SDL3_PLATFORM_H
#define SDL3_PLATFORM_H

#include <windows.h>

/* the message the sound drivers post to the window to be reacquired (sfx_ReacquireAll's, wparam the driver) */
#define SDL3_MSG_SFX_REACQUIRE 0x7e7

/* initialises SDL3's video and creates the game window: SDL3's borderless full screen window on the desktop's
   display mode for the full screen mode, else a captioned one at (x, y), w x h (main_CreateWindow sizes it to the
   client area afterwards); its Win32 handle, 0 on failure */
HWND sdl3_CreateWindow(const char *title, int fullscreen, int x, int y, int w, int h);

/* destroys the window and shuts SDL3 down */
void sdl3_DestroyWindow(void);

/* sv_PumpMessages: SDL3's events; the window closed sets main_QuitProgram, its focus gained / lost calls
   main_ActivateApp (the original's WM_ACTIVATEAPP); returns 1 */
int sdl3_PumpEvents(void);

/* where a w x h frame goes in the window's client area (dd_Flip's Present): as large as it fits with its shape kept,
   centred, the rest black bars (painted by the window); the whole client area when it is w x h (the windowed mode) */
void sdl3_GetPresentRect(int w, int h, RECT *dst);

/* the frame forgotten and the whole client area painted black (a movie's end) */
void sdl3_ClearFrame(void);

/* mov_Play: plays an MPEG-1 movie in the game window until its end, Space / Escape or the window closed; 0 when the
   file does not open as a movie (src/sdl3/sdl3_movie.c) */
int sdl3_PlayMovie(const char *file);

#endif
