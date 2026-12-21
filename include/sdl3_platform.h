/* sdl3_platform.h -- the game window and its event loop on SDL3 (src/sdl3/sdl3_platform.c). The window's Win32
   handle is main_Window, which Direct3D 8, DirectDraw and the game's own window calls use. No SDL
   types here: main.c and sv.c include it without SDL's headers. */
#ifndef SDL3_PLATFORM_H
#define SDL3_PLATFORM_H

#include <windows.h>

/* the message the sound drivers post to the window to be reacquired (sfx_ReacquireAll's, wparam the driver) */
#define SDL3_MSG_SFX_REACQUIRE 0x7e7

/* initialises SDL3's video and creates the game window: SDL3's borderless full screen window on the desktop's
   display mode for the full screen mode, else a captioned one at (x, y), w x h (main_CreateWindow sizes it to the
   client area afterwards); minimized: shown minimised and not activated (MINIMIZED, main_CreateWindow); its Win32
   handle, 0 on failure */
HWND sdl3_CreateWindow(const char *title, int fullscreen, int minimized, int x, int y, int w, int h);

/* destroys the window and shuts SDL3 down */
void sdl3_DestroyWindow(void);

/* sv_PumpMessages: SDL3's events; the window closed sets main_QuitProgram, its focus gained / lost calls
   main_ActivateApp; returns 1 */
int sdl3_PumpEvents(void);

/* where a w x h frame goes in the window's client area (dd_Flip's Present): as large as it fits with its shape kept,
   centred, the rest black bars (painted by the window); the whole client area when it is w x h (the windowed mode).
   dd_Flip scales the frame into it sharply (point sampled to a whole multiple, then bilinear down) */
void sdl3_GetPresentRect(int w, int h, RECT *dst);

/* the frame forgotten and the whole client area painted black (a movie's end) */
void sdl3_ClearFrame(void);

/* mov_Play: plays an MPEG-1 movie in the game window until its end, Space / Escape or the window closed; 0 when the
   file does not open as a movie (src/sdl3/sdl3_movie.c) */
int sdl3_PlayMovie(const char *file);

/* the sound (src/sdl3/sdl3_sound.c), sfx.c's outputs, samples and streams: a mixer per output, each on an SDL3
   audio stream of the default playback device. Volumes 0..127 (linear), pans 0..127 (64 centred), loop counts 0
   for ever, else the number of plays. A sample plays a WAV or MP3 file image from memory (decoded when it is set), a
   stream a WAV or MP3 file, decoded while it plays. */

struct SDL3SOUND;  /* an output */
struct SDL3SAMPLE; /* a sample of an output */
struct SDL3STREAM; /* a stream of an output */

/* the statuses of a sample or stream (the values the game tests) */
#define SDL3_SOUND_DONE 2    /* not started, or played to its end */
#define SDL3_SOUND_PLAYING 4
#define SDL3_SOUND_STOPPED 8 /* stopped or paused where it is */

/* SDL3's audio started / shut down (every output closed first) */
int sdl3_SoundStartup(void);
void sdl3_SoundShutdown(void);
/* an output mixing at rate Hz (stereo), playing; NULL when there is no playback device */
struct SDL3SOUND *sdl3_SoundOpen(int rate);
/* closes the output with its samples and streams */
void sdl3_SoundClose(struct SDL3SOUND *out);
/* the output's volume, which scales its samples' and streams' */
void sdl3_SoundSetVolume(struct SDL3SOUND *out, int vol);
/* the output paused (the game inactive) or playing again; 0 when it cannot be resumed */
int sdl3_SoundPause(struct SDL3SOUND *out, int pause);

/* a sample of the output (done, without a file); NULL when out of memory */
struct SDL3SAMPLE *sdl3_SampleAlloc(struct SDL3SOUND *out);
void sdl3_SampleRelease(struct SDL3SAMPLE *s);
/* the sample's file dropped and its volume, pan and loop count back to 127, 64 and 1 */
void sdl3_SampleInit(struct SDL3SAMPLE *s);
/* the sample's file: an image of size bytes, a WAV (PCM, ADPCM) or an MP3 by type's extension (".wav" / ".mp3");
   decoded at once, the image not kept. 0 when it does not decode */
int sdl3_SampleSetFile(struct SDL3SAMPLE *s, const char *type, const void *image, int size);
/* played from its start */
void sdl3_SampleStart(struct SDL3SAMPLE *s);
/* playing on where it was stopped (from its start when done) */
void sdl3_SampleResume(struct SDL3SAMPLE *s);
/* ended: done */
void sdl3_SampleEnd(struct SDL3SAMPLE *s);
void sdl3_SampleSetVolume(struct SDL3SAMPLE *s, int vol);
void sdl3_SampleSetPan(struct SDL3SAMPLE *s, int pan);
void sdl3_SampleSetLoopCount(struct SDL3SAMPLE *s, int count);
int sdl3_SampleStatus(struct SDL3SAMPLE *s);

/* a stream of the output on a file (a WAV or an MP3 by its extension, the game's ANSI path), stopped at its
   start; NULL when the file does not open or decode */
struct SDL3STREAM *sdl3_StreamOpen(struct SDL3SOUND *out, const char *file);
void sdl3_StreamClose(struct SDL3STREAM *st);
/* played from its start */
void sdl3_StreamStart(struct SDL3STREAM *st);
/* paused where it is (pause != 0) or playing on from there */
void sdl3_StreamPause(struct SDL3STREAM *st, int pause);
void sdl3_StreamSetVolume(struct SDL3STREAM *st, int vol);
void sdl3_StreamSetLoopCount(struct SDL3STREAM *st, int count);
/* moved to ms from the start (played to its end: stopped there) */
void sdl3_StreamSetPos(struct SDL3STREAM *st, int ms);
int sdl3_StreamStatus(struct SDL3STREAM *st);
/* where it plays and how long it is, in ms */
int sdl3_StreamPos(struct SDL3STREAM *st);
int sdl3_StreamLength(struct SDL3STREAM *st);

/* the keyboard and the mouse (src/sdl3/sdl3_input.c), read by di_input.c as buffered records */

/* the mouse taken (acquired) or given back; relative: raw movement records without a cursor (the full screen's
   mouse: SDL3's relative mouse mode), else the cursor's position (sdl3_GetMousePos) */
void sdl3_InputMouse(int take, int relative);
/* the keyboard taken or given back: presses only while taken */
void sdl3_InputKeyboard(int take);
/* the next mouse record: ofs 0 / 4 / 8 x / y / wheel movement (data), 0xc / 0xd / 0xe left / right / middle button
   (data 0x80 pressed, 0 released); 0 when there is none */
int sdl3_ReadMouse(unsigned int *ofs, int *data);
/* the next key record: the DIK scan code, pressed or released; 0 when there is none */
int sdl3_ReadKey(unsigned char *dik, int *down);
/* the cursor in the frame's coordinates (outside the frame too: negative, past its size) */
void sdl3_GetMousePos(int *x, int *y);
/* the cursor moved to a point of the frame (not in the relative mode) */
void sdl3_WarpMouse(int x, int y);
/* kb_Map_tbl's entry of a Windows-1252 character: its key's DIK scan code | 0x100 shift | 0x200 ctrl | 0x400 alt
   (AltGr), by the keyboard layout; 0xffff when no key types it */
unsigned short sdl3_KeyOfChar(unsigned char ch);

#endif
