/* The checksum log of the simulation state: see include/netsum.h for its
   use and format. The first step towards deterministic lockstep (automated network play needs a pass / fail test):
   it shows where two machines' states part, without changing either.

   What it covers: every entry of the characters (ai_Chars), the buildings (ai_lpBuildings) with the objects they
   hold, the offices (amt_Table_tbl), the player records (gm_PlayerRecsArr), the clock and the id counters. Each
   entry is read into a flat row of named 32-bit values (ns_Row: floats by their bits, pointers as the id of what
   they point to, object lists as a hash with their count), never as raw memory: no pointers, no padding, nothing
   that only one machine has (the selection, scene objects, the camera). The same rows drive the hashes and the
   detail file, which names an entry and field that differ.

   Not covered yet: the events (he_Evts; their per-kind words hold pointers for some kinds), the goods' prices, the
   history and the scene / walking state of the 3D engine. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <windows.h>
#include "ai.h"
#include "amt.h"
#include "cm.h"
#include "net.h"
#include "rng.h"
#include "simrng.h"
#include "netsum.h"

/* ---- the rows ---------------------------------------------------------------------------------------------- */

#define NS_MAXV 192 /* the most values of a row (a character has ~150) */

enum { NS_INT, NS_UINT, NS_HEX, NS_FLOAT, NS_STR };

typedef struct NSROW {
  int n;
  int local; /* the fields put now are local (ns_Local) */
  unsigned int v[NS_MAXV];
  unsigned char type[NS_MAXV];
  unsigned char loc[NS_MAXV]; /* may differ between machines by design: hashed into the part loc, not total */
  short index[NS_MAXV];       /* the array index, -1: a scalar */
  const char *name[NS_MAXV];
  const char *str[NS_MAXV]; /* NS_STR: the text (in the entry, valid while the row is in use) */
  unsigned char strLen[NS_MAXV];
} NSROW;

static void ns_Put(NSROW *r, const char *name, int index, int type, unsigned int v) {
  if (r->n >= NS_MAXV)
    return;
  r->v[r->n] = v;
  r->type[r->n] = (unsigned char)type;
  r->loc[r->n] = (unsigned char)r->local;
  r->index[r->n] = (short)index;
  r->name[r->n] = name;
  r->str[r->n] = 0;
  r->n++;
}

static void ns_Int(NSROW *r, const char *name, int v) { ns_Put(r, name, -1, NS_INT, (unsigned int)v); }
static void ns_Uint(NSROW *r, const char *name, unsigned int v) { ns_Put(r, name, -1, NS_UINT, v); }
static void ns_Hex(NSROW *r, const char *name, unsigned int v) { ns_Put(r, name, -1, NS_HEX, v); }

static void ns_Float(NSROW *r, const char *name, int index, float f) {
  unsigned int v;

  memcpy(&v, &f, sizeof(v));
  ns_Put(r, name, index, NS_FLOAT, v);
}

static void ns_Ints(NSROW *r, const char *name, const int *a, int n) {
  int i;

  for (i = 0; i < n; i++)
    ns_Put(r, name, i, NS_INT, (unsigned int)a[i]);
}

static void ns_Bytes(NSROW *r, const char *name, const unsigned char *a, int n) {
  int i;

  for (i = 0; i < n; i++)
    ns_Put(r, name, i, NS_UINT, a[i]);
}

static void ns_Floats(NSROW *r, const char *name, const float *a, int n) {
  int i;

  for (i = 0; i < n; i++)
    ns_Float(r, name, i, a[i]);
}

/* 32-bit FNV-1a of n bytes */
static unsigned int ns_Fnv32(const void *p, int n) {
  const unsigned char *b = p;
  unsigned int h = 0x811c9dc5u;

  while (n-- > 0)
    h = (h ^ *b++) * 0x01000193u;
  return h;
}

/* a text field of at most n bytes (to its terminating 0) */
static void ns_Str(NSROW *r, const char *name, const char *s, int n) {
  int len = 0, k = r->n;

  while (len < n && s[len] != 0)
    len++;
  ns_Put(r, name, -1, NS_STR, ns_Fnv32(s, len));
  if (k < r->n) {
    r->str[k] = s;
    r->strLen[k] = (unsigned char)len;
  }
}

