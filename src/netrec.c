/* The record and replay of a network game: see include/netrec.h for its use, its timing and the file. The
   port's own, for deterministic lockstep: a replay is the test that the simulation follows from the messages alone.

   The hooks are few and small: cm_ReceiveMessages counts the polls and records what it receives, cm_QueueSend
   records the sends, net.c's connect, receive and send use the recording in a replay, and main.c starts a
   replay as the recorded copy started (main_GameLoop leaves out the host's server). */
#include "sdl3_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <windows.h>
#include "cm.h"
#include "f3gm.h" /* GAME_HOST */
#include "net.h"
#include "netsum.h"
#include "netrec.h"
#include "desync.h" /* the resync's stop */
#include "main.h" /* main_Seed */
#include "tb.h"   /* the time base: d3_Time, tb_Tick */
#include "err.h"  /* err_Message */
#include "sv.h"   /* single player's clock: sv_ClockRunning, sv_ClockSeconds */
#include "f3init.h" /* init_PlayerProfileData: single player's start */
#include "vfs.h"    /* a loaded single player save's bytes */
#include "aishared.h" /* the AI's counts, reported with the frames' */
#include "ch.h"       /* DRAWLOG='s walkers */
#include "d3.h"       /* DRAWLOG='s d3_RenderUs */
#include "srv.h"      /* single player's session: srv_SoloDue */
#include "ai.h"
#include "viewchaos.h"
#include <SDL3/SDL.h> /* the fast replay's clock and profile */

#define NR_MAGIC "RGXNREC1"
#define NR_VERSION 3
#define NR_CLOCKS 5 /* the time base's state at the start: d3_Time, tb_Calls, tb_AnimTick, tb_OddTick, tb_SlowCount */
#define NR_MAXLEN ((int)offsetof(G17MSG, prev)) /* a message's bytes as the network carries them, at most */
#define NR_CITY_LEN 0x40 /* ai_CityName's, main.c (game.INI's [General] Stadt) */

enum { NR_OFF, NR_RECORD, NR_REPLAY };

static int nr_Mode;
static unsigned int nr_Polls; /* the polls since the connection (cm_ReceiveMessages while it is open) */

/* ---- the start: the local generator and the clock ----------------------------------------------------------- */

static int nr_Begun;              /* the connection is there (its first send or poll) */
static int nr_Seeded;             /* rand() was seeded with nr_LocalSeed then (netrec_Clock) */
static int nr_Clocked;            /* the time base runs on the game's thread: from the connection to its close */
static unsigned int nr_LocalSeed; /* this copy's seed of rand() */
static unsigned int nr_Clock[NR_CLOCKS];
static unsigned int nr_Syncs;     /* the points where the game's thread took the timer's ticks (nr_Sync) */
static void nr_ProfNote(void); /* the port's fast replay's profile */

/* ---- the port's LOCKSTEP (netrec.h): the server's turns are a budget of ticks ---------------------------------- */

/* the longest wait of a frame or a loop (for the socket, nr_Wait and netrec_AwaitMessage; for the timer's tick,
   netrec_AwaitTick), so that the window's events are pumped too */
#define NR_WAIT_MS 10
/* paced: a round trip of a turn's acknowledgement up to this long costs the clock nothing, the ticks that came
   while the game waited for the next turn are taken after it */
#define NR_CATCHUP_MS 250
#define NR_CATCHUP_TICKS (NR_CATCHUP_MS / TB_TICK_MS)

static int nr_Paced = 1;    /* UNPACED: a frame takes a tick whenever the budget has one, not by the timer */
static int nr_FrameSleep;   /* FRAMESLEEP=<ms> (netrec.h) */
static int nr_Fps;          /* FPS=<hz> (netrec.h) */
static int nr_DropAt;       /* DROP=<n> (netrec.h) */
static int nr_DropMinutes;
static int nr_Carry;        /* paced: the timer's ticks beyond the budget, not yet taken */
static int nr_Budgeted;   /* inside the server's turns: from netrec_EnterTurns to the connection's close */
static int nr_WorldHeld;  /* netrec_HoldWorld: until the first turn of a minute */
static int nr_BudgetEnd;  /* tb_Calls when the turns run are used up */
static unsigned long nr_TurnsClock; /* d3_Time when the turns began (netrec_Clock) */
static int nr_Acked;      /* the used-up turn's CMSYS_TURN_DONE is queued */
static int nr_Lookahead;  /* the last turn's CMSYS_TURN_LOOKAHEAD */
static Uint64 nr_SoloDue; /* paced single player: when the last turn run's last tick was due (srv_SoloDue) */
/* the frame's next turn (netrec_NextTurn): the frames' syncs so far, the turns run, those run at the last frame's
   sync, the ticks the frame took, the ticks it still takes unpaced, and whether an answer to an own message ran */
static unsigned int nr_FrameNo, nr_TurnsRun, nr_SyncTurns;
static unsigned int nr_FrameTaken, nr_FrameWant;
static int nr_OwnRan;
/* JITTER=<seed> (netrec.h): unpaced, the ticks a frame takes follow this generator's pattern */
static int nr_Jitter;
static unsigned int nr_JitterState;
/* the last turn of a minute run (single player's turns tell the session's clock units, CMSYS_TURN_UNITS): from where
   in the budget, its ticks, the units before it and per tick; netrec_MinuteUnits counts the ticks taken of it */
static struct {
  int from, ticks;
  unsigned int units, seconds;
} nr_MinuteTurn;

/* the port's single player on its in-process session: the clock last reported (nr_ReportSoloClock) */
static int nr_SoloClock[CMSYS_SOLO_CLOCK_DAY_END + 1];
static int nr_SoloClockSent;

/* nonzero while the turns run are used up: a frame then takes no tick and polls the network */
int netrec_Waiting(void) { return nr_Budgeted && tb_Calls - nr_BudgetEnd >= 0; }

int netrec_Budgeted(void) { return nr_Budgeted; }

int netrec_SimTicks(void) { return !nr_Clocked || (nr_Budgeted && !nr_WorldHeld); }

void netrec_HoldWorld(void) { nr_WorldHeld = 1; }

/* JITTER's next frame: 1 to TB_FRAME_TICKS ticks (xorshift32: a pattern of the seed alone, apart from rand() and the
   shared generators, which the frames must not move) */
static unsigned int nr_JitterTicks(void) {
  nr_JitterState ^= nr_JitterState << 13;
  nr_JitterState ^= nr_JitterState >> 17;
  nr_JitterState ^= nr_JitterState << 5;
  return 1 + nr_JitterState % TB_FRAME_TICKS;
}

/* ---- the frames' ticks inside the turns (netrec.h): what a run's frames took, reported with the detector's ----- */

static unsigned int nr_FrameTicks[TB_FRAME_TICKS + 1]; /* the frames inside the turns by the ticks they took */
static unsigned int nr_FrameSteps, nr_FrameOwed, nr_FrameStepless, nr_AwaitMulti;
static unsigned int nr_FramesReported;
/* a network game's waits for the next turn, from a TURN_DONE that found none received (after the first turn: the
   start's wait for the slowest loading is not the network's) to the turn's run, those of a tick or more: what the
   lookahead saves (docs/lockstep.md). Single player's turns come one per TURN_DONE when its clock gives them, so its
   frames wait for every one: no stall */
static Uint64 nr_DoneAt; /* SDL_GetTicks of the TURN_DONE whose next turn has not run yet, 0 none */
static int nr_TurnRan;
static unsigned int nr_TurnWaits, nr_TurnWaitMs, nr_TurnWaitMax;
static unsigned int nr_TurnWaitPeak; /* the longest since the network overview's last look (netrec_TurnStats) */

/* a frame's sync, or its next turn's (more): then the frame moves to the bucket of the ticks it took in all */
static void nr_NoteFrame(unsigned int n, unsigned int owed, unsigned int steps, int more) {
  unsigned int before = more ? nr_FrameTaken : 0;

  if (more)
    nr_FrameTicks[before < TB_FRAME_TICKS ? before : TB_FRAME_TICKS]--;
  nr_FrameTaken = before + n;
  nr_FrameTicks[nr_FrameTaken < TB_FRAME_TICKS ? nr_FrameTaken : TB_FRAME_TICKS]++;
  nr_FrameSteps += steps;
  nr_FrameOwed += owed;
  if (n + owed > steps)
    nr_FrameStepless += n + owed - steps;
  if (before <= 1 && nr_FrameTaken > 1 && cm_Awaiting)
    nr_AwaitMulti++;
}

static void nr_ReportFrames(void) {
  char buf[400 + (TB_FRAME_TICKS + 1) * 12];
  unsigned int frames = 0;
  int i, n;

  for (i = 0; i <= TB_FRAME_TICKS; i++)
    frames += nr_FrameTicks[i];
  if (frames == nr_FramesReported)
    return;
  nr_FramesReported = frames;
  n = sprintf(buf, "netrec: frames by ticks taken:");
  for (i = 0; i <= TB_FRAME_TICKS; i++)
    n += sprintf(buf + n, " %d:%u", i, nr_FrameTicks[i]);
  sprintf(buf + n,
          "; steps %u, owed %u, ticks without a step %u, multi-tick frames in an own message's wait %u; "
          "waits for a turn of a tick or more %u, %u ms, the longest %u ms",
          nr_FrameSteps, nr_FrameOwed, nr_FrameStepless, nr_AwaitMulti, nr_TurnWaits, nr_TurnWaitMs, nr_TurnWaitMax);
  netsum_Trace("%s", buf);
}

