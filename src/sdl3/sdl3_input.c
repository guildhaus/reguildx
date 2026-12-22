/* sdl3_input.c -- the keyboard and the mouse on SDL3, read by di_input.c.

   di_input.c keeps the game's input logic (the button timing, the event queue, the key repeat) and reads buffered
   records from here:
   - keys: the DIK scan code (the PC's set 1 scan code, 0x80 for the extended keys) of SDL's scan code, pressed or
     released. A key held repeats in di_input.c, not here (SDL's repeats are dropped)
   - the mouse: DIMOFS_X / _Y / _Z (0, 4, 8) with a movement, DIMOFS_BUTTON0..2 (0xc..0xe) with 0x80 pressed or 0
     released. The wheel gives 120 a notch
   The full screen's mouse is SDL3's relative mouse mode while the mouse is taken (sdl3_InputMouse): relative raw
   movement, no cursor. The window's mouse (di_Init's flags 4) follows the cursor; its position (sdl3_GetMousePos)
   is the cursor's in the frame's coordinates, the bars and the scaling of the full screen's frame taken out.
   A device taken (acquired) gets the presses; a release of a key or button the game saw pressed always comes, so
   nothing stays held when the window loses the focus (SDL releases everything then). */
#include "sdl3_internal.h"
#include "sdl3_platform.h"
#include "dik.h"
#include "netrec.h"

#define SDL3_INPUT_QUEUE 128 /* records per device */

typedef struct SDL3INREC {
  unsigned int ofs;
  int data;
} SDL3INREC;

typedef struct SDL3INQUEUE {
  SDL3INREC rec[SDL3_INPUT_QUEUE];
  int head, count;
} SDL3INQUEUE;

static SDL3INQUEUE sdl3_KeyQueue, sdl3_MouseQueue;
static int sdl3_KeyTaken, sdl3_MouseTaken, sdl3_MouseRelative;
static unsigned char sdl3_KeyHeld[256]; /* DIK codes whose press went to the game */
static unsigned char sdl3_ButtonHeld[3];
static float sdl3_RelX, sdl3_RelY, sdl3_Wheel; /* the fractions not given yet */

