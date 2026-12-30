/* The checksum log of the simulation state: see include/netsum.h for its
   use and format. The first step towards deterministic lockstep (automated network play needs a pass / fail test):
   it shows where two machines' states part, without changing either.

   What it covers: every entry of the characters (ai_Chars), the buildings (ai_lpBuildings), the objects their lists
   hold (table obj, by objId: each object's fields and its place in its list), the offices (amt_Table_tbl), the
   player records (gm_PlayerRecsArr), the AP events (he_ApEvents, summed per character), the clock and the id
   counters. Each entry is read into a flat row of named 32-bit values (NSROW, include/netsumfmt.h: floats by their
   bits, pointers as the id of what they point to), never as raw memory: no pointers, no padding, nothing that only
   one machine has (the selection, scene objects, the camera, the upgrade effect's marks). The same rows drive the
   hashes and the detail file, which names an entry and field that differ. The rows, the hashes and the lines' format
   are the port's src/zig/netsum.zig; this file reads the game's state into the rows and opens the files.

   The positions (table pos): each character's scene body, each cart's, each animal's and each figure's of the shared
   scripts, where they stand and face (NS_POS_STEPS), and what their walks read besides (ns_WalkRow); in the town
   only (positions inside buildings are each machine's display). Every sim step the town bodies' places and angles
   go into the tick ring too (netsum_Tick), which a desync record writes.
   The events (table evt): every live record of he_Evts of a kind that is not shared, by its id (the records' slots
   differ between machines: a news box takes one where its human plays only); its pointers local. A news box
   (HE_OPT_TARGET_ONLY) exists on one machine by design: all of its row local. The AI's errands (table errand) and
   the shared kinds' events (table sevt, he.h he_KindShared) are tables of their own; all three in the total.
   The markets (table mkt): the town markets and their goods records (gm_Markets: demand, stock, prices).
   The history: the historical persons and events in play (hmt.c) and the KOMMENTARE key list (hst.c), in glob.
   The fight (table fight): each running fight's simulation and its fighters' copies, which every machine steps, and
   the outcomes of the fights, by their party's record until another party takes it. */
#include "sdl3_time.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include "ai.h"
#include "anm.h"
#include "am.h" /* the cannon shot */
#include "amt.h"
#include "ch.h"
#include "cm.h"
#include "d3.h" /* a fight's scene */
#include "d3_fl.h"
#include "evt.h"
#include "f3gm.h"
#include "f3init.h" /* init_SceneKey */
#include "he.h"
#include "gv.h"
#include "ahm.h" /* the alchemist candidates */
#include "he_errand.h"
#include "hmt.h"
#include "hst.h"
#include "menu.h" /* the wind */
#include "net.h"
#include "rng.h"
#include "simrng.h"
#include "sv.h"
#include "tb.h"
#include "netsum.h"
#include "netsumfmt.h"
#include "main.h" /* main_OwnFile */

/* ---- pointers as ids ------------------------------------------------------------------------------------------- */

#define NS_BAD_PTR 0xfffffffeu /* a pointer to none of the records it should point to */

static unsigned int ns_BldId(const AIBLD *b) {
  if (b == 0)
    return 0xffffffffu;
  if (ai_lpBuildings == 0 || b < ai_lpBuildings || b >= ai_lpBuildings + AI_MAX_BUILDINGS)
    return NS_BAD_PTR;
  return (unsigned int)b->id;
}

static unsigned int ns_JobId(const AIJOB *j) { return j != 0 ? (unsigned int)j->id : 0xffffffffu; }

/* ---- the objects ----------------------------------------------------------------------------------------------- */

/* where the minute's walk found an ai_Objects record: the building or character whose list holds it (directly or
   below other objects), the object that holds it and the next one of its list, by their ids (-1 none). With the
   containers' first objects (objFirst, invFirst) these links are the lists' structure and order */
typedef struct NSOBJPLACE {
  int bld;
  int chr;
  int parent;
  int next;
} NSOBJPLACE;

/* a container's list: its objects (and the objects they hold), the sum of their counts, the first one's id, and the
   records it reaches that are outside ai_Objects or already reached (a broken list: the walk stops there) */
typedef struct NSOBJSUM {
  int objects;
  int amount;
  int first;
  int broken;
} NSOBJSUM;

/* the depth of the holding objects the walk follows */
#define NS_MAX_OBJ_DEPTH 16

static NSOBJPLACE ns_ObjPlace[AI_MAX_OBJECTS];
static unsigned char ns_ObjFound[AI_MAX_OBJECTS];
/* the records found, sorted by objId for the obj table (their slots need not be alike on every machine) */
static int ns_ObjSlots[AI_MAX_OBJECTS];
static int ns_NObjs;
static NSOBJSUM ns_BldObjs[AI_MAX_BUILDINGS];
static NSOBJSUM ns_CharObjs[AI_MAX_CHARS];

static int ns_ObjSlot(const AIOBJ *o) {
  if (o < ai_Objects || o >= ai_Objects + AI_MAX_OBJECTS)
    return -1;
  return (int)(o - ai_Objects);
}

static void ns_WalkObjects(const AIOBJ *list, int bld, int chr, int parent, NSOBJSUM *s, int depth) {
  const AIOBJ *o;
  NSOBJPLACE *p;
  int k;

  for (o = list; o != 0; o = o->next) {
    k = ns_ObjSlot(o);
    if (k < 0 || ns_ObjFound[k]) {
      s->broken++;
      return;
    }
    ns_ObjFound[k] = 1;
    ns_ObjSlots[ns_NObjs++] = k;
    s->objects++;
    s->amount += o->count;
    p = &ns_ObjPlace[k];
    p->bld = bld;
    p->chr = chr;
    p->parent = parent;
    p->next = o->next != 0 ? o->next->objId : -1;
    if (o->list != 0 && depth < NS_MAX_OBJ_DEPTH)
      ns_WalkObjects(o->list, bld, chr, o->objId, s, depth + 1);
  }
}

static void ns_WalkList(const AIOBJ *list, int bld, int chr, NSOBJSUM *s) {
  s->objects = 0;
  s->amount = 0;
  s->first = list != 0 ? list->objId : -1;
  s->broken = 0;
  ns_WalkObjects(list, bld, chr, -1, s, 0);
}

static int ns_ObjOrder(const void *a, const void *b) {
  int x = ai_Objects[*(const int *)a].objId, y = ai_Objects[*(const int *)b].objId;

  return x < y ? -1 : x > y;
}

/* the objects the characters' inventories and the buildings' lists hold, the characters' first */
static void ns_CollectObjects(void) {
  int i;

  ns_NObjs = 0;
  if (ai_Objects == 0)
    return;
  memset(ns_ObjFound, 0, sizeof(ns_ObjFound));
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != AI_NO_CHAR)
      ns_WalkList(ai_Chars[i].inventory, -1, ai_Chars[i].id, &ns_CharObjs[i]);
  for (i = 0; ai_lpBuildings != 0 && i < AI_MAX_BUILDINGS; i++)
    if (ai_lpBuildings[i].type != 0)
      ns_WalkList(ai_lpBuildings[i].objList, ai_lpBuildings[i].id, -1, &ns_BldObjs[i]);
  qsort(ns_ObjSlots, ns_NObjs, sizeof(ns_ObjSlots[0]), ns_ObjOrder);
}

/* each character's AP events summed by their character slot (HEAPEVENT.chr, he.c he_SumApEvents), and the rounds its
   used entries have left (he_CountDownApEvents frees an entry at 0) */
static int ns_ApIncome[AI_MAX_CHARS], ns_ApEventCost[AI_MAX_CHARS], ns_ApRounds[AI_MAX_CHARS];

static void ns_CollectApEvents(void) {
  const HEAPEVENT *e;

  memset(ns_ApIncome, 0, sizeof(ns_ApIncome));
  memset(ns_ApEventCost, 0, sizeof(ns_ApEventCost));
  memset(ns_ApRounds, 0, sizeof(ns_ApRounds));
  for (e = he_ApEvents; e < he_ApEvents + sizeof(he_ApEvents) / sizeof(he_ApEvents[0]); e++) {
    if (e->chr < 0 || e->chr >= AI_MAX_CHARS)
      continue;
    ns_ApIncome[e->chr] += e->apIncome;
    ns_ApEventCost[e->chr] += e->cost;
    if (e->apIncome != 0 || e->cost != 0 || e->name[0] != 0)
      ns_ApRounds[e->chr] += e->roundsLeft;
  }
}

static void ns_PutList(NSROW *r, const char *first, const char *count, const char *amount, const char *broken,
                       const NSOBJSUM *s) {
  ns_Int(r, first, s->first);
  ns_Int(r, count, s->objects);
  ns_Int(r, amount, s->amount);
  ns_Int(r, broken, s->broken);
}

/* the kind data's bytes as words, the last one padded: a difference names its word */
#define NS_OBJ_DATA_WORDS ((int)((sizeof(((AIOBJ *)0)->kindData) + sizeof(int) - 1) / sizeof(int)))