/* ---- hashing ------------------------------------------------------------------------------------------------ */

#define NS_FNV64_BASIS 0xcbf29ce484222325ull

/* 64-bit FNV-1a, one 32-bit value (its 4 bytes, low first) */
static unsigned long long ns_Mix(unsigned long long h, unsigned int v) {
  int i;

  for (i = 0; i < 4; i++) {
    h = (h ^ (v & 0xff)) * 0x100000001b3ull;
    v >>= 8;
  }
  return h;
}

static unsigned long long ns_Mix64(unsigned long long h, unsigned long long v) {
  return ns_Mix(ns_Mix(h, (unsigned int)v), (unsigned int)(v >> 32));
}

/* a row's two hashes: of its shared values and of its local ones */
static void ns_HashRow(const NSROW *r, unsigned long long *shared, unsigned long long *local) {
  int i;

  *shared = NS_FNV64_BASIS;
  *local = NS_FNV64_BASIS;
  for (i = 0; i < r->n; i++) {
    if (r->loc[i])
      *local = ns_Mix(*local, r->v[i]);
    else
      *shared = ns_Mix(*shared, r->v[i]);
  }
}

/* ---- pointers as ids ------------------------------------------------------------------------------------------- */

#define NS_BAD_PTR 0xfffffffeu /* a pointer to none of the records it should point to */

static unsigned int ns_BldId(const AIBLD *b) {
  if (b == 0)
    return 0xffffffffu;
  if (ai_lpBuildings == 0 || b < ai_lpBuildings || b >= ai_lpBuildings + 0x100)
    return NS_BAD_PTR;
  return (unsigned int)b->id;
}

static unsigned int ns_JobId(const AIJOB *j) { return j != 0 ? (unsigned int)j->id : 0xffffffffu; }

/* an object list: its objects (and the objects they hold), in list order, as a hash and counts */
typedef struct NSOBJSUM {
  unsigned long long h;
  int objects;
  int amount; /* the sum of their counts */
  int nodes;  /* a guard against a broken (cyclic) list */
} NSOBJSUM;

#define NS_MAX_NODES 0x10000

static void ns_ObjList(const AIOBJ *o, NSOBJSUM *s, int depth) {
  for (; o != 0 && s->nodes < NS_MAX_NODES; o = o->next) {
    s->nodes++;
    s->objects++;
    s->amount += o->count;
    s->h = ns_Mix(s->h, o->id);
    s->h = ns_Mix(s->h, (unsigned int)o->objId);
    s->h = ns_Mix(s->h, (unsigned int)o->ownerId);
    s->h = ns_Mix(s->h, (unsigned int)o->holderId);
    s->h = ns_Mix(s->h, (unsigned int)o->count);
    s->h = ns_Mix(s->h, o->fill);
    s->h = ns_Mix(s->h, (unsigned char)o->flags13);
    if (ai_Goods != 0 && ai_Goods[o->id].type == 0x1d) {
      /* a cart: its data holds pointers (job24, route) and a selection bit (flags20) */
      s->h = ns_Mix(s->h, (unsigned int)o->cart.bldId);
      s->h = ns_Mix(s->h, ns_JobId(o->cart.job24));
      s->h = ns_Mix(s->h, (unsigned char)o->cart.escort);
      s->h = ns_Mix(s->h, (unsigned int)o->cart.routeIdx);
      s->h = ns_Mix(s->h, o->cart.patrolLevel);
      s->h = ns_Mix(s->h, o->cart.patrolWait);
      s->h = ns_Mix(s->h, o->cart.patrolOn);
    } else
      s->h = ns_Mix(s->h, ns_Fnv32(o->kindData, sizeof(o->kindData)));
    if (o->list != 0 && depth < 16) {
      s->h = ns_Mix(s->h, 0x7b); /* '{': the children apart from the next ones */
      ns_ObjList(o->list, s, depth + 1);
      s->h = ns_Mix(s->h, 0x7d);
    }
  }
}

