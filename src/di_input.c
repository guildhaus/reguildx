/* di_input.c -- original file name unknown: see include/di_input.h. Names are ours.
   unit of rea 8cef7d5b (src/game/di_input.c); boundaries in decl/text.dcl

   The original read a DirectInput mouse and keyboard (the TL DirectInput 8, the exe 7): buffered records of 0x80
   each, the full screen's mouse exclusive (relative, no cursor) and its keyboard exclusive, the window's
   nonexclusive and in the background. The devices are SDL3's now (src/sdl3/sdl3_input.c): the same records
   (DirectInput's key codes, the mouse's axis / button offsets) from SDL3's events, the full screen's mouse in SDL3's
   relative mode, the window's cursor in the frame's coordinates. The game's logic on them is the original's. */
#include <stdio.h>
#include <stdarg.h>
#include <windows.h>
#include "di_input.h"
#include "sdl3_platform.h"
#include "tb.h"

int kb_Base = 0x200; /* 0x5f3234 */
int di_MaxX = 790;   /* 0x5f3238 mouse limits (as in the exe image) */
int di_MaxY = 599;   /* 0x5f323c */
int di_Absolute = 1; /* 0x5f3240 mouse position from GetCursorPos */
extern HWND di_Hwnd;
extern HINSTANCE di_InstData;
static int di_Open; /* di_Init .. di_Exit: the original's devices existed (0x1467360 / 0x14673cc not 0) */
unsigned int kb_RepeatTime = 0; /* 0x631098 */
int di_UnreadBss[5] = {
    0}; /* 0x63109c, no surviving instruction or pointer refers to it: data of functions /OPT:REF removed; size from the neighbours' addresses */
int di_MinX = 0;           /* 0x6310b0 */
int di_MinY = 0;           /* 0x6310b4 */
unsigned int di_Flags = 0; /* 0x6310b8 */
int di_GuiClick =
    0; /* 0x6310bc, set by the GUI (gfx.c) when a left click hit a control: the button release is then swallowed */
int di_Disabled = 0;   /* 0x6310c0 */
int di_SwapLR = 0;     /* 0x6310c4 */
int di_LDownTime = 0;  /* 0x6310c8 */
int di_RDownTime = 0;  /* 0x6310cc */
int di_MDownTime = 0;  /* 0x6310d0 */
int di_PressX = 0;     /* 0x6310d4 */
int di_PressY = 0;     /* 0x6310d8 */
int di_LClickTime = 0; /* 0x6310dc (.bss: 0 at start) */
union {
  int i;
  unsigned char b;
} kb_RepeatKey = {0};            /* 0x6310e0 */
HWND di_Hwnd;                    /* 0x146735c */
HINSTANCE di_InstData;              /* 0x1467364 */
DIMOUSEST dm_L;                  /* 0x1467380 */
DIMOUSEST dm_rS;                  /* 0x14673e0 */
DIMOUSEST diinput_Q_arr[32];              /* 0x1467440 */
unsigned short kb_Map_tbl[512];      /* 0x1467dc0 */
unsigned char kb_Down[512];      /* 0x14681c0 */
DIMOUSEST dm_P_rec;                  /* 0x14683c0 */
unsigned char dii_Last;           /* 0x1468410 */
unsigned char kb_Hit_str[512];   /* 0x1468420 */

/* 0x4104e0, fill kb_Map_tbl[256] with the key of every character: its DirectInput code | 0x100 shift | 0x200 ctrl |
   0x400 alt (AltGr), 0xffff when no key types it; always returns 1. The original asked VkKeyScan / MapVirtualKey,
   SDL3's keymap now (sdl3_KeyOfChar) */

int kb_BuildMap(void) {
  int i;

  for (i = 0; i < 256; i++)
    kb_Map_tbl[i] = sdl3_KeyOfChar((unsigned char)i);
  return 1;
}
/* 0x410560, keyboard scan code of a character with the shift / ctrl / alt modifiers; the numpad scan codes map to the main row ('0'..'9', '-' 0x2d, '+' 0x2b), 0 when no key matches */