static void ns_ObjRow(NSROW *r, const AIOBJ *o, const NSOBJPLACE *p) {
  int words[NS_OBJ_DATA_WORDS];

  ns_Int(r, "objId", o->objId);
  ns_Uint(r, "kind", o->id);
  ns_Int(r, "inBld", p->bld);
  ns_Int(r, "inChr", p->chr);
  ns_Int(r, "parent", p->parent);
  ns_Int(r, "next", p->next);
  ns_Int(r, "owner", o->ownerId);
  ns_Int(r, "holder", o->holderId);
  ns_Int(r, "count", o->count);
  ns_Uint(r, "fill", o->fill);
  ns_Hex(r, "flags13", (unsigned char)o->flags13);
  if (ai_Goods != 0 && ai_Goods[o->id].type == AI_GOODS_CART) {
    /* a cart: its data holds pointers (job24, route) */
    ns_Int(r, "cartBld", o->cart.bldId);
    ns_Hex(r, "flags20", (unsigned char)o->cart.flags20);
    ns_Int(r, "job24", (int)ns_JobId(o->cart.job24));
    ns_Int(r, "escort", o->cart.escort);
    ns_Int(r, "routeIdx", o->cart.routeIdx);
    ns_Uint(r, "patrolLevel", o->cart.patrolLevel);
    ns_Uint(r, "patrolWait", o->cart.patrolWait);
    ns_Uint(r, "patrolOn", o->cart.patrolOn);
  } else {
    memset(words, 0, sizeof(words));
    memcpy(words, o->kindData, sizeof(o->kindData));
    ns_Ints(r, "data", words, NS_OBJ_DATA_WORDS);
  }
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

/* NS_CHF_STAFF: the round's "staff checked" of a master and his workers (ai.c ai_CheckFreeStaff, ai_SendFreeSpies; a
   crime master's ai_CheckFreeThieves, ai_SendFreeThieves), alike where the master runs on every machine.
   NS_CHF_MASTER: the round's bits of a master's AI, alike there too */
#define NS_CHF_STAFF AI_CHF_STAFF_CHECKED
#define NS_CHF_MASTER (AI_CHF_MASTER_DONE | AI_CHF_DEPOSITS_ORDERED)

/* a body's shared place (docs/simulation.md, interiors): its scene by its key (a building's or a room's interior,
   whose slot is each machine's), its shared queue by each action's type, count and stop, whose head is what the body
   does there, its spot in its building (ch.c ch_SendToSpot) and the object in its right hand, which the saves hold. A
   walk's arguments name a scene slot, and the presentation's and parked walks are each machine's, so neither is in
   it; a town body's walk state is in its pos row */
static void ns_Place(NSROW *r, CHARACTER *ch) {
  const CHACTION *a;
  unsigned int h = 0;
  int fields[3], n = 0;

  if (ch == 0) {
    ns_Int(r, "scene", -1);
    return;
  }
  ns_Int(r, "scene", init_SceneKey(d3t_SceneIndex(ch->scene)));
  for (a = CH_ACTIONS(ch); a != 0; a = a->next, n++) {
    fields[0] = (int)a->type;
    fields[1] = a->count;
    fields[2] = a->stop;
    h = h * 16777619u + ns_Fnv32(fields, sizeof(fields));
  }
  ns_Int(r, "queue", n);
  ns_Hex(r, "queue.acts", h);
  fields[0] = ch->spotScene;
  fields[1] = (int)ch->spotKey;
  fields[2] = (int)ns_Fnv32(ch->spot, (int)strlen(ch->spot));
  ns_Hex(r, "spot", ns_Fnv32(fields, sizeof(fields)));
  ns_Hex(r, "hand", ns_Fnv32(ch_SharedRightHand(ch), (int)strlen(ch_SharedRightHand(ch))));
}

/* the humans' worth (gm_GetWorth: cash, and per owned building its equipment's value at its condition and its
   stall's goods) and the parts, by character and building slot; -1 none. Taken with the global searches' cursors kept
   (gm_SaveQueries), as the minute's message can come inside a search. The prices' cache it may fill holds the same
   value whoever fills it first (f3gmt.c gm_ItemPrice) */
static int ns_Worths[AI_MAX_CHARS], ns_Cash[AI_MAX_CHARS];
static int ns_Equip[AI_MAX_BUILDINGS], ns_Stall[AI_MAX_BUILDINGS];

static void ns_CollectWorth(void) {
  GMQUERIES q;
  AICHAR *c;
  AIBLD *b;
  int i;

  for (i = 0; i < AI_MAX_BUILDINGS; i++)
    ns_Equip[i] = ns_Stall[i] = -1;
  for (i = 0; i < AI_MAX_CHARS; i++)
    ns_Worths[i] = ns_Cash[i] = -1;
  if (ai_lpBuildings == 0 || ai_Goods == 0)
    return;
  gm_SaveQueries(&q);
  for (i = 0; i < AI_MAX_CHARS; i++) {
    c = &ai_Chars[i];
    if (c->id == AI_NO_CHAR || !AICHAR_IS_HUMAN(c->kind))
      continue;
    ns_Worths[i] = gm_GetWorth((unsigned short)i);
    ns_Cash[i] = gm_CharCash(c);
    for (b = gm_BuildQuery(1, 3, i); b != 0; b = gm_BuildNext()) {
      ns_Equip[b - ai_lpBuildings] = gm_EquipmentValue(b, b->condition);
      ns_Stall[b - ai_lpBuildings] = gm_StallValue(b);
    }
  }
  gm_RestoreQueries(&q);
}

static void ns_CharRow(NSROW *r, const AICHAR *c) {
  ns_Uint(r, "id", c->id);
  /* a human player is kind 6 on its own machine and 7 on the others: one kind here, the raw one local (ownKind) */
  ns_Uint(r, "kind", c->kind == AICHAR_NETPLAYER ? AICHAR_PLAYER : c->kind);
  ns_Uint(r, "netId", c->netId);
  ns_Uint(r, "lifeState", c->lifeState);
  ns_Uint(r, "sex", c->sex);
  ns_Uint(r, "age", c->age);
  ns_Uint(r, "faith", c->faith);
  ns_Uint(r, "titleLevel", c->titleLevel);
  ns_Float(r, "birthVitality", -1, c->birthVitality);
  ns_Float(r, "vitalityLoss", -1, c->vitalityLoss);
  ns_Float(r, "adultVitality", -1, c->adultVitality);
  ns_Float(r, "vitality", -1, c->vitality);
  ns_Float(r, "adultAge", -1, c->adultAge);
  ns_Int(r, "healthOffset", c->healthOffset);
  ns_Int(r, "deathYear", c->deathYear);
  ns_Hex(r, "ailments", c->ailments);
  ns_Str(r, "first", c->first, sizeof(c->first));
  ns_Str(r, "family", c->family, sizeof(c->family));
  ns_Uint(r, "familyId", c->familyId);
  ns_Int(r, "crestPicture", c->crestPicture);
  ns_Uint(r, "generation", c->generation);
  ns_Ints(r, "relatives", c->relatives, 8);
  ns_Float(r, "pregnancy", -1, c->pregnancy);
  ns_Bytes(r, "skills", c->skills, 5);
  ns_Floats(r, "desires", &c->desires[0].growth, AI_DESIRES * 3);
  ns_Uint(r, "professionTitle", c->professionTitle);
  ns_Uint(r, "staffKind", c->staffKind);
  ns_Uint(r, "officeKind", c->officeKind);
  ns_Uint(r, "prevOffice", c->prevOffice);
  ns_Uint(r, "appliedOffice", c->appliedOffice);
  ns_Uint(r, "secondOffice", c->secondOffice);
  ns_Int(r, "workplace", (int)ns_BldId(c->workplace));
  ns_Int(r, "residence", (int)ns_BldId(c->residence));
  ns_Int(r, "jobDays", c->jobDays);
  ns_PutList(r, "invFirst", "invObjects", "invAmount", "invBroken", &ns_CharObjs[c - ai_Chars]);
  ns_Uint(r, "jobKind", c->jobKind);
  ns_Int(r, "picture", c->picture);
  ns_Int(r, "apPerRound", c->apPerRound);
  ns_Int(r, "ap", c->actionPoints);
  /* the sums of its AP events (he_ApEvents): main_RundenBeginn adds their income to `ap` on every machine, and
     its player's machine takes their cost, money, at the round change (main_BeginPlayerRound) */
  ns_Int(r, "apIncome", ns_ApIncome[c - ai_Chars]);
  ns_Int(r, "apEventCost", ns_ApEventCost[c - ai_Chars]);
  ns_Int(r, "apRounds", ns_ApRounds[c - ai_Chars]);
  ns_Int(r, "goodsBought", c->goodsBought);
  ns_Int(r, "earnings", c->earnings);
  ns_Int(r, "kontorTrade", c->kontorTrade);
  ns_Int(r, "kontorTradeReverse", c->kontorTradeReverse);
  ns_Int(r, "inheritance", c->inheritance);
  ns_Int(r, "donated", c->donated);
  ns_Uint(r, "handoutChance", c->handoutChance);
  ns_Uint(r, "heldRounds", c->heldRounds);
  ns_Uint(r, "formation", c->formation);
  ns_Uint(r, "weaponWear", c->weaponWear);
  ns_Hex(r, "flags1c8", c->flags1c8 & ~(NS_CHF_STAFF | NS_CHF_MASTER));
  ns_Hex(r, "flags1cc", c->flags1cc);
  ns_Float(r, "loyalty", -1, c->loyalty);
  ns_Ints(r, "worth", c->worth, 4);
  ns_Float(r, "moneyDesireRate", -1, c->moneyDesireRate);
  ns_Hex(r, "flags1e8", c->flags1e8);
  ns_Hex(r, "goodsMask", c->goodsMask);
  ns_Int(r, "avatarId", c->avatarId);
  ns_Str(r, "ownName", c->ownName, sizeof(c->ownName));
  ns_Int(r, "feudRival", c->feudRival);
  ns_Uint(r, "actionMask", c->actionMask);
  /* the desires' pick (ai_GrowDesires, every machine) and the AI's choice and feud, every machine's (ai.c
     ai_MasterUpdate) */
  ns_Uint(r, "currentDesire", c->currentDesire);
  ns_Uint(r, "prev", c->prev);
  ns_Uint(r, "act", c->act);
  ns_Arg(r, "arg1.kind", "arg1.ref", "arg1.arg", "arg1.ref2", "arg1.arg2", "arg1.fvalue", &c->arg1);
  ns_Arg(r, "arg2.kind", "arg2.ref", "arg2.arg", "arg2.ref2", "arg2.arg2", "arg2.fvalue", &c->arg2);
  ns_Int(r, "feudStartMemory", c->feudStartMemory);
  ns_Uint(r, "feudStep", c->feudStep);
  ns_Uint(r, "feudLength", c->feudLength);
  ns_Uint(r, "warActionMask", c->warActionMask);
  /* its relations to every character and their memory (cm.c cm_ExRelations: a message, applied in place by the AI's
     shared parts and its social actions), hashed by row */
  ns_Hex(r, "relations", ns_Fnv32(f3gmt_Relations_tbl[c - ai_Chars], sizeof(f3gmt_Relations_tbl[0])));
  ns_Hex(r, "relationMem", ns_Fnv32(ai_RelationMem_arr[c - ai_Chars], sizeof(ai_RelationMem_arr[0])));
  /* the scene party it is in: written by messages (the ready, the end; cmscene.c) */
  ns_Int(r, "partyId", c->partyId);
  /* local: the raw kind */
  ns_Local(r, 1);
  ns_Uint(r, "ownKind", c->kind);
  /* the job state of a worker or master (the event it works in, the order flags, budget, product, target): alike
     everywhere in an owned business, whose masters run on every machine (ai.c ai_BuildingMastersShared); local
     elsewhere (an unowned building's, a human's own) */
  ns_Local(r, !ai_JobShared(c));
  ns_Int(r, "job", (int)ns_JobId(c->job));
  /* a worker's: the free mark 0x10 and the graveyard's lazing bit 0 (ai.c ai_CheckFreeStaff, ai_EndWorkerPose) */
  ns_Hex(r, "flags1b4", c->flags1b4);
  ns_Hex(r, "flags1c8.staff", c->flags1c8 & NS_CHF_STAFF);
  ns_Local(r, !ai_MasterShared(c));
  ns_Int(r, "budget", c->budget);
  ns_Int(r, "prod", c->prodAll);
  ns_Int(r, "target", c->target);
  ns_Hex(r, "flags1c8.master", c->flags1c8 & NS_CHF_MASTER);
  ns_Local(r, 0);
  /* the body's room, its group (a building's id), and its script's group, which the masters' AI counts its idle
     workers by and sv_IsAtDoor reads: moved by message or an event's move in place, and an interior's walks and fades
     take no shared time (docs/simulation.md), so they agree whatever interior a machine shows */
  ns_Int(r, "room", c->scene != 0 ? c->scene->group : -1);
  ns_Int(r, "scriptRoom", c->scene != 0 ? c->scene->scriptGroup : -1);
  ns_Place(r, c->scene);
  /* a human's worth (gm_GetWorth) as the dynasties' window shows it: his cash here, his buildings' parts in their
     rows (ns_Worth) */
  if (AICHAR_IS_HUMAN(c->kind)) {
    ns_Int(r, "worth", ns_Worths[c - ai_Chars]);
    ns_Int(r, "worth.cash", ns_Cash[c - ai_Chars]);
  }
}

/* a graveyard's graves (AIBLD.yard, grave.c): changed by messages on every machine (the burials, raisings, care,
   leases), read by its master (ai.c ai_EvaluateProductionGraveyard) on every machine. The entries without their grave
   pointer, by the GVENTRY fields; the grave records whole (no pointers) */
#define NS_YARD_ENTRY_FIELDS 5   /* size, id, familyId, leaseEnd, care */
#define NS_YARD_MIX 16777619u     /* the FNV prime, which mixes one entry's hash into the next */

static void ns_Yard(NSROW *r, const GVYARD *g) {
  unsigned int h;
  const GVENTRY *e;
  int i, fields[NS_YARD_ENTRY_FIELDS];

  if (g == 0) {
    ns_Int(r, "yard", -1);
    return;
  }
  ns_Int(r, "yard.kind", g->kind);
  ns_Hex(r, "yard.open", ns_Fnv32(g->open, sizeof(g->open)));
  h = 0;
  for (i = 0, e = g->entries; i < gv_EntryTotals[g->kind]; i++, e++) {
    fields[0] = e->size;
    fields[1] = e->id;
    fields[2] = e->familyId;
    fields[3] = e->leaseEnd;
    fields[4] = e->care;
    h = h * NS_YARD_MIX + ns_Fnv32(fields, sizeof(fields));
  }
  ns_Hex(r, "yard.entries", h);
  ns_Hex(r, "yard.graves", ns_Fnv32(g->graves, gv_GraveTotals[g->kind] * (int)sizeof(GVGRAVE)));
}

/* a human's building's production setting (lcmap.c): made on every machine and changed by the player's command
   (pcmd.h pcmd_SetProductionSetting); its seed moves by the master's draws (ai.c), on every machine */
static void ns_Setting(NSROW *r, const AIBLD *b) {
  const AIPRODSETTING *s = ai_FindSetting(b->id);
  int goods[AI_SETTING_SLOTS];
  int weights[AI_SETTING_SLOTS];
  unsigned int locks;
  int i;

  if (s == 0) {
    ns_Int(r, "setting", 0);
    return;
  }
  locks = 0;
  for (i = 0; i < AI_SETTING_SLOTS; i++) {
    goods[i] = s->slots[i].good;
    weights[i] = s->slots[i].weight;
    if (s->slots[i].lock != 0)
      locks |= 1u << i;
  }
  ns_Int(r, "setting", 1);
  ns_Ints(r, "setting.goods", goods, AI_SETTING_SLOTS);
  ns_Ints(r, "setting.weights", weights, AI_SETTING_SLOTS);
  ns_Hex(r, "setting.locks", locks);
  ns_Uint(r, "setting.rotate", s->rotate);
  ns_Float(r, "setting.factor", -1, s->factor);
  ns_Int(r, "setting.seed", s->seed);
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
  ns_Int(r, "treatment", b->treatment);
  ns_Int(r, "storePriceRate", b->storePriceRate);
  ns_Float(r, "storePriceFactor", -1, b->storePriceFactor);
  ns_Int(r, "roundIncome", b->roundIncome);
  ns_Int(r, "round51", b->round51);
  ns_Int(r, "roundInterest", b->roundInterest);
  ns_Hex(r, "marks", b->marks);
  ns_Int(r, "condition", b->condition);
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
    ns_Yard(r, b->yard);
    break;
  case gb_DOMIZIL:
  case gb_BURG:
  case gb_SCHLOSS:
    break;
  default:
    if (ai_BTypesPtr[b->type].kind == gt_GELDLEIHE) {
      /* a bank's credit offers (0x71) are the interface's, drawn outside the simulation for its machine's player
         (f3gmt.c gm_GetCreditOffers) */
      ns_Ints(r, "data", words, 3);
      ns_Local(r, 1);
      ns_IntsAt(r, "data", 3, words + 3, 9);
      ns_Local(r, 0);
    } else
      ns_Ints(r, "data", words, 12);
    break;
  }
  ns_Hex(r, "workSet.flags", b->workSet.flags);
  ns_Int(r, "workSet.budget", b->workSet.budget);
  ns_Int(r, "workSet.prod", b->workSet.prod);
  ns_Int(r, "workSet.target", b->workSet.target);
  ns_PutList(r, "objFirst", "objCount", "objAmount", "objBroken", &ns_BldObjs[b - ai_lpBuildings]);
  /* the work budget, which the round change spreads over the buildings after the renovations, every machine every
     character's (main.c main_EndRound) */
  ns_Int(r, "budget", b->budget);
  ns_Setting(r, b);
  ns_Uint(r, "mainRoom", b->mainRoom);
  if (ns_Equip[b - ai_lpBuildings] != -1) {
    ns_Int(r, "worth.equip", ns_Equip[b - ai_lpBuildings]);
    ns_Int(r, "worth.stall", ns_Stall[b - ai_lpBuildings]);
  }
  /* local: the production scroll position, the chimney smoke effect */
  ns_Local(r, 1);
  ns_Int(r, "prodScroll", b->prodScroll);
  ns_Int(r, "smokeEffect", b->smokeEffect);
  ns_Local(r, 0);
}

