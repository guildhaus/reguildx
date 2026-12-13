/* sdl3_platform.c -- the game window and its event loop on SDL3 (include/sdl3_platform.h).

   SDL3 owns the window and pumps its messages; the game keeps its Win32 handle (main_Window) for Direct3D 8,
   DirectDraw, DirectInput, DirectSound and its own window calls (SetWindowPos, GetClientRect, ...). What the
   original's window procedure (main_WindowProc, 0x531780 / tl:0x51fb20) did with the window's messages:

   - the window closed (SDL_EVENT_QUIT / SDL_EVENT_WINDOW_CLOSE_REQUESTED): main_QuitProgram, as WM_CLOSE's
     PostQuitMessage and sv_PumpMessages's WM_QUIT did
   - focus gained / lost: main_ActivateApp, its WM_ACTIVATEAPP (pause, input and sound released / reacquired, the
     screen restored, the TL's lost device reset)
   - the sound drivers' posted 0x7e7 (sfx_ReacquireAll): taken from SDL's message loop by the Windows message hook,
     sfx_Reacquire
   - WM_PAINT, WM_ERASEBKGND (the exe repainted the screen surface, the TL cleared it), WM_MOUSEWHEEL and
     WM_POWERBROADCAST (the suspend query): SDL3's own handling */
#include <windows.h>
#include <SDL3/SDL.h>
#define SDL_MAIN_HANDLED /* SDL_SetMainReady only: WinMain stays the game's */
#include <SDL3/SDL_main.h>
#include "sdl3_platform.h"

extern int main_QuitProgram;
void main_ActivateApp(int active);
void sfx_Reacquire(struct SFXDRIVER *d, void *hwnd, unsigned int msg);

static SDL_Window *sdl3_Window = NULL;
static WNDPROC sdl3_SdlWndProc = NULL; /* SDL's window procedure, behind sdl3_WndProc */

/* SDL3 pins a window that is not resizable to its own size (WM_GETMINMAXINFO's track sizes), so the game's
   MoveWindow / SetWindowPos (main_CreateWindow, main_OpenScreen: the client area of the screen mode) would move the
   window but not size it. The message is sent, not posted (SDL's message hook does not see it): the window is
   subclassed and answers it without the limits; SDL takes the new size from WM_WINDOWPOSCHANGED as for any other
   size change. Everything else goes to SDL. */
static LRESULT CALLBACK sdl3_WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  if (msg == WM_GETMINMAXINFO)
    return 0;
  return CallWindowProcW(sdl3_SdlWndProc, hwnd, msg, wparam, lparam);
}

/* SDL's message loop, before a message is dispatched: the sound drivers' reacquire message */
static bool SDLCALL sdl3_MessageHook(void *userdata, MSG *msg) {
  (void)userdata;
  if (msg->message == SDL3_MSG_SFX_REACQUIRE) {
    sfx_Reacquire((struct SFXDRIVER *)msg->wParam, msg->hwnd, SDL3_MSG_SFX_REACQUIRE);
    return false;
  }
  return true;
}

HWND sdl3_CreateWindow(const char *title, int fullscreen, int x, int y, int w, int h) {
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
  /* the full screen mode's topmost popup (WS_POPUP, WS_EX_TOPMOST) */
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_BORDERLESS_BOOLEAN, fullscreen != 0);
  SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_ALWAYS_ON_TOP_BOOLEAN, fullscreen != 0);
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
  SDL_Quit();
}

int sdl3_PumpEvents(void) {
  SDL_Event e;

  while (SDL_PollEvent(&e)) {
    switch (e.type) {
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
  return 1;
}