/* ---- the detector of the polls without a frame inside the turns (netrec.h) ------------------------------------ */

#define NR_SITES 20
#define NR_REPORT_MINUTES 60 /* a game hour */
#define NR_SITE_LEN 48 /* a site's part of the report: ", " the file name, ":" the line, " " the count */
/* polls in a row without a frame inside the turns: such a loop takes no ticks, so the turn it waits for never ends */
#define NR_UNFRAMED_LIMIT 10000

const char *netrec_Site;
static int nr_InWait; /* nr_Wait polls: the frame's own wait for the next turn, not a loop's */
static int nr_Slotted; /* FPS=: the frame waited for its slot (netrec_AwaitTick), nr_Wait does not wait again */
static Uint64 nr_DrawSlot; /* FPS=: the slot a message's arrival woke the frame before (netrec_AwaitDraw) */
static void nr_AwaitSlotOrMessage(void);
static int nr_Shown(void);
/* netrec_AwaitMessage: cm_TailSeqNo at the last poll, and whether a send came between it and the poll before */
static int nr_PollSeq, nr_PollAfterSend;
static int nr_InFramePoll; /* sv_RunFrame's own poll (netrec_FramePoll) */
/* a frame's sync came since the last poll outside nr_Wait (nr_Wait's polls aside: the frame's own poll after them
   would look like a loop's) */
static int nr_FramedOutsideWait;
static unsigned int nr_Unframed, nr_UnframedElsewhere, nr_UnframedReported;
static unsigned int nr_UnframedRun; /* since the last frame's sync */
static struct {
  const char *at;
  unsigned int polls;
} nr_Sites[NR_SITES];
static int nr_NSites;
static int nr_ReportMinutes; /* the minutes' first turns since the last report */

static void nr_NoteUnframed(void) {
  const char *at = netrec_Site != 0 ? netrec_Site : "(no site)";
  int i;

  nr_Unframed++;
  for (i = 0; i < nr_NSites; i++)
    if (strcmp(nr_Sites[i].at, at) == 0) {
      nr_Sites[i].polls++;
      return;
    }
  if (nr_NSites == NR_SITES) {
    nr_UnframedElsewhere++;
    return;
  }
  nr_Sites[nr_NSites].at = at;
  nr_Sites[nr_NSites].polls = 1;
  nr_NSites++;
  netsum_Trace("netrec: a poll without a frame inside the turns at %s", at);
}

/* the counts so far, when they changed, once a game hour and at the day end: the game is ended by a kill
   (tools/netsim.zig), so the last line written stands for the run up to it */
static void nr_ReportUnframed(void) {
  char buf[128 + NR_SITES * NR_SITE_LEN];
  int i, n, k;

  nr_ReportMinutes = 0;
  if (nr_Unframed == nr_UnframedReported)
    return;
  nr_UnframedReported = nr_Unframed;
  n = sprintf(buf, "netrec: polls without a frame: %u", nr_Unframed);
  for (i = 0; i < nr_NSites; i++) {
    k = snprintf(buf + n, NR_SITE_LEN, "%s %s %u", i == 0 ? ":" : ",", nr_Sites[i].at, nr_Sites[i].polls);
    n += k < NR_SITE_LEN ? k : NR_SITE_LEN - 1;
  }
  if (nr_UnframedElsewhere != 0)
    sprintf(buf + n, ", elsewhere %u", nr_UnframedElsewhere);
  netsum_Trace("%s", buf);
}

/* a wait left polling without frames would hang, its answer held until the turn it keeps from ending: the game
   stops and names it (the trace, the checksum log, the error log; tools/netsim.zig reports it as a failure) */
static void nr_StopUnframed(void) {
  char buf[160];

  nr_ReportUnframed();
  snprintf(buf, sizeof(buf), "netrec: stopped: %u polls in a row without a frame inside the turns at %s",
           nr_UnframedRun, netrec_Site != 0 ? netrec_Site : "(no site)");
  netsum_Note(buf);
  netsum_Trace("%s", buf);
  err_Message(buf);
  exit(1);
}

/* a turn's end for the hold: the next turn (the day end's minute has one too, without a minute), or the resync's
   stop, which no turn follows until the load (desync.h) */
static int nr_TurnEnd(const G17MSG *m) {
  return m->type == CMMSG_SYS && (m->data[0] == CMSYS_TURN || m->data[0] == CMSYS_RESYNC);
}

static int nr_TurnEndFrom(const G17MSG *m) {
  for (; m != 0; m = m->next)
    if (nr_TurnEnd(m))
      return 1;
  return 0;
}

int netrec_Held(const void *msg) {
  if (!nr_Budgeted)
    return 0;
  if (!netrec_Waiting() || !nr_TurnEndFrom(msg))
    return 1;
  /* unpaced, a turn runs in the frame that takes its ticks, not in one that took its own already as it came */
  return !nr_Paced && nr_Lookahead > 0 && !GAME_SOLO() && nr_FrameWant == 0;
}

void netrec_Run(const void *msg) {
  const G17MSG *m = msg;

  if (m->idx != CM_UNSEQUENCED)
    nr_OwnRan = 1;
  if (m->type == CMMSG_TIME && !GAME_SOLO())
    netrec_SetMinuteUnits(0);
  if (m->type != CMMSG_SYS)
    return;
  if (m->data[0] == CMSYS_TURN) {
    nr_TurnsRun++;
    if (nr_DoneAt != 0) {
      unsigned int ms = (unsigned int)(SDL_GetTicks() - nr_DoneAt);

      if (ms >= TB_TICK_MS) {
        nr_TurnWaits++;
        nr_TurnWaitMs += ms;
        if (ms > nr_TurnWaitMax)
          nr_TurnWaitMax = ms;
        if (ms > nr_TurnWaitPeak)
          nr_TurnWaitPeak = ms;
      }
      nr_DoneAt = 0;
    }
    nr_Lookahead = m->sys.arg[CMSYS_TURN_LOOKAHEAD];
    /* the wait for the first turn (for the slowest game's town) is not owed either: see nr_Sync */
    if (!nr_TurnRan && nr_Lookahead > 0)
      nr_Carry = 0;
    nr_TurnRan = 1;
    if (m->sys.arg[CMSYS_TURN_COUNT] != CMSYS_TURN_IDLE) {
      if (GAME_SOLO()) {
        nr_MinuteTurn.units = (unsigned int)m->sys.arg[CMSYS_TURN_UNITS];
        nr_MinuteTurn.seconds = (unsigned int)m->sys.arg[CMSYS_TURN_SECONDS];
      } else {
        /* a turn runs once the one before is used up: its ticks are whole */
        nr_MinuteTurn.units = netrec_MinuteUnits();
        nr_MinuteTurn.seconds = 1;
      }
      nr_MinuteTurn.from = nr_BudgetEnd;
      nr_MinuteTurn.ticks = m->sys.arg[CMSYS_TURN_TICKS];
      nr_WorldHeld = 0;
    }
    nr_BudgetEnd += m->sys.arg[CMSYS_TURN_TICKS];
    nr_Acked = 0;
    /* the session sends no turn before this one's TURN_DONE: its clock still stands at this turn's end */
    if (GAME_SOLO())
      nr_SoloDue = srv_SoloDue();
    if (m->sys.arg[CMSYS_TURN_COUNT] != CMSYS_TURN_IDLE && m->sys.arg[CMSYS_TURN_INDEX] == 0 &&
        ++nr_ReportMinutes >= NR_REPORT_MINUTES) {
      nr_ReportUnframed();
      nr_ReportFrames();
      ai_ReportCounts();
    }
  } else if (m->data[0] == CMSYS_DAY_END) {
    /* the next day's clock starts at its minute's start (the session's ready gate) */
    netrec_SetMinuteUnits(0);
    nr_ReportUnframed();
    nr_ReportFrames();
    ai_ReportCounts();
  }
}

void netrec_TurnStats(NRTURNSTATS *out) {
  const G17MSG *m;

  out->held = 0;
  for (m = cm_FifoRecv; m != 0; m = m->next)
    if (nr_TurnEnd(m))
      out->held++;
  out->lookahead = nr_Lookahead;
  out->waits = nr_TurnWaits;
  out->waitMs = nr_TurnWaitMs;
  out->peakMs = nr_TurnWaitPeak;
  nr_TurnWaitPeak = 0;
}

unsigned int netrec_MinuteUnits(void) {
  int taken = tb_Calls - nr_MinuteTurn.from;

  if (taken < 0)
    taken = 0;
  if (taken > nr_MinuteTurn.ticks)
    taken = nr_MinuteTurn.ticks;
  return nr_MinuteTurn.units + (unsigned int)taken * nr_MinuteTurn.seconds;
}

void netrec_SetMinuteUnits(unsigned int units) {
  memset(&nr_MinuteTurn, 0, sizeof(nr_MinuteTurn));
  nr_MinuteTurn.units = units;
}

/* the budget begins used up: the first sync queues the TURN_DONE that tells the server this machine has its town,
   and every message after it waits for the first turn */
