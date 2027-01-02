/* he_c.c -- Event handlers: upgrades, hiring, transports, cart repair, message boxes, slot orders and herb gathering.
   */
struct AHMRECIPE;
struct D3SM;
struct SBBANK;
struct SBSAMPLE;
union AHMGRID;
struct D3SM;
#include "sdl3_string.h"
#include "sdl3_message.h"
#include "d2_types.h"
#include "f3snd_types.h" /* G16TRACKHANDLES (snd_TrackHandles) */
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "he.h"
#include "he_c.h"
#include "hmt_types.h"
#include "d3.h"
#include "d3_quad.h"
#include "d3.h"
#include "d3_light.h"
#include "txt.h"
#include "di_input.h"
#include "evt.h"
#include "data_views.h"

extern const unsigned __int64 gypsyFilter; /* 0x5eed68, lcmap.c */
#include "menu_types.h"

extern G16TRACKHANDLES snd_TrackHandles;
extern struct D3TRAIN *d3t_RainCur;
extern int ai_PermsDirty;

#include "sv_types.h"
extern float gm_DayStartHours[];
extern char main_GamePath[]; /* 0x624690, main.c: the game directory */
extern float gm_DayEndHours[];

#include "cm_types.h"
#include "ahm_types.h" /* AHMRECIPE */
extern const float gm_DesireRanges[476];
extern const float gv_SaleShares[];

struct AICHAR;
struct AMTOFFICE;
struct CHARACTER;
struct CHACTION;
struct EVTSCRIPT;
struct PLANT;
struct HMTSONG;
struct AITIME;

/* one of the ten 16-byte slots of the walk event 0x7a at the tail's +0x00 (he_StartWalk clears them) */
typedef struct
    HEDETECT { /* he_DetectAttack's question and answer (he_RunRobbery builds it on its stack) */
  struct AIBLD *bld; /* 0x0, the building attacked */
  float
      range; /* 0x4, how near a watch character has to stand to see it (5000.0f) */
  HEEVENT *ev;    /* 0x8, the attack event */
  HEEVENT *found; /* 0xc, the watch event that saw it, 0 at the start */
} HEDETECT;
typedef union HESOLDMSG { /* the data of the sys message 4 he_RunObjectUpgrade sends: an hour from now as AITIME, of
                             which the building and the object overwrite the first 8 bytes (the
                             original's order) */
  AITIME due;
  struct {
    int bld;   /* 0x0, the building's id */
    int objId; /* 0x4, the sold object's id (AIOBJ.objId) */
  } sold;
  char data
      [0x7c]; /* the 0x7c bytes cm_SendExSysMessage copies into its message */
} HESOLDMSG;
#define HE_WALK_PARTNERS1                                                      \
  0x20a0 /* the two partner masks of he_FillWalkSlot's ai_FindPartnersRandomWalk (bits not read yet) */
#define HE_WALK_PARTNERS2 0x402c20
#define HE_WALK_BUILDINGS                                                      \
  0x1a7f4c3a0i64 /* the building kinds of a walk (bit k: ai_BldProtos kind k; he_StepWalk tests the same mask) */

#include "ls.h"
#include "f3init.h"
#include "d2.h"
#include "d3_anim.h"
#include "d3_engine.h"
#include "d3_int_io.h"
#include "d3_interface.h"
#include "d3_io_a.h"
#include "d3_par.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "err.h"
#include "gfx.h"
#include "io_text.h"
#include "main.h"
#include "mem.h"
#include "rd.h"
#include "tb.h"
#include "tr.h"
#include "udp.h"
#include "d3_pose.h"
#include "sv_t.h"
#include "lc.h"
#include "ai_bld.h"
#include "f3gm_carry.h"
#include "ai_char.h"
#include "f3gm_types.h" /* AIOBJPROTO / GM_GOOD (the goods prototypes) */
#include "gv_types.h"
#include "ch.h"
#include "am_types.h"
#include "net.h"
#include "amt_types.h"
#include "rt_types.h"
#include "rt.h"
#include "d3_tools.h"
#include "d3_snd.h"
#include "sblib.h"
#include "vfs.h"
#include "sv.h"
#include "f3gm.h"
#include "cm.h"
#include "gv.h"
#include "ahm.h"
#include "am.h"
#include "amt.h"
#include "pcmd.h" /* sim_MoveBuildingMoney */
#include "he_errand.h" /* he_ErrandMoveOut */
#include "mission.h"
#include "rmsg.h"
#include "aishared.h" /* the port's: a human who left the game */
#include "netsum.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
int gm_SumListMoney(
    void *
        list); /* f3gmt.c, folded into gm_SumListAmounts 0x509e30: he_AllocBuildingSale pushes only the list */
#define HE_BARD_MARK                                                           \
  'hBrD' /* he_RunBard's mark of the bard's script (EVTSCRIPT.tag[0]) */
typedef struct
    HECHILDLIST { /* the children of a scene object, collected by he_CollectChild */
  D3OBJECT *root;        /* 0x000, the object walked */
  D3OBJECT *items[0x40]; /* 0x004 */
  int count;             /* 0x104 */
} HECHILDLIST;
#define MEETING_KINDS_LO                                                                      \
  0x807c4116 /* the building kinds 1, 2, 4, 8, 0xa, 0xe, 0x12 .. 0x16 and 0x1f whose people a \
                 meeting's disease reaches (he_Unk572310's 1 << kind mask, kinds below 0x20) */
#define MEETING_KINDS_HI 1 /* the same for the kinds from 0x20 on: 0x20 */
#define PLUNDER_PARTNER_FLAGS                                                  \
  0x700408 /* the partner-chain flags the plunder event's victim search passes \
              ai_PickPartnerRandomWalk (an immediate, no address; the bits are not read) */
#define HE_MEET_MARK                                                           \
  'fgPs' /* the meeting scene's mark (event 0x91: EVTSCRIPT.tag[0], the building id in tag[1]) */
/* the snow / rain levels (sv_SnowLevel, sv_RainLevel) above which a cart drives slower and arrives damaged more
   often (he_SetCartSpeed, he_RunTransport) */
#define HE_HEAVY_SNOW 100
#define HE_HEAVY_RAIN 200

/* unit split: the declarations of he before the moved functions */
#include <stdarg.h>
#include <math.h>
#include "simrng.h" /* the port's: the simulation's generator */
void he_AllocDueIsStart(HEEVENT *ev);
struct D3OBJECT;
int sprintf(char *buf, const char *fmt, ...);
int ai_PickActionBuilding(const struct AICHAR *p, int a, __int64 mask, int lo, float hi, int *out);
/* 0x4a63f0, @original: amt_ai.c defines lo as a float; this unit passes it as an int, he_AllocBrawl its (null) home
   building through a register (push edi) */
typedef struct
    HEINN { /* he_RunInnSim's list of the inns (he_FindGuestInn walks it, 12 bytes each) */
  AIBLD
  *inn; /* 0x0, the inn (a building of kind 0x16), 0: the end of the list */
  AIOBJ *drink1; /* 0x4, its bar's good 0x179, 0: none */
  AIOBJ *drink2; /* 0x8, its bar's good 0x17a, 0: none */
} HEINN;
struct ORDSTATS;
#pragma pack(push, 1)
typedef struct
    HERANKHEAD { /* 0xcf bytes, the head packet of the ranking he_RunRanking sends (udp_Send) */
  unsigned short one;  /* 0x00, 1 */
  unsigned short kind; /* 0x02, 3: the head */
  unsigned short size; /* 0x04, 0xcf, the bytes sent */
  char titles[5]
             [0x18]; /* 0x06, the five column titles (texts 0x16b7 .. 0x16bb) */
  char player[0x20]; /* 0x7e, the own player's name */
  char worthTitle[0x18];  /* 0x9e, "Vermögen" */
  char pointsTitle[0x18]; /* 0xb6, "Gewinnpunkte" */
  unsigned char count;    /* 0xce, the players that follow */
} HERANKHEAD;
typedef struct
    HERANKLINE { /* 0xb9 bytes, one ranked player's packet (after HERANKHEAD) */
  unsigned short one;  /* 0x00, 1 */
  unsigned short kind; /* 0x02, 2: a line */
  unsigned short size; /* 0x04, 0xb9, the bytes sent */
  unsigned int netId;  /* 0x06, the character's netId */
  int worth; /* 0x0a, GMRANK.worth in the own player's money (gm_ConvertMoney) */
  int points;          /* 0x0e, GMRANK.points */
  unsigned char count; /* 0x12, the players ranked */
  unsigned char
      player; /* 0x13, 1 for a player's character (kind 6 / 7), else 2 */
  unsigned char skills[5]; /* 0x14, AICHAR.skills */
  char name[0x18];         /* 0x19, the name */
  char job
      [0x20]; /* 0x31, the profession (text 0x130, + 0x5f for a woman, + professionTitle) */
  char rank[0x20]; /* 0x51, the rank (text 0x114, + 0xa for a woman, + b00d) */
  char office
      [0x24]; /* 0x71, the office (text 0x253, + 0x28 for a woman, + officeKind) */
  char office2
      [0x24]; /* 0x95, the second office (the same texts, + secondOffice) */
} HERANKLINE;
#pragma pack(pop)
int he_PickNearBuilding(AICHAR *c, int n, AIBLD **blds, int *bldId, int *objId);

/* unit split: the definitions of he the functions of he_c use */
void he_RunDueNow(HEEVENT *ev);

/* 0x5538b0, ends every started event (opts & 3) the character p (its AICHAR record, by its netId; nothing for a
   free slot) takes part in: the pair events 0x41, 0x6f and 0x45 (either partner; the other one is looked up with
   gm_FindChar first), the offer events 0x2c (as the suitor or a guest (who[0], who[2], who[5]) the offer's
   crimes are handed over first, cm_SendHandOverCrimes (who[0], who[1], the event's id, 0); as the partner who[1]
   only ended), the events 0x47 (either partner), the apprenticeships 0x5e and the university courses 0x5f (as the
   parent). The port's: every machine ends them, the offer's crimes handed back in place (gv_HandOverCrimes), as every
   machine runs this.
   Any of the offer's six seats ends it with its crimes handed back: fixes the original's bug, which left the
   assessors' (who[3], who[4]) out, so that their trial read them through null pointers (he_person.c he_RunTrial),
   and kept the crimes held for the partner's ended one */
void he_EndPersonEvents(AICHAR *p) {
  AICHAR *c = p;
  HEEVENT *e;
  int a;

  if (c == 0 || c->id == 0xffff)
    return;
  for (e = he_FindEvent(1, 0, HE_WERBUNG); e != 0; e = he_NextEvent()) {
    if (e->courtship.suitor == (int)c->netId) {
      gm_FindChar(e->courtship.courted);
      he_EndEventNow(e);
    } else if (e->courtship.courted == (int)c->netId) {
      gm_FindChar(e->courtship.suitor);
      he_EndEventNow(e);
    }
  }
  for (e = he_FindEvent(1, 0, HE_GELIEBTE); e != 0; e = he_NextEvent()) {
    if (e->lover.keeper == (int)c->netId) {
      gm_FindChar(e->lover.lover);
      he_EndEventNow(e);
    } else if (e->lover.lover == (int)c->netId) {
      gm_FindChar(e->lover.keeper);
      he_EndEventNow(e);
    }
  }
  for (e = he_FindEvent(1, 0, HE_ERPRESSUNG); e != 0; e = he_NextEvent()) {
    if (e->blackmail.blackmailer == (int)c->netId) {
      gm_FindChar(e->blackmail.victim);
      he_EndEventNow(e);
    } else if (e->blackmail.victim == (int)c->netId) {
      gm_FindChar(e->blackmail.blackmailer);
      he_EndEventNow(e);
    }
  }
  for (e = he_FindEvent(1, 0, HE_PROZESS); e != 0; e = he_NextEvent()) {
    a = e->trial.seats[0];
    if (a == (int)c->netId || e->trial.seats[1] == (int)c->netId || e->trial.seats[2] == (int)c->netId ||
        e->trial.seats[3] == (int)c->netId || e->trial.seats[4] == (int)c->netId ||
        e->trial.seats[5] == (int)c->netId) {
      gv_HandOverCrimes(a, e->trial.seats[1], e->id, 0);
      he_EndEventNow(e);
    }
  }
  for (e = he_FindEvent(1, 0, HE_BELEIDIGUNG); e != 0; e = he_NextEvent()) {
    if (e->insult.insulter == (int)c->netId || e->insult.insulted == (int)c->netId)
      he_EndEventNow(e);
  }
  for (e = he_FindEvent(1, 0, HE_BERUFSAUSBILDUNG); e != 0; e = he_NextEvent()) {
    if (e->apprenticeship.parent == (int)c->netId)
      he_EndEventNow(e);
  }
  for (e = he_FindEvent(1, 0, HE_UNI); e != 0; e = he_NextEvent()) {
    if (e->university.parent == (int)c->netId)
      he_EndEventNow(e);
  }
}

/* the first guard of the watch w that stands closer to d's building than d's range (the 3D distance of its body to the
   building's object), 0: none; this machine's view of the scene, but for a shared run's (he_WatchCatchesHere), which
   sees the bodies in the town alone: one in an interior stands in its coordinates, each machine's display */
static AICHAR *he_GuardSeeing(HEDETECT *d, HEEVENT *w) {
  AICHAR *seen;
  D3OBJECT *a, *b;
  float dx, dy, dz;
  int i;

  for (i = 0; i < 4; i++) {
    if (w->patrol.guards[i] == -1)
      continue;
    seen = gm_FindChar(w->patrol.guards[i]);
    if (seen == 0 || (ai_InShared() && (AI_SCENE(seen) == 0 || !ch_InTown(AI_SCENE(seen)))))
      continue;
    a = AI_BLD_VIEW(d->bld)->object;
    b = CH_OBJ(AI_SCENE(seen));
    dx = a->pos.x - b->pos.x;
    dy = a->pos.y - b->pos.y;
    dz = a->pos.z - b->pos.z;
    if ((float)sqrt(dz * dz + dy * dy + dx * dx) < d->range)
      return seen;
  }
  return 0;
}

/* 0x553ae0, the detection check of an attack on a building (he_RunRobbery asks it with the range 2500.0f,
   he_RunBurglary with 5000.0f): looks for a free watch event 0x43 (no attack bound to it yet, of another character than
   the attacker's event) one of whose four characters stands closer to the building than the range (he_GuardSeeing).
   Found: the event goes to d->found; 1. Nothing found (or no building object): 0. The question comes as an integer
   (intptr_t): the callers treat their HEDETECT as escaped (he_RunBurglary keeps d.found loaded across gv_Accuse;
   @original: a HEDETECT * parameter frees d for the allocator, he_RunRobbery byte -> draft, he_RunBurglary 10 bytes
   shorter). The port's (seam C): it only picks the watch; he_WatchCatchesHere binds it and he_SendWatchGuards does the
   rest of the original's work */
int he_DetectAttack(intptr_t p) {
  HEDETECT *d = (HEDETECT *)p;
  HEEVENT *e;

  if (d->bld == 0 || AI_BLD_VIEW(d->bld)->object == 0)
    return 0;
  for (e = he_FindEvent(1, 0, HE_STREIFE); e != 0; e = he_NextEvent()) {
    if (e->patrol.wait != HE_WATCH_FREE || e->charNetId == d->ev->charNetId)
      continue;
    if (he_GuardSeeing(d, e) != 0) {
      d->found = e;
      return 1;
    }
  }
  return 0;
}

/* the original's he_DetectAttack once a watch saw the attack: its characters are stopped, the one that saw it beckons
   ("gestik/herranwinken"), all are sent to the building ("Detected") with a scornful gesture ("gestik/abfaellig"
   1 .. 2). The port's: sent once the watch is bound, the one that saw it looked up again then */
static void he_SendWatchGuards(HEDETECT *d) {
  HEEVENT *w = d->found;
  AICHAR *seen = he_GuardSeeing(d, w);
  int i;

  for (i = 0; i < 4; i++) {
    if (w->patrol.guards[i] == -1 || gm_FindChar(w->patrol.guards[i]) == 0)
      continue;
    cm_SendChrStop(w->patrol.guards[i]);
    if (seen != 0 && (int)seen->netId == w->patrol.guards[i])
      cm_SendChrAnim(w->patrol.guards[i], "gestik/herranwinken", 2);
    cm_SendChrGotoBuilding(w->patrol.guards[i], d->bld->id, -1, 0, 1,
                           "Detected");
    cm_SendChrAnim(w->patrol.guards[i], "gestik/abfaellig", util_Random(2) + 1);
  }
}

/* he_WatchCatchesHere's answers */
#define HE_CAUGHT_NOT 0 /* no free watch sees it */
#define HE_CAUGHT 1     /* a watch is bound to it: d->found, its guards sent */

/* the port's (seam C, docs/simulation.md): whether a watch catches the attack d, asked by the attack's run handler in
   its detection stage, in place of the original's he_DetectAttack, which bound the watch in its own record and posted
   the whole record (cm_SendExSetHE 0x400). The attack is a shared kind (he.h he_KindShared), whose run every machine
   makes at one point of the events' region: there the watch is bound in place by watch_bind's rule (pcmd.h
   sim_BindWatchHere), so its guards go in the same run; HE_CAUGHT with d->found, or HE_CAUGHT_NOT */
static int he_WatchCatchesHere(HEDETECT *d) {
  if (he_DetectAttack((intptr_t)d) == 0 || sim_BindWatchHere(d->found, d->ev->id, d->ev->charNetId) != 0)
    return HE_CAUGHT_NOT;
  he_SendWatchGuards(d);
  return HE_CAUGHT;
}
/* 0x553cc0, 1 unless the building `p` has a protection money event 0x62 that was paid (HEEVENT.protection.victim is its
   id and answer 1): only an unprotected building is attacked or robbed; a null building gives 1 */

int he_NoProtectionEvent(const AIBLD *p) {
  const AIBLD *b = p;
  HEEVENT *e;
  HEEVENT *pr;

  if (b == 0)
    return 1;
  for (e = he_FindEvent(1, 0, HE_SCHUTZGELD); e != 0; e = he_NextEvent()) {
    pr = e;
    if (pr->protection.victim == b->id && pr->protection.answer == 1)
      return 0;
  }
  return 1;
}
/* 0x553d10, 1 unless a quarrel event 0x2e is running between the characters a and b (its victim / threatener are
   their netIds), then 0 */

int he_NoEvent2ePair(const AICHAR *a, const AICHAR *b) {
  const AICHAR *ca = a;
  const AICHAR *cb = b;
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_DROHEN); e != 0; e = he_NextEvent()) {
    if ((int)cb->netId == e->threat.victim && e->threat.threatener == (int)ca->netId)
      return 0;
  }
  return 1;
}
/* 0x553d60, 1 unless an insult news event 0x4b is running from the character a to b (its intimidator / victim are
   their netIds), then 0 */

int he_NoEvent4bPair(const AICHAR *a, const AICHAR *b) {
  const AICHAR *ca = a;
  const AICHAR *cb = b;
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_FURCHT_EINFLOESSEN); e != 0; e = he_NextEvent()) {
    if ((int)cb->netId == e->intimidation.victim && (int)ca->netId == e->intimidation.intimidator)
      return 0;
  }
  return 1;
}
/* 0x553db0, 1 unless a pamphlet event 0x35 of the character *a is running about the character b
   (HEEVENT.pamphlet.victim is that character's netId; ai_PamphletAmountCB), then 0; *count (when given) receives the
   number of a's pamphlets */

int he_NoPamphletAgainst(const AICHAR *a, const AICHAR *b, int *count) {
  const AICHAR *c = b;
  HEEVENT *e;
  int n = 0;

  e = he_FindEvent(2, 2, a->id, 0, HE_PAMPHLET);
  while (e != 0) {
    if ((int)c->netId == e->pamphlet.victim)
      return 0;
    e = he_NextEvent();
    n++;
  }
  if (count != 0)
    *count = n;
  return 1;
}
/* 0x553e10, the alloc handler of the object upgrade event 2: the due clock (HEEVENT.end) is now, one second later
   with gm_AllowAll set, else after the production time (AIOBJPROTO.workTime) of the upgrade
      (HEEVENT.objectUpgrade.good) */

void he_AllocObjectUpgrade(HEEVENT *e) {
  HEEVENT *s = e;
  const AIOBJPROTO *good;

  good = (&ai_ObjProtos[s->objectUpgrade.good]);
  e->end = ai_Clock;
  if (gm_AllowAll != 0)
    gm_AddTime(&e->end, 0, 0, 1);
  else
    gm_AddTime(&e->end, 0, good->workTime, 0);
}

/* 0x553e90, the run handler of the object upgrade event 2 (HEEVENT.objectUpgrade; its init he_AllocObjectUpgrade sets
   it due after the good's production time): stage 0 goes to 1; stage 1, once due, replaces the object `from` of
   the building HEEVENT.from (cm_SendExSellObject: the upgrade, one piece, to the own player) and keeps the send slot
   (stage 2; the port's: the object the send made, HEEVENT.objectUpgrade.made, as the send applies in place); a gone
   building frees the event. Stage 2 waits for the slot and its object: a grave (0x1f9 / 0x1fd / 0x201) opens a
   grave order of the size 1 / 2 / 3 for the building's owner (gv_OrderOpenSize), a 0x12d sends the message 0x2a
   to the player character; an owner of the kind 6 (a player character) gets the news 0x606 (0x60b when the
   building's master is a kind 1 character with AI_WORK_ORDER_ACTIVE and notify is set): the text 0x1c2b with the
   quick jump to "ob_<NAME>" of the good while the object is still in the building (not a 0xfd), else 0x1c2d;
   the object gets the bits 0xa0 (the port's: this machine's upgrade mark, init_MarkUpgrade). Then the sys message
   4 (the building, the object's id) and the event is freed */
void he_RunObjectUpgrade(HEEVENT *e) {
  HEEVENT *s = e;
  AIOBJ *p, *q;
  AIBLD *b;
  unsigned short ty;
  const AIOBJPROTO *g;
  int tid;

  switch (e->stage) {
  case 0:
    e->stage = 1;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0) {
      he_FreeEvent(e);
      return;
    }
    gm_Query(AI_BLD_OBJECTS(b), 1, 1, s->objectUpgrade.from);
    p = (AIOBJ *)cm_GetSlotValue(
        cm_SendExSellObject(s->objectUpgrade.from, -1, s->objectUpgrade.good, 1, ai_TownSlot, 0));
    s->objectUpgrade.made = p != 0 ? p->objId : -1;
    e->stage = e->stage + 1;
    return;
  case 2:
    p = 0;
    if (s->objectUpgrade.made != -1)
      gm_FindById(0, &p, 0, s->objectUpgrade.made);
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0 || p == 0) {
      he_FreeEvent(e);
      return;
    }
    ty = p->proto;
    if (ty == ob_GRAEBER_KLEIN)
      gv_OrderOpenSize(&ai_Chars[b->owner], b, 1);
    else if (ty == ob_GRAEBER_MITTEL)
      gv_OrderOpenSize(&ai_Chars[b->owner], b, 2);
    else if (ty == ob_GRUFT)
      gv_OrderOpenSize(&ai_Chars[b->owner], b, 3);
    else if (ty == ob_STAMMTISCH) {
      AIMSG msg;

      D3_ZERO(&msg, sizeof(msg));
      msg.type = HE_STAMMTISCH;
      msg.to = ai_HomePlayer(&ai_Chars[b->owner])->netId; /* the original's machine's player */
      msg.fromId = b->id;
      msg.arg[0] = b->id;
      msg.flags = 2;
      cm_SendLongMessage(&msg);
    }
    if (ai_IsHuman(&ai_Chars[b->owner])) {
      char text[0x400];
      char jump[0x80];
      char name[0x80];

      q = gm_Query(AI_BLD_OBJECTS(b), 1, 1, s->objectUpgrade.from);
      g = (&ai_ObjProtos[s->objectUpgrade.good]);
      if (q != 0 && q->proto != ob_AUSSEN_RAUM) {
        tid = 0x606;
        if (ai_BldProtos[b->type].kind != gt_GEFAENGNIS) {
          AICHAR *m = gm_FindCharacterByMaster(b);

          if (m != 0 && m->kind == AICHAR_FOREMAN && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0 &&
              s->objectUpgrade.notify != 0)
            tid = 0x60b;
        }
        strcpy(name, g->name);
        strupr(name);
        sprintf(jump, "ob_%s", name);
        txt_Format(text, TXT_NEV_SPIELER_UPGRADE_GEBAEUDE_INNENOBJEKT_UPGRADE,
                   b, s->objectUpgrade.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
        he_NoticeQuickjump(ai_Chars[b->owner].netId, e->fromId, text, 0, tid, b->id, s->objectUpgrade.from, jump,
                           "_NACHRICHTEN_HS_53");
      } else {
        tid = 0x606;
        if (ai_BldProtos[b->type].kind != gt_GEFAENGNIS) {
          AICHAR *m = gm_FindCharacterByMaster(b);

          if (m != 0 && m->kind == AICHAR_FOREMAN && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0 &&
              s->objectUpgrade.notify != 0)
            tid = 0x60b;
        }
        txt_Format(text, TXT_NEV_SPIELER_UPGRADE_GEBAEUDE_AUSSENOBJEKT_UPGRADE,
                   b, s->objectUpgrade.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
        he_NoticeQuickjump(ai_Chars[b->owner].netId, e->fromId, text, 0, tid, b->id, -1, 0, "_NACHRICHTEN_HS_54");
      }
      /* the port's: the effect's mark is this machine's display state, not the shared object's flags; the
         original's machine was the owner's */
      if (&ai_Chars[b->owner] == ai_TownChar())
        init_MarkUpgrade(p->objId);
    }
    /* the port's: the sys message 4 (one second later) refreshed the scene on every machine; a shared run shows it
       in place, as a sys message is no shared send. The original read the sold object without a test */
    q = gm_Query(AI_BLD_OBJECTS(b), 1, 1, s->objectUpgrade.from);
    cm_ShowBuildingScene(b->id, q != 0 ? q->objId : -1);
    he_FreeEvent(e);
  }
}

/* tl:0x542950, the allocation handler of the worker / master hire events (6 / 7): the due clock is the start clock,
   posted 0xf minutes later */
void he_AllocHire(HEEVENT *ev) {
  ev->end = ev->start;
  gm_AddTime(&ev->end, 0, 0xf, 0);
}
/* 0x554320, the run handler of the worker hire event 6 (HEEVENT.workerHire; its alloc handler he_AllocHire): stages
   -2 / -1 free it, stage 0 goes to 1. Stage 1, once due: the building HEEVENT.from (gone: freed); when the job cost of
   its kind (gm_JobCost for the owner) is above the owner's cash (gm_CharCash) the owner gets the news
   0x1a40 and the event is freed; else the first row with hires left (requests[] > 0) has a worker of the
   title `title` spawned at the building (cm_SendHire, its slot; the port's: the hired worker's netId, as the send
   applies in place), none: freed; due an hour later (stage 2). Stage 2
   waits for the spawn: none ("Einwohnerlimit erreicht!", the population limit) frees the event; else the worker
   (hired) walks to the target object's entrance ("dummy_EINGANG"; the building's main object when target is -1),
   stage 3 an hour later. Stage 3 books one: the worker pays the job cost (cm_SendMoveGoodsUnchecked) to the
   event's character, whose player record counts it (AIPLAYERREC.hirePaid), a player character (kind 6 / 7)
   gets the news 0x1bab (0x60c when the building's master is a character with AI_WORK_ORDER_ACTIVE, else 0x5f2); with
   hires left stage 1 again after 30 .. 39 minutes, else the event is freed */
void he_RunHireWorker(HEEVENT *e) {
  HEEVENT *c = e;
  AIBLD *b;
  AICHAR *p, *m, *owner;
  AIOBJ *o;
  AIPLAYERREC *f;
  int i, cost;
  char text[0x400];

  switch (e->stage) {
  case -2:
  case -1:
    break;
  case 0:
    e->stage = e->stage + 1;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    owner = &ai_Chars[b->owner];
    cost = (int)gm_JobCost(owner, b->type, -1, 1);
    if (cost > gm_CharCash(&ai_Chars[b->owner])) {
      txt_Format(text, TXT_MN_PERSONALBUCH_KEIN_GELD, b);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, e->fromId, text, 0, 0x5f2, b->id, c->workerHire.target, 0, 0);
      he_FreeEvent(e);
      return;
    }
    for (i = 0; i < 12; i++) {
      if (c->workerHire.requests[i] > 0) {
        p = (AICHAR *)cm_GetSlotValue(cm_SendHire(b, AICHAR_WORKER, c->workerHire.title, 0));
        c->workerHire.hired = p != 0 ? p->netId : HE_NO_HIRE;
        break;
      }
    }
    if (i >= 12)
      break;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    e->stage = e->stage + 1;
    return;
  case 2:
    if (c->workerHire.hired == HE_NO_HIRE) {
      he_Notice(ai_Chars[e->charId].netId, -1, "$2AEinwohnerlimit erreicht!", 0, 0x5f2, 0);
      he_FreeEvent(e);
      return;
    }
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    if (c->workerHire.target == -1) {
      o = gm_BuildingMainObject(b);
      if (o != 0)
        c->workerHire.target = o->objId;
    }
    cm_RequestChrMoveToUniverse(c->workerHire.hired, e->fromId, c->workerHire.target,
                                "dummy_EINGANG");
    e->stage = 3;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    return;
  case 3:
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    p = gm_FindChar(c->workerHire.hired);
    for (i = 0; i < 12; i++) {
      if (p != 0 && c->workerHire.requests[i] > 0) {
        owner = &ai_Chars[b->owner];
        cost = (int)gm_JobCost(owner, b->type, -1, 1);
        c->workerHire.requests[i]--;
        if (ai_IsHuman(&ai_Chars[e->charId])) {
          m = gm_FindCharacterByMaster(b);
          txt_Format(text, TXT_NEV_ARBEITER_PLUS, cost, p->id, b);
          if (m != 0 && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
            he_NoticeQuickjump(ai_Chars[e->charId].netId, b->id, text, 0, 0x60c, b->id, c->workerHire.target, 0,
                               "_NACHRICHTEN_HS_00");
          else
            he_NoticeQuickjump(ai_Chars[e->charId].netId, b->id, text, 0, 0x5f2, b->id, c->workerHire.target, 0,
                               "_NACHRICHTEN_HS_00");
        }
        cm_SendMoveGoodsUnchecked(p->netId, ai_Chars[e->charId].netId,
                                  ai_TownSlot, cost);
        f = gm_PlayerRecord(&ai_Chars[e->charId]);
        if (f != 0)
          f->hirePaid += cost;
        break;
      }
    }
    for (i = 0; i < 12; i++) {
      if (c->workerHire.requests[i] > 0)
        break;
    }
    if (i < 12) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, util_Random(10) + 0x1e, 0);
      e->stage = 1;
      return;
    }
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}
/* the port's: the worker hire event 6 of bld for the character chr (a netId) asking for the row, its worker walking to
   the object target (-1: the building's main object), as the personnel book's message made it, in the events' region:
   every machine makes it alike at the arrival of the player command hire_worker */
void he_StartWorkerHire(AIBLD *bld, int chr, int row, int target, int flag, int title) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  AIMSG msg;

  memset(&msg, 0, sizeof(msg));
  msg.type = HE_ARBEITER_EINSTELLEN;
  msg.flags = 1;
  msg.to = chr;
  msg.fromId = bld->id;
  msg.time = ai_Clock;
  msg.hireRows[row] = 1;
  msg.hireRoom = target;
  msg.hireFlag = (unsigned char)flag;
  msg.hireTitle = (unsigned char)title;
  cm_SendLongMessage(&msg);
  ai_SharedEnd(region);
}
/* the port's: the store order of bld for the character chr (a netId) on the store object store, as the store window's
   message made it (lcdom.c ai_StorageWindow), in the events' region: every machine makes it alike at the arrival of
   the player command store_order. kind HE_LAGERSLOTS_BAUEN adds first slots of the first row and second of the second,
   HE_LAGER_ERWEITERN first units of capacity */
void he_StartStoreOrder(AIBLD *bld, int chr, int kind, int store, int first, int second) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  AIMSG msg;

  memset(&msg, 0, sizeof(msg));
  msg.type = kind;
  msg.to = chr;
  msg.fromId = bld->id;
  msg.flags = 1;
  msg.arg[0] = store;
  msg.arg[1] = first;
  msg.arg[2] = second;
  msg.time = ai_Clock;
  cm_SendLongMessage(&msg);
  ai_SharedEnd(region);
}
/* the port's: what follows the attempt of the character chr (a netId) to get free of the thieves' guild bld
   (crimewin.c ai_HostageEscape), in the events' region: every machine makes it alike at the arrival of the player
   command hostage_escape, which has paid its action points, drawn its outcome, cleared the guild's hostage and ended
   the ransom. freed: the character is held no more, the offices' challenges dropped as the message 0x5b takes back
   the held rounds (cm.c cm_ExHeldRounds), and walks back to where its figure stands ("L\366segeld",
   he_FindFigurePlace); the news 0x3feb / 0x3fed go to it and the guild's owner, not freed the news 0x3fec / 0x3fee */
void he_HostageEscape(AIBLD *bld, int chr, int freed) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  AICHAR *ch = gm_FindChar(chr);
  char text[0x400];
  int placeBld, placeObj;

  netsum_Trace("hostage escape: character %d of guild %d %s", chr, bld->id, freed ? "freed" : "held");
  if (ch != 0) {
    if (freed) {
      ch->heldRounds = 0;
      amt_ClearOfficesIfAll(ch, 0);
      if (AI_SCENE(ch) != 0 && he_FindFigurePlace(ch, &placeBld, &placeObj, 0) != 0)
        cm_SendChrGotoBuilding(ch->netId, placeBld, placeObj, 0, 0, "L\366segeld");
    }
    txt_Format(text, freed ? TXT_NEW_FLUCHT_EVENT_SPIELER_GELUNGEN : TXT_NEW_FLUCHT_EVENT_SPIELER_MISSLUNGEN);
    he_Notice(ch->netId, -1, text, 0, 0x5f3, 0);
    if (bld->owner != AI_NO_CHAR) {
      txt_Format(text, freed ? TXT_NEW_FLUCHT_EVENT_DIEB_GELUNGEN : TXT_NEW_FLUCHT_EVENT_DIEB_MISSLUNGEN, ch->id);
      he_Notice(ai_Chars[bld->owner].netId, -1, text, 0, 0x5f3, 0);
    }
  }
  ai_SharedEnd(region);
}
/* the port's: the ransom event 0x3d of the thieves' guild bld for the character victim (a netId), as a kidnapping's
   success makes it (he_RunKidnap), told to the guild's owner; in the events' region, for the test player's setup
   hostage that every machine applies */
void he_StartRansom(AIBLD *bld, int victim) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  AIMSG m;

  memset(&m, 0, sizeof(m));
  m.type = HE_SPIELER_ENTFUEHRT;
  m.to = ai_Chars[bld->owner].netId;
  m.fromId = bld->id;
  m.time = ai_Clock;
  m.flags = 0x12;
  m.arg[0] = victim;
  m.arg[1] = bld->id;
  cm_SendLongMessage(&m);
  ai_SharedEnd(region);
}
/* the port's: the fire 0x4f of the building bld for the burning time duration, as a cannon ball's fire starts it
   (gv.c), its owner told; in the events' region, for the test player's setup fire that every machine applies */
void he_StartFire(AIBLD *bld, int duration) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  AIMSG m;

  memset(&m, 0, sizeof(m));
  m.type = HE_EVT_BRAND;
  m.to = bld->owner == AI_NO_CHAR ? ai_TownChar()->netId : ai_Chars[bld->owner].netId;
  m.fromId = bld->id;
  m.time = ai_Clock;
  m.flags = 2;
  m.arg[0] = bld->id;
  m.arg[1] = duration;
  m.ownerNews = 1;
  cm_SendLongMessage(&m);
  ai_SharedEnd(region);
}
/* 0x554860, the run handler of the hire event 7 (HEEVENT.masterHire; its alloc handler he_AllocHire), he_RunHireWorker'
   frame with one count: stages -2 / -1 free it, stage 0 goes to 1. Stage 1, once due: the building HEEVENT.from (gone:
   freed); when the job's cost (gm_JobCost for the owner) is above the owner's goods value the owner gets the news
   0x1a41 and the event is freed; else, with hires left, a character with the building type's job jobs[job] is
   spawned at the building (cm_SendHire, its slot; stage 2), none left: freed. Stage 2 waits for the spawn:
   none ("Einwohnerlimit erreicht!", the population limit) frees the event; else the new character (person) gets the
   job, title 0 (ai_PermsDirty), and with hires left one is counted: it pays the cost (cm_SendMoveGoodsUnchecked) to
   the event's character, a player character (kind 6 / 7) gets the news 0x1bb1; it walks to the target object's
   entrance ("dummy_EINGANG"; target 0: the building's main room object, -1: its 0xfd object); with hires left
   stage 1 again 10 .. 19 minutes later, else the event is freed.
   The port's: a shared kind, run in the events' region on every machine: the spawn applies in place and its
   character is kept as masterHire.hired in the run that sent it (the slot is each machine's number), its sends in
   place, its news notices */
void he_RunHireMaster(HEEVENT *e) {
  HEEVENT *h = e;
  AIBLD *b;
  const AIBLDPROTO *bt;
  AICHAR *p, *n;
  AIOBJ *o;
  int cost, tgt;
  AICHAR *owner;
  char text[0x400];

  switch (e->stage) {
  case -2:
  case -1:
    break;
  case 0:
    e->stage = e->stage + 1;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    owner = &ai_Chars[b->owner];
    cost = (int)gm_JobCost(owner, b->type, h->masterHire.job, -1);
    bt = &ai_BldProtos[b->type];
    if (cost > gm_CharCash(&ai_Chars[b->owner])) {
      txt_Format(text, TXT_MN_PERSONALBUCH_KEIN_GELD + 1, b);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, e->fromId, text, 0, 0x5f2, b->id, h->masterHire.target, 0, 0);
      he_FreeEvent(e);
      return;
    }
    if (h->masterHire.left <= 0)
      break;
    p = (AICHAR *)cm_GetSlotValue(cm_SendHire(b, AICHAR_FOREMAN, 0, bt->jobs[h->masterHire.job]));
    h->masterHire.hired = p != 0 ? p->netId : HE_NO_HIRE;
    e->stage = e->stage + 1;
    return;
  case 2:
    p = h->masterHire.hired != HE_NO_HIRE ? gm_FindChar(h->masterHire.hired) : 0;
    if (p == 0) {
      he_Notice(ai_Chars[e->charId].netId, -1, "Einwohnerlimit erreicht!", 0, 0x5f8, 0);
      he_FreeEvent(e);
      return;
    }
    ai_PermsDirty = 1;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    bt = &ai_BldProtos[b->type];
    n = p;
    n->professionTitle = bt->jobs[h->masterHire.job];
    n->staffKind = 0;
    if (h->masterHire.left > 0) {
      owner = &ai_Chars[b->owner];
      cost = (int)gm_JobCost(owner, b->type, h->masterHire.job, -1);
      h->masterHire.left--;
      if (ai_IsHuman(&ai_Chars[e->charId])) {
        txt_Format(text, TXT_NEV_MEISTER_PLUS, cost, p->id, b);
        he_NoticeQuickjump(ai_Chars[e->charId].netId, b->id, text, 0, 0x5f2, b->id, h->masterHire.target, 0,
                           "_NACHRICHTEN_HS_03");
      }
      cm_SendMoveGoodsUnchecked(p->netId, ai_Chars[e->charId].netId, ai_TownSlot, cost);
    }
    tgt = h->masterHire.target;
    if (tgt != 0) {
      if (tgt == -1) {
        o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
        tgt = o != 0 ? o->objId : -1;
      }
    } else {
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, b->mainRoom);
      tgt = o != 0 ? o->objId : -1;
    }
    cm_RequestChrMoveToUniverse(h->masterHire.hired, e->fromId, tgt, "dummy_EINGANG");
    if (h->masterHire.left > 0) {
      gm_AddTime(&e->end, 0, util_Random(10) + 10, 0);
      e->stage = 1;
      return;
    }
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}

int gm_LevelPayout(int v, int kind);

/* 0x554cb0, he_AllocTransport (its error texts), the allocation handler of the transport event 15 (HEEVENT.transport):
   due now (the start clock) with the second clock, the start building, the cart and the goal building looked up (any
   missing: the event is freed). An escorted cart (AIOBJ.cart.flags bit 0) bound for a kind 0xa building goes to the
   nearest kind 0xa building instead (d3_PointToWorld of their objects), which replaces the old goal in the ordering
   event's ids too. The mode by gm_IsCountrySite of the two (start and goal both country sites and the same building: the error
   "Start and goal are the same!" and the event is freed), the travel sum, due an hour later; the cart's walk speed
   from its load (fill * 0.01 * 0.5 + 0.9, -0.4 for the cart 0x136, +0.3 for 0x135) times the driver building's
   skill 0x11 (gm_BuildingSkill, * 0.01 + 1), kept as speed; the cart is marked 0x40 (sent with opts bit 1) and bound
   to the event, the event's HEEVENT.from is the cart. An escorted cart gets the escort kind by its goods' value
   (gm_CartGoodsList: value / 16000 + random 0 .. 1, at most 2), and the escort is paid (gm_LevelPayout, sent with
   opts bit 1).
   The port's: a shared kind, its alloc in the events' region on every machine: its draw from the events' stream, the
   cart's mark and the escort's pay in place */
void he_AllocTransport(HEEVENT *e) {
  HEEVENT *t = e;
  AIOBJ *o;
  AIBLD *from, *to, *b, *best, *drv;
  HEEVENT *r;
  CHARACTER *ch;
  int site1, site2, k, skill, pay;
  float mind, dist, dx, dy, dz;
  D3VECTOR4 p1, p2; /* d3_PointToWorld writes past the vector */
  AIGOODSLIST goods;
  char text[0x100];

  site1 = 0;
  site2 = 0;
  t->transport.rounds = 0;
  e->end = e->start;
  t->transport.started = 0;
  e->workClock = e->start;
  from = gm_BuildQuery(1, 1, t->transport.start);
  if (from == 0)
    goto fail;
  gm_FindById(0, &o, 0, t->transport.cart);
  if (o == 0)
    goto fail;
  /* the port's: another object under the cart's id (a desynced game's) has no cart man, which the original took
     as given and crashed on (sceneObj below); never in a synced game */
  if (AI_OBJ_VIEW(o)->sceneObj == 0) {
    netsum_Trace("he: transport event %d: object %d has no cart man, the event is dropped", e->id, t->transport.cart);
    goto fail;
  }
  to = gm_BuildQuery(1, 1, t->transport.goal);
  if (to == 0)
    goto fail;
  if (ai_BldProtos[to->type].kind == gt_MARKTPLATZ && o != 0 && (o->cart.flags & 1) != 0) {
    best = to;
    mind = 1e8f;
    d3_PointToWorld(AI_BLD_VIEW(from)->object, &AI_BLD_VIEW(from)->object->pos, &p1.v);
    for (b = gm_BuildQuery(1, 5, gt_MARKTPLATZ); b != 0; b = gm_BuildNext()) {
      d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &p2.v);
      dx = p2.x - p1.x;
      dy = p2.y - p1.y;
      dz = p2.z - p1.z;
      dist = (float)sqrt(dz * dz + dy * dy + dx * dx);
      if (dist < mind) {
        mind = dist;
        best = b;
      }
    }
    if (best != to) {
      if (t->transport.order != 0 && t->transport.order != -1) {
        r = he_FindEvent(1, 1, t->transport.order);
        if (r != 0) {
          for (k = 0; k < 3; k++) {
            if (r->trade.buyBuilding[k] == to->id)
              r->trade.buyBuilding[k] = best->id;
            if (r->trade.sellBuilding[k] == to->id)
              r->trade.sellBuilding[k] = best->id;
          }
          if (r->trade.building == to->id)
            r->trade.building = best->id;
        }
      }
      t->transport.goal = best->id;
      to = best;
    }
  }
  if (gm_IsCountrySite(from) != 0)
    site1 = 1;
  if (gm_IsCountrySite(to) != 0)
    site2 = 1;
  if (site1 != 0 && site2 == 0)
    t->transport.mode = 2;
  else if (site1 == 0 && site2 != 0)
    t->transport.mode = 1;
  else if (site1 == 0 && site2 == 0)
    t->transport.mode = 3;
  else {
    t->transport.mode = 4;
    if (from == to) {
      err_Message("he_AllocTransport(): Start and goal are the same!");
      he_FreeEvent(e);
      return;
    }
  }
  t->transport.travel = to->travelWeight + from->travelWeight;
  t->transport.at = from->id;
  t->transport.started = 0;
  gm_AddTime(&e->end, 0, 0, 1);
  if (o != 0) {
    drv = gm_FindBuildingById(o->cart.buildingId);
    ch = AI_OBJ_VIEW(o)->sceneObj;
    ch->walkSpeed = o->fill * 0.01f * 0.5 + 0.9;
    if (o->proto == ob_KARREN_GROSS)
      ch->walkSpeed = ch->walkSpeed - 0.4;
    else if (o->proto == ob_KARREN_MITTEL)
      ch->walkSpeed = ch->walkSpeed + 0.3;
    if (drv != 0) {
      skill = gm_BuildingSkill(drv, 0x11, 1);
      ch->walkSpeed = (skill * 0.01 + 1.0) * ch->walkSpeed;
      t->transport.speed = ch->walkSpeed;
    }
    o->flags |= 0x40;
    cm_SendSetField(o->objId, AI_FIELD(AIOBJ, flags), 1, 0x40, 0);
    o->cart.job = he_EventRef(e);
    e->fromId = o->objId;
    if ((o->cart.flags & 1) != 0) {
      gm_CartGoodsList(o, &goods);
      if (goods.value > 0) {
        t->transport.escorts = goods.value / 16000 + util_Random(2);
      } else
        t->transport.escorts = 0;
      t->transport.escorts = t->transport.escorts > 2 ? 2 : t->transport.escorts;
      if (t->transport.escorts != 0) {
        sprintf(text, "he_AllocTransport(): master choose eskorte type %i",
                t->transport.escorts);
        o->cart.escort = (char)t->transport.escorts;
        pay = gm_LevelPayout(goods.value, o->cart.escort);
        cm_SendMoveGoodsUnchecked(-1, ai_Chars[e->charId].netId, ai_TownSlot, pay);
      } else
        o->cart.escort = 0;
    }
    he_View(e)->exSlot = -1;
    t->transport.route = -1;
    return;
  }
fail:
  he_FreeEvent(e);
}
typedef struct
    HETRANSPORTERS { /* the transporter dummies he_RandomTransporter collects (0x84 bytes) */
  struct D3OBJECT *obj[0x20]; /* 0x00 */
  int n;                      /* 0x80, the count */
} HETRANSPORTERS;

/* 0x5551c0, an object callback of 0x438d40: objects whose name contains "dummy_TRANSPORTER" are collected into the
   context (an HETRANSPORTERS); returns 1 while there is room */

char he_CollectTransporter(D3OBJECT *o, void *ctx) {
  HETRANSPORTERS *l = ctx;

  if (strstr(o->name, "dummy_TRANSPORTER") != 0) {
    l->obj[l->n] = o;
    l->n = l->n + 1;
  }
  return l->n < 0x20;
}
/* 0x555210, collects the transporter dummies of the object obj (d3_ForEachObject (scene 0x5fb5b0, obj, 0x100,
   0x5551c0, list); the object's sibling list is cleared during the walk unless its state bit 1 is set) and
   returns a random one of them, 0 when the list is empty */

static void he_CollectTransporters(D3OBJECT *o, HETRANSPORTERS *list) {
  D3OBJECT *save;

  memset(list, 0, sizeof(*list));
  list->n = 0;
  if (o != 0 && (o->state & 1) == 0) {
    save = o->next;
    o->next = 0;
    d3_ForEachObject(d3_DefaultScene, o, 0x100, he_CollectTransporter, list);
    o->next = save;
  } else {
    d3_ForEachObject(d3_DefaultScene, o, 0x100, he_CollectTransporter, list);
  }
}

struct D3OBJECT *he_RandomTransporter(struct D3OBJECT *obj) {
  HETRANSPORTERS list;

  he_CollectTransporters(obj, &list);
  if (list.n == 0)
    return 0;
  return list.obj[util_Random(list.n)];
}

/* the port's: he_RandomTransporter for a message handler, which every machine runs: the pick sets the goal cell of
   a shared walk, so it draws from the simulation's generator (simrng.h), not the machine's own rand() */
struct D3OBJECT *he_SharedTransporter(struct D3OBJECT *obj) {
  HETRANSPORTERS list;

  he_CollectTransporters(obj, &list);
  if (list.n == 0)
    return 0;
  return list.obj[simrng_Random((unsigned short)list.n)];
}

/* the port's: a transport's cart route sent in place (a shared kind's run), its slot's answer final at once and kept
   as HEEVENT.transport.route: HE_ROUTE_REFUSED, else -1. The original kept the slot, which is each machine's number */
#define HE_ROUTE_REFUSED -2
static int he_SendTransportRoute(int from, int to, int cart) {
  return cm_GetSlotState(cm_SendCartRoute(from, to, cart)) == CM_SLOT_REFUSED ? HE_ROUTE_REFUSED : -1;
}

/* the port's: whether a transport's arrival news shows, as the original's active copy read its own display: not
   while this machine's transport window shows the goal (or for a type 10 goal, one of its market stalls in the
   panel). Read where the news' player plays (he_NoticeQuickjumpShown) */
static int he_ArrivalShown(AIBLD *to) {
  return sv_Frames[sv_FrameDepth].cb != ai_TransportWindow ||
         (ai_PlayerBuilding != to && (gm_IsMarketplace(to) == 0 || sv_PanelShown == 0 ||
                          ((sv_PanelShown->proto < 0x92 || sv_PanelShown->proto > 0x97) &&
                           sv_PanelShown->proto != ob_MARKTSTAND_OKKULT)));
}
/* 0x5552c0, sets the cart's walk speed (its CHARACTER.walkSpeed) from the transport's speed: * 0.7 in heavy snow,
   else * 0.8 in heavy rain; a cart slowed by its breakdown (transportWeatherStage 2) * 0.8 once more.
   The port's: the weather by sv_SnowLevel / sv_RainLevel, not the emitters' particle counts (sv.c) */

void he_SetCartSpeed(HEEVENT *ev, AIOBJ *cart) {
  HEEVENT *t = ev;
  CHARACTER *ch = AI_OBJ_VIEW(cart)->sceneObj;

  if (sv_SnowLevel() > HE_HEAVY_SNOW)
    ch->walkSpeed = (float)(t->transport.speed * 0.7);
  else if (sv_RainLevel() > HE_HEAVY_RAIN)
    ch->walkSpeed = (float)(t->transport.speed * 0.8);
  else
    ch->walkSpeed = t->transport.speed;
  if (t->transport.weatherStage == 2)
    ch->walkSpeed = (float)(ch->walkSpeed * 0.8);
}

/* The port's: the minute step gives every transport's cart its speed (he_SetCartSpeed), on every machine. The
   original's legs set it each round on the transport's active copy only, where the other machines kept the alloc's
   speed: a cart in the rain walked slower on one machine than on the others */
void he_UpdateCartSpeeds(void) {
  HEEVENT *e;
  AIOBJ *tr;

  for (e = he_FindEvent(1, 0, HE_TRANSPORT); e != 0; e = he_NextEvent()) {
    tr = gm_FindObjectInst(e->transport.cart);
    if (tr != 0 && AI_OBJ_VIEW(tr)->sceneObj != 0)
      he_SetCartSpeed(e, tr);
  }
}

/* the cart's body within eps of the transport's position at its last round */
static int he_CartAtLastPos(const CHARACTER *ch, const HEEVENT *t, float eps) {
  D3VECTOR last;

  last.x = t->transport.lastPos[0];
  last.y = t->transport.lastPos[1];
  last.z = t->transport.lastPos[2];
  return d3_VecEqual(ch_Pos(ch), &last, eps);
}

/* 0x555350, the leg of the transport event 15 (HEEVENT.transport) of mode 2 (only the start a home), called by its run
   handler 0x556600 each round: the cart (gm_FindObjectInst; none: nothing) gets its speed (he_SetCartSpeed). The
   first round stops it and sends it to the goal ("Trans") with the route from the 0x44 building to the start
   (cm_SendCartRoute). Later rounds, once the cart's character is idle in the main scene and has not moved since
   the last round (d3_VecEqual within 100.0) or after more than 6 rounds: a goal that is not of the type 10 gets the
   route on to the 0x45 building and the cart's state 0 (cm_SendCartState), the cart's bit 0x40 is cleared
   (cm_SendSetField), the arrival news 0x1c43 (goal of the type 10), 0x1c41 (with 0x1c39, the start, the goal's
   owner and the goal; goals of other kinds than 0x1d / 0x1f) or 0x1c44 goes to a player owner (kind 6 / 7) unless
   the transport window shows the goal (or a market stall 0x92 .. 0x97 / 0x2db of a type 10 goal), the cart is
   escorted (cart.flags bit 0) or the transport is quiet, with the quick jump to the goal's main object; the event is
   posted again (cm_SendExSetHE 3). The current scene is selected again at the end.
   The port's: the cart's speed comes from the minute step (he_UpdateCartSpeeds); run in the events' region on every
   machine: its sends and post in place, its news a notice, which the window it reads leaves out only where the
   news' player plays (he_ArrivalShown) */
void he_TransportFromHome(HEEVENT *e) {
  HEEVENT *t = e;
  AIBLD *guards, *from, *to;
  const AIBLDPROTO *bt;
  AIOBJ *tr, *o;
  CHARACTER *ch;
  int sc;
  char text[0x400];

  guards = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
  gm_BuildQuery(1, 0, gb_TRANSPORT_UMLAND);
  from = gm_BuildQuery(1, 1, t->transport.start);
  bt = &ai_BldProtos[from->type];
  to = gm_BuildQuery(1, 1, t->transport.goal);
  sc = d3_CurrentScene;
  tr = gm_FindObjectInst(t->transport.cart);
  if (tr == 0)
    return;
  if (t->transport.started == 0) {
    cm_SendChrStop(tr->objId);
    cm_SendChrGotoBuilding(tr->objId, to->id, -1, 0, 1, "Trans");
    t->transport.route = he_SendTransportRoute(guards->id, from->id, tr->objId);
    t->transport.started = 1;
  } else {
    ch = AI_OBJ_VIEW(tr)->sceneObj;
    if (ch != 0 && CH_ACTIONS(ch) == 0 &&
        ((ch_Scene(ch) == &d3_Scenes_afa5[0] &&
          he_CartAtLastPos(ch, t, 100.0f) != 0) ||
         t->transport.rounds > 6)) {
      if (gm_IsMarketplace(to) == 0) {
        t->transport.route = he_SendTransportRoute(to->id, guards->id, tr->objId);
        cm_SendCartState(tr->objId, 0);
      }
      cm_SendSetField(tr->objId, AI_FIELD(AIOBJ, flags), 1, 0, 0x40);
      if (gm_IsMarketplace(to) != 0)
        txt_Format(text, TXT_NEV_TRANSPORT_STADTLOCATION);
      else {
        if (bt->kind != gt_FRIEDHOF && bt->kind != gt_ZIGEUNERLAGER)
          txt_Format(text, TXT_NEV_TRANSPORT_UMLAND_ZU_HAUSE, 1,
                     TXT_NEV_TRANSPORT_ISTSIND, from, to->owner, to);
        else if (gm_IsMarketplace(to) != 0)
          txt_Format(text, TXT_NEV_TRANSPORT_STADTLOCATION);
        else
          txt_Format(text, TXT_NEV_TRANSPORT_ANKUNFT, to);
      }
      if (ai_IsHuman(&ai_Chars[e->charId]) && (tr->cart.flags & 1) == 0 && t->transport.quiet == 0) {
        o = gm_BuildingMainObject(to);
        he_NoticeQuickjumpShown(he_ArrivalShown(to), ai_Chars[e->charId].netId, tr->objId, text, 0, 0x608, to->id,
                                o != 0 ? o->objId : -1, 0, 0);
      }
      cm_SendExSetHE(3, e);
    }
  }
  d3if_SelectScene(sc, 1);
}

/* 0x555690, the leg of the transport event 15 (HEEVENT.transport) of mode 1 (only the goal a home), called by its run
   handler 0x556600 each round: the cart (gm_FindObjectInst; none: nothing) gets its speed (he_SetCartSpeed). The
   first round stops it, puts it on the road (cm_SendCartState 1) unless the start is of the type 10, sends it to the
   goal ("Trans") and, again unless the start is of the type 10, gives it the route from the 0x44 building to the
   start (cm_SendCartRoute). Later rounds, once the cart is at the goal's door (sv_IsCartAtDoor), give it the route
   on from the goal to the 0x44 building and write the arrival news: 0x1c3b (with 0x1c39 and the goal's town slot)
   for a kind 0x47 goal, 0x1c3d (the start's town slot, the goal's owner and the goal) for a kind 0x47 start, else
   0x1c3f (the goal's owner and the goal) or, for goals of the kinds 0x1d / 0x1f, 0x1c43 (type 10) / 0x1c44 with
   the icon 0x608; the goal types 0x1e / 0x1f / 0x20 add the quick jump "_NACHRICHTEN_HS_58" / "_57" / "_56". The
   news goes to the event's character unless the transport window shows the goal, the cart is escorted (cart.flags
   bit 0) or the transport is quiet; the event is posted again (cm_SendExSetHE 3) and the scene selected again.
   The port's: the cart's speed comes from the minute step (he_UpdateCartSpeeds); run in the events' region on every
   machine: its sends and post in place, its news a notice, which the window it reads leaves out only where the
   news' player plays */
void he_TransportToHome(HEEVENT *e) {
  HEEVENT *t = e;
  AIBLD *guards, *from, *to;
  const AIBLDPROTO *bt;
  AIOBJ *tr;
  int sc, icon, shown;
  char quick[0x104];
  char text[0x400];

  guards = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
  gm_BuildQuery(1, 0, gb_TRANSPORT_UMLAND);
  from = gm_BuildQuery(1, 1, t->transport.start);
  to = gm_BuildQuery(1, 1, t->transport.goal);
  sc = d3_CurrentScene;
  tr = gm_FindObjectInst(t->transport.cart);
  if (tr == 0)
    return;
  if (t->transport.started == 0) {
    cm_SendChrStop(tr->objId);
    if (gm_IsMarketplace(from) == 0)
      cm_SendCartState(tr->objId, 1);
    cm_SendChrGotoBuilding(tr->objId, to->id, -1, 0, 0, "Trans");
    if (gm_IsMarketplace(from) == 0)
      t->transport.route = he_SendTransportRoute(guards->id, from->id, tr->objId);
    t->transport.started = 1;
  } else if (sv_IsCartAtDoor(tr, to) != 0) {
    shown = sv_Frames[sv_FrameDepth].cb != ai_TransportWindow || ai_FallbackBuilding != to;
    t->transport.route = he_SendTransportRoute(to->id, guards->id, tr->objId);
    if (to->type == gb_KONTOR) {
      txt_Format(text, TXT_NEV_TRANSPORT_FERNHANDEL_FREMDE_STADT, 1,
                 TXT_NEV_TRANSPORT_ISTSIND,
                 ai_Towns[to->townSlot].name);
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0)
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, 0x609, to->id, -1, 0,
                                "_NACHRICHTEN_HS_59");
    } else if (from->type == gb_KONTOR) {
      txt_Format(text, TXT_NEV_TRANSPORT_FERNHANDEL_ZU_HAUSE, 1,
                 TXT_NEV_TRANSPORT_ISTSIND,
                 ai_Towns[from->townSlot].name, to->owner, to);
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0)
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, 0x609, to->id, -1, 0,
                                "_NACHRICHTEN_HS_60");
    } else {
      bt = &ai_BldProtos[to->type];
      icon = 0x609;
      if (to->type == gb_WALDSTUECK)
        strcpy(quick, "_NACHRICHTEN_HS_58");
      else if (to->type == gb_STEINBRUCH)
        strcpy(quick, "_NACHRICHTEN_HS_57");
      else if (to->type == gb_MINE)
        strcpy(quick, "_NACHRICHTEN_HS_56");
      else
        quick[0] = 0;
      if (bt->kind != gt_FRIEDHOF && bt->kind != gt_ZIGEUNERLAGER)
        txt_Format(text, TXT_NEV_TRANSPORT_UMLAND_AUSSENLOCATION, 1,
                   TXT_NEV_TRANSPORT_ISTSIND, to->owner, to);
      else {
        icon = 0x608;
        if (gm_IsMarketplace(to) != 0)
          txt_Format(text, TXT_NEV_TRANSPORT_STADTLOCATION);
        else
          txt_Format(text, TXT_NEV_TRANSPORT_ANKUNFT, to);
      }
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0) {
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, icon, to->id, -1, 0,
                                quick[0] != 0 ? quick : 0);
      }
    }
    cm_SendExSetHE(3, e);
  }
  d3if_SelectScene(sc, 1);
}

/* 0x555b60, "he_TransportStadtStadt" (its debug text), the leg of the transport event 15 (HEEVENT.transport) of mode 3
   (neither building a home), called by its run handler 0x556600 each round. The cart travels in two stages by
   HEEVENT.transport.at. At the start (at == the start's id, not started): in scene 0 the goal's transporter dummy
   (he_RandomTransporter, else its object) gives the point the cart walks to, the cart is looked up in the 0x44
   building's objects (a start of the type 10) or the start's (else gm_FindObjectInst), gets its speed, its place on
   the ground cell of that point (lastPos) and, unless the start is of the type 10, its state 1 and the route from
   the 0x44 building to the start; then it walks to the cell, the scene is selected again and `at` becomes the 0x44
   building. At the 0x44 building: the cart (its objects, else gm_Query 2) records the target of its walk action
   while it walks; idle and not moved (d3_VecEqual within 300.0) or after more than 6 rounds, it has arrived: the
   bit 0x40 is cleared, a goal not of the type 10 gets the cart's state 0 and the route on to the 0x44 building,
   the news 0x1c43 (type 10) / 0x1c44 goes to the event's character unless the transport window shows the goal (or
   a market stall 0x92 .. 0x97 / 0x2db of a type 10 goal), the cart is escorted or the transport is quiet, `at`
   becomes the goal and the event is posted again (cm_SendExSetHE 3); arrived after 6 rounds while still far from
   its last place gives the debug text "character-action not attached but target should be reached".
   The port's: the cart's speed comes from the minute step (he_UpdateCartSpeeds); run in the events' region on every
   machine: the dummy's pick (rand(), he_RandomTransporter) from the events' stream, its sends and post in place, its
   news a notice, which the window it reads leaves out only where the news' player plays (he_ArrivalShown) */
void he_TransportStadtStadt(HEEVENT *ev) {
  /* clang-format off */
    HEEVENT *t = ev;
    AIBLD *guards, *from, *to;
    AIOBJ *tr;
    D3OBJECT *o;
    CHARACTER *ch;
    D3SM *hmap;
    D3OBJECT *bo;
    CHACTION *walk;
    int sc;
    char text[0x400];
    char err[0x400];

    guards = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
    gm_BuildQuery(1, 0, gb_TRANSPORT_UMLAND);
    from = gm_BuildQuery(1, 1, t->transport.start);
    to = gm_BuildQuery(1, 1, t->transport.goal);
    if (t->transport.at == from->id && t->transport.started == 0) {
        D3VECTOR4 back, pos;

        sc = d3_CurrentScene;
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        o = he_RandomTransporter(AI_BLD_VIEW(to)->object);
        if (o != 0)
            d3_PointToWorld(o, &o->pos, &pos.v);
        else
            d3_PointToWorld(AI_BLD_VIEW(to)->object, &AI_BLD_VIEW(to)->object->pos, &pos.v);
        if (gm_IsMarketplace(from) != 0)
            tr = gm_Query(AI_BLD_OBJECTS(guards), 1, 1, t->transport.cart);
        else
            tr = gm_Query(AI_BLD_OBJECTS(from), 1, 1, t->transport.cart);
        if (tr == 0)
            tr = gm_FindObjectInst(t->transport.cart);
        if (tr != 0) {
            int px, pz;
            float py;

            ch = AI_OBJ_VIEW(tr)->sceneObj;
            hmap = ch_GetHMap(ch);
            t->transport.started = 1;
            d3_GetHeightAt(hmap, &pos.v, &px, &pz, &py);
            t->transport.lastPos[0] = pos.x;
            t->transport.lastPos[1] = pos.y;
            t->transport.lastPos[2] = pos.z;
            if (gm_IsMarketplace(from) == 0) {
                if (AI_BLD_VIEW(from)->object != 0) {
                    o = he_RandomTransporter(AI_BLD_VIEW(from)->object);
                    if (o != 0)
                        d3_PointToWorld(o, &o->pos, &back.v);
                    else {
                        bo = AI_BLD_VIEW(to)->object;
                        back.x = bo->pos.x;
                        back.y = bo->pos.y;
                        back.z = bo->pos.z;
                    }
                }
                cm_SendCartState(tr->objId, 1);
            }
            cm_SendChrWalkTo(tr->objId, px, pz, 0);
            if (gm_IsMarketplace(from) == 0)
                t->transport.route = he_SendTransportRoute(guards->id, t->transport.start, t->transport.cart);
        } else
            gm_Query(0, 2, 7, 1, t->transport.cart);
        d3if_SelectScene(sc, 1);
        t->transport.at = guards->id;
        return;
    }
    if (t->transport.at != guards->id)
        return;
    tr = gm_Query(AI_BLD_OBJECTS(guards), 1, 1, t->transport.cart);
    if (tr == 0)
        tr = gm_Query(0, 2, 7, 1, t->transport.cart);
    if (tr != 0) {
        ch = AI_OBJ_VIEW(tr)->sceneObj;
        walk = CH_ACTIONS(ch);
        if (walk != 0 && walk->type == 0x2d) {
            t->transport.lastPos[0] = walk->walk.tpos.x;
            t->transport.lastPos[1] = walk->walk.tpos.y;
            t->transport.lastPos[2] = walk->walk.tpos.z;
        }
        if (CH_ACTIONS(ch) == 0 && (he_CartAtLastPos(ch, t, 300.0f) != 0 || t->transport.rounds > 6)) {
            cm_SendSetField(tr->objId, AI_FIELD(AIOBJ, flags), 1, 0, 0x40);
            if (gm_IsMarketplace(to) == 0) {
                cm_SendCartState(tr->objId, 0);
                t->transport.route = he_SendTransportRoute(to->id, guards->id, t->transport.cart);
            }
            if (gm_IsMarketplace(to) != 0)
                txt_Format(text, TXT_NEV_TRANSPORT_STADTLOCATION);
            else
                txt_Format(text, TXT_NEV_TRANSPORT_ANKUNFT, to);
            if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0) {
                AIOBJ *mo = gm_BuildingMainObject(to);

                he_NoticeQuickjumpShown(he_ArrivalShown(to), ai_Chars[ev->charId].netId, tr->objId, text, 0, 0x608,
                                        to->id, mo != 0 ? mo->objId : -1, 0, 0);
            }
            t->transport.at = t->transport.goal;
            cm_SendExSetHE(3, ev);
            if (CH_ACTIONS(ch) == 0 && t->transport.rounds > 6 && he_CartAtLastPos(ch, t, 100.0f) == 0)
                sprintf(err, "he_TransportStadtStadt(): character-action not attached but target should be reached : %s",
                        txt_Ptrs[TXT_GEB_KEIN_GEBAEUDE_NAME + to->type * 14]);
        }
    } else {
        __debugbreak();                                     /* the original traps here and repeats the query */
        gm_Query(0, 2, 7, 1, t->transport.cart);
    }
  /* clang-format on */
}

/* 0x556080, the leg of the transport event 15 (HEEVENT.transport) of mode 4 (both buildings homes), called by its run
   handler 0x556600 each round: the cart (gm_FindObjectInst; none: nothing) gets its speed (he_SetCartSpeed). The
   first round stops it, sends it to the goal ("Trans") and gives it the route from the 0x44 building to the start
   (cm_SendCartRoute). Later rounds, once the cart is at the goal's door (sv_IsCartAtDoor): the route on from the
   goal to the 0x44 building, the cart moves into the goal's scene universe at "dummy_TRANSPORTER_ENTRY", which is
   selected; with a transporter dummy and a height map there it walks to the ground cell of `pos` (the original
   never sets pos: no d3_PointToWorld here, unlike the other legs); its bit 0x40 is cleared and the arrival news
   goes out as in he_TransportToHome (0x1c3b / 0x1c3d / 0x1c3f / 0x1c43 / 0x1c44 with the quick jumps
   "_NACHRICHTEN_HS_56" .. "_60"), the event is posted again (cm_SendExSetHE 3). Not at the door after more than
   16 rounds with the cart's character idle: it is sent to the goal again and the rounds start over. The scene
   selected at the start is selected again at the end.
   The port's: the cart's speed comes from the minute step (he_UpdateCartSpeeds); run in the events' region on every
   machine: its sends and post in place, its news a notice, which the window it reads leaves out only where the
   news' player plays. The cart does not walk on inside the goal: the original walked it to an unset point (0x5561dc
   reads pos, which nothing set), found in the goal's scene, which is loaded only where it was shown, and the cart's
   place is every machine's */
void he_TransportHomeHome(HEEVENT *e) {
  HEEVENT *t = e;
  AIBLD *guards, *from, *to;
  const AIBLDPROTO *bt;
  AIOBJ *tr;
  CHARACTER *ch;
  int sc, u, shown;
  char quick[0x104];
  char text[0x400];

  guards = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
  gm_BuildQuery(1, 0, gb_TRANSPORT_UMLAND);
  from = gm_BuildQuery(1, 1, t->transport.start);
  to = gm_BuildQuery(1, 1, t->transport.goal);
  sc = d3_CurrentScene;
  tr = gm_FindObjectInst(t->transport.cart);
  if (tr == 0)
    return;
  if (t->transport.started == 0) {
    cm_SendChrStop(tr->objId);
    cm_SendChrGotoBuilding(tr->objId, to->id, -1, 0, 1, "Trans");
    t->transport.route = he_SendTransportRoute(guards->id, from->id, tr->objId);
    t->transport.started = 1;
  } else if (sv_IsCartAtDoor(tr, to) != 0) {
    shown = sv_Frames[sv_FrameDepth].cb != ai_TransportWindow || ai_FallbackBuilding != to;
    t->transport.route = he_SendTransportRoute(to->id, guards->id, tr->objId);
    cm_RequestChrMoveToUniverse(tr->objId, to->id, -1,
                                "dummy_TRANSPORTER_ENTRY");
    u = init_BuildingSceneUniverse(to);
    d3if_SelectScene(u, 1);
    cm_SendSetField(tr->objId, AI_FIELD(AIOBJ, flags), 1, 0, 0x40);
    if (to->type == gb_KONTOR) {
      txt_Format(text, TXT_NEV_TRANSPORT_FERNHANDEL_FREMDE_STADT, 1,
                 TXT_NEV_TRANSPORT_ISTSIND,
                 ai_Towns[to->townSlot].name);
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0)
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, 0x609, to->id, -1, 0,
                                "_NACHRICHTEN_HS_59");
    } else if (from->type == gb_KONTOR) {
      txt_Format(text, TXT_NEV_TRANSPORT_FERNHANDEL_ZU_HAUSE, 1,
                 TXT_NEV_TRANSPORT_ISTSIND,
                 ai_Towns[from->townSlot].name, to->owner, to);
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0)
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, 0x609, to->id, -1, 0,
                                "_NACHRICHTEN_HS_60");
    } else {
      bt = &ai_BldProtos[to->type];
      if (to->type == gb_WALDSTUECK)
        strcpy(quick, "_NACHRICHTEN_HS_58");
      else if (to->type == gb_STEINBRUCH)
        strcpy(quick, "_NACHRICHTEN_HS_57");
      else if (to->type == gb_MINE)
        strcpy(quick, "_NACHRICHTEN_HS_56");
      else
        quick[0] = 0;
      if (bt->kind != gt_FRIEDHOF && bt->kind != gt_ZIGEUNERLAGER)
        txt_Format(text, TXT_NEV_TRANSPORT_UMLAND_AUSSENLOCATION, 1,
                   TXT_NEV_TRANSPORT_ISTSIND, to->owner, to);
      else if (gm_IsMarketplace(to) != 0)
        txt_Format(text, TXT_NEV_TRANSPORT_STADTLOCATION);
      else
        txt_Format(text, TXT_NEV_TRANSPORT_ANKUNFT, to);
      if ((tr->cart.flags & 1) == 0 && t->transport.quiet == 0) {
        he_NoticeQuickjumpShown(shown, ai_Chars[e->charId].netId, tr->objId, text, 0, 0x609, to->id, -1, 0,
                                quick[0] != 0 ? quick : 0);
      }
    }
    cm_SendExSetHE(3, e);
  } else if (t->transport.started != 0 && t->transport.rounds > 0x10) {
    ch = AI_OBJ_VIEW(tr)->sceneObj;
    if (ch != 0 && CH_ACTIONS(ch) == 0) {
      cm_SendChrGotoBuilding(tr->objId, to->id, -1, 0, 1, "Trans");
      t->transport.rounds = 0;
    }
  }
  d3if_SelectScene(sc, 1);
}
/* 0x556600, "he_RunTransport" (its debug text), the run handler of the transport event 15 (HEEVENT.transport;
   registered with he_AllocTransport). A posted record (opts 2) waits for its cm slot. Without the 0x44 / 0x45
   buildings, the start or the goal the stage becomes -1; without the cart the event is freed. By HEEVENT.stage:
   -2: the event goes to the player's character (he_SetEventChar) and on to the stage 1 (the cart at the 0x44
       building or the start) or -1 (at the goal).
   -1: the end: the cart (gm_Query 2) is damaged (-2, three times in four) and the event's window closed (a posted
       record), its bit 0x40 and its job cleared, the event freed.
    0: due one second later, posted with the next stage.
    1: once due and the cart's route sent (a failed route: stage -1), the leg of the mode (he_TransportFromHome /
       ToHome / StadtStadt / HomeHome) runs, the rounds count up and the next round is due in 5 minutes. In the 5th
       round a random 0 .. 29 above the cart's fill rattles it (news 0x1c46 with the good, cm_SendFreeObject) and ends
       the transport; from then on, once, the weather (snow -15, rain -10) and the skill of the cart's building
       (+100) give the chance that the cart arrives undamaged: else it is damaged (-10, the news 0x1c45 to a player
       owner of an unescorted cart) and slowed (weatherStage 2), else weatherStage 1.
    2: once the route is sent: the sys message 4 for the goal one second later, the cart noise "Karrenrumpeln_r"
       when the player looks at the goal, posted with the stage 3.
    3: a quiet transport goes on to the stage 4, else to -1.
    4: the cart unloads at its point for the town slot of a kind 0x47 goal (else the own player), stage 5.
    5: at the building of the cart's route point that takes the load (ai_IsBuildingOpen) the cart hands it over
       (rt_LoadAtPoint) and the transport ends (-1); no such point: -1; else it waits 15 minutes.
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   and posts in place, its news notices. A route's answer is read in the run that sent it (he_SendTransportRoute). A
   leg's arrival post keeps the record due at the next minute, where the original's post took back the round's count
   and due time; the weather's stage is set in place, not by a post of the stage 1, which took back the arrival */
void he_RunTransport(HEEVENT *e) {
  HEEVENT *t = e;
  AIBLD *guards, *market, *from, *to, *b;
  AIOBJ *tr, *c;
  RTSTOP *p;
  int mode;
  char pl;
  float chance;
  char text[0x400];

  guards = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
  market = gm_BuildQuery(1, 0, gb_TRANSPORT_UMLAND);
  from = gm_BuildQuery(1, 1, t->transport.start);
  to = gm_BuildQuery(1, 1, t->transport.goal);
  if (guards == 0 || from == 0 || to == 0 || market == 0)
    e->stage = -1;
  tr = gm_FindObjectInst(t->transport.cart);
  if (tr == 0) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    gm_AddTime(&e->end, 0, 0, 1);
    cm_SendExSetHE(e->stage + 1, e);
    return;
  case 1: {
    AIOBJ *o;

    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    if (t->transport.route == HE_ROUTE_REFUSED) {
      cm_SendExSetHE(-1, e);
      break;
    }
    t->transport.route = -1;
    mode = t->transport.mode;
    if (mode == 2)
      he_TransportFromHome(e);
    else if (mode == 1)
      he_TransportToHome(e);
    else if (mode == 3)
      he_TransportStadtStadt(e);
    else if (mode == 4)
      he_TransportHomeHome(e);
    else
      err_Message("he_RunTransport: invalid type!");
    t->transport.rounds++;
    e->workClock = ai_Clock;
    e->end = ai_Clock;
    if (e->stage == 1)
      gm_AddTime(&e->end, 0, 5, 0);
    if (t->transport.rounds == 5) {
      gm_FindById(0, &o, 0, t->transport.cart);
      if (util_Random(0x1e) > o->fill) {
        txt_Format(text, TXT_NEV_TRANSPORT_ZERSTOERT, o->proto * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
        he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, 0);
        cm_SendFreeObject(o->objId);
        cm_SendExSetHE(-1, e);
        return;
      }
    }
    if (t->transport.weatherStage != 0 || t->transport.rounds < 5)
      return;
    chance = 0;
    gm_FindById(0, &o, 0, t->transport.cart);
    b = gm_FindBuildingById(o->cart.buildingId);
    if (b != 0)
      chance = gm_BuildingSkill(b, 2, 1) + 100.0f;
    if (sv_SnowLevel() > HE_HEAVY_SNOW)
      chance -= 15.0f;
    else if (sv_RainLevel() > HE_HEAVY_RAIN)
      chance -= 10.0f;
    t->transport.weatherStage = 1;
    if (util_Random(0x69) > o->fill * (float)(chance * 0.01)) {
      if (ai_IsHuman(&ai_Chars[e->charId]) &&
          (o->cart.flags & 1) == 0) {
        txt_Format(text, TXT_NEV_TRANSPORT_PANNE);
        he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x608, 0);
      }
      gm_ChangeObjektZustand(o->objId, -10);
      t->transport.weatherStage = 2;
    }
    return;
  }
  case 2:
    /* the original's test of the option 2 here never returned (`!` bound before `&`): none */
    b = gm_BuildQuery(1, 1, t->transport.goal);
    cm_ShowBuildingScene(b->id, -1);
    if (ai_PlayerBuilding == b || ai_FallbackBuilding == b)
      sb_PlaySample(snd_TransportBank, "Karrenrumpeln_r", 1, 0x3f, 0x7f, 0, 0);
    cm_SendExSetHE(3, e);
    return;
  case 3:
    if (t->transport.quiet != 0)
      cm_SendExSetHE(4, e);
    else
      cm_SendExSetHE(-1, e);
    return;
  case 4:
    pl = ai_TownSlot;
    b = gm_BuildQuery(1, 1, t->transport.goal);
    if (b->type == gb_KONTOR)
      pl = (char)b->townSlot;
    rt_UnloadAtPoint(tr, pl);
    cm_SendExSetHE(5, e);
    return;
  case 5:
    p = rt_Stop(tr, tr->cart.routePoint);
    if (p == 0 || (b = gm_FindBuildingById(p->building)) == 0) {
      cm_SendExSetHE(-1, e);
      return;
    }
    if (ai_IsBuildingOpen(b, 0, 0) != 0) {
      pl = ai_TownSlot;
      if (b->type == gb_KONTOR)
        pl = (char)b->townSlot;
      rt_LoadAtPoint(tr, pl);
      cm_SendExSetHE(-1, e);
      return;
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0xf, 0);
    return;
  case -2:
    he_SetEventChar(e, ai_TownChar()->id);
    if (t->transport.at == guards->id)
      cm_SendExSetHE(1, e);
    else if (t->transport.at == to->id)
      cm_SendExSetHE(-1, e);
    else if (t->transport.at == from->id)
      cm_SendExSetHE(1, e);
    return;
  case -1:
    c = gm_Query(0, 2, 7, 1, t->transport.cart);
    if (c != 0) {
      if (util_Random(100) > 75)
        gm_ChangeObjektZustand(c->objId, -2);
    }
    if (c != 0) {
      c->cart.job = 0;
      c->flags &= ~0x40;
    }
    he_FreeEvent(e);
    return;
  }
}

/* 0x556dc0, the allocation handler of the event 16 (HEEVENT.cartRepair; run by 0x556ed0): the work ends `per` minutes
   per point after the start (done), the event is due one second after the start; a cart already under such work
   (flags bit 0x20) frees the event, else it gets the bit (cm_SendSetField 0x13); the workClock starts now and the
   cart's state (AIOBJ.fill) is to rise by `points`, to 100 at most (target). Reasoned: a repair of the cart (its run
   handler changes the object's state, gm_ChangeObjektZustand, and the transport damages the same byte) */
void he_AllocCartRepair(HEEVENT *e) {
  HEEVENT *r = e;
  AIOBJ *o = 0;

  r->cartRepair.done = e->start;
  gm_AddTime(&r->cartRepair.done, 0, r->cartRepair.per * r->cartRepair.points, 0);
  e->end = e->start;
  gm_AddTime(&e->end, 0, 0, 1);
  gm_FindById(0, &o, 0, r->cartRepair.cart);
  if (o != 0) {
    if ((o->flags & 0x20) != 0) {
      he_FreeEvent(e);
      return;
    }
    cm_SendSetField(o->objId, AI_FIELD(AIOBJ, flags), 1, 0x20, 0);
  }
  e->workClock = ai_Clock;
  r->cartRepair.target = o->fill + r->cartRepair.points >= 100
                            ? 100
                            : o->fill + r->cartRepair.points;
}
/* 0x556ed0, the run handler of the event 16 (HEEVENT.cartRepair; allocated by he_AllocCartRepair), by HEEVENT.stage:
   0: the cart (gm_Query 2; gone: the event is freed) below its target gets the minutes since the last round /
      `per` points (gm_ChangeObjektZustand) and the next round is due in 2 * per minutes; at the target the next
      stage. The workClock is set to now.
   1: done: with `notify` the news 0x1c49 (the cart's good) goes to the event's character with the quick jump
      "_NACHRICHTEN_HS_55" to the main object of the building (HEEVENT.from); the cart's bit 0x20 is cleared, its byte
      state set to the target (a field delta) and the event freed.
   -2 / -1: cancelled: the cart's bit 0x20 is cleared and the event freed */
void he_RunCartRepair(HEEVENT *e) {
  HEEVENT *r = e;
  AIOBJ *o = 0, *q;
  int mins;
  char v;
  char text[0x80];

  switch (e->stage) {
  case 0:
    mins = gm_MinutesBetween(&e->workClock, &ai_Clock);
    o = gm_Query(0, 2, 7, 1, r->cartRepair.cart);
    if (o == 0) {
      o = gm_Query(0, 2, 7, 1, r->cartRepair.cart);
      he_FreeEvent(e);
      return;
    }
    if (o->fill < r->cartRepair.target) {
      gm_ChangeObjektZustand(r->cartRepair.cart, mins / r->cartRepair.per);
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, r->cartRepair.per * 2, 0);
    } else
      e->stage++;
    e->workClock = ai_Clock;
    return;
  case 1:
    gm_FindById(0, &o, 0, r->cartRepair.cart);
    if (r->cartRepair.notify != 0) {
      txt_Format(text, TXT_NEV_KARREN_REPARATUR_FERTIG, o->proto * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      q = gm_BuildingMainObject(gm_FindBuildingById(e->fromId));
      if (q != 0)
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, e->fromId, q->objId, 0, "_NACHRICHTEN_HS_55");
      else
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, e->fromId, -1, 0, "_NACHRICHTEN_HS_55");
    }
    cm_SendSetField(o->objId, AI_FIELD(AIOBJ, flags), 1, 0, 0x20);
    v = (char)r->cartRepair.target;
    cm_BeginFieldBlock(o, o->objId);
    cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, fill), &v);
    cm_SendFieldDeltas();
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    gm_FindById(0, &o, 0, r->cartRepair.cart);
    if (o != 0)
      cm_SendSetField(o->objId, AI_FIELD(AIOBJ, flags), 1, 0, 0x20);
    he_FreeEvent(e);
    return;
  }
}
/* 0x557160, the allocation handler of the message box event 17 (HEEVENT.messageBox): state 0 and no voice; a character
   that is not a player character (kind 6) frees the record at once */

void he_AllocMessageBox(HEEVENT *ev) {
  HEEVENT *m = ev;

  ev->stage = 0;
  he_View(m)->msgBoxVoice = 0;
  if (!ai_IsLocalPlayer(&ai_Chars[ev->charId]))
    he_FreeEvent(ev);
}

/* 0x557190, the run handler of the message box event 17 (HEEVENT.messageBox; allocated by he_AllocMessageBox), only for
   the player's own character while a game runs. Stage 0 opens the event window by the flavour flags: 2 a quick jump
   ("misc\EventMessagebox_QJ", with 1 "_QJ_BIG"; the news 0x1ba2 when the player stands at that building and its
   object, else 0x1ba1), 1 "misc\EventMessagebox_BIG" / 0x20 "misc\EventMsgbox_History" (news 0x1ba3), 4
   "misc\EventMessagebox_Cutscenes", 0x40 "misc\EventMessagebox_Help", else "misc\EventMessagebox" (news 0x7d); no
   window: the event is freed. The text goes into the form 0, the sound "NeueMessage_s_01" plays (game state not 2),
   8 activates the window, 0x10 speaks the text after the text's NUL (snd_QueueVoice); the box stays 24 hours for a
   cutscene, else 8 (16 when that ends before 6 o'clock). Stage 1: a cutscene box follows its party (gone: -1; due
   and running: done, unless a quick jump's party is flagged 0x10; due and not running: the player leaves it, -1);
   other boxes end when due. A click on the window: 0 carries the quick jump out (sv_SelectPanelObject on the
   building and object), 1 (or the slot confirmed) dismisses it and leaves a cutscene's party; both stop the voice,
   unpause a help box and close the window. Stages -2 / -1 stop the voice, unpause and close it */
void he_RunMessageBox(HEEVENT *e) {
  HEEVENT *m = e;
  AIBLD *bld;
  CMPARTY *p;
  char speak[0x80];

  if (ai_PlayerId != e->charId || ai_GameState == 0)
    return;
  switch (e->stage) {
  case 0:
    if ((m->messageBox.flags & 2) != 0) {
      bld = 0;
      if ((m->messageBox.flags & 1) != 0)
        he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox_QJ_BIG", m->messageBox.picture);
      else
        he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox_QJ", m->messageBox.picture);
      if (he_View(e)->slot == 0) {
        he_FreeEvent(e);
        return;
      }
      if (ai_PlayerBuilding != 0)
        bld = ai_PlayerBuilding;
      else if (ai_FallbackBuilding != 0)
        bld = ai_FallbackBuilding;
      d2_SetForm(he_View(e)->slot->win, 1);
      if (bld != 0 && bld->id == m->messageBox.building && m->messageBox.selected == 0 &&
          ((sv_PanelShown != 0 && sv_PanelShown->objId == m->messageBox.object) ||
           m->messageBox.object == -1))
        io_PrintText(TXT_NEV_DANKE);
      else
        io_PrintText(TXT_NEV_DORTHIN);
    } else if ((m->messageBox.flags & 1) != 0) {
      he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox_BIG", m->messageBox.picture);
      if (he_View(e)->slot != 0) {
        d2_SetForm(he_View(e)->slot->win, 1);
        io_PrintText(TXT_NEV_WEITER);
      }
    } else if ((m->messageBox.flags & 0x20) != 0) {
      he_OpenEventSlot(e, 0, 0, "misc\\EventMsgbox_History", m->messageBox.picture);
      if (he_View(e)->slot != 0) {
        d2_SetForm(he_View(e)->slot->win, 1);
        io_PrintText(TXT_NEV_WEITER);
      }
    } else if ((m->messageBox.flags & 4) != 0) {
      he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox_Cutscenes",
                       m->messageBox.picture);
    } else if ((m->messageBox.flags & 0x40) != 0) {
      he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox_Help", m->messageBox.picture);
    } else {
      he_OpenEventSlot(e, 0, 0, "misc\\EventMessagebox", m->messageBox.picture);
      if (he_View(e)->slot != 0) {
        d2_SetForm(he_View(e)->slot->win, 1);
        io_PrintText(TXT_BUTTON_WEITER);
      }
    }
    if (he_View(e)->slot == 0) {
      he_FreeEvent(e);
      return;
    }
    d2_CentreViewWindows(he_View(e)->slot->win);
    d2_SetForm(he_View(e)->slot->win, 0);
    io_PrintText((intptr_t)"%s", he_Text(e)->text);
    if (ai_GameState != 2)
      sb_PlaySample(snd_SystemBank, "NeueMessage_s_01", 1, 0x3f, 0x7f, 0, 0);
    if ((m->messageBox.flags & 8) != 0)
      he_ActivateSlot(he_View(e)->slot);
    if ((m->messageBox.flags & 0x10) != 0) {
      char *s = he_Text(e)->text + strlen(he_Text(e)->text) + 1;

      memcpy(speak, s, strlen(s) + 1);
      he_View(m)->msgBoxVoice = snd_QueueVoice(-7, 0, speak, 0, 0x7d0);
    }
    e->start = ai_Clock;
    e->end = ai_Clock;
    if ((m->messageBox.flags & 4) != 0)
      gm_AddTime(&e->end, 0x18, 0, 0);
    else {
      gm_AddTime(&e->end, 8, 0, 0);
      if (e->end.hour < 6)
        gm_AddTime(&e->end, 8, 0, 0);
    }
    e->stage++;
    return;
  case 1:
    if ((m->messageBox.flags & 4) != 0) {
      p = cm_PartyById(m->messageBox.party);
      if (p == 0)
        e->stage = -1;
      else if (gm_CompareTime(&ai_Clock, &p->time) > 0) {
        if ((p->flags & CM_PARTYF_INVITED) != 0) {
          if ((m->messageBox.flags & 2) == 0 || m->messageBox.building == -1 ||
              (p->flags & CM_PARTYF_AT_BUILDING) == 0)
            cm_SetRunsHere(p);
          he_ReleaseSlot(e);
          he_FreeEvent(e);
          return;
        }
        /* the port's: single player's leave goes as the network game's, at one message point (the original
           removed the member in place there) */
        if ((ai_GameFlags & (GAME_SINGLE | GAME_NETWORK)) != 0)
          cm_SendLeaveParty(m->messageBox.party, ai_Chars[ai_PlayerId].netId);
        e->stage = -1;
      }
    } else if (gm_CompareTime(&ai_Clock, &e->end) > 0) {
      if ((m->messageBox.flags & 0x40) != 0 && (ai_GameFlags & GAME_NETWORK) == 0)
        tb_Paused = 0;
      he_ReleaseSlot(e);
      he_FreeEvent(e);
      return;
    }
    if (he_View(e)->slot == 0)
      return;
    if (gfx_ClickedForm != he_View(e)->slot->win &&
        (he_SlotConfirmed == 0 || he_ActiveSlot != he_View(e)->slot))
      return;
    if (d2_ClickId != -1 ||
        (he_SlotConfirmed != 0 && he_ActiveSlot == he_View(e)->slot)) {
      if (d2_ClickId != D2CLICK_TEXT) {
        if (d2_ClickId == 1 || he_SlotConfirmed != 0) {
          if ((m->messageBox.flags & 4) != 0 &&
              (p = cm_PartyById(m->messageBox.party)) != 0) {
            if ((p->flags & CM_PARTYF_INVITED) != 0) {
              if ((m->messageBox.flags & 2) == 0 || m->messageBox.building == -1 ||
                  (p->flags & CM_PARTYF_AT_BUILDING) == 0)
                cm_SetRunsHere(p);
            } else if ((ai_GameFlags & (GAME_SINGLE | GAME_NETWORK)) != 0) /* the port's, as above */
              cm_SendLeaveParty(m->messageBox.party, ai_Chars[ai_PlayerId].netId);
          }
          if ((m->messageBox.flags & 0x10) != 0 && he_View(m)->msgBoxVoice != 0) {
            sb_Stop(he_View(m)->msgBoxVoice, 0);
            he_View(m)->msgBoxVoice = 0;
          }
          if ((m->messageBox.flags & 0x40) != 0 && (ai_GameFlags & GAME_NETWORK) == 0)
            tb_Paused = 0;
          if (dm_L.lclick != 0) {
            di_GuiClick = 1;
            di_ClearButtons();
          }
          he_ReleaseSlot(e);
          he_FreeEvent(e);
        }
        he_SlotConfirmed = 0;
      } else {
        /* the port's: the party may have ended (the original read its record regardless) */
        if ((m->messageBox.flags & 4) != 0 && (p = cm_PartyById(m->messageBox.party)) != 0) {
          if ((m->messageBox.flags & 2) == 0 || m->messageBox.building == -1 ||
              (p->flags & CM_PARTYF_AT_BUILDING) == 0)
            cm_SetRunsHere(p);
        }
        if ((m->messageBox.flags & 2) != 0) {
          bld = gm_BuildQuery(1, 1, m->messageBox.building);
          if (bld == 0)
            return;
          sv_SelectPanelObject(bld, m->messageBox.object, &m->messageBox.selected);
        }
        if ((m->messageBox.flags & 0x10) != 0 && he_View(m)->msgBoxVoice != 0) {
          sb_Stop(he_View(m)->msgBoxVoice, 0);
          he_View(m)->msgBoxVoice = 0;
        }
        if ((m->messageBox.flags & 0x40) != 0 && (ai_GameFlags & GAME_NETWORK) == 0)
          tb_Paused = 0;
        if (dm_L.lclick != 0) {
          di_GuiClick = 1;
          di_ClearButtons();
        }
        he_ReleaseSlot(e);
        he_FreeEvent(e);
        return;
      }
    }
    return;
  case -2:
  case -1:
    if ((m->messageBox.flags & 0x10) != 0 && he_View(m)->msgBoxVoice != 0) {
      sb_Stop(he_View(m)->msgBoxVoice, 0);
      he_View(m)->msgBoxVoice = 0;
    }
    if ((m->messageBox.flags & 0x40) != 0 && (ai_GameFlags & GAME_NETWORK) == 0)
      tb_Paused = 0;
    he_ReleaseSlot(e);
    he_FreeEvent(e);
    return;
  }
}

/* 0x5578a0, the run handler of the slot order event 18 (HEEVENT.slotOrder, the type 0x12 message ai_BuySlots posts;
   allocated by he_AllocSlotOrderStore). Stage 0 goes on to 1. Stage 1, once due: with the workshop object (gm_FindById) and
   the event's building (HEEVENT.from; either gone: the event is freed), one slot a round is added: of the first
   kind (slots.first) while add1c lasts, then of the second (slots.second) while add1d lasts, each only below the
   building type's limit (AIBLDPROTO.storeLevelMax[0] / storeLevelMax[1]; an object of type 0x116 has
   generalStoreLevelMax for both), as a field delta of 1. Both counts done: the news 0x1bba (the building) goes to the
   event's character with the quick jump to the building's main object (icon 0x5f6, 0x60b for a master's character with
   AI_WORK_ORDER_ACTIVE) and the event is freed; else the next round is due in 15 minutes. Stages -2 / -1 free the
   event */
void he_RunSlotOrder(HEEVENT *e) {
  HEEVENT *s = e;
  AIOBJ *o, *q;
  AIBLD *b;
  const AIBLDPROTO *bt;
  AICHAR *m;
  int one, lim0, lim1, tid;
  char text[0x400];

  switch (e->stage) {
  case 0:
    e->stage++;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    gm_FindById(0, &o, 0, s->slotOrder.object);
    if (o == 0)
      break;
    one = 1;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0)
      break;
    bt = &ai_BldProtos[b->type];
    if (o->proto != ob_LAGERFLAECHE_ALLGEMEIN) {
      lim0 = bt->storeLevelMax[0];
      lim1 = bt->storeLevelMax[1];
    } else {
      lim0 = bt->generalStoreLevelMax;
      lim1 = lim0;
    }
    if (s->slotOrder.first > 0) {
      s->slotOrder.first--;
      if (o->slots.first < lim0) {
        cm_BeginFieldBlock(o, o->objId);
        cm_AddFieldValues(1, 1, (char *)&o->slots.first - cm_FieldObject, &one);
        cm_SendFieldDeltas();
      }
    } else if (s->slotOrder.second > 0) {
      s->slotOrder.second--;
      if (o->slots.second < lim1) {
        cm_BeginFieldBlock(o, o->objId);
        cm_AddFieldValues(1, 1, (char *)&o->slots.second - cm_FieldObject, &one);
        cm_SendFieldDeltas();
      }
    }
    if (s->slotOrder.second == 0 && s->slotOrder.first == 0) {
      tid = 0x5f6;
      b = gm_BuildQuery(1, 1, e->fromId);
      if (b == 0)
        break;
      m = gm_FindCharacterByMaster(b);
      if (m != 0 && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
        tid = 0x60b;
      q = gm_BuildingMainObject(b);
      txt_Format(text, TXT_NEV_LAGER_SLOT, b);
      if (q != 0)
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, tid, b->id, q->objId, 0, 0);
      else
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, tid, b->id, -1, 0, 0);
      he_FreeEvent(e);
      return;
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0xf, 0);
    return;
  case -2:
  case -1:
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}
/* 0x557b30, the allocation handler shared by the slot order event 18 and the store extension event 19: the due
   clock (HEEVENT.end) starts as the start clock, two hours later */

void he_AllocSlotOrderStore(HEEVENT *e) {

  e->end = e->start;
  gm_AddTime(&e->end, 2, 0, 0);
}
/* 0x557b70, the run handler of the store extension event 19 (HEEVENT.storeExtension; allocated by
   he_AllocSlotOrderStore, its debug name "he_RunLagerErweitern"). Stage 0 goes on to 1. Stage 1, once due: the store
   object (gm_FindById; gone: the text "Wrong LagerID" and the event is freed) gets one more unit of capacity
   (AIOBJ.count + 1, a field delta of 4 bytes); while rounds are left the next one is due in 15 minutes, after the last
   the news 0x1bbb (the event's building, HEEVENT.from) goes to the event's character with the quick jump to the
   building's main object (icon 0x606, 0x60b for a master's character with AI_WORK_ORDER_ACTIVE) and the event is freed.
   Stages -2 / -1 free the event */
void he_RunStoreExtension(HEEVENT *e) {
  HEEVENT *x = e;
  AIOBJ *o, *q;
  AIBLD *b;
  AICHAR *m;
  int one, tid;
  char text[0x400];

  switch (e->stage) {
  case 0:
    e->stage++;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    one = 1;
    gm_FindById(0, &o, 0, x->storeExtension.store);
    if (o != 0) {
      cm_BeginFieldBlock(o, o->objId);
      cm_AddFieldValues(4, 1, (char *)&o->count - cm_FieldObject, &one);
      cm_SendFieldDeltas();
      if (--x->storeExtension.rounds <= 0) {
        tid = 0x606;
        b = gm_BuildQuery(1, 1, e->fromId);
        if (b == 0)
          break;
        m = gm_FindCharacterByMaster(b);
        if (m != 0 && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
          tid = 0x60b;
        q = gm_BuildingMainObject(b);
        txt_Format(text, TXT_NEV_LAGER_KAPAZITAET, b);
        if (q != 0)
          he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, tid, b->id, q->objId, 0, 0);
        else
          he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, tid, b->id, -1, 0, 0);
        he_FreeEvent(e);
        return;
      } else {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 0xf, 0);
      }
    } else {
      err_Message("he_RunLagerErweitern():Wrong LagerID...");
      he_FreeEvent(e);
    }
    return;
  case -2:
  case -1:
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}
/* 0x557d70, the allocation handler of the herb gathering event 20 (HEEVENT.herbGathering): every gatherer id
   (HEEVENT.ids, HEEVENT.herbGathering.count of them) that exists is moved to the event's group (sv_MoveToGroup); with
   none the event is freed, else stage 1 and due in 5 minutes */

void he_AllocHerbGathering(HEEVENT *e) {
  HEEVENT *h = e;
  AICHAR *p;
  int i, any = 0;

  for (i = 0; i < h->herbGathering.count; i++) {
    p = gm_FindChar(e->ids[i]);
    if (p != 0) {
      any |= 1;
      sv_MoveToGroup(0, 0, p->id, e);
    }
  }
  if (any == 0) {
    he_FreeEvent(e);
    return;
  }
  e->end = ai_Clock;
  e->stage = 1;
  gm_AddTime(&e->end, 0, 5, 0);
}

/* the port's: fixes the original's cancel, which freed the event without moving the gatherers out (stages -1 / -2 at
   0x558425, a stage 4 without its building at 0x55813e and an event without its character at 0x557e78 / 0x557e86, all
   to the free at 0x558493; only the stage 4 end moves them, at 0x5581b0): they stayed on the freed job, idle for their
   master. Every exit moves them out as the stage 4 end does */
static void he_HerbGatherersOut(HEEVENT *e) {
  AICHAR *c;
  int i;

  for (i = 0; i < e->herbGathering.count; i++) {
    c = gm_FindChar(e->ids[i]);
    if (c != 0)
      he_ErrandMoveOut(e, c);
  }
}

/* 0x557e20, the run handler of the herb gathering event 20 (HEEVENT.herbGathering; allocated by he_AllocHerbGathering,
   which gathers the group). Outside the day hours of the season (gm_DayStartHours .. gm_DayEndHours) it waits 5
   minutes, except when cancelled; without the event's character it is freed. Stage 1: the nearest building of type 0xb
   to the event's building (HEEVENT.from, by the 3D distance of their objects; none: cancelled) becomes the field and
   the gatherers are sent there ("Kr\344uter"). Stage 2: once all are at its door, the next stage in 10 minutes. Stage
   3: they are sent back to the room; none left: freed. Stage 4: once all are home they leave the group and the harvest
   ((9 + random 6) per gatherer, times 1 + the building's skill 0x1e (type kind ' ') or 0xb / 90, halved in season 3
   without the building's flag 0x2000) goes into the building's store object 0x2a (gm_FreeCapacity, sold to the
   own player by cm_SendExSellObject); the news 0x1802 + 0x1803 (or 0x1804 for nothing) goes to the character of
   kind 6 / 7 unless its master has AI_WORK_ORDER_ACTIVE. Stages -2 / -1 send the gatherers back and free the event */
void he_RunHerbGathering(HEEVENT *e) {
  HEEVENT *h = e;
  AIBLD *nearest;
  int season;
  char text[0x400], line[0x200];

  season = gm_ClockSeason(&ai_Clock);
  nearest = 0;
  if (!(gm_DayEndHours[season] <= (float)ai_Clock.hour ||
        (float)ai_Clock.hour < gm_DayStartHours[season]) ||
      e->stage == -1 || e->stage == -2) {
    if (e->charId != 0xffff && e->charNetId != -1) {
      switch (e->stage) {
      case 1: {
        float best, d, dx, dy, dz;
        D3VECTOR4 pos, at;
        D3OBJECT *obj;
        AIBLD *b, *f;
        int i;

        b = gm_BuildQuery(1, 1, e->fromId);
        if (b != 0) {
          best = 1e8f;
          obj = AI_BLD_VIEW(b)->object;
          d3_PointToWorld(obj, &obj->pos, &at.v);
          for (f = gm_BuildQuery(1, 5, gt_WALDSTUECK); f != 0; f = gm_BuildNext()) {
            obj = AI_BLD_VIEW(f)->object;
            d3_PointToWorld(obj, &obj->pos, &pos.v);
            dx = pos.x - at.x;
            dy = pos.y - at.y;
            dz = pos.z - at.z;
            d = (float)sqrt(dx * dx + dy * dy + dz * dz);
            if (d < best) {
              best = d;
              nearest = f;
            }
          }
        }
        if (nearest == 0) {
          e->stage = -1;
          return;
        }
        h->herbGathering.field = nearest->id;
        for (i = 0; i < h->herbGathering.count; i++) {
          if (gm_FindChar(e->ids[i]) != 0) {
            cm_SendChrStop(e->ids[i]);
            cm_SendChrGotoBuilding(e->ids[i], nearest->id, -1, 0, 0,
                                   "Kr\344uter");
          }
        }
        e->stage++;
        return;
      }
      case 2: {
        AIBLD *f;
        AICHAR *c;
        int i;

        f = gm_BuildQuery(1, 1, h->herbGathering.field);
        if (f == 0) {
          e->stage = -1;
          return;
        }
        for (i = 0; i < h->herbGathering.count; i++) {
          c = gm_FindChar(e->ids[i]);
          if (c != 0 && sv_IsAtDoor(c, f) == 0) {
            e->stage = 2;
            gm_AddTime(&e->end, 0, 5, 0);
            return;
          }
        }
        e->stage = 3;
        gm_AddTime(&e->end, 0, 10, 0);
        return;
      }
      case 3: {
        AIBLD *b;
        int i, any;

        any = 0;
        b = gm_BuildQuery(1, 1, e->fromId);
        if (b == 0) {
          e->stage = -1;
          return;
        }
        for (i = 0; i < h->herbGathering.count; i++) {
          if (gm_FindChar(e->ids[i]) != 0) {
            any |= 1;
            cm_SendChrStop(e->ids[i]);
            cm_SendChrGotoBuilding(e->ids[i], b->id, h->herbGathering.room, 0, 0,
                                   "Kr\344uter");
          }
        }
        if (any == 0)
          break;
        e->stage = 4;
        gm_AddTime(&e->end, 0, 5, 0);
        return;
      }
      case 4: {
        AIBLD *b;
        AIOBJ *o;
        AICHAR *c, *m;
        int i, amount, got;

        b = gm_BuildQuery(1, 1, e->fromId);
        if (b == 0) {
          he_HerbGatherersOut(e);
          break;
        }
        for (i = 0; i < h->herbGathering.count; i++) {
          c = gm_FindChar(e->ids[i]);
          if (c != 0 && sv_IsAtDoor(c, b) == 0) {
            e->stage = 4;
            gm_AddTime(&e->end, 0, 5, 0);
            return;
          }
        }
        he_HerbGatherersOut(e);
        o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
        if (o == 0)
          break;
        season = gm_ClockSeason(&ai_Clock);
        if (ai_BldProtos[b->type].kind == gt_SCHNEIDEREI)
          amount = (int)((util_Random(6) + 9) * h->herbGathering.count *
                         (gm_BuildingSkill(b, 0x1e, 1) * (1.0 / 90) + 1.0));
        else
          amount = (int)((util_Random(6) + 9) * h->herbGathering.count *
                         (gm_BuildingSkill(b, 0xb, 1) * (1.0 / 90) + 1.0));
        if (season == 3 && (b->marks & AIBLD_FL_HEATED) == 0)
          amount = (int)(amount * 0.5);
        got = gm_FreeCapacity(o, h->herbGathering.good, amount);
        if (h->herbGathering.good == 0)
          break;
        m = gm_FindCharacterByMaster(b);
        if (got != 0) {
          cm_SendExSellObject(o->objId, -1, h->herbGathering.good, got, ai_TownSlot, 0);
          txt_Format(text, TXT_MN_KRAEUTER_EVENT_GEFUNDEN,
                     TXT_MN_KRAEUTER_INFOZEILE, b);
          txt_Format(line, TXT_MN_KRAEUTER_EVENT_GEFUNDEN + 1, got,
                     h->herbGathering.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
          strcat(text, line);
          if (ai_IsHuman(&ai_Chars[e->charId]) &&
              (m == 0 || (m->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0))
            he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, b->id, h->herbGathering.room, 0, 0);
          break;
        }
        txt_Format(text, TXT_MN_KRAEUTER_EVENT_GEFUNDEN_KEIN_PLATZ,
                   TXT_MN_KRAEUTER_INFOZEILE, b);
        if (ai_IsHuman(&ai_Chars[e->charId]) &&
            (m == 0 || (m->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0))
          he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, b->id, h->herbGathering.room, 0, 0);
        break;
      }
      case -2:
      case -1: {
        AIBLD *b;
        int i;

        b = gm_BuildQuery(1, 1, e->fromId);
        if (b != 0) {
          for (i = 0; i < h->herbGathering.count; i++) {
            if (gm_FindChar(e->ids[i]) != 0) {
              cm_SendChrStop(e->ids[i]);
              cm_SendChrGotoBuilding(e->ids[i], b->id, h->herbGathering.room, 0, 0,
                                     "Kr\344uter");
            }
          }
        }
        he_HerbGatherersOut(e);
        break;
      }
      default:
        return;
      }
    } else
      he_HerbGatherersOut(e);
    he_FreeEvent(e);
    return;
  }
  gm_AddTime(&e->end, 0, 5, 0);
}
/* 0x5584d0, the allocation handler of the animal hunt event 21 (HEEVENT.animalHunt): every hunter id (HEEVENT.ids,
   HEEVENT.animalHunt.count of them) that exists is moved to the event's group (sv_MoveToGroup); the due clock starts as
   the start clock, one minute later (the stage is kept) */

void he_AllocAnimalHunt(HEEVENT *e) {
  HEEVENT *h = e;
  AICHAR *p;
  int i;

  for (i = 0; i < h->animalHunt.count; i++) {
    p = gm_FindChar(e->ids[i]);
    if (p != 0)
      sv_MoveToGroup(0, 0, p->id, e);
  }
  e->end = e->start;
  gm_AddTime(&e->end, 0, 1, 0);
}
/* 0x558550, the run handler of the animal hunt event 21 (HEEVENT.animalHunt; allocated by he_AllocAnimalHunt, which
   gathers the group). Stage 0: every hunter with a building (AICHAR.workplace) is sent to its room there ("Getier");
   the catch is due in 2 units + random 30. Stage 1, once due: with the event's building (HEEVENT.from; gone: cancelled)
   its object 0xdd (else its main object) is the quick jump and its store object 0x2a (none: cancelled) gets the catch,
   (5 + random 5) times 1 + the building's skill 0xb / 100, sold to the own player (cm_SendExSellObject); the news
   0x1809 + 0x180a (0x1805, the building) goes to the event's character of kind 6 / 7 unless its master has
   workSet.flags bit 0. The original passes the quick jump backwards: -1 with the object, the object's objId without one
   (it reads address 2). Then the stage is -1. Stages -2 / -1 release the hunters from the group and free the event */
void he_RunAnimalHunt(HEEVENT *e) {
  HEEVENT *h = e;
  AIBLD *b;
  AIOBJ *q, *o;
  AICHAR *c, *m;
  double rate;
  int i, amount;
  char text[0x100], line[0x100];

  switch (e->stage) {
  case 0:
    for (i = 0; i < h->animalHunt.count; i++) {
      c = gm_FindChar(e->ids[i]);
      if (c != 0 && ai_BuildingOf(c->workplace) != 0) {
        cm_SendChrStop(e->ids[i]);
        cm_SendChrGotoBuilding(e->ids[i], ai_BuildingOf(c->workplace)->id, h->animalHunt.room, 0, 0,
                               "Getier");
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 2, util_Random(0x1e), 0);
    e->stage++;
    return;
  case 1:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0) {
      e->stage = -1;
      return;
    }
    q = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_KRAEUTERLADEN_MODRIGER_KELLER);
    if (q == 0)
      q = gm_BuildingMainObject(b);
    o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
    if (o != 0) {
      m = gm_FindCharacterByMaster(b);
      rate = gm_BuildingSkill(b, 0xb, 1) * 0.01 + 1.0;
      amount = (int)((util_Random(5) + 5) * rate);
      cm_SendExSellObject(o->objId, -1, h->animalHunt.good, amount, ai_TownSlot, 0);
      txt_Format(text, TXT_MN_GETIER_EVENT_GEFUNDEN, TXT_MN_GETIER_INFOZEILE,
                 b);
      txt_Format(line, TXT_MN_GETIER_EVENT_GEFUNDEN + 1, amount,
                 h->animalHunt.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      strcat(text, line);
      if (ai_IsHuman(&ai_Chars[e->charId]) &&
          (m == 0 || (m->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0)) {
        if (q != 0) {
          he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, b->id, -1, 0, 0);
          e->stage = -1;
          return;
        }
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, b->id, q->objId, 0, 0);
      }
    }
    e->stage = -1;
    return;
  case -2:
  case -1:
    for (i = 0; i < h->animalHunt.count; i++) {
      c = gm_FindChar(e->ids[i]);
      if (c != 0)
        he_ErrandMoveOut(e, c);
    }
    he_FreeEvent(e);
    return;
  }
}
/* 0x5588c0, the allocation handler of the study event 22 (HEEVENT.study): without the character (or while it is on a
   job of kind 0x16) or the event's building (HEEVENT.from) the event is freed; else the start and due clocks are now,
   the character joins the event's group at the building in its room (the object of type 1 with the objId
   HEEVENT.study.room, if given; sv_MoveToGroup), the workClock is now, the event is due in 30 minutes and ends at the
   latest 6 units after that; a latest end past midnight (its hour below 6) gets the hour - the due hour + 29 */
void he_AllocStudy(HEEVENT *e) {
  HEEVENT *s = e;
  AICHAR *c;
  AIBLD *b;
  AIOBJ *room = 0;

  c = gm_FindChar(s->study.character);
  if (c == 0 || (c->job != 0 && he_JobKind(c->job) == HE_SPIELER_TRAINIEREN)) {
    he_FreeEvent(e);
    return;
  }
  b = gm_BuildQuery(1, 1, e->fromId);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  if (s->study.room != -1)
    room = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 1, s->study.room);
  e->end = ai_Clock;
  e->start = ai_Clock;
  if (room != 0)
    he_MoveToGroup(e, b, room, c->id);
  else
    sv_MoveToGroup(b, 0, c->id, e);
  e->workClock = ai_Clock;
  gm_AddTime(&e->end, 0, 0x1e, 0);
  s->study.until = e->end;
  gm_AddTime(&s->study.until, 6, 0, 0);
  if (s->study.until.hour < 6)
    s->study.until.hour = s->study.until.hour - e->end.hour + 0x1d;
}
/* 0x558a40, the run handler of the study event 22 (HEEVENT.study; allocated by he_AllocStudy). Stage 0, every 30
   minutes: without the character or once its skill (AICHAR.skills[HEEVENT.study.skill]) is 252 the next stage; without
   the event's building (HEEVENT.from) the event is freed. Else the working minutes since the workClock
   (gm_WorkMinutesBetween; up to the latest end, which also ends the stage) give the gain
   minutes / 30 * 8 * (1 + the building's skill 0xc / 100), divided by 1 + the skill / 252 and capped at 252, sent as
   a field delta of the skill byte. Stage 1: unless the building's master has AI_WORK_ORDER_ACTIVE, the news 0x1bc8 (the
   character, the building) goes to the event's character with the quick jump to the building's room (object 0x60
   of a type kind 4, 0x145 of kind 0x13, else gm_GetGebaeudeHauptraum; none: no news) and "_NACHRICHTEN_HS_81";
   the character leaves the group and the event is freed. Stages -2 / -1 free the event.
   The port's: a shared kind (he_errand.h), its alloc and runs in the events' region on every machine: its sends in
   place, its news a notice */

/* the port's: fixes the original's cancel, missing building and missing character, which freed the event without
   taking the trainee off it (stage 0 without the building at 0x558abe, stage 1 without the building or the character
   at 0x558cae / 0x558cb6, stages -1 / -2, all to the free at 0x558dae; only the end moves him, at 0x558d94): he
   stayed on the freed job, idle for his master. Every exit moves him out as the end does */
static void he_StudyFree(HEEVENT *e) { he_ErrandFreeMember(e, gm_FindChar(e->study.character)); }

void he_RunStudy(HEEVENT *e) {
  HEEVENT *s = e;
  AICHAR *c;
  AIBLD *b;
  AIOBJ *q;
  AICHAR *m;
  const AIBLDPROTO *bt;
  float mins;
  unsigned char gain;
  unsigned char *skill;
  char text[0x200];

  switch (e->stage) {
  case 0:
    c = gm_FindChar(s->study.character);
    if (c != 0 && c->skills[s->study.skill] < 252.0f) {
      b = gm_BuildQuery(1, 1, e->fromId);
      if (b == 0)
        break;
      if (gm_CompareTime(&ai_Clock, &s->study.until) < 0)
        mins = (float)gm_WorkMinutesBetween(&e->workClock, &ai_Clock, b);
      else {
        mins = (float)gm_WorkMinutesBetween(&e->workClock, &s->study.until, b);
        e->stage = 1;
      }
      gain = (unsigned char)((gm_BuildingSkill(b, 0xc, 1) * 0.01 + 1.0) *
                             ((mins / 30.0) * 8.0));
      skill = &c->skills[s->study.skill];
      gain = (unsigned char)(gain / (*skill / 252.0f + 1.0));
      if (gain + *skill > 252.0f)
        gain = (unsigned char)(252.0f - *skill);
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldValues(
          1, 1, (char *)&c->skills[s->study.skill] - cm_FieldObject, &gain);
      cm_SendFieldDeltas();
      e->end = ai_Clock;
      e->workClock = ai_Clock;
      gm_AddTime(&e->end, 0, 0x1e, 0);
      return;
    }
    e->stage = 1;
    return;
  case 1:
    c = gm_FindChar(s->study.character);
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0 || c == 0)
      break;
    m = gm_FindCharacterByMaster(b);
    if (m == 0 || (m->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0) {
      q = 0;
      bt = &ai_BldProtos[b->type];
      if (bt->kind == gt_DIEBESGILDE)
        q = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_DIEBESGILDE_TRAININGSRAUM);
      else if (bt->kind == gt_STADTWACHE)
        q = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_STADTWACHE_MANNSCHAFTSRAUM);
      if (q == 0)
        q = gm_GetGebaeudeHauptraum(b);
      if (q != 0) {
        txt_Format(text, TXT_NEV_TRAINING_ABGESCHLOSSEN, c->id, b);
        he_NoticeQuickjump(ai_Chars[e->charId].netId, e->fromId, text, 0, 0x5f2, b->id, q->objId, "",
                           "_NACHRICHTEN_HS_81");
      }
    }
    he_ErrandMoveOut(e, c);
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    break;
  default:
    return;
  }
  he_StudyFree(e);
}
/* 0x558de0, the allocation handler of the event type 0x17: its due clock starts as the event's own clock
   (HEEVENT.secretMeeting.due) */

void he_AllocSecretMeeting(HEEVENT *e) {
  HEEVENT *v = e;

  e->end = v->secretMeeting.due;
}
/* 0x558e10, the run handler of the event type 0x17: state 3 sets its due clock to now + 1 minute, state 9 frees the record */

void he_RunSecretMeeting(HEEVENT *e) {

  switch (e->stage) {
  case 3:
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 1, 0);
    break;
  case 9:
    he_FreeEvent(e);
    break;
  }
}
/* 0x558e70, the allocation handler of the sabotage event 25 ("SABOTAGE"): the due clock is now + 1 minute; with no
   building (HEEVENT.from -1) the first inn (kind 0x16, else 0xf) is taken; the saboteur is -1 and the spawn request's
   slot is kept.
   The port's: a shared kind, its alloc in the events' region on every machine: the spawn applies in place, so the
   saboteur's netId is kept at once, where the original kept the slot for its run's stage 0 */

void he_AllocSabotage(HEEVENT *e) {
  HEEVENT *s = e;
  AIBLD *b;
  AICHAR *c;

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  if (e->fromId == -1) {
    b = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
    if (b == 0)
      b = gm_BuildQuery(1, 5, gt_RATHAUS);
    if (b != 0)
      e->fromId = b->id;
  }
  c = (AICHAR *)cm_GetSlotValue(cm_SendSpawnCharacter(AICHAR_WORKER, e->fromId, -1, 0, 1, 0x174, "SABOTAGE"));
  s->sabotage.saboteur = c != 0 ? c->netId : -1;
  s->sabotage.crime = -1;
}

/* 0x558f10, the run handler of the sabotage event 25 (HEEVENT.sabotage; allocated by he_AllocSabotage, which asks for
   the saboteur, "SABOTAGE"). Stage 0: the spawned saboteur (none: cancelled) is paid for by the event's character (its
   player record's spyPaid, a money move to the own player) and joins the event's group. 1: it walks to the target
   building (gone: cancelled). 2: once arrived (its scene character has no actions left; else 4 more minutes) the next
   stage. 3: a watch event may see it (he_DetectAttack, range 4000): then the owner accuses the event's character
   (gv_Accuse 0x18) and the stage is 7; else it picks something up ("spezial/einhaendig_vom_boden_nehmen") and walks
   back. 4, once due: a random 1.0 + gm_Mix (attacker, owner, 2) of at least 1 against an owner without the item 0x2c0
   succeeds: the news 0x1735 to the attacker, 0x1736 ("_NACHRICHTEN_HS_18") to an owner of kind 6 / 7 or a relation loss
   of 25, the accusation, the news 0x1737 to the other players, the explosions in 10 minutes; an owner with the item
   0x2c0 catches it (the attacker loses money: the news 0x1013 / 0x1011 "_NACHRICHTEN_HS_17"), else it fails (the news
   0x1738 / 0x1739, the accusation) and the event is cancelled. 5: the first blast posts the explosion message 0x4f
   (strength 20 + random 16 - 3 * the type's level) and plays "Explosion"; every blast up to the first one (blasts < 1)
   shows smoke, earth and an explosion (3 times bigger for the first in the town scene) at a random dummy object of the
   building ("dummy_TUER" / "dummy_FAHNE" / "dummy_RAUCH_0") and the next follows in random 2 minutes; after it the
   stage is 6. 6: back home (else 4 more minutes) it is cancelled. 7: the accusation answered, the proof goes to the
   watch (cm_SendProofExecuted), the stage is 8 in 10 minutes. 8: while the watch event still holds it 6 more minutes,
   then the saboteur walks home (stage 6). Stages -2 / -1 kill the saboteur and free the event.
   The port's: fixes the original's proof of the stage 7, which went to the character whose netId is the watch event's
   id (gm_FindChar of HEEVENT.sabotage.watch, 0x55929b), mostly none: it goes to the watch's character, as the
   burglary's does (he_RunBurglary).
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   in place, so the watch is bound in place (he_WatchCatchesHere) and the accusation's crime read in the run that made
   it (sabotage.crime); its news are notices. The blasts' smoke, earth and explosion are each machine's display, drawn
   from the presentation generator where the machine shows the town */
void he_RunSabotage(HEEVENT *e) {
  HEEVENT *x = e;
  AIBLD *b;
  AICHAR *c;
  char text[0x400];

  switch (e->stage) {
  case 0: {
    AIPLAYERREC *fin;

    c = gm_FindChar(x->sabotage.saboteur);
    if (c != 0) {
      fin = gm_PlayerRecord(&ai_Chars[e->charId]);
      if (fin != 0)
        fin->spyPaid += x->sabotage.fee;
      sv_MoveToGroup(0, 0, c->id, e);
      cm_SendMoveGoodsUnchecked(-1, ai_Chars[e->charId].netId, ai_TownSlot,
                                x->sabotage.fee);
      e->stage++;
      return;
    }
    x->sabotage.saboteur = -1;
    e->stage = -1;
    return;
  }
  case 1:
    b = gm_BuildQuery(1, 1, x->sabotage.target);
    if (b == 0) {
      e->stage = -1;
      return;
    }
    cm_SendChrGotoBuilding(x->sabotage.saboteur, b->id, -1, 0, 1, "Sabotage");
    e->stage++;
    break;
  case 2:
    c = gm_FindChar(x->sabotage.saboteur);
    if (c == 0) {
      e->stage = -1;
      return;
    }
    if (CH_ACTIONS(AI_SCENE(c)) != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 4, 0);
      e->stage = 2;
      return;
    }
    e->stage++;
    return;
  case 3: {
    HEDETECT d;
    CRIME *cr;
    int slot;

    b = gm_BuildQuery(1, 1, x->sabotage.target);
    if (b == 0 || b->owner == 0xffff) {
      e->stage = -1;
      return;
    }
    d.bld = b;
    d.range = 4000.0f;
    d.ev = e;
    d.found = 0;
    if (he_WatchCatchesHere(&d) == HE_CAUGHT) {
      x->sabotage.watch = d.found->id;
      slot = gv_Accuse(0x18, 1, ai_Chars[e->charId].netId, ai_Chars[b->owner].netId, x->sabotage.target);
      cr = slot != -1 ? (CRIME *)cm_GetSlotValue(slot) : 0;
      x->sabotage.crime = cr != 0 ? cr->id : -1;
      e->stage = 7;
      e->end = ai_Clock;
      return;
    }
    cm_SendChrAnim(x->sabotage.saboteur, "spezial/einhaendig_vom_boden_nehmen",
                   1);
    cm_SendChrGotoBuilding(x->sabotage.saboteur, e->fromId, -1, 0, 1, "Sabotage");
    e->stage++;
    break;
  }
  case 7: {
    HEEVENT *w;

    b = gm_BuildQuery(1, 1, x->sabotage.target);
    w = he_FindEvent(1, 1, x->sabotage.watch);
    if (b == 0 || w == 0 || w->patrol.wait != e->id || x->sabotage.crime == -1) {
      e->stage = -1;
      return;
    }
    cm_SendProofExecuted(x->sabotage.crime, ai_Chars[w->charId].netId);
    e->stage = 8;
    gm_AddTime(&e->end, 0, 10, 0);
    return;
  }
  case 8: {
    HEEVENT *w;

    w = he_FindEvent(1, 1, x->sabotage.watch);
    if (w == 0) {
      e->stage = -1;
      return;
    }
    if (w->patrol.wait == e->id) {
      gm_AddTime(&e->end, 0, 6, 0);
      return;
    }
    cm_SendChrGotoBuilding(x->sabotage.saboteur, e->fromId, -1, 0, 1, "Sabotage");
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 4, 0);
    e->stage = 6;
    break;
  }
  case 4: {
    float chance;
    AICHAR *me, *owner;
    int i;
    int ok;

    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    x->sabotage.blasts = 0;
    b = gm_BuildQuery(1, 1, x->sabotage.target);
    if (b == 0 || b->owner == 0xffff) {
      e->stage = -1;
      return;
    }
    owner = &ai_Chars[b->owner];
    me = &ai_Chars[e->charId];
    chance = gm_Mix(me, owner, 2);
    ok = 0;
    if (util_RandomF() + chance >= 1.0f && ai_InventoryHas(owner, ob_DUFT_DER_MANIPULATION) == 0) {
      ok = 1;
      txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SABOTAGE, owner->id,
                 b);
      he_NoticeQuickjump(me->netId, -1, text, 0, 0x5f0, b->id, -1, 0, 0);
      if (b->owner != 0xffff) {
        if (ai_IsHuman(owner)) {
          txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SABOTAGE + 1, b);
          he_NoticeQuickjump(owner->netId, -1, text, 0, 0x5f0, b->id, -1, 0, "_NACHRICHTEN_HS_18");
        } else
          cm_SendRelations(me->netId, owner->netId, -0x19, 1);
        gv_Accuse(0x18, 1, ai_Chars[e->charId].netId, ai_Chars[b->owner].netId,
                  b->id);
      }
      for (i = 0; i < 768; i++) {
        if (ai_IsHuman(&ai_Chars[i]) &&
            ai_Chars[i].netId != owner->netId &&
            ai_Chars[i].netId != me->netId) {
          txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SABOTAGE + 2,
                     owner->id, b);
          he_NoticeQuickjump(ai_Chars[i].netId, -1, text, 0, 0x5f0, b->id, -1, 0, 0);
        }
      }
    }
    if (!ok) {
      owner = &ai_Chars[b->owner];
      me = &ai_Chars[e->charId];
      if (ai_InventoryHas(owner, ob_DUFT_DER_MANIPULATION) != 0) {
        gm_SendApDelta(me->netId, -1);
        if (ai_IsHuman(me)) {
          txt_Format(text, TXT_OBJ_SUB_MB_TAETER_DUFT_DER_MANIPULATION_SABOTAGE,
                     owner->id, b);
          he_Notice(me->netId, -1, text, 0, 0x5fa, 0);
        }
        if (ai_IsHuman(owner)) {
          txt_Format(text, TXT_OBJ_SUB_MB_OPFER_DUFT_DER_MANIPULATION_SABOTAGE,
                     b);
          he_Notice(owner->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_HS_17");
        }
        e->stage++;
        return;
      }
      txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SABOTAGE + 3,
                 b->owner, b);
      he_NoticeQuickjump(me->netId, -1, text, 0, 0x5f0, b->id, -1, 0, 0);
      if (b->owner != 0xffff) {
        txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SABOTAGE + 4, b);
        he_NoticeQuickjump(owner->netId, -1, text, 0, 0x5f0, b->id, -1, 0, 0);
        gv_Accuse(0x18, 1, ai_Chars[e->charId].netId, ai_Chars[b->owner].netId,
                  b->id);
        e->stage = -1;
        break;
      }
      e->stage = -1;
      return;
    }
    e->stage++;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    return;
  }
  case 5:
    if (x->sabotage.blasts < 1) {
      int scene;
      D3COLOR col;
      /* @original the pad word is an int: its 0 stores use the cached zero register */
      struct {
        union {
          struct {
            float x, y, z;
          };
          D3VECTOR v;
        };
        int w;
      } a = {{{-243.0f, -90.0f, 190.0f}}, 0};
      struct {
        union {
          struct {
            float x, y, z;
          };
          D3VECTOR v;
        };
        int w;
      } dir = {{{-50.0f, 0, 38.0f}}, 0};
      float scale = 1.0f;
      char dummies[3][0x40] = {"dummy_TUER", "dummy_FAHNE", "dummy_RAUCH_0"};

      D3OBJECT *o;
      const AIBLDPROTO *bt;
      struct SBSAMPLE *snd;

      scene = d3_CurrentScene;
      b = gm_BuildQuery(1, 1, x->sabotage.target);
      if (b == 0) {
        e->stage = -1;
        return;
      }
      if (x->sabotage.blasts == 0 && d3_CurrentScene == 0) {
        snd = sb_GetSample(0, "Explosion");
        if (snd != 0)
          d3snd_PlayAt(snd, AI_BLD_VIEW(b)->object, 0x6b, 12200.0f);
        scale = 3.0f;
      }
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      o = AI_BLD_VIEW(b)->object;
      if (o != 0) {
        if (x->sabotage.blasts == 0) {
          AIMSG msg;

          memset(&msg, 0, sizeof(msg));
          msg.type = HE_EVT_BRAND;
          msg.fromId = -1;
          msg.flags = 2;
          msg.ownerNews = 0;
          bt = &ai_BldProtos[b->type];
          msg.to = ai_Chars[e->charId].netId;
          msg.time = ai_Clock;
          msg.arg[0] = b->id;
          msg.arg[1] = util_Random(0x10) - bt->level * 3 + 0x14;
          cm_SendLongMessage(&msg);
        } else {
          o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, dummies[util_Random(3)]);
          if (o != 0)
            d3_PointToWorld(o, &o->pos, &a.v);
          else
            o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, "dummy_TUER");
        }
        if (o != 0 && scene == 0) {
          unsigned int *rng = rng_ScopeBegin(rng_PresState());

          d3_PointToWorld(o, &o->pos, &a.v);
          a.x = util_Random(0x40) + a.x - 32.0f;
          a.y = util_Random(0x40) + a.y;
          a.z = util_Random(0x40) + a.z - 32.0f;
          col.a = 0x3f;
          col.r = 0xc0;
          col.g = 0xc0;
          col.b = 0xc0;
          d3t_CreateSmoke((void *)scene, &a.v, 0x1e, 15.0f, 50.0f, 100.0f,
                          150.0f, 140.0f, 35.0f, &dir.v, 0x190, 6, col);
          d3t_CreateEarth((void *)scene, &a.v, 0x1e, 5.0f, 2.5f, 1.0f, 3.0f,
                          -3.0f, 4.0f, 7.0f, 8.0f, col);
          d3t_CreateExplosion((void *)scene, &a.v, (int)(scale * 40.0f),
                              scale * 140.0f, scale * 100.0f, 20.0f, 60.0f,
                              0x50);
          rng_ScopeEnd(rng);
        }
      }
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, util_Random(2), 0);
      x->sabotage.blasts++;
      d3if_SelectScene(scene, 1);
      return;
    }
    e->stage = 6;
    return;
  case 6:
    c = gm_FindChar(x->sabotage.saboteur);
    if (c == 0) {
      e->stage = -1;
      return;
    }
    if (CH_ACTIONS(AI_SCENE(c)) != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 4, 0);
      e->stage = 6;
      return;
    }
    e->stage = -1;
    return;
  case -2:
  case -1:
    if (x->sabotage.saboteur != -1)
      cm_SendKillCharacter(x->sabotage.saboteur, 1);
    he_FreeEvent(e);
    return;
  }
}
/* 0x559d20, the allocation handler of the spying event 24 (HEEVENT.spying; run handler 0x55a030). Not yet started
   (opts 4): nothing. Without the character spied on, or when another spying event of the same character on it exists,
   the event is ended (cm_SendExSetHE -1). The walk over the buildings starts at random with a random stride, the
   event is due in a minute; the spying events with a spy are counted. Without the target building one of the
   gypsyFilter kinds is picked (ai_PickActionBuilding, up to 100.0; none: ended). The end is 3 days +
   HEEVENT.spying.days from now (4 when order 0x26 of the event's character answers 2). Inside the cm group "Spionage":
   for a player's event, a victim of kind 6 / 7 or fewer than 8 spies a spy is spawned at the target ("SPIONAGE") and
   the event started (cm_SendExSetHE 0), else it is due at the end (cm_SendExSetHE 4).
   The port's: a shared kind, its alloc in the events' region on every machine, no copies (no opts 4): its draws from
   the events' stream, the group applied in place at its end, so the spy's netId is kept at once (the original kept
   the spawn's slot for its run's stage 0). A human's event or victim spawns a spy (ai_IsHuman), where the
   original asked for its own machine's player (kind 6), which only the active copy's machine ran the alloc for */
void he_AllocSpying(HEEVENT *e) {
  HEEVENT *s = e;
  AIBLD *tgt;
  int spawn = 0, spies = 0, slot = -1;
  AICHAR *victim, *me, *spy;
  HEEVENT *o;
  ORDMSG ord;

  s->spying.spy = -1;
  victim = gm_FindChar(s->spying.victim);
  if (victim == 0) {
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
  s->spying.cursor = util_Random(0x100);
  s->spying.step = ai_RandomStrides[util_Random(0x10)];
  s->spying.at = -1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  for (o = he_FindEvent(1, 0, HE_SPIONAGE); o != 0; o = he_NextEvent()) {
    if (e->charId == o->charId && o->id != e->id &&
        o->spying.victim == s->spying.victim) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    if (o->spying.spy != -1)
      spies++;
  }
  gm_FindById(&tgt, 0, 0, s->spying.target);
  if (tgt == 0) {
    ai_PickActionBuilding(&ai_Chars[e->charId], 6, gypsyFilter, 0, 100.0f,
                          &s->spying.target);
    gm_FindById(&tgt, 0, 0, s->spying.target);
    if (tgt == 0) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
  }
  memset(&ord, 0, sizeof(ord));
  ord.kind = 1;
  me = &ai_Chars[e->charId];
  e->end = ai_Clock;
  s->spying.until = ai_Clock;
  if (ord_DispatchOrder(0x26, me, &ord) == 2)
    gm_AddTime(&s->spying.until, (s->spying.days + 4) * 24, 0, 0);
  else
    gm_AddTime(&s->spying.until, (s->spying.days + 3) * 24, 0, 0);
  if (ai_IsHuman(me) || ai_IsHuman(victim))
    spawn = 1;
  else if (spies < 8)
    spawn = 1;
  cm_BeginGroup("Spionage");
  if (spawn != 0) {
    slot = cm_SendSpawnCharacter(AICHAR_SPAWN_SPY, tgt->id, -1, 0, 0, 0, "SPIONAGE");
    he_View(e)->exSlot = cm_SendExSetHE(0, e);
  } else {
    e->end = s->spying.until;
    he_View(e)->exSlot = cm_SendExSetHE(4, e);
  }
  cm_EndGroup("Spionage");
  spy = slot != -1 ? (AICHAR *)cm_GetSlotValue(slot) : 0;
  if (spy != 0)
    s->spying.spy = spy->netId;
}
/* 0x55a030, the run handler of the spying event 24 (HEEVENT.spying; allocated by he_AllocSpying). Not yet started
   (opts 4) or while a request is pending: nothing. Stage 0: the spawned spy is paid for by the event's character (its
   player record's spyPaid, a money move to the own player), joins the group and the event starts (stage 1); no spy:
   due at the end (stage 4). 1: the walk over the 0x100 buildings finds the next of the kinds 0x1a7fcc3a6 that is
   not the target ("Spionage: next target = %G"), the spy is sent there (stage 2; none or no spy: ended). 2: once at
   its door, before the end the next round (stage 1), at the end the spy goes to the target (stage 3). 3: there,
   the event's character gets the news 0x1734 (the victim) and the event ends. 4: ended. Stages -2 / -1: a started
   event's spy is stopped and killed, the event freed.
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   in place, its news a notice; the spy, kept by the alloc, is killed by every machine's run, where the original's
   active copy killed it (its passive copies had no spy) */
void he_RunSpying(HEEVENT *e) {
  char text[0x400];
  HEEVENT *s = e;
  AIBLD *bld = 0;
  AICHAR *c;
  AIPLAYERREC *fin;
  unsigned lo, hi;
  int n, idx;
  const AIBLDPROTO *bt;

  if (e->stage == -1 || e->stage == -2) {
    if (s->spying.spy != -1) {
      c = gm_FindChar(s->spying.spy);
      if (c != 0) {
        cm_SendChrStop(c->netId);
        cm_SendKillCharacter(c->netId, 1);
      }
    }
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    c = gm_FindChar(s->spying.spy);
    if (c != 0) {
      fin = gm_PlayerRecord(&ai_Chars[e->charId]);
      if (fin != 0)
        fin->spyPaid += s->spying.fee;
      cm_SendMoveGoodsUnchecked(-1, ai_Chars[e->charId].netId, ai_TownSlot,
                                s->spying.fee);
      sv_MoveToGroup(0, 0, c->id, e);
      e->end = ai_Clock;
      he_View(e)->exSlot = cm_SendExSetHE(1, e);
      return;
    }
    s->spying.spy = -1;
    e->end = s->spying.until;
    he_View(e)->exSlot = cm_SendExSetHE(4, e);
    return;
  case 1:
    idx = s->spying.cursor;
    n = 0x100;
    do {
      bld = &ai_Buildings[idx];
      bt = &ai_BldProtos[bld->type];
      hi = 0;
      lo = 0;
      if (bt->kind > 0x1f)
        hi = 1 << (bt->kind - 0x20);
      else
        lo = 1 << bt->kind;
      if (((lo & 0xa7fcc3a6) != 0 || (hi & 1) != 0) &&
          bld->id != s->spying.target)
        break;
      bld = 0;
      n--;
      idx = (idx + s->spying.step) % 0x100;
    } while (n != 0);
    s->spying.cursor = (s->spying.step + idx) % 0x100;
    if (bld == 0) {
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, (intptr_t)"Spionage: next target = %G", bld);
    c = gm_FindChar(s->spying.spy);
    if (c != 0) {
      cm_SendChrStop(c->netId);
      cm_SendChrGotoBuilding(c->netId, bld->id, -1, 0, 1, "Spionage");
      gm_AddTime(&e->end, 0, 5, 0);
      s->spying.at = bld->id;
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
      return;
    }
    gm_AddTime(&e->end, 0, 1, 0);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  case 2:
    gm_FindById(&bld, 0, 0, s->spying.at);
    gm_AddTime(&e->end, 0, 5, 0);
    if (bld == 0) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    c = gm_FindChar(s->spying.spy);
    if (c == 0) {
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    if (sv_IsAtDoor(c, bld) == 0) {
      e->stage = 2;
      gm_AddTime(&e->end, 0, 5, 0);
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
      return;
    }
    gm_FindById(&bld, 0, 0, s->spying.target);
    if (bld == 0 || bld->owner == 0xffff) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    if (gm_CompareTime(&s->spying.until, &ai_Clock) == -1) {
      cm_SendChrStop(c->netId);
      cm_SendChrGotoBuilding(c->netId, bld->id, -1, 0, 1, "Spionage");
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    return;
  case 3:
    gm_AddTime(&e->end, 0, 5, 0);
    gm_FindById(&bld, 0, 0, s->spying.target);
    if (bld == 0 || bld->owner == 0xffff) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    c = gm_FindChar(s->spying.spy);
    if (c != 0 && sv_IsAtDoor(c, bld) == 0) {
      e->stage = 3;
      gm_AddTime(&e->end, 0, 5, 0);
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    c = gm_FindChar(s->spying.victim);
    if (c != 0) {
      txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_SPIONAGE + 1, c->id);
      he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x5fa, 0);
    }
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  case 4:
    gm_AddTime(&e->end, 0, 1, 0);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
}

/* 0x55a5f0, the allocation handler of the brawl event 26 (HEEVENT.brawl, "PRUEGEL"; run handler he_RunBrawl): due now;
   without a hiring building (HEEVENT.from -1) the first building of the kind 0x16, else 0xf, is taken; the thug is
   spawned there (cm_SendSpawnCharacter, "PRUEGEL"; its slot kept, no thug yet), and the building it goes to is the
   victim's home, else the victim's first building, else one of the gypsyFilter kinds the event's character picks
   (ai_PickActionBuilding, up to 100.0).
   The port's: fixes the original's victim and meeting building, read without a test (0x55a691, 0x55a714): a victim gone
   by the message's arrival, or none of the buildings, crashed the game. Such a beating ends at its first run, which
   kills its thug (stage -1).
   The port's: a shared kind, its alloc in the events' region on every machine: the spawn applies in place, so the
   thug's netId is kept at once, where the original kept the slot for its run's stage 0 */
void he_AllocBrawl(HEEVENT *e) {
  HEEVENT *br = e;
  AICHAR *victim, *c;
  AIBLD *b, *home;
  int at;

  gm_FindChar(br->brawl.victim);
  e->end = ai_Clock;
  if (e->fromId == -1) {
    b = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
    if (b == 0)
      b = gm_BuildQuery(1, 5, gt_RATHAUS);
    if (b != 0)
      e->fromId = b->id;
  }
  c = (AICHAR *)cm_GetSlotValue(cm_SendSpawnCharacter(AICHAR_SPAWN_SPY, e->fromId, -1, 0, 2, 0x154, "PRUEGEL"));
  br->brawl.thug = c != 0 ? c->netId : -1;
  br->brawl.crime = -1;
  victim = gm_FindChar(br->brawl.victim);
  if (victim == 0) {
    e->stage = HE_STAGE_ENDED;
    return;
  }
  if (ai_BuildingOf(victim->residence) != 0)
    home = ai_BuildingOf(victim->residence);
  else
    home = gm_BuildQuery(1, 4, victim->id);
  if (home == 0) {
    if (ai_PickActionBuilding(&ai_Chars[e->charId], 6, gypsyFilter, (int)home,
                              100.0f, &at) != 0)
      home = gm_BuildQuery(1, 1, at);
  }
  if (home == 0) {
    e->stage = HE_STAGE_ENDED;
    return;
  }
  br->brawl.meet = home->id;
}

/* 0x55a730, the run handler of the brawl event 26 (HEEVENT.brawl, "Pr\xfcgel"; allocated by he_AllocBrawl). Once
   started, an event without its thug is cancelled. Stage 0: the spawn answered (none: cancelled), the thug is paid for
   by the event's character (its player record's spyPaid, a money move to the own player) and joins the event's group.
   1: it walks to the meeting building (gone: stage 4). 2: once arrived (no actions left; else 4 more minutes) stage 7.
   7: a watch event may see it (he_DetectAttack, range 4000): the victim accuses the event's character (gv_Accuse 0x15)
   and the stage is 8; else stage 4. 8: the accusation answered, the proof goes to the watch (cm_SendProofExecuted),
   stage 9 in 10 minutes. 9: while the watch event still holds it 6 more minutes, then the thug walks home (stage 5). 3:
   the thug walks home. 4, once due: the brawl. A victim with the item 0x2c0 costs the attacker (the news 0x1012 /
   0x1010 "_NACHRICHTEN_HS_17"), one with 0x17c only tells the attacker (0xff3); else ai_BrawlWin decides: a win tells
   both (0x173b / 0x173a) and the victim pays (2 with the item 0x2b4, else 1 less), a loss tells both (0x173d / 0x173c);
   then the accusation (gv_Accuse 0x15) and, for a victim not a player, a relation loss of 25. 5: back home (else 4 more
   minutes) it is cancelled. Stages -2 / -1 kill the thug and free the event.
   The port's: fixes the original's proof of the stage 8, which went to the character whose netId is the watch event's
   id (gm_FindChar of HEEVENT.brawl.watch, 0x55aa8a), mostly none: it goes to the watch's character, as the burglary's
   does (he_RunBurglary).
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   in place, so the watch is bound in place (he_WatchCatchesHere) and the accusation's crime read in the run that made
   it (brawl.crime); its news are notices */
void he_RunBrawl(HEEVENT *e) {
  HEEVENT *br = e;
  AIBLD *b;
  AICHAR *c, *me, *victim;
  int won, out;
  char text[0x400];

  if (e->stage > 0 && (br->brawl.thug == 0 || br->brawl.thug == -1))
    e->stage = -2;
  switch (e->stage) {
  case 0: {
    AIPLAYERREC *fin;

    c = gm_FindChar(br->brawl.thug);
    if (c != 0) {
      fin = gm_PlayerRecord(&ai_Chars[e->charId]);
      if (fin != 0)
        fin->spyPaid += br->brawl.fee;
      cm_SendMoveGoodsUnchecked(-1, ai_Chars[e->charId].netId, ai_TownSlot,
                                br->brawl.fee);
      sv_MoveToGroup(0, 0, c->id, e);
      e->stage++;
      return;
    }
    e->stage = -1;
    return;
  }
  case 1:
    b = gm_BuildQuery(1, 1, br->brawl.meet);
    if (b != 0) {
      cm_SendChrGotoBuilding(br->brawl.thug, b->id, -1, 0, 1, "Pr\xfcgel");
      e->stage++;
      break;
    }
    e->stage = 4;
    break;
  case 2:
    c = gm_FindChar(br->brawl.thug);
    if (c == 0) {
      e->stage = -1;
      return;
    }
    if (CH_ACTIONS(AI_SCENE(c)) != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 4, 0);
      e->stage = 2;
      return;
    }
    e->stage = 7;
    return;
  case 7: {
    HEDETECT d;
    CRIME *cr;
    int slot;

    b = gm_BuildQuery(1, 1, br->brawl.meet);
    victim = gm_FindChar(br->brawl.victim);
    if (b != 0 && victim != 0) {
      d.bld = b;
      d.range = 4000.0f;
      d.ev = e;
      d.found = 0;
      if (he_WatchCatchesHere(&d) == HE_CAUGHT) {
        br->brawl.watch = d.found->id;
        slot = gv_Accuse(0x15, 1, ai_Chars[e->charId].netId, victim->netId, b->id);
        cr = slot != -1 ? (CRIME *)cm_GetSlotValue(slot) : 0;
        br->brawl.crime = cr != 0 ? cr->id : -1;
        e->stage = 8;
        e->end = ai_Clock;
        return;
      }
    }
    e->stage = 4;
    return;
  }
  case 8: {
    HEEVENT *w;

    b = gm_BuildQuery(1, 1, br->brawl.place);
    w = he_FindEvent(1, 1, br->brawl.watch);
    if (b == 0 || w == 0 || w->patrol.wait != e->id || br->brawl.crime == -1) {
      e->stage = -1;
      return;
    }
    cm_SendProofExecuted(br->brawl.crime, ai_Chars[w->charId].netId);
    e->stage = 9;
    gm_AddTime(&e->end, 0, 10, 0);
    return;
  }
  case 9: {
    HEEVENT *w;

    w = he_FindEvent(1, 1, br->brawl.watch);
    if (w == 0) {
      e->stage = -1;
      return;
    }
    if (w->patrol.wait == e->id) {
      gm_AddTime(&e->end, 0, 6, 0);
      return;
    }
    cm_SendChrGotoBuilding(br->brawl.thug, e->fromId, -1, 0, 1, "Pr\xfcgel");
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 4, 0);
    e->stage = 5;
    return;
  }
  case 3:
    cm_SendChrGotoBuilding(br->brawl.thug, e->fromId, -1, 0, 1, "Pr\xfcgel");
    e->stage++;
    break;
  case 4:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    me = &ai_Chars[e->charId];
    victim = gm_FindChar(br->brawl.victim);
    if (victim == 0) {
      e->stage = -1;
      return;
    }
    won = ai_BrawlWin(me, victim, &out);
    if (ai_InventoryHas(victim, ob_DUFT_DER_MANIPULATION) != 0) {
      gm_SendApDelta(me->netId, -1);
      if (ai_IsHuman(me)) {
        txt_Format(text,
                   TXT_OBJ_SUB_MB_TAETER_DUFT_DER_MANIPULATION_VERPRUEGELN,
                   victim->id, 2);
        he_Notice(me->netId, -1, text, 0, 0x5fa, 0);
      }
      if (ai_IsHuman(victim)) {
        txt_Format(text,
                   TXT_OBJ_SUB_MB_OPFER_DUFT_DER_MANIPULATION_VERPRUEGELN);
        he_Notice(victim->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_HS_17");
      }
      e->stage++;
      return;
    }
    if (ai_InventoryHas(victim, ob_FAHNENBRAEU_PILSENER) != 0) {
      if (ai_IsHuman(me)) {
        txt_Format(text, TXT_OBJ_SUB_MB_TAETER_VERPRUEGELN);
        he_Notice(me->netId, -1, text, 0, 0x5fa, 0);
      }
      e->stage++;
      return;
    }
    if (won != 0) {
      if (ai_IsHuman(victim)) {
        txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_VERPRUEGELN + 1, 2);
        he_Notice(victim->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_HS_17");
      }
      if (ai_IsHuman(me)) {
        txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_VERPRUEGELN,
                   victim->id);
        he_Notice(me->netId, -1, text, 0, 0x5fa, 0);
      }
      if (ai_InventoryHas(victim, ob_LEDERWAMS) != 0)
        gm_SendApDelta(br->brawl.victim, -1);
      else
        gm_SendApDelta(br->brawl.victim, -2);
    } else {
      if (ai_IsHuman(victim)) {
        txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_VERPRUEGELN + 3);
        he_Notice(victim->netId, -1, text, 0, 0x5fb, 0);
      }
      if (ai_IsHuman(me)) {
        txt_Format(text, TXT_MN_FINSTERE_EVENT_AUSWIRKUNGEN_VERPRUEGELN + 2,
                   victim->id);
        he_Notice(me->netId, -1, text, 0, 0x5fa, 0);
      }
    }
    gv_Accuse(0x15, 1, ai_Chars[e->charId].netId, br->brawl.victim, br->brawl.place);
    if (ai_IsHuman(victim)) {
      e->stage++;
      return;
    }
    cm_SendRelations(me->netId, victim->netId, -0x19, 1);
    e->stage++;
    return;
  case 5:
    c = gm_FindChar(br->brawl.thug);
    if (c == 0) {
      e->stage = -1;
      return;
    }
    if (CH_ACTIONS(AI_SCENE(c)) != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 4, 0);
      return;
    }
    e->stage = -1;
    return;
  case -2:
  case -1:
    if (br->brawl.thug != -1)
      cm_SendKillCharacter(br->brawl.thug, 1);
    he_FreeEvent(e);
    return;
  }
}
/* 0x55af70, the allocation handler of the building sale event 0x1b (HEEVENT.buildingSale; run handler
   he_RunBuildingSale): due in 4 + random 3 hours; without the building for sale, or one of the kinds 0xb / 0xc / 0xd,
   the event is freed. Else the building's marks get AIBLD_FL_FOR_SALE (cm_SendSetField) and the round counter cleared;
   for an event shown when due (opts 2) at a building with a master, not of the type 0x27, every other player gets the
   news 0x17f4 ("_NACHRICHTEN_HS_43", the master, the building and the asking price); a building of the kind 5 whose
   master is no player hands its object list's money to the master (cm_SendMoveGoods). No cm request is pending (exSlot
   -1). The port's (docs/simulation.md, seam B): a shared kind, its alloc in the events' region on every machine, which
   sets the mark and moves the money itself (sim_MoveBuildingMoney, the message's move), where every machine sent them
   and they took effect when they came back: a later copy of the move could take the list's money again once it was
   refilled, a later copy of the mark set it again after a sale had cleared it. Its draw from the events' stream, its
   news notices */
void he_AllocBuildingSale(HEEVENT *e) {
  HEEVENT *t = e;
  AICHAR *master = 0;
  AIBLD *b;
  const AIBLDPROTO *bt;
  int i, n;
  char text[0x800];

  e->end = ai_Clock;
  gm_AddTime(&e->end, util_Random(3) + 4, 0, 0);
  b = gm_BuildQuery(1, 1, t->buildingSale.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  bt = &ai_BldProtos[b->type];
  if (bt->kind == gt_MINE || bt->kind == gt_STEINBRUCH || bt->kind == gt_WALDSTUECK) {
    he_FreeEvent(e);
    return;
  }
  b->marks |= AIBLD_FL_FOR_SALE;
  t->buildingSale.rounds = 0;
  if (b->masterId != 0xffff) {
    master = &ai_Chars[b->masterId];
    if (master != 0 && b->type != gb_RAUBRITTERFESTE) {
      for (i = 0; i < 768; i++) {
        if (ai_IsHuman(&ai_Chars[i]) &&
            ai_Chars[i].netId != master->netId) {
          txt_Format(text, TXT_MN_GEBAEUDE_EVENT_ZU_VERKAUFEN, master->id, b,
                     t->buildingSale.price);
          he_NoticeQuickjump(ai_Chars[i].netId, -1, text, 0, 0x5ec, b->id, -1, "", "_NACHRICHTEN_HS_43");
        }
      }
    }
  }
  if (bt->kind == gt_GELDLEIHE && master != 0 && !ai_IsHuman(master) &&
      (n = gm_SumListMoney(AI_BLD_OBJECTS(b))) != 0)
    sim_MoveBuildingMoney(b, master->id, n);
  he_View(e)->exSlot = -1;
}
/* 0x55b140, the run handler of the building sale event 0x1b (HEEVENT.buildingSale; allocated by he_AllocBuildingSale).
   A shown event (opts 2) waits while its cm request is pending. Stage 0, from the third round on: without the building,
   or one of the kinds 0xb / 0xc / 0xd, the event is freed; a shown event at a building not of the type 0x27 (or of it
   with a player for owner) rolls random 100 against 50 * price / (the building's equipment value + 256): above it the
   buyer's message 0x6e (the building, the price) goes to the event's character, the event is posted
   (cm_SendExSetHE -1) and the building's AIBLD_FL_FOR_SALE mark taken back; every round counts up and is due again in 4
   + random 3 hours. Stages -2 / -1 take the mark back (when the building still exists) and free the event. The port's:
   a shared kind, run in the events' region on every machine, which takes the mark back in place where each sent it
   (docs/simulation.md, seam B): its draws from the events' stream, its sends and posts in place, the buyer's event
   0x6e made in place. The end's post leaves the due time as it was, as the original's post took back the round's */
void he_RunBuildingSale(HEEVENT *e) {
  HEEVENT *t = e;
  AIBLD *b;
  const AIBLDPROTO *bt;
  float value, chance;
  int r;
  AIMSG msg;

  switch (e->stage) {
  case 0:
    if (t->buildingSale.rounds >= 2) {
      b = gm_BuildQuery(1, 1, t->buildingSale.building);
      if (b == 0) {
        he_FreeEvent(e);
        return;
      }
      bt = &ai_BldProtos[b->type];
      if (bt->kind == gt_MINE || bt->kind == gt_STEINBRUCH || bt->kind == gt_WALDSTUECK) {
        he_FreeEvent(e);
        return;
      }
      if ((b->type != gb_RAUBRITTERFESTE ||
           (b->owner != 0xffff &&
            ai_IsHuman(&ai_Chars[b->owner])))) {
        value = (float)gm_EquipmentValue(b, b->condition) + 256.0f;
        chance = (float)t->buildingSale.price / value;
        r = util_Random(100);
        if ((float)r > chance * 50.0f) {
          memset(&msg, 0, sizeof(msg));
          msg.type = HE_INIT_BETRIEB;
          msg.fromId = -1;
          msg.flags = 1;
          msg.to = ai_Chars[e->charId].netId;
          msg.time = ai_Clock;
          msg.arg[2] = t->buildingSale.building;
          msg.arg[4] = t->buildingSale.price;
          cm_SendLongMessage(&msg);
          cm_SendExSetHE(-1, e);
          cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_FOR_SALE);
          return;
        }
      }
    }
    t->buildingSale.rounds++;
    e->end = ai_Clock;
    gm_AddTime(&e->end, util_Random(3) + 4, 0, 0);
    return;
  case -2:
  case -1:
    b = gm_BuildQuery(1, 1, t->buildingSale.building);
    if (b == 0) {
      he_FreeEvent(e);
      return;
    }
    b->marks &= ~AIBLD_FL_FOR_SALE;
    he_FreeEvent(e);
    return;
  }
}

/* 0x55b3e0, the allocation handler of the repair event 28 (HEEVENT.renovation; run handler he_RunRepair): without the
   building the event is freed; else it is the event's place, the building's field 0x5a gets the mark 4
   (cm_SendSetField), the clocks start now, the event is due in 10 minutes, and the planned end is 10 minutes per
   point from then, times 0.4 / 0.6 / 0.8 for an event character of the rank 9 and up / 8 / 7 */
void he_AllocRepair(HEEVENT *e) {
  HEEVENT *r = e;
  AIBLD *b;
  AICHAR *c;
  float f;

  b = gm_BuildQuery(1, 1, r->renovation.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  e->fromId = b->id;
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_REPAIR, 0);
  e->workClock = ai_Clock;
  e->end = ai_Clock;
  e->start = ai_Clock;
  gm_AddTime(&e->end, 0, 10, 0);
  r->renovation.until = e->end;
  c = &ai_Chars[e->charId];
  if (c->titleLevel >= 9)
    f = 0.4f;
  else if (c->titleLevel == 8)
    f = 0.6f;
  else if (c->titleLevel == 7)
    f = 0.8f;
  else
    f = 1.0f;
  f = f * r->renovation.points * 10.0;
  gm_AddTime(&r->renovation.until, 0, (int)f, 0);
}
/* 0x55b530, the run handler of the repair event 28 (HEEVENT.renovation; allocated by he_AllocRepair). Stage 0: without
   the building the event is freed; else the minutes since HEEVENT.workClock, one point per 10 (rounded), are taken off
   the points left and added to the building's state (gm_ChangeBuildingCondition). Points left: the clocks restart and
   it is due in 10 minutes. Done: the event's character (a player) gets the news 0x17cb with the building type's name
   (the text 0x48e + 14 * type; "_NACHRICHTEN_HS_68"; the news 0x60b when the building's master is a kind 1
   character with AI_WORK_ORDER_ACTIVE, else 0x5f6) and the stage is -1. Stages -2 / -1 clear the building's 0x5a mark
   4 and free the event */
void he_RunRepair(HEEVENT *e) {
  HEEVENT *r = e;
  AIBLD *b;
  AICHAR *m;
  int n, news;
  char text[0x100];

  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, r->renovation.building);
    if (b == 0)
      break;
    n = (int)(gm_MinutesBetween(&e->workClock, &ai_Clock) * 0.1 + 0.5);
    r->renovation.points -= n;
    gm_ChangeBuildingCondition(b, n);
    if (r->renovation.points > 0) {
      e->workClock = ai_Clock;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 10, 0);
      return;
    }
    news = 0x5f6;
    m = gm_FindCharacterByMaster(b);
    if (m != 0 && m->kind == AICHAR_FOREMAN && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
      news = 0x60b;
    txt_Format(text, TXT_MN_GEBAEUDE_RENOVIEREN_FB_FERTIG,
               TXT_GEB_KEIN_GEBAEUDE_NAME + b->type * 14);
    if (e->charId != 0xffff &&
        ai_IsHuman(&ai_Chars[e->charId]))
      he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, news, b->id, -1, 0, "_NACHRICHTEN_HS_68");
    e->stage = -1;
    return;
  case -2:
  case -1:
    b = gm_BuildQuery(1, 1, r->renovation.building);
    if (b != 0)
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_REPAIR);
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}
/* the port's: an upgrade event of the building b other than self, 0 when none */
static HEEVENT *he_UpgradeEventOf(AIBLD *b, HEEVENT *self) {
  HEEVENT *e;
  int i;

  for (i = 0; i <= he_EventTop; i++)
    if ((e = he_EventAt((unsigned)i)) != self && (unsigned char)e->kind == HE_GEB_UPGRADEN && e->fromId == b->id)
      return e;
  return 0;
}
/* the port's: the marks of `marks` the building b has (AIBLD.marks), AIBLD_FL_UPGRADE also while an upgrade event
   of b on this machine waits for its mark's message. The original's he_AllocUpgrade set the mark on its own copy
   ahead of the message, and the event is private, so the other machines' state differed until it arrived; only the
   message sets it now, and this keeps what the early mark guarded on the event's machine: the AI's decisions that
   skip a building at work (am.c, amr_b.c) */
int he_BuildingMarks(AIBLD *b, int marks) {
  int m = b->marks & marks;

  if ((marks & AIBLD_FL_UPGRADE) != 0 && he_UpgradeEventOf(b, 0) != 0)
    m |= AIBLD_FL_UPGRADE;
  return m;
}
/* 0x55b720, the allocation handler of the building event 0x1e (run handler he_RunUpgrade, which clears the mark
   and tells the master; reasoned: the upgrade to the next building type): started and due now; without the
   building (HEEVENT.bldId) the event is freed; it lasts 30 minutes with gm_AllowAll, else a day per buildDays the next
   type has more than this one (at least a day); the building is the event's place; a building already marked
   0x40 in its field 0x5a frees the event, else the mark is set (cm_SendSetField) */
void he_AllocUpgrade(HEEVENT *e) {
  AIBLD *b;
  const AIBLDPROTO *bt;
  int hours;

  e->end = ai_Clock;
  e->start = ai_Clock;
  b = gm_BuildQuery(1, 1, e->buildingUpgrade.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  if (gm_AllowAll == 0) {
    bt = &ai_BldProtos[b->type];
    hours = (bt[1].buildDays - bt->buildDays) * 24;
    if (hours <= 0)
      hours = 24;
    gm_AddTime(&e->end, hours, 0, 0);
  } else
    gm_AddTime(&e->end, 0, 30, 0);
  e->fromId = b->id;
  /* the port's: an earlier upgrade event of b whose mark has not arrived yet counts as the mark (he_BuildingMarks) */
  if ((b->marks & AIBLD_FL_UPGRADE) != 0 || he_UpgradeEventOf(b, e) != 0) {
    he_FreeEvent(e);
    return;
  }
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_UPGRADE, 0);
}
/* 0x55b830, the run handler of the building event 0x1e (allocated by he_AllocUpgrade). Stage 0: without the
   building (HEEVENT.bldId) the event is freed; a player's event character (kind 6) gets the news 0x17e7 about the
   building ("_NACHRICHTEN_HS_51"; the news 0x60b when the building's master has AI_WORK_ORDER_ACTIVE, else 0x5f6); for
   an event character of the kind 5 / 6 every other player gets the news 0x1c32 with the type's text 0x49c + 14 *
   type ("_NACHRICHTEN_HS_52"); the message 0x3a (cm_SendUpgradeDone) goes out for the building, its 0x5a mark 0x40 is
   cleared and the event freed. Stages -2 / -1 clear the mark and free the event */
void he_RunUpgrade(HEEVENT *e) {
  AIBLD *b, *at;
  AICHAR *m, *me;
  int i, news;
  char text[0x400];

  news = 0x5f6;
  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, e->buildingUpgrade.building);
    if (b != 0) {
      m = gm_FindCharacterByMaster(b);
      if (m != 0 && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
        news = 0x60b;
      me = &ai_Chars[e->charId];
      if (ai_IsHuman(me)) {
        txt_Format(text, TXT_MN_GEBAEUDE_EVENT_UPGRADE, b);
        he_NoticeQuickjump(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, news, b->id, -1, 0,
                           "_NACHRICHTEN_HS_51");
      }
      if (me->kind == AICHAR_COMPUTER || ai_IsHuman(me)) {
        for (i = 0; i < 768; i++) {
          if (ai_IsHuman(&ai_Chars[i]) && i != me->id) {
            txt_Format(text, TXT_NEV_GEGNER_UPGRADE_GEBAEUDE_AUFSTUFEN, e->charId,
                       e->charId, (TXT_GEB_KEIN_GEBAEUDE_NAME + 14) + b->type * 14);
            he_NoticeQuickjump(ai_Chars[i].netId, -1, text, 0, 0x607, b->id, -1, 0, "_NACHRICHTEN_HS_52");
          }
        }
      }
      cm_SendUpgradeDone(b->id);
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_UPGRADE);
    }
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    at = gm_BuildQuery(1, 1, e->buildingUpgrade.building);
    if (at != 0)
      cm_SendSetField(at->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_UPGRADE);
    he_FreeEvent(e);
    return;
  }
}
/* 0x55ba00, the allocation handler of the event type 0x1f: both clocks now, then the due clock 1 second later (5 hours with
   gm_AllowAll); the building +0xac (none: the record is freed) is copied to +0x10 and gets the field 0x5a / 2 / 0x80
   while the 0x80 bit of its byte +0x5a is clear. The port's: a shared kind, its alloc in the events' region on every
   machine, the mark in place */

void he_AllocRoomUpgrade(HEEVENT *e) {
  AIBLD *b;

  e->end = ai_Clock;
  e->start = ai_Clock;
  if (gm_AllowAll != 0)
    gm_AddTime(&e->end, 0, 0, 1);
  else
    gm_AddTime(&e->end, 5, 0, 0);
  b = gm_BuildQuery(1, 1, e->roomUpgrade.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  e->fromId = b->id;
  if ((b->marks & AIBLD_FL_ROOM_UPGRADE) == 0)
    cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_ROOM_UPGRADE, 0);
}
/* 0x55bad0, the run handler of the building event 0x1f (HEEVENT.roomUpgrade.good; its init he_AllocRoomUpgrade sets the
   building's 0x5a mark 0x80). Stage 0: the building (when found) makes one piece of the good for the own player
   (cm_SendExSellObject) and its mark 0x80 is cleared; stage 1: the event character gets the news 0x1c2b about the
   good's object in the building ("_NACHRICHTEN_HS_53"; 0x60b when the building is no kind 6 and its master is a
   kind 1 character with AI_WORK_ORDER_ACTIVE, else 0x606), a home type sends the sys message 4 (HESOLDMSG: the
   building, its object of key 4 = 2), and the event is freed. Stages -2 / -1 clear the mark and free the event.
   The port's: a shared kind, run in the events' region on every machine: its sends in place, its news a notice, the
   building's scene shown anew in place (cm_ShowBuildingScene), where the system message has no place */

void he_RunRoomUpgrade(HEEVENT *e) {
  HEEVENT *g = e;
  AIBLD *b;
  AIOBJ *o, *q;
  AICHAR *m;
  const AIBLDPROTO *bt;
  int news;
  char text[0x400];

  news = 0x606;
  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, e->roomUpgrade.building);
    if (b != 0) {
      cm_SendExSellObject(b->id, -1, g->roomUpgrade.good, 1, ai_TownSlot, 0);
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_ROOM_UPGRADE);
    }
    e->stage++;
    return;
  case 1:
    b = gm_BuildQuery(1, 1, e->roomUpgrade.building);
    if (b != 0) {
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, g->roomUpgrade.good);
      if (o != 0) {
        bt = &ai_BldProtos[b->type];
        txt_Format(text, TXT_NEV_SPIELER_UPGRADE_GEBAEUDE_INNENOBJEKT_UPGRADE,
                   b, g->roomUpgrade.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
        if (bt->kind != gt_GEFAENGNIS) {
          m = gm_FindCharacterByMaster(b);
          if (m != 0 && m->kind == AICHAR_FOREMAN && (m->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0)
            news = 0x60b;
        }
        he_NoticeQuickjump(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, news, b->id, o->objId, 0,
                           "_NACHRICHTEN_HS_53");
      }
      if (gm_IsCountrySite(b)) {
        q = gm_Query(AI_BLD_OBJECTS(b), 1, 4, 2);
        cm_ShowBuildingScene(b->id, q->objId);
      }
    }
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    b = gm_BuildQuery(1, 1, e->roomUpgrade.building);
    if (b != 0)
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_ROOM_UPGRADE);
    he_FreeEvent(e);
    return;
  }
}
/* 0x55bd20, the allocation handler of the demolition event 0x20 (he_RunDemolish): the building (HEEVENT.bldId, when
   found) gets the message 0x5a / 2 / 0x400, the due clock is now. The port's: a shared kind, its alloc in the events'
   region on every machine, the mark in place */

void he_AllocDemolish(HEEVENT *e) {
  AIBLD *b;

  b = gm_BuildQuery(1, 1, e->demolition.building);
  if (b != 0)
    cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_DEMOLISH, 0);
  e->end = ai_Clock;
}
/* 0x55bd80, the run handler of the demolition event 0x20 ("GebAbreissen"; its init he_AllocDemolish sets the building's
   0x5a mark 0x400). Stage 0 (the building found): every character working in the building (AICHAR.workplace) is halted
   when it has a model and sent home (gm_CharacterHome: to its home object, else into the building), the due
   clock is set 5 minutes from now. Stage 1: unless the building is of the kind 0xf, every other player (kind 6 / 7,
   not the owner) gets the news 0x1c52 (0x5ed, "_NACHRICHTEN_HS_67") and the building is destroyed
   (cm_SendBuildingDestroyed); the event is freed. Stages -2 / -1 free the event.
   The port's: a shared kind, run in the events' region on every machine: its sends in place, its news notices */

void he_RunDemolish(HEEVENT *e) {
  AIBLD *b;
  AICHAR *c;
  int i, homeBld, homeObj;
  char text[0x400];

  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, e->demolition.building);
    if (b == 0)
      return;
    for (i = 0; i < 768; i++) {
      c = &ai_Chars[i];
      if (ai_BuildingOf(c->workplace) == b) {
        if (AI_SCENE(c) != 0)
          cm_SendCharHalt(c->netId);
        if (gm_CharacterHome(c, &homeBld, &homeObj) != 0) {
          if (homeObj != -1)
            cm_SendChrGotoBuilding(c->netId, homeBld, homeObj, 0, 0,
                                   "GebAbreissen");
          else
            cm_SendChrGotoBuilding(c->netId, homeBld, -1, 0, 1, "GebAbreissen");
        }
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 5, 0);
    e->stage++;
    return;
  case 1:
    b = gm_BuildQuery(1, 1, e->demolition.building);
    if (b != 0 && ai_BldProtos[b->type].kind != gt_RATHAUS) {
      for (i = 0; i < 768; i++) {
        c = &ai_Chars[i];
        if (ai_IsHuman(c) && c->id != b->owner) {
          txt_Format(text, TXT_NEV_GEBAEUDE_ZERSTOERT, b->owner, b);
          he_Notice(c->netId, -1, text, 0, 0x5ed, "_NACHRICHTEN_HS_67");
        }
      }
      cm_SendBuildingDestroyed(b->id);
    }
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    he_FreeEvent(e);
    return;
  }
}

/* 0x55bf50, the allocation handler of the building purchase event 0x21: the building (HEEVENT.bldId) gets the message
   0x5a / 2 / 0x200, the due clock is now + 10 .. 19 minutes */

void he_AllocBuyBuilding(HEEVENT *e) {
  AIBLD *b;

  b = gm_FindBuildingById(e->purchaseOffer.building);
  /* the port's: a building another machine has and this one has not (a desynced game's), which the original
     crashed on; never in a synced game */
  if (b == 0) {
    netsum_Trace("he: building purchase event %d: no building %d, the event is dropped", e->id,
                 e->purchaseOffer.building);
    he_FreeEvent(e);
    return;
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, util_Random(10) + 10, 0);
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_PURCHASE_OFFER, 0);
  /* the port's: a human master is asked at once, as the original's window opened at the record's first frame */
  if (ai_IsHuman(&ai_Chars[b->masterId]) && ai_Chars[b->masterId].id == e->charId)
    he_AskQuestion(e, 0);
}
/* the offer ev taken: the buyer is told 0x17e9, the master gets the price and the buyer the building, its mark
   0x200 cleared, the record freed */
static void he_SellBuilding(HEEVENT *ev, AICHAR *buyer, AIBLD *b) {
  HEEVENT *p = ev;
  char text[0x400];

  txt_Format(text, TXT_MN_GEBAEUDE_EVENT_KAUFANGEBOT_ANGENOMMEN, b->owner, b);
  he_NoticeQuickjump(buyer->netId, -1, text, 0, 0x5ec, b->id, -1, 0, 0);
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_FOR_SALE, AIBLD_FL_PURCHASE_OFFER);
  cm_SendMoveGoodsUnchecked(ai_Chars[b->masterId].netId, buyer->netId, ai_TownSlot, p->purchaseOffer.price);
  if (b->owner == b->masterId)
    cm_SendOwnership(b->id, buyer->netId, buyer->netId);
  else
    cm_SendOwnership(b->id, buyer->netId, -1);
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_FOR_SALE);
  he_FreeEvent(ev);
}

/* the offer ev refused: the buyer is told 0x17ea, the building's mark 0x200 cleared, the record freed */
static void he_RefuseBuildingOffer(HEEVENT *ev, AICHAR *buyer, AIBLD *b) {
  char text[0x400];

  txt_Format(text, TXT_MN_GEBAEUDE_EVENT_KAUFANGEBOT_ABGELEHNT, b->owner, b);
  he_NoticeQuickjump(buyer->netId, -1, text, 0, 0x5ec, b->id, -1, 0, 0);
  cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_PURCHASE_OFFER);
  he_FreeEvent(ev);
}

/* whether the offer ev still asks its human: the buyer and the building there, its master still the asked human
   in the game (a building sold or given another master in the meantime is no longer his to sell) */
static int he_BuildingOfferHolds(HEEVENT *ev, AICHAR *buyer, AIBLD *b) {
  AICHAR *own = ev->charId != AI_NO_CHAR ? &ai_Chars[ev->charId] : 0;

  return buyer != 0 && b != 0 && own != 0 && b->masterId == ev->charId && ai_IsHuman(own) &&
         !ai_HumanLeft(own);
}

/* 0x55bfd0's stage 0 for a human master, the window of the building purchase 0x21 (he.h HEWINDOW):
   "misc\EventMessagebox_NULL" with the offer 0x17e8 */
static void he_BuildingOfferWindow(HEEVENT *ev) {
  HEEVENT *p = ev;
  AICHAR *buyer = gm_FindChar(p->purchaseOffer.buyer);
  AIBLD *b = gm_FindBuildingById(ev->purchaseOffer.building);

  if (buyer == 0 || b == 0)
    return;
  he_OpenEventSlot(ev, 0, 0, "misc\\EventMessagebox_NULL", 0x5ec);
  if (he_View(ev)->slot == 0)
    return;
  d2_SetForm(he_View(ev)->slot->win, 0);
  io_PrintText(TXT_MN_GEBAEUDE_EVENT_KAUFANGEBOT, buyer->id, b, p->purchaseOffer.price);
}

/* 0x55bfd0, the run handler of the building purchase event 0x21 (HEEVENT.purchaseOffer: the buyer offers price for the
   building). Stage 0: a building whose master is a player (kind 6 / 7) opens the event box "misc\EventMessagebox_NULL"
   with the text 0x17e8 and waits for the answer (stage 1); a computer master decides once the event is due: the
   building's equipment value (gm_EquipmentValue) times (1.5 - liking * 0.01) times a factor (15; 5 for the
   master's own home, 1.2 when it is of a lower type than the home; else 8 for a master of the kind 5 / 6 / 7 with at
   most one building of the type, 1.6 otherwise) must stay below the price. Yes (stage 1: d2_ClickId 0): the
   buyer gets the news 0x17e9, the master the price (cm_SendMoveGoodsUnchecked) and the buyer the building
   (cm_SendOwnership; also as the owner when the master owned it); no (1): the news 0x17ea; both clear the
   building's 0x5a mark 0x200 and free the event (the computer's no frees it twice, the original's, which only
   counted he_EventCnt down once more). Stages -2 / -1 clear the mark and free the event.
   The port's: a shared question (he.h HE_QUESTION_ASKING) to a human master, its window he_BuildingOfferWindow, its
   click the command event_answer; this handler runs in the events' region on every machine: the record asks while
   it holds (he_BuildingOfferHolds), yes sells, no or another click refuses, as does an offer that no longer holds;
   a computer master decides as the original's did; its sends in place, its news notices, one free */

void he_RunBuyBuilding(HEEVENT *ev) {
  HEEVENT *p = ev;
  AICHAR *buyer;
  AIBLD *b, *home;
  const AIBLDPROTO *bt;
  int n, value;
  float factor;
  float liking;

  buyer = gm_FindChar(p->purchaseOffer.buyer);
  b = gm_FindBuildingById(ev->purchaseOffer.building);
  switch (ev->stage) {
  case 0:
    if (buyer == 0 || b == 0) {
      he_FreeEvent(ev);
      return;
    }
    if (ai_IsHuman(&ai_Chars[b->masterId])) {
      if (he_BuildingOfferHolds(ev, buyer, b))
        he_AskQuestion(ev, 0);
      else
        he_RefuseBuildingOffer(ev, buyer, b);
      return;
    }
    if (gm_CompareTime(&ev->end, &ai_Clock) >= 0)
      return;
    factor = 15.0f;
    buyer = gm_FindChar(p->purchaseOffer.buyer);
    b = gm_FindBuildingById(ev->purchaseOffer.building);
    bt = &ai_BldProtos[b->type];
    value = gm_EquipmentValue(b, b->condition);
    if (bt->kind == gt_WOHNUNG) {
      home = ai_BuildingOf(ai_Chars[b->masterId].residence);
      if (home != 0) {
        if (home == b)
          factor = 5.0f;
        else if (ai_BuildingOf(ai_Chars[b->masterId].residence) != 0 &&
                 ai_BuildingOf(ai_Chars[b->masterId].residence)->type < b->type)
          factor = 1.2f;
      }
    } else {
      n = 0;
      /* @original bt is taken again here (the original's dead lea of the type record after the kind read) */
      bt = &ai_BldProtos[b->type];
      if (gm_BuildQuery(2, 4, ai_Chars[b->masterId].id, 5,
                        (unsigned char)bt->kind) != 0) {
        do
          n++;
        while (gm_BuildNext() != 0);
      }
      if (n <= 1 &&
          (ai_IsHuman(&ai_Chars[b->masterId]) ||
           ai_Chars[b->masterId].kind == AICHAR_COMPUTER))
        factor = 8.0f;
      else
        factor = 1.6f;
    }
    liking = gm_Liking(buyer->id, b->masterId, 1) * 0.01f;
    if (p->purchaseOffer.price > (float)((1.5 - liking) * factor) * value)
      he_SellBuilding(ev, buyer, b);
    else
      he_RefuseBuildingOffer(ev, buyer, b);
    return;
  case HE_QUESTION_ASKING:
    if (he_BuildingOfferHolds(ev, buyer, b)) {
      ev->end = ai_Clock;
      return;
    }
    if (buyer != 0 && b != 0)
      he_RefuseBuildingOffer(ev, buyer, b);
    else {
      if (b != 0)
        cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_PURCHASE_OFFER);
      he_FreeEvent(ev);
    }
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    if (he_BuildingOfferHolds(ev, buyer, b)) {
      he_SellBuilding(ev, buyer, b);
      return;
    }
    /* fall through: a stale yes refuses */
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
  case HE_QUESTION_ANSWERED + HE_ANSWER_DISMISS:
    if (buyer != 0 && b != 0) {
      he_RefuseBuildingOffer(ev, buyer, b);
      return;
    }
    /* fall through */
  case -2:
  case -1:
    if (b != 0)
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_PURCHASE_OFFER);
    he_FreeEvent(ev);
    return;
  }
}
/* 0x55c540, the allocation handler of the loan event 0x23 (HEEVENT.loan; run handler he_RunKredit): the
   due clock is now, the payback date is days days from now at 8:00, daysLeft = days. A posted event (opts 2) whose
   building has a player owner (kind 6 / 7) gives the owner the news 0x18d7 (the partner, the building, amount,
   interest, days, the building's money: its object of the player's moneyGood) and reports the owner for the law
   0xe with the interest (gv_Accuse).
   The port's: a shared kind, its alloc in the events' region on every machine: the news a notice, the report's draws
   from the events' stream and its crime in place */

void he_AllocKredit(HEEVENT *e) {
  HEEVENT *l = e;
  AIBLD *b;
  AICHAR *owner, *partner;
  AIOBJ *o;
  int cash;
  char text[0x200];

  e->end = ai_Clock;
  l->loan.due = ai_Clock;
  gm_AddTime(&l->loan.due, l->loan.days * 24, 0, 0);
  l->loan.due.hour = 8;
  l->loan.due.min = 0;
  l->loan.due.sec = 0;
  l->loan.daysLeft = l->loan.days;
  b = gm_BuildQuery(1, 1, e->loan.building);
  if (b == 0)
    return;
  owner = &ai_Chars[b->owner];
  partner = gm_FindChar(l->loan.partner);
  if (ai_IsHuman(owner)) {
    cash = 0;
    o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ai_Towns[ai_TownSlot].moneyGood);
    if (o != 0)
      cash = o->count;
    txt_Format(text, TXT_MN_KREDITE_NEHMER_EVENTS_GENOMMEN, partner->id, b,
               l->loan.amount, l->loan.interest, l->loan.days, TXT_QUARTAL, cash);
    he_NoticeQuickjump(owner->netId, -1, text, 0, 0x5ec, b->id, -1, 0, 0);
    gv_Accuse(0xe, l->loan.interest, owner->netId, l->loan.partner, b->id);
  }
}
/* 0x55c700, the run handler of the loan event 0x23 (HEEVENT.loan), daily while the send slot exSlot is free. Stage 0:
   a posted event (opts 2) charges the interest (interest % of amount): without the partner the building's owner gets
   the news 0x18e7 and the event goes to the cm (cm_SendExSetHE); a partner short of goods value pays by
   ai_LiquidateAssets (the news 0x18e8, shown to the partner when the owner is a player), else by
   cm_SendMoveGoodsUnchecked; either way the building's roundInterest grows by it. A missing building prints the
   debug text "he_RunKredit(): Could not find GebaeudeId '%i'" and frees the event. Once daysLeft runs out the
   partner pays the amount back (ai_LiquidateAssets; the news 0x18e9, or 0x18ea with "_NACHRICHTEN_HS_69" when
   short), a player owner gets the news 0x18d8, and the event is freed. Stages -2 / -1 tell the owner 0x18e7 when
   the partner is gone and free the event.
   The port's: a shared kind, run in the events' region on every machine, its stage 0 by the round (he.c
   he_RunRoundEvents), as the original's round start alone ran it (flag 0x10), an ended one at the next minute: its
   sends and post in place, its news notices */

void he_RunKredit(HEEVENT *e) {
  HEEVENT *l = e;
  AIBLD *b;
  AICHAR *owner, *partner;
  float due;
  int value, n, paid;
  char dbg[0x80];
  char text[0x400];
  char text2
      [0x800]; /* reasoned: the original's frame 0xc8c holds 0x400 more than the three buffers use */

  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, e->loan.building);
    if (b != 0) {
      partner = gm_FindChar(l->loan.partner);
      owner = &ai_Chars[b->owner];
      if (partner == 0) {
        txt_Format(text, TXT_MN_KREDITE_EVENTS_NEHMER_TOT, l->loan.amount);
        he_Notice(owner->netId, -1, text, 0, 0x5ff, 0);
        cm_SendExSetHE(-1, e);
        return;
      }
      due = l->loan.amount * (l->loan.interest * 0.01);
      value = gm_CharCash(partner);
      if (value < due) {
        n = (int)due;
        txt_Format(text2, TXT_MN_KREDITE_EVENTS_ZINS_PFAENDUNG, n);
        paid = ai_LiquidateAssets(b->id, partner, n, text2);
        cm_SendRoundInterest(b, paid); /* the port's: on every machine (cm.c) */
        if (ai_IsHuman(owner))
          he_Notice(l->loan.partner, -1, text2, 0, 0x5ff, 0);
      } else {
        cm_SendMoveGoodsUnchecked(b->id, l->loan.partner, ai_TownSlot, (int)due);
        cm_SendRoundInterest(b, (int)due); /* the port's: on every machine (cm.c) */
      }
    } else {
      sprintf(dbg, "he_RunKredit(): Could not find GebaeudeId '%i'", e->loan.building);
      he_FreeEvent(e);
      return;
    }
    if (--l->loan.daysLeft >= 0)
      return;
    owner = &ai_Chars[b->owner];
    value = gm_CharCash(partner);
    if (value < l->loan.amount)
      txt_Format(text, TXT_MN_KREDITE_EVENTS_KREDIT_PFAENDUNG, l->loan.amount);
    else
      txt_Format(text, TXT_MN_KREDITE_EVENTS_KREDIT_FAELLIG, l->loan.amount);
    ai_LiquidateAssets(b->id, partner, l->loan.amount, text);
    if (value < l->loan.amount)
      he_Notice(l->loan.partner, -1, text, 0, 0x5ff, "_NACHRICHTEN_HS_69");
    else
      he_Notice(l->loan.partner, -1, text, 0, 0x5ff, "");
    if (ai_IsHuman(owner)) {
      txt_Format(text2, TXT_MN_KREDITE_NEHMER_EVENTS_GETILGT, partner->id, b, l->loan.amount);
      he_Notice(owner->netId, -1, text2, 0, 0x5ff, 0);
    }
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    b = gm_BuildQuery(1, 1, e->loan.building);
    if (b != 0) {
      partner = gm_FindChar(l->loan.partner);
      owner = &ai_Chars[b->owner];
      /* a dead partner whose body is kept (gm_KillSpieler mode 0) is found as well: the original told the owner
         only of a removed one (0x55ca95), so the death of a kept one freed his loan unsaid */
      if (partner == 0 || partner->kind == AICHAR_DEAD) {
        txt_Format(text2, TXT_MN_KREDITE_EVENTS_NEHMER_TOT, l->loan.amount);
        he_Notice(owner->netId, -1, text2, 0, 0x5ff, 0);
      }
    }
    break;
  default:
    return;
  }
  he_FreeEvent(e);
}
/* 0x55cb00, the run handler of the event 0x24 (HEEVENT.masterExam): stage 0 counts runsLeft down; once it is below 0
   and the character is found, a player character (kind 6 / 7) gets the long message 0x26 (to and arg[0] the
   character, from -1, now, flags 9), the character's job becomes professionTitle - 1 (cm_SendSetJob) and the event is
   freed. Stages -2 / -1 free the event.
   Its message's flag 0x10 has it run once a round (he.c he_RunRoundEvents), so it counts rounds.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: the job and the passed exam
   0x26, a shared question, in place. A human's job goes only by the 0x26, which notes his job at its first run: the
   original's job here as well came first, so the 0x26 promoted him a second time */

void he_RunMasterExam(HEEVENT *e) {
  HEEVENT *w = e;
  AICHAR *c;
  AIMSG msg;

  switch (e->stage) {
  case 0:
    w->masterExam.runsLeft--;
    c = gm_FindChar(e->masterExam.character);
    if (w->masterExam.runsLeft < 0 && c != 0) {
      if (ai_IsHuman(c)) {
        memset(&msg, 0, sizeof(msg));
        msg.type = HE_MEISTER_BESTANDEN;
        msg.to = e->masterExam.character;
        msg.fromId = -1;
        msg.flags = 9;
        msg.time = ai_Clock;
        msg.arg[0] = e->masterExam.character;
        cm_SendLongMessage(&msg);
      } else
        cm_SendSetJob(c->netId, c->professionTitle - 1);
      he_FreeEvent(e);
    }
    return;
  case -2:
  case -1:
    he_FreeEvent(e);
    return;
  }
}

/* the master exam announcement e still holds: its character a human still in the game, told that his title period is
   served (he_RunTitleDue) and in the job he was asked in */
static int he_ExamNoticeHolds(HEEVENT *e) {
  AICHAR *c = gm_FindChar(e->examNotice.character);

  return c != 0 && ai_IsHuman(c) && !ai_HumanLeft(c) && (c->standing & AI_STANDING_TITLE_TOLD) != 0 &&
         c->professionTitle == e->examNotice.job;
}

/* the port's alloc handler of the master exam announcement 0x25: he_RunDueNow, and a human is asked at once (the
   original's stage 0, which the box's per-frame run took at once). It asks until he answers, passes the exam or
   leaves the game: without an end of its own, as the original's box waited for its click, due at once, so that it
   looks each minute whether it still holds */
void he_AllocExamNotice(HEEVENT *e) {
  AICHAR *c = gm_FindChar(e->examNotice.character);

  he_RunDueNow(e);
  if (c == 0 || !ai_IsHuman(c))
    return;
  e->examNotice.job = c->professionTitle;
  he_AskQuestion(e, 0);
}

/* 0x55cc10's stage 0, the window of the master exam announcement 0x25 (he.h HEWINDOW): the event box
   "Berufe\Messagebox_Meisterpruefung" (picture 0x5fd); for the character HEEVENT.examNotice.character the training
   voice of its title group (gm_TitleGroup of its professionTitle: the "BERUF_TRAINING_SPIELER_MAENNLICH" / "_WEIBLICH"
   variant group
   - 1, from the ADDON_ bank for the groups above 12) and the text 0x159a (the character, the text 0x1556 + the next
   rank, the group's text from 0x159b, 0x15ab for a woman) */
static void he_ExamNoticeWindow(HEEVENT *ev) {
  AICHAR *c;
  struct SBBANK *bank;
  int next, group, text;

  he_OpenEventSlot(ev, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5fd);
  if (he_View(ev)->slot == 0)
    return;
  c = gm_FindChar(ev->examNotice.character);
  if (c == 0)
    return;
  next = gm_TitleRank(c->professionTitle) + 1;
  text = (c->sex != 0 ? 0x10 : 0) + 0x159b;
  group = gm_TitleGroup(c->professionTitle);
  if (c->sex == 0) {
    if (group <= 12) {
      bank = sb_FindBank("BERUF_TRAINING_SPIELER_MAENNLICH");
      snd_QueueVoice(-8, bank, "BERUF_TRAINING_SPIELER_MAENNLICH", group - 1, 0);
    } else {
      bank = sb_FindBank("ADDON_BERUF_TRAINING_SPIELER_MAENNLICH");
      snd_QueueVoice(-8, bank, "BERUF_TRAINING_SPIELER_MAENNLICH", group - 13, 0);
    }
  } else {
    if (group <= 12) {
      bank = sb_FindBank("BERUF_TRAINING_SPIELER_WEIBLICH");
      snd_QueueVoice(-8, bank, "BERUF_TRAINING_SPIELER_WEIBLICH", group - 1, 0);
    } else {
      bank = sb_FindBank("ADDON_BERUF_TRAINING_SPIELER_WEIBLICH");
      snd_QueueVoice(-8, bank, "BERUF_TRAINING_SPIELER_WEIBLICH", group - 13, 0);
    }
  }
  io_PrintText(TXT_BERUF_ANNOUNCE, c->id, next + (TXT_PROZESS_7_STRAFEN_HINRICHTUNGSART + 4), group + text, 4);
}

/* 0x55cc10's stage 1, the click on the announcement's window (he.h HECLICK): yes selects the object of the kind 0x13
   of the character's home residence in the panel (sv_SelectPanelObject), a home without one (the original read it
   unchecked) selects nothing */
static void he_ExamNoticeClick(HEEVENT *ev, int answer) {
  AICHAR *c;
  AIOBJ *o;

  if (answer != HE_ANSWER_YES)
    return;
  c = gm_FindChar(ev->examNotice.character);
  if (c != 0 && ai_BuildingOf(c->residence) != 0) {
    o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->residence)), 2, 0, ob_ARBEITSZIMMER, 6);
    if (o != 0)
      sv_SelectPanelObject(ai_BuildingOf(c->residence), o->objId, "");
  }
}

/* 0x55cc10, the run handler of the master exam announcement, event 0x25 (its init he_RunDueNow), once due. Stage 0
   opens the event box (he_ExamNoticeWindow; none: the event is freed); stage 1 waits for the answer: yes
   (d2_ClickId 0) selects the study in the panel (he_ExamNoticeClick), yes and no (1) close the box and free the
   event. Stages -2 / -1 close and free.
   The port's: a shared question (he.h HE_QUESTION_ASKING). Its window and click are he_ExamNoticeWindow and
   he_ExamNoticeClick, the click's answer the command event_answer; this handler runs in the events' region on
   every machine: the record asks while it holds (he_ExamNoticeHolds), any answer or any other stage frees it. The
   passed exam ended it from its own record (he_AllocMasterExamPass) */
void he_RunMasterExamNotice(HEEVENT *ev) {
  if (ev->stage == HE_QUESTION_ASKING && he_ExamNoticeHolds(ev)) {
    ev->end = ai_Clock;
    return;
  }
  he_FreeEvent(ev);
}
/* 0x55ce00, the allocation handler of the passed master exam event 0x26: the event 0x25 record of the same character
   is ended (stage -1), the due clock is now. The port's: the announcement 0x25 is a shared question, which ends
   itself once the exam is passed (he_RunMasterExamNotice). A second exam of a character whose first is still
   pending is freed: the exam window's test for a pending one cannot see a message still on its way, so two sends
   of it would promote him twice */

void he_AllocMasterExamPass(HEEVENT *e) {
  int i;

  for (i = 0; i <= he_EventTop; i++)
    if (he_EventAt((unsigned)i) != e && (unsigned char)he_EventAt((unsigned)i)->kind == HE_MEISTER_BESTANDEN &&
        he_EventAt((unsigned)i)->examPassed.character == e->examPassed.character) {
      he_FreeEvent(e);
      return;
    }
  e->end = ai_Clock;
}
/* the passed exam e still holds: its character a human still in the game */
static int he_ExamPassedHolds(HEEVENT *e) {
  AICHAR *own = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;

  return own != 0 && own->id != 0xffff && ai_IsHuman(own) && !ai_HumanLeft(own) &&
         gm_FindChar(e->examPassed.character) != 0;
}

/* 0x55ce60's stages 0 and 1, the window of the passed master exam 0x26 (he.h HEWINDOW): the certificate
   "Berufe\Meisterpruefung_BESTANDEN" with the text 0x15c3 and the ceremony's voices */
static void he_ExamPassedWindow(HEEVENT *e) {
  HEEVENT *x = e;
  AICHAR *c;
  struct SBBANK *list, *sign, *bld, *self;
  int group, rank, sexText;
  char bank[0x40];

  c = gm_FindChar(e->examPassed.character);
  if (c == 0)
    return;
  he_OpenEventSlot(e, 0, 0, "Berufe\\Meisterpruefung_BESTANDEN", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  d2_CentreViewWindows(he_View(e)->slot->win);
  sexText = (c->sex != 0 ? 0x5f : 0) + TXT_BERUFE_MAENNLICH;
  group = gm_TitleGroup(x->examPassed.job);
  rank = gm_TitleRank(x->examPassed.job) + 1;
  d2_SetForm(he_View(e)->slot->win, 1);
  io_PrintText(TXT_BERUF_URKUNDE, ai_Towns[ai_TownSlot].townName,
               &e->start, x->examPassed.newJob + sexText,
               (int)((float)((rank - 1) * 0.5) + (group * 3 + (TXT_BERUF_STUFE + 2))),
               group + TXT_BERUF_BERUFSKLASSEN);
  sprintf(bank, "brk_%02i", group);
  self = sb_FindBank("BERUF_BESTANDEN");
  if (group > 12) {
    if (c->sex == 0)
      list = sb_FindBank("ADDON_BERUF_LISTE_MAENNLICH");
    else
      list = sb_FindBank("ADDON_BERUF_LISTE_WEIBLICH");
    bld = sb_FindBank("ADDON_GEBAEUDE_LISTE");
    sign = sb_FindBank("ADDON_BERUFE_VEREINIGUNG_UNTERSCHRIFT");
  } else {
    if (c->sex == 0)
      list = sb_FindBank("BERUF_LISTE_MAENNLICH");
    else
      list = sb_FindBank("BERUF_LISTE_WEIBLICH");
    bld = sb_FindBank("GEBAEUDE_LISTE");
    sign = sb_FindBank("BERUFE_VEREINIGUNG_UNTERSCHRIFT");
  }
  if (rank < 3)
    snd_QueueVoice(-7, 0, "FanfarePositivKurz", -1, 0);
  else if (rank < 5)
    snd_QueueVoice(-7, 0, "FanfarePositivMittel", -1, 0);
  else
    snd_QueueVoice(-7, 0, "FanfarePositivLang", -1, 0);
  snd_QueueVoice(-6, self, "SELBST", 1, 0);
  snd_QueueVoice(-8, list, bank, rank - 2, 0);
  snd_QueueVoice(-6, self, "SELBST", 0, 0);
  rank--;
  snd_QueueVoice(-8, bld, bank, (int)(3.0 - (rank + 1.0) * 0.5), 0);
  snd_QueueVoice(-6, self, "GEZEICHNET", -1, 0);
  snd_QueueVoice(-8, sign, "_BERUFE_VEREINIGUNG_UNTERSCHRIFT",
                 group > 12 ? group - 13 : group - 1, 0);
  snd_QueueVoice(-7, 0, "MausclickLinks_s_01", -1, 0);
}

/* 0x55ce60, the run handler of the passed master exam, event 0x26 (HEEVENT.examPassed), on the player's own machine
   (ai_PlayerId is HEEVENT.chr) while a game runs and once started; the first run notes the character's job and
   newJob = job - 1. Stage 0 opens the event box "Berufe\Meisterpruefung_BESTANDEN" (none: the event is freed),
   prints the text 0x15c3 (the player's name, now, the new job's title text 0x130 + newJob (0x18f for a woman), the
   group's text, the text 0x158a + group), gives the character newJob (cm_SendSetJob) and, for a kind 5 / 6 / 7
   character, tells every other player the news 0x1c1f and clears its AI_STANDING_TITLE_TOLD. Stage 1 queues the
   ceremony voices: a fanfare by the new rank, "SELBST", the job list "brk_<group>" (the BERUF_LISTE bank of
   the sex, ADDON_ for the groups above 12), the building list, "GEZEICHNET", the signature
   "_BERUFE_VEREINIGUNG_UNTERSCHRIFT" and the click. Stage 2 waits for the box's answer (or a confirmed slot)
   and closes and frees it. Stages -2 / -1 close and free.
   The port's: a shared question (he.h HE_QUESTION_ASKING), its window he_ExamPassedWindow, its click the command
   event_answer; this handler runs in the events' region on every machine: once due the new job goes to the
   character in place and the other humans are told by notices, where the original did so when its player's window
   opened, and the record asks its human while he plays; any answer or any other stage frees it */

void he_RunMasterExamPassed(HEEVENT *e) {
  HEEVENT *x = e;
  AICHAR *c, *o;
  int i, sexText;
  char text[0x400];

  switch (e->stage) {
  case 0:
    if (gm_CompareTime(&e->start, &ai_Clock) > 0)
      return;
    if (!he_ExamPassedHolds(e)) {
      he_FreeEvent(e);
      return;
    }
    c = gm_FindChar(e->examPassed.character);
    if (x->examPassed.newJob == 0) {
      x->examPassed.job = c->professionTitle;
      x->examPassed.newJob = c->professionTitle - 1;
    }
    sexText = (c->sex != 0 ? 0x5f : 0) + TXT_BERUFE_MAENNLICH;
    cm_SendSetJob(c->netId, x->examPassed.newJob);
    if (ai_IsHuman(c) || c->kind == AICHAR_COMPUTER) {
      txt_Format(text, TXT_NEV_BEFOERDERUNG_BERUF, c->id,
                 x->examPassed.job + sexText, x->examPassed.newJob + sexText);
      for (i = 0; i < 768; i++) {
        o = &ai_Chars[i];
        if (ai_IsHuman(o) && o->netId != c->netId)
          he_Notice(o->netId, -1, text, 0, 0x5fe, 0);
      }
      /* the port's: by a message, as he_RunTitleDue sets it */
      cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_TITLE_TOLD);
    }
    he_AskQuestion(e, 0);
    return;
  case HE_QUESTION_ASKING:
    if (he_ExamPassedHolds(e)) {
      e->end = ai_Clock;
      return;
    }
    he_FreeEvent(e);
    return;
  default:
    he_FreeEvent(e);
    return;
  }
}

/* 0x55d310, the allocation handler of the event type 0x27: the building +0xac (none: the record is freed) is asked for its
   skill 0x10 / 1, the due clock is now + 0x18 hours with its minute field cleared */
void he_AllocMoneyMessenger(HEEVENT *e) {
  AIBLD *b;

  b = gm_BuildQuery(1, 1, e->moneyMessenger.building);
  if (b != 0) {
    gm_BuildingSkill(b, 0x10, 1);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.min = 0;
  } else {
    he_FreeEvent(e);
  }
}
/* 0x55d390, the run handler of the event type 0x27 (a payment from a player into a building): stages -2 / -1 free the
   record, a later stage leaves it; at stage 0 the building HEEVENT.bldId (none: freed) gets the amount in the paying
   player's money good (cm_SendExSellObject, the good GMTOWN.moneyGood of the town slot HEEVENT.moneyMessenger.town),
   the event character the news 0x190b (the player's name, the amount); then the record is freed. The port's: a shared
   kind, run in the events' region on every machine: the sale in place, the news a notice */
void he_RunMoneyMessenger(HEEVENT *e) {
  HEEVENT *p = e;
  AIBLD *b;
  char text[0x400];

  switch (e->stage) {
  case -2:
  case -1:
    he_FreeEvent(e);
    break;
  case 0:
    b = gm_BuildQuery(1, 1, e->moneyMessenger.building);
    if (b != 0) {
      txt_Format(text, TXT_MN_GELDWECHSEL_GEBER_EVENTS,
                 ai_Towns[p->moneyMessenger.town].name, p->moneyMessenger.amount);
      he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x5ff, (char *)0);
      cm_SendExSellObject(b->id, -1, ai_Towns[p->moneyMessenger.town].moneyGood,
                          p->moneyMessenger.amount, ai_TownSlot, 0);
    }
    he_FreeEvent(e);
    break;
  }
}
/* 0x55d490, the allocation handler of the harvest event: due in a second, stage 0; the building, its plant
   and the worker (HEEVENT.harvest). A plant missing or held by another event (fallId) lets the worker leave
   the building's group and frees the record, as does a missing worker or one already harvesting (job kind 0x28).
   Else the worker joins the group at the building's object 0xfd, the plant is taken under the event's id
   (cm_SetPlant, fall 1; the original kept its send slot, the port's send applies in place), no script runs yet
   and the plant's type is noted */
void he_AllocHarvest(HEEVENT *e) {
  AIBLD *b;
  AICHAR *c;
  PLANT *pl, *plants;
  AIOBJ *o;

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 0, 1);
  e->stage = 0;
  b = gm_BuildQuery(1, 1, e->harvest.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  plants = veg_Plants(b);
  pl = veg_FindPlantId(plants, e->harvest.plant);
  c = gm_FindChar(e->harvest.worker);
  if (pl == 0 || pl->fallId != -1) {
    if (c != 0)
      he_ErrandMoveOut(e, c);
    he_FreeEvent(e);
    return;
  }
  if (c == 0 || c->jobKind == HE_ERNTEN) {
    he_FreeEvent(e);
    return;
  }
  o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
  he_MoveToGroup(e, b, o, c->id);
  cm_SetPlant(e->harvest.building, pl->x, pl->z, pl->tree, 1, e->id);
  e->harvest.type = pl->tree;
  he_View(e)->harvestScript = -1;
}
/* 0x55d5c0, the run handler of the harvest event, by its stage (the jump table 0x55dbc0 after the code): the
   building, its plant and the worker (HEEVENT.harvest); a missing plant or one another event holds (fallId)
   lets the worker leave the building's group (0x524260) and frees the record. Stage 0 waits for the plant message slot
   (the port's: none), then where this machine shows the building's scene plays the cutscene
   "Ernten_start_<tree>" ("%slocations/<type>/<script>_<type>.esc" at the spot "sp_<worker>", the worker's scene
   character runs it; harvestScript is each machine's own, he.h HEEVENTVIEW), else drops the slot; due in a
   second. Stage 1: due in the plant's state x the goods' work time / 4 minutes. Stage 2 stops the script and plays
   "Ernten_end_<tree>"; due in ten minutes. Stage 3 clears the plant (cm_SetPlant), sells the yield 1 << (state - 1)
   of the goods into the store object 0x2a (0x4c4880), posts the next harvest order (message 0x28, ai_SendJobOrders'
   kind) for the first plant of the same tree at the same or a later state within the tree's reach, lets the worker
   go and frees the record.
   Stages -2 / -1 put the plant back under the event's id and free the record. The case -2 / -1 body and the shared
   tails lie after the last case (0x55db60 ..), the jump table after them: one function, 0x55d5c0 .. 0x55dbd8. */

void he_RunHarvest(HEEVENT *e) {
  AIBLD *b;
  AICHAR *c;
  PLANT *pl, *plants, *ripe;
  PLANT cut;
  G15TREE *t;
  const AIBLDPROTO *bt;
  EVTSCRIPT *sc;
  AIOBJ *store;
  const AIOBJPROTO *g;
  struct CHARACTER *ch;

  int i, size;
  char spot[0x40];
  char path[0x80];
  char name[0x80];

  b = gm_BuildQuery(1, 1, e->harvest.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  plants = veg_Plants(b);
  pl = veg_FindPlantId(plants, e->harvest.plant);
  c = gm_FindChar(e->harvest.worker);
  if (pl == 0 || c == 0 || (pl->fallId != -1 && pl->fallId != e->id)) {
    if (c != 0)
      he_ErrandMoveOut(e, c);
    he_FreeEvent(e);
    return;
  }
  ch = AI_SCENE(c);
  t = veg_FindType(pl->tree);
  switch (e->stage) {
    AIMSG m;

  case 0:
    if (d3_CurrentScene == init_BuildingSceneUniverse(b)) {
      struct VFSDIR *dir;
      bt = &ai_BldProtos[b->type];
      sprintf(name, "Ernten_start_%s", t->name);
      sprintf(path, "%slocations/%s/%s_%s.esc", evt_Path, bt->name, name,
              bt->name);
      if (vfs_FindFile(path, vfs_Root, &dir) != 0 &&
          (sc = evt_LoadScript(path)) != 0) {
        sprintf(spot, "sp_%i", e->harvest.worker);
        evt_RunScriptArgs(sc, 3, spot, *veg_Model(pl), pl->growth / t->states);
        sc->character = ch;
        ch_Puppet(ch)->scriptId = sc->id;
        he_View(e)->harvestScript = sc->id;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    e->stage++;
    break;
  case 1:
    g = (&ai_ObjProtos[pl->tree]);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, (int)(pl->growth * g->workTime * 0.25), 0);
    e->stage++;
    return;
  case 2:
    if (he_View(e)->harvestScript != -1)
      evt_Stop(evt_FindById(he_View(e)->harvestScript));
    if (d3_CurrentScene == init_BuildingSceneUniverse(b)) {
      struct VFSDIR *dir;
      bt = &ai_BldProtos[b->type];
      sprintf(name, "Ernten_end_%s", t->name);
      sprintf(path, "%slocations/%s/%s_%s.esc", evt_Path, bt->name, name,
              bt->name);
      if (vfs_FindFile(path, vfs_Root, &dir) != 0 &&
          (sc = evt_LoadScript(path)) != 0) {
        sprintf(spot, "sp_%i", e->harvest.worker);
        evt_RunScriptArgs(sc, 3, spot, *veg_Model(pl), pl->growth / t->states);
        sc->character = ch;
        ch_Puppet(ch)->scriptId = sc->id;
        he_View(e)->harvestScript = sc->id;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    e->stage++;
    return;
  case 3:
    /* The original's clear was a message applied after this stage: the yield and the next plant's search read the
       plant as it was. Applied in place, the clear leaves state -1 and type 0. */
    cut = *pl;
    pl = &cut;
    cm_SetPlant(e->harvest.building, pl->x, pl->z, 0, 0, -1);
    store = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_LAGERFLAECHE, 6);
    if (store != 0)
      cm_SendExSellObject(store->objId, -1, pl->tree, 1 << (pl->growth - 1),
                          ai_TownSlot, 0);
    ripe = 0;
    for (i = 0; i < 0x40; i++) {
      if (plants[i].growth != -1 && plants[i].id != e->harvest.plant &&
          plants[i].growth >= pl->growth && pl->tree == plants[i].tree &&
          pl->x < t->size + plants[i].x + 2 &&
          pl->x > plants[i].x - (size = t->size) - 2 &&
          pl->z < size + plants[i].z + 2 && pl->z > plants[i].z - size - 2) {
        ripe = &plants[i];
        break;
      }
    }
    if (ripe != 0) {
      i = ripe->id;
      memset(&m, 0, sizeof(m));
      m.type = HE_ERNTEN;
      m.to = ai_Chars[e->charId].netId;
      m.nIds = 1;
      m.fromId = b->id;
      m.time = ai_Clock;
      m.arg[0] = b->id;
      m.reserved14 = 0;
      m.arg[3] = i;
      m.arg[1] = e->harvest.worker;
      m.flags = 1;
      cm_SendLongMessage(&m);
    }
    he_ErrandMoveOut(e, c);
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    cm_SetPlant(e->harvest.building, pl->x, pl->z, pl->tree, 0, e->id);
    he_FreeEvent(e);
    return;
  }
}
/* 0x55dbe0, the run handler of the dismissal event 0x31 ("Entlassen"): stages -2 / -1 free the record, a later stage
   leaves it. At stage 0 the worker HEEVENT.dismissal.worker (missing or dead: stage -1) loses its building
   (AICHAR.workplace is sent as 0); its opinion of the building's owner drops to -30 at most (cm_SendRelations by
   -30 - the opinion when that is above -30, else by 0). The worker is cleared and halted and sent home
   (gm_CharacterHome: to its home object, else into the building); the record is freed.
   The port's: a shared kind, run in the events' region on every machine: its sends in place, so the building is the
   one the worker had before his field cleared it */
void he_RunDismissal(HEEVENT *ev) {
  HEEVENT *d = ev;
  AICHAR *c;
  AIBLD *b;
  int drop = 0;
  int homeBld, homeObj;

  switch (ev->stage) {
  case -2:
  case -1:
    he_FreeEvent(ev);
    break;
  case 0:
    c = gm_FindChar(d->dismissal.worker);
    if (c == 0 || c->lifeState == 0) {
      ev->stage = -1;
      return;
    }
    drop = 0;
    if ((b = ai_BuildingOf(c->workplace)) != 0) {
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldValue(4, 1, (char *)&c->workplace - cm_FieldObject, &drop);
      cm_SendFieldValues();
      if (gm_Opinion(b->owner, c->id) > -30)
        drop = -30 - gm_Opinion(b->owner, c->id);
      cm_SendRelations(ai_Chars[b->owner].netId, c->netId, drop, 1);
    }
    cm_SendCharClear(c->netId, 0, 0);
    cm_SendCharHalt(c->netId);
    if (gm_CharacterHome(c, &homeBld, &homeObj) != 0) {
      if (homeObj != -1)
        cm_SendChrGotoBuilding(c->netId, homeBld, homeObj, 0, 0, "Entlassen");
      else
        cm_SendChrGotoBuilding(c->netId, homeBld, -1, 0, 1, "Entlassen");
    }
    he_FreeEvent(ev);
    break;
  }
}

/* 0x55dd70, the allocation handler of the event type 0x32 (the promotion, its run handler 0x55de30): when another
   record of the type 0x32 is already running for the same figure (HEEVENT.promotion.character) this one is freed; else
   the due clock is now + 1 second and a figure that does not exist frees the record; a record with the option bit 2
   sends the standing / 4 / AI_STANDING_PROMOTION to the figure. The port's: a shared kind, its alloc in the events'
   region on every machine, the field in place */

void he_AllocPromotion(HEEVENT *j) {
  HEEVENT *e;
  AICHAR *p;

  for (e = he_FindEvent(1, 0, HE_BEFOERDERN); e != 0; e = he_NextEvent()) {
    if (e != j && j->promotion.character == e->promotion.character) {
      he_FreeEvent(j);
      return;
    }
  }
  j->end = ai_Clock;
  gm_AddTime(&j->end, 0, 0, 1);
  p = gm_FindChar(j->promotion.character);
  if (p == 0) {
    he_FreeEvent(j);
    return;
  }
  cm_SendSetField(p->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_PROMOTION, 0);
}
/* 0x55de30, the run handler of the promotion event 0x32 (its alloc handler he_AllocPromotion), by its stage (the jump
   table 0x55e168 after the code); it waits for the event's send slot, needs the character HEEVENT.promotion.character
   (missing: freed) and, while the character's model stands in a building, that it is the event's building HEEVENT.from.
   Stage 0: with the option 2 the old rank is dropped (gm_DropRank, which the port applies in place). Stage 1 (not with
   the option 4): once the drop is sent the event is posted (cm_SendExSetHE 2). Stage 2 stops the script the scene
   character runs. Stage 3, once it runs none: the scene character is made anew in its scene at its place and angles
   (gm_CreateCharModel, keeping its groups and the object in its right hand) and plays "Effekte/befoerdern.esc" there.
   Stages 2 / 3 without a scene character and 3 / -2 / -1 end the event: with the option 2 AI_STANDING_PROMOTION is
   cleared again, the record is freed. The port's: a shared kind, run in the events' region on every machine: the rank
   drop, the post and the field in place, no wait for their slots. The script stage 3 waited for is each machine's
   display, whose "exit" function the stop of stage 2 ran (evt.c evt_Stop): one still running is stopped for good, so
   that every machine makes the model anew in the same run */
void he_RunPromotion(HEEVENT *e) {
  AICHAR *c;
  AIBLD *b;
  struct CHARACTER *ch;
  EVTSCRIPT *sc;
  char *s, *d;
  int group, scriptGroup;
  D3VECTOR4 pos;
  D3VECTOR4 rot;

  c = gm_FindChar(e->promotion.character);
  if (c == 0) {
    he_FreeEvent(e);
    return;
  }
  if (AI_SCENE(c) != 0 && (b = gm_FindBuildingById(e->fromId)) != 0 &&
      AI_SCENE(c)->group != b->id)
    return;
  switch (e->stage) {
  case 0:
    gm_DropRank(c);
    e->stage++;
    return;
  case 1:
    cm_SendExSetHE(2, e);
    return;
  case 2:
    if (AI_SCENE(c) == 0) {
      cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_PROMOTION);
      he_FreeEvent(e);
      return;
    }
    if (ch_Puppet(AI_SCENE(c))->scriptId != -1)
      evt_Stop(evt_FindById(ch_Puppet(AI_SCENE(c))->scriptId));
    e->stage++;
    return;
  case 3:
    if (AI_SCENE(c) != 0 && ch_Puppet(AI_SCENE(c))->scriptId != -1)
      evt_Stop(evt_FindById(ch_Puppet(AI_SCENE(c))->scriptId));
    if (AI_SCENE(c) != 0) {
      int saved = d3_CurrentScene;
      int scene = d3t_SceneIndex(ch_Scene(AI_SCENE(c)));
      char hand[0x80] = "";

      d3if_SelectScene(scene, 1);
      ch = AI_SCENE(c);
      pos.x = ch_Pos(ch)->x;
      pos.y = ch_Pos(ch)->y;
      pos.z = ch_Pos(ch)->z;
      rot.x = ch_Rot(ch)->x;
      rot.y = ch_Rot(ch)->y;
      rot.z = ch_Rot(ch)->z;
      group = ch->group;
      scriptGroup = ch->scriptGroup;
      s = ch->handObject;
      d = hand;
      while ((*d++ = *s++) != 0)
        ;
      ch_Delete(ch);
      AI_SCENE(c) = 0;
      c->ownName[0] = 0;
      AI_SCENE(c) = gm_CreateCharModel(c, scene, &pos.v, &rot.v, 0, 0);
      gm_TakeOwnName(c);
      if (AI_SCENE(c) != 0) {
        AI_SCENE(c)->group = group;
        AI_SCENE(c)->scriptGroup = scriptGroup;
        if (hand[0] != 0)
          ch_SetHandObject(AI_SCENE(c), 2, hand);
        sc = evt_Load("Effekte/befoerdern.esc");
        if (sc != 0) {
          evt_RunScriptArgs(sc, 5, (int)pos.x, (int)pos.y, (int)pos.z, 0x28,
                            0xb4);
          if (scriptGroup != -1)
            sc->group = scriptGroup;
          else
            sc->group = group;
          sc->ownScene = 1;
        }
      }
      d3if_SelectScene(saved, 1);
    }
    cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_PROMOTION);
    he_FreeEvent(e);
    return;
  case -2:
  case -1:
    cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_PROMOTION);
    he_FreeEvent(e);
    return;
  }
}
/* 0x55e180, the allocation handler of the event 0x33 (a worker quits, he_RunWorkerQuits): the character
   HEEVENT.workerQuits.character must exist and not be kind 0x14, else the record is freed; the due clock is the start
   clock */

void he_AllocWorkerQuits(HEEVENT *ev) {
  AICHAR *c;

  c = gm_FindChar(ev->workerQuits.character);
  if (c != 0 && c->kind != AICHAR_UNDEAD) {
    ev->end = ev->start;
    return;
  }
  he_FreeEvent(ev);
}
/* 0x55e1d0, the run handler of the event 0x33 (its alloc handler he_AllocWorkerQuits), a worker who quits: stages -2 / -1 free
   the record, a later stage leaves it. At stage 0 the character HEEVENT.workerQuits.character must still work in a
   building (AICHAR.workplace) whose owner it likes -26 or less (gm_Opinion), else the record is freed. It is cleared
   and halted, loses its building (AICHAR.workplace sent as 0) and is sent home (gm_CharacterHome: to its home object,
   else into the building; the walk tag "Entlassen"); its opinion of the owner drops by 5 and the owner gets the message
   box 0x1bac (the character, the building; 0x5f2, quick jump to the building's main object, "_NACHRICHTEN_HS_01"); the
   record is freed. The port's: a shared kind, run in the events' region on every machine: its sends in place, so the
   building is the one the worker had before his field cleared it, its news a notice */
void he_RunWorkerQuits(HEEVENT *ev) {
  AICHAR *c;
  AIBLD *b;
  AIOBJ *o;
  int v = 0;
  int homeBld, homeObj;
  char text[0x400];

  switch (ev->stage) {
  case -2:
  case -1:
    he_FreeEvent(ev);
    break;
  case 0:
    c = gm_FindChar(ev->workerQuits.character);
    if (c == 0 || (b = ai_BuildingOf(c->workplace)) == 0 || gm_Opinion(b->owner, c->id) > -26) {
      he_FreeEvent(ev);
      return;
    }
    cm_SendCharClear(c->netId, 0, 0);
    cm_SendCharHalt(c->netId);
    cm_BeginFieldBlock(c, c->netId);
    cm_AddFieldValue(4, 1, (char *)&c->workplace - cm_FieldObject, &v);
    cm_SendFieldValues();
    if (gm_CharacterHome(c, &homeBld, &homeObj) != 0) {
      if (homeObj != -1)
        cm_SendChrGotoBuilding(c->netId, homeBld, homeObj, 0, 0, "Entlassen");
      else
        cm_SendChrGotoBuilding(c->netId, homeBld, -1, 0, 1, "Entlassen");
    }
    v = -5;
    cm_SendRelations(ai_Chars[b->owner].netId, c->netId, v, 1);
    o = gm_BuildingMainObject(b);
    txt_Format(text, TXT_NEV_ARBEITER_MINUS, c->id, b);
    he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5f2, b->id, o->objId, 0, "_NACHRICHTEN_HS_01");
    he_FreeEvent(ev);
    break;
  }
}
/* 0x55e3d0, the run handler of the event 0x34 (its alloc handler he_AllocDueIsStart), a worker who steals: stages -2 / -1 free
   the record, a later stage leaves it. At stage 0 the character HEEVENT.workerTheft.character must work in a building
   (AICHAR.workplace) whose owner it likes -26 or less (gm_Opinion), else the record is freed. One good of the
   building's store (the object 0x2a, else 0x116; up to 0x20 goods of its list) is picked at random and taken out of the
   store (cm_SendExSellObject to nobody, one piece); the event character gets the message box 0x1bb9 (the building, the
   good's name 0x9a8 + 2 * good, its price; 0x5f2, quick jump to the building's main object, "_NACHRICHTEN_HS_09");
   the record is freed (reasoned: a theft, from the dislike and the good leaving the store unpaid).
   The port's: a shared kind, run in the events' region on every machine: the pick from the events' stream, the sale
   in place, the news a notice */
void he_RunWorkerTheft(HEEVENT *e) {
  AICHAR *c;
  AIBLD *b;
  AIOBJ *store, *o, *g;
  AIOBJ *goods[0x20];
  int n, price;
  char text[0x400];

  switch (e->stage) {
  case -2:
  case -1:
    he_FreeEvent(e);
    break;
  case 0:
    c = gm_FindChar(e->workerTheft.character);
    if (c == 0 || (b = ai_BuildingOf(c->workplace)) == 0 || gm_Opinion(b->owner, c->id) > -26) {
      he_FreeEvent(e);
      return;
    }
    store = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
    if (store == 0)
      store = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    o = gm_BuildingMainObject(b);
    if (store != 0) {
      n = 0;
      memset(goods, 0, sizeof(goods));
      for (g = gm_Query(AI_OBJ_LINKS(store)->list, 1, 5); g != 0; g = gm_QueryNext())
        goods[n++] = g;
      if (n != 0 && (g = goods[util_Random(n)]) != 0) {
        price = (int)gm_GoodsPrice(g->proto, ai_TownSlot);
        cm_SendExSellObject(-1, store->objId, g->proto, 1, ai_TownSlot, 0);
        txt_Format(text, TXT_NEV_ARBEITER_DIEBSTAHL, ai_BuildingOf(c->workplace),
                   TXT_OBJ_KEIN_OBJEKT_NAME + 2 * g->proto,
                   price);
        he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5f2, b->id, o->objId, 0, "_NACHRICHTEN_HS_09");
      }
    }
    he_FreeEvent(e);
    break;
  }
}
/* 0x55e5c0, the allocation handler of the event 0x38 (he_RunCarousal): the due clock is the game clock plus 4 hours */

void he_AllocCarousal(HEEVENT *ev) {
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, 4, 0, 0);
}
/* 0x55e600, the run handler of the event 0x38 (its alloc handler he_AllocCarousal makes it due in 4 hours): stages -2 / -1
   free the record, a later stage leaves it. At stage 0 the building HEEVENT.from (none: freed) is looked up and the
   opinion every character working there (AICHAR.workplace) has of the event character changes by 20 times
   HEEVENT.carousal.spent / gm_PlayerFactor (1000, the own player); an event character of the kind 6 / 7 (a player) gets
   the message box 0x19ab (the building; 0x5ec, quick jump to it); the record is freed. The port's: a shared kind, run
   in the events' region on every machine: its sends in place, its news a notice */
void he_RunCarousal(HEEVENT *e) {
  HEEVENT *x = e;
  AIBLD *b;
  int i, d;
  char text[0x100];

  switch (e->stage) {
  case -2:
  case -1:
    he_FreeEvent(e);
    break;
  case 0:
    b = gm_BuildQuery(1, 1, e->fromId);
    if (b == 0) {
      he_FreeEvent(e);
      return;
    }
    d = x->carousal.spent / gm_PlayerFactor(1000, ai_TownSlot) * 20;
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].id != 0xffff && ai_BuildingOf(ai_Chars[i].workplace) == b)
        cm_SendRelations(ai_Chars[e->charId].netId, ai_Chars[i].netId, d, 0);
    }
    if (ai_IsHuman(&ai_Chars[e->charId])) {
      txt_Format(text, TXT_MN_GELAGE_EVENT, b);
      he_NoticeQuickjump(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5ec, b->id, -1, 0, (char *)0);
    }
    he_FreeEvent(e);
    break;
  }
}
/* whether the bribe e still asks its human: the asked jailer a human still in the game */
static int he_BribeJailerHolds(HEEVENT *e, AICHAR *jailer) {
  return jailer != 0 && e->charId == jailer->id && ai_IsHuman(jailer) && !ai_HumanLeft(jailer);
}

/* 0x55e730's stage 0, the window of the bribe 0x39 (he.h HEWINDOW): "Berufe\Messagebox_Meisterpruefung" with the
   request 0x19b2 */
static void he_BribeJailerWindow(HEEVENT *e) {
  HEEVENT *x = e;
  AICHAR *held = gm_FindChar(x->bribe.held);

  if (held == 0)
    return;
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  io_PrintText(TXT_MN_KERKER_BESTECHEN_EVENT_MEISTER, held->id, x->bribe.amount, held->id, held->id);
}

/* the bribe taken: the held character is told 0x19b3 (the jailer) and freed of his held rounds */
static void he_TakeBribe(AICHAR *held, AICHAR *jailer) {
  char text[0x100];

  txt_Format(text, TXT_MN_KERKER_BESTECHEN_EVENT_ANTWORT, jailer->id);
  he_Notice(held->netId, held->netId, text, 0, 0x5fa, 0);
  cm_SendHeldRounds(held->netId, -held->heldRounds, 0);
}

/* the bribe refused: the held character is told 0x19b4 (the jailer, the amount) */
static void he_RefuseBribe(HEEVENT *e, AICHAR *held, AICHAR *jailer) {
  HEEVENT *x = e;
  char text[0x100];

  txt_Format(text, TXT_MN_KERKER_BESTECHEN_EVENT_ANTWORT + 1, jailer->id, x->bribe.amount);
  he_Notice(held->netId, held->netId, text, 0, 0x5fa, 0);
}

/* 0x55e730, the run handler of the event 0x39 (HEEVENT.bribe, its alloc handler he_AllocBribeOrRansom): the held
   character and the jailer (gm_FindChar; either gone: the record is freed). A jailer that is no player (kind 6 / 7)
   waits for the due time and then decides (stage 2); stages -2 / -1 close the slot and free the record. Stage 0 opens
   "Berufe\Messagebox_Meisterpruefung" (0x5ec) and prints the request 0x19b2 (the held character, the amount);
   stage 1 reads the answer: yes tells the held character 0x19b3 (the jailer) and frees it (message 0x5b takes its
   held rounds back), no tells it 0x19b4 (the jailer, the amount). Stage 2 pays by gm_LikingChance (the amount
   against 16000 per held round): paid as yes, refused as no and the jailer's opinion of the held character changes
   (cm_SendRelations 10, 1).
   The port's: a shared question (he.h HE_QUESTION_ASKING) to a human jailer, its window he_BribeJailerWindow, its
   click the command event_answer; this handler runs in the events' region on every machine: the record asks while
   it holds (he_BribeJailerHolds), yes frees the held character, no refuses, another click ends it unsaid as the
   original's did; its draw from the events' stream, its sends in place, its news notices */
void he_RunBribeJailer(HEEVENT *e) {
  HEEVENT *x = e;
  AICHAR *held, *jailer;

  held = gm_FindChar(x->bribe.held);
  jailer = gm_FindChar(x->bribe.jailer);
  if (held == 0 || jailer == 0) {
    he_FreeEvent(e);
    return;
  }
  if (!ai_IsHuman(jailer)) {
    if (gm_CompareTime(&e->end, &ai_Clock) > 0)
      return;
    e->stage = 2;
  }
  switch (e->stage) {
  case 0:
    if (he_BribeJailerHolds(e, jailer))
      he_AskQuestion(e, 0);
    else
      he_FreeEvent(e);
    return;
  case HE_QUESTION_ASKING:
    if (he_BribeJailerHolds(e, jailer)) {
      e->end = ai_Clock;
      return;
    }
    he_FreeEvent(e);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    he_TakeBribe(held, jailer);
    he_FreeEvent(e);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    he_RefuseBribe(e, held, jailer);
    he_FreeEvent(e);
    return;
  case 2:
    if (gm_LikingChance(held->id, jailer->id, x->bribe.amount, held->heldRounds * 16000) != 0)
      he_TakeBribe(held, jailer);
    else {
      he_RefuseBribe(e, held, jailer);
      cm_SendRelations(held->netId, jailer->netId, 10, 1);
    }
    he_FreeEvent(e);
    return;
  default:
    he_FreeEvent(e);
    return;
  }
}

/* 0x55e9d0, the allocation handler of the daily routine event 0x3a (he_PostEvent3a posts it at the start of the day):
   next = 0, the start and end clocks are now, the end clock set to 6:15 (gm_SetTime) */
void he_AllocRoutine(HEEVENT *ev) {
  HEEVENT *r = ev;

  r->routine.next = 0;
  gm_ClockSeason(&ai_Clock);
  ev->end = ai_Clock;
  ev->start = ai_Clock;
  gm_SetTime(&ev->end, 6, 0xf, 0);
}
/* 0x55ea60, where the character `p` works: 1 with *bldId its current building's id and *contact the object to go
   to there (-1: none), 0 when it is not at work now: no character, the kinds 0xd / 0xe, no building or model, a busy
   job kind (0x3f, 0x40, 0x48, 0x3c, 0x49, 0x44, 0x62, 0x61, 0x65, 0x64, 0x14, 0x75, 0x1a, 0x18, 0xa1) or held
   (AICHAR.heldRounds). On a country site (gm_IsCountrySite) the contact is the object 0x37 (the job kinds 3 / 8 / 9) or 0xfd of
   the building's objects, none when it is of the type 0xfd; 0 when the model's script group is that object.
   Elsewhere 0 when the model was sent to this building already, else the contact is the building's main object */
int he_FigureContact(const AICHAR *p, int *bldId, int *contact) {
  int id = -1;
  AIOBJ *o;
  unsigned char kind;

  if (p == 0 || p->kind == AICHAR_SPAWNED || p->kind == AICHAR_SPAWN_CARRIER || ai_BuildingOf(p->workplace) == 0 ||
      AI_SCENE(p) == 0)
    return 0;
  kind = p->jobKind;
  if (kind == HE_EINBRUCH || kind == HE_GEB_SPIONAGE || kind == HE_UEBERFALL || kind == HE_ENTFUEHREN ||
      kind == HE_ANGRIFF || kind == HE_RAZZIA || kind == HE_SCHUTZGELD || kind == HE_TASCHENDIEB ||
      kind == HE_UMLAND_PATROL || kind == HE_BETRIEBS_PRUEFUNG || kind == HE_KRAEUTER_SAMMELN || kind == HE_RAUBZUG ||
      kind == HE_PRUEGEL || kind == HE_SPIONAGE || kind == HE_GAUKLER_VORSTELLUNG)
    return 0;
  if (p->heldRounds != 0)
    return 0;
  if (gm_IsCountrySite(ai_BuildingOf(p->workplace)) == 0) {
    if (AI_SCENE(p)->group == ai_BuildingOf(p->workplace)->id)
      return 0;
    o = gm_BuildingMainObject(ai_BuildingOf(p->workplace));
    if (o == 0)
      return 0;
  } else {
    if (p->jobKind == HE_ABBAU || p->jobKind == HE_VORKOMMEN_SUCHEN || p->jobKind == HE_NEUE_VORKOMMEN_SUCHEN)
      o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(p->workplace)), 1, 0, ob_MINENSTOLLEN);
    else
      o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(p->workplace)), 1, 0, ob_AUSSEN_RAUM);
    if (o == 0)
      goto done;
    if (o->objId == AI_SCENE(p)->scriptGroup)
      return 0;
    if (o->proto == ob_AUSSEN_RAUM)
      goto done;
  }
  id = o->objId;
done: /* no contact object: -1 */
  *bldId = ai_BuildingOf(p->workplace)->id;
  *contact = id;
  return 1;
}
/* 0x55eba0, where the character `p` is to be found: 1 with *bldId the building, *objId the object there (-1: none)
   and, for a `scene` pointer, the scene to show (init_BuildingSceneUniverse for a home, init_ObjectSceneUniverse for
   the object, else -1); 0 for the kinds 0xd / 0xe and, in a building, for the building kinds 4, 0x10, 0x13, 0x1d,
   0x1e, the busy job kinds (as he_FigureContact) or held (AICHAR.heldRounds). Without an own building (residence) the
   place is its home (gm_CharacterHome; the scene 0 when neither applies). In a home building the object is 0x2c (else
   0x109; none: 0); otherwise its own building residence and its home object (gm_HomeObject), unless it is in a home */
int he_FindFigurePlace(const AICHAR *p, int *bldId, int *objId, int *scene) {
  AIOBJ *o = 0;
  AIBLD *b = 0;
  int id = -1;
  unsigned char k;
  AIBLD *home;
  const AIBLDPROTO *bt;

  if (p->kind == AICHAR_SPAWNED || p->kind == AICHAR_SPAWN_CARRIER)
    return 0;
  if (ai_BuildingOf(p->workplace) != 0) {
    bt = &ai_BldProtos[ai_BuildingOf(p->workplace)->type];
    if (bt->kind == gt_DIEBESGILDE || bt->kind == gt_RAEUBERLAGER || bt->kind == gt_STADTWACHE ||
        bt->kind == gt_FRIEDHOF || bt->kind == gt_DOMIZIL)
      return 0;
    k = p->jobKind;
    if (k == HE_EINBRUCH || k == HE_GEB_SPIONAGE || k == HE_UEBERFALL || k == HE_ENTFUEHREN || k == HE_ANGRIFF ||
        k == HE_RAZZIA || k == HE_SCHUTZGELD || k == HE_TASCHENDIEB || k == HE_UMLAND_PATROL || k == HE_BETRIEBS_PRUEFUNG ||
        k == HE_KRAEUTER_SAMMELN || k == HE_RAUBZUG || k == HE_PRUEGEL || k == HE_SPIONAGE || k == HE_GAUKLER_VORSTELLUNG)
      return 0;
    if (p->heldRounds != 0)
      return 0;
  }
  if (ai_BuildingOf(p->residence) == 0) {
    home = gm_CharacterHome(p, bldId, objId);
    if (home == 0)
      return 0;
    if (scene != 0) {
      o = gm_FindObjectInst(*objId);
      if (gm_IsCountrySite(home) != 0) {
        *scene = init_BuildingSceneUniverse(home);
        return 1;
      }
      if (o != 0) {
        *scene = init_ObjectSceneUniverse(o);
        return 1;
      }
      *scene = 0;
      return 1;
    }
  } else {
    if (ai_BuildingOf(p->workplace) != 0 && gm_IsCountrySite(ai_BuildingOf(p->workplace)) != 0) {
      o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(p->workplace)), 1, 0, ob_ARBEITERHUETTE);
      if (o == 0) {
        o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(p->workplace)), 1, 0, ob_RAEUBERZELT);
        if (o == 0)
          return 0;
      }
      b = ai_BuildingOf(p->workplace);
    }
    if (o == 0 && ai_BuildingOf(p->residence) != 0 && (ai_BuildingOf(p->workplace) == 0 ||
                                                       gm_IsCountrySite(ai_BuildingOf(p->workplace)) == 0)) {
      o = gm_HomeObject(ai_BuildingOf(p->residence));
      b = ai_BuildingOf(p->residence);
    }
    if (b == 0)
      return 0;
    if (o != 0)
      id = o->objId;
    if (scene != 0) {
      if (gm_IsCountrySite(b) != 0)
        *scene = init_BuildingSceneUniverse(b);
      else if (o != 0)
        *scene = init_ObjectSceneUniverse(o);
      else
        *scene = -1;
    }
    *bldId = b->id;
    *objId = id;
  }
  return 1;
}

/* 0x55ee40, picks one of the `n` buildings `blds` for the character `c` (the inns of he_StepWalk's walk):
   each one not AIBLD_FL_UNBUILT, with a 3D object and the character's own building (residence) placed, scores
   1 - its distance to that building / the largest such distance (at least 0.01) plus 0.0125 times its skill 9
   (gm_BuildingSkill); the best one (the first when none beats -1) gives *bldId its id and *objId its object 0x120's
   id; 1 when that building has a 3D object. The original scored the others from an uninitialized distance, which
   differs between machines; the port gives them no distance's share */
int he_PickNearBuilding(AICHAR *c, int n, AIBLD **blds, int *bldId,
                        int *objId) {
  float maxDist = 0.01f;
  float best = -1.0f;
  float score[0x20];
  float dx, dy, dz, d;
  D3OBJECT *a, *h;
  AIOBJ *o;
  int i, pick = 0;

  for (i = 0; i < n; i++) {
    score[i] = -1.0f;
    if ((blds[i]->marks & AIBLD_FL_UNBUILT) == 0 && AI_BLD_VIEW(blds[i])->object != 0 &&
        ai_BuildingOf(c->residence) != 0 && AI_BLD_VIEW(ai_BuildingOf(c->residence))->object != 0) {
      a = AI_BLD_VIEW(blds[i])->object;
      h = AI_BLD_VIEW(ai_BuildingOf(c->residence))->object;
      dx = a->pos.x - h->pos.x;
      dy = a->pos.y - h->pos.y;
      dz = a->pos.z - h->pos.z;
      d = (float)sqrt(dx * dx + dy * dy + dz * dz);
      score[i] = d;
      if (d > maxDist)
        maxDist = d;
    }
  }
  for (i = 0; i < n; i++) {
    score[i] = (float)(gm_BuildingSkill(blds[i], 9, 1) * 0.0125 +
                       (score[i] < 0.0f ? 0.0f : 1.0f - score[i] / maxDist));
    if (best < score[i]) {
      best = score[i];
      pick = i;
    }
  }
  o = gm_Query(AI_BLD_OBJECTS(blds[pick]), 1, 0, ob_WIRTSHAUS_ARBEITSRAUM);
  *bldId = blds[pick]->id;
  *objId = o->objId;
  return AI_BLD_VIEW(blds[pick])->object != 0;
}
/* 0x55efc0, the run handler of the daily routine event 0x3a (HEEVENT.routine, its alloc handler he_AllocRoutine):
   stages -2 / -1 free the record. Every character with a job or a title, a building and a model counts.
   Stage 0, the morning: the first character not yet sent (AI_DEED_SENT_TO_WORK) whose workplace (he_FigureContact)
   is not where it was sent last is sent to work: into a home or a building without a 3D object it moves at once
   ("dummy_EINGANG"), else, unless its building's owner is a player (kind 6 / 7) or 0x20 characters are in the scene,
   it walks there ("Go to work") once the hour is one before the day start (gm_DayStartHours) or it is 7000 or less
   away; a sent one makes the event due in 5 minutes. From the day start every remaining one moves at once; then the
   event is due at the day end (gm_DayEndHours) in stage 1.
   Stage 1, the evening (the day it started only, not with the game flag 0x80): of up to 0x20 inns with an owner and
   a 3D object, the characters not at their place (he_FindFigurePlace; buildings of the kinds 4, 0x10, 0x13 do not
   count) and not yet sent home (bit 0x800) leave: those of the players' buildings all, then the first other one;
   a rich one (goods worth over 3200) goes to an inn half the time (he_PickNearBuilding, "Go to wirtshaus"), else
   home ("Go home"; up to 0x40 of the players'); with any sent, the event is due in 5 minutes. Two hours past the day
   end every remaining one with an own building moves at once (to the inn, its place or the door "dummy_TUER") and
   the record is freed. The port's: the town's record runs on every machine (he.c he_MakeTownDay), its sends and the
   "sent to work" mark in place, where the original's ran on the day master's machine */
void he_RunRoutine(HEEVENT *ev) {
  HEEVENT *r = ev;
  AICHAR *c;
  AIBLD *b;
  AIBLD *inns[0x20];
  const AIBLDPROTO *bt;
  D3VECTOR4 from, to;
  float dx, dy, dz, dist;
  int count = 0;
  int season, i, n;
  /* the port's: the characters this call sent home. The original set AI_DEED_SENT_HOME on its own copy ahead of
     the message, so the master's state differed from the others' until it arrived; now only the message sets it,
     and this keeps the last loop from sending one of the first loops' characters again */
  unsigned char sent[AI_MAX_CHARS];

  season = gm_ClockSeason(&ai_Clock);
  switch (ev->stage) {
  case -2:
    he_FreeEvent(ev);
    return;
  case -1:
    he_FreeEvent(ev);
    return;
  case 0:
    for (i = 0; i < 768 && count < 1; i++) {
      int bld, contact;

      c = &ai_Chars[i];
      if ((c->staffKind != 0 || c->professionTitle != 0) && ai_BuildingOf(c->workplace) != 0 && AI_SCENE(c) != 0 &&
          (c->roundDeeds & AI_DEED_SENT_TO_WORK) == 0 &&
          he_FigureContact(c, &bld, &contact) != 0 && bld != AI_SCENE(c)->group) {
        if (gm_IsCountrySite(ai_BuildingOf(c->workplace)) == 0 &&
            AI_BLD_VIEW(ai_BuildingOf(c->workplace))->object != 0) {
          if (!ai_IsHuman(&ai_Chars[ai_BuildingOf(c->workplace)->owner]) && ch_CountVisibleInTown() < 0x20) {
            b = gm_FindBuildingById(AI_SCENE(c)->group);
            dist = 0.0f;
            if (b != 0 && AI_BLD_VIEW(b)->object != 0) {
              d3_PointToWorld(AI_BLD_VIEW(ai_BuildingOf(c->workplace))->object,
                              &AI_BLD_VIEW(ai_BuildingOf(c->workplace))->object->pos, &from.v);
              d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &to.v);
              dx = from.x - to.x;
              dy = from.y - to.y;
              dz = from.z - to.z;
              dist = (float)sqrt(dx * dx + dy * dy + dz * dz);
            }
            if (dist < 7000.0f &&
                (float)ai_Clock.hour < gm_DayStartHours[season] - 1.0f) {
              cm_SendCharHalt(c->netId);
              cm_SendChrGotoBuilding(c->netId, bld, contact, 0, 0,
                                     "Go to work");
              c->roundDeeds |= AI_DEED_SENT_TO_WORK;
              count++;
            }
          }
        } else {
          cm_SendCharHalt(c->netId);
          cm_RequestChrMoveToUniverse(c->netId, bld, contact, "dummy_EINGANG");
          cm_RequestChrMove(c->netId, bld, contact, "");
          c->roundDeeds |= AI_DEED_SENT_TO_WORK;
        }
        r->routine.next = i;
      }
    }
    if (count != 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 5, 0);
    }
    if ((float)ai_Clock.hour >= gm_DayStartHours[season]) {
      for (i = 0; i < 768; i++) {
        int bld, contact;

        if ((ai_Chars[i].staffKind != 0 || ai_Chars[i].professionTitle != 0) &&
            ai_BuildingOf(ai_Chars[i].workplace) != 0 && AI_SCENE(&ai_Chars[i]) != 0 &&
            (ai_Chars[i].roundDeeds & AI_DEED_SENT_TO_WORK) == 0 &&
            he_FigureContact(&ai_Chars[i], &contact, &bld) != 0 &&
            contact != AI_SCENE(&ai_Chars[i])->group) {
          cm_SendCharHalt(ai_Chars[i].netId);
          cm_RequestChrMoveToUniverse(ai_Chars[i].netId, contact, bld,
                                      "dummy_EINGANG");
          cm_RequestChrMove(ai_Chars[i].netId, contact, bld, "");
          ai_Chars[i].roundDeeds |= AI_DEED_SENT_TO_WORK;
        }
      }
      ev->end = ai_Clock;
      gm_SetTime(&ev->end, (unsigned char)gm_DayEndHours[season], 0, 0);
      ev->stage = 1;
      r->routine.next = 0;
    }
    return;
  case 1:
    if ((ai_GameFlags & GAME_TUTORIAL) != 0 || ai_Clock.year != ev->start.year) {
      he_FreeEvent(ev);
      return;
    }
    memset(sent, 0, sizeof(sent));
    b = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
    n = 0;
    for (; b != 0; b = gm_BuildNext()) {
      if (n >= 0x20)
        break;
      if (b->owner != 0xffff && AI_BLD_VIEW(b)->object != 0)
        inns[n++] = b;
    }
    for (i = 0; i < 768; i++) {
      int place, obj;

      c = &ai_Chars[i];
      if ((c->staffKind != 0 || c->professionTitle != 0) && ai_BuildingOf(c->workplace) != 0 && AI_SCENE(c) != 0) {
        bt = &ai_BldProtos[ai_BuildingOf(c->workplace)->type];
        if (bt->kind != gt_DIEBESGILDE && bt->kind != gt_RAEUBERLAGER && bt->kind != gt_STADTWACHE &&
            he_FindFigurePlace(c, &place, &obj, 0) != 0 &&
            (place != AI_SCENE(c)->group || obj != AI_SCENE(c)->scriptGroup) &&
            (c->roundDeeds & AI_DEED_SENT_HOME) == 0 &&
            (ai_IsHuman(&ai_Chars[ai_BuildingOf(c->workplace)->owner]))) {
          cm_SendCharHalt(c->netId);
          if (n != 0 && gm_CharCash(c) > 0xc80 &&
              (short)util_Random(2) != 0) {
            if (he_PickNearBuilding(c, n, inns, &place, &obj) != 0)
              cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0,
                                     "Go to wirtshaus");
          } else if (obj == -1) {
            cm_SendChrGotoBuilding(c->netId, place, obj, 0, 1, "Go home");
          } else if (count < 0x40) {
            cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0, "Go home");
          }
          sent[i] = 1;
          cm_SendSetField(c->netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_SENT_HOME, AI_DEED_SENT_TO_WORK);
          r->routine.next = i;
          count++;
        }
      }
    }
    for (i = 0; i < 768 && count < 1; i++) {
      int place, obj;

      c = &ai_Chars[i];
      if ((c->staffKind != 0 || c->professionTitle != 0) && ai_BuildingOf(c->workplace) != 0 && AI_SCENE(c) != 0) {
        bt = &ai_BldProtos[ai_BuildingOf(c->workplace)->type];
        if (bt->kind != gt_DIEBESGILDE && bt->kind != gt_RAEUBERLAGER && bt->kind != gt_STADTWACHE &&
            he_FindFigurePlace(c, &place, &obj, 0) != 0 &&
            (place != AI_SCENE(c)->group || obj != AI_SCENE(c)->scriptGroup) &&
            (c->roundDeeds & AI_DEED_SENT_HOME) == 0) {
          cm_SendCharHalt(c->netId);
          if (n != 0 && gm_CharCash(c) > 0xc80 &&
              (short)util_Random(2) != 0) {
            if (he_PickNearBuilding(c, n, inns, &place, &obj) != 0)
              cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0,
                                     "Go to wirtshaus");
          } else if (obj == -1) {
            cm_SendChrGotoBuilding(c->netId, place, obj, 0, 1, "Go home");
          } else {
            cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0, "Go home");
          }
          sent[i] = 1;
          cm_SendSetField(c->netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_SENT_HOME, AI_DEED_SENT_TO_WORK);
          count++;
          r->routine.next = i;
        }
      }
    }
    if (count != 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 5, 0);
    }
    if ((float)ai_Clock.hour > gm_DayEndHours[season] + 2.0f) {
      for (i = 0; i < 768; i++) {
        int bld, contact;

        if ((ai_Chars[i].staffKind != 0 || ai_Chars[i].professionTitle != 0) &&
            ai_BuildingOf(ai_Chars[i].workplace) != 0 && ai_BuildingOf(ai_Chars[i].residence) != 0 &&
            AI_SCENE(&ai_Chars[i]) != 0) {
          bt = &ai_BldProtos[ai_BuildingOf(ai_Chars[i].workplace)->type];
          if (bt->kind != gt_DIEBESGILDE && bt->kind != gt_RAEUBERLAGER && bt->kind != gt_STADTWACHE &&
              he_FindFigurePlace(&ai_Chars[i], &bld, &contact, 0) != 0 &&
              (bld != AI_SCENE(&ai_Chars[i])->group ||
               contact != AI_SCENE(&ai_Chars[i])->scriptGroup) &&
              (ai_Chars[i].roundDeeds & AI_DEED_SENT_HOME) == 0 && sent[i] == 0) {
            cm_SendCharHalt(ai_Chars[i].netId);
            if (n != 0 && gm_CharCash(&ai_Chars[i]) > 0xc80 &&
                (short)util_Random(2) != 0) {
              if (he_PickNearBuilding(&ai_Chars[i], n, inns, &bld, &contact) !=
                  0) {
                cm_RequestChrMoveToUniverse(ai_Chars[i].netId, bld, contact,
                                            "dummy_EINGANG");
                cm_RequestChrMove(ai_Chars[i].netId, bld, contact,
                                  "");
              }
            } else if (contact != -1) {
              cm_RequestChrMoveToUniverse(ai_Chars[i].netId, bld, contact,
                                          "dummy_EINGANG");
              cm_RequestChrMove(ai_Chars[i].netId, bld, contact, "");
            } else {
              cm_RequestChrMoveToUniverse(ai_Chars[i].netId, bld, -1,
                                          "dummy_TUER");
            }
            cm_SendSetField(ai_Chars[i].netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_SENT_HOME,
                            AI_DEED_SENT_TO_WORK);
          }
        }
      }
      he_FreeEvent(ev);
    }
    return;
  }
}
/* 0x55fa20, the allocation handler of the market event 0x3b: the due clock is now, set to 5:00 (gm_SetTime); its copy at +0x60 is that 5:00 clock and the due clock moves one hour later (gm_AddTime (.., 1, 0, 0)) */

void he_AllocMarket(HEEVENT *ev) {
  ev->end = ai_Clock;
  gm_SetTime(&ev->end, 5, 0, 0);
  ev->workClock = ev->end;
  gm_AddTime(&ev->end, 1, 0, 0);
}
#define HE_SUPERVISOR_MONEY                                                    \
  5120000 /* the market supervisor tops the player's money up to it */

/* 0x55fa90, the run handler "he_RunMarktSupervisor" of the market event 0x3b (its alloc handler he_AllocMarket):
   without a market building, or past 20:00, the record is freed; it runs once per new minute count since its last
   run (HEEVENT.workClock). Stages below -2 and above 0 do nothing; -2 / -1 give it the player's character
   (he_SetEventChar) and stage 0. Stage 0 tops the player's money up to 5120000 and walks the goods of the town markets
   (GMSTOCK, a copy each, sent back as a delta with cm_SendGoodsDelta), scaled by the minutes passed / 60 and 1 / 14:
   the own player's market goods (kinds 0x25 / 0x17) by their market object (gm_FindMarketObject; none: the debug
   text "Could not find markt-lager") buy (below half the stock in store) or sell (above three quarters), the current
   demand drifting with the stock; its other goods sell the whole units of the accumulated demandCarry (a third, at
   least 1, not with the game flag 0x80) or buy 1 .. 3 a quarter of the time; the other players' buildings (1 .. 3, up
   to the first empty slot) sell from their object 0x1db and buy into 0x1dc. Each current demand is kept between a
   quarter (at least 1) and three times the demand and reset by a random roll when it strays beyond 1.5 / 2.5 times or
   below 0.4 / 0.8 times of it; the price is refreshed (gm_StockPrice) on most rolls. From 22:00 the record is freed,
   else it is due in an hour. The port's: the town's record runs on every machine (he.c he_MakeTownDay), its sends in
   place, where the original's ran on the day master's machine */
void he_RunMarketSupervisor(HEEVENT *ev) {
  GMSTOCK *rec;
  GMSTOCK s;
  AIOBJ *o, *q, *st;
  AIBLD *b;
  const AIOBJPROTO *good;
  int minutes, i, pl, inStore, amount, k, n;
  float g, f;

  if (ai_MarketBuilding() == 0) {
    he_FreeEvent(ev);
    return;
  }
  minutes = gm_MinutesBetween(&ev->workClock, &ai_Clock);
  if (ai_Clock.hour > 20) {
    he_FreeEvent(ev);
    return;
  }
  if (minutes == 0)
    return;
  ev->workClock = ai_Clock;
  switch (ev->stage) {
  case 0:
    break;
  case -2:
  case -1:
    he_SetEventChar(ev, ai_TownChar()->id);
    ev->stage = 0;
    return;
  default:
    return;
  }

  if (gm_CharCurrency(ai_TownChar(), ai_TownSlot) < HE_SUPERVISOR_MONEY)
    cm_SendMoveGoods(ai_TownChar()->netId, -1, ai_TownSlot,
                     HE_SUPERVISOR_MONEY);

  for (i = 0; i < 0x55; i++) {

    rec = &gm_Markets[ai_TownSlot].goods[i];
    if (rec->item == 0)
      continue;
    good = ai_ObjProtos + rec->item;
    s = *rec;
    if (rec->traded == 0 || (good->type != 0x25 && good->type != 0x17))
      continue;
    o = gm_FindMarketObject(s.item);
    if (o == 0) {
      char text[0x100];

      sprintf(text, "he_RunMarktSupervisor(): Could not find markt-lager:%s",
              txt_Ptrs[TXT_OBJ_KEIN_OBJEKT_NAME + 2 * s.item]);
      continue;
    }
    q = gm_Query(AI_OBJ_LINKS(o)->list, 2, 6, 0, s.item);
    if (q != 0)
      inStore = gm_ListAmount(o, q);
    else
      inStore = 0;
    util_Random(10);
    f = (float)(s.stock * (1.0f / 14) * (minutes * (1.0 / 60)));
    f = (util_Random(100) + 80.0f) * f * 0.01f;
    if (f != 0.0f && 1.0f > f)
      f = 1.0f;
    if (inStore < s.stock * 0.5) {
      if (s.currentDemand > s.demand * 0.5)
        cm_SendExSellObject(o->objId, -1, s.item, (int)f, ai_TownSlot, 0);
      s.currentDemand += (float)(s.stock * (1.0f / 14) * (minutes * (1.0 / 60))) * 0.8f;
    } else if (inStore > s.stock * 0.75) {
      f = (float)(s.stock * (1.0f / 14) * (minutes * (1.0 / 60)));
      s.currentDemand = s.currentDemand - f * 0.6f;
      s.currentDemand = (float)(s.currentDemand > s.demand * 0.25 ? s.currentDemand : s.demand * 0.25);
      if (1.0f > s.currentDemand)
        s.currentDemand = 1.0f;
      if (1.0f > f)
        f = 1.0f;
      cm_SendExSellObject(-1, o->objId, s.item, (int)f, ai_TownSlot, 0);
    }
    if (s.demand * 1.5f < s.currentDemand) {
      if (util_RandomF() > (s.demand * 1.5f) / s.currentDemand)
        s.currentDemand = s.demand * 0.4f;
    } else if (s.demand * 0.4f > s.currentDemand) {
      if (util_RandomF() > s.currentDemand / (s.demand * 0.4f))
        s.currentDemand = s.demand * 1.5f;
    }
    if (util_Random(100) > 10 || ai_Clock.hour == 12)
      s.price = gm_StockPrice(ai_TownSlot, i);
    cm_SendGoodsDelta(&s, ai_TownSlot);
  }

  for (i = 0; i < 0x55; i++) {
    rec = &gm_Markets[ai_TownSlot].goods[i];
    if (rec->item == 0)
      continue;
    good = ai_ObjProtos + rec->item;
    if (rec->traded == 0 || good->type == 0x25 || good->type == 0x17)
      continue;
    s = *rec;
    o = gm_FindMarketObject(s.item);
    if (o == 0)
      continue;
    q = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, s.item);
    if (q != 0)
      amount = gm_ListAmount(o, q);
    else
      amount = 0;
    util_Random(10);
    g = (float)(s.demand * (1.0f / 14) * (minutes * (1.0 / 60)));
    if (g != 0.0f)
      s.demandCarry += g;
    if (s.demandCarry >= 1.0f) {
      n = (int)s.demandCarry;
      s.demandCarry = s.demandCarry - n;
    } else {
      n = 0;
    }
    k = (int)(float)amount;
    if (amount != n)
      n = amount;
    amount = min(k, n);
    if (amount != 0) {
      s.currentDemand = s.currentDemand - g * 0.6f;
      s.currentDemand = (float)(s.currentDemand > 1.0 ? s.currentDemand : 1.0);
      k = (int)(amount * 0.33);
      if (k < 1)
        k = 1;
      if ((ai_GameFlags & GAME_TUTORIAL) == 0)
        cm_SendExSellObject(-1, o->objId, s.item, k, ai_TownSlot, 0);
    } else {
      s.currentDemand += g * 0.8f;
      if (util_RandomF() < 0.25) {
        k = util_Random(3) + 1;
        cm_SendExSellObject(o->objId, -1, s.item, k, ai_TownSlot, 0);
        s.currentDemand += k * g * 0.6f;
      }
      s.currentDemand = (float)(s.currentDemand < s.demand * 3.0 ? s.currentDemand : s.demand * 3.0);
    }
    if (s.demand * 1.5f < s.currentDemand) {
      if (util_RandomF() > (s.demand * 1.5f) / s.currentDemand)
        s.currentDemand = amount > s.demand * 0.5 ? s.demand * 0.4f : s.demand * 0.8f;
    } else if (s.demand * 0.4f > s.currentDemand) {
      if (util_RandomF() > s.currentDemand / (s.demand * 0.4f))
        s.currentDemand = amount == 0 ? s.demand * 1.5f : s.demand * 1.2f;
    }
    if (util_Random(100) > 10 || ai_Clock.hour == 12)
      s.price = gm_StockPrice(ai_TownSlot, i);
    cm_SendGoodsDelta(&s, ai_TownSlot);
  }

  for (pl = 1; pl < 4; pl++) {
    if (ai_Towns[pl].name[0] == 0)
      break;
    b = gm_FindTownKontor(pl);
    if (b == 0)
      continue;
    st = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_IMPORTLAGER, 6);
    if (st == 0)
      continue;
    for (i = 0; i < 0x55; i++) {
      int have;

      s = gm_Markets[pl].goods[i];
      if (s.item == 0)
        continue;
      q = gm_Query(AI_OBJ_LINKS(st)->list, 1, 0, s.item);
      if (q == 0)
        continue;
      have = gm_ListAmount(st, q);
      g = (float)(s.demand * (1.0f / 14) * (minutes * (1.0 / 60)));
      s.demandCarry += g;
      if (s.demandCarry >= 1.0f) {
        n = (int)s.demandCarry;
        s.demandCarry = s.demandCarry - n;
      } else {
        n = 0;
      }
      if (have != 0) {
        if (n < have)
          have = n;
        if (have > 0) {
          if (have < 1)
            have = 1;
          cm_SendExSellObject(-1, st->objId, s.item, have, ai_TownSlot, 0);
        }
      }
      if (have < g) {
        s.currentDemand = (float)(s.currentDemand + (g - have) * 0.4);
        s.currentDemand = (float)(s.currentDemand < s.demand * 3.0 ? s.currentDemand : s.demand * 3.0);
      } else {
        s.currentDemand = (float)(s.currentDemand - g * 0.5);
        s.currentDemand = (float)(s.currentDemand > s.demand * 0.25 ? s.currentDemand : s.demand * 0.25);
        if (1.0f > s.currentDemand)
          s.currentDemand = 1.0f;
      }
      if (s.demand * 2.5f < s.currentDemand) {
        if (util_RandomF() > (s.demand * 2.5f) / s.currentDemand)
          s.currentDemand = s.demand * 0.8f;
      } else if (s.demand * 0.8f > s.currentDemand) {
        if (util_RandomF() > s.currentDemand / (s.demand * 0.8f))
          s.currentDemand = s.demand * 2.5f;
      }
      if (util_Random(100) > 75)
        s.price = gm_StockPrice(pl, i);
      cm_SendGoodsDelta(&s, pl);
    }
    st = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_EXPORTLAGER, 6);
    if (st == 0)
      continue;
    for (i = 0; i < 0x55; i++) {
      GMSTOCK s2;
      int have;

      s2 = gm_Markets[pl].goods[i];
      if (s2.item == 0)
        continue;
      q = gm_Query(AI_OBJ_LINKS(st)->list, 1, 0, s2.item);
      if (q == 0)
        continue;
      g = (float)(s2.demand * (1.0f / 14) * (minutes * (1.0 / 60)));
      f = util_Random(3) + g;
      f = (float)gm_FreeCapacity(st, s2.item, (int)(1.0f > f ? 1.0f : f));
      have = gm_ListAmount(st, q);
      if (have < s2.demand * 0.5) {
        cm_SendExSellObject(st->objId, -1, s2.item, (int)f, ai_TownSlot, 0);
        s2.currentDemand += (g * 0.5);
        s2.currentDemand =
            (float)(s2.currentDemand < s2.demand * 3.0 ? s2.currentDemand : s2.demand * 3.0);
      } else {
        s2.currentDemand = (float)(s2.currentDemand - g * 0.1);
        s2.currentDemand =
            (float)(s2.currentDemand > s2.demand * 0.25 ? s2.currentDemand : s2.demand * 0.25);
        if (1.0f > s2.currentDemand)
          s2.currentDemand = 1.0f;
      }
      if (util_Random(100) > 75)
        s2.price = gm_StockPrice(pl, i);
      cm_SendGoodsDelta(&s2, pl);
    }
  }
  if (ai_Clock.hour < 22) {
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 1, 0, 0);
    ev->stage = 0;
  } else
    he_FreeEvent(ev);
}
/* 0x560820, the alloc handler of the kidnap event 0x3c (HEEVENT.kidnap; ai_CalcMeisterDiebe posts it for a thieves'
   guild, its run handler he_RunKidnap): the record is cancelled (stage -1) when another event 0x3c (he_FindEvent /
   he_NextEvent) has the same building or the same character, when the guild (gm_BuildQuery) already holds a hostage
   (AIBLD.hostage not -1), or when the character is held (AICHAR.heldRounds); it is due in a second */
void he_AllocKidnap(HEEVENT *ev) {
  HEEVENT *x = ev;
  HEEVENT *e;
  AIBLD *b;
  AICHAR *c;

  for (e = he_FindEvent(1, 0, HE_ENTFUEHREN); e != 0; e = he_NextEvent()) {
    if (e != x && (e->kidnap.guild == x->kidnap.guild ||
                   e->kidnap.victim == x->kidnap.victim))
      break;
  }
  b = gm_BuildQuery(1, 1, x->kidnap.guild);
  if (e != 0 || (b != 0 && b->hostage != -1))
    ev->stage = -1;
  c = gm_FindChar(x->kidnap.victim);
  if (c != 0 && c->heldRounds != 0)
    ev->stage = -1;
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, 0, 0, 1);
}
/* 0x560900, the run handler of the kidnap event 0x3c (HEEVENT.kidnap, its alloc handler he_AllocKidnap;
   ai_CalcMeisterDiebe posts it for a thieves' guild): the gang is the up to 8 characters of HEEVENT.ids (-1: none).
   Stage 0 sends the gang (sv_MoveToGroup into the event, stopped) to the main room of the target building
   ("Entführen"; no building or room: cancelled) and waits 30 minutes in stage 1; stage 1 waits (10 minutes more)
   until every gang member with a model stands at the target's door, then stage 2 in a second. Stage 2 (no guild,
   victim or master, or a held victim: cancelled) sends the gang back to the guild and rolls the kidnap: the guild's
   skill 15, the gang's size and mean skill 3 against the victim's skill 3; a victim with the item 0x17c escapes (the
   master is told 0xff4). A kidnap into a guild without a hostage moves the victim into its cell ("dummy_EINGANG_ZELLE",
   object 0x65), tells the master (0x19bc, quick jump to the cell), the victim (0x19be) and, for a victim of the kinds
   6 / 5, every other player (0x19c0), makes it the guild's hostage (field 0x65), holds the victim (message 0x5b, 5)
   and sends the master the ransom message 0x3d; a failed one tells the master 0x19bd and the victim 0x19bf and costs
   each gang member half its life value plus a random share. The gang is released (sv_MoveToGroup) and the record
   freed. Stages -2 / -1 send the gang back to the target building and free the record.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its sends in place, the ransom message 0x3d's too (a shared kind), its news notices */
static int he_GangMemberGone(HEEVENT *ev) {
  int k;

  for (k = 0; k < 8; k++)
    if (ev->ids[k] != -1 && gm_FindChar(ev->ids[k]) == 0)
      return 1;
  return 0;
}
void he_RunKidnap(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b;
  AIOBJ *room = 0;
  AIOBJ *cell;
  AICHAR *c, *victim, *master;
  char text[0x200];
  int ok = 0;
  int n = 0;
  int k;
  int cancel;
  float sum, ratio;

  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, x->kidnap.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    room = gm_GetGebaeudeHauptraum(b);
    /* the port's: fixes the original's stages 0 to 2, which read every member of the gang without a test (0x56099f,
       0x560a67, 0x560be9): a kidnap whose member is gone is cancelled, as one without its building */
    if (room == 0 || he_GangMemberGone(ev)) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1) {
        he_ErrandJoin(ev, gm_FindChar(ev->ids[k]));
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], b->id, room->objId, 0, 1,
                               "Entf\374hren");
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0x1e, 0);
    ev->stage = 1;
    return;
  case 1:
    b = gm_FindBuildingById(x->kidnap.target);
    if (b == 0 || he_GangMemberGone(ev)) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1) {
        c = gm_FindChar(ev->ids[k]);
        if (AI_SCENE(c) != 0 && sv_IsAtDoor(c, b) == 0) {
          ev->end = ai_Clock;
          gm_AddTime(&ev->end, 0, 10, 0);
          return;
        }
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = 2;
    return;
  case 2:
    victim = gm_FindChar(x->kidnap.victim);
    master = gm_FindChar(ai_Chars[ev->charId].netId);
    b = gm_BuildQuery(1, 1, x->kidnap.guild);
    if (b == 0 || victim == 0 || master == 0 || victim->heldRounds != 0 || he_GangMemberGone(ev))
      cancel = 1; /* no guild, victim or master, a held victim, or (the port's) a gone member */
    else
      cancel = 0;
    if (cancel) {
      ev->stage = -1;
      return;
    }
    room = gm_GetGebaeudeHauptraum(b);
    /* the port's: fixes the original's stage 2, which used the guild's main room and its cell without a test: a guild
       without either is cancelled as one without the guild */
    cell = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_DIEBESGILDE_GEFAENGNIS);
    if (room == 0 || cell == 0) {
      ev->stage = -1;
      return;
    }
    sum = 0.0f;
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1) {
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], b->id, room->objId, 0, 0,
                               "Entf\374hren");
        n++;
        sum += gm_FindChar(ev->ids[k])->skills[AI_SKILL_COMBAT];
      }
    }
    ratio = (gm_BuildingSkill(b, 0xf, 1) * 0.01f + 1.0) *
            ((n * 0.1f + 1.0f) * (sum / n));
    /* the port's: fixes the original's division by a victim's skill 3 of 0, whose infinite odds made every kidnap of
       him succeed: he counts as of the skill 1 */
    ratio /= victim->skills[AI_SKILL_COMBAT] != 0 ? victim->skills[AI_SKILL_COMBAT] : 1;
    if (util_RandomF() + 0.5f < ratio)
      ok = 1;
    if (ai_InventoryHas(victim, ob_FAHNENBRAEU_PILSENER) != 0) {
      if (ai_IsHuman(master)) {
        txt_Format(text, TXT_OBJ_SUB_MB_TAETER_ENTFUEHRUNG);
        he_Notice(master->netId, -1, text, 0, 0x5fa, 0);
      }
      ev->stage = -1;
      return;
    }
    if (ok) {
      if (b->hostage != -1) {
        ev->stage = -1;
        return;
      }
      if (AI_SCENE(victim) != 0) {
        cm_SendChrStop(victim->netId);
        cm_RequestChrMoveToUniverse(victim->netId, b->id, cell->objId,
                                    "dummy_EINGANG_ZELLE");
      }
      if (ai_IsHuman(master)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_ENTFUEHRUNG_EVENT_SPIELERVERSUCH_GELUNGEN,
                   TXT_MN_DIEBESGILDE_ENTFUEHRUNG_DIEB, victim->id, victim->id, b);
        he_NoticeQuickjump(master->netId, master->netId, text, 0, 0x5fa, b->id, cell->objId, 0,
                           "_NACHRICHTEN_HS_71");
      }
      if (ai_IsHuman(victim)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_ENTFUEHRUNG_EVENT_NPCVERSUCH_GELUNGEN);
        he_Notice(victim->netId, victim->netId, text, 0, 0x5fb, "_NACHRICHTEN_HS_26");
      }
      /* the port's: fixes the original's town news, which tested the victim for its own machine's player or a
         computer (0x560df2, kinds 6 / 5): another machine's human victim (kind 7) was kept from the town. Every
         player's and computer's kidnapping is told */
      if (ai_IsHuman(victim) || victim->kind == AICHAR_COMPUTER) {
        for (k = 0; k < 768; k++) {
          if (ai_IsHuman(&ai_Chars[k]) &&
              ai_Chars[k].netId != victim->netId &&
              ai_Chars[k].netId != master->netId) {
            txt_Format(text, TXT_MN_DIEBESGILDE_ENTFUEHRUNG_EVENT_ALLE_GELUNGEN,
                       victim->id);
            he_Notice(ai_Chars[k].netId, -1, text, 0, 0x5ec, "_NACHRICHTEN_HS_73");
          }
        }
      }
      cm_BeginFieldBlock(b, b->id);
      cm_AddFieldDelta(4, 1, (char *)&b->hostage - cm_FieldObject,
                       &victim->netId);
      cm_SendFieldDeltas();
      cm_SendHeldRounds(victim->netId, 5, 0);
      {
        AIMSG m;

        memset(&m, 0, sizeof(m));
        m.type = HE_SPIELER_ENTFUEHRT;
        m.to = master->netId;
        m.fromId = b->id;
        m.time = ai_Clock;
        m.flags = 0x12;
        m.arg[0] = victim->netId;
        m.arg[1] = b->id;
        cm_SendLongMessage(&m);
      }
    } else {
      if (ai_IsHuman(master)) {
        txt_Format(
            text,
            TXT_MN_DIEBESGILDE_ENTFUEHRUNG_EVENT_SPIELERVERSUCH_MISSLUNGEN,
            victim->id, TXT_MN_DIEBESGILDE_ENTFUEHRUNG_DIEB);
        he_Notice(master->netId, master->netId, text, 1, 0x5f0, "_NACHRICHTEN_HS_72");
      }
      if (ai_IsHuman(victim)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_ENTFUEHRUNG_EVENT_NPCVERSUCH_MISSLUNGEN,
                   master->id);
        he_Notice(victim->netId, victim->netId, text, 1, 0x5fa, 0);
      }
      for (k = 0; k < 8; k++) {
        if (ev->ids[k] != -1) {
          c = gm_FindChar(ev->ids[k]);
          gm_AddHealth(c->id,
                       (int)-(util_Random((int)c->vitality) * 0.7 + c->vitality * 0.5));
        }
      }
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0)
        he_ErrandMoveOut(ev, c);
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    /* the port's: fixes the original's cancel, which sent the gang to the target building's main room (0x56105f
       reads kidnap.target): a cancelled gang walked on to its victim's building, not home. It goes to the guild */
    b = gm_BuildQuery(1, 1, x->kidnap.guild);
    if (b != 0)
      room = gm_GetGebaeudeHauptraum(b);
    /* the port's: fixes the original's cancel, which stopped every named member and took him off whatever job he had
       (0x5610ac, 0x5610e9): a kidnap cancelled at its stage 0, as one of a guild that runs a kidnap already
       (he_AllocKidnap), pulled the members it named out of that running kidnap. Only the members on this record stop,
       go and leave it. It also fixes the cancel without its building, which freed the event with the gang on it
       (0x5610b6 skips the leave at 0x5610e9, to the free at 0x561100): they stayed on the freed job, idle for their
       master. They leave it as with the building */
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0 && c->job == he_EventRef(ev)) {
        cm_SendChrStop(ev->ids[k]);
        if (room != 0)
          cm_SendChrGotoBuilding(ev->ids[k], b->id, room->objId, 0, 0, "Entf\374hren");
        he_ErrandMoveOut(ev, c);
      }
    }
    he_FreeEvent(ev);
    return;
  }
}
/* 0x561130, the allocation handler of the ransom event 0x3d (he_RunRansom): the due clock and the kidnap time are now */

void he_AllocRansom(HEEVENT *ev) {
  HEEVENT *x = ev;

  ev->end = ai_Clock;
  x->ransom.since = ai_Clock;
}

struct AIBLD *gm_NearestBuilding(struct AIBLD *b, unsigned kind);

/* 0x561190, the run handler of the ransom event 0x3d (HEEVENT.ransom, its alloc handler he_AllocRansom): stage 0 (no
   guild or victim: cancelled) makes the victim the guild's hostage when it holds none. A victim no longer held
   (AICHAR.heldRounds 0) is told 0x19da, walks back to where its figure stands ("Lösegeld") and the guild's hostage
   field is sent -1; the record is freed. A victim still held is told 0x19c2 (the kidnap time), the guild owner gets the
   AP event of text 0x3fd8 (-2), and when the guild has a character whose master it is with the flag 1 (+0x1b4), the
   victim gets the ransom message 0x3e: its worth (at most 1604000) times 2 / 4 / 6 / 10 % by its held rounds
   1 / 2 / 3 / 4 or more. The news and the message only for an event with option 2. Stages -2 / -1 release the
   victim (heldRounds 0) and free the record. Its message asks for a run at every frame (0x10), which the original's
   round start alone gave it (main.c main_BeginPlayerRound, he_RunEveryFrameEvents).
   The port's: a shared kind, run once a round on every machine in the events' region at the day end's message
   (he.c he_RunRoundEvents), before the held rounds' count down: its sends in place, the demand 0x3e made in place, the
   AP event registered in place (he_AddApEvent), its news notices */
void he_RunRansom(HEEVENT *ev) {
  HEEVENT *x = ev;
  AICHAR *victim, *owner, *payer;
  AIBLD *b;
  char text[0x200];
  int worth;
  float share, ransom;

  switch (ev->stage) {
  case 0:
    victim = gm_FindChar(x->ransom.victim);
    b = gm_BuildQuery(1, 1, x->ransom.guild);
    if (b == 0 || victim == 0) {
      ev->stage = -1;
      return;
    }
    owner = &ai_Chars[b->owner];
    if (b->hostage == -1)
      b->hostage = victim->netId;
    if (victim->heldRounds <= 0) {
      int none = -1, bld, obj;

      txt_Format(text, TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_SPIELER_IST_FREI);
      he_Notice(victim->netId, victim->netId, text, 0, 0x5fb, 0);
      if (AI_SCENE(victim) != 0 && he_FindFigurePlace(victim, &bld, &obj, 0) != 0)
        cm_SendChrGotoBuilding(victim->netId, bld, obj, 0, 0, "L\366segeld");
      cm_BeginFieldBlock(b, b->id);
      cm_AddFieldDelta(4, 1, (char *)&b->hostage - cm_FieldObject, &none);
      cm_SendFieldDeltas();
      he_FreeEvent(ev);
      return;
    }
    payer = gm_FindCharacterByMaster(b);
    he_AddApEvent(owner->id, txt_Ptrs[TXT_ENTFUEHRUNG_AP], -2, 0);
    txt_Format(text, TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_SPIELER_IST_ENTFUEHRT,
               &x->ransom.since);
    he_Notice(victim->netId, victim->netId, text, 0, 0x5f0, 0);
    if (payer == 0 || !(payer->workSet.flags & AI_WORK_ORDER_ACTIVE))
      return;
    if (victim->heldRounds >= 4)
      share = 0.1f;
    else if (victim->heldRounds == 3)
      share = 0.06f;
    else if (victim->heldRounds == 2)
      share = 0.04f;
    else
      share = 0.02f;
    worth = gm_GetWorth(victim->id);
    ransom = (1604000.0f < (float)worth ? 1604000.0f : (float)worth) * share;
    {
      AIMSG m;

      m.type = HE_LOESEGELD;
      m.to = victim->netId;
      m.fromId = b->id;
      m.flags = 9;
      m.arg[0] = m.to;
      m.arg[2] = (int)ransom;
      m.arg[1] = ai_Chars[ev->charId].netId;
      cm_SendLongMessage(&m);
    }
    return;
  case -2:
  case -1:
    victim = gm_FindChar(x->ransom.victim);
    if (victim != 0)
      victim->heldRounds = 0;
    he_FreeEvent(ev);
    return;
  }
}
/* 0x561470, the allocation handler the events 0x39 and 0x3e share: the due clock is now + 1 hour + a random
   0 .. 0x1d minutes less 0x14 */

void he_AllocBribeOrRansom(HEEVENT *e) {

  e->end = ai_Clock;
  gm_AddTime(&e->end, 1, util_Random(0x1e) - 0x14, 0);
}

/* the port's: the bribe 0x39's alloc in the events' region on every machine: he_AllocBribeOrRansom's due clock, and a
   human payer is asked at once, as the original's window opened at the record's first frame */
static void he_AllocBribe(HEEVENT *e) {
  he_AllocBribeOrRansom(e);
  if (e->charId != AI_NO_CHAR && ai_IsHuman(&ai_Chars[e->charId]))
    he_AskQuestion(e, 0);
}

/* the port's: the ransom demand 0x3e's alloc in the events' region on every machine: he_AllocBribeOrRansom's due
   clock, and a human victim is asked without an end, as the original's window waited for its click */
static void he_AllocRansomDemand(HEEVENT *e) {
  he_AllocBribeOrRansom(e);
  if (e->charId != AI_NO_CHAR && ai_IsHuman(&ai_Chars[e->charId]))
    he_AskQuestion(e, 0);
}

/* 0x5614c0's stage 0, the window of the ransom demand 0x3e (he.h HEWINDOW): "Diebesgilde_Loesegeld_Msg" with the
   demand 0x19cb */
static void he_RansomDemandWindow(HEEVENT *ev) {
  he_OpenEventSlot(ev, 0, 0, "locations\\diebesgilde\\Diebesgilde_Loesegeld_Msg", 0x5ec);
  if (he_View(ev)->slot == 0)
    return;
  d2_SetForm(he_View(ev)->slot->win, 0);
  io_PrintText(TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_LOESEGELD_ANFRAGE, ev->ransomDemand.ransom);
}

/* the ransom paid: the master is told 0x19d4, the guild's hostage field is -1, the victim released (minus his held
   rounds) and paid from, his figure walks back ("L\366segeld"); the guild's loot, the master's round figures and the
   guild's roundIncome count the ransom. The human's answer passes the guild found or 0, the computer's the one it
   found (he_RunRansomDemand) */
static void he_PayRansom(HEEVENT *ev, AICHAR *victim, AICHAR *master, AIBLD *b, int newsFrom) {
  HEEVENT *x = ev;
  AIPLAYERREC *fin;
  char text[0x200];
  int none = -1, bld, obj;

  txt_Format(text, TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_ANTWORT_POSITIV, victim->id, x->ransomDemand.ransom, victim->id);
  he_Notice(master->netId, newsFrom, text, 0, 0x5fa, 0);
  if (b != 0) {
    cm_BeginFieldBlock(b, b->id);
    cm_AddFieldDelta(4, 1, (char *)&b->hostage - cm_FieldObject, &none);
    cm_SendFieldDeltas();
  }
  cm_SendHeldRounds(victim->netId, -victim->heldRounds, 0);
  cm_SendMoveGoodsUnchecked(master->netId, victim->netId, ai_TownSlot, x->ransomDemand.ransom);
  if (AI_SCENE(victim) != 0 && he_FindFigurePlace(victim, &bld, &obj, 0) != 0)
    cm_SendChrGotoBuilding(victim->netId, bld, obj, 0, 0, "L\366segeld");
  if (b != 0) {
    fin = gm_PlayerRecord(master);
    cm_BeginFieldBlock(b, b->id);
    cm_AddFieldValues(4, 1, AI_FIELD(AIBLD, loot), &x->ransomDemand.ransom);
    cm_SendFieldDeltas();
    if (fin != 0)
      fin->ransomTakings += x->ransomDemand.ransom;
    cm_SendRoundIncome(b, x->ransomDemand.ransom); /* the port's: on every machine (cm.c) */
  }
  ev->stage = 3;
}

/* 0x5614c0, the run handler of the ransom demand event 0x3e (HEEVENT.ransomDemand; he_RunRansom sends its message,
   alloc handler he_AllocBribeOrRansom): no victim or master: freed. A victim that is no player character (kind 6 / 7)
   decides when the event is due (stage 2). Stage 0 opens the window "locations\diebesgilde\Diebesgilde_Loesegeld_Msg"
   with the demand 0x19cb; stage 1 waits for its click: 0 pays (the master is told 0x19d4, the guild's hostage field is
   sent -1, the victim is released (message 0x5b, minus its held rounds), the ransom moves from the victim to the
   master, the victim's figure walks back ("L\366segeld"), the guild's field 0x69, the master's player record and the
   guild's roundIncome count the ransom), 1 refuses (the master gets the message box 0x19d5 with a quick jump to the
   guild); either way the record ends (stage -1). Stage 2, the AI victim: pays as above in 79 of 100 (stage 3), else the
   master is told 0x19d5 and the record freed. Stage 3 ends the victim's kidnapping, its ransom event 0x3d
   (he_FindEvent, cm_SendExSetHE -1), and frees the record; stages -2 / -1 free it. The port's: stage 3 posts the
   kidnapping; the original posted this record, a one-machine event it then freed, so the post found no event and the
   kidnapping ran on until its next round, which freed it by the held rounds the payment had taken. Its news there
   ("is free", 0x19da) went to the victim, here never a player's character, so no one saw it.
   The port's: a shared question (he.h HE_QUESTION_ASKING) to a human victim, its window he_RansomDemandWindow, its
   click the command event_answer; this handler runs in the events' region on every machine: the record asks while
   its victim plays, its answer pays (yes) or refuses (no) as the original's buttons did, another click ends it; its
   draws from the events' stream, its sends in place, its news notices */
void he_RunRansomDemand(HEEVENT *ev) {
  HEEVENT *x = ev;
  HEEVENT *r;
  AICHAR *victim, *master;
  AIBLD *b;
  char text[0x200];

  victim = gm_FindChar(x->ransomDemand.victim);
  master = gm_FindChar(x->ransomDemand.master);
  /* fixes the original's bug at 0x5614c0: it paid without checking that the victim was still held, so a human who
     left a demand standing past a round's end got a second one and could pay twice. A demand ends once its victim
     is no longer held; stage 3 still ends the kidnapping its payment released */
  if (victim == 0 || master == 0 || (victim->heldRounds == 0 && ev->stage != 3)) {
    he_FreeEvent(ev);
    return;
  }
  if (!ai_IsHuman(victim) &&
      (ev->stage == 0 || ev->stage == 2)) {
    if (gm_CompareTime(&ev->end, &ai_Clock) > 0)
      return;
    ev->stage = 2;
  }
  switch (ev->stage) {
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  case HE_QUESTION_ASKING:
    if (ai_IsHuman(victim) && !ai_HumanLeft(victim)) {
      ev->end = ai_Clock;
      return;
    }
    he_FreeEvent(ev);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    he_PayRansom(ev, victim, master, gm_BuildQuery(1, 1, ev->fromId), master->netId);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    b = gm_BuildQuery(1, 1, ev->fromId);
    if (b == 0) {
      he_FreeEvent(ev);
      return;
    }
    txt_Format(text, TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_ANTWORT_NEGATIV, victim->id);
    he_NoticeQuickjump(master->netId, master->netId, text, 0, 0x5f0, b->id, -1, 0, 0);
    ev->stage = -1;
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_DISMISS:
    ev->stage = -1;
    return;
  case 2:
    if (util_Random(100) > 0x14) {
      b = gm_BuildQuery(1, 1, ev->fromId);
      if (b == 0) {
        he_FreeEvent(ev);
        return;
      }
      he_PayRansom(ev, victim, master, b, ev->fromId);
      return;
    }
    txt_Format(text, TXT_MN_DIEBESGILDE_LOESEGELD_EVENT_ANTWORT_NEGATIV,
               victim->id);
    he_Notice(master->netId, master->netId, text, 0, 0x5fb, 0);
    he_FreeEvent(ev);
    return;
  case 3:
    for (r = he_FindEvent(1, 0, HE_SPIELER_ENTFUEHRT); r != 0; r = he_NextEvent()) {
      if (r->ransom.victim == x->ransomDemand.victim) {
        he_View(ev)->exSlot = cm_SendExSetHE(HE_STAGE_ENDED, r);
        break;
      }
    }
    he_FreeEvent(ev);
    return;
  }
}
/* 0x5619a0, the allocation handler of the burglary event 0x3f (he_RunBurglary): an older burglary event against the
   same building makes this one stage -1 (freed on its first run); its due clock is the game clock plus 1 second */

void he_AllocBurglary(HEEVENT *ev) {
  HEEVENT *x = ev;
  HEEVENT *o;

  for (o = he_FindEvent(1, 0, HE_EINBRUCH); o != 0; o = he_NextEvent()) {
    if (o != ev && o->burglary.target == x->burglary.target) {
      ev->stage = -1;
      break;
    }
  }
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, 0, 0, 1);
}
/* 0x561a20, the run handler of the burglary event 0x3f ("Einbruch", HEEVENT.burglary; its alloc handler
   he_AllocBurglary): the gang is the up to 8 characters of HEEVENT.ids (-1: none); the function runs to 0x5628dc with
   its jump table 0x5628bc. Stage 0 sends the gang (sv_MoveToGroup into the event) to the target building (none:
   cancelled) and waits 4 minutes; stage 1 waits (4 minutes more) until every member with a model stands at the
   target's door, then stage 2 in a second. Stage 2 asks the watch (he_DetectAttack, range 5000): a patrol that sees
   it is bound, the event's character accused (gv_Accuse 0x17, the cm slot kept) (stage 3); else the gang breaks in
   (stage 5 in 15 minutes). Stage 3 waits for the accusation, then the patrol's character executes the proof (stage
   4, 10 minutes); stage 4 waits (6 minutes) while the patrol is still bound, then the guild's master pays the
   patrol's character a reward (gm_PlayerFactor of 550 + a random 0 .. 199; the news 0x19ea / 0x19eb), the patrol's
   start building counts it (field 0x65), every gang member loses 100 + a random 0 .. 99 health and the gang walks
   back to the guild ("Entdeckt"); the record ends. Stage 5 brings the gang into the guild (gm_SkillPoints 2 each)
   and rolls the theft: the guild's spy report on the target (object 0xca: reportKnow %, at least 0.1 %) less 0.35 *
   1 % of the target's skill 7 against a random number, and only an unprotected target (he_NoProtectionEvent); the
   accusation 0x17 is made either way. A theft moves the share of the owner's worth (gm_BuildingValues) times 1 ..
   1.05 and the guild's skill 1 bonus from the owner to the master, and with a guild store (0x116) each goods of the
   target's stall (0x2a) but 0x1c1 .. 0x1c7 and 0x2af / 0x2b0, by half a chance, n * 0.1 of its amount (at least 1, n
   the gang's size) is sold into the store and counted at its price; the loot list goes to the master (0x19e6,
   "_NACHRICHTEN_HS_74") and the owner is told 0x19e8 ("_NACHRICHTEN_HS_27"); a failed one tells the master 0x19e7
   ("_NACHRICHTEN_HS_75") and the owner 0x19e9. The spy report moves out of the guild and the record is freed. Stages
   -2 / -1 send the gang back to the guild and free it.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its sends in place, so the watch is bound in place (he_WatchCatchesHere) and the accusation's crime read
   in the run that made it (burglary.crime); its news are notices */
void he_RunBurglary(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b, *g, *gb;
  AIOBJ *room = 0, *stall, *store = 0, *it;
  AICHAR *c, *owner, *master = 0, *guard;
  HEEVENT *w;
  HEEVENT *patrol;
  AIPLAYERREC *fin;
  CRIME *cr;
  char text[0x200];
  char line[0x100];
  int k, ok, amt, skill, slot;
  int n = 0;
  AIOBJ *report = 0;
  float know, sk;

  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, x->burglary.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        he_ErrandJoin(ev, c);
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], b->id, -1, 0, 1, "Einbruch");
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 4, 0);
    ev->stage = 1;
    return;
  case 1:
    b = gm_BuildQuery(1, 1, x->burglary.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0 &&
          AI_SCENE(c) != 0 && sv_IsAtDoor(c, b) == 0) {
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 4, 0);
        return;
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = 2;
    return;
  case 2:
    b = gm_BuildQuery(1, 1, x->burglary.target);
    if (b != 0) {
      HEDETECT d;

      owner = &ai_Chars[b->owner];
      d.bld = b;
      d.range = 5000.0f;
      d.ev = ev;
      d.found = 0;
      if (he_WatchCatchesHere(&d) == HE_CAUGHT) {
        patrol = d.found;
        x->burglary.watch = patrol->id;
        slot = gv_Accuse(0x17, 1, ai_Chars[ev->charId].netId, owner->netId, b->id);
        cr = slot != -1 ? (CRIME *)cm_GetSlotValue(slot) : 0;
        x->burglary.crime = cr != 0 ? cr->id : -1;
        x->burglary.guardBuilding = patrol->patrol.start;
        ev->stage = 3;
        ev->end = ai_Clock;
        return;
      }
    }
    ev->stage = 5;
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0xf, 0);
    return;
  case 3:
    b = gm_BuildQuery(1, 1, x->burglary.target);
    w = he_FindEvent(1, 1, x->burglary.watch);
    if (b == 0 || w == 0 || w->patrol.wait != ev->id || x->burglary.crime == -1) {
      ev->stage = -1;
      return;
    }
    guard = &ai_Chars[w->charId];
    cm_SendProofExecuted(x->burglary.crime, guard->netId);
    ev->stage = 4;
    gm_AddTime(&ev->end, 0, 10, 0);
    return;
  case 4:
    w = he_FindEvent(1, 1, x->burglary.watch);
    if (w == 0)
      ev->stage = -1;
    else if (w->patrol.wait == ev->id)
      gm_AddTime(&ev->end, 0, 6, 0);
    else {
      b = gm_BuildQuery(1, 1, x->burglary.target);
      if (b != 0) {
        /* the port's: the original sent the guard building its reward uninitialised when there was no guard or
           master (the guild gone); a shared run sends the same everywhere, none */
        int reward = 0;

        g = gm_BuildQuery(1, 1, x->burglary.guild);
        if (g != 0)
          master = gm_FindChar(ai_Chars[g->owner].netId);
        guard = &ai_Chars[w->charId];
        if (guard != 0 && master != 0) {
          reward = gm_PlayerFactor(util_Random(200) + 0x226, ai_TownSlot);
          txt_Format(text, TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_ENTDECKT, b,
                     reward, guard->id);
          he_Notice(master->netId, master->netId, text, 1, 0x5f0, "_NACHRICHTEN_HS_76");
          txt_Format(text,
                     TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_ENTDECKT_STADTWACHE, b,
                     reward);
          he_Notice(guard->netId, guard->netId, text, 1, 0x5f0, "_NACHRICHTEN_HS_77");
          cm_SendMoveGoodsUnchecked(guard->netId, master->netId, ai_TownSlot,
                                    reward);
        }
        gb = gm_BuildQuery(1, 1, x->burglary.guardBuilding);
        if (gb != 0) {
          cm_BeginFieldBlock(gb, gb->id);
          cm_AddFieldValues(4, 1, AI_FIELD(AIBLD, earnings), &reward);
          cm_SendFieldDeltas();
        }
      }
      for (k = 0; k < 8; k++) {
        if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0)
          gm_AddHealth(c->id, -100 - util_Random(100));
      }
      g = gm_BuildQuery(1, 1, x->burglary.guild);
      if (g != 0) {
        room = gm_GetGebaeudeHauptraum(g);
        for (k = 0; k < 8; k++) {
          if (ev->ids[k] != -1) {
            cm_SendChrStop(ev->ids[k]);
            cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                   "Entdeckt");
          }
        }
      }
      ev->stage = -1;
    }
    return;
  case 5:
    b = gm_BuildQuery(1, 1, x->burglary.target);
    g = gm_BuildQuery(1, 1, x->burglary.guild);
    if (g != 0)
      master = gm_FindChar(ai_Chars[g->owner].netId);
    if (b == 0 || master == 0) {
      ev->stage = -1;
      return;
    }
    owner = &ai_Chars[b->owner];
    if (owner == 0) {
      ev->stage = -1;
      return;
    }
    if (g != 0) {
      room = gm_GetGebaeudeHauptraum(g);
      store = gm_Query(AI_BLD_OBJECTS(g), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
      for (k = 0; k < 8; k++) {
        if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
          cm_SendChrStop(ev->ids[k]);
          cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                 "Einbruch");
          n++;
          gm_SkillPoints(c, 2);
          he_ErrandMoveOut(ev, c);
        }
      }
      for (report = gm_Query(AI_BLD_OBJECTS(g), 1, 0, ob_WEIHPLAKETTE_1); report != 0;
           report = gm_QueryNext()) {
        if (report->report.bld == b->id)
          break;
      }
      if (report != 0)
        know = (float)(report->report.know * 0.01);
      else
        know = 0.0f;
      if (0.001f > know)
        know = 0.001f;
      owner = &ai_Chars[b->owner];
      skill = gm_BuildingSkill(b, 7, 1);
      sk = skill * 0.01f;
      ok = util_RandomF() < (know = (float)(know - sk * 0.35));
    } else
      ok = 0;
    if (he_NoProtectionEvent(b) == 0)
      ok = 0;
    gv_Accuse(0x17, 1, ai_Chars[g->owner].netId, owner->netId, b->id);
    if (ok) {
      char loot[0x400];
      int vals[2];
      int money;

      strcpy(loot, "");
      memset(loot + 1, 0, sizeof(loot) - 1);
      b = gm_BuildQuery(1, 1, x->burglary.target);
      stall = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
      gm_BuildingValues(b, vals);
      money = vals[0];
      money = (int)((util_Random(50) * 0.001f + 1.0) * money);
      money = (int)((gm_BuildingSkill(g, 1, 1) * 0.0025f + 1.0f) * money);
      money = money < 0 ? 0 : money;
      txt_Format(line, (intptr_t)"$Z%T$A", money);
      strcat(loot, line);
      cm_SendMoveGoodsUnchecked(master->netId, owner->netId, ai_TownSlot,
                                money);
      cm_BeginFieldBlock(g, g->id);
      cm_AddFieldValues(4, 1, AI_FIELD(AIBLD, loot), &money);
      cm_SendFieldDeltas();
      if (stall != 0) {
        if (store != 0) {
          for (it = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5); it != 0; it = gm_QueryNext()) {
            if (util_Random(100) > 0x32 && it->proto != ob_MOSCHUS && it->proto != ob_LAVENDEL &&
                it->proto != ob_JASMIN && it->proto != ob_ROSE && it->proto != ob_FLACHS &&
                it->proto != ob_PFLANZENFARBSTOFF && it->proto != ob_KROETENAUGE && it->proto != ob_FLEDERMAUSBLUT &&
                it->proto != ob_SPINNENBEIN) {
              amt = gm_ListAmount(stall, it);
              amt = (int)(amt * (n * 0.1));
              if (amt < 1)
                amt = 1;
              sprintf(line, "%i %s$A", amt,
                      txt_Ptrs[TXT_OBJ_KEIN_OBJEKT_NAME + 2 * it->proto]);
              strcat(loot, line);
              cm_SendExSellObject(store->objId, stall->objId, it->proto, amt,
                                  ai_TownSlot, 0);
              money = (int)(gm_GoodsPrice(it->proto, ai_TownSlot) * amt + money);
            }
          }
        } else
          strcpy(loot, txt_Ptrs[TXT_MN_DIEBESGILDE_EINBRUCH_NEW1]);
      }
      fin = gm_PlayerRecord(master);
      if (fin != 0)
        fin->burglaryTakings += money;
      cm_SendRoundIncome(g, money); /* the port's: on every machine (cm.c) */
      if (ai_IsHuman(master)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_SPIELERVERSUCH_GELUNGEN,
                   TXT_MN_DIEBESGILDE_ENTFUEHRUNG_DIEB, owner->id, b);
        strcat(text, loot);
        he_NoticeQuickjump(master->netId, master->netId, text, 1, 0x5f0, b->id, -1, 0, "_NACHRICHTEN_HS_74");
      }
      if (ai_IsHuman(owner)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_OPFERVERSUCH_GELUNGEN, b,
                   money);
        he_NoticeQuickjump(owner->netId, owner->netId, text, 0, 0x5f0, b->id, -1, 0, "_NACHRICHTEN_HS_27");
      }
    } else {
      b = gm_BuildQuery(1, 1, x->burglary.target);
      if (b != 0) {
        if (ai_IsHuman(master)) {
          txt_Format(
              text, TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_SPIELERVERSUCH_MISSLUNGEN,
              owner->id, b, TXT_MN_DIEBESGILDE_ENTFUEHRUNG_DIEB);
          he_NoticeQuickjump(master->netId, master->netId, text, 1, 0x5f0, b->id, -1, 0, "_NACHRICHTEN_HS_75");
        }
        if (ai_IsHuman(owner)) {
          txt_Format(text,
                     TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_OPFERVERSUCH_MISSLUNGEN,
                     b);
          he_NoticeQuickjump(owner->netId, owner->netId, text, 1, 0x5f0, b->id, -1, 0, 0);
        }
      }
    }
    if (report != 0 && (gb = gm_BuildQuery(1, 1, x->burglary.guild)) != 0)
      cm_SendMoveObject(gb->id, -1, report->objId);
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    g = gm_BuildQuery(1, 1, x->burglary.guild);
    if (g != 0)
      room = gm_GetGebaeudeHauptraum(g);
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        cm_SendChrStop(ev->ids[k]);
        if (g != 0 && room != 0)
          cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                 "Einbruch");
        else
          cm_SendChrGotoBuilding(ev->ids[k], -1, -1, 0, 0, "Einbruch");
        he_ErrandMoveOut(ev, c);
      }
    }
    he_FreeEvent(ev);
    return;
  }
}
/* 0x5628e0, the run handler of the building spying event 0x40 ("GebSpionage", HEEVENT.buildingSpying; alloc handler
   he_AllocDueInOne): stage 0 sends the spies (sv_MoveToGroup into the event) to the target building (none:
   cancelled), 10 minutes; stage 1 waits (5 minutes more) until every spy with a model stands at the door with its
   actions done, then sets the spying time: the target's rank * 120 * 252 / the spies' mean skill 2 points (at least 1),
   by their number, at most 2880 minutes (no spy: freed). Stage 2 brings them back to their building and writes the
   report (message 0x5e, HESPYREPORT): a tenth of the owner's worth (at most 1.6 million), the price of the target's
   store goods, its skill 7 (its burglary protection) and the knowledge: n * the mean skill 2 points (at least 42) / 4
   by the target's rank, + a random -2 .. 1, within 2 .. 100; a player master (kind 6 / 7) without a character of the
   building with the flag 1 (+0x1b4) gets the message box 0x19f8 ("_NACHRICHTEN_HS_78", a quick jump to the main
   object). The record is freed. Stages -2 / -1 send the spies back and free it.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draw from the events'
   stream, its sends (the report too) in place, its news a notice */
void he_RunBuildingSpying(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b, *g;
  AIOBJ *room = 0, *stall, *it, *obj;
  AICHAR *c, *owner, *master, *spy = 0, *p;
  char text[0x400];
  int k, n, sum, all, worth, know;
  double mean;
  float t, v, amt;

  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, x->buildingSpying.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      c = gm_FindChar(ev->ids[k]);
      if (c != 0) {
        cm_SendChrStop(c->netId);
        cm_SendChrGotoBuilding(c->netId, b->id, -1, 0, 1, "GebSpionage");
        he_ErrandJoin(ev, c);
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 10, 0);
    ev->stage = 1;
    return;
  case 1:
    all = 1;
    b = gm_BuildQuery(1, 1, x->buildingSpying.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    for (k = 0; k < 8; k++) {
      c = gm_FindChar(ev->ids[k]);
      if (c != 0 && AI_SCENE(c) != 0 && sv_IsAtDoor(c, b) == 0 &&
          CH_ACTIONS(AI_SCENE(c)) != 0)
        all = 0;
    }
    if (all != 0) {
      sum = 0;
      n = 0;
      for (k = 0; k < 8; k++) {
        c = gm_FindChar(ev->ids[k]);
        if (c != 0) {
          sum += gm_SkillPoints(c, 2);
          n++;
        }
      }
      if (n == 0)
        break;
      sum /= n;
      mean = 1.0 > sum ? 1.0 : sum;
      b = gm_BuildQuery(1, 1, x->buildingSpying.target);
      if (b == 0) {
        ev->stage = -1;
        return;
      }
      t = (float)((gm_BuildingRank(b) * 120.0) * (252.0f / (int)mean) / n);
      t = 2880.0f < t ? 2880.0f : t;
      ev->start = ai_Clock;
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, (int)t, 0);
      ev->stage = 2;
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 5, 0);
    return;
  case 2:
    g = gm_BuildQuery(1, 1, x->buildingSpying.home);
    if (g == 0) {
      ev->stage = -1;
      return;
    }
    master = gm_FindChar(ai_Chars[g->owner].netId);
    room = gm_GetGebaeudeHauptraum(g);
    sum = 0;
    n = 0;
    for (k = 0; k < 8; k++) {
      c = gm_FindChar(ev->ids[k]);
      if (c != 0) {
        sum += gm_SkillPoints(c, 2);
        spy = c;
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                               "GebSpionage");
        he_ErrandMoveOut(ev, c);
        n++;
      }
    }
    if (n == 0) {
      he_FreeEvent(ev);
      return;
    }
    sum /= n;
    sum = (int)(42.0f > sum ? 42.0f : sum);
    b = gm_BuildQuery(1, 1, x->buildingSpying.target);
    if (b == 0) {
      ev->stage = -1;
      return;
    }
    {
      HESPYREPORT rec;

      owner = &ai_Chars[b->owner];
      stall = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
      worth = gm_GetWorth(owner->id);
      if (worth >= 1600000)
        worth = 1600000;
      rec.worth = (int)(worth * 0.1);
      worth = 0;
      if (stall != 0) {
        for (it = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5); it != 0; it = gm_QueryNext()) {
          amt = (float)gm_ListAmount(stall, it);
          worth += (float)(amt * gm_GoodsPrice(it->proto, ai_TownSlot));
        }
      }
      v = (float)n * sum * 0.25f;
      know = (int)(v / gm_BuildingRank(b));
      know += util_Random(4) - 2;
      if (know > 100)
        know = 100;
      else if (know < 2)
        know = 2;
      rec.when = ai_Clock;
      rec.bld = b->id;
      rec.goodsValue = worth;
      rec.burglaryProtection = gm_BuildingSkill(b, 7, 1);
      rec.know = know;
      cm_SendSpyReport(g, &rec);
    }
    if (ai_IsHuman(master)) {
      p = gm_FindCharacterByMaster(g);
      if (spy != 0 && (p == 0 || (p->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_SPIONAGE_EVENT_SPIELERVERSUCH_GELUNGEN,
                   spy->id, owner->id, b);
        obj = gm_BuildingMainObject(g);
        he_NoticeQuickjump(master->netId, master->netId, text, 1, 0x5f0, x->buildingSpying.home, obj->objId, 0,
                           "_NACHRICHTEN_HS_78");
      }
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    g = gm_BuildQuery(1, 1, x->buildingSpying.home);
    if (g != 0)
      room = gm_GetGebaeudeHauptraum(g);
    for (k = 0; k < 8; k++) {
      c = gm_FindChar(ev->ids[k]);
      if (c != 0) {
        cm_SendChrStop(ev->ids[k]);
        if (g != 0)
          cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                 "GebSpionage");
        he_ErrandMoveOut(ev, c);
      }
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x563070, the allocation handler of the ambush event 0x48 (he_RunAmbush): the due clock and the give-up time are now,
   the give-up time 48 hours ahead and the due clock 1 second ahead */

void he_AllocAmbush(HEEVENT *ev) {
  HEEVENT *x = ev;

  ev->end = ai_Clock;
  x->ambush.until = ai_Clock;
  gm_AddTime(&x->ambush.until, 0x30, 0, 0);
  gm_AddTime(&ev->end, 0, 0, 1);
}

/* 0x5630f0, the run handler of the ambush event 0x48 ("\334berfall", HEEVENT.ambush; alloc handler he_AllocAmbush):
   waits for its cm slot (HEEVENTVIEW.exSlot) first. Stage 0 sends the gang to the place (with option 2: sv_MoveToGroup
   into the event, their mean skills[2]; no member: the event ends) and waits 30 minutes. Stage 1 (option 2) checks that
   every member stands within 25000 of the place (scene object, d3_PointToWorld), lets them idle (he_CharacterBehavior)
   and, when they all do, picks up to three transports (event 15) of other characters (all of one owner) not taken
   yet whose cart stands within 1500 of the place or whose goods' value suits the gang's level (skill / 42: 0 ..
   5 from 100 .. 500 up to above 700); when one was taken, with a chance of 80 of 100 (30 while an event 0x51 runs,
   none with gm_AllowAll) and no fight 3 running (cm_FindPartyOfKind), the gang raids them: a fight party (CMPARTY kind
   3, flags 0xa2, variant 1 | 8 at a "STADT" place) of the gang's building owner against the transports' owner, the
   carts' objects in fight.carts, the carts' escorts armed (ai_ArmGateGuards; one cart of escort 2: kinds 2 and 1), the
   gang as raiders, in 15 minutes (stage 2). Else it waits 10 .. 14 minutes more until the event's time is up (then the
   cm ends it). Stage 2 waits for the party's slot (no party: cm slot 1), stage 3 waits (5 minutes) while the party
   runs, then ends a second later. Stages -2 / -1 send the gang (option 2) home and free the record.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine as the active copy ran it:
   its draws from the events' stream (the passive copies' own waits of the stage 1 drew from their machines' rand()),
   its sends in place, the party too, whose id it keeps in the run that made it (stage 2 takes it at once). The
   party's host is the human of the first index still playing (ai_FirstHomePlayer), where the original's was its
   machine's player, as the attack's (he_RunAttack). The transports it looks at are their copies on each machine,
   their creation's fields (the cart, the character) alike */
void he_RunAmbush(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b;
  AICHAR *c;
  HEEVENT *t, *busy;
  AIOBJ *cart;
  AIOBJ *cartObj[3];
  HEEVENT *carts[3];
  D3OBJECT *o;
  D3VECTOR4 pos;
  AICHAR *host;
  CMPARTY *made;
  int k, n, all, nearby, rich, scene, owner, chance, value, level;

  switch (ev->stage) {
  case 0:
    n = 0;
    x->ambush.skill = 0;
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        he_ErrandJoin(ev, c);
        cm_SendChrGotoBuilding(ev->ids[k], -1, -1, x->ambush.place, 1, "\334berfall");
        x->ambush.skill += c->skills[AI_SKILL_STEALTH];
        n++;
      }
    }
    if (n != 0)
      x->ambush.skill /= n;
    else {
      he_View(ev)->exSlot = cm_SendExSetHE(-1, ev);
      x->ambush.skill = 0;
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0x1e, 0);
    ev->stage++;
    return;
  case 1:
    all = 1;
    cartObj[0] = 0;
    cartObj[1] = 0;
    cartObj[2] = 0;
    n = 0;
    owner = -1;
    scene = d3_CurrentScene;
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    o = d3_FindObject(0, 0x100, 0, x->ambush.place);
    if (o != 0)
      d3_PointToWorld(o, &o->pos, &pos.v);
    /* the port's: a member not in the town is not at the place: a body in an interior stands in its coordinates,
       each machine's display (the original read them on its one machine), and one without a body has no place
       (the original read his scene character unchecked, 0x5632cd) */
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0 &&
          (AI_SCENE(c) == 0 || !ch_InTown(AI_SCENE(c)) ||
           d3_VecEqual(ch_Pos(AI_SCENE(c)), &pos.v, 25000.0f) == 0)) {
        all = 0;
        break;
      }
    }
    /* the port's: without the place pos is never set (the original walked them near it, 0x563303), and the walks
       near it would differ between the machines */
    if (o != 0)
      he_CharacterBehavior(ev, &pos.v);
    busy = he_FindEvent(1, 0, HE_EVT_RAUBRITTER);
    t = he_FindEvent(1, 0, HE_TRANSPORT);
    for (; all != 0 && o != 0 && t != 0 && n < 3; t = he_NextEvent()) {
      AIGOODSLIST goods;
      CHARACTER *task;

      if (t->transport.ambushed != 0 || t->charId == ev->charId ||
          (owner != -1 && owner != (int)ai_Chars[t->charId].netId))
        continue;
      nearby = 0;
      rich = 0;
      cart = gm_FindObjectInst(t->transport.cart);
      if (cart == 0)
        continue;
      task = AI_OBJ_VIEW(cart)->sceneObj;
      if (d3_VecEqual(ch_Pos(task), &pos.v, 1500.0f) != 0)
        nearby = 1;
      gm_CartGoodsList(cart, &goods);
      value = goods.value;
      if (value <= 0)
        continue;
      level = (int)(x->ambush.skill * 0.023809524f);
      if (level == 0 && value > 100 && value < 500)
        rich = 1;
      else if (level == 1) {
        if (value > 200 && value < 750)
          rich = 1;
      } else if (level == 2) {
        if (value > 300 && value < 1000)
          rich = 1;
      } else if (level == 3) {
        if (value > 500 && value < 1500)
          rich = 1;
      } else if (level == 4) {
        if (value > 600 && value < 1750)
          rich = 1;
      } else if (level == 5 && value > 700)
        rich = 1;
      if (rich != 0 || nearby != 0) {
        carts[n] = t;
        owner = ai_Chars[t->charId].netId;
        t->transport.ambushed = 1;
        cartObj[n] = gm_Query(0, 2, 7, 1, t->transport.cart);
        n++;
      }
    }
    chance = busy != 0 ? 30 : 80;
    if (gm_AllowAll)
      chance = 0;
    d3if_SelectScene(scene, 1);
    if (n != 0 && cm_FindPartyOfKind(3, -1) == 0 &&
        util_Random(100) > chance) {
      CMPARTY party;

      b = gm_BuildQuery(1, 1, ev->fromId);
      if (b == 0)
        break;
      memset(&party, 0, sizeof(party));
      party.kind = 3;
      party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
      party.targetId = -1;
      party.used = 2;
      party.host = (host = ai_FirstHomePlayer()) != 0 ? host->netId : -1;
      party.members[0] = ai_Chars[b->owner].netId;
      party.members[1] = owner;
      party.fight.flags = CM_FIGHT_AMBUSH;
      if (o != 0 && strstr(o->name, "STADT") != 0)
        party.fight.flags |= CM_FIGHT_IN_TOWN;
      for (k = 0; k < 16; k++) {
        party.fight.attackers[k] = -1;
        party.fight.defenders[k] = -1;
      }
      for (k = 0; k < 3; k++) {
        if (cartObj[k] != 0)
          party.fight.carts[k] = cartObj[k]->objId;
        else
          party.fight.carts[k] = -1;
      }
      for (k = 0; k < n; k++) {
        if (cartObj[k]->cart.escort == 2 && n == 1) {
          ai_ArmGateGuards(&party, cartObj[k]->cart.escort);
          ai_ArmGateGuards(&party, 1);
        } else
          ai_ArmGateGuards(&party, cartObj[k]->cart.escort);
      }
      party.fight.attackerBld = b->id;
      memcpy(party.fight.attackers, ev->ids, sizeof(ev->ids));
      party.time = ai_Clock;
      gm_AddTime(&party.time, 0, 0xf, 0);
      made = (CMPARTY *)cm_GetSlotValue(cm_SendNewParty(&party));
      x->ambush.party = made != 0 ? made->id : -1;
      ev->end = ai_Clock;
      ev->stage = 2;
      return;
    }
    if (gm_CompareTime(&ai_Clock, &x->ambush.until) < 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, util_Random(5) + 10, 0);
      return;
    }
    he_View(ev)->exSlot = cm_SendExSetHE(-1, ev);
    return;
  case 2:
    if (x->ambush.party == -1) {
      he_View(ev)->exSlot = cm_SendExSetHE(1, ev);
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 1, 0);
    ev->stage = 3;
    return;
  case 3:
    if (cm_PartyById(x->ambush.party) != 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 5, 0);
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = -1;
    return;
  case -2:
  case -1:
    b = gm_BuildQuery(1, 1, ev->fromId);
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        if (b != 0)
          cm_SendChrGotoBuilding(c->netId, b->id, -1, 0, 0, "\334berfall");
        he_ErrandMoveOut(ev, c);
      }
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x563980, the allocation handler of the events 0x31, 0x40, 0x49 and 0x75: the due clock is the game clock plus 1 second */

void he_AllocDueInOne(HEEVENT *ev) {
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, 0, 0, 1);
}
/* 0x5639c0, the run handler of the attack event 0x49 ("Angriff"; alloc handler he_AllocDueInOne): a gang (ids[]) from
   the building `start` attacks the building `target` (HEEVENT.attack, laid out as the raid's, as he_RunRaid).
   Stage 0 sends the gang to the target (no target or start building: freed), 10 minutes; stage 1 waits (10 minutes)
   while a member's scene character has actions queued, then stage 2 in a second. Stage 2 (no target: ends) rolls
   random(0x4b) + 100 * the start building's spy report on the target (object 0xca: (reportKnow + 100) / 100, else 1;
   10 with gm_AllowAll) against 125 * (1 + 0.01 * the target's skill 5): above it a fight party of kind 3 (variant 2:
   up to six living people of the target against up to six of the gang, in 30 minutes) is posted (stage 3), but with
   no defender or no attacker the target is looted (cm_LootStock, the start building's roundIncome counts it, the
   message boxes 0x1c54 to the owner and 0x1c55 to the event's character; stage 5); either way the spy report moves
   out of the start building. Not above it the attack fails (0x114b with the start building's fight role to the
   event's character, 0x1c56 to a player owner; stage 5). Stage 3 waits for the party's slot and keeps its id (stage
   4), stage 4 waits (5 minutes) until the party is over (stage 5 in a second); stages 5 / -2 / -1 send the gang to
   the start building's main room and free the record.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its sends in place, the party too, whose id it keeps in the run that made it (stage 3 takes it at once);
   its news are notices. The party's host is the human of the first index still playing (ai_FirstHomePlayer), where
   the original's was its machine's player: the parties' decisions give a host who is no member's place to the first
   human member, else to the last member, a computer (cmscene.c cm_CheckMaster) */
void he_RunAttack(HEEVENT *ev) {
  AIBLD *b, *home;
  AICHAR *c, *owner, *me, *host;
  AIOBJ *o, *room = 0;
  CMPARTY party, *made;
  char text[0x800];
  int i, n, k, loot, role;
  float chance = 1.0f, defence;

  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, ev->attack.target);
    home = gm_BuildQuery(1, 1, ev->attack.start);
    /* the port's: fixes the original's stages 0 and 1, which read every member of the gang without a test (0x563a69,
       0x563ae4): an attack whose member is gone ends, here as one without its buildings, before anyone set off */
    if (b == 0 || home == 0 || he_GangMemberGone(ev))
      break;
    for (i = 0; i < 8; i++) {
      if (ev->ids[i] != -1) {
        c = gm_FindChar(ev->ids[i]);
        cm_SendChrStop(ev->ids[i]);
        cm_SendChrGotoBuilding(ev->ids[i], b->id, -1, 0, 0, "Angriff");
        he_ErrandJoin(ev, c);
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 10, 0);
    ev->stage = 1;
    return;
  case 1:
    if (he_GangMemberGone(ev)) {
      ev->stage = -1;
      return;
    }
    for (i = 0; i < 8; i++) {
      if (ev->ids[i] != -1 && AI_SCENE((c = gm_FindChar(ev->ids[i]))) != 0 &&
          CH_ACTIONS(AI_SCENE(c)) != 0) {
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 10, 0);
        return;
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = 2;
    return;
  case 2:
    b = gm_BuildQuery(1, 1, ev->attack.target);
    /* the port's: fixes the original's stage 2, which read the start building's objects without a test: an attack
       whose start building is gone ends, as at stage 0 */
    home = gm_BuildQuery(1, 1, ev->attack.start);
    if (b == 0 || home == 0) {
      ev->stage = -1;
      return;
    }
    owner = &ai_Chars[b->owner];
    me = &ai_Chars[ev->charId];
    defence = (float)(gm_BuildingSkill(b, 5, 1) * 0.01 + 1.0);
    o = gm_Query(AI_BLD_OBJECTS(home), 1, 0, ob_WEIHPLAKETTE_1);
    for (; o != 0; o = gm_QueryNext())
      if (o->report.bld == b->id)
        break;
    if (o != 0)
      chance = (float)((o->report.know + 100.0) * 0.01);
    if (gm_AllowAll != 0)
      chance = 10.0f;
    if ((float)util_Random(0x4b) + chance * 100.0f > defence * 125.0f) {
      memset(&party, 0, sizeof(party));
      party.kind = 3;
      party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
      party.targetId = b->id;
      party.used = 2;
      party.host = (host = ai_FirstHomePlayer()) != 0 ? host->netId : -1;
      party.members[0] = me->netId;
      party.members[1] = owner->netId;
      party.fight.flags = CM_FIGHT_ASSAULT;
      for (i = 0; i < 16; i++) {
        party.fight.attackers[i] = -1;
        party.fight.defenders[i] = -1;
      }
      n = 0;
      for (i = 0; i < 768 && n < 6; i++) {
        if (ai_Chars[i].lifeState != 0 && ai_BuildingOf(ai_Chars[i].workplace) == b) {
          party.fight.defenders[n] = ai_Chars[i].netId;
          n++;
        }
      }
      for (i = 0; i < 3; i++)
        party.fight.carts[i] = -1;
      home = gm_BuildQuery(1, 1, ev->attack.start);
      party.fight.attackerBld = home->id;
      k = 0;
      for (i = 0; i < 8 && k < 6; i++) {
        if (ev->ids[i] != -1) {
          party.fight.attackers[k] = ev->ids[i];
          k++;
        }
      }
      if (k != 0 && n != 0) {
        party.time = ai_Clock;
        gm_AddTime(&party.time, 0, 0x1e, 0);
        made = (CMPARTY *)cm_GetSlotValue(cm_SendNewParty(&party));
        ev->attack.party = made != 0 ? made->id : -1;
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 0, 1);
        ev->stage = 3;
      } else {
        home = gm_BuildQuery(1, 1, ev->attack.start);
        b = gm_BuildQuery(1, 1, ev->attack.target);
        loot = cm_LootStock(b, home, &ai_Chars[ev->charId], &ai_Chars[b->owner]);
        if (home != 0)
          cm_SendRoundIncome(home, loot); /* the port's: on every machine (cm.c) */
        txt_Format(text, TXT_NEV_KAMPF_UEBERFALL_KEINE_SOELDNER_OPFER, b, loot);
        he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
        txt_Format(text, TXT_NEV_KAMPF_UEBERFALL_KEINE_SOELDNER_TAETER,
                   b->owner, b, loot);
        he_NoticeQuickjump(ai_Chars[ev->charId].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 0, 1);
        ev->stage = 5;
      }
      if (o != 0 && (home = gm_BuildQuery(1, 1, ev->attack.start)) != 0)
        cm_SendMoveObject(home->id, -1, o->objId);
      return;
    }
    home = gm_BuildQuery(1, 1, ev->attack.start);
    b = gm_BuildQuery(1, 1, ev->attack.target);
    role = cm_FightRole(home) + TXT_K_ALLGEMEIN_ORGAS;
    txt_Format(text, TXT_K_B2B_EVENT_ANGREIFER_TARNUNG_NICHT_DURCHSCHAUT, role,
               b->owner, b, role);
    he_NoticeQuickjump(ai_Chars[ev->charId].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
    if (ai_IsHuman(&ai_Chars[b->owner])) {
      txt_Format(text, TXT_NEV_KAMPF_TARNUNG, b);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
    }
    ev->stage = 5;
    return;
  case 3:
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 1, 0);
    ev->stage = 4;
    return;
  case 4:
    if (cm_PartyById(ev->attack.party) != 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 5, 0);
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = 5;
    return;
  case 5:
  case -2:
  case -1:
    home = gm_BuildQuery(1, 1, ev->attack.start);
    if (home != 0)
      room = gm_GetGebaeudeHauptraum(home);
    for (i = 0; i < 8; i++) {
      if (ev->ids[i] != -1 && (c = gm_FindChar(ev->ids[i])) != 0) {
        cm_SendChrStop(c->netId);
        /* the port's: fixes the original's end, which read the start building's main room without a test (0x56426a):
           without one the gang walks to the building, as it set off to the target's */
        if (home != 0)
          cm_SendChrGotoBuilding(c->netId, home->id, room != 0 ? room->objId : -1, 0, 0, "Angriff");
        he_ErrandMoveOut(ev, c);
      }
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x5642e0, the allocation handler of the fire event 0x4e (HEEVENT.fire), as the storm's he_AllocStorm: the buildings
   of kind 6 (gm_BuildQuery (1, 6) / gm_BuildNext) that are no home / type 10, have a scene object and are not of a
   building type of kind 3 are collected (at most 0x100); blds[1..15] = -1, blds[0] is the target: the event's own
   building, else a random pick of the list; the ones whose scene position (d3_PointToWorld) lies within radius of
   the target's become blds[1..15]; center is the target's id. The due clock is now; after the hour 20 it is moved to
   the next year field at 8 .. 17 o'clock, but the clock is then set to now again and only an hour below 7 is moved
   to 8 .. 17 */
void he_AllocFire(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *list[0x100];
  AIBLD *b, *c;
  const AIBLDPROTO *t;
  D3OBJECT *o;
  D3VECTOR4 p1, p2;
  unsigned short n = 0, k = 1;
  int i;

  for (b = gm_BuildQuery(1, 6); b != 0; b = gm_BuildNext()) {
    t = &ai_BldProtos[b->type];
    if (gm_IsCountrySite(b) == 0 && gm_IsMarketplace(b) == 0 && AI_BLD_VIEW(b)->object != 0 &&
        t->kind != gt_BRUNNEN)
      list[n++] = b;
  }
  for (i = 1; i < 0x10; i++)
    x->fire.buildings[i] = -1;
  if (x->fire.buildings[0] == -1) {
    c = list[util_Random(n)];
    x->fire.buildings[0] = c->id;
  } else {
    c = gm_BuildQuery(1, 1, x->fire.buildings[0]);
  }
  for (i = 0; i < n && k < 0x10; i++) {
    b = list[i];
    o = AI_BLD_VIEW(b)->object;
    d3_PointToWorld(o, &o->pos, &p1.v);
    o = AI_BLD_VIEW(c)->object;
    d3_PointToWorld(o, &o->pos, &p2.v);
    if (b != c && d3_VecEqual(&p1.v, &p2.v, (float)x->fire.radius) != 0)
      x->fire.buildings[k++] = b->id;
  }
  x->fire.center = c->id;
  ev->end = ai_Clock;
  if (ev->end.hour > 20) {
    ev->end.hour = util_Random(10) + 8;
    ev->end.year++;
  }
  ev->end = ai_Clock;
  if (ev->end.hour < 7)
    ev->end.hour = util_Random(10) + 8;
}
/* 0x5644e0, the run handler of the fire event 0x4e (HEEVENT.fire; alloc handler he_AllocFire): stage 0 plays the voice
   "Brand_Beginn"; stage 1 (when due) picks the nearest of blds[] (not -1, not center) to the center building by the
   scene positions (d3_PointToWorld, at most 1e8 away) as the new center (none: -1); stage 2 (no center: on to 3)
   sets the center's entry in blds[] to -1 and sends the explosion message 0x4f for it (to the event's character,
   the building, 25, the flag 1 and this event's id), back to stage 1 in 10 minutes; stage 3 waits (10 minutes) while
   a burning event 0x4f of this fire runs, then plays "Brand_Ende" and frees the record; stages -2 / -1 free it.
   The port's: the town's record runs in the events' region on every machine, its burnings made in place, its voices
   played on every machine, where the original's ran on the machine of the player it was posted to (flag 1). The
   burning's message is cleared first: the original's left its words beyond those it set as the stack held them, and
   the burning keeps them (its last voice's tick, voiceAt) */
void he_RunFire(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *c, *b;
  HEEVENT *e;
  D3VECTOR4 p1, p2;
  AIBLD *nearest = 0;
  float best = 100000000.0f;
  float dx, dy, dz, d;
  int k;

  switch (ev->stage) {
  case 0:
    snd_QueueVoice(-8, 0, "Brand_Beginn", -1, 100);
    ev->stage++;
    return;
  case 1:
    c = gm_BuildQuery(1, 1, x->fire.center);
    for (k = 0; k < 16; k++) {
      if (c != 0 && x->fire.buildings[k] != -1 && x->fire.buildings[k] != c->id &&
          (b = gm_BuildQuery(1, 1, x->fire.buildings[k])) != 0) {
        d3_PointToWorld(AI_BLD_VIEW(c)->object, &AI_BLD_VIEW(c)->object->pos, &p1.v);
        d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &p2.v);
        dx = p1.x - p2.x;
        dy = p1.y - p2.y;
        dz = p1.z - p2.z;
        d = (float)sqrt(dx * dx + dy * dy + dz * dz);
        if (d < best) {
          best = d;
          nearest = b;
        }
      }
    }
    if (nearest != 0)
      x->fire.center = nearest->id;
    else
      x->fire.center = -1;
    ev->end = ai_Clock;
    ev->stage++;
    return;
  case 2:
    if (x->fire.center != -1) {
      c = gm_BuildQuery(1, 1, x->fire.center);
      for (k = 0; c != 0 && k < 16; k++) {
        AIMSG m;

        if (x->fire.buildings[k] == c->id) {
          x->fire.buildings[k] = -1;
          memset(&m, 0, sizeof(m));
          m.type = HE_EVT_BRAND;
          m.to = ai_Chars[ev->charId].netId;
          m.fromId = c->id;
          m.time = ai_Clock;
          m.flags = 2;
          m.arg[0] = c->id;
          m.arg[1] = 0x19;
          m.ownerNews = 1;
          m.srcEvent = ev->id;
          cm_SendLongMessage(&m);
        }
      }
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 10, 0);
      ev->stage = 1;
      return;
    }
    ev->stage++;
    return;
  case 3:
    for (e = he_FindEvent(1, 0, HE_EVT_BRAND); e != 0; e = he_NextEvent()) {
      if (e->burning.fire == ev->id) {
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 10, 0);
        return;
      }
    }
    snd_QueueVoice(-8, 0, "Brand_Ende", -1, 100);
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  }
}
/* 0x564860, the allocation handler of the burning event 0x4f (HEEVENT.burning): helpers[] = -1, the due clock and the
   second clock are now, state 0; no building bld: the record is freed; else the burning time is scaled by the distance
   (d3_PointToWorld positions) to the nearest building of kind 3 (gm_NearestBuilding) times 0.001, at most 1.5
   (none: 1.0) */
void he_AllocBurn(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b, *n;
  D3VECTOR4 p1, p2;
  float dx, dy, dz;
  float
      scale; /* a float: the original keeps the 1.0f a load (fld dword [1.0f]) joined with the distance */

  memset(x->burning.helpers, -1, sizeof x->burning.helpers);
  ev->end = ai_Clock;
  ev->workClock = ai_Clock;
  x->burning.state = 0;
  b = gm_BuildQuery(1, 1, x->burning.building);
  if (b == 0) {
    he_FreeEvent(ev);
    return;
  }
  n = gm_NearestBuilding(b, 3);
  if (n != 0) {
    d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &p1.v);
    d3_PointToWorld(AI_BLD_VIEW(n)->object, &AI_BLD_VIEW(n)->object->pos, &p2.v);
    dx = p1.x - p2.x;
    dy = p1.y - p2.y;
    dz = p1.z - p2.z;
    scale = sqrt(dx * dx + dy * dy + dz * dz);
    scale *= 0.001;
  } else {
    scale = 1.0f;
  }
  scale = min(1.5, scale);
  he_View(ev)->exSlot = -1;
  x->burning.duration = (int)(x->burning.duration * scale);
}
/* 0x5649b0, the run handler of the burning event 0x4f (HEEVENT.burning; alloc handler he_AllocBurn): a posted event
   (opts 2) waits for its cm slot. Stage 0, every 4 minutes while state < 3 (the building gone: on to stage 1; its flag
   0x5a bit 0: stage -1): on the building's scene object the fire grows by one step: state 0 plays "Stichflamme_s"
   at it and, for the player's building, the voice "Brand_Betroffen" and (news) the message box 0x42d6; state 1
   attaches the loop "Brand_l"; the step's dummy ("dummy_FAHNE", "dummy_RAUCH_0", "dummy_BRAND", else the first)
   gives the place (+-32 in x / z, 20 down) where the script "specialEvents\hausbrand.esc" is run as
   "brand_he_<id>_<state>"; at state 1 a posted event sends the healthy characters of job kind 0 / 4 sent to the
   building (at most 16, helpers[]) to the nearest building of kind 3 to scoop water ("arbeit/schoepfen"). Stage 1,
   every 4 minutes: the building loses the worked minutes since the second clock / 3 in state (the burning time
   less that times the rain factor); the player hears "Brand_Zerstoert" (level 25 / 10 / 0 voices, at most every
   0x20d ticks); below state 3 back to stage 0; the helpers at the door ("dummy_TUER", 80 away) go back into the
   building, the others to the water; burnt down or gone: the event ends (cm_SendExSetHE). Stages -2 / -1: the
   helpers are sent back into the building, the three scripts stopped, the building's sound freed, the record freed.
   The port's: one record for the town in the events' region on every machine, where the original's copy on every
   machine played the flames and its active copy alone sent the helpers and burnt the building. The flames, their
   sounds and scripts are each machine's display; the owner's box is a notice, his voices play where he plays, and
   the last voice's tick counts on every machine for a human owner, where the original's counted on his machine */
void he_RunBurn(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b, *n;
  AICHAR *c;
  D3OBJECT *o;
  EVTSCRIPT *sc;
  struct SBSAMPLE *smp;
  struct D3SOUND *snd;
  int i, k, dmg, before, left, scene, voice;
  float f, f6;
  double r;

  if (he_View(ev)->exSlot != -1) {
    if (cm_GetSlotState(he_View(ev)->exSlot) == CM_SLOT_PENDING)
      return;
    he_View(ev)->exSlot = -1;
  }
  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, x->burning.building);
    if (b != 0 && (b->marks & AIBLD_FL_UNBUILT) != 0) {
      ev->stage = -1;
      return;
    }
    if (b != 0 && x->burning.state < 3) {
      D3VECTOR4 p = {{{-243.0f, -90.0f, 190.0f}}, 0.0f};
      char names[3][64] = {"dummy_FAHNE", "dummy_RAUCH_0", "dummy_BRAND"};
      char text[0x400];

      scene = d3_CurrentScene;
      if (AI_BLD_VIEW(b)->object != 0) {
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        if (x->burning.state == 1) {
          smp = sb_GetSample(0, "Brand_l");
          if (smp != 0) {
            snd = d3snd_Attach(smp, AI_BLD_VIEW(b)->object, 0x6b, 2200.0f);
            if (snd != 0)
              d3snd_Play(snd, 0, 0, 0);
          }
        } else if (x->burning.state == 0) {
          smp = sb_GetSample(0, "Stichflamme_s");
          if (smp != 0)
            d3snd_PlayAt(smp, AI_BLD_VIEW(b)->object, 0x6b, 2200.0f);
          if (b->owner == ai_PlayerId)
            snd_QueueVoice(-8, 0, "Brand_Betroffen", 0, 100);
          if (b->owner != AI_NO_CHAR && ai_IsHuman(&ai_Chars[b->owner]) && x->burning.news != 0) {
            txt_Format(text, TXT_GROSSBRAND, b);
            he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5ed, b->id, -1, 0, "");
          }
        }
        o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, names[x->burning.state]);
        if (o != 0)
          d3_PointToWorld(o, &o->pos, &p.v);
        else
          o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, "dummy_FAHNE");
        if (o != 0) {
          d3_PointToWorld(o, &o->pos, &p.v);
          p.x = p.x + util_Random(0x40) - 32.0f;
          p.z = p.z + util_Random(0x40) - 32.0f;
          p.y -= 20.0;
          sc = evt_Load("specialEvents\\hausbrand.esc");
          if (sc != 0) {
            sprintf(sc->name, "brand_he_%i_%i", ev->id, x->burning.state);
            evt_RunScriptArgs(sc, 3, (int)p.x, (int)p.y, (int)p.z);
            sc->group = 0;
          }
        }
      } else {
        he_View(ev)->exSlot = cm_SendExSetHE(-1, ev);
        return;
      }
      ev->end = ai_Clock;
      ev->workClock = ai_Clock;
      gm_AddTime(&ev->end, 0, 4, 0);
      d3if_SelectScene(scene, 1);
    } else {
      ev->stage++;
    }
    if (b == 0)
      ev->end = ai_Clock;
    if (x->burning.state == 1) {
      k = 0;
      n = gm_NearestBuilding(b, 3);
      if (n != 0) {
        for (i = 0; i < 768; i++) {
          if (ai_Chars[i].lifeState != 0 && AI_SCENE(&ai_Chars[i]) != 0 &&
              AI_SCENE(&ai_Chars[i])->group == b->id &&
              (ai_Chars[i].jobKind == 0 || ai_Chars[i].jobKind == HE_PRODUKTION) &&
              k < 16) {
            c = &ai_Chars[i];
            x->burning.helpers[k] = c->netId;
            /* the effect of the original's cm_SendCharClear (cm.c cm_ExChangePlayerHe) in place: its message names
               the helper's job, a kind that is not shared, so it would go from his home after the walk below */
            sv_SetJobHere(c->id, 0);
            cm_SendChrStop(x->burning.helpers[k]);
            cm_SendChrGotoBuilding(x->burning.helpers[k], n->id, -1, 0, 1, "Brand");
            cm_SendChrAnim(x->burning.helpers[k], "arbeit/schoepfen",
                           util_Random(2) + 1);
            k++;
          }
        }
      }
    }
    if (x->burning.state < 3)
      x->burning.state++;
    return;
  case 1:
    b = gm_BuildQuery(1, 1, x->burning.building);
    if (x->burning.duration > 0 && b != 0) {
      D3VECTOR4 p;

      f = 1.0f;
      f6 = gm_FixedWorkMinutesBetween(&ev->workClock, &ai_Clock) * 0.16666667f;
      dmg = (int)(f6 + f6);
      if (sv_HasRain()) {
        r = sv_RainLevel() * 0.002;
        f = (float)(r * 0.7 + 1.0);
      }
      x->burning.duration = (int)(x->burning.duration - dmg * f);
      before = b->condition;
      gm_ChangeBuildingCondition(b, -dmg);
      /* the port's: by the game's tick, which comes with a save; tb_Calls began anew with each process, so a loaded
         fire kept quiet until this one's count passed the saving one's */
      if (b->owner != AI_NO_CHAR && ai_IsHuman(&ai_Chars[b->owner]) &&
          tb_GameTicks > x->burning.voiceAt + 0x20d) {
        /* the port's: from the condition before the change, which the events' region applies in place; the
           original's send came back later, so its b->condition - dmg was this */
        left = before - dmg;
        voice = left <= 0 ? 2 : left <= 10 ? 1 : left <= 25 ? 0 : -1;
        if (voice != -1) {
          if (b->owner == ai_PlayerId)
            snd_QueueVoice(-8, 0, "Brand_Zerstoert", voice, 100);
          x->burning.voiceAt = tb_GameTicks;
        }
      }
      ev->end = ai_Clock;
      ev->workClock = ai_Clock;
      gm_AddTime(&ev->end, 0, 4, 0);
      if (x->burning.state < 3)
        ev->stage = 0;
      b = 0;
      n = 0;
      for (k = 0; k < 16; k++) {
        if (x->burning.helpers[k] != -1) {
          if (b == 0) {
            b = gm_BuildQuery(1, 1, x->burning.building);
            n = gm_NearestBuilding(b, 3);
          }
          c = gm_FindChar(x->burning.helpers[k]);
          if (c != 0 && AI_SCENE(c) != 0 && AI_SCENE(c)->group == -1 &&
              CH_ACTIONS(AI_SCENE(c)) == 0) {
            o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, "dummy_TUER");
            if (o != 0) {
              d3_PointToWorld(o, &o->pos, &p.v);
              if (d3_VecEqual(ch_Pos(AI_SCENE(c)), &p.v, 80.0f) == 0)
                cm_SendChrGotoBuilding(x->burning.helpers[k], b->id, -1, 0, 1,
                                       "Brand");
              else if (n != 0)
                cm_SendChrGotoBuilding(x->burning.helpers[k], n->id, -1, 0, 1,
                                       "Brand");
            }
          }
        }
      }
    }
    if (x->burning.duration <= 0 || b == 0)
      he_View(ev)->exSlot = cm_SendExSetHE(-1, ev);
    return;
  case -2:
  case -1: {
    char name[0x100];

    b = gm_BuildQuery(1, 1, x->burning.building);
    if (b != 0) {
      for (k = 0; k < 16; k++) {
        if (x->burning.helpers[k] != -1) {
          cm_SendChrStop(x->burning.helpers[k]);
          cm_SendChrGotoBuilding(x->burning.helpers[k], b->id, -1, 0, 0, "Brand");
        }
      }
    }
    for (k = 0; k < 3; k++) {
      sprintf(name, "brand_he_%i_%i", ev->id, k);
      sc = evt_FindByName(name);
      if (sc != 0)
        evt_Stop(sc);
    }
    if (b != 0 && AI_BLD_VIEW(b)->object != 0 && AI_BLD_VIEW(b)->object->sound != 0)
      d3snd_Free(AI_BLD_VIEW(b)->object->sound);
    he_FreeEvent(ev);
    return;
  }
  }
}
/* 0x5652b0, the allocation handler of the storm (WIRBELSTURM) event 0x50: the buildings of kind 6 (gm_BuildQuery (1, 6)
   / gm_BuildNext) that are no home / type 10 and have a scene object are collected (at most 0x100); buildings[1..15] =
   -1, buildings[0] is the target: the event's own building id, else a random pick of the list; the nearby ones within
   radius (d3_VecEqual on their scene positions) become buildings[1..15]; the due clock is now.
   The port's: it sets `due`, which nothing in the original set, so its storms never damaged a building */

void he_AllocStorm(HEEVENT *ev) {
  AIBLD *list[0x100];
  AIBLD *b, *c;
  int n, i;
  unsigned short k;

  n = 0;
  k = 1;
  for (b = gm_BuildQuery(1, 6); b != 0; b = gm_BuildNext()) {
    if (gm_IsCountrySite(b) == 0 && gm_IsMarketplace(b) == 0 && AI_BLD_VIEW(b)->object != 0)
      list[n++ & 0xffff] = b;
  }
  for (i = 1; i < 0x10; i++)
    ev->storm.buildings[i] = -1;
  if (ev->storm.buildings[0] == -1) {
    c = list[util_Random(n)];
    ev->storm.buildings[0] = c->id;
  } else {
    c = gm_BuildQuery(1, 1, ev->storm.buildings[0]);
  }
  for (i = 0; i < (n & 0xffff) && k < 0x10; i++) {
    b = list[i];
    if (b != c && d3_VecEqual(&AI_BLD_VIEW(b)->object->pos, &AI_BLD_VIEW(c)->object->pos,
                              (float)ev->storm.radius) != 0)
      ev->storm.buildings[k++] = b->id;
  }
  ev->storm.due = 1;
  ev->end = ai_Clock;
}
/* 0x565410, the run handler of the storm event (type 0x50, its alloc handler 0x5652b0): state 0 writes the storm
   forecast into sv_Weather for the three hours after now (clouds 1000, storm 3) and runs again two hours ahead; state
   1 damages the stock of the 16 buildings the alloc handler collected (gm_ChangeBuildingCondition, -(random(5) + 5))
   once, then frees the record.
   The port's: one record for the town in the events' region on every machine, where the original's copy on every
   machine wrote the forecast and its active copy alone damaged the buildings. The forecast ends with the day's 24
   hours, which the original wrote past late in the day */

void he_RunStormEvent(HEEVENT *e) {
  int i;

  switch (e->stage) {
  case 0:
    for (i = ai_Clock.hour + 1; i < ai_Clock.hour + 4 && i < 24; i++) {
      sv_Weather.clouds[i] = 1000;
      sv_Weather.storm[i] = 3;
    }
    e->end.hour = ai_Clock.hour + 2;
    e->end.min = 0;
    e->stage = e->stage + 1;
    return;
  case 1: {
    int n, dmg;
    AIBLD *b;

    if (e->storm.due != 0) {
      for (n = 0; n < 0x10; n++) {
        if (e->storm.buildings[n] != -1 &&
            (b = gm_BuildQuery(1, 1, e->storm.buildings[n])) != 0) {
          dmg = util_Random(5) + 5;
          gm_ChangeBuildingCondition(b, -dmg);
        }
      }
      e->storm.due = 0;
    }
    he_FreeEvent(e);
    return;
  }
  case -2:
  case -1:
    he_FreeEvent(e);
    return;
  default:
    return;
  }
}
/* 0x565500, the allocation handler of the healing event 0x6c (he_RunHealing): the character HEEVENT.healing.character
   is sent into its building (the message's from) and that room, the health left is 200, the clocks are now and the next
   run is 400 minutes ahead. The port's: a shared errand (he_errand.h), its alloc in the events' region on every
   machine, the room move in place. A gone character frees it: fixes the original's bug, which read him through a null
   pointer (0x56553f) */

void he_AllocHealing(HEEVENT *ev) {
  HEEVENT *x = ev;
  AICHAR *c;
  AIBLD *b;
  AIOBJ *f;

  f = 0;
  c = gm_FindChar(x->healing.character);
  if (c == 0) {
    he_FreeEvent(ev);
    return;
  }
  b = gm_FindBuildingById(ev->fromId);
  if (x->healing.room != -1)
    f = gm_FindObjectInst(x->healing.room);
  he_MoveToGroup(ev, b, f, c->id);
  x->healing.amount = 200;
  x->healing.end = ai_Clock;
  ev->start = ai_Clock;
  ev->end = ai_Clock;
  ev->workClock = ai_Clock;
  gm_AddTime(&x->healing.end, 0, 400, 0);
}

/* 0x565620, the run handler of the healing event 0x6c (its alloc handler he_AllocHealing): stage 0 heals the character
   HEEVENT.healing.character step by step - the minutes since the last step (HEEVENT.workClock) times 0.5 is the step,
   the health ratio times 100.0 plus the step must stay below 100.0 (gm_HealthRatio, gm_AddHealth), else the stage
   advances; the due clock is 10 minutes ahead and the last step time is now. Stage 1 releases the character from the
   job (sv_MoveToGroup with no group) and tells its owner (news 0x1a18, the voice "_NACHRICHTEN_HS_80"), then frees the
   record; the stages -2 / -1 release it and free it too. The port's: a shared errand (he_errand.h), run in the events'
   region on every machine: its sends in place, its news a notice */

void he_RunHealing(HEEVENT *ev) {
  HEEVENT *x = ev;
  AICHAR *c;
  AIBLD *b;
  int d;
  float step;
  float v;
  char text[0x200];

  switch (ev->stage) {
  case 0:
    c = gm_FindChar(x->healing.character);
    if (c == 0) {
      he_FreeEvent(ev);
      return;
    }
    d = gm_MinutesBetween(&ev->workClock, &ai_Clock);
    step = 5.0f * ((float)d * 0.1f);
    v = gm_HealthRatio(c) * 100.0;
    if (x->healing.amount > 0 && step + v < 100.0f) {
      gm_AddHealth(c->id, (int)step);
      x->healing.amount = (int)((double)x->healing.amount - step);
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 10, 0);
    } else {
      ev->stage++;
    }
    ev->workClock = ai_Clock;
    return;
  case 1:
    c = gm_FindChar(x->healing.character);
    b = gm_FindBuildingById(ev->fromId);
    if (c != 0 && b != 0) {
      sv_MoveToGroup(b, 0, c->id, 0);
      txt_Format(text, TXT_MN_HEILBRUNNEN_EVENT, b, c->id);
      he_NoticeQuickjump(ai_Chars[ev->charId].netId, -1, text, 0, 0x5f2, ev->fromId, -1, 0, "_NACHRICHTEN_HS_80");
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    c = gm_FindChar(x->healing.character);
    if (c != 0)
      sv_MoveToGroup(0, 0, c->id, 0);
    he_FreeEvent(ev);
    return;
  default:
    return;
  }
}
/* 0x565850, the allocation handler of the new-worker event 0x6e (HEEVENT.newWorker): no building bld: the record is
   freed; a building of type kind 2 creates a character (cm_SendCreateCharacter kind 2, 0x16 + random(5), the title of
   group random(12) + 1 rank 1), the others ask for a worker of the type's last job (the last nonzero of jobs[],
   cm_SendHire with the type's apprenticeKind); slot is the message's send slot; the due clock is now.
   The port's: a shared kind, its alloc in the events' region on every machine: its draws from the events' stream, the
   hire or creation in place, whose worker it keeps by his netId (worker), where the original kept the slot */
void he_AllocInitBusiness(HEEVENT *ev) {
  HEEVENT *w = ev;
  AIBLD *b;
  const AIBLDPROTO *t;
  AICHAR *c;
  int i, title, slot;
  int job = 0;

  b = gm_FindBuildingById(w->newWorker.building);
  if (b == 0) {
    he_FreeEvent(ev);
    return;
  }
  t = &ai_BldProtos[b->type];
  if (t->kind != gt_WOHNUNG) {
    for (i = 5; i >= 0; i--) {
      if (t->jobs[i] != 0) {
        job = t->jobs[i];
        break;
      }
    }
    slot = cm_SendHire(b, AICHAR_FOREMAN, t->apprenticeKind, job);
  } else {
    title = gm_TitleNumber(util_Random(12) + 1, GM_TITLE_FIRST_RANK);
    slot = cm_SendCreateCharacter(AICHAR_MASTER, -1, -1, util_Random(5) + 0x16, -1, title, 0, 2);
  }
  c = (AICHAR *)cm_GetSlotValue(slot);
  w->newWorker.worker = c != 0 ? c->netId : -1;
  ev->end = ai_Clock;
}
/* 0x565940, the run handler of the new-worker event 0x6e: when the hire message's slot (0xac) is done, its value (the
   new worker) and the building (0xb4) are taken; the building's master (0x25, a character index) gets the ownership
   message 0x38 and the worker the reward (0x4c47e0 with gm_PlayerFactor (0xbb8, ai_TownSlot)); with a share (0xbc)
   the master (kinds 6 / 7 get the news 0x17e6) also gets it and the worker is sent to its place ("InitBetrieb"); the
   record is always freed, stages -1 / -2 free it.
   The port's: a shared kind, run in the events' region on every machine: the worker its alloc kept, its sends in
   place, its news a notice */

void he_RunInitBusiness(HEEVENT *ev) {
  HEEVENT *w = ev;
  AICHAR *r, *own;
  AIBLD *o;
  int st, v[2];
  char text[0x400];

  st = ev->stage;
  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    r = gm_FindChar(w->newWorker.worker);
    o = gm_FindBuildingById(w->newWorker.building);
    if (r != 0 && o != 0) {
      /* the port's: the master before the ownership, which now applies in place. Fixes the original's bug at
         0x565a22: it read him after its message, so a building without a master read past ai_Chars and paid the
         share there; such a building's share and news go to the record's character, the seller */
      if (o->masterId != 0xffff)
        own = &ai_Chars[o->masterId];
      else
        own = ev->charId != AI_NO_CHAR && ai_Chars[ev->charId].id != AI_NO_CHAR
                  ? &ai_Chars[ev->charId]
                  : 0;
      if (o->masterId != 0xffff)
        cm_SendOwnership(o->id, ai_Chars[o->masterId].netId, r->netId);
      else
        cm_SendOwnership(o->id, r->netId, r->netId);
      cm_SendMoveGoods(r->netId, -1, ai_TownSlot,
                       gm_PlayerFactor(0xbb8, ai_TownSlot));
      if (w->newWorker.share != 0) {
        if (own != 0) {
          if (ai_IsHuman(own)) {
            txt_Format(text, TXT_MN_GEBAEUDE_EVENT_VERKAUFT, o, r->id,
                       w->newWorker.share);
            he_NoticeQuickjump(own->netId, -1, text, 0, 0x5ec, o->id, -1, 0, "_NACHRICHTEN_HS_30");
          }
          cm_SendMoveGoods(own->netId, -1, ai_TownSlot, w->newWorker.share);
        }
        cm_SendOwnership(o->id, r->netId, r->netId);
        if (he_FigureContact(r, &v[0], &v[1]) != 0)
          cm_SendChrGotoBuilding(r->netId, v[0], v[1], 0, 0, "InitBetrieb");
      }
    }
  }
  he_FreeEvent(ev);
}
/* 0x565b00, the allocation handler of the player's death event 0x71 (its run handler he_RunDiePlayer): the player
   (AICHAR, +0xac) must exist (else the error message and free); his health +8 is cleared and the next run is now */

void he_AllocDiePlayer(HEEVENT *ev) {
  AICHAR *p;

  p = gm_FindChar(ev->playerDeath.character);
  if (p == 0) {
    err_Message("he_AllocDiePlayer: player not found!");
    he_FreeEvent(ev);
    return;
  }
  p->lifeState = 0;
  ev->end = ai_Clock;
}
/* 0x565b60, the run handler of the player's death event 0x71 (its alloc handler he_AllocDiePlayer): stage 0 stops
   his figure's follow script (0x4284a0 / 0x429e90) and moves him out of his group; stage 1 waits until that script
   is gone; stage 2 clears his health, his building and his scene record, lays the figure down (0x405610, 0x40b2f0
   (obj, 0x36, 1): the animation name "bewegung/zu_boden_sinken" at +0xf0) and runs again an hour later; stage 3
   informs the owner 0x4c4e00 (netId, 1) when the event option 2 is set; then the record is freed. The port's: a
   shared kind (he.h he_KindShared), one record run in the events' region on every machine. Its stage 1 waits one run,
   not for the script, which is each machine's display (docs/simulation.md, the scripts), and stage 3 kills in place */

void he_RunDiePlayer(HEEVENT *ev) {
  AICHAR *p, *q;
  CHACTION *a;
  int o;

  switch (ev->stage) {
  case 0:
    p = gm_FindChar(ev->playerDeath.character);
    if (p != 0) {
      if (AI_SCENE(p) != 0 && (o = ch_Puppet(AI_SCENE(p))->scriptId) != -1)
        evt_Stop(evt_FindById(o));
      sv_MoveToGroup(0, 0, p->id, 0);
      ev->stage++;
      return;
    }
    break;
  case 1:
    q = gm_FindChar(ev->playerDeath.character);
    if (q != 0) {
      ev->stage++;
      return;
    }
    break;
  case 2:
    p = gm_FindChar(ev->playerDeath.character);
    if (p != 0) {
      p->lifeState = 0;
      sv_MoveToGroup(0, 0, p->id, 0);
      p->workplace = WORLD_REF_NONE;
      if (AI_SCENE(p) != 0) {
        ch_StopActions(AI_SCENE(p));
        a = ch_AddAction(AI_SCENE(p), 0x36, 1);
        strcpy(a->animName, "bewegung/zu_boden_sinken");
      }
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 1, 0, 0);
      ev->stage++;
      return;
    }
    break;
  case 3:
    q = gm_FindChar(ev->playerDeath.character);
    if (q != 0)
      cm_SendKillCharacter(q->netId, 1);
    break;
  case -2:
  case -1:
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x565d10, the allocation handler of the kill-player event 0x72 (HEEVENT.kill, its run handler he_RunKillPlayer): the
   character must exist (else the error message and free); when another event of the type 0x72 already kills him
   this one is freed, else the party is -1 and the due clock is the start clock */

void he_AllocKillPlayer(HEEVENT *ev) {
  HEEVENT *x = ev;
  AICHAR *p;
  HEEVENT *o;

  p = gm_FindChar(x->kill.character);
  if (p == 0) {
    err_Message("he_AllocKillPlayer: player not found!");
    he_FreeEvent(ev);
    return;
  }
  for (o = he_FindEvent(1, 0, HE_KILL_PLAYER); o != 0; o = he_NextEvent()) {
    if (o != ev && o->kill.character == x->kill.character) {
      he_FreeEvent(ev);
      return;
    }
  }
  ev->end = ev->start;
  x->kill.party = -1;
  he_View(ev)->exSlot = -1;
}
/* the port's: he_RunKillPlayer's inheritance of dead by heir, then dead's kill: the grave order the inheritance
   sends names dead, whom the kill can remove */
static void he_KillInherited(AICHAR *dead, AICHAR *heir) {
  gm_InheritEstate(dead, heir);
  cm_SendKillCharacter(dead->netId, gm_MayRemoveChar(dead));
}
/* 0x565db0, the run handler of the kill-player event 0x72 (HEEVENT.kill; alloc handler he_AllocKillPlayer): stages -1
   / -2 and a character gone free the record; while the character is in a scene party (partyId, not in stage 6) the next
   run is 5 minutes ahead. Stage 0: no scene character: a posted event (opts 2) goes to stage 3, else freed; its script
   is stopped, the character leaves its group (sv_MoveToGroup), a posted event tells the owner of its building
   (characters of kind 6 / 7) the news 0x42f4, bld = 0. Stage 1 waits for the script to end. Stage 2 lays the scene
   character down (0x36 "bewegung/zu_boden_sinken"), the next run 30 minutes ahead (opts 4: freed at once). Stage 3:
   characters of kind 6 / 7 get a funeral party (CMPARTY kind 8, flags 0xa0, in 30 minutes, the character its host and
   member: cm_SendNewParty, slot) and stage 6, the others stage 4 in 2 minutes. Stage 4: the successor
   (ai_FindSuccessor; none: stage 5) inherits (gm_InheritEstate) and, for kinds 5 / 6 / 7, a lower b00d is raised
   to the dead one's; the character is killed (cm_SendKillCharacter), the record freed. Stage 5: the player's
   character inherits. Stage 6 polls the party's slot (2: stage 4, else party = its value, stage 7 in two hours).
   Stage 7: a living character frees the record; a party gone: stage 4, else two hours more.
   The port's: a shared kind (he.h he_KindShared), one record run in the events' region on every machine. Where the
   original's passive copy freed itself in stage 0 for a character without a scene body, the one record goes on to
   stage 3 as the active copy did. Stage 1 waits one run, not for the script, which is each machine's display
   (docs/simulation.md, the scripts). The news is a notice; the party is made in place, its id kept (the send slot is
   each machine's own); the inheritance and the kill after it apply in place, in the original's order */
void he_RunKillPlayer(HEEVENT *ev) {
  HEEVENT *x = ev;
  AICHAR *p, *h;
  AIBLD *q;
  CHACTION *a;
  CMPARTY m;
  char text[0x400];
  int r;
  int id;

  if (ev->stage == -1) {
    he_FreeEvent(ev);
    return;
  }
  p = gm_FindChar(x->kill.character);
  if (p == 0) {
    he_FreeEvent(ev);
    return;
  }
  if (p->partyId != -1 && ev->stage != 6) {
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 5, 0);
    return;
  }
  switch (ev->stage) {
  case 0:
    if (AI_SCENE(p) == 0) {
      ev->stage = 3;
      return;
    }
    if (ch_Puppet(AI_SCENE(p))->scriptId != -1)
      evt_Stop(evt_FindById(ch_Puppet(AI_SCENE(p))->scriptId));
    sv_MoveToGroup(0, 0, p->id, 0);
    if ((q = ai_BuildingOf(p->workplace)) != 0 && ai_IsHuman(&ai_Chars[q->owner])) {
      txt_Format(text, TXT_NEV_EMPLOYEE_DIES, p->id, q);
      he_NoticeQuickjump(ai_Chars[ai_BuildingOf(p->workplace)->owner].netId, ai_BuildingOf(p->workplace)->id, text, 0,
                         0x60a, ai_BuildingOf(p->workplace)->id, -1,
                         "", "");
    }
    p->workplace = WORLD_REF_NONE;
    ev->stage++;
    return;
  case 1:
    ev->stage++;
    return;
  case 2:
    if (AI_SCENE(p) != 0) {
      ch_StopActions(AI_SCENE(p));
      a = ch_AddAction(AI_SCENE(p), 0x36, 1);
      if (a != 0)
        strcpy(a->animName, "bewegung/zu_boden_sinken");
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0x1e, 0);
    ev->stage++;
    return;
  case 3:
    if (!ai_IsHuman(p)) {
      gm_AddTime(&ev->end, 0, 2, 0);
      ev->stage = 4;
      return;
    }
    memset(&m, 0, sizeof(m));
    m.kind = 8;
    m.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE;
    m.time = ai_Clock;
    gm_AddTime(&m.time, 0, 0x1e, 0);
    id = p->netId;
    m.targetId = -1;
    m.used = 1;
    m.host = id;
    m.members[0] = id;
    r = cm_SendNewParty(&m);
    if (cm_GetSlotState(r) == CM_SLOT_DONE)
      x->kill.party = ((CMPARTY *)cm_GetSlotValue(r))->id; /* the slot's value: the new party */
    gm_AddTime(&ev->end, 0, 1, 0);
    ev->stage = 6;
    return;
  case 4:
    h = ai_FindSuccessor(p);
    if (h == 0) {
      ev->stage = 5;
      return;
    }
    if ((ai_IsHuman(p) || p->kind == AICHAR_COMPUTER) &&
        p->titleLevel > h->titleLevel) {
      cm_BeginFieldBlock(h, h->netId);
      cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, titleLevel), &p->titleLevel);
      cm_SendFieldDeltas();
    }
    he_KillInherited(p, h);
    he_FreeEvent(ev);
    return;
  case 5:
    he_KillInherited(p, ai_TownChar());
    he_FreeEvent(ev);
    return;
  case 6:
    ev->end = ai_Clock;
    if (x->kill.party == -1) {
      ev->stage = 4;
      return;
    }
    gm_AddTime(&ev->end, 2, 0, 0);
    ev->stage = 7;
    return;
  case 7:
    if (p->lifeState > 0) {
      he_FreeEvent(ev);
      return;
    }
    if (cm_PartyById(x->kill.party) == 0) {
      x->kill.party = -1;
      ev->end = ai_Clock;
      ev->stage = 4;
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 2, 0, 0);
    return;
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  }
}
/* 0x5662d0, the allocation handler of the night watchman (type 0x73): the start and due clocks are now, the speaker
   +0xac is random(5) - 5 (the voice source of the run's announcements), the first run at the morning hour
   gm_DayStartHours[season] */

void he_AllocNightWatch(HEEVENT *ev) {
  HEEVENT *x = ev;

  ev->end = ai_Clock;
  ev->start = ai_Clock;
  x->nightWatch.speaker = util_Random(5) - 5;
  ev->end.hour = (unsigned short)gm_DayStartHours[gm_ClockSeason(&ai_Clock)];
  ev->end.min = 0;
}
/* the port's: the night watchman's calls are drawn from the events' stream on every machine alike, the bell and his
   words played where the town is shown (ai_GameState) and, for his words, the speech switch is on; the original drew
   them only where both held */
static int he_NightWatchCalls(void) { return util_Random(10) > 7; }

/* 0x566370, the run handler of the night watchman event 0x73 (HEEVENT.nightWatch): freed once the year changed since
   its start; the season (gm_ClockSeason) picks the morning hour gm_DayStartHours[] and the evening hour
   gm_DayEndHours[]. Stage 0 waits for the morning hour (hour in [h, h + 1)), then rings the bell
   "_NACHTWAECHTER_GLOCKEN_SFX_SHORT" (ai_GameState) and, with the switch byte 1 and random(10) > 7, the speaker
   announces ("_NACHTWAECHTER_ANKUENDIGUNGEN", the morning time 7 / 8 / autumn 8 / 9, random(10) > 7: a morning
   saying); the next run at the evening hour. Stage 1 the same for the evening hour (19 / 20 / autumn 20 / 21, the
   evening saying); the next run at 22:30. Stage 2 at 22:30 .. 22:49 rings the bell and (switch byte 1, random(10) > 7)
   "_NACHTWAECHTER_NACHTS_ENDE", then frees the record. A stage still waiting sets its due clock to now.
   The original's waiting stage also added a second to the game clock ai_Clock (gm_AddTime on it, not on the due
   clock); the port leaves the clock to the minutes */
void he_RunNightWatch(HEEVENT *ev) {
  HEEVENT *x = ev;
  int season, calls, saying, speak;

  if (ai_Clock.year != ev->start.year) {
    he_FreeEvent(ev);
    return;
  }
  season = gm_ClockSeason(&ai_Clock);
  speak = ai_GameSwitches.byte[1] != 0 && ai_GameState != 0;
  switch (ev->stage) {
  case 0:
    if (!(ai_Clock.hour >= gm_DayStartHours[season] &&
          ai_Clock.hour < gm_DayStartHours[season] + 1.0f)) {
      ev->end = ai_Clock;
      break;
    }
    calls = he_NightWatchCalls();
    saying = calls && he_NightWatchCalls();
    if (ai_GameState != 0)
      snd_QueueVoice(-7, 0, "_NACHTWAECHTER_GLOCKEN_SFX_SHORT", -1, 0xfa);
    if (speak && calls) {
      snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_ANKUENDIGUNGEN",
                     -1, 0xfa);
      if (gm_DayStartHours[season] == 7.0f) {
        snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_MORGENS_ZEIT_7",
                       -1, 0xfa);
      } else if (gm_DayStartHours[season] == 8.0f) {
        if (season == 2)
          snd_QueueVoice(x->nightWatch.speaker, 0,
                         "_NACHTWAECHTER_MORGENS_ZEIT_HERBST", -1, 0xfa);
        else
          snd_QueueVoice(x->nightWatch.speaker, 0,
                         "_NACHTWAECHTER_MORGENS_ZEIT_8", -1, 0xfa);
      } else if (gm_DayStartHours[season] == 9.0f) {
        snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_MORGENS_ZEIT_9",
                       -1, 0x3e8);
      }
      if (saying)
        snd_QueueVoice(x->nightWatch.speaker, 0,
                       "_NACHTWAECHTER_MORGENS_SPRUECHE", -1, 0x3e8);
    }
    ev->end = ai_Clock;
    ev->end.hour = (unsigned short)gm_DayEndHours[season];
    ev->end.min = 0;
    ev->stage++;
    return;
  case 1:
    if (!(ai_Clock.hour >= gm_DayEndHours[season] &&
          ai_Clock.hour < gm_DayEndHours[season] + 1.0f)) {
      ev->end = ai_Clock;
      break;
    }
    calls = he_NightWatchCalls();
    saying = calls && he_NightWatchCalls();
    if (ai_GameState != 0)
      snd_QueueVoice(-7, 0, "_NACHTWAECHTER_GLOCKEN_SFX_SHORT", -1, 0xfa);
    if (speak && calls) {
      snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_ANKUENDIGUNGEN",
                     -1, 0xfa);
      if (gm_DayEndHours[season] == 19.0f) {
        snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_ABENDS_ZEIT_7",
                       -1, 0xfa);
      } else if (gm_DayEndHours[season] == 20.0f) {
        if (season == 2)
          snd_QueueVoice(x->nightWatch.speaker, 0,
                         "_NACHTWAECHTER_ABENDS_ZEIT_8_HERBST", -1, 0xfa);
        else
          snd_QueueVoice(x->nightWatch.speaker, 0,
                         "_NACHTWAECHTER_ABENDS_ZEIT_8", -1, 0xfa);
      } else if (gm_DayEndHours[season] == 21.0f) {
        snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_ABENDS_ZEIT_9",
                       -1, 0xfa);
      }
      if (saying)
        snd_QueueVoice(x->nightWatch.speaker, 0,
                       "_NACHTWAECHTER_ABENDS_SPRUECHE", -1, 0x3e8);
    }
    ev->end = ai_Clock;
    ev->end.hour = 0x16;
    ev->end.min = 0x1e;
    ev->stage++;
    return;
  case 2:
    if (ai_Clock.hour < 0x16 || ai_Clock.min < 0x1e || ai_Clock.min >= 0x32) {
      ev->end = ai_Clock;
      break;
    }
    calls = he_NightWatchCalls();
    if (ai_GameState != 0)
      snd_QueueVoice(-7, 0, "_NACHTWAECHTER_GLOCKEN_SFX_SHORT", -1, 0xfa);
    if (speak && calls)
      snd_QueueVoice(x->nightWatch.speaker, 0, "_NACHTWAECHTER_NACHTS_ENDE", -1, 0xfa);
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  default:
    return;
  }
}
/* 0x566830, the run handler of the robbery event 0x75 ("Raubzug", HEEVENT.robbery; alloc handler he_AllocDueInOne),
   the burglary's twin (he_RunBurglary): the gang is HEEVENT.ids. Stage 0 sends the gang to the target ("Raubzug"; no
   target: freed), stage 1 waits (4 minutes) until every member with a scene character is at its door; stage 2: a patrol
   that sees it (he_DetectAttack, range 2500) makes the accusation 0x17 (gv_Accuse) and binds it (stage 3); else the
   gang breaks in, each member with a gesture of three (cm_SendChrAnim), stage 5 in 15 minutes. Stage 3 waits for the
   accusation, then the patrol's character executes the proof (stage 4, 10 minutes); stage 4 waits (6 minutes) while the
   patrol is still bound, then the gang's player pays the patrol's character a reward (gm_PlayerFactor of 550 + a random
   0 .. 199; the news 0x19ea / 0x19eb), the patrol's start building counts it (field 0x65), every member loses 100 + a
   random 0 .. 99 health and the gang walks home ("Entdeckt"); freed. Stage 5 (no target or player: stage -2) brings the
   gang home (gm_SkillPoints 2 each) and accuses the owner's building; an unprotected target (he_NoProtectionEvent)
   loses 0.35 of its worth (gm_BuildingValues) to the player and, with a home store (0x116), each goods of the target's
   stall (0x2a), by half a chance, n * 0.1 of its amount (at least 1, n the gang's size) sold into the store and counted
   at its price (no store: the loot is lost); the player gets the loot list (0x1a85), the owner 0x1a86; a failed robbery
   tells the player 0x19e7 and the owner 0x19e9; freed. Stages -2 / -1 send the gang home ("Raubzug") and free the
   record.
   The port's: fixes the original's proof of the stage 3, which went to the character whose netId is the patrol event's
   id (gm_FindChar of HEEVENT.robbery.watch, 0x566c96), mostly none: it goes to the patrol's character, who also gets
   the stage 4's reward, as the burglary's does (he_RunBurglary).
   The port's: fixes the original's target gone or without an owner: the stage 1 asked for the door of none
   (sv_IsAtDoor, 0x5669e6), the stage 2 broke into none (0x566ba2), the stages 2 and 5 read the owner ai_Chars[0xffff]
   (0x566aed, 0x566fb0). Such a robbery sends its gang home and ends at its next run, as one without its player does
   (stage -2).
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its sends in place, so the watch is bound in place (he_WatchCatchesHere) and the accusation's crime read in
   the run that made it (robbery.crime); its news are notices */
void he_RunRobbery(HEEVENT *ev) {
  HEEVENT *x = ev;
  AIBLD *b, *g, *gb;
  AICHAR *c, *owner, *master, *guard;
  AIOBJ *room = 0, *stall, *store = 0, *it;
  int n = 0;
  HEEVENT *w;
  HEEVENT *patrol;
  AIPLAYERREC *fin;
  CRIME *cr;

  char names[3][64] = {"gestik/mit_faust_droh", "gestikg/herranwinken",
                       "spezial/meckern"};
  char text[0x200];
  char line[0x100];
  int k, ok, amt, id, slot;

  switch (ev->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, x->robbery.target);
    if (b == 0)
      break;
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        sv_MoveToGroup(b, 0, c->id, ev);
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], b->id, -1, 0, 1, "Raubzug");
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 4, 0);
    ev->stage = 1;
    return;
  case 1:
    id = x->robbery.target;
    b = gm_BuildQuery(1, 1, id);
    if (b == 0 || b->owner == AI_NO_CHAR) {
      ev->stage = -2;
      return;
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0 &&
          AI_SCENE(c) != 0 && sv_IsAtDoor(c, b) == 0) {
        ev->end = ai_Clock;
        gm_AddTime(&ev->end, 0, 4, 0);
        return;
      }
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0, 1);
    ev->stage = 2;
    return;
  case 2:
    b = gm_BuildQuery(1, 1, x->robbery.target);
    if (b == 0 || b->owner == AI_NO_CHAR) {
      ev->stage = -2;
      return;
    }
    {
      HEDETECT d;

      owner = &ai_Chars[b->owner];
      d.bld = b;
      d.range = 2500.0f;
      d.ev = ev;
      d.found = 0;
      if (he_WatchCatchesHere(&d) == HE_CAUGHT) {
        patrol = d.found;
        x->robbery.watch = patrol->id;
        slot = gv_Accuse(0x17, 1, ai_Chars[ev->charId].netId, owner->netId, b->id);
        cr = slot != -1 ? (CRIME *)cm_GetSlotValue(slot) : 0;
        x->robbery.crime = cr != 0 ? cr->id : -1;
        x->robbery.guardBuilding = patrol->patrol.start;
        ev->stage = 3;
        ev->end = ai_Clock;
        return;
      }
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        sv_MoveToGroup(b, 0, c->id, ev);
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], b->id, -1, 0, 0, "Raubzug");
        cm_SendChrAnim(ev->ids[k], names[util_Random(3)], 1);
      }
    }
    ev->stage = 5;
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 0, 0xf, 0);
    return;
  case 3:
    b = gm_BuildQuery(1, 1, x->robbery.target);
    w = he_FindEvent(1, 1, x->robbery.watch);
    if (b == 0 || w == 0 || w->patrol.wait != ev->id || x->robbery.crime == -1) {
      ev->stage = -1;
      return;
    }
    cm_SendProofExecuted(x->robbery.crime, ai_Chars[w->charId].netId);
    ev->stage = 4;
    gm_AddTime(&ev->end, 0, 10, 0);
    return;
  case 4:
    w = he_FindEvent(1, 1, x->robbery.watch);
    if (w == 0) {
      ev->stage = -1;
      return;
    }
    if (w->patrol.wait == ev->id) {
      gm_AddTime(&ev->end, 0, 6, 0);
      return;
    }
    b = gm_BuildQuery(1, 1, x->robbery.target);
    if (b != 0) {
      /* the port's: the original counted the reward uninitialised at the guard building when there was no master
         (0x566e61); a shared run counts the same everywhere, none */
      int reward = 0;

      master = gm_FindChar(ai_Chars[ev->charId].netId);
      guard = &ai_Chars[w->charId];
      if (guard != 0 && master != 0) {
        reward = gm_PlayerFactor(util_Random(200) + 0x226, ai_TownSlot);
        txt_Format(text, TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_ENTDECKT, b, reward,
                   guard->id);
        he_Notice(master->netId, master->netId, text, 1, 0x5f0, "_NACHRICHTEN_HS_76");
        txt_Format(text, TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_ENTDECKT_STADTWACHE,
                   b, reward);
        he_Notice(guard->netId, guard->netId, text, 1, 0x5f0, "_NACHRICHTEN_HS_77");
        cm_SendMoveGoodsUnchecked(guard->netId, master->netId, ai_TownSlot,
                                  reward);
      }
      gb = gm_BuildQuery(1, 1, x->robbery.guardBuilding);
      if (gb != 0) {
        cm_BeginFieldBlock(gb, gb->id);
        cm_AddFieldValues(4, 1, AI_FIELD(AIBLD, earnings), &reward);
        cm_SendFieldDeltas();
      }
    }
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0)
        gm_AddHealth(c->id, -100 - util_Random(100));
    }
    g = gm_BuildQuery(1, 1, x->robbery.home);
    if (g == 0)
      break;
    room = gm_GetGebaeudeHauptraum(g);
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1) {
        cm_SendChrStop(ev->ids[k]);
        cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                               "Entdeckt");
      }
    }
    break;
  case 5:
    b = gm_BuildQuery(1, 1, x->robbery.target);
    master = gm_FindChar(ai_Chars[ev->charId].netId);
    if (b == 0 || b->owner == AI_NO_CHAR || master == 0) {
      ev->stage = -2;
      return;
    }
    owner = &ai_Chars[b->owner];
    g = gm_BuildQuery(1, 1, x->robbery.home);
    if (g != 0) {
      room = gm_GetGebaeudeHauptraum(g);
      store = gm_Query(AI_BLD_OBJECTS(g), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
      for (k = 0; k < 8; k++) {
        if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
          cm_SendChrStop(ev->ids[k]);
          cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                 "Raubzug");
          n++;
          gm_SkillPoints(c, 2);
          sv_MoveToGroup(g, 0, c->id, 0);
        }
      }
      ok = 1;
      gv_Accuse(0x17, ok, ai_Chars[ev->charId].netId, owner->netId, b->id);
    } else {
      ok = 0;
    }
    if (he_NoProtectionEvent(b) != 0 && ok) {
      char loot[0x400];
      int vals[2];
      int money;

      strcpy(loot, "");
      memset(loot + 1, 0, sizeof(loot) - 1);
      b = gm_BuildQuery(1, 1, x->robbery.target);
      stall = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
      gm_BuildingValues(b, vals);
      money = (int)(vals[0] * 0.35);
      txt_Format(line, (intptr_t)"$Z%T$A", money);
      strcat(loot, line);
      cm_SendMoveGoods(master->netId, owner->netId, ai_TownSlot, money);
      cm_BeginFieldBlock(g, g->id);
      cm_AddFieldValues(4, 1, AI_FIELD(AIBLD, daySum), &money);
      cm_SendFieldDeltas();
      if (stall != 0) {
        if (store != 0) {
          for (it = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5); it != 0; it = gm_QueryNext()) {
            if (util_Random(100) > 0x32) {
              amt = gm_ListAmount(stall, it);
              amt = (int)(amt * (n * 0.1));
              if (amt < 1)
                amt = 1;
              sprintf(line, "%i %s$A", amt,
                      txt_Ptrs[TXT_OBJ_KEIN_OBJEKT_NAME + 2 * it->proto]);
              strcat(loot, line);
              cm_SendExSellObject(store->objId, stall->objId, it->proto, amt,
                                  ai_TownSlot, 0);
              money = (int)(gm_GoodsPrice(it->proto, ai_TownSlot) * amt + money);
            }
          }
        } else {
          strcpy(loot, "Leider besitzt Ihr keinen Lagerraum und m\xfc\xdft "
                       "einiges Diebsgut zur\xfc"
                       "cklassen!");
        }
      }
      fin = gm_PlayerRecord(master);
      if (fin != 0)
        fin->burglaryTakings += money;
      if (ai_IsHuman(master)) {
        txt_Format(text, TXT_MN_RAEUBER_RAUBZUG_EVENT_GELUNGEN, owner->id, b);
        strcat(text, loot);
        he_NoticeQuickjump(master->netId, master->netId, text, 1, 0x5f0, b->id, -1, 0, "");
      }
      if (ai_IsHuman(owner)) {
        txt_Format(text, TXT_MN_RAEUBER_RAUBZUG_EVENT_OPFERVERSUCH_GELUNGEN, b,
                   money);
        he_NoticeQuickjump(owner->netId, owner->netId, text, 0, 0x5f0, b->id, -1, 0, "");
      }
    } else {
      b = gm_BuildQuery(1, 1, x->robbery.target);
      if (b == 0)
        break;
      if (ai_IsHuman(master)) {
        txt_Format(text,
                   TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_SPIELERVERSUCH_MISSLUNGEN,
                   owner->id, b, TXT_MN_DIEBESGILDE_ENTFUEHRUNG_DIEB);
        he_NoticeQuickjump(master->netId, master->netId, text, 1, 0x5f0, b->id, -1, 0, "");
      }
      if (ai_IsHuman(owner)) {
        txt_Format(
            text, TXT_MN_DIEBESGILDE_EINBRUCH_EVENT_OPFERVERSUCH_MISSLUNGEN, b);
        he_NoticeQuickjump(owner->netId, owner->netId, text, 1, 0x5f0, b->id, -1, 0, 0);
      }
    }
    break;
  case -2:
  case -1:
    g = gm_BuildQuery(1, 1, x->robbery.home);
    if (g != 0)
      room = gm_GetGebaeudeHauptraum(g);
    for (k = 0; k < 8; k++) {
      if (ev->ids[k] != -1 && (c = gm_FindChar(ev->ids[k])) != 0) {
        cm_SendChrStop(ev->ids[k]);
        if (g != 0 && room != 0)
          cm_SendChrGotoBuilding(ev->ids[k], g->id, room->objId, 0, 0,
                                 "Raubzug");
        else
          cm_SendChrGotoBuilding(ev->ids[k], -1, -1, 0, 0, "Raubzug");
        sv_MoveToGroup(0, 0, c->id, 0);
      }
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x567620, the allocation handler of the title-period event 0x7c (he_RunTitleDue): the due clock is now plus
   20 minutes */

void he_AllocTitleDue(HEEVENT *ev) {
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, 0, 0x14, 0);
}

float gm_TitlePeriodServed(int n, struct AITIME *out);

/* 0x567660, the run handler of the title-period event 0x7c (alloc handler he_AllocTitleDue): stages -1 / -2 free the record;
   stage 0: a character already told (AI_STANDING_TITLE_TOLD) is asked again in 4 hours; one whose title period is not
   served yet (gm_TitlePeriodServed below 1.0) in 20 minutes; else he gets the message 0x25 (flags 9, arg[0] his
   netId, arg[2] 2: cm_SendLongMessage), the bit 31 is set and the next run is 4 hours ahead */
void he_RunTitleDue(HEEVENT *ev) {
  AIMSG m;
  AITIME due;

  /* the port's: a human who left the game gets no more of his own events (he.c he_MakeHumanEvents) */
  if (ev->stage == 0 && ai_HumanLeft(&ai_Chars[ev->charId]))
    ev->stage = -1;
  switch (ev->stage) {
  case 0:
    if ((ai_Chars[ev->charId].standing & AI_STANDING_TITLE_TOLD) != 0) {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 4, 0, 0);
      return;
    }
    if (gm_TitlePeriodServed(ev->charId, &due) >= 1.0) {
      memset(&m, 0, sizeof(m));
      m.type = HE_MEISTER_PRUEFUNG_MSG;
      m.fromId = -1;
      m.flags = 9;
      m.arg[2] = 2;
      m.arg[0] = m.to = ai_Chars[ev->charId].netId;
      cm_SendLongMessage(&m);
      /* the port's: by a message, which the events' region applies in place; the original's |= on its one machine
         left the others behind */
      cm_SendSetField(ai_Chars[ev->charId].netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_TITLE_TOLD, 0);
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 4, 0, 0);
    } else {
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, 0, 0x14, 0);
    }
    return;
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  }
}
/* 0x567810, "he_OpenHelpEvents": reads the tutorial hint script "<game path>\tutorial\<name>.ini" into he_Hints_arr
   (cleared first): per line not containing "//" the ':' separated fields are the text label (txt_FindKey; an unknown
   label: the message "he_OpenHelpEvents(): invalid textlabel:%s", built and not shown), the due day, hour and minute;
   the reading stops at the end of the file or past the table's end; an unopenable file gives the message box
   "he_OpenHelpEvents(): Could not open help-definition!" */
void he_OpenHelpEvents(char *name) {
  char sep[2] = ":";
  char path[260];
  char label[0x100], line[0x100], msg[0x400];
  int n;
  FILE *f;
  char *t;
  int k, i;

  sprintf(path, "%s\\tutorial\\%s.ini", main_GamePath, name);
  for (i = 0; i < 0x200; i++)
    ((int *)he_Hints_arr)[i] = 0;
  f = fopen(path, "rt");
  if (f == 0) {
    MessageBoxA(0, "he_OpenHelpEvents(): Could not open help-definition!",
                "Error", MB_ICONEXCLAMATION);
    return;
  }
  n = 0;
  for (;;) {
    memset(line, 0, sizeof(line));
    fgets(line, 0x100, f);
    if (strstr(line, "//") == 0) {
      k = 0;
      for (t = strtok(line, sep); t != 0; t = strtok(0, sep)) {
        if (k == 0) {
          strcpy(label, t);
          he_Hints_arr[n].text = txt_FindKey(label);
          if (he_Hints_arr[n].text == -1)
            sprintf(msg, "he_OpenHelpEvents(): invalid textlabel:%s", label);
        } else if (k == 1) {
          he_Hints_arr[n].year = atoi(t);
        } else if (k == 2) {
          he_Hints_arr[n].hourW = atoi(t);
        } else if (k == 3) {
          he_Hints_arr[n].min = atoi(t);
        }
        k++;
      }
      n++;
      if (n > 128)
        return;
    }
    if (feof(f)) {
      fclose(f);
      return;
    }
  }
}
/* 0x5679b0, the allocation handler of the tutorial hint event 0x83 (he_RunHint): the hint script is picked by the
   job id (+0x164) of the local player (gm_TitleGroup: 1 / 2 / 3 "help_events_hw", 5 / 6 "help_events_alpa",
   7 "help_events_kirche", 4 "help_events_wirt", 0xb "help_events_dieb") and read by he_OpenHelpEvents; the due
   clock is the first hint entry's */

void he_AllocHint(HEEVENT *ev) {
  int k;

  k = gm_TitleGroup(ai_Chars[ai_PlayerId].professionTitle);
  if (k == 1 || k == 2 || k == 3)
    he_OpenHelpEvents("help_events_hw");
  else if (k == 5 || k == 6)
    he_OpenHelpEvents("help_events_alpa");
  else if (k == 7)
    he_OpenHelpEvents("help_events_kirche");
  else if (k == 4)
    he_OpenHelpEvents("help_events_wirt");
  else if (k == 0xb)
    he_OpenHelpEvents("help_events_dieb");
  ev->end = ai_Clock;
  ev->end.year = he_Hints_arr[0].year;
  ev->end.hour = he_Hints_arr[0].hour;
  ev->end.min = he_Hints_arr[0].min;
}
/* 0x567a80, the run handler of the tutorial hint event 0x83: state 0 shows the he_Hints_arr entry of the event's index (its text id through he_ShowNews to the local player, when the hint option ai_GamePanel.byte[1] is on), steps to the next entry and sets the next run to that entry's due clock; an empty entry ends (state 1); stages -1 / -2 free the record */

void he_RunHint(HEEVENT *ev) {
  HEEVENT *h = ev;
  int st, v;

  st = ev->stage;
  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    v = he_Hints_arr[h->hint.entry].text;
    if (v != 0 && v != -1 && ai_GamePanel.byte[1] != 0)
      he_ShowNews(ai_Chars[ai_PlayerId].netId, -1, txt_Ptrs[v], 0x40, 0x5f9, 0);
    h->hint.entry++;
    if (he_Hints_arr[h->hint.entry].text == 0) {
      ev->stage = 1;
      return;
    }
    ev->end = ai_Clock;
    ev->end.year = he_Hints_arr[h->hint.entry].year;
    ev->end.hour = he_Hints_arr[h->hint.entry].hour;
    ev->end.min = he_Hints_arr[h->hint.entry].min;
    return;
  }
  he_FreeEvent(ev);
}
/* 0x567b80, the allocation handler of the tips event 0x84 (he_RunTip): the first run is today, 4 days later when a
   tutorial hint event 0x83 exists; at 8:00; gm_Shuffled fills the tip order table he_TipOrder_gzu2 */

void he_AllocTip(HEEVENT *ev) {
  ev->end = ai_Clock;
  if (he_FindEvent(1, 0, HE_TUTORIAL_HINWEIS) != 0)
    ev->end.year = ai_Clock.year + 4;
  else
    ev->end.year = ai_Clock.year;
  ev->end.hour = 8;
  ev->end.min = 0;
  gm_Shuffled(0x1a, he_TipOrder_gzu2);
}
/* 0x567c00, the run handler of the tips event 0x84: state 0 shows the next of the 27 tip texts (TXT_HINTS_D[he_TipOrder_gzu2[entry]]) to the local player while the tips option ai_GamePanel.byte[3] is on, steps the entry and sets the next run to random(4) + 8 units; with the tips off it runs again in 1 unit; stages -1 / -2 free the record */

void he_RunTip(HEEVENT *ev) {
  HEEVENT *t = ev;
  int st;

  st = ev->stage;
  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    if (ai_GamePanel.byte[3] != 0) {
      he_ShowNews(ai_Chars[ai_PlayerId].netId, -1,
                  txt_Ptrs[TXT_HINTS_D + he_TipOrder_gzu2[t->tip.entry]], 0, 0x5f9,
                  0);
      t->tip.entry++;
      if (t->tip.entry > 0x1a)
        ev->stage = 1;
      ev->end = ai_Clock;
      gm_AddTime(&ev->end, util_Random(4) + 8, 0, 0);
      return;
    }
    ev->end = ai_Clock;
    gm_AddTime(&ev->end, 1, 0, 0);
    return;
  }
  he_FreeEvent(ev);
}
/* 0x567d20, the allocation handler of the tutorial building tour event 0x85 (he_RunTutorialBuildingTour): the due
   clock is today at 7:00 */

void he_AllocTutorialBuildingTour(HEEVENT *ev) {
  ev->end = ai_Clock;
  ev->end.hour = 7;
  ev->end.min = 0;
}
/* 0x567d60, the run handler of the tutorial event 0x85 (only while cm_TutorialActive, else stage -1 frees it):
   stage 0 (in a running game, ai_GameState) sets the character's kind byte to 5; stage 1 before 22:00 collects
   the character's buildings (gm_BuildQuery(1, 4, chr), at most 0x40) plus the market building, picks one at
   random and shows it in the panel (sv_SelectPanelObject; in 3 of 4 cases, unless it is the market, at its main
   object or main room), the next run random(2) hours and random(0x3c) minutes from now; from 22:00 the next
   stage; stage 2 sets the kind byte to 6 and frees the event */
void he_RunTutorialBuildingTour(HEEVENT *ev) {
  int n;
  AIBLD *pick;
  AIBLD *b;
  AIOBJ *o;
  AIBLD *list
      [0x40]; /* the market goes in after at most 0x40 buildings: one past the end, as in the original's frame */

  n = 0;
  if (cm_TutorialActive == 0)
    ev->stage = -1;
  switch (ev->stage) {
  case 0:
    if (ai_GameState == 0)
      return;
    ai_Chars[ev->charId].kind = AICHAR_COMPUTER;
    ev->stage++;
    return;
  case 1:
    if (ai_Clock.hour >= 22) {
      ev->stage++;
      return;
    }
    for (b = gm_BuildQuery(1, 4, ev->charId); b != 0 && n < 0x40;
         b = gm_BuildNext())
      list[n++] = b;
    list[n++] = ai_MarketBuilding();
    if (n != 0) {
      pick = list[util_Random(n)];
      if (util_Random(4) != 0 && pick != ai_MarketBuilding()) {
        o = gm_BuildingMainObject(pick);
        if (o == 0)
          o = gm_GetGebaeudeHauptraum(pick);
        if (o != 0)
          sv_SelectPanelObject(pick, o->objId, "");
        else
          sv_SelectPanelObject(pick, -1, "");
      } else {
        sv_SelectPanelObject(pick, -1, "");
      }
    }
    ev->end = ai_Clock;
    ev->end.hour += util_Random(2);
    ev->end.min = util_Random(0x3c);
    return;
  case 2:
    ai_Chars[ev->charId].kind = AICHAR_HUMAN;
    /* fall through */
  case -2:
  case -1:
    he_FreeEvent(ev);
    return;
  default:
    return;
  }
}
/* 0x567f00, the allocation handler of the guard patrol event 0xa6 (he_RunPatrolEvent): its first run is today
   at 6:00 (end = ai_Clock, then hour 6 and min 0) and its sound slot exSlot -1 */

void he_AllocPatrolEvent(HEEVENT *ev) {
  ev->end = ai_Clock;
  he_View(ev)->exSlot = -1;
  ev->end.hour = 6;
  ev->end.min = 0;
}

/* the port's: the guard cart c's patrolWait set to wait by a field send (he_PatrolStep), its slot in exSlot */
static void he_SendPatrolWait(HEEVENT *ev, AIOBJ *c, unsigned char wait) {
  cm_BeginFieldBlock(c, c->objId);
  cm_AddFieldValue(sizeof(wait), 1, (char *)&c->cart.patrolWait - cm_FieldObject, &wait);
  he_View(ev)->exSlot = cm_SendFieldValues();
}

/* 0x567f50, one step of a guard cart c on the patrol event 0xa6 ev (he_RunPatrolEvent), unless the cart runs a job:
   below a fill of 40 + random(32) percent the cart is refilled (the message 0x10 to its owner, gm_ObjectBuildingOwner,
   for 100 - fill, due in 10 seconds; the owner pays 100 - fill times 0.008 of the cart's price, cm_SendMoveGoods);
   else at the building of its route's current point: at the route's start it first waits the steps its level allows
   (12, 8, 4, 2, 0); once at that building's door (and the building is no town market, or the cart belongs to the
   patrol building) it moves on to the next point of the route (wrapping to 0; the field send's cm slot goes to
   exSlot), else, in a building, it sends the message 0xf (the cart, the building it is in, the point's building).
   The port's: the wait count goes by the same field send, where the original's day master counted it in place on his
   machine alone (seam B); the town's one record runs in the events' region on every machine, where the sends apply in
   place and the repair and the transport go from their owner's home */
void he_PatrolStep(HEEVENT *ev, AIOBJ *c) {
  AICHAR *owner;
  RTSTOP *p;
  AIBLD *at;
  int n; /* the goods to refill, then the next route point */
  int count;
  int waits[AI_CART_PATROL_LEVELS];
  float price;
  unsigned char wait;

  if (c->cart.job != 0)
    return;
  owner = gm_ObjectBuildingOwner(c);
  if (c->fill < util_Random(0x20) + 0x28) {
    AIMSG m;
    memset(&m, 0, sizeof(m));
    m.fromId = m.to = owner->netId;
    m.type = HE_REPARATUR;
    m.flags = 1;
    m.time = ai_Clock;
    gm_AddTime(&m.time, 0, 0, 10);
    m.repair.car = c->objId;
    m.repair.mode = 5;
    m.repair.cost = 0;
    m.repair.n = 100 - c->fill;
    price = gm_ItemPrice(c->proto, 100) * 0.008f;
    n = 100 - c->fill;
    cm_SendMoveGoods(-1, owner->netId, ai_TownSlot, (int)(n * price));
    cm_SendLongMessage(&m);
    return;
  }
  p = rt_Stop(c, c->cart.routePoint);
  if (p == 0 || (at = gm_FindBuildingById(p->building)) == 0)
    return;
  wait = c->cart.patrolWait;
  if (c->cart.routePoint == 0) {
    waits[0] = 12;
    waits[1] = 8;
    waits[2] = 4;
    waits[3] = 2;
    waits[4] = 0;
    if (++wait < waits[c->cart.patrolLevel]) {
      he_SendPatrolWait(ev, c, wait);
      return;
    }
    wait = 0;
  }
  if (sv_IsCartAtDoor(c, at) != 0 &&
      (gm_IsMarketplace(at) == 0 || c->heldBy == he_PatrolBuilding->id)) {
    count = rt_Route(c)->stopCount;
    n = c->cart.routePoint + 1;
    if (n >= count)
      n = 0;
    cm_BeginFieldBlock(c, c->objId);
    if (wait != c->cart.patrolWait)
      cm_AddFieldValue(sizeof(wait), 1, (char *)&c->cart.patrolWait - cm_FieldObject, &wait);
    cm_AddFieldValue(4, 1, (char *)&c->cart.routePoint - cm_FieldObject, &n);
    he_View(ev)->exSlot = cm_SendFieldValues();
    return;
  }
  if (wait != c->cart.patrolWait)
    he_SendPatrolWait(ev, c, wait);
  {
    /* @original: m's scope opens before bld is fetched: bld (from a call inside the scope) may alias m, at and owner
       (fetched before it) may not, so bld->id follows the fill's stores and at->id is loaded ahead of m.n */
    AIBLD *bld;
    AIMSG m;

    bld = gm_ObjectBuilding(c);
    if (bld == 0)
      return;
    memset(&m, 0, sizeof(m));
    m.type = HE_TRANSPORT;
    m.fromId = -1;
    m.to = owner->netId;
    m.flags = 2;
    m.time = ai_Clock;
    m.cart = c->objId;
    m.startBld = bld->id;
    m.target = at->id;
    m.flag9e = 1;
    cm_SendLongMessage(&m);
  }
}
static int he_PatrolCartOrder(const void *a, const void *b) {
  int x = (*(AIOBJ *const *)a)->objId, y = (*(AIOBJ *const *)b)->objId;

  return x < y ? -1 : x > y;
}

/* 0x568220, the run handler of the guard patrol event 0xa6 (only while the game state byte ai_GameState is set; waits for
   the sound handle exSlot): state 0 looks up the patrol building (kind 0x44) and calls he_PatrolStep for every guard group
   cart (gm_Query (0, 2, 7, 4, 0x1d)) that has a route, is not flagged and has a pause counter; it runs again 15 minutes
   later; the negative states free the record. The port's: the town's one record runs in the events' region on every
   machine, whatever this machine shows (ai_GameState, which the original's day master read), and steps the carts by
   their objId, as their records' places in ai_Objects differ between the machines */

void he_RunPatrolEvent(HEEVENT *e) {
  static AIOBJ *carts[AI_MAX_OBJECTS];
  AIOBJ *g;
  int st, n, k;

  if (he_View(e)->exSlot != -1 && cm_GetSlotState(he_View(e)->exSlot) == CM_SLOT_PENDING)
    return;
  st = e->stage;
  he_View(e)->exSlot = -1;
  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    he_PatrolBuilding = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
    n = 0;
    for (g = gm_Query(0, 2, 7, 4, AI_GOODS_CART); g != 0 && n < AI_MAX_OBJECTS; g = gm_QueryNext()) {
      if (rt_Route(g) != 0 && (g->cart.flags & 1) == 0 && (g->flags & 0x20) == 0 &&
          g->cart.patrolOn != AI_CART_PATROL_OFF)
        carts[n++] = g;
    }
    qsort(carts, n, sizeof(carts[0]), he_PatrolCartOrder);
    for (k = 0; k < n; k++)
      he_PatrolStep(e, carts[k]);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0xf, 0);
    return;
  }
  he_FreeEvent(e);
}
/* 0x568310, registers the event types 0x02 .. 0xa6 (second part, after 0x553060): he_SetEventHandlers (type, alloc, run) for each (a non-zero result = out of table space: return 1), the type texts 0x52b350 (type, name, 0, menu id, icon) for the types with an entry in the event list, and the tip table 0x505ca0 (0x1a, 0x6fa1e0); returns 0 */
int he_RegisterEventTypes02(void) {
  if (he_SetEventHandlers(HE_UPGRADE_DUMMY, he_AllocObjectUpgrade, he_RunObjectUpgrade) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ARBEITER_EINSTELLEN, he_AllocHire, he_RunHireWorker) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MEISTER_EINSTELLEN, he_AllocHire, he_RunHireMaster) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TRANSPORT, he_AllocTransport, he_RunTransport) != 0)
    return 1;
  if (he_SetEventHandlers(HE_REPARATUR, he_AllocCartRepair, he_RunCartRepair) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MESSAGEBOX, he_AllocMessageBox, he_RunMessageBox) != 0)
    return 1;
  if (he_SetEventHandlers(HE_LAGERSLOTS_BAUEN, he_AllocSlotOrderStore, he_RunSlotOrder) != 0)
    return 1;
  if (he_SetEventHandlers(HE_LAGER_ERWEITERN, he_AllocSlotOrderStore, he_RunStoreExtension) !=
      0)
    return 1;
  if (he_SetEventHandlers(HE_KRAEUTER_SAMMELN, he_AllocHerbGathering, he_RunHerbGathering) != 0)
    return 1;
  sv_RegisterActivity(20, 0, 1, 1280, AI_FIELD(HEEVENT, herbGathering.good));
  if (he_SetEventHandlers(HE_GETIER_FANGEN, he_AllocAnimalHunt, he_RunAnimalHunt) != 0)
    return 1;
  sv_RegisterActivity(21, "Getier", 1, 1280, AI_FIELD(HEEVENT, animalHunt.good));
  if (he_SetEventHandlers(HE_SPIELER_TRAINIEREN, he_AllocStudy, he_RunStudy) != 0)
    return 1;
  sv_RegisterActivity(22, "Trainieren", 0, 1289, -1);
  if (he_SetEventHandlers(HE_GEHEIM_TREFFEN, he_AllocSecretMeeting, he_RunSecretMeeting) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SABOTAGE, he_AllocSabotage, he_RunSabotage) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SPIONAGE, he_AllocSpying, he_RunSpying) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PRUEGEL, he_AllocBrawl, he_RunBrawl) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEB_VERKAUFEN, he_AllocBuildingSale, he_RunBuildingSale) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEB_RENOVIEREN, he_AllocRepair, he_RunRepair) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEB_UPGRADEN, he_AllocUpgrade, he_RunUpgrade) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEB_ABREISSEN, he_AllocDemolish, he_RunDemolish) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEB_KAUFANGEBOT, he_AllocBuyBuilding, he_RunBuyBuilding) != 0)
    return 1;
  he_SetQuestionWindow(HE_GEB_KAUFANGEBOT, he_BuildingOfferWindow);
  if (he_SetEventHandlers(HE_GEB_RAUM_UPGRADEN, he_AllocRoomUpgrade, he_RunRoomUpgrade) != 0)
    return 1;
  if (he_SetEventHandlers(HE_KREDIT, he_AllocKredit, he_RunKredit) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MEISTER_PRUEFUNG, he_AllocDueIsStart, he_RunMasterExam) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MEISTER_PRUEFUNG_MSG, he_AllocExamNotice, he_RunMasterExamNotice) != 0)
    return 1;
  he_SetQuestionWindow(HE_MEISTER_PRUEFUNG_MSG, he_ExamNoticeWindow);
  he_SetQuestionClick(HE_MEISTER_PRUEFUNG_MSG, he_ExamNoticeClick);
  if (he_SetEventHandlers(HE_MEISTER_BESTANDEN, he_AllocMasterExamPass, he_RunMasterExamPassed) !=
      0)
    return 1;
  he_SetQuestionWindow(HE_MEISTER_BESTANDEN, he_ExamPassedWindow);
  if (he_SetEventHandlers(HE_GELDBOTE, he_AllocMoneyMessenger, he_RunMoneyMessenger) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ERNTEN, he_AllocHarvest, he_RunHarvest) != 0)
    return 1;
  sv_RegisterActivity(40, 0, 1, 1279, AI_FIELD(HEEVENT, harvest.type));
  if (he_SetEventHandlers(HE_ENTLASSEN, he_AllocDueInOne, he_RunDismissal) != 0)
    return 1;
  if (he_SetEventHandlers(HE_BEFOERDERN, he_AllocPromotion, he_RunPromotion) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PERSONAL_KUENDIGEN, he_AllocWorkerQuits, he_RunWorkerQuits) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PERSONAL_STEHLEN, he_AllocDueIsStart, he_RunWorkerTheft) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GELAGE, he_AllocCarousal, he_RunCarousal) != 0)
    return 1;
  if (he_SetEventHandlers(HE_KERKER_MEISTER_BESTECHEN, he_AllocBribe, he_RunBribeJailer) != 0)
    return 1;
  he_SetQuestionWindow(HE_KERKER_MEISTER_BESTECHEN, he_BribeJailerWindow);
  if (he_SetEventHandlers(HE_SIM_PERSONAL, he_AllocRoutine, he_RunRoutine) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MARKT_SUPERVISOR, he_AllocMarket, he_RunMarketSupervisor) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ENTFUEHREN, he_AllocKidnap, he_RunKidnap) != 0)
    return 1;
  sv_RegisterActivity(60, 0, 0, 1284, -1);
  if (he_SetEventHandlers(HE_SPIELER_ENTFUEHRT, he_AllocRansom, he_RunRansom) != 0)
    return 1;
  if (he_SetEventHandlers(HE_LOESEGELD, he_AllocRansomDemand, he_RunRansomDemand) != 0)
    return 1;
  he_SetQuestionWindow(HE_LOESEGELD, he_RansomDemandWindow);
  if (he_SetEventHandlers(HE_EINBRUCH, he_AllocBurglary, he_RunBurglary) != 0)
    return 1;
  sv_RegisterActivity(63, 0, 0, 1290, -1);
  if (he_SetEventHandlers(HE_GEB_SPIONAGE, he_AllocDueInOne, he_RunBuildingSpying) != 0)
    return 1;
  sv_RegisterActivity(64, 0, 0, 1283, -1);
  if (he_SetEventHandlers(HE_UEBERFALL, he_AllocAmbush, he_RunAmbush) != 0)
    return 1;
  sv_RegisterActivity(72, 0, 0, 1282, -1);
  if (he_SetEventHandlers(HE_ANGRIFF, he_AllocDueInOne, he_RunAttack) != 0)
    return 1;
  sv_RegisterActivity(73, 0, 0, 1290, -1);
  if (he_SetEventHandlers(HE_EVT_GROSS_BRAND, he_AllocFire, he_RunFire) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_BRAND, he_AllocBurn, he_RunBurn) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_WIRBELSTURM, he_AllocStorm, he_RunStormEvent) != 0)
    return 1;
  if (he_SetEventHandlers(HE_HEILEN, he_AllocHealing, he_RunHealing) != 0)
    return 1;
  sv_RegisterActivity(108, "Heilen", 0, 1285, -1);
  if (he_SetEventHandlers(HE_INIT_BETRIEB, he_AllocInitBusiness, he_RunInitBusiness) != 0)
    return 1;
  if (he_SetEventHandlers(HE_DIE_PLAYER, he_AllocDiePlayer, he_RunDiePlayer) != 0)
    return 1;
  if (he_SetEventHandlers(HE_KILL_PLAYER, he_AllocKillPlayer, he_RunKillPlayer) != 0)
    return 1;
  if (he_SetEventHandlers(HE_NACHTWAECHTER, he_AllocNightWatch, he_RunNightWatch) != 0)
    return 1;
  if (he_SetEventHandlers(HE_RAUBZUG, he_AllocDueInOne, he_RunRobbery) != 0)
    return 1;
  sv_RegisterActivity(117, 0, 0, 1282, -1);
  if (he_SetEventHandlers(HE_TITEL_FRIST, he_AllocTitleDue, he_RunTitleDue) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TUTORIAL_HINWEIS, he_AllocHint, he_RunHint) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TIPP, he_AllocTip, he_RunTip) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TUTORIAL_RUNDGANG, he_AllocTutorialBuildingTour,
                          he_RunTutorialBuildingTour) != 0)
    return 1;
  if (he_SetEventHandlers(HE_STADTWACHE_STREIFE, he_AllocPatrolEvent, he_RunPatrolEvent) != 0)
    return 1;
  gm_Shuffled(0x1a, he_TipOrder_gzu2);
  return 0;
}