static void ns_OfficeRow(NSROW *r, const AMTOFFICE *o) {
  ns_Uint(r, "office", o->office);
  ns_Int(r, "holder", o->holder);
  ns_Uint(r, "kind", o->kind);
  ns_Int(r, "applicants", o->applicants);
  ns_Uint(r, "state", o->state);
  ns_Int(r, "challenger", o->challenger);
}

static void ns_PlayerRow(NSROW *r, const AIPLAYERREC *p) {
  ns_Uint(r, "familyId", p->familyId);
  ns_Str(r, "family", p->family, sizeof(p->family));
  ns_Int(r, "taught", p->taught);
  ns_Int(r, "saved68", p->saved68);
  ns_Int(r, "officeSentences", p->officeSentences);
  ns_Int(r, "saved70", p->saved70);
  ns_Bytes(r, "jobByGroup", p->jobByGroup, sizeof(p->jobByGroup));
  ns_Int(r, "savedA8", p->savedA8);
  /* the round's figures that every machine books (the masters, the windows' player command round_spending, the
     message of the goods made, the shared events: the construction, the worker hires, the dark deeds, the burglaries,
     the robberies, the pickpockets, the ransoms and the fights' loot) and clears at the day end (main.c
     main_CloseRoundFigures), and the totals they roll into */
  ns_Int(r, "madeValue", p->madeValue);
  ns_Int(r, "upgradeSpent", p->upgradeSpent);
  ns_Int(r, "renovationSpent", p->renovationSpent);
  ns_Int(r, "loansRepaid", p->loansRepaid);
  ns_Int(r, "cartSpent", p->cartSpent);
  ns_Int(r, "buildPaid", p->buildPaid);
  ns_Int(r, "customerPaid", p->customerPaid);
  ns_Int(r, "spyPaid", p->spyPaid);
  ns_Int(r, "burglaryTakings", p->burglaryTakings);
  ns_Int(r, "gangTakings", p->gangTakings);
  ns_Int(r, "ransomTakings", p->ransomTakings);
  ns_Int(r, "lootTakings", p->lootTakings);
  ns_IntsAt(r, "missionMoney", 0, p->missionMoney, AI_MISSION_MONEYS);
  /* local: the odds of the dice and poker games, which the round change sets on the player's own machine only (and
     only that machine's games read); not the camera at all (camAngle, camPos, camRot: each player's own view) */
  ns_Local(r, 1);
  ns_Float(r, "duelBias", -1, p->duelBias);
  ns_Float(r, "tavernChance", -1, p->tavernChance);
  ns_Float(r, "pokerChance", -1, p->pokerChance);
  ns_Local(r, 0);
}

static void ns_TimeRow(NSROW *r) {
  ns_Int(r, "year", ai_Time_rec.year);
  ns_Uint(r, "hour", ai_Time_rec.hour);
  ns_Int(r, "min", ai_Time_rec.min);
  ns_Int(r, "sec", ai_Time_rec.sec);
}

static const char *const ns_AiRngNames[AI_PARTS] = {"aiRng.round", "aiRng.chars", "aiRng.masters",
                                                         "aiRng.events"};
static const char *const ns_AiDrawsNames[AI_PARTS] = {"aiDraws.round", "aiDraws.chars",
                                                           "aiDraws.masters", "aiDraws.events"};

/* the evidence pairs (ai_Evidence) as a set, the sum of each held pair's hash: a pair takes the first free slot, and
   the machines' slots differed in a run whose pairs agreed, so a hash of the array would differ */
static unsigned int ns_EvidenceSet(void) {
  unsigned int sum = 0;
  int i;

  for (i = 0; i < (int)(sizeof(ai_Evidence) / sizeof(ai_Evidence[0])); i++)
    if (ai_Evidence[i][0] != -1 || ai_Evidence[i][1] != -1)
      sum += ns_Fnv32(ai_Evidence[i], sizeof(ai_Evidence[i]));
  return sum;
}

/* the crime grid's cells, the fields the crime masters read (AIGRID has padding). Not the average and the sums: the
   sums are the statistics' scratch (f3gm.c ord_ComputeStatistics rebuilds them first), made at a new game's setup on
   the host alone and not saved */
#define NS_GRID_CELL_FIELDS 3

/* the cannon balls' slots (gv_Effects): what every machine flies and lands alike; not the part's d3_Time, its
   objects or callback, nor flag 1 (the machine that sent the ball) */
static unsigned int ns_CannonBalls(void) {
  struct {
    int id, flags, tail[3];
    float charge[3];
    struct {
      SHOTVEL velStart, vel;
      D3VECTOR posStart, pos;
      EFFECTREC wind;
      float area, mass, energy;
      int state;
      unsigned steps;
    } parts[3];
  } b[8];
  int i, j;

  memset(b, 0, sizeof(b));
  for (i = 0; i < 8; i++) {
    const GVEFFECT *e = &gv_Effects[i];

    b[i].id = e->id;
    if (e->id == -1)
      continue;
    b[i].flags = e->flags & ~1;
    for (j = 0; j < 3; j++) {
      const SHOTREC *s = &e->parts[j];

      b[i].tail[j] = e->tail[j];
      b[i].charge[j] = e->charge[j];
      b[i].parts[j].velStart = s->velStart;
      b[i].parts[j].vel = s->vel;
      b[i].parts[j].posStart = s->posStart;
      b[i].parts[j].pos = s->pos;
      b[i].parts[j].wind = s->wind;
      b[i].parts[j].area = s->area;
      b[i].parts[j].mass = s->mass;
      b[i].parts[j].energy = s->energy;
      b[i].parts[j].state = s->state;
      b[i].parts[j].steps = s->steps;
    }
  }
  return ns_Fnv32(b, sizeof(b));
}
static unsigned int ns_GridHash(void) {
  const AIGRID *g = &ai_Grid[0][0];
  unsigned int h = 0;
  int i, fields[NS_GRID_CELL_FIELDS];

  for (i = 0; i < (int)(sizeof(ai_Grid) / sizeof(AIGRID)); i++, g++) {
    fields[0] = g->a;
    fields[1] = g->b;
    fields[2] = g->used;
    h = h * NS_YARD_MIX + ns_Fnv32(fields, sizeof(fields));
  }
  return h;
}

