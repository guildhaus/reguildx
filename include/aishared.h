/* The AI on every machine (docs/simulation.md, the home machine and the shared region), the port's:
   src/aishared.c, the in-place sends in src/cm.c, the rules in src/zig/aishared.zig.

   The home machine. A character's home is the player index the original's gates give it (its master's gate
   0x47dd90, the job's 0x47e8b0, the worker's 0x47e840): its netId share of the players; for a worker or a job in an
   owned building its owner's; a human's his own index. One that left the game falls to the first index still in it
   (ai_LiveSlot). What still is one machine's after a part runs on every machine (an event's message of a kind that
   is not shared, he.h he_KindShared) goes from the home machine only (cm_HomeBegin).

   The shared region. Between ai_SharedBegin(part) and ai_SharedEnd a part of the AI runs on every machine alike: its
   draws come from the part's stream (simrng.h, rng.h rng_StreamBegin), and a send (cm.c cm_QueueSend) is applied in
   place: its handler runs at once as another machine's message (s 0), with the stream suspended and the queries'
   cursors kept (f3gm.h gm_SaveQueries); a group is checked whole and applied or refused whole. A party record's
   changes apply in place too, its postponement (a system message) included. A message of an event, a fight or a
   cutscene's own (class c) is refused there unless it goes from home, and a session's message too; each refusal
   and each wait for an answer inside a region is traced "ai: shared region: " (tools/netsim.zig fails a run on it).
   An event's message (its creation, post or a member's leave) of a shared kind applies in place like plain state;
   in the events' region (AI_PART_EVENTS) one of another kind goes from the home of the character it names.

   The counts. The AI's sends by part and type, those applied in place, and its executed actions by id, traced as
   "ai: sends ..." / "ai: actions ..." once a game hour and at the day end when they changed (netrec.c), which
   tools/netsim.zig prints per player. The round's part runs in a region (main.c main_RundenBeginn, main_EndRound's
   renovations), and so does the character pass's choice of an action and its execute (ai.c ai_MasterUpdate).

   A region's event searches walk the records by their id and leave out a network game's one-machine events
   (he.h he_FindOrdered, he_SeenShared); a handler run in place gives its slot the value it would give an echo's
   (cm.c cm_KeepValue: the hired or created character, the new party). */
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
/* the class of a send that names an event of the kind `kind` (-1: none) */
int cm_SharedClassOf(unsigned char type, int kind);
/* the class of a system message of the kind `kind` (CMSYS_*) */
int cm_SharedSysClass(unsigned char kind);

/* the index that runs the home `slot` now: itself while it plays, else the first of `players` not in `left` */
int ai_LiveSlot(int slot, int players, unsigned int left);

/* the home's player index of c, whether it is this machine's, the human character of c's home (for the reads the
   original made of its local player, ai_PlayerId: a shared part reads what the deciding machine read) */
int ai_HomeSlot(const struct AICHAR *c);
int ai_IsHome(const struct AICHAR *c);
struct AICHAR *ai_HomePlayer(const struct AICHAR *c);
/* whether this machine runs the first index still playing: the home of what no character owns */
int ai_IsFirstHome(void);
/* the human character of the first index still playing (ai_HomePlayer's rule), for what no character owns */
struct AICHAR *ai_FirstHomePlayer(void);

/* each player index's human character (its netId, -1 unknown): the creation of the named character (cm.c, by its
   message's sender) or the save; and the indexes that left (CMSYS_PLAYER_LEFT's sender). ai_ResetHomes at a
   connection (ai_InitStates) */
extern int ai_HomeChars[AI_HOME_SLOTS];
extern unsigned int ai_HomesLeft;
void ai_ResetHomes(void);
void ai_SetHomeChar(int slot, int netId);
void ai_HomeLeft(int slot);
/* 1 when the human h's player index left the game: his character stays a human that no machine plays */
int ai_HumanLeft(const struct AICHAR *h);

/* the part the AI code runs in (AI_PART_*, simrng.h; AI_PART_NONE outside), for its counts; returns the one before */
int ai_PartBegin(int part);
void ai_PartEnd(int prev);
int ai_CurrentPart(void);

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
/* a run of an event's handler (he.c he_RunEvents): of a shared kind in the events' region, or this machine's own */
void ai_CountEventRun(int kind, int shared);
void ai_ReportCounts(void);

#endif
