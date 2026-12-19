/* sdl3_time.c -- the clock, the sleeps and the multimedia timer on SDL3. A periodic timer keeps its period on
   average (the next tick is due one period after the last one was due, not after the callback ran); one late by a
   whole period or more starts over from now. */
#include <SDL3/SDL.h>
#include "sdl3_time.h"

typedef struct SDL3TIMER {
  SDL_AtomicInt used;
  SDL_TimerID id;
  LPTIMECALLBACK proc;
  DWORD_PTR user;
  int periodic;
  Uint64 period; /* ns */
  Uint64 due;    /* SDL_GetTicksNS of the next tick */
} SDL3TIMER;

static SDL3TIMER sdl3_Timers[16];

DWORD sdl3_timeGetTime(void) { return (DWORD)SDL_GetTicks(); }

unsigned long long sdl3_NoSleepThread = 0;
int sdl3_TimeScale = 1;

void sdl3_Sleep(DWORD ms) {
  if (sdl3_NoSleepThread != 0 && SDL_GetCurrentThreadID() == sdl3_NoSleepThread)
    return;
  SDL_Delay(ms);
}

BOOL sdl3_QueryPerformanceCounter(LARGE_INTEGER *count) {
  count->QuadPart = (LONGLONG)SDL_GetPerformanceCounter();
  return TRUE;
}

BOOL sdl3_QueryPerformanceFrequency(LARGE_INTEGER *freq) {
  freq->QuadPart = (LONGLONG)SDL_GetPerformanceFrequency();
  return TRUE;
}

MMRESULT sdl3_timeGetDevCaps(LPTIMECAPS caps, UINT size) {
  if (caps == NULL || size < sizeof(TIMECAPS))
    return TIMERR_NOCANDO;
  caps->wPeriodMin = 1;
  caps->wPeriodMax = 1000000;
  return TIMERR_NOERROR;
}

MMRESULT sdl3_timeBeginPeriod(UINT period) {
  (void)period;
  return TIMERR_NOERROR;
}

MMRESULT sdl3_timeEndPeriod(UINT period) {
  (void)period;
  return TIMERR_NOERROR;
}

static Uint64 SDLCALL sdl3_TimerTick(void *data, SDL_TimerID id, Uint64 interval) {
  SDL3TIMER *t = data;
  Uint64 now;
  int k;

  (void)interval;
  t->proc((UINT)id, 0, t->user, 0, 0);
  /* the port's TIMESCALE: a periodic timer's callback runs sdl3_TimeScale times per period (no finer waits needed) */
  for (k = 1; t->periodic && k < sdl3_TimeScale; k++)
    t->proc((UINT)id, 0, t->user, 0, 0);
  if (!t->periodic) {
    t->id = 0;
    SDL_SetAtomicInt(&t->used, 0);
    return 0;
  }
  t->due += t->period;
  now = SDL_GetTicksNS();
  if (t->due > now)
    return t->due - now;
  if (now - t->due < t->period)
    return 1;
  t->due = now + t->period;
  return t->period;
}

MMRESULT sdl3_timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD_PTR user, UINT flags) {
  SDL3TIMER *t;
  int i;

  (void)resolution;
  if (proc == NULL)
    return 0;
  for (i = 0; i < SDL_arraysize(sdl3_Timers); i++)
    if (SDL_CompareAndSwapAtomicInt(&sdl3_Timers[i].used, 0, 1))
      break;
  if (i == SDL_arraysize(sdl3_Timers))
    return 0;
  t = &sdl3_Timers[i];
  t->proc = proc;
  t->user = user;
  t->periodic = (flags & TIME_PERIODIC) != 0;
  t->period = SDL_MS_TO_NS((Uint64)(delay ? delay : 1));
  t->due = SDL_GetTicksNS() + t->period;
  t->id = SDL_AddTimerNS(t->period, sdl3_TimerTick, t);
  if (t->id == 0) {
    SDL_SetAtomicInt(&t->used, 0);
    return 0;
  }
  return (MMRESULT)t->id;
}

MMRESULT sdl3_timeKillEvent(UINT id) {
  int i;

  for (i = 0; i < SDL_arraysize(sdl3_Timers); i++)
    if (id != 0 && sdl3_Timers[i].id == id && SDL_RemoveTimer(id)) {
      sdl3_Timers[i].id = 0;
      SDL_SetAtomicInt(&sdl3_Timers[i].used, 0);
      return TIMERR_NOERROR;
    }
  return MMSYSERR_INVALPARAM;
}
