#ifndef SDL3_PROFILE_H
#define SDL3_PROFILE_H

#include <windows.h>

DWORD sdl3_GetPrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR buf, DWORD size, LPCSTR file);
UINT sdl3_GetPrivateProfileIntA(LPCSTR app, LPCSTR key, INT def, LPCSTR file);
BOOL sdl3_WritePrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR str, LPCSTR file);

#define GetPrivateProfileStringA sdl3_GetPrivateProfileStringA
#define GetPrivateProfileIntA sdl3_GetPrivateProfileIntA
#define WritePrivateProfileStringA sdl3_WritePrivateProfileStringA

#endif
