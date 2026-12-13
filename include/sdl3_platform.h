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

/* the keyboard and the mouse (src/sdl3/sdl3_input.c), read by di_input.c in DirectInput's buffered shape */

/* the mouse taken (acquired) or given back; relative: raw movement records without a cursor (the full screen's
   DirectInput mouse: SDL3's relative mouse mode), else the cursor's position (sdl3_GetMousePos) */
void sdl3_InputMouse(int take, int relative);
/* the keyboard taken or given back: presses only while taken */
void sdl3_InputKeyboard(int take);
/* the next mouse record: ofs 0 / 4 / 8 x / y / wheel movement (data), 0xc / 0xd / 0xe left / right / middle button
   (data 0x80 pressed, 0 released); 0 when there is none */
int sdl3_ReadMouse(unsigned int *ofs, int *data);
/* the next key record: the DirectInput key code (DIK_*), pressed or released; 0 when there is none */
int sdl3_ReadKey(unsigned char *dik, int *down);
/* the cursor in the frame's coordinates (outside the frame too: negative, past its size) */
void sdl3_GetMousePos(int *x, int *y);
/* the cursor moved to a point of the frame (not in the relative mode) */
void sdl3_WarpMouse(int x, int y);
/* kb_Map_tbl's entry of a Windows-1252 character: its key's DirectInput code | 0x100 shift | 0x200 ctrl | 0x400 alt
   (AltGr), by the keyboard layout; 0xffff when no key types it */
unsigned short sdl3_KeyOfChar(unsigned char ch);

#endif