static void ns_GlobRow(NSROW *r) {
  int k;
  int laws[GV_DECISIONS];

  /* the id counters: every machine counts the ids alike (B2, src/zig/sim/README.md), so an id one machine makes
     alone shows here */
  ns_Int(r, "nextObjectId", ai_NextObjectId);
  ns_Int(r, "eventId", ai_EventId);
  ns_Int(r, "plantId", veg_NextId);
  ns_Int(r, "crimeId", ai_NextCrimeId);
  ns_Int(r, "partyId", ai_NextPartyId);
  /* the round's mark that the next minute makes the town's routines of the day (he.h he_TownDayBegins) */
  ns_Int(r, "townDayDue", he_TownDayIsDue());
  ns_Uint(r, "numPlayers", ai_NumPlayers);
  /* what the player commands pay in (src/zig/sim/world.zig World.currency, moveMoney): the home town's slot and its
     money good, from the city file and the saves; the object records in use, which a money object made or removed
     counts */
  ns_Uint(r, "ownPlayer", ai_TownSlot);
  ns_Uint(r, "currency", ai_TownSlot < GM_TOWNS ? ai_Towns[ai_TownSlot].moneyGood : 0);
  ns_Int(r, "objectsInUse", f3gm_ObjectCount);
  /* the simulation's generator (simrng.zig): every machine draws the same, so it is shared */
  ns_Hex(r, "simRng", simrng_State());
  ns_Uint(r, "simDraws", simrng_Draws());
  /* the AI's streams (simrng.h), drawn alike on every machine inside the shared regions (aishared.h) */
  for (k = 0; k < AI_PARTS; k++) {
    ns_Hex(r, ns_AiRngNames[k], simrng_AiState(k));
    ns_Uint(r, ns_AiDrawsNames[k], simrng_AiDraws(k));
  }
  /* the game's tick, which the stamps of the shared records count and a save keeps */
  ns_Uint(r, "gameTick", tb_GameTicks);
  /* the day's weather, which the game reads (sv_RainLevel, sv_SnowLevel): every machine rolls it alike */
  ns_Int(r, "winterWx", sv_WinterWx_idx);
  ns_Ints(r, "clouds", (const int *)sv_Weather.clouds,
          (int)(sizeof(sv_Weather.clouds) / sizeof(sv_Weather.clouds[0])));
  /* the wind, which a cannon ball takes when it is fired (shot.c ai_InitShot): rolled with the weather, moved by the
     minute step (cm.c cm_ExTime), kept by a load */
  ns_Float(r, "windAngle", -1, ai_EffectState.angle);
  ns_Float(r, "windScale", -1, ai_DefaultEffect.scale);
  /* the history: the historical persons and events in play and the next ones, the election pending (hmt.c), the
     KOMMENTARE command's place in the key list (hst.c) */
  ns_Int(r, "hmtPerson", hmt_CurrentPerson);
  ns_Int(r, "hmtNextPerson", hmt_Person);
  ns_Int(r, "hmtEvent", hmt_CurrentEvent);
  ns_Int(r, "hmtNextEvent", hmt_Event);
  ns_Int(r, "hmtElection", hmt_PendingElection);
  /* the sex the applicants' event gives its next new applicant (amt.c amt_CreateApplicant) */
  ns_Int(r, "amtFlip", amt_Flip);
  ns_Int(r, "hstKeyFirst", hst_KeyFirst);
  ns_Int(r, "hstKeyLast", hst_KeyLast);
  ns_Int(r, "hstKeyNext", hst_KeyNext);
  /* the laws (gv_Decisions' current values: cm.c's message 0x46, applied in place by the office privileges), the
     crime records and the evidence pairs (cm.c's messages, the crimes retired in place) */
  for (k = 0; k < GV_DECISIONS; k++) {
    AIDEC rec;

    laws[k] = gv_GetTableRecord(k, &rec) ? rec.cur : 0;
  }
  ns_Ints(r, "laws", laws, GV_DECISIONS);
  ns_Hex(r, "crimes", ns_Fnv32(ai_Crimes, sizeof(ai_Crimes)));
  ns_Hex(r, "evidence", ns_EvidenceSet());
  /* the computers' cannon shot, aimed by the choice (aicannon.c ai_AimCannon) and fired by the execute, both on every
     machine */
  ns_Hex(r, "cannonShot", ns_Fnv32(&ai_CannonShot, sizeof(ai_CannonShot)));
  ns_Hex(r, "cannonBalls", ns_CannonBalls());
  /* the alchemist candidates (ahm.c ai_WalkSteps): the round's end fills them from the walk over the shuffled
     prototypes, a hire clears one; a cleared step keeps its last values, which nothing reads */
  {
    int on[3], ids[3], names[6], walk[6], k;
    unsigned int attrs = 0, table = 0;

    for (k = 0; k < 3; k++) {
      on[k] = ai_WalkSteps[k].on;
      ids[k] = on[k] ? ai_WalkSteps[k].grid.plr.id : 0;
      names[2 * k] = on[k] ? ai_WalkSteps[k].x : 0;
      names[2 * k + 1] = on[k] ? ai_WalkSteps[k].y : 0;
      if (on[k])
        attrs = attrs * 16777619u + ns_Fnv32(ai_WalkSteps[k].grid.plr.attr, sizeof(ai_WalkSteps[k].grid.plr.attr));
    }
    walk[0] = ai_WalkX;
    walk[1] = ai_WalkDX;
    walk[2] = ai_WalkY;
    walk[3] = ai_WalkDY;
    walk[4] = ai_WalkIndex;
    walk[5] = ai_WalkSeed.seed16;
    /* the attributes and the id, not the entries' padding, which their allocation (mem_Alloc) does not clear */
    for (k = 0; ai_PlayerPrototypes != 0 && k < ai_PlayerPrototypeCount; k++)
      table = table * 16777619u + ns_Fnv32(ai_PlayerPrototypes[k].plr.attr, sizeof(ai_PlayerPrototypes[k].plr.attr)) +
              (unsigned int)ai_PlayerPrototypes[k].plr.id;
    ns_Ints(r, "candidates", on, 3);
    ns_Ints(r, "candidateIds", ids, 3);
    ns_Ints(r, "candidateNames", names, 6);
    ns_Hex(r, "candidateAttrs", attrs);
    ns_Ints(r, "candidateWalk", walk, 6);
    ns_Hex(r, "candidateTable", table);
  }
  /* what the crime masters read on every machine besides their buildings and people: the crime grid (ord.c's counts
     at the round's start, the crimes' messages) */
  ns_Hex(r, "crimeGrid", ns_GridHash());
  /* the town's rating: the day's statistics (main.c main_DayTurn, the message 0x41 in place) and the running rating
     the minute step moves (ord_AdvanceRatingBase), which the markets' demand reads */
  ns_Float(r, "rating", -1, ai_Rating);
  ns_Float(r, "ratingBase", -1, ai_RatingBase);
  ns_Float(r, "ratingRate", -1, ord_RatingRate);
  ns_Hex(r, "statistics", ns_Fnv32(&ord_StatisticsInfo, sizeof(ord_StatisticsInfo)));
  /* the town's disasters' record, which the day's turn moves on every machine (f3gm.c ord_UpdateMessageEvent) */
  ns_Hex(r, "disasters", ns_Fnv32(&ord_MessageRecord, sizeof(ord_MessageRecord)));
  /* the income sums' histories, which the day's incomes move on every machine (main.c main_DayIncomes) */
  ns_Hex(r, "incomeHistory", ns_Fnv32(gm_IncomeHistory, sizeof(gm_IncomeHistory)));
}

/* the scene party records (cm_Parties_arr): their lifetime and fields are shared, each change a message or made in
   place (cmscene.c, the parties' shared runs); run is its shared run's stage (cm_PartyRunStage), deadline its tick,
   asked and answered the answer slots it waits for and those done, answers its answers, phase, rnd and runState its
   phase, generator and kind's state (all 0 without a run), done whether this machine runs the cutscene, window the
   form it shows it in, stage how far this machine is with it */
static void ns_PartyRow(NSROW *r, const CMPARTY *p) {
  CMRUNSTATE run;
  int stage;

  ns_Int(r, "id", p->id);
  ns_Uint(r, "kind", p->kind);
  ns_Int(r, "host", p->host);
  ns_Int(r, "targetId", p->targetId);
  ns_Int(r, "year", p->time.year);
  ns_Uint(r, "hour", p->time.hour);
  ns_Int(r, "min", p->time.min);
  ns_Int(r, "sec", p->time.sec);
  ns_Uint(r, "flags", p->flags);
  ns_Int(r, "ready", p->ready);
  ns_Uint(r, "used", p->used);
  ns_Uint(r, "b31", p->b31);
  ns_Ints(r, "members", p->members, (int)(sizeof(p->members) / sizeof(p->members[0])));
  ns_Uint(r, "offerKind", p->offerKind);
  ns_Hex(r, "seed", p->seed);
  /* the kind's payload from +0x7c (the union: a fight's sides and carts, an auction, a wedding's offer) */
  ns_Ints(r, "kindData", &p->eventId, (int)((sizeof(CMPARTY) - offsetof(CMPARTY, eventId)) / sizeof(int)));
  stage = cm_PartyRunStage(p, &run);
  ns_Int(r, "run", stage);
  ns_Uint(r, "deadline", run.deadline);
  ns_Hex(r, "asked", run.asked);
  ns_Hex(r, "answered", run.answered);
  ns_Ints(r, "answers", run.answers, (int)(sizeof(run.answers) / sizeof(run.answers[0])));
  ns_Int(r, "phase", run.phase);
  ns_Hex(r, "rnd", run.rnd);
  ns_Ints(r, "runState", run.state, CM_RUN_STATE_WORDS);
  ns_Local(r, 1);
  ns_Int(r, "runsHere", p->runsHere);
  ns_Int(r, "form", p->form);
  ns_Int(r, "stage", cm_PartyStageHere(p));
  ns_Local(r, 0);
}

/* ---- the positions --------------------------------------------------------------------------------------------- */

/* Positions and angles by steps of 1/NS_POS_STEPS (units, degrees), not by their bits: inside the turns a walk adds
   a step per tick alike on every machine, but outside them (a LOCKSTEP game's start and day end) the frames move
   the bodies by each machine's own time, so the floats can part in the last bits while the characters stand at the
   same place to the eye and to every distance test (sv_IsAtDoor's 750). A difference here is a step apart at
   least; one that only crosses a step's edge can still show, rarely. */
#define NS_POS_STEPS 64.0f
/* the carts the pos table has room for, after the characters, in the order of their objId */
#define NS_MAX_CARTS 256