/* SDL's scan code (USB usage) -> the DIK scan code; 0 for the keys without one */
static unsigned char sdl3_DikOfScancode(SDL_Scancode sc) {
  static const unsigned char letters[26] = {
      DIK_A, DIK_B, DIK_C, DIK_D, DIK_E, DIK_F, DIK_G, DIK_H, DIK_I, DIK_J, DIK_K, DIK_L, DIK_M,
      DIK_N, DIK_O, DIK_P, DIK_Q, DIK_R, DIK_S, DIK_T, DIK_U, DIK_V, DIK_W, DIK_X, DIK_Y, DIK_Z,
  };
  static const unsigned char digits[10] = {DIK_1, DIK_2, DIK_3, DIK_4, DIK_5, DIK_6, DIK_7, DIK_8, DIK_9, DIK_0};
  static const unsigned char keypad[10] = {DIK_NUMPAD1, DIK_NUMPAD2, DIK_NUMPAD3, DIK_NUMPAD4, DIK_NUMPAD5,
                                           DIK_NUMPAD6, DIK_NUMPAD7, DIK_NUMPAD8, DIK_NUMPAD9, DIK_NUMPAD0};

  if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z)
    return letters[sc - SDL_SCANCODE_A];
  if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0)
    return digits[sc - SDL_SCANCODE_1];
  if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F10)
    return (unsigned char)(DIK_F1 + (sc - SDL_SCANCODE_F1));
  if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_0)
    return keypad[sc - SDL_SCANCODE_KP_1];
  switch (sc) {
  case SDL_SCANCODE_ESCAPE: return DIK_ESCAPE;
  case SDL_SCANCODE_MINUS: return DIK_MINUS;
  case SDL_SCANCODE_EQUALS: return DIK_EQUALS;
  case SDL_SCANCODE_BACKSPACE: return DIK_BACK;
  case SDL_SCANCODE_TAB: return DIK_TAB;
  case SDL_SCANCODE_LEFTBRACKET: return DIK_LBRACKET;
  case SDL_SCANCODE_RIGHTBRACKET: return DIK_RBRACKET;
  case SDL_SCANCODE_RETURN: return DIK_RETURN;
  case SDL_SCANCODE_LCTRL: return DIK_LCONTROL;
  case SDL_SCANCODE_SEMICOLON: return DIK_SEMICOLON;
  case SDL_SCANCODE_APOSTROPHE: return DIK_APOSTROPHE;
  case SDL_SCANCODE_GRAVE: return DIK_GRAVE;
  case SDL_SCANCODE_LSHIFT: return DIK_LSHIFT;
  case SDL_SCANCODE_BACKSLASH: return DIK_BACKSLASH;
  case SDL_SCANCODE_NONUSHASH: return DIK_BACKSLASH;
  case SDL_SCANCODE_COMMA: return DIK_COMMA;
  case SDL_SCANCODE_PERIOD: return DIK_PERIOD;
  case SDL_SCANCODE_SLASH: return DIK_SLASH;
  case SDL_SCANCODE_RSHIFT: return DIK_RSHIFT;
  case SDL_SCANCODE_KP_MULTIPLY: return DIK_MULTIPLY;
  case SDL_SCANCODE_LALT: return DIK_LMENU;
  case SDL_SCANCODE_SPACE: return DIK_SPACE;
  case SDL_SCANCODE_CAPSLOCK: return DIK_CAPITAL;
  case SDL_SCANCODE_NUMLOCKCLEAR: return DIK_NUMLOCK;
  case SDL_SCANCODE_SCROLLLOCK: return DIK_SCROLL;
  case SDL_SCANCODE_KP_MINUS: return DIK_SUBTRACT;
  case SDL_SCANCODE_KP_PLUS: return DIK_ADD;
  case SDL_SCANCODE_KP_PERIOD: return DIK_DECIMAL;
  case SDL_SCANCODE_NONUSBACKSLASH: return DIK_OEM_102;
  case SDL_SCANCODE_F11: return DIK_F11;
  case SDL_SCANCODE_F12: return DIK_F12;
  case SDL_SCANCODE_F13: return DIK_F13;
  case SDL_SCANCODE_F14: return DIK_F14;
  case SDL_SCANCODE_F15: return DIK_F15;
  case SDL_SCANCODE_INTERNATIONAL2: return DIK_KANA;
  case SDL_SCANCODE_INTERNATIONAL1: return DIK_ABNT_C1;
  case SDL_SCANCODE_INTERNATIONAL4: return DIK_CONVERT;
  case SDL_SCANCODE_INTERNATIONAL5: return DIK_NOCONVERT;
  case SDL_SCANCODE_INTERNATIONAL3: return DIK_YEN;
  case SDL_SCANCODE_KP_EQUALS: return DIK_NUMPADEQUALS;
  case SDL_SCANCODE_MEDIA_PREVIOUS_TRACK: return DIK_PREVTRACK;
  case SDL_SCANCODE_MEDIA_NEXT_TRACK: return DIK_NEXTTRACK;
  case SDL_SCANCODE_KP_ENTER: return DIK_NUMPADENTER;
  case SDL_SCANCODE_RCTRL: return DIK_RCONTROL;
  case SDL_SCANCODE_MUTE: return DIK_MUTE;
  case SDL_SCANCODE_MEDIA_PLAY_PAUSE: return DIK_PLAYPAUSE;
  case SDL_SCANCODE_MEDIA_STOP: return DIK_MEDIASTOP;
  case SDL_SCANCODE_VOLUMEDOWN: return DIK_VOLUMEDOWN;
  case SDL_SCANCODE_VOLUMEUP: return DIK_VOLUMEUP;
  case SDL_SCANCODE_KP_COMMA: return DIK_NUMPADCOMMA;
  case SDL_SCANCODE_KP_DIVIDE: return DIK_DIVIDE;
  case SDL_SCANCODE_PRINTSCREEN: return DIK_SYSRQ;
  case SDL_SCANCODE_RALT: return DIK_RMENU;
  case SDL_SCANCODE_PAUSE: return DIK_PAUSE;
  case SDL_SCANCODE_HOME: return DIK_HOME;
  case SDL_SCANCODE_UP: return DIK_UP;
  case SDL_SCANCODE_PAGEUP: return DIK_PRIOR;
  case SDL_SCANCODE_LEFT: return DIK_LEFT;
  case SDL_SCANCODE_RIGHT: return DIK_RIGHT;
  case SDL_SCANCODE_END: return DIK_END;
  case SDL_SCANCODE_DOWN: return DIK_DOWN;
  case SDL_SCANCODE_PAGEDOWN: return DIK_NEXT;
  case SDL_SCANCODE_INSERT: return DIK_INSERT;
  case SDL_SCANCODE_DELETE: return DIK_DELETE;
  case SDL_SCANCODE_LGUI: return DIK_LWIN;
  case SDL_SCANCODE_RGUI: return DIK_RWIN;
  case SDL_SCANCODE_APPLICATION: return DIK_APPS;
  case SDL_SCANCODE_POWER: return DIK_POWER;
  case SDL_SCANCODE_SLEEP: return DIK_SLEEP;
  default: return 0;
  }
}

