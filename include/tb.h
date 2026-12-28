/* tb.c -- original file name unknown: the time base ("tb_OpenFunction: Too many TimeBaseProcs!").
   A multimedia timer increments the millisecond counter d3_Time and calls registered functions every
   `period` ticks (in the port the timer only counts the ticks, the game's thread runs them: tb_Run).
   Names are ours except tb_OpenFunction. */
#ifndef UNK_42E7B0_H
#define UNK_42E7B0_H

#include <windows.h>
#include <mmsystem.h>

typedef void (*TBPROC)(void);

#define TB_TICK_MS 0xe /* the timer's period (main.c's tb_Init): the ms of wall time one tick of d3_Time stands for */
/* the port's: the most ticks one frame runs; the rest stay owed, so after a stall the clock falls behind (in a
   network game the server waits for it) and catches up over the next frames */
#define TB_FRAME_TICKS 8

typedef struct TBFUNC { /* 12 bytes */
  TBPROC proc;
  unsigned long period; /* called when (d3_Time - tb_Phase) % period == 0 */
  int off;              /* nonzero: not called */
} TBFUNC;

extern MMRESULT tb_Timer;              /* 0x6333c8 */
extern volatile unsigned long d3_Time; /* 0x6333cc, also in d3.h */
extern volatile int
    tb_AnimTick; /* 0x6333d0, counted once per 3 ms; gfx/shp step animations by it */
extern volatile int
    tb_OddTick; /* 0x6333d4, counts the odd d3_Time ticks; no reader known */
extern volatile int tb_Calls; /* 0x6333d8, timer callbacks */
extern int tb_Busy;           /* 0x6333dc */
extern int tb_Paused;         /* 0x6333e0 */
extern int tb_OneShot;        /* 0x6333e4, the callback restarts the timer */
extern char tb_Slow;        /* 0x6333e8, d3_Time advances every 20th callback */
extern int tb_SlowCount;    /* 0x6333ec */
extern TIMECAPS tb_Caps;    /* 0xfe7a80 */
extern UINT tb_Delay;       /* 0xfe7a88 */
extern TBFUNC tb_Functions[32]; /* 0xfe7aa0 */
/* the port's: the d3_Time from which the tick functions' periods and tb_AnimTick count (tb_Tick), the turns' start
   (netrec_EnterTurns); the original's counted from the timer's start. d3_Time there is each run's own (the wall
   time of the menus, the lobby and the loading), and a scene's countdown (cm_SceneTick) decides when its host sends
   the scene's next message, so that the same messages would give another game */
extern unsigned long tb_Phase;
extern volatile LONG tb_Pending; /* the port's: the timer only counts its ticks here, the game's thread runs them */
extern HANDLE tb_TickEvent; /* the port's: set (auto-reset) at every tick counted, for a frame that waits for one */
extern unsigned tb_SimOwed; /* the port's: ticks a poll took whose simulation step waits for the next frame */
/* the port's (docs/simulation.md, the fixed sim tick): the game's tick, the ticks of the turns since the game
   began (main_StartGame) or since the save it was loaded from (ls.c, the port's block at the save's end). Every
   machine takes the same ticks inside the turns, so the stamps of shared records count it, not d3_Time, which each
   process's timer moves from its own start and which a load does not restore */
extern unsigned tb_GameTicks;
/* the port's: the simulation steps run since the process began (sv_SimTick), each machine's own count */
extern unsigned tb_SimSteps;
/* the port's: the performance counter at the timer's last count (tb_TimerProc), and the counts taken or dropped
   since the last that ran a simulation step (tb_Run: a paused clock's, the slowed one's between its advances, those
   outside the turns; netrec.c: the paced carry dropped while a turn waits or beyond the catch-up) */
extern volatile LONGLONG tb_CountQpc;
extern unsigned tb_SinceStep;
/* the port's: the share of the way from the last simulation step to the next that this frame draws (tb_FrameAlpha),
   presentation only. The frames of a display faster than the ticks draw the moving objects between their last two
   tick states; 1 draws the last tick's state, as every frame that does not blend (netrec_Blends) */
extern float tb_Alpha;
/* the port's: tb_Alpha for the frame about to draw, from the wall clock since the last step's count (stamped by the
   timer, src/zig/drawclock.zig); it never goes back within one step */
float tb_FrameAlpha(void);
/* the port's: the frame's time in ticks, a fraction too, since the frame before (tb_FrameClock), for what moves by
   it and not by the ticks' steps: the camera. On the wall clock (TIMESCALE's) where it runs on it
   (netrec_WallClock), else the ticks taken, so that an unpaced game and a replay move it as their ticks; at most
   TB_CAMERA_TICKS, so that a stall does not throw it */
#define TB_CAMERA_TICKS 10
extern float tb_FrameTicks;
void tb_FrameClock(void);
/* the port's: a reader's own clock of the frame's time, for a reader that a frame may run twice or skip (the
   camera's scroll and height): the ticks since its last read as tb_FrameTicks counts them, those of the frame when
   it stood longer than TB_CAMERA_TICKS */
typedef struct TBCLOCK {
  LONGLONG qpc;
  unsigned long time;
} TBCLOCK;
float tb_ClockTicks(TBCLOCK *c);

void err_Message(char *text); /* 0x4222b0 */

void CALLBACK tb_TimerProc(UINT id, UINT msg, DWORD user, DWORD dw1,
                           DWORD dw2);                  /* 0x42e7b0 */
void tb_Tick(void); /* the port's: one tick of the time base (the timer callback's work) */
/* the port's: n ticks, at a frame with their simulation steps; the steps run (the owed ones too) */
unsigned tb_Run(unsigned n, int frame);
/* the port's: the ticks counted (tb_Pending) run on the calling (the game's) thread, at a frame TB_FRAME_TICKS at
   most */
void tb_RunPending(int frame);
int tb_Init(UINT delay, int oneshot);                   /* 0x42e8c0 */
void tb_Exit(void);                                     /* 0x42e940 */
int tb_OpenFunction(TBPROC proc, unsigned long period); /* 0x42e970 */
int tb_CloseFunction(TBPROC proc);                      /* 0x42e9d0 */
int tb_SetFunctionOff(TBPROC proc, int off);            /* 0x42ea10 */
int tb_IsFunctionOff(TBPROC proc);                      /* 0x42ea50 */

#endif