static AIOBJ *ns_Carts[NS_MAX_CARTS];
static int ns_NCarts;

int netsum_ExactPositions;

static int ns_Step(float v) {
  int bits;

  if (netsum_ExactPositions) {
    memcpy(&bits, &v, sizeof(bits));
    return bits;
  }
  return (int)floorf(v * NS_POS_STEPS + 0.5f);
}

static int ns_CartOrder(const void *a, const void *b) {
  int x = (*(AIOBJ *const *)a)->objId, y = (*(AIOBJ *const *)b)->objId;

  return x < y ? -1 : x > y;
}

/* the carts shown in a scene, by objId: their records' places in ai_Objects need not be alike on every machine */
static void ns_CollectCarts(void) {
  int i;

  ns_NCarts = 0;
  if (ai_Objects == 0 || ai_Goods == 0)
    return;
  for (i = 0; i < AI_MAX_OBJECTS && ns_NCarts < NS_MAX_CARTS; i++)
    if (ai_Objects[i].id != 0 && ai_Goods[ai_Objects[i].id].type == AI_GOODS_CART && ai_Objects[i].sceneObj != 0)
      ns_Carts[ns_NCarts++] = &ai_Objects[i];
  qsort(ns_Carts, ns_NCarts, sizeof(ns_Carts[0]), ns_CartOrder);
}

/* ---- the walk state -------------------------------------------------------------------------------------------- */

/* the bodies by the address of their records, for naming a contact (CHCONTACT.ch): ch_GetNewPath compares the
   contacts by address, and one can outlive its body */
static const CHARACTER *ns_Bodies[CH_MAX];
static int ns_NBodies;

static int ns_AddrOrder(const void *a, const void *b) {
  uintptr_t x = (uintptr_t) * (const CHARACTER *const *)a, y = (uintptr_t) * (const CHARACTER *const *)b;

  return x < y ? -1 : x > y;
}

static void ns_CollectBodies(void) {
  int i;

  ns_NBodies = 0;
  for (i = 0; i < CH_MAX; i++)
    if (ch_List[i] != 0)
      ns_Bodies[ns_NBodies++] = ch_List[i];
  qsort(ns_Bodies, ns_NBodies, sizeof(ns_Bodies[0]), ns_AddrOrder);
}

static unsigned int ns_NameHash(const char *name);

/* a body by its name's hash, 0 none, NS_BAD_PTR one no longer in ch_List */
static unsigned int ns_BodyName(const CHARACTER *c) {
  if (c == 0)
    return 0;
  if (bsearch(&c, ns_Bodies, ns_NBodies, sizeof(ns_Bodies[0]), ns_AddrOrder) == 0 || c->obj == 0)
    return NS_BAD_PTR;
  return ns_NameHash(c->obj->name);
}

static int ns_Step(float v);

/* What the walks read of a town body besides its place (docs/network.md, the desync record): its other angles,
   offset, visibility (ch_Obstacle), the contacts and the speed its last path search left (ch_GetNewPath), the
   running action's walk state, the animation that moves it (its root motion, d3anim_StepObject) and the one queued
   after, its turn's path animation and its cart. The town's walks step on every machine alike, so all of it is
   shared but the flags word, whose low-poly and fade bits are each machine's drawing (the shared bits: hidden),
   and whether the model is inflated */
static void ns_WalkRow(NSROW *r, const CHARACTER *ch) {
  const D3OBJECT *o = ch->obj;
  const CHACTION *a = CH_ACTIONS(ch);
  const D3ANIMSLOT *s = ch->slot;
  const D3PATH *p = o->path;
  int ids[16], flags[16], k;

  ns_Int(r, "rx", ns_Step(o->rotation.x));
  ns_Int(r, "rz", ns_Step(o->rotation.z));
  ns_Float(r, "offX", -1, o->posOffset.x);
  ns_Float(r, "offY", -1, o->posOffset.y);
  ns_Float(r, "offZ", -1, o->posOffset.z);
  ns_Int(r, "hidden", ch->flags.hidden);
  ns_Float(r, "speedScale", -1, ch->speedScale);
  ns_Float(r, "walkSpeed", -1, ch->walkSpeed);
  ns_Int(r, "contactSteps", ch->contactSteps);
  for (k = 0; k < 16; k++) {
    ids[k] = (int)ns_BodyName(ch->contacts[k].ch);
    flags[k] = ch->contacts[k].flags;
  }
  ns_Ints(r, "contact", ids, 16);
  ns_Ints(r, "contactFlags", flags, 16);
  ns_Int(r, "act", a != 0 ? a->type : -1);
  if (a != 0) {
    ns_Int(r, "actCount", a->count);
    ns_Int(r, "actStop", a->stop);
  }
  if (a != 0 && (a->type == 0x2d || a->type == 0x3a)) {
    ns_Int(r, "w.pathLen", a->u.walk.pathLen);
    ns_Hex(r, "w.path", a->u.walk.path != 0 ? ns_Fnv32(a->u.walk.path, a->u.walk.pathLen * (int)sizeof(CHPATHPT)) : 0);
    ns_Int(r, "w.cur", a->u.walk.cur);
    ns_Float(r, "w.endX", -1, a->u.walk.end.x);
    ns_Float(r, "w.endY", -1, a->u.walk.end.y);
    ns_Float(r, "w.endZ", -1, a->u.walk.end.z);
    ns_Float(r, "w.dist", -1, a->u.walk.dist);
    ns_Float(r, "w.angle", -1, a->u.walk.angle);
    ns_Int(r, "w.started", a->u.walk.started);
    ns_Int(r, "w.retries", a->u.walk.retries);
    /* the wait left after a failed path search (ch_ActWalk 225, ch_ActWalkCells 200), not its time: ch_Time counts
       from each machine's start, and outside the turns (the day end) by each machine's frames */
    k = a->u.walk.retryAt == -1 ? -1 : a->u.walk.retryAt + (a->type == 0x2d ? 225 : 200) - ch_Time;
    ns_Int(r, "w.retryWait", k < -1 ? 0 : k);
    ns_Hex(r, "w.flags", (unsigned int)a->u.walk.flags);
    ns_Float(r, "w.speed", -1, a->speed);
  }
  if (s != 0 && s->data != 0) {
    ns_Str(r, "anim", s->data->name, 0x40);
    ns_Int(r, "frame", s->frame);
    ns_Int(r, "nextFrame", s->nextFrame);
    ns_Int(r, "subFrame", s->subFrame);
    ns_Float(r, "frameTime", -1, s->frameTime);
    ns_Float(r, "speed", -1, s->speed);
    ns_Float(r, "weight", -1, s->weight);
    ns_Float(r, "stopX", -1, s->stopPos.x);
    ns_Float(r, "stopY", -1, s->stopPos.y);
    ns_Float(r, "stopZ", -1, s->stopPos.z);
    ns_Float(r, "stopRadius", -1, s->stopRadius);
    ns_Hex(r, "animFlags", s->flagWord);
    ns_Hex(r, "rootFlags", s->rootFlags);
  }
  ns_Int(r, "morph", ch->morph != 0);
  if (ch->morph != 0) {
    ns_Int(r, "morphFrame", ch->morph->frame);
    ns_Int(r, "morphSub", ch->morph->subFrame);
  }
  if (ch->next != 0)
    ns_Str(r, "next", ch->next->name, 0x40);
  if (p != 0) {
    ns_Int(r, "turn.key", p->key);
    ns_Int(r, "turn.next", p->next);
    ns_Int(r, "turn.time", p->time);
    ns_Float(r, "turn.frameTime", -1, p->frameTime);
  }
  if (ch->transport != 0 && ch->transport->obj != 0) {
    o = ch->transport->obj;
    ns_Int(r, "cartX", ns_Step(o->pos.x));
    ns_Int(r, "cartY", ns_Step(o->pos.y));
    ns_Int(r, "cartZ", ns_Step(o->pos.z));
    ns_Int(r, "cartRx", ns_Step(o->rotation.x));
    ns_Int(r, "cartRy", ns_Step(o->rotation.y));
    ns_Int(r, "cartRz", ns_Step(o->rotation.z));
    ns_Float(r, "cartLastX", -1, ch->transport->pos.x);
    ns_Float(r, "cartLastY", -1, ch->transport->pos.y);
    ns_Float(r, "cartLastZ", -1, ch->transport->pos.z);
  }
  ns_Local(r, 1);
  ns_Hex(r, "flags", ch_SharedFlags(ch));
  /* a model inflated (ch_InflateModel): the machine's drawing and its interiors' leave inflate bodies, while a
     morph (ch_StopAnim, ch_CheckAniMorph) is made only for an inflated one */
  ns_Int(r, "inflated", ch->obj->info != 0);
  ns_Local(r, 0);
}

/* a scene character's place in the town: 0 without a body there. A place inside a building is each machine's own
   display (docs/simulation.md, the fixed sim tick): a machine loads an interior only while it shows it */
static int ns_PosRow(NSROW *r, const CHARACTER *ch) {
  const D3OBJECT *o;

  if (ch == 0 || (o = ch->obj) == 0 || !ch_InTown(ch))
    return 0;
  ns_Int(r, "x", ns_Step(o->pos.x));
  ns_Int(r, "y", ns_Step(o->pos.y));
  ns_Int(r, "z", ns_Step(o->pos.z));
  ns_Int(r, "yaw", ns_Step(o->rotation.y));
  ns_WalkRow(r, ch);
  return 1;
}

/* the figures the pos table has room for: the town's bodies of no character, cart or animal, the shared scripts'
   (evt.h evt_Share: the construction's workers, the bard's crowd), which the shared walks step around */
#define NS_MAX_FIGURES 64

static CHARACTER *ns_Figures[NS_MAX_FIGURES];
static int ns_NFigures;

static unsigned int ns_NameHash(const char *name) {
  unsigned long long h = NS_FNV64_BASIS;

  for (; *name; name++)
    h = ns_Mix(h, (unsigned char)*name);
  return (unsigned int)(h ^ (h >> 32));
}

static int ns_FigureOrder(const void *a, const void *b) {
  const CHARACTER *x = *(CHARACTER *const *)a, *y = *(CHARACTER *const *)b;
  int r = strcmp(x->obj->name, y->obj->name);

  if (r != 0)
    return r;
  return ch_Birth(x) < ch_Birth(y) ? -1 : ch_Birth(x) > ch_Birth(y);
}

/* the town's figures in the order of their names and creation (ch.c ch_Order's): their slots are each machine's */
static void ns_CollectFigures(void) {
  static unsigned char listed[CH_MAX];
  int i;

  memset(listed, 0, sizeof(listed));
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != AI_NO_CHAR && ai_Chars[i].scene != 0)
      listed[ai_Chars[i].scene->id] = 1;
  for (i = 0; i < ns_NCarts; i++)
    listed[ns_Carts[i]->sceneObj->id] = 1;
  for (i = 0; anm_Animals != 0 && i < ANM_MAX; i++)
    if (anm_Animals[i].obj != 0)
      listed[anm_Animals[i].obj->id] = 1;
  ns_NFigures = 0;
  for (i = 0; i < CH_MAX && ns_NFigures < NS_MAX_FIGURES; i++)
    if (ch_List[i] != 0 && ch_List[i]->obj != 0 && !listed[i] && ch_InTown(ch_List[i]))
      ns_Figures[ns_NFigures++] = ch_List[i];
  qsort(ns_Figures, ns_NFigures, sizeof(ns_Figures[0]), ns_FigureOrder);
}

