#ifndef SDL3_TIME_H
#define SDL3_TIME_H

#include <windows.h>
#include <mmsystem.h>

DWORD sdl3_timeGetTime(void);
void sdl3_Sleep(DWORD ms);
BOOL sdl3_QueryPerformanceCounter(LARGE_INTEGER *count);
BOOL sdl3_QueryPerformanceFrequency(LARGE_INTEGER *freq);
MMRESULT sdl3_timeGetDevCaps(LPTIMECAPS caps, UINT size);
MMRESULT sdl3_timeBeginPeriod(UINT period);
MMRESULT sdl3_timeEndPeriod(UINT period);
MMRESULT sdl3_timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD_PTR user, UINT flags);
MMRESULT sdl3_timeKillEvent(UINT id);
/* the port's: a thread whose sleeps return at once (0: none), a replay's game thread (netrec.h) */
extern unsigned long long sdl3_NoSleepThread;
/* the port's: a periodic multimedia timer's callback runs this many times per period (TIMESCALE=, a sped-up
   network test, main.c) */
extern int sdl3_TimeScale;

#define timeGetTime sdl3_timeGetTime
#define GetTickCount sdl3_timeGetTime
#define Sleep sdl3_Sleep
#define QueryPerformanceCounter sdl3_QueryPerformanceCounter
#define QueryPerformanceFrequency sdl3_QueryPerformanceFrequency
#define timeGetDevCaps sdl3_timeGetDevCaps
#define timeBeginPeriod sdl3_timeBeginPeriod
#define timeEndPeriod sdl3_timeEndPeriod
#define timeSetEvent sdl3_timeSetEvent
#define timeKillEvent sdl3_timeKillEvent

#endif