static void sdl3_Push(SDL3INQUEUE *q, unsigned int ofs, int data) {
  if (q->count == SDL3_INPUT_QUEUE) /* full: dropped */
    return;
  q->rec[(q->head + q->count) % SDL3_INPUT_QUEUE].ofs = ofs;
  q->rec[(q->head + q->count) % SDL3_INPUT_QUEUE].data = data;
  q->count++;
}

static int sdl3_Pop(SDL3INQUEUE *q, unsigned int *ofs, int *data) {
  if (q->count == 0)
    return 0;
  *ofs = q->rec[q->head].ofs;
  *data = q->rec[q->head].data;
  q->head = (q->head + 1) % SDL3_INPUT_QUEUE;
  q->count--;
  return 1;
}

/* a movement's whole part, the fraction kept for the next one */
static int sdl3_Whole(float *acc, float v) {
  int i;

  *acc += v;
  i = (int)*acc;
  *acc -= (float)i;
  return i;
}

void sdl3_InputEvent(const SDL_Event *e) {
  unsigned char dik;
  int b, v;

  if (netrec_InputOff())
    return; /* a recorded, replayed or unpaced network game takes no input (netrec.h) */
  switch (e->type) {
  case SDL_EVENT_KEY_DOWN:
    dik = sdl3_DikOfScancode(e->key.scancode);
    if (dik == 0 || e->key.repeat || !sdl3_KeyTaken)
      break;
    sdl3_KeyHeld[dik] = 1;
    sdl3_Push(&sdl3_KeyQueue, dik, 0x80);
    break;
  case SDL_EVENT_KEY_UP:
    dik = sdl3_DikOfScancode(e->key.scancode);
    if (dik == 0 || !sdl3_KeyHeld[dik])
      break;
    sdl3_KeyHeld[dik] = 0;
    sdl3_Push(&sdl3_KeyQueue, dik, 0);
    break;
  case SDL_EVENT_MOUSE_MOTION:
    /* the movement in raw units: the full screen's (relative); the window's position is the cursor's */
    if (!sdl3_MouseTaken || !sdl3_MouseRelative)
      break;
    v = sdl3_Whole(&sdl3_RelX, e->motion.xrel);
    if (v != 0)
      sdl3_Push(&sdl3_MouseQueue, 0, v);
    v = sdl3_Whole(&sdl3_RelY, e->motion.yrel);
    if (v != 0)
      sdl3_Push(&sdl3_MouseQueue, 4, v);
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    if (!sdl3_MouseTaken)
      break;
    v = sdl3_Whole(&sdl3_Wheel, (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y) * 120.0f);
    if (v != 0)
      sdl3_Push(&sdl3_MouseQueue, 8, v);
    break;
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
    if (e->button.button == SDL_BUTTON_LEFT)
      b = 0;
    else if (e->button.button == SDL_BUTTON_RIGHT)
      b = 1;
    else if (e->button.button == SDL_BUTTON_MIDDLE)
      b = 2;
    else
      break;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
      if (!sdl3_MouseTaken)
        break;
      sdl3_ButtonHeld[b] = 1;
      sdl3_Push(&sdl3_MouseQueue, 0xc + b, 0x80);
    } else if (sdl3_ButtonHeld[b]) {
      sdl3_ButtonHeld[b] = 0;
      sdl3_Push(&sdl3_MouseQueue, 0xc + b, 0);
    }
    break;
  default:
    break;
  }
}