unsigned char kb_FindKey(int shift, int ctrl, int alt, signed char code) {
  unsigned int v = code;
  int i;

  if (v == 0x52)
    return 0x30;
  if (v == 0x4f)
    return 0x31;
  if (v == 0x50)
    return 0x32;
  if (v == 0x51)
    return 0x33;
  if (v == 0x4b)
    return 0x34;
  if (v == 0x4c)
    return 0x35;
  if (v == 0x4d)
    return 0x36;
  if (v == 0x47)
    return 0x37;
  if (v == 0x48)
    return 0x38;
  if (v == 0x49)
    return 0x39;
  if (v == 0x4a)
    return 0x2d;
  if (v == 0x4e)
    return 0x2b;
  if (shift)
    v |= 0x100;
  if (ctrl)
    v |= 0x200;
  if (alt)
    v |= 0x400;
  for (i = 0; i < 256; i++) {
    if (kb_Map_tbl[i] == v)
      return i;
  }
  return 0;
}
/* 0x410610, set the mouse speed base (kb_Base = v + 0x100) */

void kb_SetBase(int v) { kb_Base = v + 0x100; }

#define di_A (&dm_L.ldown) /* 0x1467390 */
#define di_B (&dm_P_rec.ldown) /* 0x14683d0 */
#define di_C (&dm_rS.ldown) /* 0x14673f0 */

/* 0x410620, clear the button events (ldown / lhold / lclick / rup / rdown / rhold / rclick, not lextra) of dm_L, dm_P_rec and dm_rS */
void di_ClearButtons(void) {
  di_A[2] = 0;
  di_B[2] = 0;
  di_C[2] = 0;
  di_A[0] = 0;
  di_B[0] = 0;
  di_C[0] = 0;
  di_A[1] = 0;
  di_B[1] = 0;
  di_C[1] = 0;
  di_A[7] = 0;
  di_B[7] = 0;
  di_C[7] = 0;
  di_A[4] = 0;
  di_B[4] = 0;
  di_C[4] = 0;
  di_A[5] = 0;
  di_B[5] = 0;
  di_C[5] = 0;
  di_A[6] = 0;
  di_B[6] = 0;
  di_C[6] = 0;
}
/* 0x410690, clear the right-button event fields (rup / rdown / rhold / rclick) of dm_L, dm_P_rec and dm_rS */

void di_ClearAxes(void) {
  di_A[7] = 0;
  di_B[7] = 0;
  di_C[7] = 0;
  di_A[4] = 0;
  di_B[4] = 0;
  di_C[4] = 0;
  di_A[5] = 0;
  di_B[5] = 0;
  di_C[5] = 0;
  di_A[6] = 0;
  di_B[6] = 0;
  di_C[6] = 0;
}
/* 0x4106d0, format fmt and the HRESULT ("Error = %08x") into a local buffer; the original has no output call */

void di_Error(int unk, int hr, char *fmt, ...) {
  char buf[1024];
  char *p;
  va_list ap;

  va_start(ap, fmt);
  p = buf + wsprintf(buf, fmt, ap);
  wsprintf(p, "\n\nError = %08x", hr);
}
/* 0x410710, acquire (on) or unacquire the mouse; 0 when there is no device. The full screen's (di_Init's flags
   without 4) is SDL3's relative mouse while acquired */

int di_AcquireMouse(int on) {
  if (!di_Open)
    return 0;
  sdl3_InputMouse(on, (di_Flags & 4) == 0);
  return 1;
}
/* 0x410740, acquire (on) or unacquire the keyboard; 0 when there is no device */