static void ns_PutObjects(NSROW *r, const char *hashName, const char *countName, const char *amountName,
                          const AIOBJ *list) {
  NSOBJSUM s;

  s.h = NS_FNV64_BASIS;
  s.objects = 0;
  s.amount = 0;
  s.nodes = 0;
  ns_ObjList(list, &s, 0);
  ns_Hex(r, hashName, (unsigned int)(s.h ^ (s.h >> 32)));
  ns_Int(r, countName, s.objects);
  ns_Int(r, amountName, s.amount);
}

/* ---- the entries ---------------------------------------------------------------------------------------------- */

static void ns_Arg(NSROW *r, const char *kind, const char *ref, const char *arg, const char *ref2, const char *arg2,
                   const char *fvalue, const AIARG *a) {
  ns_Uint(r, kind, a->kind);
  ns_Int(r, ref, a->kind == 0xc ? 0 : a->ref); /* kind 0xc: a pointer (plot) */
  ns_Uint(r, arg, a->arg);
  ns_Int(r, ref2, a->ref2);
  ns_Int(r, arg2, a->arg2);
  ns_Float(r, fvalue, -1, a->fvalue);
}

/* the bits of AICHAR.flags1c8 a machine keeps for itself: "sent to work" of the daily routine (he_RunRoutine, which
   runs on the master only), the round's "staff checked" / "done" of a master's AI (ai.c, on the machine that runs it,
   ai_IsLocalMaster) and 0x10, the search for new deposits posted (ai.c, once per master); only that code reads them */
#define NS_CHF_LOCAL (AI_CHF_SENT_TO_WORK | AI_CHF_STAFF_CHECKED | AI_CHF_MASTER_DONE | 0x10)