void netrec_EnterTurns(void) {
  if (!nr_Clocked || nr_Budgeted)
    return;
  nr_Budgeted = 1;
  nr_BudgetEnd = tb_Calls;
  tb_Phase = d3_Time;
  nr_TurnsClock = d3_Time;
  nr_Carry = 0;
  nr_Acked = 0;
  nr_TurnRan = 0;
  nr_DoneAt = 0;
  nr_Lookahead = 0;
  nr_SoloDue = 0;
  nr_SoloClockSent = 0;
}

/* the port's single player on its in-process session (session.zig Solo): its clock as the game runs it, which the
   server's minutes follow, sent when it changed. The game seconds a clock update adds at the speed of the options,
   the keys or the advance to the day end; none while the clock stands: paused (tb_Paused: the pause, the menus, the
   events' and the tutorial's pauses, the focus lost), switched off (a scene, a cutscene, the day end) or at 23:00
   (sv_ClockRunning), or held by the shared run of a kind that asks (cm_PartyRunsHold), as the
   original's clock stood in their cutscenes and questions: one player waits for nobody else, and the hold follows
   the shared state alone, so that a replay sends the same; and whether the day ends at 23:00 (not in the tutorial,
   whose clock runs on) */
static void nr_ReportSoloClock(void) {
  int args[CMSYS_ARGS];
  int seconds = sv_ClockSeconds();

  memset(args, 0, sizeof(args));
  args[CMSYS_SOLO_CLOCK_SECONDS] =
      tb_Paused == 0 && sv_ClockRunning() && !cm_PartyRunsHold() ? (seconds > 0 ? seconds : 1) : 0;
  args[CMSYS_SOLO_CLOCK_UPDATE_TICKS] = SV_CLOCK_TICKS;
  args[CMSYS_SOLO_CLOCK_DAY_END] = (ai_GameFlags & GAME_TUTORIAL) == 0;
  if (nr_SoloClockSent && memcmp(args, nr_SoloClock, sizeof(nr_SoloClock)) == 0)
    return;
  if (cm_SendExSysMessage(CMSYS_SOLO_CLOCK, args) < 0)
    return;
  memcpy(nr_SoloClock, args, sizeof(nr_SoloClock));
  nr_SoloClockSent = 1;
}

/* the turn is used up (by a frame: inside the turns a poll takes no ticks): its TURN_DONE goes after its sends, the
   frame's own polls' too, single player's clock before it. A full send ring: tried again at the next sync */
static void nr_TurnDone(void) {
  int args[CMSYS_ARGS];

  if (nr_Acked || !netrec_Waiting())
    return;
  if (GAME_SOLO())
    nr_ReportSoloClock();
  memset(args, 0, sizeof(args));
  nr_Acked = cm_SendExSysMessage(CMSYS_TURN_DONE, args) >= 0;
  if (nr_Acked && nr_TurnRan && !GAME_SOLO() && !nr_TurnEndFrom(cm_FifoRecv))
    nr_DoneAt = SDL_GetTicks();
}

/* nr_Wait's wait for a message. A frame at FPS='s rate waits until its slot, unless it waited for it before its sync
   (netrec_AwaitTick), so that it is drawn in its slot as a display's frame is */
static void nr_WaitOnce(void) {
  if (GAME_SOLO() && netrec_Blends())
    return;
  if (nr_Paced && nr_Fps > 0) {
    if (!nr_Slotted)
      nr_AwaitSlotOrMessage();
    return;
  }
  net_WaitReadable(NR_WAIT_MS);
}

/* after the TURN_DONE (nr_Sync), the wait until any message comes (the next turn, or one that a frame must run: a
   SYNC another machine waits for). Paced, one wait of NR_WAIT_MS at most, so that the frame is drawn and the window's
   input taken while the clock stands; unpaced, until the message. Single player's frame that blends does not wait:
   its session's next turn comes at a poll once its tick is due, and the frame is drawn at the display's rate. A
   replay polls as its recording did, without the waits: paced once, unpaced until the poll that brought the
   recorded message. A paced replay that polled on would take the polls of the recording's next frames, so their
   messages and ticks would come in other frames */
static void nr_Wait(void) {
  int count = cm_RecvCount;

  if (nr_InWait || desync_ResyncStands())
    return;
  nr_InWait = 1;
  while (nr_Acked && netrec_Waiting() && NET_ONLINE() && cm_RecvCount == count && !nr_TurnEndFrom(cm_FifoRecv)) {
    cm_FlushSendQueue();
    cm_ReceiveMessages();
    if (cm_RecvCount != count)
      break;
    if (nr_Mode != NR_REPLAY)
      nr_WaitOnce();
    if (nr_Paced)
      break;
    if (nr_Mode != NR_REPLAY)
      SDL_PumpEvents();
  }
  nr_InWait = 0;
}

static void nr_ReadClock(unsigned int *c) {
  c[0] = d3_Time;
  c[1] = (unsigned int)tb_Calls;
  c[2] = (unsigned int)tb_AnimTick;
  c[3] = (unsigned int)tb_OddTick;
  c[4] = (unsigned int)tb_SlowCount;
}

/* SEED=<n> to this copy's seed of rand(): spread, and never 0 */
static unsigned int nr_Mix(unsigned int seed) { return seed * 0x9e3779b1u + 0x7f4a7c15u; }

/* ---- the record ---------------------------------------------------------------------------------------------- */

static char nr_Cmd[1024];
static char nr_Path[MAX_PATH];
static FILE *nr_File;
static int nr_Started; /* the header is written (at the first message: then the game's flags and record are set) */
static int nr_Dirty;   /* records since the last flush */

/* a single player game's start (netrec_SoloStart): what its game takes from the menus or the command line before the
   connection, which a replay sets from the recording */
typedef struct NRSTART {
  INIT_PLAYER profile;
  char city[NR_CITY_LEN];
  int difficulty;
} NRSTART;

static int nr_HasStart;          /* a record: netrec_SoloStart came; a replay: the recording holds a start */
static NRSTART nr_StartRec;
static char nr_SaveName[MAX_PATH]; /* a record: the save the single player game loads, empty for a new game */
static unsigned char *nr_Save;   /* a replay: the recorded save's bytes (in nr_Data), 0 for a new game */
static unsigned int nr_SaveLen;

static void nr_PutU32(unsigned int v) { fwrite(&v, 4, 1, nr_File); }

/* the save's bytes as the file holds them (vfs "n": not unpacked), so that a replay's memory file reads them as the
   recording's load read the file */
static void nr_PutSave(void) {
  VFSFILE *f = nr_SaveName[0] != 0 ? vfs_Tfopen(nr_SaveName, "rbn", vfs_Root) : 0;
  unsigned char *buf = 0;
  long len = 0;

  if (f != 0) {
    vfs_fseek(f, 0, SEEK_END);
    len = vfs_ftell(f);
    vfs_fseek(f, 0, SEEK_SET);
    buf = len > 0 ? malloc((size_t)len) : 0;
    if (buf == 0 || vfs_fread(buf, (int)len, 1, f) == (unsigned int)-1)
      len = 0;
    vfs_fclose(f);
  }
  if (nr_SaveName[0] != 0 && len == 0)
    netsum_Trace("netrec: cannot read the loaded save %s, records none", nr_SaveName);
  nr_PutU32((unsigned int)len);
  if (len > 0)
    fwrite(buf, (size_t)len, 1, nr_File);
  free(buf);
}

static void nr_Start(void) {
  unsigned int n;

  nr_Started = 1;
  nr_File = fopen(nr_Path, "wb");
  if (nr_File == 0) {
    netsum_Trace("netrec: cannot write %s", nr_Path);
    return;
  }
  fwrite(NR_MAGIC, 8, 1, nr_File);
  nr_PutU32(NR_VERSION);
  nr_PutU32((unsigned int)ai_GameFlags);
  nr_PutU32(ai_NumPlayers);
  nr_PutU32(sizeof(cm_GameNet));
  fwrite(&cm_GameNet, sizeof(cm_GameNet), 1, nr_File);
  n = (unsigned int)strlen(nr_Cmd);
  nr_PutU32(n);
  fwrite(nr_Cmd, n, 1, nr_File);
  nr_PutU32(nr_LocalSeed);
  for (n = 0; n < NR_CLOCKS; n++)
    nr_PutU32(nr_Clock[n]);
  nr_PutU32(nr_HasStart ? sizeof(nr_StartRec) : 0);
  if (nr_HasStart)
    fwrite(&nr_StartRec, sizeof(nr_StartRec), 1, nr_File);
  nr_PutSave();
  netsum_Trace("netrec: records to %s (game flags 0x%x, %d players)", nr_Path, ai_GameFlags, ai_NumPlayers);
}

static void nr_WriteRaw(char kind, unsigned int at, const void *data, unsigned short len) {
  if (!nr_Started)
    nr_Start();
  if (nr_File == 0)
    return;
  fputc(kind, nr_File);
  nr_PutU32(at);
  fwrite(&len, 2, 1, nr_File);
  fwrite(data, len, 1, nr_File);
  nr_Dirty = 1;
}

static void nr_Write(char kind, const void *msg) {
  const G17MSG *m = msg;
  unsigned short len = m->size;

  if (len > NR_MAXLEN)
    len = NR_MAXLEN;
  nr_WriteRaw(kind, nr_Polls, msg, len);
}

/* ---- the replay ---------------------------------------------------------------------------------------------- */

