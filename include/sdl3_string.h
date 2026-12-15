#ifndef SDL3_STRING_H
#define SDL3_STRING_H

#include <windows.h>
#include <stdlib.h>
#include <string.h>

char *sdl3_itoa(int value, char *str, int radix);
int sdl3_stricmp(const char *a, const char *b);
int sdl3_strnicmp(const char *a, const char *b, size_t n);
char *sdl3_strupr(char *str);
int sdl3_wsprintfA(LPSTR buf, LPCSTR fmt, ...);

#define itoa sdl3_itoa
#define strcmpi sdl3_stricmp
#define stricmp sdl3_stricmp
#define strnicmp sdl3_strnicmp
#define strupr sdl3_strupr
#define wsprintfA sdl3_wsprintfA

#endif