static void ns_CharRow(NSROW *r, const AICHAR *c) {
  ns_Uint(r, "id", c->id);
  /* a human player is kind 6 on its own machine and 7 on the others: one kind here, the raw one local (ownKind) */
  ns_Uint(r, "kind", c->kind == AICHAR_NETPLAYER ? AICHAR_PLAYER : c->kind);
  ns_Uint(r, "netId", c->netId);
  ns_Uint(r, "health", c->health);
  ns_Uint(r, "sex", c->sex);
  ns_Uint(r, "age", c->age);
  ns_Uint(r, "faith", c->faith);
  ns_Uint(r, "level", c->level);
  ns_Float(r, "f010", -1, c->f010);
  ns_Float(r, "f014", -1, c->f014);
  ns_Float(r, "f018", -1, c->f018);
  ns_Float(r, "f01c", -1, c->f01c);
  ns_Float(r, "f020", -1, c->f020);
  ns_Int(r, "v024", c->v024);
  ns_Int(r, "w028", c->w028);
  ns_Hex(r, "ailments", c->ailments);
  ns_Str(r, "first", c->first, sizeof(c->first));
  ns_Str(r, "family", c->family, sizeof(c->family));
  ns_Uint(r, "w050", c->w050);
  ns_Int(r, "ref54", c->ref54);
  ns_Uint(r, "generation", c->generation);
  ns_Ints(r, "relatives", c->relatives, 8);
  ns_Float(r, "pregnancy", -1, c->pregnancy);
  ns_Bytes(r, "skills", c->skills, 5);
  ns_Floats(r, "mood", &c->mood[0][0], 14 * 3);
  ns_Uint(r, "jobId", c->jobId);
  ns_Uint(r, "title", c->title);
  ns_Uint(r, "officeKind", c->officeKind);
  ns_Uint(r, "prevOffice", c->prevOffice);
  ns_Uint(r, "appliedOffice", c->appliedOffice);
  ns_Uint(r, "secondOffice", c->secondOffice);
  ns_Int(r, "bld", (int)ns_BldId(c->bld));
  ns_Int(r, "bld2", (int)ns_BldId(c->bld2));
  ns_Int(r, "jobDays", c->jobDays);
  ns_PutObjects(r, "inventory", "invObjects", "invAmount", c->inventory);
  ns_Uint(r, "jobKind", c->jobKind);
  ns_Int(r, "picture", c->picture);
  ns_Int(r, "v190", c->v190);
  ns_Int(r, "money", c->money);
  ns_Int(r, "spent198", c->spent198);
  ns_Int(r, "wage", c->wage);
  ns_Int(r, "v1a0", c->v1a0);
  ns_Int(r, "v1a4", c->v1a4);
  ns_Int(r, "v1a8", c->v1a8);
  ns_Int(r, "donated", c->donated);
  ns_Uint(r, "b1b0", c->b1b0);
  ns_Uint(r, "heldRounds", c->heldRounds);
  ns_Uint(r, "formation", c->formation);
  ns_Uint(r, "b1c5", c->b1c5);
  ns_Hex(r, "flags1c8", c->flags1c8 & ~NS_CHF_LOCAL);
  ns_Hex(r, "flags1cc", c->flags1cc);
  ns_Float(r, "loyalty", -1, c->loyalty);
  ns_Ints(r, "worth", c->worth, 4);
  ns_Float(r, "mood3Rate", -1, c->mood3Rate);
  ns_Hex(r, "flags1e8", c->flags1e8);
  ns_Hex(r, "goodsMask", c->goodsMask);
  ns_Int(r, "v1f0", c->v1f0);
  ns_Str(r, "ownName", c->ownName, sizeof(c->ownName));
  ns_Int(r, "partner", c->partner);
  ns_Uint(r, "mask", c->mask);
  /* local: the AI's current decision (made on the machine that owns the character), the scene party */
  r->local = 1;
  ns_Uint(r, "ownKind", c->kind);
  ns_Uint(r, "sel", c->sel);
  ns_Uint(r, "prev", c->prev);
  ns_Uint(r, "act", c->act);
  ns_Arg(r, "arg1.kind", "arg1.ref", "arg1.arg", "arg1.ref2", "arg1.arg2", "arg1.fvalue", &c->arg1);
  ns_Arg(r, "arg2.kind", "arg2.ref", "arg2.arg", "arg2.ref2", "arg2.arg2", "arg2.fvalue", &c->arg2);
  ns_Int(r, "relationBias", c->relationBias);
  ns_Uint(r, "b215", c->b215);
  ns_Uint(r, "b216", c->b216);
  ns_Uint(r, "b217", c->b217);
  ns_Int(r, "partyId", c->partyId);
  /* local: the job state of a worker or master (the event it works in, the order flags, budget, product, target),
     which only the machine that runs it keeps (ai_IsLocalWorker / ai_IsLocalJob: the owner's share; sv.c sets job,
     ai_ResetJob and main.c the budget there, with no message); the others hold the copy of the hire (cm_ExHire) */
  ns_Int(r, "job", (int)ns_JobId(c->job));
  ns_Hex(r, "flags1b4", c->flags1b4);
  ns_Int(r, "budget", c->budget);
  ns_Int(r, "prod", c->prodAll);
  ns_Int(r, "target", c->target);
  /* local: the bits of flags1c8 that one machine sets for itself with no message (NS_CHF_LOCAL) */
  ns_Hex(r, "flags1c8.local", c->flags1c8 & NS_CHF_LOCAL);
  r->local = 0;
}