int di_AcquireKeyboard(int on) {
  if (!di_Open)
    return 0;
  sdl3_InputKeyboard(on);
  return 1;
}
/* 0x410770, opens the mouse and the keyboard and acquires them, builds the character map; flags 1 the full screen
   (the original's exclusive keyboard), 2 the mouse in the background, 4 the mouse follows the cursor (the window).
   The original created DirectInput's devices with buffers of 0x80 records and the cooperative levels of the flags
   (the full screen's keyboard exclusive, which kept Alt+Tab from the system); SDL3's input has no setup of its
   own. Returns 1 */

int di_Init(HWND hwnd, HINSTANCE hinst, unsigned int flags) {
  di_InstData = hinst;
  di_Flags = flags;
  di_Hwnd = hwnd;
  di_Open = 1;
  di_AcquireMouse(1);
  dm_rS.x = 200;
  dm_rS.y = 200;
  dm_rS.z = 0;
  di_AcquireKeyboard(1);
  kb_BuildMap();
  return 1;
}
/* 0x410a50, unacquire and close the keyboard and the mouse, clear di_Hwnd */

void di_Exit(void) {
  di_Hwnd = 0;
  di_AcquireKeyboard(0);
  di_AcquireMouse(0);
  di_Open = 0;
}
/* 0x410ac0: button state machine (press timing, hold, double click) and event queue */

void di_UpdateButtons(void) {
  int i;
  int now = tb_Calls;

  if (di_Disabled)
    return;
  if (di_LDownTime != 0 && (now - di_LDownTime > 15 || dm_rS.x < di_PressX - 3 ||
                            dm_rS.x > di_PressX + 3 || dm_rS.y > di_PressY + 3 ||
                            dm_rS.y < di_PressY - 3)) {
    dm_rS.lhold = 1;
    di_LDownTime = 0;
    di_LClickTime = -1;
  }
  if (dm_rS.lup == 0 || di_GuiClick == 0) {
    if (dm_rS.ldown != 0 && di_LDownTime == 0) {
      di_LDownTime = now;
      di_PressX = dm_rS.x;
      di_PressY = dm_rS.y;
    }
    if (di_LClickTime != -1 && now - di_LClickTime > 40) {
      di_LDownTime = 0;
      di_LClickTime = -1;
    }
    if (dm_rS.lup != 0) {
      if (di_LClickTime == -1 || now - di_LClickTime >= 40) {
        di_LDownTime = 0;
        di_LClickTime = now;
        if (dm_rS.lhold != 0) {
          dm_rS.lup = 0;
          di_LClickTime = -1;
        }
        dm_rS.lhold = 0;
      } else {
        dm_rS.lextra = 1;
        dm_rS.lup = 0;
        di_LClickTime = -1;
        di_LDownTime = 0;
      }
    }
  } else {
    di_LDownTime = 0;
    di_GuiClick = 0;
    dm_rS.ldown = 0;
    dm_rS.lup = 0;
    di_LClickTime = -1;
    dm_rS.lhold = 0;
  }
  if (dm_rS.rdown != 0 && di_RDownTime == 0) {
    di_RDownTime = now;
    di_PressX = dm_rS.x;
    di_PressY = dm_rS.y;
  }
  if (di_RDownTime != 0) {
    if (dm_rS.rhold == 0 && dm_rS.rdown != 0) {
      if (now - di_RDownTime > 15) {
        di_RDownTime = 0;
        dm_rS.rhold = 1;
      }
      if (dm_rS.x < di_PressX - 3 || dm_rS.x > di_PressX + 3 ||
          dm_rS.y > di_PressY + 3 || dm_rS.y < di_PressY - 3) {
        di_RDownTime = 0;
        dm_rS.rhold = 1;
      }
    }
  }
  if (dm_rS.rup != 0) {
    if (dm_rS.rhold != 0) {
      dm_rS.rup = 0;
      dm_rS.rhold = 0;
      dm_rS.ldown = 0;
      dm_rS.lhold = 0;
    }
    di_RDownTime = 0;
  }
  if (dm_rS.mdown != 0 && di_MDownTime == 0) {
    di_MDownTime = now;
    di_PressX = dm_rS.x;
    di_PressY = dm_rS.y;
  }
  if (di_MDownTime != 0) {
    if (dm_rS.mhold == 0 && dm_rS.mdown != 0) {
      if (now - di_MDownTime > 15) {
        dm_rS.mhold = 1;
        di_MDownTime = 0;
      }
      if (dm_rS.x < di_PressX - 3 || dm_rS.x > di_PressX + 3 ||
          dm_rS.y > di_PressY + 3 || dm_rS.y < di_PressY - 3) {
        di_MDownTime = 0;
        dm_rS.mhold = 1;
      }
    }
  }
  if (dm_rS.mup != 0) {
    dm_rS.mup = 0;
    if (dm_rS.mhold != 0)
      dm_rS.mhold = 0;
    di_MDownTime = 0;
  }
  if ((dm_rS.lup != dm_P_rec.lup || dm_rS.ldown != dm_P_rec.ldown ||
       dm_rS.lhold != dm_P_rec.lhold || dm_rS.lextra != dm_P_rec.lextra ||
       dm_rS.rup != dm_P_rec.rup || dm_rS.rdown != dm_P_rec.rdown ||
       dm_rS.rhold != dm_P_rec.rhold || dm_rS.mup != dm_P_rec.mup ||
       dm_rS.mdown != dm_P_rec.mdown || dm_rS.mhold != dm_P_rec.mhold ||
       dm_rS.wup != dm_P_rec.wup || dm_rS.wdown != dm_P_rec.wdown)) {
    i = 31;
    while (diinput_Q_arr[i].valid == 0) {
      i--;
      if (i < 0) {
        i = 0;
        break;
      }
    }
    if (i < 31) {
      i++;
      diinput_Q_arr[i] = dm_rS;
      diinput_Q_arr[i].valid = 1;
    }
  }
  dm_P_rec = dm_rS;
}
/* 0x410ed0, with di_SwapLR set, exchange the left / right click and release flags of dm_rS */

