/* sdl3_message.c -- MessageBoxA on SDL3's message box. The game's text is Windows-1252; SDL wants UTF-8. */
#include <SDL3/SDL.h>
#include "sdl3_message.h"

static const Uint16 sdl3_Cp1252[32] = {
  0x20ac, 0x0081, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008d, 0x017d, 0x008f,
  0x0090, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x009d, 0x017e, 0x0178,
};

static char *sdl3_Utf8(const char *s) {
  char *out, *o;
  if (!s)
    s = "";
  out = o = (char *)SDL_malloc(SDL_strlen(s) * 3 + 1);
  if (!out)
    return NULL;
  for (; *s; s++) {
    unsigned c = (unsigned char)*s;
    if (c >= 0x80 && c < 0xa0)
      c = sdl3_Cp1252[c - 0x80];
    if (c < 0x80) {
      *o++ = (char)c;
    } else if (c < 0x800) {
      *o++ = (char)(0xc0 | c >> 6);
      *o++ = (char)(0x80 | (c & 0x3f));
    } else {
      *o++ = (char)(0xe0 | c >> 12);
      *o++ = (char)(0x80 | (c >> 6 & 0x3f));
      *o++ = (char)(0x80 | (c & 0x3f));
    }
  }
  *o = 0;
  return out;
}

int sdl3_MessageBoxA(HWND wnd, LPCSTR text, LPCSTR caption, UINT type) {
  static const struct {
    int count;
    int ids[3];
    const char *names[3];
  } sets[7] = {
    {1, {IDOK}, {"OK"}},
    {2, {IDOK, IDCANCEL}, {"OK", "Cancel"}},
    {3, {IDABORT, IDRETRY, IDIGNORE}, {"Abort", "Retry", "Ignore"}},
    {3, {IDYES, IDNO, IDCANCEL}, {"Yes", "No", "Cancel"}},
    {2, {IDYES, IDNO}, {"Yes", "No"}},
    {2, {IDRETRY, IDCANCEL}, {"Retry", "Cancel"}},
    {3, {IDCANCEL, IDTRYAGAIN, IDCONTINUE}, {"Cancel", "Try Again", "Continue"}},
  };
  SDL_MessageBoxButtonData buttons[3];
  SDL_MessageBoxData data;
  unsigned set = type & MB_TYPEMASK, def = (type & MB_DEFMASK) >> 8, i;
  int escape, pressed = -1;
  char *title, *message;

  (void)wnd;
  if (set >= 7)
    set = 0;
  if (def >= (unsigned)sets[set].count)
    def = 0;
  escape = sets[set].count == 1 ? IDOK : (set == 2 || set == 4) ? -1 : IDCANCEL;
  for (i = 0; i < (unsigned)sets[set].count; i++) {
    buttons[i].flags = (i == def ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0) |
                       (sets[set].ids[i] == escape ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0);
    buttons[i].buttonID = sets[set].ids[i];
    buttons[i].text = sets[set].names[i];
  }
  SDL_zero(data);
  switch (type & MB_ICONMASK) {
  case MB_ICONHAND:
    data.flags = SDL_MESSAGEBOX_ERROR;
    break;
  case MB_ICONEXCLAMATION:
    data.flags = SDL_MESSAGEBOX_WARNING;
    break;
  case MB_ICONQUESTION:
  case MB_ICONASTERISK:
    data.flags = SDL_MESSAGEBOX_INFORMATION;
    break;
  }
  data.flags |= SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
  title = sdl3_Utf8(caption ? caption : "Error");
  message = sdl3_Utf8(text);
  data.title = title;
  data.message = message;
  data.numbuttons = sets[set].count;
  data.buttons = buttons;
  if (!title || !message || !SDL_ShowMessageBox(&data, &pressed))
    pressed = 0;
  else if (pressed < 0)
    pressed = escape > 0 ? escape : sets[set].ids[0];
  SDL_free(title);
  SDL_free(message);
  return pressed;
}