/* the animals' generator and clock: their draws follow their walks, which avoid the other bodies; the shared
   scripts' count and their generators (evt.h evt_Share) */
static int ns_AnimalsRow(NSROW *r) {
  int scripts;
  unsigned int rngs;

  if (anm_Animals == 0)
    return 0;
  ns_Hex(r, "anmRng", anm_RngState());
  ns_Uint(r, "anmClock", anm_ClockValue());
  ns_Int(r, "animals", anm_NAnimals);
  rngs = evt_SharedDigest(&scripts);
  ns_Int(r, "scripts", scripts);
  ns_Hex(r, "scriptRngs", rngs);
  return 1;
}

/* entry i of the pos table: the characters by their index, then the carts (ns_CollectCarts), the animals by their
   records (anm.c, alike on every machine), the figures (ns_CollectFigures), the animals' and scripts' generators */
static int ns_FillPos(NSROW *r, int i) {
  const AIOBJ *cart;

  if (i < AI_MAX_CHARS)
    return ai_Chars[i].id != AI_NO_CHAR && ns_PosRow(r, ai_Chars[i].scene);
  i -= AI_MAX_CHARS;
  if (i < NS_MAX_CARTS) {
    if (i >= ns_NCarts)
      return 0;
    cart = ns_Carts[i];
    ns_Int(r, "objId", cart->objId);
    return ns_PosRow(r, cart->sceneObj);
  }
  i -= NS_MAX_CARTS;
  if (i < ANM_MAX) {
    if (anm_Animals == 0 || anm_Animals[i].obj == 0)
      return 0;
    ns_Int(r, "kind", anm_Animals[i].kind);
    return ns_PosRow(r, anm_Animals[i].obj);
  }
  i -= ANM_MAX;
  if (i < NS_MAX_FIGURES) {
    if (i >= ns_NFigures)
      return 0;
    ns_Hex(r, "name", ns_NameHash(ns_Figures[i]->obj->name));
    return ns_PosRow(r, ns_Figures[i]);
  }
  return ns_AnimalsRow(r);
}

/* ---- the fight ------------------------------------------------------------------------------------------------- */

/* the fight table's entries: per fight slot (cmfight.c) its simulation and its fighters' copies, then the outcomes by
   party record from NS_FIGHT_OUTCOMES */
#define NS_FIGHT_ROWS (1 + 32)
#define NS_FIGHT_OUTCOMES (CM_FIGHTS * NS_FIGHT_ROWS)
#define NS_FIGHT_ENTRIES (NS_FIGHT_OUTCOMES + CM_PARTY_RECORDS)

/* a fight's simulation (cmfight.c cm_Sim): its clock, its generator, its sides, its members' orders (their records'
   entries, by their bytes), the goods' holders in it, the fields taken (their flags' holders), the bombs laid and
   thrown, and its ground, which the thrown bombs dig */
static int ns_FightRow(NSROW *r, unsigned int rng) {
  const D3SCENE *sc;
  const D3SM *h;
  D3OBJECT *o;
  const AICHAR *c;
  unsigned int sum;
  int i, n, x, y;

  ns_Int(r, "party", cm_Sim.partyId);
  ns_Int(r, "phase", cm_Sim.phase);
  ns_Uint(r, "clock", cm_Sim.clock);
  ns_Uint(r, "ordersAt", cm_Sim.ordersAt);
  ns_Hex(r, "rng", rng);
  ns_Int(r, "winner", cm_FightWinner != 0 ? cm_FightWinner->netId : -1);
  ns_Int(r, "paused", cm_FightPaused);
  ns_Int(r, "settled", cm_Sim.settled);
  ns_Int(r, "loot", cm_Sim.loot);
  n = cm_FightRecord != 0 ? cm_FightRecord->used : 0;
  for (i = 0; i < n && i < CM_FIGHT_MEMBERS; i++)
    ns_Hex(r, "orders", ns_Fnv32(cm_FightCuts[i].entries, sizeof(cm_FightCuts[i].entries)));
  for (i = 0; i < cm_Sim.nWares; i++) {
    ns_Int(r, "ware", cm_Sim.wares[i].objId);
    ns_Int(r, "holder", cm_Sim.wares[i].holder);
  }
  ns_Int(r, "attacker", cm_FightAttacker != 0 ? cm_FightAttacker->netId : -1);
  ns_Int(r, "defender", cm_FightDefender != 0 ? cm_FightDefender->netId : -1);
  ns_Float(r, "defense", -1, cm_DefenseFactor);
  ns_Int(r, "orderTicks", cm_OrderTicksVal);
  for (i = 0; i < cm_FlagObjectCount; i++) {
    o = cm_FlagObjects[i];
    if (o == 0 || strstr(o->name, "sp_CONQUER") == 0)
      continue;
    c = o->owner;
    ns_Int(r, "field", c != 0 ? c->netId : -1);
  }
  for (i = 0; i < 32; i++) {
    if ((o = cm_Bombs[i].obj) == 0)
      continue;
    ns_Int(r, "bomb", (int)cm_Bombs[i].time);
    ns_Int(r, "bombX", ns_Step(o->pos.x));
    ns_Int(r, "bombZ", ns_Step(o->pos.z));
  }
  for (i = 0; i < 32; i++) {
    if (!cm_FightGrenade(i, &o, &x, &y))
      continue;
    ns_Int(r, "throw", x);
    ns_Int(r, "throwY", y);
    ns_Int(r, "throwPosX", ns_Step(o->pos.x));
    ns_Int(r, "throwPosY", ns_Step(o->pos.y));
    ns_Int(r, "throwPosZ", ns_Step(o->pos.z));
    if (o->path != 0) {
      ns_Int(r, "throw.key", o->path->key);
      ns_Int(r, "throw.time", o->path->time);
    }
  }
  if (cm_Sim.scene >= 0) {
    sc = &d3_Scenes_afa5[cm_Sim.scene];
    if (sc->map != 0) {
      n = sc->map->size * sc->map->size;
      ns_Hex(r, "ground", ns_Fnv32(sc->map->height, n));
      ns_Hex(r, "groundTypes", ns_Fnv32(sc->map->types, n));
    }
    if ((h = sc->hmap) != 0) {
      sum = 0;
      for (i = 0; i < h->size * h->size; i++)
        sum = sum * 31 + (unsigned int)h->entries[i].type;
      ns_Hex(r, "walkMap", sum);
    }
  }
  return 1;
}

/* a fighter's copy in the fight's scene: its health, its decaying hit value, its order, its side, its ware and its
   body's place, angle and walk state */
static int ns_FighterRow(NSROW *r, const AICHAR *c) {
  const D3OBJECT *o;

  if (c->id == 0xffff || c->scene == 0 || (o = c->scene->obj) == 0)
    return 0;
  ns_Int(r, "netId", c->netId);
  ns_Uint(r, "lifeState", c->lifeState);
  ns_Int(r, "healthOffset", c->healthOffset);
  ns_Int(r, "formation", c->formation);
  ns_Int(r, "side", c->side != 0 ? c->side->netId : -1);
  ns_Int(r, "ware", c->fightWare != 0);
  ns_Int(r, "fled", c->scene->flags.fled);
  ns_Int(r, "action", c->scene->actions != 0 ? c->scene->actions->type : 0);
  ns_Int(r, "x", ns_Step(o->pos.x));
  ns_Int(r, "y", ns_Step(o->pos.y));
  ns_Int(r, "z", ns_Step(o->pos.z));
  ns_Int(r, "yaw", ns_Step(o->rotation.y));
  ns_WalkRow(r, c->scene);
  return 1;
}
/* the fight slot's row i (0 its simulation, else a fighter) */
static int ns_FightSlotRow(NSROW *r, int k, int i) {
  unsigned int rng;
  int used;

  used = cm_FightSelectSlot(k, &rng) && (i == 0 ? ns_FightRow(r, rng) : ns_FighterRow(r, &cm_FightersTbl[i - 1]));
  cm_FightSelectRest();
  return used;
}

/* the outcome of the fight of the party record slot: what every machine books alike */
static int ns_OutcomeRow(NSROW *r, int slot) {
  const int *health, *lost;
  int head[7];

  if (cm_FightOutcome(slot, head, &health, &lost) == 0)
    return 0;
  ns_Int(r, "party", head[0]);
  ns_Int(r, "winner", head[1]);
  ns_Int(r, "loot", head[2]);
  ns_Ints(r, "health", health, 2 * head[3]);
  ns_Ints(r, "lost", lost, head[4]);
  ns_Int(r, "end", head[5]);
  ns_Int(r, "endValue", head[6]);
  return 1;
}

/* ---- the events ------------------------------------------------------------------------------------------------ */

#define NS_EVT_TAIL_WORDS ((int)(sizeof(((AIJOB *)0)->tail) / sizeof(int)))
#define NS_EVT_W14_WORDS ((int)(sizeof(((AIJOB *)0)->words14) / sizeof(int)))
#define NS_EVT_IDS ((int)(sizeof(((AIJOB *)0)->ids) / sizeof(int)))
/* rank1Count and rank2Count over words14 (sv_CountGroupMembers) */
#define NS_EVT_GROUP_COUNTS                                                                                          \
  ((int)((offsetof(AIJOB, rank2Count) + sizeof(int) - offsetof(AIJOB, words14)) / sizeof(int)))

/* the tail words that hold a pointer to an object of this machine's, or what only this machine's display sets: in
   the tail as 0, whether set local; a post of the record (cm_ExSetHE) copies the sender's pointer to the others, so
   the word itself is no state */
static const struct {
  unsigned char kind;
  int offset; /* in AIJOB */
} ns_EvtPtrs[] = {
    {HE_SENSENMANN, offsetof(AIJOB, reaper)},          /* the reaper's scene object */
    {HE_MESSAGEBOX, offsetof(AIJOB, msgBoxVoice)},     /* the spoken text's sample */
    {HE_OBJEKT_BAUEN, offsetof(AIJOB, researchAlwin)}, /* the loader's record (ls_ReadEventTables) */
    {HE_ERNTEN, offsetof(AIJOB, harvestScript)},       /* the cutscene where this machine shows the building */
    {HE_TREFFEN_SZENE, offsetof(AIJOB, meetSceneObj)}, /* the meeting's fog script */
    {HE_EFFEKT, offsetof(AIJOB, effectObj)},           /* the effect's emitter */
};

/* a row of the errand table: an AI's errand */
static int ns_EvtIsErrand(const AIJOB *e) { return he_IsSharedErrand(e->kind); }

static void ns_Clock(NSROW *r, const char *const names[4], const AITIME *t) {
  ns_Int(r, names[0], t->year);
  ns_Uint(r, names[1], t->hour);
  ns_Int(r, names[2], t->min);
  ns_Int(r, names[3], t->sec);
}

