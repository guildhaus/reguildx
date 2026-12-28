/* tb.c -- The time base. */
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include "tb.h"
#include "err.h"
#include "sv.h" /* sv_SimTick */
#include "netrec.h" /* netrec_SimTicks */
#include "drawclock.h"

/* the port's: one tick of the time base, the work of the original's timer callback (0x42e7b0), on the game's
   thread (tb_Run) */
void tb_Tick(void) {
  int i;

  tb_Calls++;
  if (!tb_Paused) {
    for (i = 0; i < 32; i++)
      if (tb_Functions[i].proc && (d3_Time - tb_Phase) % tb_Functions[i].period == 0 &&
          !tb_Functions[i].off)
        tb_Functions[i].proc();
    if ((d3_Time - tb_Phase) % 3 == 0)
      tb_AnimTick++;
    if (d3_Time & 1)
      tb_OddTick++;
    if (tb_Slow) {
      if (++tb_SlowCount % 20 == 0)
        d3_Time++;
    } else
      d3_Time++;
  }
}
/* 0x42e7b0, the multimedia timer callback. The port's: the tick is only counted (tb_Pending), the game's thread
   runs it at its syncs (netrec.c), so that the game never sees its clock or the tick functions move under it;
   the original ran tb_Tick's work here, on the timer's thread */
void CALLBACK tb_TimerProc(UINT id, UINT msg, DWORD user, DWORD dw1,
                           DWORD dw2) {
  if (tb_Busy)
    return;
  tb_Busy = 1;
  {
    LARGE_INTEGER now;

    QueryPerformanceCounter(&now);
    InterlockedExchange64(&tb_CountQpc, now.QuadPart); /* 32-bit: two stores, which a frame could read halfway */
  }
  InterlockedIncrement(&tb_Pending);
  if (tb_TickEvent != 0)
    SetEvent(tb_TickEvent);
  if (tb_OneShot)
    tb_Timer = timeSetEvent(tb_Delay, tb_Caps.wPeriodMin + 5, tb_TimerProc, 0,
                            TIME_ONESHOT);
  tb_Busy = 0;
}
/* the port's: the one tick loop (docs/simulation.md, the fixed sim tick). A frame first runs the simulation steps
   that its polls owe, oldest first, then each tick's time base and simulation step; a poll (a loop waiting for its
   own message, without frames) moves the clock alone and owes the steps, so that every tick gets exactly one step
   and no step runs outside a frame. A tick that leaves d3_Time standing (tb_Paused) has no step, nor one outside a
   game's turns (netrec_SimTicks): there a poll takes no ticks, so only the polls before any connection (the engine's
   start, the menus) owe. Steps owed when the steps stop (at the connection) are dropped with them. */
unsigned tb_Run(unsigned n, int frame) {
  unsigned long t;
  unsigned steps = 0;
  int sim = netrec_SimTicks();

  if (!sim)
    tb_SimOwed = 0;
  else if (frame)
    for (; tb_SimOwed > 0; tb_SimOwed--)
      steps += (unsigned)sv_SimTick();
  while (n-- != 0) {
    t = d3_Time;
    tb_Tick();
    tb_SinceStep++;
    if (d3_Time == t)
      continue;
    if (netrec_Budgeted())
      tb_GameTicks++;
    if (!sim)
      continue;
    if (frame) {
      if (sv_SimTick()) {
        steps++;
        tb_SinceStep = 0;
      }
    } else
      tb_SimOwed++;
  }
  tb_SimSteps += steps;
  return steps;
}
void tb_RunPending(int frame) {
  LONG n = tb_Pending;

  if (frame && n > TB_FRAME_TICKS)
    n = TB_FRAME_TICKS;
  InterlockedExchangeAdd(&tb_Pending, -n); /* the timer only adds: the ticks beyond a frame's stay counted */
  tb_Run((unsigned)n, frame);
}
float tb_FrameAlpha(void) {
  static double unitsPerCount;
  LARGE_INTEGER now, freq;
  long long stamp, again;
  int owed, blend = netrec_Blends();

  if (unitsPerCount == 0) {
    QueryPerformanceFrequency(&freq);
    unitsPerCount = (double)freq.QuadPart * TB_TICK_MS / 1000.0 / sdl3_TimeScale;
  }
  /* the stamp and the owed counts of one count: the timer thread stamps before it counts */
  do
    owed = netrec_Owed(&stamp);
  while (owed != netrec_Owed(&again));
  QueryPerformanceCounter(&now);
  tb_Alpha = drawclock_Alpha((unsigned long long)now.QuadPart, (unsigned long long)stamp, (unsigned)owed,
                             tb_SinceStep, unitsPerCount, tb_Slow ? 20 : 1, tb_SimSteps, blend);
  return tb_Alpha;
}
/* the ticks since the clock's last read, on the wall clock or the ticks taken (tb.h, tb_FrameTicks); -1 when it
   was not read before */
static double tb_Since(TBCLOCK *c) {
  static double unitsPerCount;
  LARGE_INTEGER now, freq;
  double ticks = -1;

  if (unitsPerCount == 0) {
    QueryPerformanceFrequency(&freq);
    unitsPerCount = (double)freq.QuadPart * TB_TICK_MS / 1000.0 / sdl3_TimeScale;
  }
  QueryPerformanceCounter(&now);
  if (c->qpc != 0)
    ticks = netrec_WallClock() ? (double)(now.QuadPart - c->qpc) / unitsPerCount : (double)(d3_Time - c->time);
  c->qpc = now.QuadPart;
  c->time = d3_Time;
  return ticks;
}

