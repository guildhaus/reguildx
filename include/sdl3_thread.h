#ifndef SDL3_THREAD_H
#define SDL3_THREAD_H

#include <windows.h>
#include <process.h>

typedef struct sdl3_CRITICAL_SECTION {
  struct SDL_Mutex *mutex;
} sdl3_CRITICAL_SECTION;

void sdl3_InitializeCriticalSection(sdl3_CRITICAL_SECTION *cs);
void sdl3_DeleteCriticalSection(sdl3_CRITICAL_SECTION *cs);
void sdl3_EnterCriticalSection(sdl3_CRITICAL_SECTION *cs);
void sdl3_LeaveCriticalSection(sdl3_CRITICAL_SECTION *cs);
HANDLE sdl3_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE proc, LPVOID param,
                         DWORD flags, LPDWORD id);
uintptr_t sdl3__beginthread(void(__cdecl *proc)(void *), unsigned stack, void *arg);
HANDLE sdl3_GetCurrentThread(void);
BOOL sdl3_SetThreadPriority(HANDLE thread, int priority);

#define CRITICAL_SECTION sdl3_CRITICAL_SECTION
#define InitializeCriticalSection sdl3_InitializeCriticalSection
#define DeleteCriticalSection sdl3_DeleteCriticalSection
#define EnterCriticalSection sdl3_EnterCriticalSection
#define LeaveCriticalSection sdl3_LeaveCriticalSection
#define CreateThread sdl3_CreateThread
#define _beginthread sdl3__beginthread
#define GetCurrentThread sdl3_GetCurrentThread
#define SetThreadPriority sdl3_SetThreadPriority

#endif