static const char *const ns_StartNames[4] = {"start.year", "start.hour", "start.min", "start.sec"};
static const char *const ns_EndNames[4] = {"end.year", "end.hour", "end.min", "end.sec"};
static const char *const ns_WorkClockNames[4] = {"workClock.year", "workClock.hour", "workClock.min", "workClock.sec"};

/* the tail's word index k as netsum_diff names it: tail[k] at AIJOB + 0xac + 4k (src/zig/netsum.zig evt_words) */
static void ns_EvtRow(NSROW *r, const AIJOB *e) {
  int tail[NS_EVT_TAIL_WORDS], w14[NS_EVT_W14_WORDS];
  int ptrs = 0, k, w;

  memcpy(w14, e->words14, sizeof(w14));
  memcpy(tail, e->tail, sizeof(tail));
  for (k = 0; k < (int)(sizeof(ns_EvtPtrs) / sizeof(ns_EvtPtrs[0])); k++) {
    if (ns_EvtPtrs[k].kind != e->kind)
      continue;
    w = (ns_EvtPtrs[k].offset - (int)offsetof(AIJOB, tail)) / (int)sizeof(int);
    ptrs |= (tail[w] != 0) << k;
    tail[w] = 0;
  }
  ns_Int(r, "id", e->id);
  ns_Uint(r, "kind", e->kind);
  ns_Uint(r, "chr", e->chr);
  ns_Int(r, "netId", e->netId);
  ns_Int(r, "from", e->from);
  ns_Int(r, "stage", e->stage);
  ns_Hex(r, "opts", e->opts);
  ns_Clock(r, ns_StartNames, &e->start);
  ns_Clock(r, ns_EndNames, &e->end);
  ns_Clock(r, ns_WorkClockNames, &e->workClock);
  ns_Hex(r, "text", e->text != 0 ? ns_Fnv32(e->text, e->textSize) : 0);
  if (ns_EvtIsErrand(e)) {
    /* its group: the members and their rank counts (Table.errand in src/zig/netsum.zig), alike where its
       business's masters run on every machine (ai.c ai_BuildingMastersShared) */
    ns_Local(r, !ai_BuildingMastersShared(gm_FindBuildingById(e->from)));
    ns_Ints(r, "w14", w14, NS_EVT_GROUP_COUNTS);
    ns_Ints(r, "ids", e->ids, NS_EVT_IDS);
    ns_Local(r, 0);
    ns_IntsAt(r, "w14", NS_EVT_GROUP_COUNTS, w14 + NS_EVT_GROUP_COUNTS, NS_EVT_W14_WORDS - NS_EVT_GROUP_COUNTS);
  } else {
    ns_Ints(r, "w14", w14, NS_EVT_W14_WORDS);
    ns_Ints(r, "ids", e->ids, NS_EVT_IDS);
  }
  ns_Ints(r, "tail", tail, NS_EVT_TAIL_WORDS);
  /* local: its cm send slot, its place in the event bar and its gfx info (each machine's display), the pointers of
     the tail */
  ns_Local(r, 1);
  ns_Int(r, "exSlot", e->exSlot);
  ns_Int(r, "bar", e->slot != 0);
  ns_Int(r, "gfx", e->gfx != 0);
  ns_Hex(r, "ptrs", (unsigned int)ptrs);
  ns_Local(r, 0);
}

/* ---- the markets ----------------------------------------------------------------------------------------------- */

/* gm_Markets's markets (f3gmt.c; gm_LoadTables fills five, one more than the town slots) */
#define NS_STOCK_BLOCKS 5
#define NS_STOCK_GOODS ((int)(sizeof(gm_Markets[0].goods) / sizeof(GMSTOCK)))
#define NS_STOCK_GROUPS ((int)(sizeof(gm_Markets[0].goods[0].groups) / sizeof(GMSTOCKGROUP)))

/* entry i of the market table: per market its inhabitants and splendour, then its goods records that are in use */
static int ns_FillMarket(NSROW *r, int i) {
  const GMMARKET *b = &gm_Markets[i / (1 + NS_STOCK_GOODS)];
  const GMSTOCK *g;
  int groups[NS_STOCK_GROUPS];
  float factors[NS_STOCK_GROUPS];
  int k = i % (1 + NS_STOCK_GOODS);

  if (k == 0) {
    ns_Int(r, "inhabitants", b->inhabitants);
    ns_Int(r, "inhabitantsFactor", b->inhabitantsFactor);
    ns_Int(r, "splendour", b->splendour);
    ns_Int(r, "splendourFactor", b->splendourFactor);
    return 1;
  }
  g = &b->goods[k - 1];
  if (g->item == 0)
    return 0;
  ns_Uint(r, "item", g->item);
  ns_Int(r, "traded", g->traded);
  ns_Float(r, "rate", -1, g->rate);
  ns_Int(r, "v00c", g->v00c);
  ns_Ints(r, "daily", g->daily, (int)(sizeof(g->daily) / sizeof(g->daily[0])));
  ns_Float(r, "demand", -1, g->demand);
  ns_Float(r, "currentDemand", -1, g->currentDemand);
  ns_Uint(r, "offer", g->offer);
  ns_Float(r, "demandCarry", -1, g->demandCarry);
  ns_Int(r, "baseStock", g->baseStock);
  ns_Int(r, "stock", g->stock);
  ns_Float(r, "price", -1, g->price);
  ns_Uint(r, "marketKind", g->marketKind);
  for (k = 0; k < NS_STOCK_GROUPS; k++) {
    groups[k] = g->groups[k].group;
    factors[k] = g->groups[k].factor;
  }
  ns_Ints(r, "group", groups, NS_STOCK_GROUPS);
  ns_Floats(r, "groupFactor", factors, NS_STOCK_GROUPS);
  return 1;
}

/* ---- the tables ------------------------------------------------------------------------------------------------ */

/* the entries of each table (NS_T_*) */
static const int ns_Count[NS_TABLES] = {1,
                                        AI_MAX_CHARS,
                                        AI_MAX_BUILDINGS,
                                        AI_MAX_OBJECTS,
                                        42,
                                        16,
                                        1,
                                        AI_MAX_CHARS + NS_MAX_CARTS + ANM_MAX + NS_MAX_FIGURES + 1,
                                        CM_PARTY_RECORDS,
                                        HE_EVENTS,
                                        HE_EVENTS,
                                        HE_EVENTS,
                                        NS_STOCK_BLOCKS * (1 + NS_STOCK_GOODS),
                                        NS_FIGHT_ENTRIES};

static int ns_Enabled;
static int ns_Detail;
/* DESYNCTEST=<n> (netsum.h): the n-th minute's hash is returned changed, 0 none */
static int ns_DesyncTest;
/* NETSUMCOMPARE (netsum.h): each row C puts together for a table of World records is compared with the record's own */
static int ns_Compare;
/* DESYNCSTATE=<n> (netsum.h): after the n-th minute's hash, a field of the state is changed, 0 none */
static int ns_DesyncState;
static int ns_Minutes; /* the minutes hashed */
static char ns_Prefix[260] = "netsum";
static FILE *ns_Log;
static FILE *ns_DetailLog;
static int ns_Opened; /* tried to open the files (once: a failure is not retried every minute) */
static int ns_Session; /* the games this process played before this one: the second's files are <prefix>-p<k>-2 */
/* the detail lines are made: for the detail file or the ring (a network game's, netsumfmt.h ns_RingOn) */
static int ns_Details;
/* the time the minutes took, in performance counter ticks (netsum_Cost) */
static LONGLONG ns_CostAll, ns_CostFreq;
/* NORING (a measurement's): a network game keeps no ring */
static int ns_NoRing;
/* the tick ring is kept (with the ring of minutes); the sim steps since the game's first minute (netsum_Tick); the
   time the tick ring took */
static int ns_TicksOn;
static unsigned int ns_Steps;
static LONGLONG ns_TickCost;

/* fills r with entry i of table t; 0 when the entry is not in use */
static int ns_FillRow(int t, int i, NSROW *r) {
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
  case NS_T_POS:
    return ns_FillPos(r, i);
  case NS_T_PARTY:
    if (cm_Parties_arr[i].id == -1)
      return 0;
    ns_PartyRow(r, &cm_Parties_arr[i]);
    return 1;
  case NS_T_MKT:
    return ns_FillMarket(r, i);
  case NS_T_FIGHT:
    if (i >= NS_FIGHT_OUTCOMES)
      return ns_OutcomeRow(r, i - NS_FIGHT_OUTCOMES);
    return ns_FightSlotRow(r, i / NS_FIGHT_ROWS, i % NS_FIGHT_ROWS);
  }
  return ns_WorldRow(t, i, r);
}

static int ns_EvtSlots[HE_EVENTS];

static int ns_EvtOrder(const void *a, const void *b) {
  int x = he_Evts[*(const int *)a].id, y = he_Evts[*(const int *)b].id;

  return x < y ? -1 : x > y;
}

/* the objects the lists hold, in the order of their objIds; the detail file keeps each record's previous values by its
   slot */
static void ns_SumObjects(void) {
  NSROW *r;
  int i, k;

  for (i = 0; i < ns_NObjs; i++) {
    k = ns_ObjSlots[i];
    r = ns_RowStart();
    ns_ObjRow(r, &ai_Objects[k], &ns_ObjPlace[k]);
    ns_SumRow(NS_T_OBJ, ai_Objects[k].objId, r);
    if (ns_Details)
      ns_WriteDetail(NS_T_OBJ, k, ai_Objects[k].objId, r);
  }
  if (ns_Details && ai_Objects != 0)
    for (k = 0; k < AI_MAX_OBJECTS; k++)
      if (!ns_ObjFound[k])
        ns_WriteDetail(NS_T_OBJ, k, 0, 0);
}

/* the events in the order of their ids, the AI's errands and the shared kinds' events into their own tables; the
   detail file keeps each record's previous values by its slot */
static void ns_SumEvents(void) {
  static unsigned char listed[HE_EVENTS];
  const AIJOB *e;
  NSROW *r;
  int n = 0, i, s, t;

  for (s = 0; s < HE_EVENTS; s++)
    if (he_Evts[s].kind != HE_NULL)
      ns_EvtSlots[n++] = s;
  qsort(ns_EvtSlots, n, sizeof(ns_EvtSlots[0]), ns_EvtOrder);
  memset(listed, 0, sizeof(listed));
  for (i = 0; i < n; i++) {
    s = ns_EvtSlots[i];
    e = &he_Evts[s];
    r = ns_RowStart();
    if (e->opts & HE_OPT_TARGET_ONLY)
      ns_Local(r, 1);
    ns_EvtRow(r, e);
    t = ns_EvtIsErrand(e) ? NS_T_ERRAND : he_KindShared(e->kind) ? NS_T_SEVT : NS_T_EVT;
    if (e->opts & HE_OPT_TARGET_ONLY)
      ns_SumLocal(t, e->id, r);
    else
      ns_SumRow(t, e->id, r);
    if (ns_Details)
      ns_WriteDetail(t, s, e->id, r);
    listed[s] = (unsigned char)(1 + t);
  }
  if (ns_Details)
    for (s = 0; s < HE_EVENTS; s++)
      for (t = NS_T_EVT; t <= NS_T_SEVT; t++)
        if (listed[s] != 1 + t)
          ns_WriteDetail(t, s, 0, 0);
}