void tb_FrameClock(void) {
  static TBCLOCK clock;
  double ticks = tb_Since(&clock);

  tb_FrameTicks = (float)(ticks < 0 ? 0 : ticks > TB_CAMERA_TICKS ? TB_CAMERA_TICKS : ticks);
}

float tb_ClockTicks(TBCLOCK *c) {
  double ticks = tb_Since(c);

  /* a reader that stood (a flight, a dialog, the pause) goes on by the frame's time, not by its stand */
  return ticks < 0 || ticks > TB_CAMERA_TICKS ? tb_FrameTicks : (float)ticks;
}
/* 0x42e8c0, starts the timer with the given delay in milliseconds. */

int tb_Init(UINT delay, int oneshot) {
  timeGetDevCaps(&tb_Caps, sizeof(TIMECAPS));
  timeBeginPeriod(tb_Caps.wPeriodMin + 5);
  if (delay < tb_Caps.wPeriodMin)
    return 0;
  tb_Delay = delay;
  tb_OneShot = oneshot;
  if (tb_TickEvent == 0)
    tb_TickEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
  if (oneshot)
    tb_Timer = timeSetEvent(delay, tb_Caps.wPeriodMin + 5, tb_TimerProc, 0,
                            TIME_ONESHOT);
  else
    tb_Timer = timeSetEvent(delay, tb_Caps.wPeriodMin + 5, tb_TimerProc, 0,
                            TIME_PERIODIC);
  if (!tb_Timer)
    return 0;
  srand(timeGetTime());
  return 1;
}
/* 0x42e940, kills the timer event (if it still exists) and ends the timer period it raised. */

void tb_Exit(void) {
  if (tb_Timer && timeKillEvent(tb_Timer) == TIMERR_NOERROR)
    tb_Timer = 0;
  timeEndPeriod(tb_Caps.wPeriodMin + 5);
}
/* 0x42e970, registers a function called every `period` ticks. */

int tb_OpenFunction(TBPROC proc, unsigned long period) {
  int i = 0;

  while (tb_Functions[i++].proc && i < 32)
    ;
  if (i > 32) {
    err_Message("tb_OpenFunction: Too many TimeBaseProcs!");
    return 0;
  }
  i--;
  tb_Functions[i].proc = proc;
  tb_Functions[i].period = period;
  tb_Functions[i].off = 0;
  return 1;
}
/* 0x42e9d0, unregisters proc from the timer; 1 when it was registered, else 0. */

int tb_CloseFunction(TBPROC proc) {
  int i;

  for (i = 0; i < 32; i++)
    if (tb_Functions[i].proc == proc) {
      tb_Functions[i].proc = NULL;
      return 1;
    }
  return 0;
}
/* 0x42ea10, switches the timer callback of proc off (off != 0) or on; 1 when proc is registered. */

int tb_SetFunctionOff(TBPROC proc, int off) {
  int i;

  for (i = 0; i < 32; i++)
    if (tb_Functions[i].proc == proc) {
      tb_Functions[i].off = off;
      return 1;
    }
  return 0;
}
/* 0x42ea50, tells whether proc is switched off in the timer; 0 for an unregistered proc. */

int tb_IsFunctionOff(TBPROC proc) {
  int i;

  for (i = 0; i < 32; i++)
    if (tb_Functions[i].proc == proc)
      return tb_Functions[i].off != 0;
  return 0;
}

MMRESULT tb_Timer = {0}; /* 0x6333c8 */
volatile unsigned long d3_Time =
    0; /* 0x6333cc, the millisecond counter tb_TimerProc advances */
volatile int tb_AnimTick = {
    0}; /* 0x6333d0, counted once per 3 ms; gfx/shp step animations by it */
volatile int tb_OddTick = {
    0}; /* 0x6333d4, counts the odd d3_Time ticks; no reader known */
volatile int tb_Calls = {0}; /* 0x6333d8, timer callbacks */
int tb_Busy = 0;             /* 0x6333dc */
int tb_Paused = 0;           /* 0x6333e0 */
int tb_OneShot = 0;          /* 0x6333e4, the callback restarts the timer */
char tb_Slow = 0;     /* 0x6333e8, d3_Time advances every 20th callback */
int tb_SlowCount = 0; /* 0x6333ec */
TIMECAPS tb_Caps;     /* 0xfe7a80 */
UINT tb_Delay;        /* 0xfe7a88 */
TBFUNC tb_Functions[32];  /* 0xfe7aa0 */
unsigned long tb_Phase = 0;
volatile LONG tb_Pending = 0; /* the port's: the ticks counted for it since it last took them */
HANDLE tb_TickEvent = 0;
unsigned tb_SimOwed = 0;
unsigned tb_GameTicks = 0;
unsigned tb_SimSteps = 0;
volatile LONGLONG tb_CountQpc = 0;
unsigned tb_SinceStep = 0;
float tb_Alpha = 1.0f;
float tb_FrameTicks = 0.0f;