/* SDL's queued input events, before a device is read: the records come without the game's message loop */
static void sdl3_PumpInput(void) {
  SDL_Event ev[32];
  int i, n;

  SDL_PumpEvents();
  while ((n = SDL_PeepEvents(ev, 32, SDL_GETEVENT, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP)) > 0)
    for (i = 0; i < n; i++)
      sdl3_InputEvent(&ev[i]);
  while ((n = SDL_PeepEvents(ev, 32, SDL_GETEVENT, SDL_EVENT_MOUSE_MOTION, SDL_EVENT_MOUSE_WHEEL)) > 0)
    for (i = 0; i < n; i++)
      sdl3_InputEvent(&ev[i]);
}

void sdl3_InputMouse(int take, int relative) {
  if (take && !sdl3_MouseTaken) {
    sdl3_MouseQueue.count = 0; /* what came while it was not taken is not the game's */
    sdl3_RelX = sdl3_RelY = sdl3_Wheel = 0.0f;
  }
  sdl3_MouseTaken = take != 0;
  sdl3_MouseRelative = relative != 0;
  if (sdl3_Window != NULL)
    SDL_SetWindowRelativeMouseMode(sdl3_Window, sdl3_MouseTaken && sdl3_MouseRelative);
}

void sdl3_InputKeyboard(int take) {
  if (take && !sdl3_KeyTaken)
    sdl3_KeyQueue.count = 0;
  sdl3_KeyTaken = take != 0;
}

int sdl3_ReadMouse(unsigned int *ofs, int *data) {
  if (sdl3_MouseQueue.count == 0)
    sdl3_PumpInput();
  return sdl3_Pop(&sdl3_MouseQueue, ofs, data);
}

int sdl3_ReadKey(unsigned char *dik, int *down) {
  unsigned int ofs;
  int data;

  if (sdl3_KeyQueue.count == 0)
    sdl3_PumpInput();
  if (!sdl3_Pop(&sdl3_KeyQueue, &ofs, &data))
    return 0;
  *dik = (unsigned char)ofs;
  *down = data != 0;
  return 1;
}

void sdl3_GetMousePos(int *x, int *y) {
  float gx, gy, d;
  int wx, wy, fw, fh;
  RECT r;

  if (sdl3_Window == NULL) {
    *x = *y = 0;
    return;
  }
  /* a recorded, replayed or unpaced network game takes no input (netrec.h): the cursor stays in the frame's middle */
  if (netrec_InputOff()) {
    sdl3_GetFrame(&r, &fw, &fh);
    *x = fw / 2;
    *y = fh / 2;
    return;
  }
  /* the screen's cursor against the window's client area (outside it too, as GetCursorPos / ScreenToClient gave:
     the game clamps it to its bounds), in pixels */
  SDL_GetGlobalMouseState(&gx, &gy);
  SDL_GetWindowPosition(sdl3_Window, &wx, &wy);
  d = SDL_GetWindowPixelDensity(sdl3_Window);
  if (d <= 0.0f)
    d = 1.0f;
  gx = (gx - (float)wx) * d;
  gy = (gy - (float)wy) * d;
  /* in the frame: the bars and the scaling out */
  sdl3_GetFrame(&r, &fw, &fh);
  if (!IsRectEmpty(&r) && fw > 0 && fh > 0) {
    gx = (gx - (float)r.left) * (float)fw / (float)(r.right - r.left);
    gy = (gy - (float)r.top) * (float)fh / (float)(r.bottom - r.top);
  }
  *x = (int)SDL_floorf(gx);
  *y = (int)SDL_floorf(gy);
}

