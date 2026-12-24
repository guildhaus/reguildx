/* The tools of phase 3, the AI on every machine (docs/zig-server.md, "The tools (step 3.0, before 3a)"), the port's:
   src/aishared.c, the in-place sends in src/cm.c, the rules in src/zig/aishared.zig.

   The home machine. A character's home is the player index the original's gates give it (ai.c ai_IsLocalMaster,
   ai_IsLocalJob, ai_IsLocalWorker): its netId share of the players; for a worker or a job in an owned building its
   owner's; a human's his own index. One that left the game falls to the first index still in it (ai_LiveSlot).
   What still is one machine's after a part runs on every machine (an event's message, until phases 4 and 5) goes
   from the home machine only (cm_HomeBegin).

   The shared region. Between ai_SharedBegin(part) and ai_SharedEnd a part of the AI runs on every machine alike: its
   draws come from the part's stream (simrng.h, rng.h rng_StreamBegin), and a send (cm.c cm_QueueSend) is applied in
   place: its handler runs at once as another machine's message (s 0), with the stream suspended and the queries'
   cursors kept (f3gm.h gm_SaveQueries); a group is checked whole and applied or refused whole. A message of an event,
   a party or a fight (class c) is refused there unless it goes from home, and a session's message too; each refusal
   and each wait for an answer inside a region is traced "ai: shared region: " (tools/netsim.zig fails a run on it).

   The counts. The AI's sends by part and type, those applied in place, and its executed actions by id, traced as
   "ai: sends ..." / "ai: actions ..." once a game hour and at the day end when they changed (netrec.c), which
   tools/netsim.zig prints per player. The round's part runs in a region since step 3b (main.c main_RundenBeginn,
   main_EndRound's renovations), the character pass's choice of an action since step 3c (ai.c ai_MasterUpdate), and
   the execute of the actions ai_ExecShared names since step 3d.1.

   A region's event searches walk the records by their id and leave out a network game's one-machine events
   (he.h he_FindOrdered, he_SeenShared); a handler run in place gives its slot the value it would give an echo's
   (cm.c cm_KeepValue: the hired or created character). */
#ifndef AISHARED_H
#define AISHARED_H

#include "rng.h"
#include "simrng.h" /* the parts, AI_PART_* */

struct AICHAR;

/* the player indexes a home can name (include/main.h MAIN_NET_PLAYERS_MAX) */
#define AI_HOME_SLOTS 8
/* no part: code outside the AI (ai_PartBegin) */
#define AI_PART_NONE (-1)

/* what a send does inside a shared region (src/zig/aishared.zig SendClass) */
#define CM_SHARED_IN_PLACE 0
#define CM_SHARED_GROUP_BEGIN 1
#define CM_SHARED_GROUP_END 2
#define CM_SHARED_EVENT 3
#define CM_SHARED_SESSION 4
int cm_SharedClass(unsigned char type);

/* whether the execute of action `act` (amr_b.c ai_ExecuteAction) runs in the character pass's shared region on every
   machine: phase 3d moves the actions a group per step (src/zig/aishared.zig execStep); the others run on their
   character's home machine, on rand() and sending */
int ai_ExecShared(int act);

/* the index that runs the home `slot` now: itself while it plays, else the first of `players` not in `left` */
int ai_LiveSlot(int slot, int players, unsigned int left);

/* the home's player index of c, whether it is this machine's, the human character of c's home (for the reads the
   original made of its local player, ai_PlayerId: a shared part reads what the deciding machine read) */
int ai_HomeSlot(const struct AICHAR *c);
int ai_IsHome(const struct AICHAR *c);
struct AICHAR *ai_HomePlayer(const struct AICHAR *c);

/* each player index's human character (its netId, -1 unknown): the creation of the named character (cm.c, by its
   message's sender) or the save; and the indexes that left (CMSYS_PLAYER_LEFT's sender). ai_ResetHomes at a
   connection (ai_InitStates) */
extern int ai_HomeChars[AI_HOME_SLOTS];
extern unsigned int ai_HomesLeft;
void ai_ResetHomes(void);
void ai_SetHomeChar(int slot, int netId);
void ai_HomeLeft(int slot);

/* the part the AI code runs in (AI_PART_*, simrng.h; AI_PART_NONE outside), for its counts; returns the one before */
int ai_PartBegin(int part);
void ai_PartEnd(int prev);

typedef struct AISHARED {
  int part;
  int shared;
  RNGSTREAM rng;
} AISHARED;
AISHARED ai_SharedBegin(int part);
void ai_SharedEnd(AISHARED prev);
int ai_InShared(void);
/* the region suspended while a send's handler runs in place (cm.c): the thread's own rand(), sends as on arrival */
AISHARED ai_SharedSuspend(void);
/* a region's detector: the trace line "ai: shared region: <what> (type 0x..)" */
void ai_SharedRefused(const char *what, int type);

/* the counts (above) */
void ai_CountSend(int type);
void ai_CountApplied(int type);
void ai_CountAction(int act);
void ai_ReportCounts(void);

#endif
