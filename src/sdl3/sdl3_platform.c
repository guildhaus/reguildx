/* sdl3_platform.c -- the game window and its event loop on SDL3 (include/sdl3_platform.h).

   SDL3 owns the window and pumps its messages; the game keeps its Win32 handle (main_Window) for Direct3D 8,
   DirectDraw and its own window calls (SetWindowPos, GetClientRect, ...). What the game takes from
   the window:

   - the window closed (SDL_EVENT_QUIT / SDL_EVENT_WINDOW_CLOSE_REQUESTED): main_QuitProgram
   - its focus gained / lost (SDL_EVENT_WINDOW_FOCUS_GAINED / _LOST): main_ActivateApp (pause, input and sound
     released / reacquired, the screen restored, the TL's lost device reset). The game window is the program's only
     one (the movies play in it, sdl3_movie.c), so its focus is the program's activation
   - the keyboard and the mouse: sdl3_input.c
   - the sound's posted 0x7e7 (sfx_ReacquireAll: an output that did not resume): taken from SDL's message loop by the Windows message hook,
     sfx_Reacquire
   - WM_PAINT: the black bars around the frame (sdl3_WndProc) */
#include <windows.h>
#include <SDL3/SDL.h>
#define SDL_MAIN_HANDLED /* SDL_SetMainReady only: WinMain stays the game's */
#include <SDL3/SDL_main.h>
#include "sdl3_platform.h"
#include "sdl3_internal.h"
#include "netrec.h"

extern int main_QuitProgram;
void main_ActivateApp(int active);
struct SFXDRIVER;
void sfx_Reacquire(struct SFXDRIVER *d, void *hwnd, unsigned int msg);

SDL_Window *sdl3_Window = NULL;
HWND sdl3_Hwnd = 0;
static WNDPROC sdl3_SdlWndProc = NULL; /* SDL's window procedure, behind sdl3_WndProc */
static RECT sdl3_PresentRect;           /* where the last frame went in the client area (sdl3_GetPresentRect) */
static int sdl3_FrameW, sdl3_FrameH;    /* and its size */

/* the client area around sdl3_PresentRect (all of it before the first frame) painted black: the bars of a frame
   that does not fill the window (the full screen's, a 4:3 mode on a wide monitor). Direct3D's Present draws only its
   rectangle, and SDL3's window class has no background brush */
static void sdl3_PaintBars(HWND hwnd, HDC dc) {
  RECT c, r;
  HBRUSH black;

  GetClientRect(hwnd, &c);
  black = (HBRUSH)GetStockObject(BLACK_BRUSH);
  if (IsRectEmpty(&sdl3_PresentRect)) {
    FillRect(dc, &c, black);
    return;
  }
  SetRect(&r, c.left, c.top, c.right, sdl3_PresentRect.top); /* above */
  FillRect(dc, &r, black);
  SetRect(&r, c.left, sdl3_PresentRect.bottom, c.right, c.bottom); /* below */
  FillRect(dc, &r, black);
  SetRect(&r, c.left, sdl3_PresentRect.top, sdl3_PresentRect.left, sdl3_PresentRect.bottom); /* left */
  FillRect(dc, &r, black);
  SetRect(&r, sdl3_PresentRect.right, sdl3_PresentRect.top, c.right, sdl3_PresentRect.bottom); /* right */
  FillRect(dc, &r, black);
}

/* SDL3 pins a window that is not resizable to its own size (WM_GETMINMAXINFO's track sizes), so the game's
   MoveWindow / SetWindowPos (main_CreateWindow, main_OpenScreen: the client area of the screen mode) would move the
   window but not size it. The message is sent, not posted (SDL's message hook does not see it): the window is
   subclassed and answers it without the limits; SDL takes the new size from WM_WINDOWPOSCHANGED as for any other
   size change. WM_PAINT paints the bars around the frame (sdl3_PaintBars; the frame itself is Direct3D's), which
   SDL3 would only validate. Everything else goes to SDL. */
static LRESULT CALLBACK sdl3_WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  PAINTSTRUCT ps;

  switch (msg) {
  case WM_GETMINMAXINFO:
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    BeginPaint(hwnd, &ps);
    sdl3_PaintBars(hwnd, ps.hdc);
    EndPaint(hwnd, &ps);
    return 0;
  }
  return CallWindowProcW(sdl3_SdlWndProc, hwnd, msg, wparam, lparam);
}

