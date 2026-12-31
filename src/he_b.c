/* he_b.c -- Event handlers: income, production, searches, trade, research and construction events. */
struct AHMRECIPE;
struct D3SM;
struct SBBANK;
struct SBSAMPLE;
union AHMGRID;
struct D3SM;
#include "d2_types.h"
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "he.h"
void he_NoHandlerB(
    struct HEEVENT *
        ev); /* unlinked, defined at the end of the unit: the empty handler of the event types without one */
#include "he_b.h"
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

extern struct G16TRACKHANDLES snd_TrackHandles;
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
struct G15PLANT;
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
#include "he_errand.h" /* the port's: the AI's errands on every machine */
#include "aishared.h"  /* the port's: ai_HomePlayer */
#include "gv.h"
#include "ahm.h"
#include "am.h"
#include "amt.h"
#include "mission.h"
#include "rmsg.h"
#include "netsum.h"
#define HE_BARD_MARK                                                           \
  'hBrD' /* he_RunBard's mark of the bard's script (EVTSCRIPT.tag[0]) */
#define HE_LOVER_FLAG                                                          \
  0x800000 /* AICHAR.flags1c8: has a keeper (he_StartLover sets it, he_RunLover clears it) */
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

/* unit split: the declarations of he before the moved functions */
#include <stdarg.h>
#include <math.h>
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
struct D3OBJECT;
int sprintf(char *buf, const char *fmt, ...);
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
void he_FreeEventNow(HEEVENT *r); /* 0x56f040 */

/* 0x568aa0, ends every started loan event 0x23 (he_EndEventNow) whose partner (HEEVENT.loan.partner, the other party's
   netId) is the character c: gm_ReleaseCharacter calls it before the character is released. The original's test
   of the copy marks (opts & 3) picked the active copy; a shared record is every machine's, without marks */

void he_EndLoansWith(AICHAR *rec) {
  AICHAR *c = rec;
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_KREDIT); e != 0; e = he_NextEvent()) {
    if (e->loan.partner == (int)c->netId)
      he_EndEventNow(e);
  }
}

float gm_MeanLiking(int c, int n, int *ids);

/* 0x568ae0, the allocation handler of the extraction event 3 (its run handler 0x568be0): the work left and the
   unit's work are the work time of its good (ai_ObjProtos), both clocks are the start clock, the rate is
   (gm_MeanLiking (charId, 8, ids) - 0.5) * 0.25 and the minutes counter is 0; every character whose job is this
   event joins the group of its building; the next run is one minute ahead */

void he_AllocExtraction(HEEVENT *e) {
  AIBLD *b;
  AICHAR *rec;
  double d;
  int v;

  v = (int)(&ai_ObjProtos[e->extraction.good])->workTime;
  e->extraction.unitLeft = v;
  e->end = e->start;
  e->extraction.unitWork = (float)v;
  e->workClock = e->start;
  d = gm_MeanLiking(e->charId, 8, e->ids) - 0.5;
  e->extraction.minutes = 0;
  e->extraction.rate = (float)(d * 0.25);
  b = gm_FindBuildingById(e->extraction.building);
  for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
    if (rec->job == he_EventRef(e))
      sv_MoveToGroup(b, 0, rec->id, e);
  }
  gm_AddTime(&e->end, 0, 0, 1);
}
/* 0x568be0, the run handler of the extraction event 3 (its alloc handler he_AllocExtraction): without its building
   (extraction.building) every character on the event leaves the group and the event is freed. The building's owner
   counts unless it is the player's character. Stage 0 goes to 1. Stage 1 goes to 2 when no workers are left (the
   rank1Count / rank2Count); else the factor is 1 + 0.01 * the building's skill (gm_BuildingSkill); every 60 minutes
   (extraction.minutes) the opinion the eight characters ids[] have of the owner changes by 2 - treatment (unless it is
   2) and the rate becomes (gm_MeanLiking - 0.5) * 0.25; the minutes since workClock add to the counter. While the due
   clock is past, the work left extraction.unitLeft loses the work minutes since workClock times (2 * rank1Count +
   rank2Count) times (factor + rate); a used-up unit takes the next batch of the goods (at most the goods' batch) from
   extraction.source to extraction.store and adds the goods' work time, until it is positive; without the goods left the
   owner gets the news 0x1bb7 ("_NACHRICHTEN_HS_07"), the characters leave the group and the event is freed; workClock
   takes the due clock, which moves 5 seconds on. Stage 2 goes back to 1 while workers are left, else the characters
   leave the building's group and the event is freed (stage -1 when the building is gone); -1 / -2 free it too */
void he_RunExtraction(HEEVENT *ev) {
  AIBLD *bld;
  float factor;
  float amount;
  AIOBJ *from;
  AIOBJ *to;
  char text[0x100];
  AICHAR *owner;
  const AIOBJPROTO *good;
  AIOBJ *stock;
  int i;
  int n;

  owner = 0;
  gm_FindById(&bld, 0, 0, ev->extraction.building);
  if (bld == 0) {
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].job == he_EventRef(ev))
        he_ErrandMoveOut(ev, &ai_Chars[i]);
    }
    he_FreeEvent(ev);
    return;
  }
  /* the port's: the player the original's machine read is its issuer's, the owner's home's (aishared.h) */
  if (bld->owner != 0xffff && &ai_Chars[bld->owner] != ai_HomePlayer(&ai_Chars[bld->owner]))
    owner = &ai_Chars[bld->owner];
  switch (ev->stage) {
  case 0:
    ev->stage++;
    return;
  case 1:
    if (ev->rank1Count == 0 && ev->rank2Count == 0) {
      ev->stage = 2;
      return;
    }
    gm_FindById(&bld, 0, 0, ev->extraction.building);
    factor = gm_BuildingSkill(bld, 1, 1) * 0.01 + 1.0;
    if (ev->extraction.minutes >= 60) {
      for (i = 0; i < 8 && owner != 0; i++) {
        if (ev->ids[i] != -1 && bld->treatment != 2)
          cm_SendRelations(owner->netId, ev->ids[i], 2 - bld->treatment, 0);
      }
      if (owner != 0)
        ev->extraction.rate =
            (float)((gm_MeanLiking(owner->id, 8, ev->ids) - 0.5) * 0.25);
      ev->extraction.minutes = 0;
    }
    n = gm_WorkMinutesBetween(&ev->workClock, &ai_Clock, 0);
    if (n > 0)
      ev->extraction.minutes += n;
    factor += ev->extraction.rate;
    while (gm_CompareTime(&ev->end, &ai_Clock) < 0) {
      good = (&ai_ObjProtos[ev->extraction.good]);
      amount = (float)ev->extraction.unitLeft;
      n = gm_WorkMinutesBetween(&ev->workClock, &ev->end, 0) *
          (ev->rank1Count * 2 + ev->rank2Count);
      ev->extraction.unitLeft = (int)(amount - n * factor);
      while (ev->extraction.unitLeft <= 0) {
        gm_FindById(0, &from, 0, ev->extraction.source);
        stock = gm_Query(AI_OBJ_LINKS(from)->list, 1, 0, ev->extraction.good);
        gm_FindById(0, &to, 0, ev->extraction.store);
        if (stock == 0) {
          txt_Format(text, TXT_NEV_VORKOMMEN_ERSCHOEPFT,
                     ev->extraction.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME, bld);
          he_NoticeQuickjump(ai_Chars[ev->charId].netId, -1, text, 0, 0x5f1, bld->id, -1, 0, "_NACHRICHTEN_HS_07");
          for (i = 0; i < 768; i++) {
            if (ai_Chars[i].job == he_EventRef(ev))
              he_ErrandMoveOut(ev, &ai_Chars[i]);
          }
          he_FreeEvent(ev);
          return;
        }
        n = good->batch;
        if (n >= stock->count)
          n = stock->count;
        cm_SendExSellObject(ev->extraction.store, ev->extraction.source, ev->extraction.good, n,
                            ai_TownSlot, 0);
        ev->extraction.unitLeft += good->workTime;
        ev->extraction.unitWork = (float)ev->extraction.unitLeft;
      }
      ev->workClock = ev->end;
      gm_AddTime(&ev->end, 0, 0, 5);
    }
    return;
  case 2:
    if (ev->rank1Count > 0 || ev->rank2Count > 0) {
      ev->stage = 1;
      return;
    }
    gm_FindById(&bld, 0, 0, ev->extraction.building);
    if (bld == 0) {
      ev->stage = -1;
      return;
    }
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].job == he_EventRef(ev))
        he_ErrandMoveOut(ev, &ai_Chars[i]);
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].job == he_EventRef(ev))
        he_ErrandMoveOut(ev, &ai_Chars[i]);
    }
    he_FreeEvent(ev);
    return;
  default:
    return;
  }
}
/* 0x5690c0, the allocation handler of the production event ("he_AllocProduktion()"): the building (0xbc) and the good
   (0xac) are taken; both clocks (0x52 / 0x60) are the start clock (0x44), the amount (0xb4 / 0xb8) is the good's work
   time (its record's 0x22), due 1 unit later; the state 0xc4 = -1 and 0xc8 = 0; every character whose job (0x17c) is
   this event moves to the building's group; the rate 0xcc = (the workers' mean liking of the owner - 0.5) * 0.25 and
   0xd4 = 1.0; an unset owner (chr 0xffff) with a found building prints the debug text */

void he_AllocProduktion(HEEVENT *ev) {
  HEEVENT *p = ev;
  char buf[0x200];
  AIBLD *b;
  const AIOBJPROTO *g;
  int o, id;
  AICHAR *rec;
  float v;

  if (ev->charId == 0xffff) {
    o = (int)gm_FindBuildingById(p->production.building);
    if (o != 0)
      txt_Format(buf, (intptr_t)"he_AllocProduktion(): geb:%G", o);
  }
  b = gm_FindBuildingById(p->production.building);
  g = ai_ObjProtos;
  id = p->production.good;
  v = (float)g[id].workTime;
  ev->end = ev->start;
  ev->workClock = ev->start;
  p->production.unitLeft = v;
  p->production.unitWork = v;
  gm_AddTime(&ev->end, 0, 0, 1);
  p->production.slot = HE_PRODUCTION_NONE;
  p->production.lacking = 0;
  for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
    if (rec->job == he_EventRef(ev))
      sv_MoveToGroup(b, 0, rec->id, ev);
  }
  p->production.rate = (gm_MeanLiking(ev->charId, 8, ev->ids) - 0.5) * 0.25;
  p->production.staff = 1.0f;
}

int he_HasEvent9f(AICHAR *a);

/* cm.c cm_ExMakeGoods' refusal kind of a slot: the inputs or the room missing */
#define HE_SLOT_NO_INPUTS 8

/* what the make or order of the slot `slot` did, as HEEVENT.production.slot keeps it (he.h HE_PRODUCTION_SENT) */
static int he_ProductionSent(int slot) {
  if (cm_GetSlotState(slot) != CM_SLOT_REFUSED)
    return HE_PRODUCTION_SENT;
  return cm_TxStates_tbl[slot].kind == HE_SLOT_NO_INPUTS ? HE_PRODUCTION_NO_INPUTS : HE_PRODUCTION_REFUSED;
}

