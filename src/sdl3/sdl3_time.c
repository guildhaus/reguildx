/* sdl3_time.c -- the clock, the sleeps and the multimedia timer on SDL3. A periodic timer has its own thread, which
   waits on a high-resolution waitable timer for the next tick on the performance counter: the k-th tick is due k
   periods after the start, so the ticks come evenly and keep the period exactly on average. One late by less than a
   period follows at once; one late by a whole period or more starts over from now. Not SDL's timer: its thread waits
   at the system's timer resolution, which Windows 11 coarsens for a minimised or hidden window, and its ticks came
   unevenly there, later than due and then two at once. */
#include <SDL3/SDL.h>
#include "sdl3_time.h"

#define SDL3_PERIODIC_ID 0x80000000u /* a periodic timer's id: its slot's above it, apart from SDL's timer ids */

typedef struct SDL3TIMER {
  SDL_AtomicInt used;
  UINT id;
  LPTIMECALLBACK proc;
  DWORD_PTR user;
  UINT delay;         /* ms */
  SDL_Thread *thread; /* a periodic timer's */
  HANDLE wait, stop;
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

static Uint32 SDLCALL sdl3_TimerTick(void *data, SDL_TimerID id, Uint32 interval) {
  SDL3TIMER *t = data;

  (void)interval;
  t->proc((UINT)id, 0, t->user, 0, 0);
  t->id = 0;
  SDL_SetAtomicInt(&t->used, 0);
  return 0;
}

static int SDLCALL sdl3_TimerThread(void *data) {
  SDL3TIMER *t = data;
  HANDLE wakes[2] = {t->stop, t->wait};
  Uint64 freq = SDL_GetPerformanceFrequency(), start = SDL_GetPerformanceCounter(), k = 0, due, now;
  Uint64 period = freq * t->delay / 1000;
  LARGE_INTEGER rel;
  int n;

  SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
  for (;;) {
    due = start + ++k * t->delay * freq / 1000; /* from the start, so that no rounding adds up */
    now = SDL_GetPerformanceCounter();
    if (due > now) {
      rel.QuadPart = -(LONGLONG)((due - now) * 10000000 / freq); /* relative, in 100 ns */
      if (!SetWaitableTimer(t->wait, &rel, 0, NULL, NULL, FALSE) ||
          WaitForMultipleObjects(2, wakes, FALSE, INFINITE) != WAIT_OBJECT_0 + 1)
        break;
    } else if (now - due >= period) {
      start = now;
      k = 0;
      continue;
    }
    /* the port's TIMESCALE: the callback runs sdl3_TimeScale times per period (no finer waits needed) */
    for (n = 0; n < sdl3_TimeScale; n++)
      t->proc(t->id, 0, t->user, 0, 0);
  }
  return 0;
}

static void sdl3_FreeTimer(SDL3TIMER *t) {
  if (t->wait != NULL)
    CloseHandle(t->wait);
  if (t->stop != NULL)
    CloseHandle(t->stop);
  t->wait = t->stop = NULL;
  t->thread = NULL;
  t->id = 0;
  SDL_SetAtomicInt(&t->used, 0);
}

MMRESULT sdl3_timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD_PTR user, UINT flags) {
  SDL3TIMER *t;
  int i;

  (void)resolution;
  if (proc == NULL)
    return 0;
  for (i = 0; i < (int)SDL_arraysize(sdl3_Timers); i++)
    if (SDL_CompareAndSwapAtomicInt(&sdl3_Timers[i].used, 0, 1))
      break;
  if (i == SDL_arraysize(sdl3_Timers))
    return 0;
  t = &sdl3_Timers[i];
  t->proc = proc;
  t->user = user;
  t->delay = delay ? delay : 1;
  if ((flags & TIME_PERIODIC) == 0) {
    t->id = (UINT)SDL_AddTimer(t->delay, sdl3_TimerTick, t);
    if (t->id == 0)
      SDL_SetAtomicInt(&t->used, 0);
    return (MMRESULT)t->id;
  }
  t->id = SDL3_PERIODIC_ID | (UINT)i;
  /* Windows before 10 (1803) has no high-resolution timer: the plain one waits at the system's resolution */
  t->wait = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  if (t->wait == NULL)
    t->wait = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
  t->stop = CreateEventA(NULL, TRUE, FALSE, NULL);
  if (t->wait != NULL && t->stop != NULL)
    t->thread = SDL_CreateThread(sdl3_TimerThread, "timer", t);
  if (t->thread == NULL) {
    sdl3_FreeTimer(t);
    return 0;
  }
  return (MMRESULT)t->id;
}

MMRESULT sdl3_timeKillEvent(UINT id) {
  SDL3TIMER *t;
  int i;

  for (i = 0; i < (int)SDL_arraysize(sdl3_Timers); i++) {
    t = &sdl3_Timers[i];
    if (id == 0 || t->id != id)
      continue;
    if (t->thread != NULL) {
      SetEvent(t->stop);
      SDL_WaitThread(t->thread, NULL);
      sdl3_FreeTimer(t);
      return TIMERR_NOERROR;
    }
    if (SDL_RemoveTimer(id)) {
      t->id = 0;
      SDL_SetAtomicInt(&t->used, 0);
      return TIMERR_NOERROR;
    }
  }
  return MMSYSERR_INVALPARAM;
}
