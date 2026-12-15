/* sdl3_string.c -- the MS C runtime's string extras the game calls, with its "C" locale semantics: case folding
   only for ASCII, itoa negative only in base 10, wsprintfA's limit of 1024 characters. */
#include <SDL3/SDL.h>
#include "sdl3_string.h"

char *sdl3_itoa(int value, char *str, int radix) {
  if (radix == 10 && value < 0) {
    str[0] = '-';
    SDL_uitoa(0u - (unsigned)value, str + 1, 10);
  } else {
    SDL_uitoa((unsigned)value, str, radix);
  }
  return str;
}

int sdl3_stricmp(const char *a, const char *b) {
  int ca, cb;
  do {
    ca = SDL_tolower((unsigned char)*a++);
    cb = SDL_tolower((unsigned char)*b++);
  } while (ca && ca == cb);
  return ca - cb;
}

int sdl3_strnicmp(const char *a, const char *b, size_t n) {
  int ca = 0, cb = 0;
  while (n--) {
    ca = SDL_tolower((unsigned char)*a++);
    cb = SDL_tolower((unsigned char)*b++);
    if (!ca || ca != cb)
      break;
  }
  return ca - cb;
}

char *sdl3_strupr(char *str) {
  char *p;
  for (p = str; *p; p++)
    *p = (char)SDL_toupper((unsigned char)*p);
  return str;
}

int sdl3_wsprintfA(LPSTR buf, LPCSTR fmt, ...) {
  va_list ap;
  int n;
  va_start(ap, fmt);
  n = SDL_vsnprintf(buf, 1025, fmt, ap);
  va_end(ap);
  return n < 0 ? 0 : n > 1024 ? 1024 : n;
}