typedef struct NRREC {
  unsigned int poll;
  unsigned short len;
  const unsigned char *data;
  /* a message of this machine's own, back from the server (a slot, not CM_UNSEQUENCED): the type and the count
     of the recorded send it answers, the n-th send of that type (-1: none recorded) */
  short ownType;
  int ownNth;
} NRREC;

/* the replay's own sends by type, in send order: their slots and sequence numbers, and whether an answer has
   been given to them (first: the first not answered yet) */
typedef struct NROWN {
  int *slot;
  unsigned int *seq;
  unsigned char *answered;
  int n, cap, first;
} NROWN;
static NROWN nr_Own[0x100];

/* the recorded sends by type, in send order (the replay's n-th send of a type is compared with the n-th recorded) */
typedef struct NRBYTYPE {
  const NRREC **rec;
  int n;
} NRBYTYPE;
static NRBYTYPE nr_SentByType[0x100];

static unsigned char *nr_Data; /* the whole file */
static NRREC *nr_Recv, *nr_Sent, *nr_Ticks;
static int nr_NRecv, nr_NSent, nr_NTicks;
static int nr_RecvPos, nr_TickPos;
static unsigned int nr_GameFlags, nr_Players;
/* the comparison of the replay's own sends with the recorded ones: by kind of difference, the sends that differ
   at all, the poll of the first; the recorded sends the replay did not make (at its end) */
static int nr_Sends, nr_SlotDiffs, nr_SizeDiffs, nr_ContentDiffs, nr_ExtraSends;
static int nr_DiffSends, nr_MissingSends;
static unsigned int nr_FirstDiffPoll;
/* the clock: the syncs whose ticks came at another sync than recorded (the replay took another path) */
static int nr_ClockDiffs;
static int nr_Answers, nr_Remapped, nr_Unanswered; /* the answers to own sends, given to another slot, to none */
static int nr_ByContent;                          /* the answers matched to an own send by their content */