static void ns_BldRow(NSROW *r, const AIBLD *b) {
  int words[12];

  ns_Uint(r, "type", b->type);
  ns_Int(r, "id", b->id);
  ns_Str(r, "name", b->name, sizeof(b->name));
  ns_Uint(r, "masterId", b->masterId);
  ns_Uint(r, "owner", b->owner);
  ns_Int(r, "saved2b", b->saved2b);
  ns_Uint(r, "saved2f", b->saved2f);
  ns_Int(r, "travel30", b->travel30);
  ns_Uint(r, "side", b->side);
  ns_Int(r, "saved35", b->saved35);
  ns_Int(r, "wageRate", b->wageRate);
  ns_Int(r, "workRate", b->workRate);
  ns_Int(r, "priceRate", b->priceRate);
  ns_Float(r, "priceFactor", -1, b->priceFactor);
  ns_Int(r, "roundIncome", b->roundIncome);
  ns_Int(r, "round51", b->round51);
  ns_Int(r, "roundInterest", b->roundInterest);
  ns_Hex(r, "flags5a", b->flags5a);
  ns_Int(r, "level", b->level);
  /* the per-type data, but its pointers: the forest's plants (0x71), the graveyard's and the alchemist's
     records (0x65), as gm_FreeBuilding frees them */
  memcpy(words, b->kindData, sizeof(words));
  switch (b->type) {
  case gb_WALDSTUECK:
    ns_Ints(r, "data", words, 3);
    break;
  case gb_TOTENFELD:
  case gb_GOTTESACKER:
  case gb_FRIEDHOF:
  case gb_DOMIZIL:
  case gb_BURG:
  case gb_SCHLOSS:
    break;
  default:
    ns_Ints(r, "data", words, 12);
    break;
  }
  ns_Hex(r, "workSet.flags", b->workSet.flags);
  ns_Int(r, "workSet.budget", b->workSet.budget);
  ns_Int(r, "workSet.prod", b->workSet.prod);
  ns_Int(r, "workSet.target", b->workSet.target);
  ns_PutObjects(r, "objects", "objCount", "objAmount", b->objList);
  /* local: the panel's room and production scroll position, the chimney smoke effect */
  r->local = 1;
  ns_Uint(r, "mainRoom", b->mainRoom);
  ns_Int(r, "prodScroll", b->prodScroll);
  ns_Int(r, "smokeEffect", b->smokeEffect);
  /* local: the work budget, which the round change spreads over the buildings on every machine after the
     renovations of the masters it runs (main_EndRound: those take their cost off first, with this machine's rand());
     read by the AI of the machine that runs the master (ai.c, ai_IsLocalJob) and the owner's pages only */
  ns_Int(r, "budget", b->budget);
  r->local = 0;
}

static void ns_OfficeRow(NSROW *r, const AMTREC *o) {
  ns_Uint(r, "idx", o->idx);
  ns_Int(r, "owner", o->owner);
  ns_Uint(r, "kind", o->kind);
  ns_Int(r, "cnt", o->cnt);
  ns_Uint(r, "state", o->state);
  ns_Int(r, "x14", o->x14);
}

static void ns_PlayerRow(NSROW *r, const AIFIN *p) {
  ns_Uint(r, "w00", p->w00);
  ns_Str(r, "family", p->family, sizeof(p->family));
  ns_Int(r, "taught", p->taught);
  ns_Int(r, "saved68", p->saved68);
  ns_Int(r, "officeSentences", p->officeSentences);
  ns_Int(r, "saved70", p->saved70);
  ns_Bytes(r, "jobByGroup", p->jobByGroup, sizeof(p->jobByGroup));
  ns_Int(r, "savedA8", p->savedA8);
  /* local: the round's money statistics and their totals. Each machine keeps its own player's: main_RoundReport rolls
     and clears only that record, the mission conditions read only it, and its sums are partly booked by the player's
     own pages (the spies, carts, upgrades) and events (burglaries, gangs, ransoms) with no message */
  r->local = 1;
  ns_Int(r, "burglaryTakings", p->burglaryTakings);
  ns_Int(r, "gangTakings", p->gangTakings);
  ns_Int(r, "lootTakings", p->lootTakings);
  ns_Int(r, "ransomTakings", p->ransomTakings);
  ns_Int(r, "madeValue", p->madeValue);
  ns_Int(r, "spyPaid", p->spyPaid);
  ns_Ints(r, "missionMoney", p->missionMoney, 5);
  ns_Int(r, "upgradeSpent", p->upgradeSpent);
  ns_Int(r, "renovationSpent", p->renovationSpent);
  ns_Int(r, "loansRepaid", p->loansRepaid);
  ns_Int(r, "customerPaid", p->customerPaid);
  ns_Int(r, "cartSpent", p->cartSpent);
  ns_Int(r, "buildPaid", p->buildPaid);
  /* local: the odds of the dice and poker games, which the round change sets on the player's own machine only (and
     only that machine's games read); not the camera at all (camAngle, camPos, camRot: each player's own view) */
  r->local = 1;
  ns_Float(r, "duelBias", -1, p->duelBias);
  ns_Float(r, "tavernChance", -1, p->tavernChance);
  ns_Float(r, "pokerChance", -1, p->pokerChance);
  r->local = 0;
}

