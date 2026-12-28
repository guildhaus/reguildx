/* The home machine and the shared region: see include/aishared.h. The port's own (docs/simulation.md, the shared
   region). The in-place sends of a shared region are cm.c's (cm_QueueSend), the rules
   src/zig/aishared.zig's. */
#include <stdio.h>
#include <string.h>
#include "ai.h"
#include "cm.h"
#include "main.h"
#include "netsum.h"
#include "simrng.h"
#include "aishared.h"

typedef char ai_HomeSlotsAreThePlayers[AI_HOME_SLOTS == MAIN_NET_PLAYERS_MAX ? 1 : -1];

/* ai_Actions' records (amr.c), the ids an action can have */
#define AI_ACTION_IDS 0x49

/* ---- the home machine --------------------------------------------------------------------------------------- */

int ai_HomeChars[AI_HOME_SLOTS];
unsigned int ai_HomesLeft;

void ai_ResetHomes(void) {
  int k;

  for (k = 0; k < AI_HOME_SLOTS; k++)
    ai_HomeChars[k] = -1;
  ai_HomesLeft = 0;
}

void ai_SetHomeChar(int slot, int netId) {
  if (slot >= 0 && slot < AI_HOME_SLOTS)
    ai_HomeChars[slot] = netId;
}

void ai_HomeLeft(int slot) {
  if (slot >= 0 && slot < AI_HOME_SLOTS)
    ai_HomesLeft |= 1u << slot;
}

static int ai_Players(void) { return ai_NumPlayers != 0 ? ai_NumPlayers : 1; }

/* a worker, foreman or master with a job in a building someone owns runs for the owner (0x47e840,
   0x47e8b0); a master without a job runs for itself (the original's master gate, 0x47dd90) */
static int ai_WorksForOwner(const AICHAR *c) {
  if (c->bld == 0 || c->bld->owner == 0xffff)
    return 0;
  if (c->kind == AICHAR_WORKER || c->kind == AICHAR_FOREMAN)
    return 1;
  return c->kind == AICHAR_MASTER && c->jobId != 0;
}

/* a human's index from the table, else (a save without it) its netId share: the same on every machine, where the
   human's kind is not (AICHAR_PLAYER on its own machine only) */
static int ai_HumanSlot(const AICHAR *h) {
  int k;

  for (k = 0; k < AI_HOME_SLOTS; k++)
    if (ai_HomeChars[k] == (int)h->netId)
      return k;
  return (int)(h->netId % (unsigned int)ai_Players());
}

int ai_HumanLeft(const AICHAR *h) { return (int)((ai_HomesLeft >> ai_HumanSlot(h)) & 1u); }

int ai_HomeSlot(const AICHAR *c) {
  const AICHAR *o = c;
  int slot;

  if (ai_WorksForOwner(c))
    o = &ai_Chars[c->bld->owner];
  slot = AICHAR_IS_HUMAN(o->kind) ? ai_HumanSlot(o) : (int)(o->netId % (unsigned int)ai_Players());
  return ai_LiveSlot(slot, ai_Players(), ai_HomesLeft);
}

int ai_IsHome(const AICHAR *c) { return ai_HomeSlot(c) == ai_NetPlayer; }

int ai_IsFirstHome(void) { return ai_LiveSlot(0, ai_Players(), ai_HomesLeft) == ai_NetPlayer; }

static AICHAR *ai_SlotPlayer(int slot) {
  AICHAR *p, *first = 0;
  int i;

  if (ai_HomeChars[slot] != -1 && (p = gm_FindChar(ai_HomeChars[slot])) != 0 && AICHAR_IS_HUMAN(p->kind))
    return p;
  /* a save without the table: the human whose share the slot is, else the first, in the order of ai_Chars */
  for (i = 0; i < AI_MAX_CHARS; i++) {
    p = &ai_Chars[i];
    if (p->id == 0xffff || !AICHAR_IS_HUMAN(p->kind))
      continue;
    if ((int)(p->netId % (unsigned int)ai_Players()) == slot)
      return p;
    if (first == 0)
      first = p;
  }
  return first;
}

AICHAR *ai_HomePlayer(const AICHAR *c) { return ai_SlotPlayer(ai_HomeSlot(c)); }

AICHAR *ai_FirstHomePlayer(void) { return ai_SlotPlayer(ai_LiveSlot(0, ai_Players(), ai_HomesLeft)); }

/* ---- the parts and the shared region ------------------------------------------------------------------------ */

static int ai_CurPart = AI_PART_NONE;
static int ai_Shared;

int ai_PartBegin(int part) {
  int prev = ai_CurPart;

  ai_CurPart = part;
  return prev;
}

void ai_PartEnd(int prev) { ai_CurPart = prev; }

int ai_CurrentPart(void) { return ai_CurPart; }

AISHARED ai_SharedBegin(int part) {
  AISHARED prev;

  prev.part = ai_CurPart;
  prev.shared = ai_Shared;
  simrng_AiBegin(part);
  prev.rng = rng_StreamBegin(part);
  ai_CurPart = part;
  ai_Shared = 1;
  return prev;
}

void ai_SharedEnd(AISHARED prev) {
  if (ai_Shared && !prev.shared)
    cm_SharedClose();
  rng_StreamEnd(prev.rng);
  ai_CurPart = prev.part;
  ai_Shared = prev.shared;
}

int ai_InShared(void) { return ai_Shared; }