static unsigned int nr_GetU32(const unsigned char *p) {
  return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

/* the replay cannot run without its recording (it would connect for real): ends the process, exit code 3 */
static void nr_Fail(const char *why) {
  char buf[400];

  sprintf(buf, "replay: %s: %s", nr_Path, why);
  netsum_Trace("%s", buf);
  OutputDebugStringA(buf);
  TerminateProcess(GetCurrentProcess(), 3);
}

static void nr_Load(void) {
  FILE *f;
  long size;
  const unsigned char *p, *end;
  unsigned int n;
  int i;
  short *slotType;
  int *slotNth;
  int typeCount[0x100];

  f = fopen(nr_Path, "rb");
  if (f == 0)
    nr_Fail("cannot open it");
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  nr_Data = malloc(size > 0 ? (size_t)size : 1);
  if (nr_Data == 0 || fread(nr_Data, 1, (size_t)size, f) != (size_t)size)
    nr_Fail("cannot read it");
  fclose(f);
  p = nr_Data;
  end = nr_Data + size;
  if (size < 28 || memcmp(p, NR_MAGIC, 8) != 0 || nr_GetU32(p + 8) != NR_VERSION)
    nr_Fail("not a recording of this version");
  nr_GameFlags = nr_GetU32(p + 12);
  nr_Players = nr_GetU32(p + 16);
  n = nr_GetU32(p + 20);
  p += 24;
  if (n != sizeof(cm_GameNet) || p + n + 4 > end)
    nr_Fail("its game record does not fit");
  memcpy(&cm_GameNet, p, n);
  p += n;
  n = nr_GetU32(p);
  p += 4 + n;
  if (p + 4 * (1 + NR_CLOCKS) > end)
    nr_Fail("its header is cut off");
  nr_LocalSeed = nr_GetU32(p);
  for (n = 0; n < NR_CLOCKS; n++)
    nr_Clock[n] = nr_GetU32(p + 4 + 4 * n);
  p += 4 * (1 + NR_CLOCKS);
  if (p + 4 > end)
    nr_Fail("its header is cut off");
  n = nr_GetU32(p);
  p += 4;
  if ((n != 0 && n != sizeof(nr_StartRec)) || p + n + 4 > end)
    nr_Fail("its single player start does not fit");
  nr_HasStart = n != 0;
  memcpy(&nr_StartRec, p, n);
  p += n;
  nr_SaveLen = nr_GetU32(p);
  p += 4;
  if (nr_SaveLen > (unsigned int)(end - p))
    nr_Fail("its loaded save is cut off");
  nr_Save = nr_SaveLen != 0 ? (unsigned char *)p : 0;
  p += nr_SaveLen;
  /* the recorded sends' type and count by slot, while the records are indexed */
  slotType = malloc(sizeof(short) * CM_SEND_SLOTS);
  slotNth = malloc(sizeof(int) * CM_SEND_SLOTS);
  if (slotType == 0 || slotNth == 0)
    nr_Fail("no memory for its index");
  /* two passes: count, then index */
  for (i = 0; i < 2; i++) {
    const unsigned char *q = p;
    int nr = 0, ns = 0, nt = 0;

    while (q + 7 <= end) {
      unsigned short len = (unsigned short)(q[5] | (q[6] << 8));
      NRREC r;

      if (q + 7 + len > end)
        break; /* the last record, cut off when the recording copy was stopped */
      r.poll = nr_GetU32(q + 1);
      r.len = len;
      r.data = q + 7;
      r.ownType = -1;
      r.ownNth = -1;
      if (len >= 0x10 && i == 1) {
        int idx = ((const G17MSG *)r.data)->idx, type = r.data[0];

        if (q[0] == 'S' && idx >= 0) {
          slotType[idx & (CM_SEND_SLOTS - 1)] = (short)type;
          slotNth[idx & (CM_SEND_SLOTS - 1)] = typeCount[type]++;
        } else if (q[0] == 'R' && idx >= 0) {
          r.ownType = slotType[idx & (CM_SEND_SLOTS - 1)];
          r.ownNth = slotNth[idx & (CM_SEND_SLOTS - 1)];
        }
      }
      if (q[0] == 'R') {
        if (i == 1)
          nr_Recv[nr] = r;
        nr++;
      } else if (q[0] == 'S') {
        if (i == 1)
          nr_Sent[ns] = r;
        ns++;
      } else if (q[0] == 'T' && len == 4) {
        if (i == 1)
          nr_Ticks[nt] = r;
        nt++;
      }
      q += 7 + len;
    }
    if (i == 0) {
      memset(typeCount, 0, sizeof(typeCount));
      for (n = 0; n < CM_SEND_SLOTS; n++)
        slotType[n] = -1;
      nr_NRecv = nr;
      nr_NSent = ns;
      nr_NTicks = nt;
      nr_Recv = malloc(sizeof(NRREC) * (size_t)(nr + 1));
      nr_Sent = malloc(sizeof(NRREC) * (size_t)(ns + 1));
      nr_Ticks = malloc(sizeof(NRREC) * (size_t)(nt + 1));
      if (nr_Recv == 0 || nr_Sent == 0 || nr_Ticks == 0)
        nr_Fail("no memory for its index");
    }
  }
  free(slotType);
  free(slotNth);
  /* the port's: a copy that was stopped (netsim ends its games) may have written any part of its last poll's records:
     the buffer is written at each poll and also whenever it fills. A poll's messages are written after the poll's
     write, so everything before the last poll's first message is whole: its messages, its ticks, its sends. The
     replay ends before that poll, at the poll after the messages before it, and compares the sends made by then. A
     whole last poll is left out too: the file cannot tell it from a cut one */
  if (nr_NRecv > 0) {
    unsigned int last = nr_Recv[nr_NRecv - 1].poll;

    n = (unsigned int)nr_NRecv;
    while (nr_NRecv > 0 && nr_Recv[nr_NRecv - 1].poll == last)
      nr_NRecv--;
    netsum_Trace("replay: %s: the messages of its last poll %u (%u) may be cut short: left out", nr_Path, last,
                 n - (unsigned int)nr_NRecv);
  }
  for (n = 0; n < 0x100; n++) {
    nr_SentByType[n].rec = malloc(sizeof(NRREC *) * (size_t)(typeCount[n] + 1));
    if (nr_SentByType[n].rec == 0)
      nr_Fail("no memory for its index");
  }
  for (i = 0; i < nr_NSent; i++) {
    NRBYTYPE *t = &nr_SentByType[nr_Sent[i].data[0]];

    t->rec[t->n++] = &nr_Sent[i];
  }
  netsum_Trace("replay: %s: game flags 0x%x, %u players, %d messages received, %d sent, %u polls, %d clock steps, "
               "seed 0x%08x, clock %u, single player start %d, loaded save %u bytes",
               nr_Path, nr_GameFlags, nr_Players, nr_NRecv, nr_NSent, nr_NRecv > 0 ? nr_Recv[nr_NRecv - 1].poll : 0,
               nr_NTicks, nr_LocalSeed, nr_Clock[0], nr_HasStart, nr_SaveLen);
}

/* the recording is used up: notes the comparison of the sends and the clock, ends the process: exit code 0 when
   the replay made the recorded sends (in their slots, sizes and contents) and took the recorded clock steps where
   they were recorded, 4 when not (the earliest sign that it took another path) */
static void nr_End(void) {
  char buf[600];
  int i, ndue, faithful;
  static int due[0x100];

  /* the recorded sends due by now: those before this poll (the recording copy ran on after its last message) */
  for (ndue = 0; ndue < nr_NSent && nr_Sent[ndue].poll < nr_Polls; ndue++)
    due[nr_Sent[ndue].data[0]]++;
  for (i = 0; i < 0x100; i++)
    if (nr_Own[i].n < due[i])
      nr_MissingSends += due[i] - nr_Own[i].n;
  faithful = nr_DiffSends == 0 && nr_MissingSends == 0 && nr_ClockDiffs == 0;
  sprintf(buf, "replay: the recording ends after %u polls, %d messages taken (%d of them answers to own sends: %d "
               "matched by content, %d given to another slot, %d to a spare one); own sends: %d recorded (%d by now), %d made, %d "
               "equal, %d differ (%d beyond the recorded of their type, %d in another slot, %d of another size, %d "
               "with other content), %d recorded not made; clock: %u syncs, %d of %d steps taken, %d at another sync",
          nr_Polls, nr_RecvPos, nr_Answers, nr_ByContent, nr_Remapped, nr_Unanswered, nr_NSent, ndue, nr_Sends,
          nr_Sends - nr_DiffSends, nr_DiffSends, nr_ExtraSends, nr_SlotDiffs, nr_SizeDiffs, nr_ContentDiffs,
          nr_MissingSends, nr_Syncs, nr_TickPos, nr_NTicks, nr_ClockDiffs);
  /* (the steps after this sync were recorded after the last message too) */
  netsum_Note(buf);
  netsum_Trace("%s", buf);
  nr_ProfNote();
  if (faithful)
    strcpy(buf, "replay: faithful, the own sends and the clock as recorded");
  else
    sprintf(buf, "replay: NOT faithful, own sends differ from the recording from poll %u on (%d differ, %d missing), "
                 "%d clock steps elsewhere",
            nr_DiffSends != 0 ? nr_FirstDiffPoll : nr_Polls, nr_DiffSends, nr_MissingSends, nr_ClockDiffs);
  netsum_Note(buf);
  netsum_Trace("%s", buf);
  for (i = 0; i < 0x100; i++)
    if (nr_Own[i].n != due[i])
      netsum_Trace("replay: own sends of type 0x%02x: %d recorded by now, %d made", i, due[i], nr_Own[i].n);
  TerminateProcess(GetCurrentProcess(), faithful ? 0 : 4);
}

/* ---- the interface ----------------------------------------------------------------------------------------------- */

/* the value of name=<value> in cmd (quoted or to the next blank), 0 when absent */
static int nr_Arg(const char *cmd, const char *name, char *out, int size) {
  const char *r = cmd;
  int n = (int)strlen(name), k = 0;
  char end = ' ';

  while ((r = strstr(r, name)) != 0) {
    if (r == cmd || r[-1] == ' ')
      break;
    r += n;
  }
  if (r == 0)
    return 0;
  r += n;
  if (*r == '"') {
    end = '"';
    r++;
  }
  for (; *r != 0 && *r != end && k < size - 1; r++)
    out[k++] = *r;
  out[k] = 0;
  return k > 0;
}

/* ---- the port's fast replay: the drawing left out, the profile (netrec.h) ----------------------------------- */

static int nr_NoDraw;           /* NODRAW=<level>: the parts of the drawing up to this level are left out */
static int nr_DrawThis = 1;     /* this frame draws all (netrec_Pump: one every NR_DRAW_MS) */
static Uint64 nr_LastDrawn;     /* SDL_GetTicks of that frame */
static unsigned long nr_NextDraw; /* the d3_Time from which a frame draws, while the time base is the game's */
static Uint64 nr_ProfAt, nr_ProfBegin, nr_Prof[NR_PROF_PARTS];
static unsigned int nr_Frames, nr_DrawnFrames;
static int nr_Profiling;

static void nr_ProfStart(void) {
  nr_Profiling = 1;
  nr_ProfBegin = nr_ProfAt = SDL_GetPerformanceCounter();
}

void netrec_Prof(int part) {
  Uint64 now;

  if (!nr_Profiling)
    return;
  now = SDL_GetPerformanceCounter();
  nr_Prof[part] += now - nr_ProfAt;
  nr_ProfAt = now;
}

int netrec_Draws(int level) { return nr_DrawThis || level > nr_NoDraw; }

/* notes the replay's speed and where its wall time went */
static void nr_ProfNote(void) {
  static const char *names[NR_PROF_PARTS] = {"outside the frame", "ticks", "frame logic", "3D world", "2D drawing",
                                             "present"};
  double f = (double)SDL_GetPerformanceFrequency(), all;
  char buf[600];
  int i, n;

  if (!nr_Profiling)
    return;
  netrec_Prof(NR_PROF_OUTSIDE);
  all = (double)(nr_ProfAt - nr_ProfBegin) / f;
  n = sprintf(buf, "replay: profile: %.1f s from the connection, %u frames (%.2f ms each), %u drawn (NODRAW=%d):", all,
              nr_Frames, nr_Frames ? all * 1000.0 / nr_Frames : 0.0, nr_DrawnFrames, nr_NoDraw);
  for (i = 0; i < NR_PROF_PARTS; i++)
    n += sprintf(buf + n, " %s %.1f s (%.0f%%)%s", names[i], (double)nr_Prof[i] / f,
                 all > 0 ? (double)nr_Prof[i] / f * 100.0 / all : 0.0, i + 1 < NR_PROF_PARTS ? "," : "");
  netsum_Note(buf);
  netsum_Trace("%s", buf);
}

/* the connection is there (its first send or poll; the same point in a recording and its replay): rand() is
   seeded for this copy, and the game's thread takes over the time base (LOCKSTEP, a record, a replay). rand() is the
   game thread's local generator: what this copy decides alone (its own characters' AI, sent as messages) draws from
   it, so a replay needs the recorded seed. The clock: the game's thread takes its ticks at the syncs (nr_Sync: every
   poll and every frame's event pump), and the recording holds how many at which sync, so a replay's code sees the
   clock where the recording's did. */
static void nr_Begin(void) {
  nr_Begun = 1;
  if (nr_Mode != NR_REPLAY) {
    tb_RunPending(0); /* the clock read below holds the ticks counted until now, as when the timer ran them */
    nr_LocalSeed = main_SeedSet ? nr_Mix(main_Seed) : (unsigned int)timeGetTime();
    nr_ReadClock(nr_Clock);
  } else {
    d3_Time = nr_Clock[0];
    tb_Calls = (int)nr_Clock[1];
    tb_AnimTick = (int)nr_Clock[2];
    tb_OddTick = (int)nr_Clock[3];
    tb_SlowCount = (int)nr_Clock[4];
    InterlockedExchange(&tb_Pending, 0);
    sdl3_NoSleepThread = SDL_GetCurrentThreadID(); /* the port's fast replay (netrec.h) */
    nr_ProfStart();
  }
  nr_Clocked = 1;
  nr_NextDraw = d3_Time;
  srand(nr_LocalSeed);
  nr_Seeded = 1;
  netsum_Trace("netrec: rand() seeded 0x%08x, the time base on the game's thread, clock %lu", nr_LocalSeed,
               (unsigned long)d3_Time);
}

/* the game's thread takes the timer's ticks: in a record those counted since the last sync (written as a 'T'
   record of this sync's number, when any), in a replay the recorded ones of this sync. A replay that took another
   path meets the recorded steps at other syncs: it takes them late (or early, when it syncs less), and counts
   that. Past the recording's last step its clock stands (the port's: it took the timer's ticks, all those counted
   since the replay began at once, so the end of a replay depended on how long it ran). LOCKSTEP's turns
   (nr_Budgeted) take the timer's ticks up to the budget at the frames' syncs, paced, or one a frame unpaced (JITTER:
   its pattern's); a poll there takes none, so every tick of the turns runs its simulation step in a frame (tb_Run),
   at the same message point on every machine (the waits for an own message draw frames there, cm_AwaitSlot). A
   frame takes TB_FRAME_TICKS at most, its next turns' included (NR_SYNC_MORE, netrec_NextTurn), the rest stay owed
   (the carry, the timer's count); a replay takes what its recording took (the cap is in the recorded counts) */
enum { NR_SYNC_POLL, NR_SYNC_FRAME, NR_SYNC_MORE };

/* unpaced, the ticks a frame takes, drawn at its sync: those beyond the turn's end go to its next turns
   (netrec_NextTurn). Without a lookahead (single player) a frame has no next turn, and one that waits draws none: its
   pattern stays the frames' that take ticks. A replay draws them as its recording did, for the turns its frames wait
   for (nr_AwaitTurn, netrec_Held) */
static void nr_DrawWant(int kind, int left) {
  if (kind == NR_SYNC_FRAME)
    nr_FrameWant = left > 0 || nr_Lookahead > 0 ? (nr_Jitter ? nr_JitterTicks() : 1) : 0;
}

static void nr_Sync(int kind) {
  unsigned int n = 0, owed, steps;
  int frame = kind != NR_SYNC_POLL;
  int room = TB_FRAME_TICKS - (kind == NR_SYNC_MORE ? (int)nr_FrameTaken : 0);

  if (!nr_Clocked)
    return;
  if (nr_Mode != NR_REPLAY) {
    if (nr_Budgeted && !frame) {
      if (!nr_Paced) /* paced, the timer's ticks stay counted for the next frame */
        InterlockedExchange(&tb_Pending, 0);
    } else if (nr_Budgeted && nr_Paced && GAME_SOLO()) {
      int left = nr_BudgetEnd - tb_Calls;

      /* single player's turns carry the wall time's ticks already (session.zig soloTurn): the timer would pace them
         twice, on a clock of another phase, and its counts would stand owed while the next turn is not yet due */
      InterlockedExchange(&tb_Pending, 0);
      n = left <= 0 ? 0 : (unsigned int)(left < room ? left : room);
    } else if (nr_Budgeted && nr_Paced) {
      int left = nr_BudgetEnd - tb_Calls;

      if (left > room)
        left = room;
      nr_Carry += (int)InterlockedExchange(&tb_Pending, 0);
      /* with turns in flight a wait for one not yet received is a delay beyond the lookahead: the clock stands
         through it. Taken after it, its ticks would use up the turns the game holds ahead, and it would wait at
         every turn from then on */
      if (left <= 0 && nr_Lookahead > 0 && !nr_TurnEndFrom(cm_FifoRecv)) {
        tb_SinceStep += (unsigned)nr_Carry;
        nr_Carry = 0;
      }
      n = left <= 0 ? 0 : (unsigned int)(nr_Carry < left ? nr_Carry : left);
      nr_Carry -= (int)n;
      /* the ticks left over beyond the catch-up are dropped: the budget is used up (or this frame's cap), and the
         turns wait for this machine anyway */
      if (nr_Carry > NR_CATCHUP_TICKS) {
        tb_SinceStep += (unsigned)(nr_Carry - NR_CATCHUP_TICKS);
        nr_Carry = NR_CATCHUP_TICKS;
      }
    } else if (nr_Budgeted) {
      int left = nr_BudgetEnd - tb_Calls;

      InterlockedExchange(&tb_Pending, 0);
      nr_DrawWant(kind, left);
      if (left > 0)
        n = nr_FrameWant < (unsigned int)left ? nr_FrameWant : (unsigned int)left;
      nr_FrameWant -= n;
    } else {
      n = (unsigned int)tb_Pending;
      if (frame && n > TB_FRAME_TICKS)
        n = TB_FRAME_TICKS;
      InterlockedExchangeAdd(&tb_Pending, -(LONG)n);
    }
    if (n != 0 && nr_Mode == NR_RECORD)
      nr_WriteRaw('T', nr_Syncs, &n, 4);
  } else if (nr_TickPos < nr_NTicks) {
    if (nr_Budgeted && !nr_Paced)
      nr_DrawWant(kind, nr_BudgetEnd - tb_Calls);
    while (nr_TickPos < nr_NTicks && nr_Ticks[nr_TickPos].poll <= nr_Syncs) {
      if (nr_Ticks[nr_TickPos].poll != nr_Syncs && nr_ClockDiffs++ == 0) {
        char buf[200];

        sprintf(buf, "replay: the clock step of sync %u first comes at sync %u (poll %u)", nr_Ticks[nr_TickPos].poll,
                nr_Syncs, nr_Polls);
        netsum_Note(buf);
        netsum_Trace("%s", buf);
      }
      n += nr_GetU32(nr_Ticks[nr_TickPos].data);
      nr_TickPos++;
    }
    nr_FrameWant -= n < nr_FrameWant ? n : nr_FrameWant;
  } else
    InterlockedExchange(&tb_Pending, 0);
  nr_Syncs++;
  if (kind == NR_SYNC_FRAME) {
    nr_FrameNo++;
    nr_FrameTaken = 0;
    nr_OwnRan = 0;
  }
  if (frame) {
    nr_SyncTurns = nr_TurnsRun;
    nr_FramedOutsideWait = 1;
    nr_UnframedRun = 0;
  } else if (!nr_InWait && !nr_InFramePoll) {
    if (!nr_FramedOutsideWait && nr_Budgeted) {
      nr_NoteUnframed();
      if (++nr_UnframedRun >= NR_UNFRAMED_LIMIT)
        nr_StopUnframed();
    }
    nr_FramedOutsideWait = 0;
  }
  owed = frame ? tb_SimOwed : 0;
  steps = tb_Run(n, frame);
  if (frame && nr_Budgeted)
    nr_NoteFrame(n, owed, steps, kind == NR_SYNC_MORE);
  nr_TurnDone();
}

void netrec_FramePoll(int on) { nr_InFramePoll = on; }

unsigned int netrec_Frame(void) { return nr_FrameNo; }

/* an unpaced network frame that still takes ticks waits for its next turn, so that it takes its ticks whenever the
   turn arrives, and every run of the same messages has the same frames. A replay polls as its recording did, without
   the waits */
static int nr_AwaitTurn(unsigned int frame) {
  if (nr_Paced || !nr_Clocked || !nr_Budgeted || GAME_SOLO() || nr_Lookahead <= 0 || frame != nr_FrameNo ||
      nr_TurnsRun != nr_SyncTurns || nr_OwnRan || nr_FrameWant == 0 || nr_FrameTaken >= TB_FRAME_TICKS ||
      !netrec_Waiting() || nr_InWait || nr_TurnEndFrom(cm_FifoRecv) || desync_ResyncStands())
    return 0;
  nr_InWait = 1;
  while (NET_ONLINE() && !nr_TurnEndFrom(cm_FifoRecv)) {
    cm_FlushSendQueue();
    cm_ReceiveMessages();
    if (nr_TurnEndFrom(cm_FifoRecv))
      break;
    if (nr_Mode != NR_REPLAY) {
      net_WaitReadable(NR_WAIT_MS);
      SDL_PumpEvents();
    }
  }
  nr_InWait = 0;
  return nr_TurnEndFrom(cm_FifoRecv);
}

int netrec_NextTurn(unsigned int frame) {
  if (nr_AwaitTurn(frame))
    return 1;
  /* only the frame whose sync came last: one nested in a message's handler (a dialog, a wait) took its own ticks.
     An answer to an own message ends the frame's turns too: the wait for it goes on before the next turn's ticks,
     as when the next frame took them. Paced single player's frame goes on into the turn its poll brought: that turn
     carries the ticks due by now, which the next frame would take a frame late */
  if (!nr_Clocked || !nr_Budgeted || (nr_Lookahead <= 0 && !(GAME_SOLO() && nr_Paced)) || frame != nr_FrameNo ||
      nr_TurnsRun == nr_SyncTurns || nr_OwnRan || nr_FrameTaken >= TB_FRAME_TICKS || netrec_Waiting())
    return 0;
  netrec_Prof(NR_PROF_LOGIC);
  nr_Sync(NR_SYNC_MORE);
  netrec_Prof(NR_PROF_TICKS);
  return netrec_Waiting();
}

void netrec_DropMinute(void) {
  if (nr_DropAt <= 0 || nr_Mode == NR_REPLAY || ++nr_DropMinutes < nr_DropAt)
    return;
  netsum_Trace("netrec: drops its connection at its minute %d (DROP=)", nr_DropMinutes);
  /* no shutdown, no leave, no cleanup: the connection ends as a crashed or unplugged machine's does */
  TerminateProcess(GetCurrentProcess(), 0);
}

void netrec_Configure(const char *cmd) {
  char name[MAX_PATH];

  strncpy(nr_Cmd, cmd, sizeof(nr_Cmd) - 1);
  if (nr_Arg(cmd, "REPLAY=", name, sizeof(name))) {
    nr_Mode = NR_REPLAY;
    main_OwnFile(nr_Path, sizeof(nr_Path), name);
    nr_Load();
  } else if (strstr(cmd, "NETRECORD") != 0) {
    nr_Mode = NR_RECORD;
    if (!nr_Arg(cmd, "NETRECORD=", name, sizeof(name)))
      sprintf(name, "netrec-%lu.rec", (unsigned long)GetCurrentProcessId());
    main_OwnFile(nr_Path, sizeof(nr_Path), name);
  }
  if (strstr(cmd, "UNPACED") != 0)
    nr_Paced = 0;
  {
    char seed[12];

    if (nr_Arg(cmd, "JITTER=", seed, sizeof(seed))) {
      nr_Jitter = 1;
      nr_JitterState = nr_Mix((unsigned int)strtoul(seed, 0, 0)) | 1; /* xorshift stays at 0 */
    }
  }
  {
    char ms[12];

    if (nr_Arg(cmd, "FRAMESLEEP=", ms, sizeof(ms)))
      nr_FrameSleep = atoi(ms);
  }
  {
    char hz[12];

    if (nr_Arg(cmd, "FPS=", hz, sizeof(hz)) && atoi(hz) > 0)
      nr_Fps = atoi(hz);
  }
  {
    char n[12];

    if (nr_Arg(cmd, "DRAWLOG=", n, sizeof(n)) && atoi(n) > 0)
      netrec_DrawLog = atoi(n) < NR_DRAWLOG_MAX ? atoi(n) : NR_DRAWLOG_MAX;
  }
  if (strstr(cmd, "CAMTEST") != 0)
    netrec_CamTest = 1;
  {
    char n[12];

    if (nr_Arg(cmd, "VIEWCHAOS=", n, sizeof(n)))
      viewchaos_Configure((unsigned int)strtoul(n, 0, 10));
  }
  {
    char n[12];

    if (nr_Arg(cmd, "ANIMTEST=", n, sizeof(n)) && atoi(n) > 0)
      netrec_AnimTest = atoi(n);
  }
  {
    char n[12];

    if (nr_Arg(cmd, "ENGINETEST=", n, sizeof(n)))
      netrec_EngineTest = atoi(n);
    if (netrec_EngineTest & NR_ENGINE_TIME)
      d3_Time += NR_ENGINE_TIME_AHEAD;
  }
  {
    char minute[12];

    if (nr_Arg(cmd, "DROP=", minute, sizeof(minute)))
      nr_DropAt = atoi(minute);
  }
  if (strstr(cmd, "NODRAW") != 0) { /* the port's NODRAW (netrec.h) */
    char level[8];

    nr_NoDraw = nr_Arg(cmd, "NODRAW=", level, sizeof(level)) ? atoi(level) : 3;
    nr_LastDrawn = SDL_GetTicks();
  }
}

int netrec_Replaying(void) { return nr_Mode == NR_REPLAY; }

int netrec_ReplayHost(void) {
  if (nr_Mode == NR_REPLAY && (nr_GameFlags & GAME_HOST) != 0)
    return (int)nr_Players;
  return 0;
}

int netrec_ReplaySolo(void) { return nr_Mode == NR_REPLAY && (nr_GameFlags & GAME_NETWORK) == 0; }

unsigned int netrec_ReplayFlags(void) { return nr_GameFlags; }

void netrec_SoloStart(char *city, const char *save) {
  if (nr_Mode == NR_RECORD) {
    nr_HasStart = 1;
    memcpy(&nr_StartRec.profile, &init_PlayerProfileData, sizeof(nr_StartRec.profile));
    memcpy(nr_StartRec.city, city, sizeof(nr_StartRec.city));
    nr_StartRec.difficulty = ai_Difficulty;
    snprintf(nr_SaveName, sizeof(nr_SaveName), "%s", save != 0 ? save : "");
  } else if (nr_Mode == NR_REPLAY && nr_HasStart) {
    memcpy(&init_PlayerProfileData, &nr_StartRec.profile, sizeof(nr_StartRec.profile));
    memcpy(city, nr_StartRec.city, sizeof(nr_StartRec.city));
    ai_Difficulty = nr_StartRec.difficulty;
  }
}

unsigned char *netrec_Save(unsigned int *len) {
  if (nr_Mode != NR_REPLAY)
    return 0;
  *len = nr_SaveLen;
  return nr_Save;
}

void netrec_Poll(void) {
  if (!nr_Begun)
    nr_Begin();
  nr_Polls++;
  nr_PollAfterSend = cm_TailSeqNo != nr_PollSeq;
  nr_PollSeq = cm_TailSeqNo;
  nr_Sync(NR_SYNC_POLL);
  if (nr_Mode == NR_RECORD) {
    /* once per poll: a copy that is stopped (netsim ends its games) leaves whole records up to its last poll's */
    if (nr_Dirty && nr_File != 0)
      fflush(nr_File);
    nr_Dirty = 0;
  } else if (nr_Mode == NR_REPLAY && nr_RecvPos >= nr_NRecv)
    nr_End();
}

void netrec_Unconnected(void) {
  if (!nr_Clocked)
    tb_RunPending(0);
}

void netrec_Received(const void *msg) {
  if (nr_Mode == NR_RECORD)
    nr_Write('R', msg);
}

/* an own send of the replay differs from the recorded one (r, 0 when there is none): counted, the first noted
   in the checksum log, the first 20 traced */
static void nr_SendDiff(const char *what, const G17MSG *m, int nth, const G17MSG *r) {
  char buf[300];

  if (nr_DiffSends++ == 0)
    nr_FirstDiffPoll = nr_Polls;
  if (nr_DiffSends > 20)
    return;
  sprintf(buf, "replay: own send of type 0x%02x (the %d. of its type, slot %d, size %d, poll %u, sync %u) %s",
          m->type, nth + 1, m->idx, m->size, nr_Polls, nr_Syncs, what);
  if (r != 0)
    sprintf(buf + strlen(buf), " (recorded: slot %d, size %d)", r->idx, r->size);
  if (nr_DiffSends == 1)
    netsum_Note(buf);
  netsum_Trace("%s", buf);
}

void netrec_Sent(const void *msg) {
  const G17MSG *m = msg, *r;
  NROWN *own;
  NRBYTYPE *t;
  int len, nth;

  /* the hello of the start (ai_InitStates before any connection) goes nowhere */
  if (NET_OFFLINE())
    return;
  if (!nr_Begun)
    nr_Begin();
  if (nr_Mode == NR_RECORD) {
    nr_Write('S', msg);
    return;
  }
  if (nr_Mode != NR_REPLAY)
    return;
  nr_Sends++;
  own = &nr_Own[m->type];
  if (own->n == own->cap) {
    int cap = own->cap * 2 + 16;
    int *slot = realloc(own->slot, sizeof(int) * (size_t)cap);
    unsigned int *seq = slot != 0 ? realloc(own->seq, sizeof(unsigned int) * (size_t)cap) : 0;
    unsigned char *answered = seq != 0 ? realloc(own->answered, (size_t)cap) : 0;

    if (slot != 0)
      own->slot = slot;
    if (seq != 0)
      own->seq = seq;
    if (answered == 0)
      return;
    own->answered = answered;
    own->cap = cap;
  }
  nth = own->n;
  own->slot[nth] = m->idx;
  own->seq[nth] = m->seq;
  own->answered[nth] = 0;
  own->n++;
  t = &nr_SentByType[m->type];
  if (nth >= t->n) {
    nr_ExtraSends++;
    nr_SendDiff("goes beyond the recorded sends of its type", m, nth, 0);
    return;
  }
  r = (const G17MSG *)t->rec[nth]->data;
  /* the content after the head; the senders build their messages on the stack, so unused bytes may differ too */
  len = m->size > NR_MAXLEN ? NR_MAXLEN : m->size;
  if (r->size != m->size) {
    nr_SizeDiffs++;
    nr_SendDiff("differs in size", m, nth, r);
  } else if (len > 0x10 && len <= t->rec[nth]->len && memcmp(r->data, m->data, (size_t)(len - 0x10)) != 0) {
    char what[80];
    int i, first = -1, k = 0;

    for (i = 0; i < len - 0x10; i++)
      if (r->data[i] != m->data[i] && k++ == 0)
        first = i;
    sprintf(what, "differs in content (%d bytes, the first at +0x%x)", k, 0x10 + first);
    nr_ContentDiffs++;
    nr_SendDiff(what, m, nth, r);
  } else if (r->idx != m->idx) {
    nr_SlotDiffs++;
    nr_SendDiff("takes another slot", m, nth, r);
  }
}

/* FPS=: the next of hz slots a second on the wall clock, as a display's refresh comes whatever the ticks */
static Uint64 nr_NextSlot(Uint64 now) {
  Uint64 slot = SDL_NS_PER_SECOND / (Uint64)nr_Fps;

  return (now / slot + 1) * slot;
}

static void nr_AwaitSlot(void) {
  Uint64 now = SDL_GetTicksNS();

  SDL_DelayPrecise(nr_NextSlot(now) - now);
}

/* FPS=, a frame that waits for a turn: until its slot, or until a message comes, which ends the wait at once; such a
   frame runs the turn now and is drawn in its slot (netrec_AwaitDraw). It looks every NR_SLICE_NS, the link's pump's
   period (the message is not readable sooner): a wait on the connection would take a minimised window's coarse
   timer resolution, and wake late */
#define NR_SLICE_NS (1 * SDL_NS_PER_MS)

static void nr_AwaitSlotOrMessage(void) {
  Uint64 now = SDL_GetTicksNS(), end = nr_NextSlot(now);

  while (now < end && !net_WaitReadable(0)) {
    SDL_DelayPrecise(end - now < NR_SLICE_NS ? end - now : NR_SLICE_NS);
    now = SDL_GetTicksNS();
  }
  if (now < end)
    nr_DrawSlot = end;
}

void netrec_AwaitDraw(void) {
  Uint64 now = SDL_GetTicksNS();

  if (nr_DrawSlot > now)
    SDL_DelayPrecise(nr_DrawSlot - now);
  nr_DrawSlot = 0;
}

/* a shown window's present waits for the display, which holds the frame at the display's rate. Its changes are
   traced: a window counted shown whose present does not wait draws as fast as it can */
static int nr_Shown(void) {
  static int was = -1;
  int shown = main_Window != 0 && IsWindowVisible(main_Window) && !IsIconic(main_Window);

  if (shown != was && nr_Clocked)
    netsum_Trace("netrec: the window is %s at tick %lu", shown ? "shown" : "hidden", (unsigned long)d3_Time);
  was = shown;
  return shown;
}

int netrec_Blends(void) {
  return nr_Clocked && nr_Mode != NR_REPLAY && nr_Budgeted && nr_Paced && (nr_Fps > 0 || nr_Shown());
}

int netrec_WallClock(void) { return !nr_Clocked || (nr_Paced && nr_Mode != NR_REPLAY); }

int netrec_Owed(long long *stamp) {
  if (GAME_SOLO() && nr_Budgeted && nr_Paced) {
    LARGE_INTEGER now, freq;
    Sint64 since;
    int left = nr_BudgetEnd - tb_Calls;

    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    since = (Sint64)(SDL_GetTicksNS() - nr_SoloDue);
    *stamp = now.QuadPart - (LONGLONG)((double)since * (double)freq.QuadPart / 1e9);
    return left > 0 ? left : 0;
  }
  {
    int owed = (int)tb_Pending + nr_Carry;

    *stamp = InterlockedCompareExchange64(&tb_CountQpc, 0, 0);
    return owed;
  }
}

void netrec_AwaitTick(void) {
  Uint64 end, now;

  nr_Slotted = 0;
  nr_DrawSlot = 0;
  if (!nr_Clocked || nr_Mode == NR_REPLAY || nr_FrameSleep > 0 || tb_TickEvent == 0)
    return;
  /* outside the turns every game's frames take the timer's ticks, an unpaced one's too. A network game's frame that
     waits for a turn waits in nr_Wait, after its sync, where a message ends the wait; single player's waits for its
     slot all the same: its session makes the turn at the frame's poll */
  if (nr_Budgeted && (!nr_Paced || (netrec_Waiting() && !GAME_SOLO())))
    return;
  if (nr_Budgeted && nr_Fps > 0) {
    nr_AwaitSlot();
    nr_Slotted = 1;
    return;
  }
  /* the display holds the frame at its rate, above the ticks' */
  if (nr_Shown())
    return;
  /* single player's ticks are its turns', which its frame waits for in nr_Wait */
  if (nr_Budgeted && (nr_Carry > 0 || GAME_SOLO()))
    return;
  end = SDL_GetTicks() + NR_WAIT_MS;
  /* the event may stand from a tick the last frame took already: the count decides */
  while (tb_Pending == 0 && (now = SDL_GetTicks()) < end)
    if (MsgWaitForMultipleObjects(1, &tb_TickEvent, FALSE, (DWORD)(end - now), QS_ALLINPUT) != WAIT_OBJECT_0)
      break;
}

void netrec_AwaitMessage(void) {
  if (!nr_Clocked || nr_Budgeted || nr_Mode == NR_REPLAY || nr_InFramePoll || nr_PollAfterSend ||
      cm_SendFifo_ptr != 0 || net_Conn_rec.tx != 0)
    return;
  net_WaitReadable(NR_WAIT_MS);
}

void netrec_Pump(void) {
  if (nr_Profiling) /* the replay's profile */
    netrec_Prof(NR_PROF_OUTSIDE);
  /* before the sync: the frame then takes the ticks that came while it slept, as a slow machine's frame would */
  if (nr_FrameSleep > 0)
    SDL_Delay((Uint32)nr_FrameSleep);
  if (nr_Clocked)
    nr_Sync(NR_SYNC_FRAME);
  else
    tb_RunPending(1);
  if (netrec_Waiting())
    nr_Wait();
  nr_Slotted = 0;
  /* the port's NODRAW: a frame begins, drawn once every NR_DRAW_TICKS of d3_Time on the game's time base, so that
     a replay draws the frames its recording drew; else once every NR_DRAW_MS (netrec.h) */
  if (nr_NoDraw != 0 && nr_Clocked) {
    nr_DrawThis = (long)(d3_Time - nr_NextDraw) >= 0;
    if (nr_DrawThis)
      nr_NextDraw = d3_Time + NR_DRAW_TICKS;
  } else if (nr_NoDraw != 0) {
    Uint64 now = SDL_GetTicks();

    nr_DrawThis = now - nr_LastDrawn >= NR_DRAW_MS;
    if (nr_DrawThis)
      nr_LastDrawn = now;
  }
  if (nr_Profiling) {
    nr_Frames++;
    nr_DrawnFrames += nr_DrawThis;
  }
  netrec_Prof(NR_PROF_TICKS);
}

/* ---- the port's DRAWLOG= (netrec.h) --------------------------------------------------------------------------- */

/* an object's part of a line, at most: its kind, name, birth, nine coordinates and a walker's animation phases */
#define NR_DRAWLOG_WALKER 240

int netrec_DrawLog;
int netrec_CamTest;
int netrec_AnimTest;
int netrec_EngineTest;
static FILE *nr_DrawFile;

void netrec_DrawFrame(void) {
  /* the camera, the effects, walkers, carts and animals */
  static char line[384 + 3 * NR_DRAWLOG_MAX * NR_DRAWLOG_WALKER];
  char file[32], name[MAX_PATH];
  int n;

  if (!nr_Budgeted || !netrec_Draws(3))
    return;
  if (nr_DrawFile == 0) {
    sprintf(file, "drawlog-%lu.log", (unsigned long)GetCurrentProcessId());
    main_OwnFile(name, sizeof(name), file);
    nr_DrawFile = fopen(name, "w");
    if (nr_DrawFile == 0) {
      netsum_Trace("netrec: cannot write %s", name);
      netrec_DrawLog = 0;
      return;
    }
    setvbuf(nr_DrawFile, 0, _IOFBF, 1 << 16);
    netsum_Trace("netrec: draws its frames' walkers to %s", name);
  }
  n = sprintf(line, "%llu %u %g %u", (unsigned long long)(SDL_GetTicksNS() / 1000), tb_SimSteps, (double)tb_Alpha,
              d3_RenderUs);
  n += sv_DrawLogCamera(line + n);
  /* a cutscene's scene draws none of the town's walkers and effects, whose last drawn places would stand */
  if (d3_CurrentScene == 0) {
    n += d3_DrawLogEffects(line + n, (int)sizeof(line) - n - 1);
    n += ch_DrawLog(line + n, (int)sizeof(line) - n - 1, netrec_DrawLog);
  }
  line[n++] = '\n';
  fwrite(line, 1, (size_t)n, nr_DrawFile);
}

int netrec_InputOff(void) { return nr_Clocked && (nr_Mode != NR_OFF || !nr_Paced); }

void netrec_Closed(void) {
  if (nr_Mode != NR_OFF || !nr_Clocked)
    return;
  InterlockedExchange(&tb_Pending, 0);
  nr_Clocked = 0;
  nr_Begun = 0;
  nr_Budgeted = 0;
  nr_WorldHeld = 0;
  nr_Acked = 0;
}

unsigned long netrec_Clock(void) {
  /* inside the turns from their start, not the loading's ticks, which follow the wall time */
  if (nr_Seeded)
    return nr_LocalSeed + (unsigned long)(d3_Time - (nr_Budgeted ? nr_TurnsClock : 0)) * 14u;
  return timeGetTime();
}

unsigned int netrec_Connect(void) {
  netsum_Trace("replay: connected to the recording");
  return 0x52504c59u; /* "RPLY": any value but INVALID_SOCKET (the game only tests that) */
}

/* the replay's own send an answer of the recording belongs to: the first not yet answered send of its type with
   the same content (in the send ring, while its slot holds it), else the n-th of its type as recorded, if not
   answered yet; -1: none. The server's handler may change a message before it sends it back (ids it resolves),
   so the content does not always match. */
static int nr_OwnSend(const NRREC *r) {
  NROWN *own;
  const G17MSG *a = (const G17MSG *)r->data, *q;
  int i, k, len;

  if (r->ownType < 0)
    return -1;
  own = &nr_Own[r->ownType];
  len = r->len > NR_MAXLEN ? NR_MAXLEN : r->len;
  for (i = own->first, k = 0; i < own->n && k < 64; i++) {
    if (own->answered[i])
      continue;
    k++;
    q = &cm_SendRing[own->slot[i] & (CM_SEND_SLOTS - 1)];
    if (q->seq == own->seq[i] && q->size == a->size && len > 0x10 &&
        memcmp(q->data, a->data, (size_t)(len - 0x10)) == 0) {
      nr_ByContent++;
      return i;
    }
  }
  if (r->ownNth < own->n && !own->answered[r->ownNth])
    return r->ownNth;
  return -1;
}

int netrec_Recv(void *rx) {
  const NRREC *r;
  G17MSG *m = rx;
  NROWN *own;
  int i, slot;

  if (nr_RecvPos >= nr_NRecv || nr_Recv[nr_RecvPos].poll > nr_Polls)
    return 0;
  r = &nr_Recv[nr_RecvPos++];
  memcpy(rx, r->data, r->len);
  /* an answer to an own send: to the slot of the replay's send it answers (the replay may send more or fewer of a
     type than the recording, its slots then differ). Without one, a spare slot far from the ones in use: the
     handler still sees its own message (a state record, s != 0: cm_ExLongMessage keeps an own event active), and
     no waiting send gets a state that is not its own */
  if (r->len >= 0x10 && m->idx != CM_UNSEQUENCED) {
    nr_Answers++;
    i = nr_OwnSend(r);
    if (i >= 0) {
      own = &nr_Own[r->ownType];
      own->answered[i] = 1;
      while (own->first < own->n && own->answered[own->first])
        own->first++;
      slot = own->slot[i];
      if (slot != m->idx)
        nr_Remapped++;
    } else {
      nr_Unanswered++;
      slot = (cm_TailSeqNo + CM_SEND_SLOTS / 2) & (CM_SEND_SLOTS - 1);
    }
    m->idx = slot;
  }
  return 1;
}

void netrec_Send(void) {
  net_Count(net_Conn_rec.tx, net_Conn_rec.tx->len, 0);
  net_SentBytes += net_Conn_rec.tx->len;
  net_Conn_rec.tx = NULL;
  net_Conn_rec.txlen = 0;
}
