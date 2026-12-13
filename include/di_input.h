/* di_input.h -- the game's mouse and keyboard state (di_input.c). */
#ifndef DI_INPUT_H
#define DI_INPUT_H

#include <windows.h>
#include "dik.h"

/* dm_rS the current state, dm_L the one the game reads (di_GetMouse), dm_P_rec the previous one, diinput_Q_arr
   the event queue */
typedef struct {
  short x, y, z;
  short dx, dy, dz;
  int lup, ldown, lhold, lclick, lextra; /* left button */
  int rup, rdown, rhold, rclick;         /* right button */
  int mup, mdown, mhold, mclick;         /* middle button */
  int wdown, wup;                        /* wheel */
  int valid;                             /* queue entry in use */
} DIMOUSEST;

#define DI_SPEED_ONE 256 /* di_MouseSpeed of 1.0: the mouse moves as the device reports */
extern int di_MouseSpeed; /* in 1/256 */
extern int di_SwapLR; /* left and right buttons swapped */
extern unsigned short kb_Map_tbl[512];
extern DIMOUSEST dm_L;
extern DIMOUSEST dm_rS;
extern DIMOUSEST dm_P_rec;
extern DIMOUSEST diinput_Q_arr[32];
/* the key codes are DIK scan codes (dik.h): kb_Down / kb_Hit_str are indexed by them */
extern unsigned char kb_Down[512];
extern unsigned char kb_Hit_str[512];
extern volatile int tb_Calls;

#include "reg.h"
int kb_BuildMap(void);
unsigned char kb_FindKey(int shift, int ctrl, int alt, signed char code);
void di_SetMouseSpeed(int offset); /* di_MouseSpeed = 1.0 + offset / 256 */
void di_ClearButtons(void);
void di_ClearAxes(void);
void di_Error(int unk, int hr, char *fmt, ...);
int di_AcquireMouse(int on);
int di_AcquireKeyboard(int on);
int di_Init(HWND hwnd, HINSTANCE hinst, unsigned int flags); /* flags 1 full screen, 2 mouse background, 4 cursor */
void di_Exit(void);
void di_UpdateButtons(void);
void di_SwapButtons(void);
void di_PollMouse(void);
void di_PollKeyboard(void);
void di_SetMousePos(int x, int y);
void di_GetMouse(void);
void di_ClearEvents(unsigned char mask);

extern int di_Absolute;
extern unsigned char dii_Last; /* the DIK scan code of the last key pressed, 0 for none */
extern int di_GuiClick;
extern int di_MaxY;
extern int di_MinY;

#endif