void di_SwapButtons(void) {
  DIMOUSEST t;

  if (di_SwapLR != 0) {
    t = dm_rS;
    dm_rS.lup = dm_rS.rup;
    dm_rS.lclick = dm_rS.rclick;
    dm_rS.rclick = t.lclick;
    dm_rS.rup = t.lup;
  }
}
/* 0x410f20, drain the buffered mouse events into dm_rS (axes, wheel, buttons), clamp to the mouse limits, follow the cursor when di_Flags has bit 2, then di_UpdateButtons */

void di_PollMouse(void) {
  unsigned int ofs;
  int data;
  int px, py;
  int v;

  dm_rS.dx = 0;
  dm_rS.dy = 0;
  dm_rS.dz = 0;
  if (!di_Open)
    return;
  while (1) {
    dm_rS.lclick = 0;
    dm_rS.lup = 0;
    dm_rS.lextra = 0;
    dm_rS.rclick = 0;
    dm_rS.rup = 0;
    dm_rS.mclick = 0;
    dm_rS.mup = 0;
    dm_rS.wdown = 0;
    dm_rS.wup = 0;
    if (!sdl3_ReadMouse(&ofs, &data))
      break;
    switch (ofs) {
    case 0:
      dm_rS.dx = (int)((float)(kb_Base * 0.00390625f) * data);
      dm_rS.x += dm_rS.dx;
      break;
    case 4:
      dm_rS.dy = (int)((float)(kb_Base * 0.00390625f) * data);
      dm_rS.y += dm_rS.dy;
      break;
    case 8:
      v = (kb_Base * data) >> 8;
      if (v > 0)
        dm_rS.wup = 1;
      else if (v < 0)
        dm_rS.wdown = 1;
      dm_rS.z += v;
      dm_rS.dz = v;
      di_UpdateButtons();
      break;
    case 0xc:

      if (data & 0x80) {
        dm_rS.ldown = 1;
        dm_rS.lup = 0;
        if (dm_L.rhold == 0)
          dm_rS.lclick = 1;
        di_SwapButtons();
        di_UpdateButtons();
      }
      if ((data & 0x80) == 0) {
        dm_rS.lup = 1;
        dm_rS.ldown = 0;
        di_SwapButtons();
        di_UpdateButtons();
      }
      break;
    case 0xd:

      if (data & 0x80) {
        dm_rS.rdown = 1;
        dm_rS.rup = 0;
        dm_rS.rclick = 1;
        di_SwapButtons();
        di_UpdateButtons();
      }
      if ((data & 0x80) == 0) {
        dm_rS.rup = 1;
        dm_rS.rdown = 0;
        di_SwapButtons();
        di_UpdateButtons();
      }
      break;
    case 0xe:

      if (data & 0x80) {
        dm_rS.mdown = 1;
        dm_rS.mup = 0;
        dm_rS.mclick = 1;
        di_SwapButtons();
        di_UpdateButtons();
      }
      if ((data & 0x80) == 0) {
        dm_rS.mup = 1;
        dm_rS.mdown = 0;
        di_SwapButtons();
        di_UpdateButtons();
      }
      break;
    }
  }
  if (dm_rS.x < di_MinX)
    dm_rS.x = di_MinX;
  if (dm_rS.x > di_MaxX)
    dm_rS.x = di_MaxX;
  if (dm_rS.y < di_MinY)
    dm_rS.y = di_MinY;
  if (dm_rS.y > di_MaxY)
    dm_rS.y = di_MaxY;
  if (di_Flags & 4) {
    /* the original's GetCursorPos / ScreenToClient (the client area: the frame) */
    sdl3_GetMousePos(&px, &py);
    if (di_Absolute == 0) {
      dm_rS.x += px - dm_L.x;
      dm_rS.y += py - dm_L.y;
      sdl3_WarpMouse(dm_L.x, dm_L.y);
      di_UpdateButtons();
      return;
    }
    dm_rS.x = max(di_MinX, min(px, di_MaxX));
    dm_rS.y = max(di_MinY, min(py, di_MaxY));
  }
  di_UpdateButtons();
}
/* 0x4112e0, drain the buffered keyboard events into kb_Down / kb_Hit_str, remember the last key and repeat it while it is held */