static void ns_TimeRow(NSROW *r) {
  ns_Int(r, "year", ai_Time_rec.year);
  ns_Uint(r, "hour", ai_Time_rec.hour);
  ns_Int(r, "min", ai_Time_rec.min);
  ns_Int(r, "sec", ai_Time_rec.sec);
}

static void ns_GlobRow(NSROW *r) {
  ns_Int(r, "nextObjectId", ai_NextObjectId);
  ns_Uint(r, "numPlayers", ai_NumPlayers);
  /* the simulation's generator (simrng.zig): every machine draws the same, so it is shared */
  ns_Hex(r, "simRng", simrng_State());
  ns_Uint(r, "simDraws", simrng_Draws());
  /* local: the event ids also count the records of a human player's own message boxes, which only its machine
     makes (cm_ExLongMessage); every shared event message sets the counter to the sender's (nextEventId) */
  r->local = 1;
  ns_Int(r, "eventId", ai_EventId);
  r->local = 0;
}

/* ---- the tables ------------------------------------------------------------------------------------------------ */

/* one table of entries: its tag in the detail file, its size, its rows' previous values (the detail file) */
typedef struct NSTABLE {
  const char *tag;
  int count;
  unsigned int *prev; /* count * NS_MAXV, allocated when the detail file is on */
  int *prevN;         /* the previous row's length, 0: the entry was not in use */
} NSTABLE;

enum { NS_T_TIME, NS_T_CHARS, NS_T_BLD, NS_T_OFF, NS_T_PLR, NS_T_GLOB, NS_TABLES };

static NSTABLE ns_Tables[NS_TABLES] = {
    {"time", 1}, {"c", 768}, {"b", 0x100}, {"o", 42}, {"p", 16}, {"g", 1},
};

static int ns_Enabled;
static int ns_Detail;
static char ns_Prefix[260] = "netsum";
static FILE *ns_Log;
static FILE *ns_DetailLog;
static int ns_Opened; /* tried to open the files (once: a failure is not retried every minute) */
static char ns_When[32];   /* "year <y> <hh>:<mm>", the current minute's line start */
static NSROW ns_Row;       /* static: 7 KB */

/* fills r with entry i of table t; 0 when the entry is not in use */
static int ns_FillRow(int t, int i, NSROW *r) {
  r->n = 0;
  r->local = 0;
  switch (t) {
  case NS_T_TIME:
    ns_TimeRow(r);
    return 1;
  case NS_T_CHARS:
    if (ai_Chars[i].id == 0xffff)
      return 0;
    ns_CharRow(r, &ai_Chars[i]);
    return 1;
  case NS_T_BLD:
    if (ai_lpBuildings == 0 || ai_lpBuildings[i].type == 0)
      return 0;
    ns_BldRow(r, &ai_lpBuildings[i]);
    return 1;
  case NS_T_OFF:
    ns_OfficeRow(r, &amt_Table_tbl[i]);
    return 1;
  case NS_T_PLR:
    ns_PlayerRow(r, &gm_PlayerRecsArr[i]);
    return 1;
  case NS_T_GLOB:
    ns_GlobRow(r);
    return 1;
  }
  return 0;
}