/* SDL's message loop, before a message is dispatched: the sound's reacquire message */
static bool SDLCALL sdl3_MessageHook(void *userdata, MSG *msg) {
  (void)userdata;
  if (msg->message == SDL3_MSG_SFX_REACQUIRE) {
    sfx_Reacquire((struct SFXDRIVER *)msg->wParam, msg->hwnd, SDL3_MSG_SFX_REACQUIRE);
    return false;
  }
  return true;
}

HWND sdl3_CreateWindow(const char *title, int fullscreen, int minimized, int x, int y, int w, int h) {
  SDL_PropertiesID props;
  HWND hwnd;

  /* WinMain is the game's own (no SDL_main) */
  SDL_SetMainReady();
  /* the exe's icon resource 0x65, as the window class "Die Gilde" had */
  SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "101");
  SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "101");
  if (!SDL_Init(SDL_INIT_VIDEO))
    return 0;
  props = SDL_CreateProperties();
  SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, x);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, y);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
  SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
  /* the full screen mode: SDL3's borderless full screen window on the desktop's display mode (no mode set) */
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, fullscreen != 0);
  /* SDL shows it with SW_SHOWMINNOACTIVE. Not hidden and shown by the game: SDL's show of a window it made hidden
     restores it (SDL_RestoreWindow, its pending flags without SDL_WINDOW_MINIMIZED), which activates it */
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_MINIMIZED_BOOLEAN, minimized != 0);
  sdl3_Window = SDL_CreateWindowWithProperties(props);
  SDL_DestroyProperties(props);
  if (sdl3_Window == NULL) {
    SDL_Quit();
    return 0;
  }
  hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(sdl3_Window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
  if (hwnd == 0) {
    sdl3_DestroyWindow();
    return 0;
  }
  sdl3_Hwnd = hwnd;
  SetRectEmpty(&sdl3_PresentRect);
  sdl3_SdlWndProc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)sdl3_WndProc);
  SDL_SetWindowsMessageHook(sdl3_MessageHook, NULL);
  return hwnd;
}

void sdl3_DestroyWindow(void) {
  SDL_SetWindowsMessageHook(NULL, NULL);
  if (sdl3_Window != NULL) {
    if (sdl3_SdlWndProc != NULL) {
      HWND hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(sdl3_Window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
      if (hwnd != 0)
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)sdl3_SdlWndProc);
      sdl3_SdlWndProc = NULL;
    }
    SDL_DestroyWindow(sdl3_Window);
    sdl3_Window = NULL;
  }
  sdl3_Hwnd = 0;
  SDL_Quit();
}

void sdl3_HandleEvent(const SDL_Event *e) {
  sdl3_InputEvent(e);
  switch (e->type) {
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    main_QuitProgram = 1;
    break;
  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    main_ActivateApp(1);
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    main_ActivateApp(0);
    break;
  default:
    break;
  }
}

int sdl3_PumpEvents(void) {
  SDL_Event e;

  netrec_Pump(); /* a recorded or replayed network game's clock (netrec.h) */
  while (SDL_PollEvent(&e))
    sdl3_HandleEvent(&e);
  return 1;
}

void sdl3_GetPresentRect(int w, int h, RECT *dst) {
  RECT c;
  int cw, ch, dw, dh;

  GetClientRect(sdl3_Hwnd, &c);
  cw = c.right - c.left;
  ch = c.bottom - c.top;
  if (w <= 0 || h <= 0 || cw <= 0 || ch <= 0) {
    *dst = c;
    return;
  }
  /* the largest w x h shape in the client area: full height (bars left and right) or full width (above and
     below) */
  if ((long long)cw * h > (long long)ch * w) {
    dh = ch;
    dw = (int)((long long)w * ch / h);
  } else {
    dw = cw;
    dh = (int)((long long)h * cw / w);
  }
  SetRect(dst, (cw - dw) / 2, (ch - dh) / 2, (cw - dw) / 2 + dw, (ch - dh) / 2 + dh);
  sdl3_FrameW = w;
  sdl3_FrameH = h;
  if (!EqualRect(dst, &sdl3_PresentRect)) {
    /* a new frame shape (the first frame, a new screen mode or window size): the bars painted again */
    sdl3_PresentRect = *dst;
    InvalidateRect(sdl3_Hwnd, NULL, FALSE);
  }
}

void sdl3_GetFrame(RECT *r, int *w, int *h) {
  *r = sdl3_PresentRect;
  *w = sdl3_FrameW;
  *h = sdl3_FrameH;
}

void sdl3_ClearFrame(void) {
  SetRectEmpty(&sdl3_PresentRect);
  if (sdl3_Hwnd != 0)
    RedrawWindow(sdl3_Hwnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
}