void di_PollKeyboard(void) {
  unsigned char key;
  int down;

  dii_Last = 0;
  while (di_Open && sdl3_ReadKey(&key, &down)) {
    if (down) {
      if (di_Disabled == 0) {
        dii_Last = key;
        kb_Down[dii_Last] = 1;
      }
    } else if (di_Disabled == 0) {
      kb_Down[key] = 0;
      kb_Hit_str[key] = 1;
    }
  }
  if (dii_Last != 0) {
    kb_RepeatTime = tb_Calls + 9;
    kb_RepeatKey.b = dii_Last;
  }
  if (kb_RepeatKey.b != 0) {
    if (dii_Last == 0 && kb_Down[kb_RepeatKey.i & 0xff] != 0 &&
        tb_Calls > kb_RepeatTime + 5) {
      kb_RepeatTime = tb_Calls;
      dii_Last = kb_RepeatKey.b;
    }
    if (kb_Down[kb_RepeatKey.i & 0xff] == 0) {
      kb_RepeatKey.b = 0;
      kb_RepeatTime = 0x4e729fff;
    }
  }
}
/* 0x4113f0, set the mouse position in dm_P_rec, dm_rS and dm_L and on the cursor when not absolute (the original's
   SetCursorPos took the frame's point for the screen's; the cursor goes to the frame's point) */