/* one value as the detail file writes it */
static void ns_WriteValue(FILE *f, const NSROW *r, int k) {
  float x;

  /* a local field (NSROW.loc) is marked "~": the comparison (tools/netsum_diff.zig) keeps it apart */
  fputc(' ', f);
  if (r->loc[k])
    fputc('~', f);
  if (r->index[k] >= 0)
    fprintf(f, "%s[%d]=", r->name[k], r->index[k]);
  else
    fprintf(f, "%s=", r->name[k]);
  switch (r->type[k]) {
  case NS_INT:
    fprintf(f, "%d", (int)r->v[k]);
    break;
  case NS_UINT:
    fprintf(f, "%u", r->v[k]);
    break;
  case NS_HEX:
    fprintf(f, "0x%x", r->v[k]);
    break;
  case NS_FLOAT:
    memcpy(&x, &r->v[k], sizeof(x));
    fprintf(f, "%.9g", (double)x); /* 9 digits: every float reads back as itself */
    break;
  case NS_STR: {
    int j;

    fputc('"', f);
    for (j = 0; j < r->strLen[k]; j++) {
      unsigned char ch = (unsigned char)r->str[k][j];

      if (ch < 0x20 || ch == '"' || ch == '\\' || ch >= 0x7f)
        fprintf(f, "\\x%02x", ch);
      else
        fputc(ch, f);
    }
    fputc('"', f);
    break;
  }
  }
}

/* the detail file's line for entry i of table t: the values that changed since the last minute (all of a new
   entry), "-" for an entry no longer in use, nothing when nothing changed */
static void ns_WriteDetail(NSTABLE *t, int i, const NSROW *r, int used) {
  unsigned int *prev = &t->prev[i * NS_MAXV];
  int n = used ? r->n : 0;
  int k, started = 0;

  if (n == 0) {
    if (t->prevN[i] != 0)
      fprintf(ns_DetailLog, "%s %s %d -\n", ns_When, t->tag, i);
    t->prevN[i] = 0;
    return;
  }
  for (k = 0; k < n; k++) {
    if (t->prevN[i] == n && prev[k] == r->v[k])
      continue;
    if (!started) {
      fprintf(ns_DetailLog, "%s %s %d", ns_When, t->tag, i);
      started = 1;
    }
    ns_WriteValue(ns_DetailLog, r, k);
    prev[k] = r->v[k];
  }
  if (started)
    fputc('\n', ns_DetailLog);
  t->prevN[i] = n;
}

static void ns_Open(void) {
  char path[300];
  int t;

  ns_Opened = 1;
  sprintf(path, "%s-p%d.log", ns_Prefix, ai_NetPlayer);
  ns_Log = fopen(path, "w");
  if (ns_Log == 0)
    return;
  fprintf(ns_Log, "# reguildx netsum 1, player %d of %d, %s\n", ai_NetPlayer, ai_NumPlayers,
          NET_OFFLINE() ? "single player" : "network game");
  if (ns_Detail) {
    for (t = 0; t < NS_TABLES; t++) {
      ns_Tables[t].prev = calloc((size_t)ns_Tables[t].count * NS_MAXV, sizeof(unsigned int));
      ns_Tables[t].prevN = calloc((size_t)ns_Tables[t].count, sizeof(int));
      if (ns_Tables[t].prev == 0 || ns_Tables[t].prevN == 0)
        return; /* without the memory, no detail file */
    }
    sprintf(path, "%s-p%d.detail", ns_Prefix, ai_NetPlayer);
    ns_DetailLog = fopen(path, "w");
  }
}

/* ---- the network trace ---------------------------------------------------------------------------------------- */

static FILE *ns_TraceFile;
static int ns_TraceMsgs = 1; /* the messages are traced until the clock runs */
static DWORD ns_TraceStart;

void netsum_Trace(const char *fmt, ...) {
  va_list ap;

  if (ns_TraceFile == 0)
    return;
  fprintf(ns_TraceFile, "%8lu ", (unsigned long)(timeGetTime() - ns_TraceStart));
  va_start(ap, fmt);
  vfprintf(ns_TraceFile, fmt, ap);
  va_end(ap);
  fputc('\n', ns_TraceFile);
  fflush(ns_TraceFile);
}

void netsum_TraceMsg(const char *dir, const void *msg) {
  const G17MSG *m = msg;

  if (ns_TraceFile == 0 || !ns_TraceMsgs)
    return;
  netsum_Trace("%s type=0x%02x sender=%u idx=%d seq=%u data=%02x %02x %02x %02x %02x %02x %02x %02x", dir, m->type,
               m->sender, m->idx, m->seq, m->data[0], m->data[1], m->data[2], m->data[3], m->data[4], m->data[5],
               m->data[6], m->data[7]);
}