static void ns_FileName(char *path, int size, const char *ext) {
  char name[300];

  if (ns_Session == 0)
    sprintf(name, "%s-p%d.%s", ns_Prefix, ai_NetPlayer, ext);
  else
    sprintf(name, "%s-p%d-%d.%s", ns_Prefix, ai_NetPlayer, ns_Session + 1, ext);
  main_OwnFile(path, size, name);
}

/* the first minute: the ring and the detail lines for a network game, the files when the command line asks */
static void ns_Open(void) {
  char path[MAX_PATH + 40];
  int t, ring = !GAME_SOLO() && !ns_NoRing;

  ns_Opened = 1;
  if (ring || (ns_Enabled && ns_Detail)) {
    for (t = 0; t < NS_TABLES; t++)
      if (!ns_DetailInit(t, ns_Count[t]))
        break; /* without the memory, no detail lines */
    ns_Details = t == NS_TABLES;
  }
  ns_RingOn(ring && ns_Details);
  ns_TicksOn = ring && ns_Details;
  ns_Steps = 0;
  if (!ns_Enabled)
    return;
  ns_FileName(path, sizeof(path), "log");
  ns_Log = fopen(path, "w");
  if (ns_Log == 0)
    return;
  fprintf(ns_Log, "%s", netsum_Head());
  if (ns_Detail && ns_Details) {
    ns_FileName(path, sizeof(path), "detail");
    ns_DetailLog = fopen(path, "w");
  }
}

void netsum_EndGame(void) {
  if (!ns_Opened)
    return;
  if (ns_Log != 0)
    fclose(ns_Log);
  if (ns_DetailLog != 0)
    fclose(ns_DetailLog);
  ns_Log = 0;
  ns_DetailLog = 0;
  ns_DetailReset();
  ns_Details = 0;
  ns_Opened = 0;
  ns_Session++;
  ns_TicksOn = 0;
  netsum_ExactPositions = 0;
}

const char *netsum_Head(void) {
  static char head[96];

  sprintf(head, "# reguildx netsum 1, player %d of %d, %s\n", ai_NetPlayer, ai_NumPlayers,
          GAME_SOLO() ? "single player" : "network game");
  return head;
}

/* ---- the network trace ---------------------------------------------------------------------------------------- */

static FILE *ns_TraceFile;
static int ns_TraceMsgs = 1; /* the messages are traced until the clock runs */
static DWORD ns_TraceStart;

/* the trace's last lines, in memory without NETTRACE too (netsum_TraceTail): a ring of NS_TAIL bytes */
#define NS_TAIL 0x10000
static char ns_Tail[NS_TAIL];
static unsigned int ns_TailEnd; /* the bytes written so far; the ring holds the last NS_TAIL of them */

void netsum_Trace(const char *fmt, ...) {
  char line[512];
  va_list ap;
  int n, k;

  if (ns_TraceStart == 0)
    ns_TraceStart = timeGetTime();
  n = snprintf(line, sizeof(line), "%8lu ", (unsigned long)(timeGetTime() - ns_TraceStart));
  va_start(ap, fmt);
  k = vsnprintf(line + n, sizeof(line) - n - 1, fmt, ap);
  va_end(ap);
  n = k < 0 ? n : n + k < (int)sizeof(line) - 1 ? n + k : (int)sizeof(line) - 2;
  line[n++] = '\n';
  for (k = 0; k < n; k++)
    ns_Tail[ns_TailEnd++ % NS_TAIL] = line[k];
  if (ns_TraceFile == 0)
    return;
  fprintf(ns_TraceFile, "%8lu ", (unsigned long)(timeGetTime() - ns_TraceStart));
  va_start(ap, fmt);
  vfprintf(ns_TraceFile, fmt, ap);
  va_end(ap);
  fputc('\n', ns_TraceFile);
  fflush(ns_TraceFile);
}

unsigned int netsum_TraceTailCopy(char *buf, unsigned int size) {
  unsigned int from = ns_TailEnd > NS_TAIL ? ns_TailEnd - NS_TAIL : 0, n = 0;

  if (from > 0)
    while (from < ns_TailEnd && ns_Tail[from++ % NS_TAIL] != '\n')
      ;
  if (ns_TailEnd - from > size)
    from = ns_TailEnd - size;
  while (from < ns_TailEnd)
    buf[n++] = ns_Tail[from++ % NS_TAIL];
  return n;
}

int netsum_TraceTail(const char *path) {
  FILE *f = fopen(path, "wb");
  unsigned int from = ns_TailEnd > NS_TAIL ? ns_TailEnd - NS_TAIL : 0, i;

  if (f == 0)
    return 0;
  /* a cut first line is dropped */
  if (from > 0)
    while (from < ns_TailEnd && ns_Tail[from++ % NS_TAIL] != '\n')
      ;
  for (i = from; i < ns_TailEnd; i++)
    fputc(ns_Tail[i % NS_TAIL], f);
  fclose(f);
  return 1;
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
  int detail = 0;
  const char *test = strstr(cmd, "DESYNCTEST=");

  if (test != 0)
    ns_DesyncTest = atoi(test + strlen("DESYNCTEST="));
  if (strstr(cmd, "NORING") != 0)
    ns_NoRing = 1;
  if (strstr(cmd, "NETSUMCOMPARE") != 0)
    ns_Compare = 1;
  test = strstr(cmd, "DESYNCSTATE=");
  if (test != 0)
    ns_DesyncState = atoi(test + strlen("DESYNCSTATE="));

  if (strstr(cmd, "NETTRACE") != 0 && ns_TraceFile == 0) {
    char name[32], path[MAX_PATH];

    sprintf(name, "nettrace-%lu.log", (unsigned long)GetCurrentProcessId());
    main_OwnFile(path, sizeof(path), name);
    ns_TraceFile = fopen(path, "w");
    ns_TraceStart = timeGetTime();
    netsum_Trace("start: %s", cmd);
  }
  if (!ns_Command(cmd, &detail, ns_Prefix, sizeof(ns_Prefix)))
    return;
  ns_Enabled = 1;
  if (detail)
    ns_Detail = 1;
}

int netsum_On(void) { return ns_Enabled; }

void netsum_Note(const char *text) { ns_Note(ns_Log, text); }

void netsum_Cost(void) {
  if (ns_CostFreq == 0)
    return;
  netsum_Trace("netsum: cost over %d minutes: %.1f ms (the hashes%s%s), the ring %u KB; the tick ring over %u steps "
               "%.1f ms, %u KB",
               ns_Minutes, ns_CostAll * 1000.0 / ns_CostFreq, ns_DetailLog != 0 ? ", the detail file" : "",
               ns_Details && !ns_NoRing && !GAME_SOLO() ? ", the ring's detail lines" : "", ns_RingBytes() / 1024,
               ns_Steps, ns_TickCost * 1000.0 / ns_CostFreq, ns_TickBytes() / 1024);
}

unsigned int netsum_Steps(void) { return ns_Steps; }

void netsum_Tick(void) {
  const CHARACTER *ch;
  const AICHAR *c;
  float v[6];
  int k, n;
  LARGE_INTEGER a, b;

  if (!ns_TicksOn)
    return;
  ns_Steps++;
  QueryPerformanceCounter(&a);
  ns_TickBegin(ns_Steps, ai_Time_rec.year, ai_Time_rec.hour, ai_Time_rec.min);
  n = ch_OrderCount();
  for (k = 0; k < n; k++) {
    ch = ch_OrderAt(k);
    if (ch == 0 || ch->obj == 0 || ch->local || ch->ghost || (!ch_InTown(ch) && !(ch->flags.all & 0x8000)))
      continue;
    v[0] = ch->obj->pos.x;
    v[1] = ch->obj->pos.y;
    v[2] = ch->obj->pos.z;
    v[3] = ch->obj->rotation.x;
    v[4] = ch->obj->rotation.y;
    v[5] = ch->obj->rotation.z;
    c = ch->obj->owner;
    ns_TickBody(ch->obj->name, c >= ai_Chars && c < ai_Chars + AI_MAX_CHARS ? (int)(c - ai_Chars) : -1, v);
  }
  ns_TickEnd();
  QueryPerformanceCounter(&b);
  ns_TickCost += b.QuadPart - a.QuadPart;
}

unsigned long long netsum_Minute(void) {
  NSROW *r;
  int t, i, used;
  unsigned long long total;
  LARGE_INTEGER a, b;

  if (ns_TraceMsgs && ns_TraceFile != 0) {
    netsum_Trace("the clock runs (year %d %02u:%02d): no more message lines", ai_Time_rec.year, ai_Time_rec.hour,
                 ai_Time_rec.min);
    ns_TraceMsgs = 0;
  }
  QueryPerformanceCounter(&a);
  if (!ns_Opened)
    ns_Open();
  ns_MinuteStart(ai_Time_rec.year, ai_Time_rec.hour, ai_Time_rec.min);
  ns_CollectCarts();
  ns_CollectFigures();
  ns_CollectBodies();
  ns_CollectObjects();
  ns_CollectApEvents();
  ns_CollectWorth();
  for (t = 0; t < NS_TABLES; t++) {
    if (t == NS_T_EVT) {
      ns_SumEvents();
      continue;
    }
    if (t == NS_T_ERRAND || t == NS_T_SEVT)
      continue; /* with the events */
    if (t == NS_T_OBJ) {
      ns_SumObjects();
      continue;
    }
    for (i = 0; i < ns_Count[t]; i++) {
      r = ns_RowStart();
      used = ns_FillRow(t, i, r);
      if (used && ns_Compare)
        ns_WorldCompare(t, i, r);
      if (ns_Details)
        ns_WriteDetail(t, i, i, used ? r : 0);
      if (used)
        ns_SumRow(t, i, r);
    }
  }
  ns_WriteSummary(rng_State(), simrng_State());
  ns_MinuteEnd(ns_Log, ns_DetailLog);
  total = ns_Total();
  if (++ns_Minutes == ns_DesyncTest) {
    netsum_Trace("desync test: this minute's hash is changed (year %d %02u:%02d)", ai_Time_rec.year,
                 ai_Time_rec.hour, ai_Time_rec.min);
    total = ~total;
  }
  if (ns_Minutes == ns_DesyncState) {
    netsum_Trace("desync test: the first player record's spyPaid is changed (year %d %02u:%02d)", ai_Time_rec.year,
                 ai_Time_rec.hour, ai_Time_rec.min);
    gm_PlayerRecsArr[0].spyPaid++;
  }
  QueryPerformanceCounter(&b);
  ns_CostAll += b.QuadPart - a.QuadPart;
  if (ns_CostFreq == 0) {
    QueryPerformanceFrequency(&a);
    ns_CostFreq = a.QuadPart;
  }
  if (ns_Minutes % 600 == 0)
    netsum_Cost();
  return total;
}