/* the port's: the first of this machine's news boxes that the event of the id `from` sent (its fromId), freed where it
   shows, whatever the code around: each machine's display, which a shared region's search does not see
   (he_SeenShared) */
static void he_DropNewsOf(int from) {
  HEEVENT *e;
  int i;

  for (i = 0; i <= he_EventTop && i < HE_ALL_EVENTS; i++)
    if ((e = he_EventAt((unsigned)i))->kind == HE_MESSAGEBOX && e->fromId == from) {
      he_FreeEvent(e);
      return;
    }
}

/* 0x569210, the run handler of the production event (he_AllocProduktion; "he_RunProduktion()"): without a character it
   frees itself (the debug text names the building). Stage 1 goes to 2 when no workers are left (rank1Count /
   rank2Count). A make message sent (slot) is waited for; once it failed (state 2) and a worker is on the event, the
   master is not away (flags1b4 bit 1) and no shortage was reported yet, the owner of kind 6 / 7 gets the news why: the
   store holds the good and has no room for it (0x1bb3, "_NACHRICHTEN_HS_04"), no room at all (0x1bb4, "_HS_05") or the
   inputs were missing (0x1bb2, the shortage news of the building type, cm_TxStates_tbl kind 8); the smoke stops.
   Without a pending message the work runs: the factor is 1 + 0.01 * the building's skill, plus the master's skill
   skills[1] / 1008 for an owner of kind 6 / 7, halved with flag 0x20 and the item 0x178; every 60 minutes the opinion
   the workers ids[] have of the owner changes by 2 - treatment, their mean factor (health, skill for the titles 0x1b /
   0x1c, the place factor, x 1.25 with the item 0x2ba; x 0.9 with an event 0x9f) and the liking rate are taken anew.
   While the due clock is past and the store (kind 0x2a / 0x116) has the inputs (AIOBJPROTO.in / need) and room, the
   work minutes times (1.3 * rank1Count + rank2Count) times the rate wear the amount down; every work time used up makes
   one unit (cm_SendMakeGoods); without units and the good no longer in the store, the good is ordered
   (cm_SendExSellObject). A shortage reports as above (once), stops the smoke and waits 5 minutes. Stage 2 goes back to
   1 while workers are left, else the workers leave the building's group, the smoke stops and the event is freed; -1 /
   -2 free it */