void di_SetMousePos(int x, int y) {
  dm_P_rec.x = (short)x;
  dm_P_rec.y = (short)y;
  dm_rS.x = dm_P_rec.x;
  dm_rS.y = dm_P_rec.y;
  dm_L.x = dm_P_rec.x;
  dm_L.y = dm_P_rec.y;
  if (di_Absolute == 0)
    sdl3_WarpMouse(x, y);
}
/* 0x411440: latch the next queued mouse event into dm_L */

void di_GetMouse(void) {
  int i;

  if (di_Absolute != 0) {
    dm_L.x = dm_P_rec.x;
    dm_L.y = dm_P_rec.y;
    dm_L.z = dm_P_rec.z;
  }
  i = 0;
  dm_L.lup = 0;
  dm_L.lclick = 0;
  dm_L.rup = 0;
  dm_L.rclick = 0;
  dm_L.mup = 0;
  dm_L.mclick = 0;
  for (; i < 32; i++) {
    if (diinput_Q_arr[i].valid != 0) {
      dm_L.lup = diinput_Q_arr[i].lup;
      dm_L.ldown = diinput_Q_arr[i].ldown;
      dm_L.lhold = diinput_Q_arr[i].lhold;
      dm_L.lclick = diinput_Q_arr[i].lclick;
      dm_L.lextra = diinput_Q_arr[i].lextra;
      dm_L.rup = diinput_Q_arr[i].rup;
      dm_L.rdown = diinput_Q_arr[i].rdown;
      dm_L.rhold = diinput_Q_arr[i].rhold;
      dm_L.rclick = diinput_Q_arr[i].rclick;
      dm_L.mup = diinput_Q_arr[i].mup;
      dm_L.mdown = diinput_Q_arr[i].mdown;
      dm_L.mhold = diinput_Q_arr[i].mhold;
      dm_L.mclick = diinput_Q_arr[i].mclick;
      dm_L.wup = diinput_Q_arr[i].wup;
      dm_L.wdown = diinput_Q_arr[i].wdown;
      dm_L.dx = diinput_Q_arr[i].dx;
      dm_L.dy = diinput_Q_arr[i].dy;
      dm_L.dz = diinput_Q_arr[i].dz;
      diinput_Q_arr[i].valid = 0;
      di_PollKeyboard();
      return;
    }
  }
  di_PollKeyboard();
}
/* 0x4115b0, clear the click / button events selected by mask in dm_L and dm_P_rec (left and right swapped when di_SwapLR) */

void di_ClearEvents(unsigned char mask) {
  if (di_SwapLR != 0) {
    if (mask & 1) {
      dm_L.rclick = 0;
      dm_P_rec.rclick = 0;
    }
    if (mask & 2) {
      dm_L.rup = 0;
      dm_P_rec.rup = 0;
    }
    if (mask & 4) {
      dm_L.rdown = 0;
      dm_P_rec.rdown = 0;
    }
    if (mask & 8) {
      dm_L.lclick = 0;
      dm_P_rec.lclick = 0;
    }
    if (mask & 0x10) {
      dm_L.lup = 0;
      dm_P_rec.lup = 0;
    }
    if (mask & 0x20) {
      dm_L.ldown = 0;
      dm_P_rec.ldown = 0;
    }
  } else {
    if (mask & 1) {
      dm_L.lclick = 0;
      dm_P_rec.lclick = 0;
    }
    if (mask & 2) {
      dm_L.lup = 0;
      dm_P_rec.lup = 0;
    }
    if (mask & 4) {
      dm_L.ldown = 0;
      dm_P_rec.ldown = 0;
    }
    if (mask & 8) {
      dm_L.rclick = 0;
      dm_P_rec.rclick = 0;
    }
    if (mask & 0x10) {
      dm_L.rup = 0;
      dm_P_rec.rup = 0;
    }
    if (mask & 0x20) {
      dm_L.rdown = 0;
      dm_P_rec.rdown = 0;
    }
  }
}