AISHARED ai_SharedSuspend(void) {
  AISHARED prev;

  prev.part = ai_CurPart;
  prev.shared = ai_Shared;
  prev.rng = rng_StreamBegin(RNG_NO_STREAM);
  ai_Shared = 0;
  return prev;
}

void ai_SharedRefused(const char *what, int type) {
  if (type >= 0)
    netsum_Trace("ai: shared region: %s (type 0x%02x)", what, type);
  else
    netsum_Trace("ai: shared region: %s", what);
}

/* ---- the counts --------------------------------------------------------------------------------------------- */

static const char *const ai_PartNames[AI_PARTS] = {"round", "chars", "masters", "events"};
static unsigned int ai_Sends[AI_PARTS][CMMSG_COUNT];
static unsigned int ai_Applied[AI_PARTS][CMMSG_COUNT];
static unsigned int ai_Executed[AI_ACTION_IDS];
static unsigned int ai_SendsReported, ai_AppliedReported, ai_ExecutedReported;
/* the event kinds a record's byte can name; the runs of the shared kinds' handlers and of this machine's own */
#define AI_EVENT_KINDS 0x100
enum { AI_RUN_LOCAL, AI_RUN_SHARED, AI_RUN_WAYS };
static unsigned int ai_EventRuns[AI_RUN_WAYS][AI_EVENT_KINDS];
static unsigned int ai_EventRunsReported;

static void ai_Count(unsigned int table[AI_PARTS][CMMSG_COUNT], int type) {
  if (ai_CurPart >= 0 && ai_CurPart < AI_PARTS && type >= 0 && type < CMMSG_COUNT)
    table[ai_CurPart][type]++;
}

void ai_CountSend(int type) { ai_Count(ai_Sends, type); }

void ai_CountApplied(int type) { ai_Count(ai_Applied, type); }

void ai_CountAction(int act) {
  if (act >= 0 && act < AI_ACTION_IDS)
    ai_Executed[act]++;
}

void ai_CountEventRun(int kind, int shared) {
  if (kind >= 0 && kind < AI_EVENT_KINDS)
    ai_EventRuns[shared ? AI_RUN_SHARED : AI_RUN_LOCAL][kind]++;
}

/* a line's room: per part and type " 0x..:count" (11 characters at most) and the part's name */
#define AI_REPORT_LEN (64 + AI_PARTS * (16 + CMMSG_COUNT * 12))

/* "<head> round 0x0f:3 0x5a:2 | chars ... | masters ...", when the total changed since the last line */
static void ai_ReportTable(const char *head, unsigned int table[AI_PARTS][CMMSG_COUNT], unsigned int *reported) {
  static char buf[AI_REPORT_LEN];
  unsigned int total = 0;
  int part, t, n;

  for (part = 0; part < AI_PARTS; part++)
    for (t = 0; t < CMMSG_COUNT; t++)
      total += table[part][t];
  if (total == *reported)
    return;
  *reported = total;
  n = sprintf(buf, "%s", head);
  for (part = 0; part < AI_PARTS; part++) {
    n += sprintf(buf + n, "%s %s", part == 0 ? "" : " |", ai_PartNames[part]);
    for (t = 0; t < CMMSG_COUNT; t++)
      if (table[part][t] != 0)
        n += sprintf(buf + n, " 0x%02x:%u", t, table[part][t]);
  }
  netsum_Trace("%s", buf);
}

/* "ai: events: shared 0x80:3 | local 0x66:120 ...", when the total changed since the last line */
static void ai_ReportEventRuns(void) {
  static char buf[64 + AI_RUN_WAYS * AI_EVENT_KINDS * 16];
  unsigned int shared = 0, total = 0;
  int k, n;

  for (k = 0; k < AI_EVENT_KINDS; k++) {
    shared += ai_EventRuns[AI_RUN_SHARED][k];
    total += ai_EventRuns[AI_RUN_SHARED][k] + ai_EventRuns[AI_RUN_LOCAL][k];
  }
  if (total == ai_EventRunsReported)
    return;
  ai_EventRunsReported = total;
  n = sprintf(buf, "ai: events: shared %u", shared);
  for (k = 0; k < AI_EVENT_KINDS; k++)
    if (ai_EventRuns[AI_RUN_SHARED][k] != 0)
      n += sprintf(buf + n, " 0x%02x:%u", k, ai_EventRuns[AI_RUN_SHARED][k]);
  n += sprintf(buf + n, " | local %u", total - shared);
  for (k = 0; k < AI_EVENT_KINDS; k++)
    if (ai_EventRuns[AI_RUN_LOCAL][k] != 0)
      n += sprintf(buf + n, " 0x%02x:%u", k, ai_EventRuns[AI_RUN_LOCAL][k]);
  netsum_Trace("%s", buf);
}

void ai_ReportCounts(void) {
  char buf[64 + AI_ACTION_IDS * 12];
  unsigned int total = 0;
  int a, n;

  ai_ReportTable("ai: sends:", ai_Sends, &ai_SendsReported);
  ai_ReportTable("ai: applied in place:", ai_Applied, &ai_AppliedReported);
  ai_ReportEventRuns();
  for (a = 0; a < AI_ACTION_IDS; a++)
    total += ai_Executed[a];
  if (total == ai_ExecutedReported)
    return;
  ai_ExecutedReported = total;
  n = sprintf(buf, "ai: actions:");
  for (a = 0; a < AI_ACTION_IDS; a++)
    if (ai_Executed[a] != 0)
      n += sprintf(buf + n, " 0x%02x:%u", a, ai_Executed[a]);
  netsum_Trace("%s", buf);
}