void he_RunProduktion(HEEVENT *ev) {
  HEEVENT *p = ev;
  AIBLD *bld;
  AIOBJ *store;
  float f;
  float fv;
  float skill;
  float sum;
  const AIBLDPROTO *bt;
  char name[MAX_PATH];
  char text[0x400];
  char buf[0x200];
  AICHAR *rec;
  AICHAR *worker;
  AICHAR *master;
  AIOBJ *mainObj;
  AIOBJ *o;
  const AIOBJPROTO *g;
  int news;
  int n;
  int i;
  int units;

  name[0] = 0;
  if (ev->charId == 0xffff) {
    bld = gm_FindBuildingById(p->production.building);
    if (bld != 0)
      txt_Format(buf, (intptr_t)"he_RunProduktion(): geb:%G", bld);
    he_FreeEvent(ev);
    return;
  }
  switch (ev->stage) {
  case 1:
    if (ev->rank1Count <= 0 && ev->rank2Count <= 0) {
      ev->stage++; /* no workers left: on to stage 2 */
      return;
    }
    if (p->production.slot != HE_PRODUCTION_NONE) {
      gm_FindById(&bld, 0, 0, p->production.building);
      if (bld == 0) {
        ev->stage = -1;
        return;
      }
      bt = &ai_BldProtos[bld->type];
      if (p->production.slot == HE_PRODUCTION_REFUSED || p->production.slot == HE_PRODUCTION_NO_INPUTS) {
        worker = 0;
        name[0] = 0;
        master = gm_FindCharacterByMaster(bld);
        for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
          if (rec->job == he_EventRef(ev))
            worker = rec;
        }
        if (worker != 0 && (master == 0 || (master->flags1b4 & AI_WORK_ORDER_ACTIVE) == 0) &&
            p->production.lacking == 0) {
          gm_FindById(0, &store, 0, p->production.store);
          mainObj = gm_BuildingMainObject(bld);
          if (gm_Query(AI_OBJ_LINKS(store)->list, 1, 0, p->production.good) != 0 &&
              gm_FreeCapacity(store, p->production.good, 1) == 0) {
            txt_Format(text, TXT_NEV_PRODUKTION_LAGERSLOT_VOLL, bld,
                       p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
            strcpy(name, "_NACHRICHTEN_HS_04");
          } else if (gm_FreeCapacity(store, p->production.good, 1) == 0) {
            txt_Format(text, TXT_NEV_PRODUKTION_KEIN_SLOT_FREI, bld,
                       p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
            strcpy(name, "_NACHRICHTEN_HS_05");
          } else {
            if (p->production.slot != HE_PRODUCTION_NO_INPUTS)
              goto wait;
            txt_Format(text, TXT_NEV_PRODUKTION_ROHSTOFF_FEHLT, bld,
                       p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
            if (bt->kind == gt_KIRCHE)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_01");
            else if (bt->kind == gt_KRAEUTERLADEN)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_03");
            else if (bt->kind == gt_WALDSTUECK)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_05");
            else if (bt->kind == gt_STEINBRUCH)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_07");
            else if (bt->kind == gt_MINE)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_09");
            else if (bt->kind == gt_PARFUMERIE)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_11");
            else if (bt->kind == gt_SCHMIEDE)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_13");
            else if (bt->kind == gt_STEINMETZ)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_15");
            else if (bt->kind == gt_TISCHLER)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_17");
            else if (bt->kind == gt_WIRTSHAUS)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_19");
            else if (bt->kind == gt_DOMIZIL)
              strcpy(name, "_NACHRICHTEN_DOMIZIL_02");
            else if (bt->kind == gt_SCHNEIDEREI || bt->kind == gt_ZIGEUNERLAGER || bt->kind == gt_FRIEDHOF)
              strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_20");
          }
          if (ai_Chars[bld->owner].kind == AICHAR_PLAYER ||
              ai_Chars[bld->owner].kind == AICHAR_NETPLAYER) {
            news = 0x5f1;
            master = gm_FindCharacterByMaster(bld);
            if (master != 0 && (master->flags1b4 & AI_WORK_ORDER_ACTIVE))
              news = 0x60d;
            if (name[0] != 0)
              he_NoticeQuickjump(ai_Chars[bld->owner].netId, ev->id, text, 0, news, bld->id, mainObj->objId, 0,
                                 name);
            else
              he_NoticeQuickjump(ai_Chars[bld->owner].netId, ev->id, text, 0, news, bld->id, mainObj->objId, 0, 0);
          }
          if (bld != 0 && AI_BLD_VIEW(bld)->smokeEffect != -1)
            cm_SendUpdateSmoke(bld->id);
          p->production.lacking = 1;
        }
      wait:
        p->production.slot = HE_PRODUCTION_NONE;
        gm_AddTime(&ev->end, 0, 5, 0);
        return;
      }
    }
    gm_FindById(&bld, 0, 0, p->production.building);
    if (bld == 0) {
      ev->stage = -1;
      return;
    }
    if (AI_BLD_VIEW(bld)->smokeEffect == -1)
      cm_SendUpdateSmoke(bld->id);
    bt = &ai_BldProtos[bld->type];
    f = gm_BuildingSkill(bld, 1, 1) * 0.01 + 1.0;
    master = gm_FindCharacterByMaster(bld);
    if (master == 0)
      master = &ai_Chars[bld->owner];
    f += master->kind == AICHAR_PLAYER || master->kind == AICHAR_NETPLAYER
             ? (float)(master->skills[AI_SKILL_CRAFT] * 0.000992063492063492)
             : 0.0f;
    if ((bld->marks & AIBLD_FL_UNKENDUNK) && ai_BuildingHasItem(bld, 0x178))
      f = f * 0.5;
    if (p->production.minutes >= 60) {
      n = 0;
      sum = 0;
      for (i = 0; i < 8; i++) {
        if (ev->ids[i] == -1)
          continue;
        if (bld->treatment != 2)
          cm_SendRelations(ai_Chars[bld->owner].netId, ev->ids[i],
                           2 - bld->treatment, 0);
        worker = gm_FindChar(ev->ids[i]);
        if (worker != 0) {
          fv = gm_HealthRatio(worker);
          if (worker->staffKind == 0x1b || worker->staffKind == 0x1c) {
            skill = gm_GetSkill(worker, 1);
            fv = (skill + 0.5) * fv;
            if (worker->flags1b4 & 1)
              fv = 0.01f;
          }
          if (worker->flags1cc & AI_CHF2_ALCHEMIST)
            fv = ahm_RecipeFactor(worker, p->production.good) * fv;
          sum +=
              ai_InventoryHas(&ai_Chars[bld->owner], ob_TRUNK_DER_ARBEITSFREUDE) ? fv * 1.25f : fv;
        }
        n++;
      }
      if (n != 0) {
        p->production.staff = sum / n;
        if (he_HasEvent9f(&ai_Chars[bld->owner]))
          p->production.staff = p->production.staff * 0.9f;
      }
      sv_CountGroupMembers(ev);
      p->production.rate = (gm_MeanLiking(bld->owner, 8, ev->ids) - 0.5) * 0.25;
      p->production.minutes = 0;
    }
    n = gm_WorkMinutesBetween(&ev->workClock, &ai_Clock, 0);
    if (n > 0)
      p->production.minutes += n;
    f = ((bld->marks & AIBLD_FL_STAFF_BONUS ? f + 0.1f : f) + p->production.rate +
         (bld->treatment - 2) * 0.1) *
        p->production.staff;
    if (gm_FindById(0, &store, 0, p->production.store) == 0 ||
        (store->proto != ob_LAGERFLAECHE && store->proto != ob_LAGERFLAECHE_ALLGEMEIN)) {
      /* the port's: fixes the original's free without its workers (0x569a1a / 0x569a32 jump to 0x56a0cd, past the
         leave loop at 0x56a0a3): they stayed on the freed job, busy for their master, until a production event in the
         same record took them up. They leave as at the stage -1 exit */
      for (rec = ai_Chars; rec < &ai_Chars[AI_MAX_CHARS]; rec++) {
        if (rec->job == he_EventRef(ev))
          he_ErrandMoveOut(ev, rec);
      }
      he_FreeEvent(ev);
      return;
    }
    if (gm_Query(AI_OBJ_LINKS(store)->list, 1, 0, p->production.good) != 0 &&
        gm_FreeCapacity(store, p->production.good, 1) == 0) {
      txt_Format(text, TXT_NEV_PRODUKTION_LAGERSLOT_VOLL, bld,
                 p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      strcpy(name, "_NACHRICHTEN_HS_04");
    } else if (gm_FreeCapacity(store, p->production.good, 1) == 0) {
      txt_Format(text, TXT_NEV_PRODUKTION_KEIN_SLOT_FREI, bld,
                 p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      strcpy(name, "_NACHRICHTEN_HS_05");
    } else {
      g = (&ai_ObjProtos[p->production.good]);
      for (i = 0; i < 4; i++) {
        if (g->in[i] != 0) {
          o = gm_Query(AI_OBJ_LINKS(store)->list, 1, 0, g->in[i]);
          if (o == 0 || gm_ListAmount(store, o) < g->need[i])
            goto lacking;
        }
      }
      if (p->production.lacking != 0) {
        he_DropNewsOf(ev->id);
        p->production.lacking = 0;
        if (he_View(ev)->gfx != 0) {
          he_FreeGfxInfo(he_View(ev)->gfx);
          he_View(ev)->gfx = 0;
        }
        ev->workClock = ev->end;
      }
      while (gm_CompareTime(&ev->end, &ai_Clock) < 0) {
        g = (&ai_ObjProtos[p->production.good]);
        p->production.unitLeft = p->production.unitLeft -
                              gm_WorkMinutesBetween(&ev->workClock, &ev->end, 0) *
                                  (ev->rank1Count * 1.3f + ev->rank2Count) * f;
        units = 0;
        while (p->production.unitLeft <= 0.0f) {
          p->production.unitLeft = g->workTime + p->production.unitLeft;
          p->production.unitWork = p->production.unitLeft;
          units++;
        }
        if (units != 0)
          p->production.slot = he_ProductionSent(cm_SendMakeGoods(p->production.store, p->production.good, units));
        else if (p->production.slot == HE_PRODUCTION_NONE &&
                 gm_Query(AI_OBJ_LINKS(store)->list, 1, 0, p->production.good) == 0)
          p->production.slot =
              he_ProductionSent(cm_SendExSellObject(store->objId, -1, p->production.good, 0, ai_TownSlot, 0));
        ev->workClock = ev->end;
        gm_AddTime(&ev->end, 0, 1, 0);
      }
      return;
    lacking:
      txt_Format(text, TXT_NEV_PRODUKTION_ROHSTOFF_FEHLT, bld,
                 p->production.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      if (bt->kind == gt_KIRCHE)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_01");
      else if (bt->kind == gt_KRAEUTERLADEN)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_03");
      else if (bt->kind == gt_WALDSTUECK)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_05");
      else if (bt->kind == gt_STEINBRUCH)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_07");
      else if (bt->kind == gt_MINE)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_09");
      else if (bt->kind == gt_PARFUMERIE)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_11");
      else if (bt->kind == gt_SCHMIEDE)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_13");
      else if (bt->kind == gt_STEINMETZ)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_15");
      else if (bt->kind == gt_TISCHLER)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_17");
      else if (bt->kind == gt_WIRTSHAUS)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_19");
      else if (bt->kind == gt_SCHNEIDEREI || bt->kind == gt_ZIGEUNERLAGER || bt->kind == gt_FRIEDHOF)
        strcpy(name, "_NACHRICHTEN_ROHSTOFFMANGEL_HS_20");
    }
    mainObj = gm_BuildingMainObject(bld);
    if (p->production.lacking == 0 &&
        AICHAR_IS_HUMAN(ai_Chars[bld->owner].kind)) {
      news = 0x5f1;
      master = gm_FindCharacterByMaster(bld);
      if (master != 0 && (master->flags1b4 & AI_WORK_ORDER_ACTIVE))
        news = 0x60d;
      if (mainObj != 0)
        he_NoticeQuickjump(ai_Chars[bld->owner].netId, ev->id, text, 0, news, bld->id, mainObj->objId, 0, name);
      else
        he_NoticeQuickjump(ai_Chars[bld->owner].netId, ev->id, text, 0, news, bld->id, -1, 0, name);
    }
    if (bld != 0 && p->production.lacking == 0 && AI_BLD_VIEW(bld)->smokeEffect != -1)
      cm_SendUpdateSmoke(bld->id);
    p->production.lacking = 1;
    p->production.slot = HE_PRODUCTION_NONE;
    gm_AddTime(&ev->end, 0, 5, 0);
    ev->workClock = ev->end;
    return;
  case 0:
    ev->stage++;
    return;
  case 2:
    if (ev->rank1Count > 0 || ev->rank2Count > 0) {
      ev->stage = 1;
      return;
    }
    gm_FindById(&bld, 0, 0, p->production.building);
    if (bld == 0) {
      ev->stage = -1;
      return;
    }
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    if (bld != 0)
      cm_SendUpdateSmoke(bld->id);
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    gm_FindById(&bld, 0, 0, p->production.building);
    if (bld != 0)
      cm_SendUpdateSmoke(bld->id);
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    he_FreeEvent(ev);
    return;
  default:
    return;
  }
}
/* 0x56a100, the allocation handler of a search event 8 / 9: both clocks (end and workClock) start at the event's
   start clock, and the end is a random 0 .. 59 minutes later (kind 4) */

void he_AllocDepositSearch(HEEVENT *e) {
  e->end = e->start;
  e->workClock = e->start;
  gm_AddTime(&e->end, 4, util_Random(0x3c), 0);
}
/* 0x56a170, the run handler of the search event 8 ("Suchen", he_AllocDepositSearch): stage 0 goes to 1; stage 1 frees
   the event when no workers are left (rank1Count / rank2Count), else waits for the due clock; then, with its building
   (else stage -1), the workers find (random(batch * 40) + batch * 40) times their number of the good
   (AIOBJPROTO.batch), handed to the event's store (cm_SendExSellObject from nobody), the building's owner gets the news
   0x1bb8 ("_NACHRICHTEN_HS_08"), the workers join the building's group and the event is freed; -1 / -2 send the workers
   off and free it */
void he_RunDepositSearch(HEEVENT *ev) {
  HEEVENT *s = ev;
  AIBLD *bld;
  char text[0x200];
  const AIOBJPROTO *g;
  AICHAR *rec;
  int amount;

  switch (ev->stage) {
  case 0:
    ev->stage++;
    return;
  case 1:
    if (ev->rank1Count == 0 && ev->rank2Count == 0)
      break;
    if (gm_CompareTime(&ev->end, &ai_Clock) >= 0)
      return;
    gm_FindById(&bld, 0, 0, s->depositSearch.building);
    if (bld == 0) {
      ev->stage = -1;
      return;
    }
    g = (&ai_ObjProtos[s->depositSearch.good]);
    amount = (util_Random(g->batch * 40) + g->batch * 40) *
             (ev->rank1Count + ev->rank2Count);
    cm_SendExSellObject(s->depositSearch.store, -1, s->depositSearch.good, amount, ai_TownSlot,
                        0);
    txt_Format(text, TXT_NEV_VORKOMMEN_GEFUNDEN,
               s->depositSearch.good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME, bld, amount);
    he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5f1, bld->id, -1, 0, "_NACHRICHTEN_HS_08");
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x56a360, the allocation handler of the search event 9: both clocks (end and workClock) start at the event's start
   clock, and the end is 7 hours and a random 30 .. 59 minutes later */

void he_AllocNewDepositSearch(HEEVENT *e) {
  e->end = e->start;
  e->workClock = e->start;
  gm_AddTime(&e->end, 7, util_Random(0x1e) + 0x1e, 0);
}

/* 0x56a3d0, the run handler of the search event 9 (the second "Suchen" activity, he_AllocNewDepositSearch): stage 0 goes to 1;
   stage 1 frees the event when no workers are left (rank1Count / rank2Count), else waits for the due clock; then,
   with its building (else stage -1), the first good of the kind 0x17 with a count of 1 in the source object's list
   (gm_Query key 4) is found: one more of it goes to the source, three of every good the building can make
   (gm_BuildKindObjects, not of the kind 0x17) whose other inputs the source holds at least twice, and
   (random(batch * 30) + batch * 30) times the workers of it to the event's store; the owner gets the news 0x1bb8
   ("_NACHRICHTEN_HS_08"). The workers join the building's group and the event is freed; -1 / -2 send the
   workers off and free it */
void he_RunNewDepositSearch(HEEVENT *ev) {
  HEEVENT *s = ev;
  AIBLD *bld;
  AIOBJ *src;
  int i;
  char text[0x200];
  AIOBJ *found;
  AIOBJ *o;
  const AIOBJPROTO *g;
  AICHAR *rec;
  int j;
  int ok;
  int amount;

  switch (ev->stage) {
  case 0:
    ev->stage++;
    return;
  case 1:
    if (ev->rank1Count == 0 && ev->rank2Count == 0)
      break;
    if (gm_CompareTime(&ev->end, &ai_Clock) >= 0)
      return;
    gm_FindById(&bld, 0, 0, s->newDepositSearch.building);
    if (bld == 0) {
      ev->stage = -1;
      return;
    }
    gm_FindById(0, &src, 0, s->newDepositSearch.source);
    for (found = gm_Query(AI_OBJ_LINKS(src)->list, 1, 4, 0x17); found != 0;
         found = gm_QueryNext()) {
      if (found->count == 1)
        break;
    }
    if (found != 0) {
      cm_SendExSellObject(src->objId, -1, found->proto, 1, ai_TownSlot, 0);
      gm_BuildKindObjects(bld);
      for (i = 0; i < gm_KindObjNum; i++) {
        g = (&ai_ObjProtos[gm_KindObjs[i]]);
        if (g->type == 0x17)
          continue;
        ok = 1;
        for (j = 0; ok && j < 4; j++) {
          if (g->in[j] != 0 && g->in[j] != found->proto) {
            o = gm_Query(AI_OBJ_LINKS(src)->list, 1, 0, g->in[j]);
            if (o == 0 || o->count < 2)
              ok = 0;
          }
        }
        if (ok)
          cm_SendExSellObject(src->objId, -1, gm_KindObjs[i], 3, ai_TownSlot,
                              0);
      }
      g = (&ai_ObjProtos[found->proto]);
      amount = (util_Random(g->batch * 30) + g->batch * 30) *
               (ev->rank1Count + ev->rank2Count);
      cm_SendExSellObject(s->newDepositSearch.store, -1, found->proto, amount, ai_TownSlot,
                          0);
      txt_Format(text, TXT_NEV_VORKOMMEN_GEFUNDEN,
                 found->proto * 2 + TXT_OBJ_KEIN_OBJEKT_NAME, bld, amount);
      he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5f1, bld->id, -1, 0, "_NACHRICHTEN_HS_08");
    }
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    he_FreeEvent(ev);
    return;
  case -2:
  case -1:
    for (rec = ai_Chars; (intptr_t)rec < (intptr_t)&ai_Chars[768]; rec++) {
      if (rec->job == he_EventRef(ev))
        he_ErrandMoveOut(ev, rec);
    }
    break;
  default:
    return;
  }
  he_FreeEvent(ev);
}
/* 0x56a710, the run handler of the new-occurrence debug event 0xa ("HE_NEUE_VORKOMMEN_SUCHEN_MSG"): stage 0 opens
   the message panel "Misc\EventMessagebox" (he_OpenEventSlot, its slot at +0x74), shows the bug text with the name of
   the good and goes to stage 1; stage 1 frees the event once that panel's window was clicked on (gfx_ClickedForm, the
   id 0); -1 / -2 release the slot and free it */

void he_RunNewOccurrenceMsg(HEEVENT *ev) {
  HEEVENT *v = ev;
  int good;

  switch (ev->stage) {
  case -2:
  case -1:
    he_ReleaseSlot(ev);
    he_FreeEvent(ev);
    return;
  case 0:
    good = v->occurrenceNews.good;
    he_OpenEventSlot(ev, 0, 0, "Misc\\EventMessagebox", 0x5f2);
    d2_SetForm(he_View(ev)->slot->win, 0);
    io_PrintText((intptr_t)"HE_NEUE_VORKOMMEN_SUCHEN_MSG: Ich bin ein Bug !!! "
                           "%s gefunden!!",
                 good * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
    ev->stage++;
    return;
  case 1:
    if (gfx_ClickedForm == he_View(ev)->slot->win && d2_ClickId != -1 &&
        d2_ClickId == D2CLICK_TEXT) {
      he_ReleaseSlot(ev);
      he_FreeEvent(ev);
    }
    return;
  }
}

/* 0x56a7b0, the allocation handler of the trade event 0xb: when another event of the same kind already works for the same good (0xac) of another sender (0x10) this record is freed; else both clocks (0x52 / 0x60) are the start clock (0x44), due 1 unit later, the handles 0xe8 / 0xec = -1, and a move-goods message 0xf (AIMSG: type 0xf, to the character chr, fromId -1, the clock, the good (arg[0]), the buyer (from, arg[1]), the building (0xb0, arg[2]), the event id (0xa0)) is posted unless the flag 0xf1 is set (then due 1 + 0x1e later); modes 0xf0 = 4 when the character (0xb4) exists */
void he_AllocTrade(HEEVENT *ev) {
  HEEVENT *p = ev;
  AIMSG msg;
  HEEVENT *e2;

  for (e2 = he_FindEvent(2, 0, HE_AI_WATCH_TRANSPORT, 3, ev->fromId); e2 != 0;
       e2 = he_NextEvent()) {
    if (e2->trade.cart == p->trade.cart && e2->id != ev->id) {
      he_FreeEvent(ev);
      return;
    }
  }
  ev->end = ev->start;
  ev->workClock = ev->start;
  gm_AddTime(&ev->end, 0, 1, 0);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_TRANSPORT;
  msg.fromId = -1;
  msg.to = ai_Chars[ev->charId].netId;
  msg.flags = 2;
  msg.time = ev->start;
  msg.arg[0] = p->trade.cart;
  msg.arg[1] = ev->fromId;
  msg.arg[2] = p->trade.building;
  msg.postingEvent = ev->id;
  if (gm_FindObjectInst(p->trade.cart) != 0) {
    if (p->trade.deferred != 0)
      gm_AddTime(&ev->end, 1, 0x1e, 0);
    else
      cm_SendLongMessage(&msg);
  } else
    he_FreeEvent(ev);
  p->trade.tries = 0;
  if (gm_FindChar(p->trade.trader) != 0)
    p->trade.tries = 4;
}

/* 0x56a960, the run handler of the trade event 0xb (he_AllocTrade): a cart (trade.cart) of the character trade.trader
   trades at the building trade.building. Stage -2 restarts it for the player's character. While its move or message
   send is still open it waits a minute (the port's: no wait; its moves apply in place in the events' region, and so do
   its messages 0xf, the transport a shared kind; the slots stay -1, and the budget changes in place, which every
   machine's master reads alike). Without the cart or the building it is freed; a transport event 0xf of the character
   for the same cart makes it wait 5 minutes (going to this building) or frees it. A cart not at the building
   (ai_CartAtBuilding, unless deferred) frees it. With nothing to sell or buy in its slots (at most the cart object's
   slot count, 3) the cargo of the cart object (0x1dd) goes into the building's store (kind 0x2a, else 0x116). Else the
   sell slots for this building sell their goods: what the store has room for at 0.9 of the price (booked to the
   character's money +0x1b8), the rest at 0.8 to nobody; or the buy slots buy up to their amount of what the store (the
   market object of a market building) holds beyond its reserve, at 1.1 of the price (a market) or the building's price
   factor, as far as the money of the character and its master reach ("Meister %s (%s) kauft ..."); a buy that found
   nothing is tried again every half hour up to trade.tries times (before 20:00). Then the cart moves on to the building
   of the first slot left, else home (ev->from): the message 0xf, unless that is this building (5 minutes) or the trade
   is deferred (1 1/2 hours) */
void he_RunTrade(HEEVENT *ev) {
  HEEVENT *t = ev;
  AIBLD *bld;
  int left;
  int n;
  AIOBJ *store;
  AIOBJ *cart;
  AICHAR *chr;
  int price;
  AIOBJ *cargo;
  int slots;
  int flags;
  AIMSG m;
  char buf[0x80];
  HEEVENT *e;
  AIOBJ *g;
  int i;
  int found;
  int moved = 0; /* the port's: whether the cargo went to the store, where the original asked the last move's slot */

  n = 0;
  flags = left = 0;
  cart = 0;
  bld = 0;
  chr = 0;
  if (ev->stage == -2) {
    ev->stage = 0;
    /* the port's: the player the original's machine read is the character's home's (aishared.h) */
    he_SetEventChar(ev, (ev->charId != 0xffff ? ai_HomePlayer(&ai_Chars[ev->charId]) : ai_FirstHomePlayer())->id);
  }
  gm_FindById(0, &cart, 0, t->trade.cart);
  gm_FindById(&bld, 0, 0, t->trade.building);
  gm_FindById(0, 0, &chr, t->trade.trader);
  if (cart == 0)
    goto done;
  if (bld == 0)
    goto done;
  for (e = he_FindEvent(2, 0, HE_TRANSPORT, 2, ev->charId);; e = he_NextEvent()) {
    if (e == 0)
      break;
    if (e->transport.cart == t->trade.cart)
      goto moving;
  }
  if (t->trade.deferred == 0 && ai_CartAtBuilding(bld, cart) == 0) {
    ai_CartAtBuilding(bld, cart);
    he_FreeEvent(ev);
    return;
  }
  cargo = gm_Query(AI_OBJ_LINKS(cart)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
  /* the port's: another object under the cart's id (a desynced game's) has no cargo area, which the original took
     as given and crashed on; never in a synced game */
  if (cargo == 0) {
    netsum_Trace("he: trade event %d: object %d has no cargo, the event is dropped", ev->id, t->trade.cart);
    goto done;
  }
  slots = cargo->slots.first < 3 ? cargo->slots.first : 3;
  found = 0;
  for (i = 0; found == 0 && i < slots; i++) {
    if (t->trade.sell[i] != 0 || t->trade.buy[i] != 0)
      found = 1;
  }
  if (found == 0) {
    if ((store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE)) != 0) {
      for (g = gm_Query(AI_OBJ_LINKS(cargo)->list, 1, 5); g != 0; g = gm_QueryNext(), moved = 1)
        cm_SendExSellObject(store->objId, cargo->objId, g->proto, g->count, ai_TownSlot, 0);
    } else if ((store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN)) != 0) {
      for (g = gm_Query(AI_OBJ_LINKS(cargo)->list, 1, 5); g != 0; g = gm_QueryNext(), moved = 1)
        cm_SendExSellObject(store->objId, cargo->objId, g->proto, g->count, ai_TownSlot, 0);
    }
    if (!moved)
      goto done;
    goto wait;
  }
  found = 0;
  for (i = 0; found == 0 && i < slots; i++) {
    if (t->trade.sell[i] != 0)
      found = 1;
  }
  if (found != 0) {
    for (i = 0; i < slots; i++) {
      if (t->trade.sell[i] != 0 && t->trade.sellBuilding[i] == bld->id) {
        g = gm_Query(AI_OBJ_LINKS(cargo)->list, 1, 0, t->trade.sell[i]);
        if (g != 0) {
          if (ai_BldProtos[bld->type].kind == gt_MARKTPLATZ)
            store = gm_FindMarketObject(t->trade.sell[i]);
          else if ((store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE)) == 0)
            store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
          if (store != 0) {
            int have, put, price;

            have = gm_ListAmount(cargo, g);
            put = gm_FreeCapacity(store, g->proto, have);
            price = (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * 0.9);
            if (have < put)
              put = have;
            cm_SendExSellObject(store->objId, cargo->objId, g->proto, put,
                                ai_TownSlot, price);
            if (chr != 0)
              chr->budget += price * put;
            if ((have -= put) != 0)
              cm_SendExSellObject(-1, cargo->objId, g->proto, have, ai_TownSlot,
                                  (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * 0.8));
          }
        }
        t->trade.sell[i] = 0;
        t->trade.sellBuilding[i] = -1;
      }
    }
  } else {
    if (chr != 0 && ai_BuildingOf(chr->workplace) != 0) {
      left = gm_CharCurrency(&ai_Chars[ai_BuildingOf(chr->workplace)->owner], ai_TownSlot);
      if (left >= chr->budget)
        left = chr->budget;
    }
    for (i = 0; i < slots; i++) {
      if (t->trade.buy[i] != 0 && t->trade.buyBuilding[i] == bld->id) {
        if (ai_BldProtos[bld->type].kind == gt_MARKTPLATZ)
          store = gm_FindMarketObject(t->trade.buy[i]);
        else if ((store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE)) == 0)
          store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
        if (store != 0) {
          g = gm_Query(AI_OBJ_LINKS(store)->list, 1, 0, t->trade.buy[i]);
          if (g == 0)
            continue;
          if (ai_BldProtos[bld->type].kind == gt_MARKTPLATZ)
            price = (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * 1.1);
          else
            price =
                (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * bld->storePriceFactor);
          n = min((unsigned int)t->trade.buyAmount[i],
                  gm_ListAmount(store, g) -
                      ((unsigned)gm_ListStock(store, g->proto) * g->reserve / AI_GOODS_RESERVE_QUARTERS));
          n = min(n, left / price);
          n = n < 0 ? 0 : n;
          if (n != 0)
            cm_SendExSellObject(cargo->objId, store->objId, g->proto, n, ai_TownSlot, price);
          if (chr != 0 && ai_BuildingOf(chr->workplace) != 0)
            sprintf(buf,
                    "Meister %s (%s) kauft f\xfcr %i Credits (hat %i) %i "
                    "Einheiten %s",
                    chr->first, ai_BuildingOf(chr->workplace)->name, price * n, left, n,
                    (&ai_ObjProtos[g->proto])->name);
          left -= price * n;
          if (chr != 0)
            chr->budget -= price * n;
        }
        if (n == 0 && t->trade.tries != 0) {
          flags |= 1;
        } else {
          t->trade.buy[i] = 0;
          t->trade.buyBuilding[i] = -1;
        }
      }
    }
  }
  if (t->trade.tries != 0 && flags != 0) {
    if (ai_Clock.hour < 20) {
      gm_AddTime(&ev->end, 0, 30, 0);
      t->trade.tries--;
    } else {
      gm_AddTime(&ev->end, 0, 5, 0);
      t->trade.tries = 0;
    }
    return;
  }
  t->trade.building = -1;
  for (i = 0; t->trade.building == -1 && i < slots; i++) {
    if (t->trade.sell[i] != 0)
      t->trade.building = t->trade.sellBuilding[i];
  }
  for (i = 0; t->trade.building == -1 && i < slots; i++) {
    if (t->trade.buy[i] != 0)
      t->trade.building = t->trade.buyBuilding[i];
  }
  if (t->trade.building == -1) {
    AIBLD *home;

    gm_FindById(&home, 0, 0, ev->fromId);
    t->trade.building = home->id;
  }
  if (t->trade.deferred != 0) {
    gm_AddTime(&ev->end, 1, 30, 0);
    return;
  }
  memset(&m, 0, sizeof(m));
  m.type = HE_TRANSPORT;
  m.fromId = -1;
  m.flags = 2;
  m.to = ai_Chars[ev->charId].netId;
  m.time = ai_Clock;
  m.cart = cart->objId;
  m.startBld = bld->id;
  m.target = t->trade.building;
  m.postingEvent = ev->id;
  if (m.startBld == m.target) {
    gm_AddTime(&ev->end, 0, 5, 0);
    return;
  }
  cm_SendLongMessage(&m);
  gm_AddTime(&ev->end, 0, 10, 0);
  return;
moving:
  if (e->transport.goal == t->trade.building)
    goto wait;
  goto done;
wait:
  gm_AddTime(&ev->end, 0, 5, 0);
  return;
done:
  he_FreeEvent(ev);
}
/* 0x56b380, the allocation handler of the research event 0xc (he_RunBuildObject): both clocks (end and workClock) start
   at the event's start clock, the end is one minute later, and the order's countdown words (wbc, limit, rounds)
   are cleared. The port's: not wbc, which nothing reads */

void he_AllocBuildObject(HEEVENT *ev) {
  HEEVENT *r = ev;

  ev->end = ev->start;
  ev->workClock = ev->start;
  gm_AddTime(&ev->end, 0, 1, 0);
  r->buildObject.limit = 0;
  r->buildObject.rounds = 0;
}

/* 0x56b3f0, the run handler of the research event 0xc (HEEVENT.buildObject): stage 0, once due, orders the good it
   researches (cm_SendExSellObject: the building as buyer, the good, one piece) and keeps the send slot; stage 1 waits
   for that slot (cm_GetSlotState): an error (2) frees the event, else the objId of the object the order made (the
   reply's AIOBJ.objId) is kept and 0x20 rounds are counted from now; stage 2 looks the object up each minute
   (gm_FindById) and at the end of the countdown hooks its scene object into the building (init_HookObject) and frees
   the event. In the original the countdown never ended: nothing counted the rounds up (0x56b506 compares them,
   unchanged since stage 1 cleared them, with the limit 0x20); here each minute counts one, so the event ends after 0x21
   minutes. The port's: a shared kind, run in the events' region on every machine: the order in place, its answer taken
   in the run that sent it (stage 0 goes on as stage 1 at once) */
void he_RunBuildObject(HEEVENT *e) {
  HEEVENT *r = e;
  AIOBJ *o;

  switch (e->stage) {
  case 0:
    if (gm_CompareTime(&e->end, &ai_Clock) > 0)
      return;
    r->buildObject.slot = cm_SendExSellObject(r->buildObject.building, -1, r->buildObject.good,
                                          1, ai_TownSlot, 0);
    e->stage++;
    /* fall through */
  case 1:
    if (cm_GetSlotState(r->buildObject.slot) == CM_SLOT_PENDING)
      return;
    if (cm_GetSlotState(r->buildObject.slot) == CM_SLOT_REFUSED)
      goto done;
    o = (AIOBJ *)cm_GetSlotValue(r->buildObject.slot);
    r->buildObject.slot = -1;
    r->buildObject.object = o != 0 ? o->objId : -1;
    r->buildObject.limit = 0x20;
    r->buildObject.rounds = 0;
    gm_AddTime(&e->end, 0, 1, 0);
    e->stage++;
    return;
  case 2:
    if (gm_CompareTime(&e->end, &ai_Clock) >= 0)
      return;
    do {
      gm_FindById(0, &o, 0, r->buildObject.object);
      gm_AddTime(&e->end, 0, 1, 0);
      /* fixes the original's bug at 0x56b4e5 .. 0x56b529: nothing counted the rounds, so the research never ended */
      if (++r->buildObject.rounds > r->buildObject.limit) {
        /* the countdown ending makes this reachable: a gone object (or one without a scene object) would crash */
        if (o != 0 && AI_OBJ_VIEW(o)->obj != 0)
          init_HookObject(AI_OBJ_VIEW(o)->obj, o, 1);
        he_FreeEvent(e);
        return;
      }
    } while (gm_CompareTime(&e->end, &ai_Clock) < 0);
    return;
  case -2:
  case -1:
    goto done;
  }
  return;
done:
  he_FreeEvent(e);
}

struct D3OBJECT *
ai_FindNearestObject(float *ref, struct D3OBJECT **list); /* 0x58fe10 (lc.c) */

/* 0x56b570 (its error text names it "he_AllocGebaeudeBauen"), the alloc of an event of the type 0xd (when another one
   of the type is still below the stage 5 the record is freed): both clocks (end / workClock) = the start clock, due now
   + 1, construction.stages / stage = 0; the name of the building type (buildingKind) is looked up (ai_BuildingName into
   buf) and its plots are searched in the scene 0 (ai_FindBauplaetze into tab), each checked against the position pos
   (ai_FindNearestObject); without plots or with a miss the record is freed, else the error text is formatted into buf
   and exSlot = -1 */
void he_AllocConstruction(HEEVENT *e) {
  HEEVENT *b = e;
  char buf[0x80];
  D3OBJECT *tab[0x100];
  HEEVENT *e2;
  int n, i, scene;

  for (e2 = he_FindEvent(1, 0, HE_GEBAEUDE_BAUEN); e2 != 0; e2 = he_NextEvent()) {
    if (e2 != e && e2->stage < 5)
      goto done;
  }
  e->end = e->start;
  e->workClock = e->start;
  gm_AddTime(&e->end, 0, 1, 0);
  b->construction.stages = 0;
  b->construction.stage = 0;
  if (ai_BuildingName(b->construction.buildingKind, buf) == 0)
    goto done;
  scene = d3_CurrentScene;
  memset(tab, 0, sizeof(tab));
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  n = ai_FindBauplaetze(buf, tab);
  if (n == 0) {
    d3if_SelectScene(scene, 1);
    he_FreeEvent(e);
    return;
  }
  for (i = 0; i < n; i++) {
    if (ai_FindNearestObject(b->construction.pos, tab) == 0) {
      he_FreeEvent(e);
      d3if_SelectScene(scene, 1);
      return;
    }
  }
  txt_Format(buf, (intptr_t)"he_AllocGebaeudeBauen: %1N1", e->charId);
  d3if_SelectScene(scene, 1);
  he_View(e)->exSlot = -1;
  return;
done:
  he_FreeEvent(e);
}
/* 0x56b700, the object callback of the building event 0xd (o: its pos +0x4c and rotation +0x84): places the object
   at its position with its rotation lifted by 1.47 (d3t_PlaceObjectV, the kind 0x46) and counts the event's
   placements (construction.placing) down */
void he_PlaceGebaeudeObject(struct D3OBJECT *o, HEEVENT *ev) {
  D3VECTOR t;

  t.x = o->rotation.x + 1.47;
  t.y = o->rotation.y;
  t.z = o->rotation.z;
  d3t_PlaceObjectV(o, &o->pos, &t, 0x46, 0x20);
  ev->construction.placing -= 1;
}
/* 0x56b750, scene callback: appends the object o to the list (0x40 entries, the count at +0x104); true while there is room */

char he_CollectChild(D3OBJECT *o, void *ctx) {
  HECHILDLIST *list = ctx;

  list->items[list->count] = o;
  list->count++;
  return list->count < 0x40;
}

/* 0x56b780, shows the construction stage of the building event ev on its scene object "he_<id>" (in the default
   scene, the current one restored at the end): not started (stage -1) every child (he_CollectChild) becomes a kind 5
   object out of the quad tree and the tree is hidden; below the last stage each child is shown or hidden by the
   numbers its name ends in ("..._n": from stage n on, "..._n1_n2": for the stages n2 .. n1); past the last stage
   the building's own object shows and the construction object is deleted */
void he_ShowConstruction(HEEVENT *ev) {
  HEEVENT *c = ev;
  int i;
  int scene;
  char digits[0x10];
  int nums[8];
  HECHILDLIST list;
  char part[0x80];
  char name[0x100];
  D3OBJECT *obj;
  D3OBJECT *o;
  AIBLD *bld;
  char *p;
  int n;

  scene = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  sprintf(name, "he_%i", ev->id);
  obj = d3_FindObject(0, 0x1c0, 0, name);
  if (c->construction.stage == -1 && obj != 0) {
    list.count = 0;
    list.root = obj;
    d3_ForEachObject(d3_DefaultScene, obj, 0x2c0, he_CollectChild,
                     &list);
    for (i = 0; i < list.count; i++) {
      o = list.items[i];
      if (o->kind != 5 || (o->flags & D3OF_INQUAD)) {
        o->kind = 5;
        if ((list.items[i]->flags & D3OF_INQUAD) && d3_QuadTree != 0)
          d3q_RemoveObject(list.items[i], d3_QuadTree);
        list.items[i]->flags &= ~D3OF_INQUAD;
      }
    }
    d3if_ShowTree(obj, 0);
  } else if (c->construction.stage < c->construction.stages && obj != 0) {
    list.count = 0;
    list.root = obj;
    d3_ForEachObject(d3_DefaultScene, obj, 0x2c0, he_CollectChild,
                     &list);
    for (i = 0; i < list.count; i++) {
      o = list.items[i];
      if (o->kind != 5 || (o->flags & D3OF_INQUAD)) {
        if ((o->flags & D3OF_INQUAD) && d3_QuadTree != 0)
          d3q_RemoveObject(o, d3_QuadTree);
        list.items[i]->kind = 5;
        list.items[i]->flags &= ~D3OF_INQUAD;
      }
      n = 0;
      list.items[i]->mask = 0;
      strcpy(part, list.items[i]->name);
      for (p = strrchr(part, '_'); p != 0 && n < 2; p = strrchr(part, '_')) {
        strncpy(digits, p + 1, 2);
        digits[2] = 0;
        if (isdigit(digits[0]))
          nums[n++] = atoi(digits);
        *p = 0;
      }
      if (n == 1) {
        if (c->construction.stage >= nums[0])
          d3if_ShowTree(list.items[i], 1);
        else
          d3if_ShowTree(list.items[i], 0);
      } else if (n == 2) {
        if (c->construction.stage <= nums[0] && c->construction.stage >= nums[1])
          d3if_ShowTree(list.items[i], 1);
        else
          d3if_ShowTree(list.items[i], 0);
      }
    }
  } else if (c->construction.stage > c->construction.stages) {
    bld = gm_FindBuildingById(c->construction.building);
    if (bld != 0 && AI_BLD_VIEW(bld)->object != 0)
      d3if_ShowTree(AI_BLD_VIEW(bld)->object, 1);
    if (obj != 0) {
      if (d3_QuadTree != 0)
        d3q_RemoveObject(obj, d3_QuadTree);
      d3if_Delete(obj);
    }
  }
  d3if_SelectScene(scene, 1);
}
/* 0x56bac0, the construction stage the scene object "he_<id>" of the building event ev shows: the highest number
   among the "_nn" suffixes of its children's names (he_CollectChild, in the default scene, the current one restored
   at the end); after cutting a suffix the next search starts at the cut, so only the last suffix of each name is read */
int he_ConstructionStage(HEEVENT *ev) {
  int best;
  int scene;
  char digits[0x10];
  int nums[8];
  HECHILDLIST list;
  char part[0x80];
  char name[0x80];
  char *p;
  int i, n;

  best = 0;
  scene = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  sprintf(name, "he_%i", ev->id);
  list.root = d3_FindObject(0, 0x1c0, 0, name);
  list.count = 0;
  d3_ForEachObject(d3_DefaultScene, list.root, 0x2c0,
                   he_CollectChild, &list);
  for (i = 1; i < list.count; i++) {
    n = 0;
    list.items[i]->mask = 0;
    strcpy(part, list.items[i]->name);
    for (p = strrchr(part, '_'); p != 0 && n < 2; p = strrchr(p, '_')) {
      strncpy(digits, p + 1, 2);
      digits[2] = 0;
      if (isdigit(digits[0]))
        nums[n++] = atoi(digits);
      *p = 0;
    }
    if (n != 0 && nums[0] > best)
      best = nums[0];
  }
  d3if_SelectScene(scene, 1);
  return best;
}

/* 0x627e98, the construction models of the building types (he_b.c's he_CreateConstruction): the types of each record, then
   its scaffolding model; the record with type 0 ends the table and names the model for the types not listed */
HEBLDMODEL he_BuildingModels[37] = {
    {{8, 9, 10, 0}, "*bau_BRUNNEN_a.ogr"},
    {{5, 0, 0, 0}, "*bau_BUERGERHAUS_a.ogr"},
    {{17, 0, 0, 0}, "*bau_GEFAENGNIS_a.ogr"},
    {{18, 19, 0, 0}, "*bau_GEFAENGNIS_b.ogr"},
    {{50, 51, 52, 0}, "*bau_HANDWERK_b.ogr"},
    {{33, 34, 35, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{14, 15, 16, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{41, 42, 43, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{26, 27, 28, 0}, "*bau_HANDWERK_d.ogr"},
    {{4, 2, 0, 0}, "*bau_HAUS_a.ogr"},
    {{3, 1, 0, 0}, "*bau_HAUS_a.ogr"},
    {{22, 0, 0, 0}, "*bau_KIRCHE_GROSS_a.ogr"},
    {{20, 0, 0, 0}, "*bau_KIRCHE_KLEIN_a.ogr"},
    {{21, 0, 0, 0}, "*bau_KIRCHE_MITTEL_a.ogr"},
    {{44, 0, 0, 0}, "*bau_STADTWACHE_a.ogr"},
    {{45, 0, 0, 0}, "*bau_STADTWACHE_b.ogr"},
    {{46, 0, 0, 0}, "*bau_STADTWACHE_b.ogr"},
    {{11, 12, 13, 0}, "*bau_STADTWACHE_b.ogr"},
    {{23, 24, 25, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{47, 48, 49, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{53, 54, 55, 0}, "*bau_WIRTSHAUS_a.ogr"},
    {{6, 7, 0, 0}, "*bau_WOHNSITZ_GROSS_a.ogr"},
    {{57, 58, 56, 0}, "*bau_ZUNFTHAUS_a.ogr"},
    {{60, 61, 59, 0}, "*bau_ZUNFTHAUS_a.ogr"},
    {{63, 64, 62, 0}, "*bau_ZUNFTHAUS_a.ogr"},
    {{66, 67, 65, 0}, "*bau_ZUNFTHAUS_a.ogr"},
    {{75, 0, 0, 0}, "*bau_DOMIZIL_LANDSITZ.ogr"},
    {{76, 0, 0, 0}, "*bau_DOMIZIL_BURG.ogr"},
    {{77, 0, 0, 0}, "*bau_DOMIZIL_SCHLOSS.ogr"},
    {{84, 85, 86, 0}, "*bau_BRUNNEN_a.ogr"},
    {{81, 0, 0, 0}, "*bau_HANDWERK_SCHNEIDER_a.ogr"},
    {{82, 83, 0, 0}, "*bau_HANDWERK_SCHNEIDER_b.ogr"},
    {{79, 78, 80, 0}, "*bau_ZIGEUNER_ZIGEUNER_a.ogr"},
    {{72, 0, 0, 0}, "*bau_FRIEDHOF_TOTENFELD.ogr"},
    {{73, 0, 0, 0}, "*bau_FRIEDHOF_GOTTESACKER.ogr"},
    {{74, 0, 0, 0}, "*bau_FRIEDHOF_FRIEDHOF.ogr"},
    {{0, 0, 0, 0}, "*bau_HAUS_a.ogr"}};

/* 0x56bc50, creates the two scene objects of the building event ev in the default scene (the current one restored
   at the end): the construction model of the building type *type (he_BuildingModels; a type not listed gets the
   model of the closing record), named "he_<id>", and the building's own group model, hidden, dropped on the ground
   (not below pos) and hooked to the building (init_HookObject); both are placed at pos and rot, the construction
   shows its first stage (he_ShowConstruction, not started); returns the building's object, 0 when a load failed */
D3OBJECT *he_CreateConstruction(D3VECTOR *rot, D3VECTOR *pos,
                                unsigned char *type, char *model, HEEVENT *ev) {
  int scene;
  char name[0x100];
  D3OBJECT *obj;
  int n, k, found;

  n = 0;
  found = 0;
  if (he_BuildingModels[0].types[0] != 0) {
    for (; he_BuildingModels[n].types[0] != 0; n++) {
      if (found)
        break;
      for (k = 0; k < 4; k++) {
        if (*type == he_BuildingModels[n].types[k]) {
          strcpy(name, he_BuildingModels[n].model);
          found = 1;
          break;
        }
      }
    }
  }
  if (!found)
    strcpy(name, he_BuildingModels[n].model);
  scene = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  obj = d3_LoadGroup(name, 0, 0);
  if (obj == 0) {
    d3if_SelectScene(scene, 1);
    return 0;
  }
  d3_SetObjectPos(obj, pos);
  d3_SetObjectRot(obj, rot);
  obj->flagBits.shadowCaster = 0;
  obj->flagBits.sceneSaved = 1;
  sprintf(obj->name, "he_%i", ev->id);
  obj = d3_LoadGroup(model, 0, 0);
  if (obj == 0) {
    d3if_SelectScene(scene, 1);
    return 0;
  }
  d3_SetObjectPos(obj, pos);
  d3_SetObjectRot(obj, rot);
  init_StripTorches(obj);
  d3t_DropObject(obj, 1, 0);
  if (obj->pos.y < pos->y) {
    d3_DrawCapture(obj); /* the port's: before the direct write */
    obj->pos.x = pos->x;
    obj->pos.y = pos->y;
    obj->pos.z = pos->z;
  }
  d3if_ShowTree(obj, 0);
  d3_RelightObjects(obj);
  ev->construction.stage = -1;
  ev->construction.script = -1;
  he_ShowConstruction(ev);
  init_HookObject(obj, type, 2);
  d3if_SelectScene(scene, 1);
  return obj;
}

/* the construction event's run handler stores gm_AddToTreasury's result (the send slot of its goods message) as
   the payment's slot (0x56bf1a .. 0x56bf22) */

/* 0x56be30, the run handler of the building construction event 0xd, by its stage: 0 pays the price when due (the
   player's own money to the treasury, else moved from the payer), 1 waits for the payment, 2 sends the building
   message 10, 3 takes the new building from its answer, 4 creates the construction objects (he_CreateConstruction)
   and sets the work minutes per stage, 5 sends the "vg_" objects of the site to the building nearest to it
   (SpecialEvents\\Hausbau.esc), 6 deletes them once placed, 7 counts the work minutes into stages (the workers'
   script SpecialEvents\\Hausbau_2.esc from stage 2 on) and at the last one shows the building, builds its road,
   sends the news and moves the owner in; -1 / -2 tear the construction down; every stage but the waiting ones goes
   on through the cm slot cm_SendExSetHE gives.
   The port's: a shared kind, run in the events' region on every machine: its sends and posts in place, so the
   payment's and the building's answers are read in the run that sent them (stage 0 goes on at 2, stage 2 at 4); its
   news notices, the town's height map built anew in place (cm_RebuildTownGround), where the system message has no
   place */
void he_RunConstruction(HEEVENT *e) {
  HEEVENT *c = e;
  AIBLD *bld;
  float best;
  float dist;
  int scene;
  int minutes;
  D3VECTOR rot, pos;
  AIBUILDSITE site;
  AIVGLIST list;
  struct {
    char name[0x80]; /* the construction object's name "he_<id>" */
  } u;
  char text[0x200];
  AIBLD *nearest;
  D3OBJECT *door;
  D3OBJECT *o;
  D3OBJECT *house;
  EVTSCRIPT *sc;
  AICHAR *ch;
  AIBLD *home;
  AIPLAYERREC *fin;
  const AIBLDPROTO *bt;
  int i, size, season, slot;

  scene = d3_CurrentScene;
  bld = 0;
  switch (e->stage) {
  case 0:
    if (gm_CompareTime(&e->end, &ai_Clock) > 0)
      break;
    if (c->construction.payer != (int)ai_TownChar->netId) {
      ch = gm_FindChar(c->construction.payer);
      if (ch == 0) {
        cm_SendExSetHE(-1, e);
        break;
      }
      slot = cm_SendMoveGoods(-1, c->construction.payer, ai_TownSlot, c->construction.carry);
      fin = gm_PlayerRecord(ch);
      if (fin != 0)
        fin->buildPaid += c->construction.carry;
    } else {
      slot = gm_AddToTreasury(c->construction.carry);
    }
    cm_SendExSetHE(cm_GetSlotState(slot) == CM_SLOT_REFUSED ? -1 : 2, e);
    break;
  case 2:
    bld = (AIBLD *)cm_GetSlotValue(
        cm_SendCreateBuilding((unsigned char)c->construction.buildingKind, c->construction.payer, 1));
    if (bld == 0) {
      cm_SendExSetHE(-1, e);
      return;
    }
    c->construction.building = bld->id;
    e->fromId = bld->id;
    cm_SendExSetHE(4, e);
    return;
  case 4:
    gm_FindById(&bld, 0, 0, c->construction.building);
    if (bld == 0) {
      e->stage = -1;
      return;
    }
    memcpy(&rot, c->construction.rot, sizeof(rot));
    memcpy(&pos, c->construction.pos, sizeof(pos));
    if (he_CreateConstruction(&rot, &pos, &bld->type, c->construction.model, e) == 0) {
      cm_SendExSetHE(-1, e);
      d3if_SelectScene(scene, 1);
      return;
    }
    init_HookObject(AI_BLD_VIEW(bld)->object, bld, 2);
    bt = &ai_BldProtos[bld->type];
    if (gm_AllowAll != 0) {
      c->construction.stages = he_ConstructionStage(e);
      c->construction.stageMinutes = 10;
    } else {
      c->construction.stages = he_ConstructionStage(e);
      c->construction.stageMinutes = (unsigned)(bt->buildDays * 0x3fc) / c->construction.stages;
    }
    c->construction.stage = 0;
    gm_AddTime(&e->end, 0, 1, 0);
    e->stage++;
    return;
  case 5: {
    D3VECTOR v;

    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    gm_FindById(&bld, 0, 0, c->construction.building);
    if (bld == 0 || lc_GetGebaeudeBauplatz(&site, bld) == 0) {
      cm_SendExSetHE(-1, e);
      d3if_SelectScene(scene, 1);
      return;
    }
    nearest = 0;
    best = 1e35f;
    for (i = 0; i < 0x100; i++) {
      if (&ai_Buildings[i] != bld && ai_Buildings[i].type != 0 &&
          AI_BLD_VIEW(&ai_Buildings[i])->object != 0) {
        house = AI_BLD_VIEW(&ai_Buildings[i])->object;
        d3_PointToWorld(house, &house->pos, &v);
        v.x -= site.pos.x;
        v.y -= site.pos.y;
        v.z -= site.pos.z;
        dist = sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
        if (dist < best &&
            d3_FindObject(AI_BLD_VIEW(&ai_Buildings[i])->object, 0x100, 0, "dummy_TUER") != 0) {
          nearest = &ai_Buildings[i];
          best = dist;
        }
      }
    }
    if (nearest == 0) {
      cm_SendExSetHE(-1, e);
      d3if_SelectScene(scene, 1);
      return;
    }
    memset(&list, 0, sizeof(list));
    d3_ForEachObject(d3_DefaultScene, site.object, 0x2c0, ai_VgFilter, &list);
    c->construction.placing = 0;
    for (i = 0; i < list.count; i++) {
      o = list.objs[i];
      door = d3_FindObject(AI_BLD_VIEW(nearest)->object, 0x100, 0, "dummy_TUER");
      if (o != 0 && o->type != 1 && door != 0) {
        sc = evt_Load("SpecialEvents\\Hausbau.esc");
        if (sc != 0) {
          evt_RunScriptArgs(sc, 4, door, o, he_PlaceGebaeudeObject, e);
          sc->group = 0;
          sc->ownScene = 1;
          evt_Share(sc);
          evt_Step(sc);
        }
        c->construction.placing++;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    e->stage++;
    d3if_SelectScene(scene, 1);
    return;
  }
  case 6:
    gm_AddTime(&e->end, 0, 0x14, 0);
    if (c->construction.placing != 0)
      break;
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    gm_FindById(&bld, 0, 0, c->construction.building);
    if (lc_GetGebaeudeBauplatz(&site, bld) == 0) {
      cm_SendExSetHE(-1, e);
      d3if_SelectScene(scene, 1);
      return;
    }
    memset(&list, 0, sizeof(list));
    d3_ForEachObject(d3_DefaultScene, site.object, 0x2c0, ai_VgFilter, &list);
    for (i = 0; i < list.count; i++) {
      if (d3_QuadTree != 0)
        d3q_RemoveObject(list.objs[i], d3_QuadTree);
      d3if_Delete(list.objs[i]);
    }
    e->workClock = ai_Clock;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    e->stage++;
    c->construction.carry = 0;
    d3if_SelectScene(scene, 1);
    return;
  case 7:
    minutes =
        gm_FixedWorkMinutesBetween(&e->workClock, &ai_Clock) + c->construction.carry;
    if (minutes < c->construction.stageMinutes) {
      gm_AddTime(&e->end, 0, 0x1e, 0);
      return;
    }
    e->workClock = e->end;
    if (bld == 0)
      gm_FindById(&bld, 0, 0, c->construction.building);
    if (c->construction.script == -1 && c->construction.stage >= 2) {
      D3VECTOR at;
      D3VECTOR v;

      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      door = 0;
      sprintf(u.name, "he_%i", e->id);
      o = d3_FindObject(0, 0x1c0, 0, u.name);
      d3_PointToWorld(o, &o->pos, &at);
      best = 1e35f;
      for (i = 0; i < 0x100; i++) {
        if (&ai_Buildings[i] != bld && ai_Buildings[i].type != 0 &&
            AI_BLD_VIEW(&ai_Buildings[i])->object != 0) {
          house = AI_BLD_VIEW(&ai_Buildings[i])->object;
          d3_PointToWorld(house, &house->pos, &v);
          v.x -= at.x;
          v.y -= at.y;
          v.z -= at.z;
          dist = sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
          if (dist < best && (house = d3_FindObject(AI_BLD_VIEW(&ai_Buildings[i])->object, 0x100, 0,
                                                    "dummy_TUER")) != 0) {
            best = dist;
            door = house;
          }
        }
      }
      if (door != 0 && o != 0) {
        sc = evt_Load("SpecialEvents\\Hausbau_2.esc");
        if (sc != 0) {
          evt_RunScriptArgs(sc, 3, o, door, 2);
          sc->ownScene = 1;
          sc->group = 0;
          evt_Share(sc);
          c->construction.script = sc->id;
          evt_Step(sc);
        }
      }
      d3if_SelectScene(scene, 1);
    }
    c->construction.stage += minutes / c->construction.stageMinutes;
    c->construction.carry = minutes % c->construction.stageMinutes;
    gm_AddTime(&e->end, 0, c->construction.stageMinutes, 0);
    /* the port's: whatever this machine shows. The original showed the stage, and its active copy asked for the
       height map's rebuild, only where the town was on screen (d3_CurrentScene 0); the rebuild (cm.c
       CMSYS_REBUILD_HMAP, d3sm_Build) stamps the site's objects shown into the town's height map, by which the
       walks put the bodies on the ground, so a machine that had not shown the stage set them at another height */
    if (c->construction.stage <= c->construction.stages)
      he_ShowConstruction(e);
    if (c->construction.stage == 2)
      cm_RebuildTownGround();
    if (c->construction.stage > c->construction.stages) {
      D3VECTOR4 center;
      float radius;

      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      if (c->construction.script != -1) {
        sc = evt_FindById(c->construction.script);
        if (sc != 0)
          evt_Stop(sc);
        c->construction.script = -1;
      }
      if (scene != 0) {
        d3t_InflateObjectTree(AI_BLD_VIEW(bld)->object);
        AI_BLD_VIEW(bld)->object->flags |= D3OF_INQUAD;
      }
      he_ShowConstruction(e);
      if (AI_BLD_VIEW(bld)->object != 0) {
        season = gm_ClockSeason(&ai_Clock);
        if (season == 1)
          init_TextureSet = 1;
        else if (season == 0)
          init_TextureSet = 0;
        else if (season == 2)
          init_TextureSet = 2;
        else if (season == 3)
          init_TextureSet = 3;
        init_TextureSetHook(AI_BLD_VIEW(bld)->object);
      }
      if (d3_QuadTree != 0)
        d3q_Rebuild(AI_BLD_VIEW(bld)->object, d3_QuadTree);
      if (AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->type == 1)
        d3if_ShowTree(AI_BLD_VIEW(bld)->object, 1);
      if (ai_Chars[bld->owner].kind == AICHAR_PLAYER || ai_Chars[bld->owner].kind == AICHAR_COMPUTER ||
          ai_Chars[bld->owner].kind == AICHAR_NETPLAYER)
        sv_CreateBanners(bld);
      ai_CheckBuildSites();
      if (AI_BLD_VIEW(bld)->object->material != 0 &&
          d3t_GetBoundingSphere(AI_BLD_VIEW(bld)->object, d3_pCamera, &center.v, &radius) !=
              0) {
        size = (int)(radius * 1.8);
        sc = evt_Load("Effekte/geb_bauen.esc");
        if (sc != 0) {
          evt_RunScriptArgs(sc, 6, (int)center.x, (int)center.y, (int)center.z,
                            (int)radius, size, AI_BLD_VIEW(bld)->object);
          sc->group = 0;
        }
      }
      rd_BuildRoad(AI_BLD_VIEW(bld)->object, bld->type);
      cm_SendSetField(bld->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_UNBUILT);
      if (bld->type >= 4 && bld->type <= 7) {
        AITIME now;

        now = ai_Clock;
        cm_BeginFieldBlock(bld, bld->id);
        cm_AddFieldDelta(1, 0xe, AI_FIELD(AIBLD, created), &now);
        cm_SendFieldDeltas();
      }
      if (AICHAR_IS_HUMAN(ai_Chars[bld->owner].kind)) {
        if (bld->type >= 4 && bld->type <= 7) {
          txt_Format(text, TXT_NEV_WOHNSITZ_FERTIG, bld);
          he_NoticeQuickjump(ai_Chars[bld->owner].netId, e->fromId, text, 1, 0x5f6, bld->id, -1, 0,
                             "_NACHRICHTEN_HS_49");
        } else {
          txt_Format(text, TXT_NEV_SPIELER_UPGRADE_NEUBAU, bld);
          he_NoticeQuickjump(ai_Chars[bld->owner].netId, e->fromId, text, 0, 0x5f6, bld->id, -1, 0,
                             "_NACHRICHTEN_HS_49");
        }
        if (ai_Chars[bld->owner].kind == AICHAR_PLAYER)
          sb_PlaySample(snd_SystemBank, "NeuesGebaeude_s", 1, 0x3f, 0x7f, 0, 0);
      }
      if (AICHAR_IS_HUMAN(ai_Chars[bld->owner].kind) || ai_Chars[bld->owner].kind == AICHAR_COMPUTER) {
        for (ch = ai_Chars; ch < ai_Chars + 0x300; ch++) {
          if (AICHAR_IS_HUMAN(ch->kind) &&
              ch->netId != ai_Chars[bld->owner].netId) {
            txt_Format(text, TXT_NEV_GEGNER_UPGRADE_NEUBAU, bld->owner,
                       bld->type * 14 + TXT_GEB_KEIN_GEBAEUDE_NAME);
            he_NoticeQuickjump(ch->netId, -1, text, 0, 0x607, bld->id, -1, 0, "_NACHRICHTEN_HS_50");
          }
        }
      }
      cm_RebuildTownGround();
      /* the port's: the owner moves in by the building window's boss message (cm_SendBoss), in place; the original
         set residence and called gm_MoveIntoHome on every machine when its own copy of the event ended. A lodging (only
         gb_ARBEITERUNTERKUNFT .. _GROSS have room in ord_KindTable) is gm_MoveIntoHome's case: cm_ExSetHome checks
         its room */
      if (bld->type >= gb_HAUS && bld->type <= gb_PALAZZO) {
        home = ai_BuildingOf(ai_Chars[bld->owner].residence);
        if (home == 0 || home->type <= bld->type)
          cm_SendBoss(ai_Chars[bld->owner].netId, bld->id);
      } else if (ai_BldProtos[bld->type].kind == gt_PERSONALWOHNUNG)
        cm_SendBoss(ai_Chars[bld->owner].netId, bld->id);
      d3if_SelectScene(scene, 1);
      he_Text(e)->text = 0;
      he_FreeEvent(e);
      return;
    }
    break;
  case -2:
  case -1:
    gm_FindById(&bld, 0, 0, c->construction.building);
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    if (c->construction.script != -1) {
      sc = evt_FindById(c->construction.script);
      if (sc != 0)
        evt_Stop(sc);
      c->construction.script = -1;
    }
    c->construction.stage = c->construction.stages + 1;
    he_ShowConstruction(e);
    if (bld != 0) {
      cm_SendBuildingDestroyed(bld->id);
      cm_RebuildTownGround();
    }
    d3if_SelectScene(scene, 1);
    he_FreeEvent(e);
    break;
  }
}
/* 0x56cdd0, the allocation handler of the mission check event 0x4c (he_RunMissionCheck): both clocks (end and
   workClock) start at the event's start clock, the end is 10 minutes later and the stage is 0. The original also
   cleared the slot of its system message to -1, which nothing read */

void he_AllocMissionCheck(HEEVENT *ev) {
  ev->end = ev->start;
  ev->workClock = ev->start;
  ev->stage = 0;
  gm_AddTime(&ev->end, 0, 0xa, 0);
}

/* 0x56ce40, the run handler of the mission check event 0x4c (alloc he_AllocMissionCheck): without a mission mode
   (ai_MissionMode negative) it frees the event; it finds the running mission (ai_Missions) of its character, none:
   due in 30 minutes; by its stage (-2 / -1 free) 0 checks the mission before 22 h (ai_IsMissionFulfilled: fulfilled,
   stage 1), 1 tells its owner with the system message 8 (before 22 h, outside a network mission: stage 2), 2 waits
   for that message's slot (1: stage 0, due in a day; else back to stage 1).
   The port's: a shared kind, one per human (he.c he_MakeHumanEvents), run in the events' region on every machine,
   where a system message has no place: stage 1 makes its owner the mission partner in place, as the message's
   arrival did (cm.c CMSYS_MISSION_PARTNER: taken while there is none and the owner lives, else refused), and goes on
   as the answer; stage 2 is an older save's record that sent the message */
void he_RunMissionCheck(HEEVENT *e) {
  int i;
  int owner;

  if (ai_MissionMode <= -1) {
    he_FreeEvent(e);
    return;
  }
  for (i = 0; i < 0x80; i++) {
    if (ai_Missions[i].type != 0 &&
        ai_Missions[i].owner == (int)ai_Chars[e->charId].netId)
      break;
  }
  if (i >= 0x80) {
    gm_AddTime(&e->end, 0, 0x1e, 0);
    return;
  }
  switch (e->stage) {
  case 0:
    if (ai_Missions[i].fulfilled == 0 && ai_Clock.hour < 0x16) {
      if (ai_IsMissionFulfilled(&ai_Missions[i]) != 0) {
        ai_Missions[i].fulfilled = 1;
        gm_AddTime(&e->end, 0, 1, 0);
        e->stage = 1;
        return;
      }
    }
    gm_AddTime(&e->end, 0, 0xa, 0);
    break;
  case 1:
    gm_AddTime(&e->end, 0, 1, 0);
    owner = ai_Missions[i].owner;
    if (ai_Missions[i].fulfilled == 1 && ai_Clock.hour < 0x16 &&
        ai_MissionPartner == -1) {
      if (gm_FindChar(owner) != 0) {
        ai_MissionPartner = owner;
        e->stage = 0;
        gm_AddTime(&e->end, 0x18, 0, 0);
        return;
      }
      e->stage = 1;
      gm_AddTime(&e->end, 0, 0x1e, 0);
      return;
    }
    gm_AddTime(&e->end, 1, 0, 0);
    e->stage = 1;
    break;
  case 2:
    gm_AddTime(&e->end, 0, 1, 0);
    if (ai_MissionPartner == ai_Missions[i].owner) {
      e->stage = 0;
      gm_AddTime(&e->end, 0x18, 0, 0);
      return;
    }
    e->stage = 1;
    gm_AddTime(&e->end, 0, 0x1e, 0);
    break;
  case -2:
  case -1:
    he_FreeEvent(e);
    break;
  }
}
/* tl:0x55b650, frees the event record it is handed (he_FreeEvent): the alloc / run handler of the event types the
   game drops at once (5, 0x2d, 0x30, 0x4d, 0x7b) and the run handler of 0x29 / 0x9a */
void he_FreeEventNow(HEEVENT *r) { he_FreeEvent(r); }
/* 0x56d050, registers the event types of the construction / production group (called by 0x53d4b0): the alloc / run pairs of 3, 4, 5, 8, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0x4c, 0x4d and the type texts of 3, 4, 8, 9; 0 = ok, 1 = a registration failed */

int he_RegisterEventTypes03(void) {
  if (he_SetEventHandlers(HE_ABBAU, he_AllocExtraction, he_RunExtraction) != 0)
    return 1;
  sv_RegisterActivity(3, "Abbau", 1, 0x501, AI_FIELD(HEEVENT, extraction.good));
  if (he_SetEventHandlers(HE_PRODUKTION, he_AllocProduktion, he_RunProduktion) != 0)
    return 1;
  sv_RegisterActivity(4, "Produktion", 1, 0x4ff, AI_FIELD(HEEVENT, production.good));
  if (he_SetEventHandlers(HE_PRODUKTION_FERTIG_MSG, he_FreeEventNow, he_NoHandlerB) != 0)
    return 1;
  if (he_SetEventHandlers(HE_VORKOMMEN_SUCHEN, he_AllocDepositSearch, he_RunDepositSearch) != 0)
    return 1;
  sv_RegisterActivity(8, "Suchen", 1, 0x500, AI_FIELD(HEEVENT, depositSearch.good));
  if (he_SetEventHandlers(HE_NEUE_VORKOMMEN_SUCHEN, he_AllocNewDepositSearch, he_RunNewDepositSearch) != 0)
    return 1;
  sv_RegisterActivity(9, "Suchen", 1, 0x500, -1);
  if (he_SetEventHandlers(HE_NEUE_VORKOMMEN_SUCHEN_MSG, he_NoHandlerB, he_RunNewOccurrenceMsg) != 0)
    return 1;
  if (he_SetEventHandlers(HE_AI_WATCH_TRANSPORT, he_AllocTrade, he_RunTrade) != 0)
    return 1;
  if (he_SetEventHandlers(HE_OBJEKT_BAUEN, he_AllocBuildObject, he_RunBuildObject) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GEBAEUDE_BAUEN, he_AllocConstruction, he_RunConstruction) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MAUER_BAUEN, he_NoHandlerB, he_NoHandlerB) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MISSION_SUPERVISOR, he_AllocMissionCheck, he_RunMissionCheck) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MISSION_DONE_MSG, he_FreeEventNow, he_NoHandlerB) != 0)
    return 1;
  return 0;
}

/* unit split: the declarations that moved to he_grave (copies: drop what he_b does not use) */
void he_PlunderTakePrice(int *a, AICHAR *c);      /* 0x570bf0 */
void he_PlunderFailNews(int *a, AICHAR *c);       /* 0x570c70 */
void he_AnswerGraveLease(struct HEEVENT *ev); /* 0x5728d0 */
void he_ExamCancelled(struct HEEVENT *ev);    /* 0x5729c0 */
/* unit split: the functions of he_grave the rest of he_b uses */
void he_PlunderTakePrice(int *a, AICHAR *c);
void he_PlunderFailNews(int *a, AICHAR *c);
void he_AnswerGraveLease(HEEVENT *e);
void he_ExamCancelled(HEEVENT *e);

/* unit split: the declarations that moved to he_gypsy (copies: drop what he_b does not use) */
void he_GypsyApproach(struct AICHAR *pl, struct AICHAR *per,
                      int a);        /* 0x5736d0 */
void he_GypsyFee(AICHAR *pl, int a); /* 0x573e30 */
void he_GypsyDisease(AICHAR *pl, AICHAR *per);     /* 0x573760 */
void he_GypsyRumour(AICHAR *pl, AICHAR *per);      /* 0x573820 */
void he_GypsyWorkerQuits(AICHAR *pl, AICHAR *per); /* 0x573970 */
void he_GypsySwapSkills(AICHAR *pl, AICHAR *per);  /* 0x573ae0 */
void he_GypsyCurse(AICHAR *pl, AICHAR *per);       /* 0x573c20 */
void he_GypsySlowdown(AICHAR *pl, AICHAR *per);    /* 0x573d30 */
void he_CircusShowIncome(struct HEEVENT *ev, int n); /* 0x575030 */
unsigned short
ai_RandomDomizilGoodNotIn(int param_1, unsigned short *param_2); /* 0x5a9e90 */
void he_GiveDomizilGood(AICHAR *per); /* 0x575430 */
void he_EventGoodAp(AICHAR *per);  /* 0x575540 */
void he_EventGoodRefund(AICHAR *per); /* 0x575570 */
/* unit split: the functions of he_gypsy the rest of he_b uses */
void he_GypsyApproach(AICHAR *pl, AICHAR *per, int a);
void he_GypsyDisease(AICHAR *pl, AICHAR *per);
void he_GypsyRumour(AICHAR *pl, AICHAR *per);
void he_GypsyWorkerQuits(AICHAR *pl, AICHAR *per);
void he_GypsySwapSkills(AICHAR *pl, AICHAR *per);
void he_GypsyCurse(AICHAR *pl, AICHAR *per);
void he_GypsySlowdown(AICHAR *pl, AICHAR *per);
void he_GypsyFee(AICHAR *pl, int a);
void he_CircusShowIncome(HEEVENT *e, int n);
void he_GiveDomizilGood(AICHAR *per);
void he_EventGoodAp(AICHAR *per);
void he_EventGoodRefund(AICHAR *per);

/* unlinked: the empty alloc / run handler of the event types without one; LINK folds it (/OPT:ICF) into
   d3io_NoopCallback, 0x44ee40, where the original's registrations (he_SetEventHandlers) point */
void he_NoHandlerB(HEEVENT *ev) {
  (void)ev;
}
