#ifndef SDL3_MESSAGE_H
#define SDL3_MESSAGE_H

#include <windows.h>

int sdl3_MessageBoxA(HWND wnd, LPCSTR text, LPCSTR caption, UINT type);

#define MessageBoxA sdl3_MessageBoxA

#endif