/* ---- the interface ----------------------------------------------------------------------------------------------- */

void netsum_Configure(const char *cmd) {
  const char *p, *e;
  size_t n;

  if (strstr(cmd, "NETTRACE") != 0 && ns_TraceFile == 0) {
    char path[64];

    sprintf(path, "nettrace-%lu.log", (unsigned long)GetCurrentProcessId());
    ns_TraceFile = fopen(path, "w");
    ns_TraceStart = timeGetTime();
    netsum_Trace("start: %s", cmd);
  }
  p = strstr(cmd, "NETSUM");
  if (p == 0)
    return;
  ns_Enabled = 1;
  if (strstr(cmd, "NETSUMDETAIL") != 0)
    ns_Detail = 1;
  p = strstr(cmd, "NETSUM=\"");
  if (p != 0) {
    p += 8;
    e = strchr(p, '"');
    n = e != 0 ? (size_t)(e - p) : strlen(p);
    if (n > 0 && n < sizeof(ns_Prefix)) {
      memcpy(ns_Prefix, p, n);
      ns_Prefix[n] = 0;
    }
  } else if ((p = strstr(cmd, "NETSUM=")) != 0) {
    /* unquoted, to the next blank: a program that starts the game cannot pass quotes (Windows escapes them) */
    p += 7;
    n = strcspn(p, " ");
    if (n > 0 && n < sizeof(ns_Prefix)) {
      memcpy(ns_Prefix, p, n);
      ns_Prefix[n] = 0;
    }
  }
}

int netsum_On(void) { return ns_Enabled; }

void netsum_Note(const char *text) {
  if (ns_Log != 0) {
    fprintf(ns_Log, "# %s\n", text);
    fflush(ns_Log);
  }
}

void netsum_Minute(void) {
  static const char *const names[NS_TABLES] = {"time", "chars", "bld", "off", "plr", "glob"};
  unsigned long long part[NS_TABLES], local, total, sh, lh;
  int t, i, used, nchars = 0, nbld = 0;

  if (ns_TraceMsgs && ns_TraceFile != 0) {
    netsum_Trace("the clock runs (year %d %02u:%02d): no more message lines", ai_Time_rec.year, ai_Time_rec.hour,
                 ai_Time_rec.min);
    ns_TraceMsgs = 0;
  }
  if (!ns_Enabled)
    return;
  if (!ns_Opened)
    ns_Open();
  if (ns_Log == 0)
    return;
  sprintf(ns_When, "year %d %02u:%02d", ai_Time_rec.year, ai_Time_rec.hour, ai_Time_rec.min);
  local = NS_FNV64_BASIS;
  for (t = 0; t < NS_TABLES; t++) {
    part[t] = NS_FNV64_BASIS;
    for (i = 0; i < ns_Tables[t].count; i++) {
      used = ns_FillRow(t, i, &ns_Row);
      if (ns_DetailLog != 0)
        ns_WriteDetail(&ns_Tables[t], i, &ns_Row, used);
      if (!used)
        continue;
      if (t == NS_T_CHARS)
        nchars++;
      else if (t == NS_T_BLD)
        nbld++;
      ns_HashRow(&ns_Row, &sh, &lh);
      part[t] = ns_Mix64(ns_Mix(part[t], (unsigned int)i), sh);
      local = ns_Mix64(ns_Mix(ns_Mix(local, (unsigned int)t), (unsigned int)i), lh);
    }
  }
  total = NS_FNV64_BASIS;
  for (t = 0; t < NS_TABLES; t++)
    total = ns_Mix64(total, part[t]);
  fprintf(ns_Log, "%s total=%016llx", ns_When, total);
  for (t = 0; t < NS_TABLES; t++)
    fprintf(ns_Log, " %s=%016llx", names[t], part[t]);
  fprintf(ns_Log, " loc=%016llx rnd=%08x srnd=%08x nchars=%d nbld=%d\n", local, rng_State(), simrng_State(), nchars,
          nbld);
  fflush(ns_Log);
  if (ns_DetailLog != 0)
    fflush(ns_DetailLog);
}