void sdl3_WarpMouse(int x, int y) {
  float px = (float)x, py = (float)y, d;
  int fw, fh;
  RECT r;

  if (sdl3_Window == NULL || sdl3_MouseRelative)
    return;
  sdl3_GetFrame(&r, &fw, &fh);
  if (!IsRectEmpty(&r) && fw > 0 && fh > 0) {
    px = (float)r.left + px * (float)(r.right - r.left) / (float)fw;
    py = (float)r.top + py * (float)(r.bottom - r.top) / (float)fh;
  }
  d = SDL_GetWindowPixelDensity(sdl3_Window);
  if (d <= 0.0f)
    d = 1.0f;
  SDL_WarpMouseInWindow(sdl3_Window, px / d, py / d);
}

/* Windows-1252 (the game's text) -> Unicode, 0x80..0x9f; 0 where the code page has no character */
static const unsigned short sdl3_Cp1252[32] = {
    0x20ac, 0, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017d, 0,
    0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0, 0x017e, 0x0178};

/* the modifiers of SDL's keymap as VkKeyScan's high byte: shift 0x100, ctrl 0x200, alt 0x400; AltGr (ctrl + alt,
   SDL's MODE) is alt alone, as kb_BuildMap made it */
static unsigned short sdl3_ModBits(SDL_Keymod m) {
  unsigned short v = 0;

  if (m & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS))
    v |= 0x100;
  if ((m & SDL_KMOD_MODE) || ((m & SDL_KMOD_CTRL) && (m & SDL_KMOD_ALT)))
    return v | 0x400;
  if (m & SDL_KMOD_CTRL)
    v |= 0x200;
  if (m & SDL_KMOD_ALT)
    v |= 0x400;
  return v;
}

unsigned short sdl3_KeyOfChar(unsigned char ch) {
  SDL_Keycode k;
  SDL_Keymod m = SDL_KMOD_NONE;
  SDL_Scancode sc;
  unsigned char dik;

  if (ch >= 0x80 && ch < 0xa0)
    k = sdl3_Cp1252[ch - 0x80];
  else
    k = ch;
  if (k == 0)
    return 0xffff;
  sc = SDL_GetScancodeFromKey(k, &m);
  if (sc == SDL_SCANCODE_UNKNOWN) {
    /* a capital: the small letter's key with shift */
    SDL_Keycode lower = (k < 0x80) ? (SDL_Keycode)SDL_tolower((int)k)
                                   : ((k >= 0xc0 && k <= 0xde && k != 0xd7) ? k + 0x20 : k);
    if (lower != k) {
      m = SDL_KMOD_NONE;
      sc = SDL_GetScancodeFromKey(lower, &m);
      m |= SDL_KMOD_SHIFT;
    } else if (k >= 1 && k <= 26) {
      /* a control character: ctrl and its letter */
      m = SDL_KMOD_NONE;
      sc = SDL_GetScancodeFromKey('a' + k - 1, &m);
      m |= SDL_KMOD_CTRL;
    }
  }
  if (sc == SDL_SCANCODE_UNKNOWN)
    return 0xffff;
  dik = sdl3_DikOfScancode(sc);
  if (dik == 0)
    return 0xffff;
  return (unsigned short)(sdl3_ModBits(m) | dik);
}
