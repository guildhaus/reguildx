/* he_person.c -- Person events: regulars' table, church service, trials, threats, feasts, pamphlets, courtship,
   patrols, raids, blackmail and duels. */
struct AHMRECIPE;
struct D3SM;
struct SBBANK;
struct SBSAMPLE;
union AHMGRID;
struct D3SM;
#include "d2_types.h"
#include "f3snd_types.h" /* G16TRACKHANDLES (snd_TrackHandles) */
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "he.h"
#include "he_person.h"
void he_NoHandler(
    struct HEEVENT *
        ev); /* unlinked, defined at the end of the unit: the empty handler of the event types without one */
#include "hmt_types.h"
#include "d3.h"
#include "d3_quad.h"
#include "d3.h"
#include "d3_light.h"
#include "txt.h"
#include "di_input.h"
#include "evt.h"
#include "tb.h"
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
  0x1a7f4c3a0LL /* the building kinds of a walk (bit k: ai_BldProtos kind k; he_StepWalk tests the same mask) */

int he_RegisterEventTypes22(void);

#include "ls.h"
#include "f3init.h"
#include "he_errand.h" /* the crime masters' crews on every machine */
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
#include "pcmd.h" /* sim_PatrolStepHere */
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
#include "mission.h"
#include "rmsg.h"
#include "aishared.h" /* the port's: a human who left the game */
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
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

/* unit split: the declarations of he before the moved functions */
#include <stdarg.h>
#include <math.h>
void he_AllocDueIsStart(HEEVENT *ev);
struct D3OBJECT;
int sprintf(char *buf, const char *fmt, ...);

/* unit split: the definitions of he the functions of he_person use */
void he_RunDueNow(HEEVENT *ev);

/* 0x541a80, the alloc handler of the inn meeting event 0x2a (when opts bit 4 is clear): due now + 1, the meeting
   clock (+0xb0) now + 0x18 units with its minutes cleared and a random hour 0x13 .. 0x16, state 1, posts it and
   keeps the cm slot (+0x84).
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's passive copies
   left it out: its draw from the events' stream, its post in place */

void he_AllocStammtisch(HEEVENT *e) {
  HEEVENT *m = e;
  short s;

  e->end = ai_Clock;
  gm_AddTime(&e->end, 1, 0, 0);
  m->innMeeting.meeting = ai_Clock;
  gm_AddTime(&m->innMeeting.meeting, 0x18, 0, 0);
  m->innMeeting.meeting.min = 0;
  s = util_Random(4);
  m->innMeeting.meeting.hour = s + 0x13;
  m->innMeeting.state = 1;
  cm_SendExSetHE(0, e);
}

void ai_ShowTributeDelayedNews(struct AICHAR *param_1);
void ai_ShowTributeCollectNews(struct AICHAR *param_1);

/* 0x541b40, the inn meeting ("Stammtisch", see 0x53f430) hears of a table request (cm_ExTableRequest) or of its
   own run (he_RunStammtisch): `cmd` is a four letter code, inn the inn building, table its table object (kind 0x12d,
   the four seats), figId the character who joins / leaves. It tells the seated players and the inn's owner (boss)
   the news 0x1893 .. 0x189d: 'join' (with a full table now), 'leav' (the last one gone; a table that was full tells
   every other player too), 'cler' (cleared), 'new ' (a new meeting, to every player but the owner), and 'exec'
   (the meeting is held: every member pays the owner the price of the goods 0x179 + 0x17a, and all the members and
   the owner rise in each other's relations). The port's: 'join', 'leav' and 'cler' come from the table request's
   handler, which every machine runs (cm.c cm_ExTableRequest), 'new ' and 'exec' from the meeting's run in the events'
   region on every machine (he_RunStammtisch), so their news are notices (he_NoticeQuickjump) and the payments and
   relations of 'exec' apply in place */
void he_StammtischCommand(unsigned cmd, AIBLD *inn, AIOBJ *table, int figId) {
  AICHAR *boss;
  int n;
  int total;
  AICHAR *mem[4];
  char big[0x400];
  AICHAR *fig, *pm, *c;
  int *seat;
  int i, j, k, amt;

  n = 0;
  boss = &ai_Chars[inn->owner];
  seat = table->seats;
  for (i = 4; i != 0; i--, seat++) {
    pm = gm_FindChar(*seat);
    if (pm != 0)
      mem[n++] = pm;
  }
  switch (cmd) {
  case 'exec':
    amt = (int)(gm_GoodsPrice(ob_DUENNBIER, ai_TownSlot) +
                gm_GoodsPrice(ob_KOERNERMAHZEIT, ai_TownSlot));
    total = 0;
    txt_Format(big, TXT_MN_STAMMTISCH_MB_MBER_EXEC, inn, amt);
    for (j = 0; j < n; j++) {
      pm = mem[j];
      cm_SendMoveGoodsUnchecked(boss->netId, pm->netId, ai_TownSlot, amt);
      total += amt;
      if (AICHAR_IS_HUMAN(pm->kind))
        he_NoticeQuickjump(pm->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
      cm_SendRelations(boss->netId, pm->netId, 3, 1);
      cm_SendRelations(pm->netId, boss->netId, 3, 1);
    }
    if (AICHAR_IS_HUMAN(boss->kind)) {
      txt_Format(big, TXT_MN_STAMMTISCH_MB_WIRT_EXEC, inn, total);
      he_NoticeQuickjump(boss->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    for (i = 0; i < n; i++) {
      for (j = 0; j < n; j++) {
        if (i != j) {
          cm_SendRelations(mem[i]->netId, mem[j]->netId, 3, 1);
          cm_SendRelations(mem[j]->netId, mem[i]->netId, 3, 1);
        }
      }
    }
    break;
  case 'cler':
    txt_Format(big, TXT_MN_STAMMTISCH_MB_MBER_DEL, inn);
    for (j = 0; j < n; j++) {
      if (mem[j]->kind == 6 || mem[j]->kind == 7)
        he_NoticeQuickjump(mem[j]->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    break;
  case 'join':
    fig = gm_FindChar(figId);
    if (fig == 0)
      break;
    txt_Format(big, TXT_MN_STAMMTISCH_MB_MBER_ADD, inn, fig->id);
    for (j = 0; j < n; j++) {
      if (mem[j]->kind == 6 || mem[j]->kind == 7)
        he_NoticeQuickjump(mem[j]->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    if (AICHAR_IS_HUMAN(boss->kind)) {
      if (++n == 4) {
        char s1[0x100];
        char s2[0x100];

        txt_Format(s1, TXT_MN_STAMMTISCH_MB_WIRT_ADD, inn, fig->id);
        txt_Format(s2, TXT_MN_STAMMTISCH_MB_WIRT_MAX);
        txt_Format(big, (intptr_t)"%s%s", s1, s2);
      } else {
        txt_Format(big, TXT_MN_STAMMTISCH_MB_WIRT_ADD, inn, fig->id);
      }
      he_NoticeQuickjump(boss->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    break;
  case 'leav':
    fig = gm_FindChar(figId);
    if (fig == 0)
      break;
    txt_Format(big, TXT_MN_STAMMTISCH_MB_MBER_SUB, inn, fig->id);
    for (j = 0; j < n; j++) {
      if ((mem[j]->kind == 6 || mem[j]->kind == 7) &&
          mem[j]->netId != fig->netId)
        he_NoticeQuickjump(mem[j]->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    if (AICHAR_IS_HUMAN(boss->kind)) {
      if (n - 1 == 0) {
        char s1[0x100];
        char s2[0x100];

        txt_Format(s1, TXT_MN_STAMMTISCH_MB_WIRT_SUB, inn, fig->id);
        txt_Format(s2, TXT_MN_STAMMTISCH_MB_WIRT_MIN);
        txt_Format(big, (intptr_t)"%s%s", s1, s2);
      } else {
        txt_Format(big, TXT_MN_STAMMTISCH_MB_WIRT_SUB, inn, fig->id);
      }
      he_NoticeQuickjump(boss->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    if (n == 4) {
      txt_Format(big, TXT_MN_STAMMTISCH_MB_HPLR_POS, inn);
      for (i = 0; i < 768; i++) {
        c = &ai_Chars[i];
        if (AICHAR_IS_HUMAN(c->kind) && c->netId != boss->netId) {
          for (k = 0; k < 4; k++) {
            if (c->netId == mem[k]->netId)
              break;
          }
          if (k < 4)
            he_NoticeQuickjump(c->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
        }
      }
    }
    break;
  case 'new ':
    txt_Format(big, TXT_MN_STAMMTISCH_MB_HPLR_NEW, inn);
    for (i = 0; i < 768; i++) {
      c = &ai_Chars[i];
      if (AICHAR_IS_HUMAN(c->kind) && c->netId != boss->netId)
        he_NoticeQuickjump(c->netId, -1, big, 0, 0x5ec, inn->id, -1, 0, "");
    }
    break;
  }
}
/* 0x542100, the run handler of the inn meeting event 0x2a ("Stammtisch", he_AllocStammtisch; its scripts
   he_StammtischCommand): the inn (innId) must have its table object 0x12d, else it waits 5 minutes. With an inn owner
   who is alive, not the player and not of kind 0xf: in state 1 the meeting is announced ('new ', the state counted
   down), else when the meeting time has come it is held ('exec') (before that it waits an hour); either way the next
   meeting is planned a day ahead at a random hour 0x13 .. 0x16. Without such an owner the table is cleared once
   ('cler' request, the state raised) and the meeting planned again.
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its
   requests and posts in place */
void he_RunStammtisch(HEEVENT *e) {
  HEEVENT *m = e;
  AIBLD *bld;
  AIOBJ *table;
  AICHAR *boss;
  G17TABLEMSG cmd;

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  gm_FindById(&bld, 0, 0, m->innMeeting.inn);
  if (bld == 0) {
    gm_AddTime(&e->end, 0, 5, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  table = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_STAMMTISCH);
  if (table == 0) {
    gm_AddTime(&e->end, 0, 5, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  if (bld->owner != 0xffff && (boss = &ai_Chars[bld->owner]) != 0 &&
      boss != ai_TownChar && boss->lifeState != 0 && boss->kind != AICHAR_DEAD) {
    if (m->innMeeting.state == 1) {
      he_StammtischCommand('new ', bld, table, -1);
      m->innMeeting.state--;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 1, 0, 0);
      m->innMeeting.meeting = ai_Clock;
      gm_AddTime(&m->innMeeting.meeting, 0x18, 0, 0);
      m->innMeeting.meeting.min = 0;
      m->innMeeting.meeting.hour = util_Random(4) + 0x13;
      cm_SendExSetHE(0, e);
      return;
    } else {
      if (gm_MinutesBetween(&ai_Clock, &m->innMeeting.meeting) > 0) {
        gm_AddTime(&e->end, 1, 0, 0);
        cm_SendExSetHE(0, e);
        return;
      }
      he_StammtischCommand('exec', bld, table, -1);
      e->end = ai_Clock;
      gm_AddTime(&e->end, 1, 0, 0);
      m->innMeeting.meeting = ai_Clock;
      gm_AddTime(&m->innMeeting.meeting, 0x18, 0, 0);
      m->innMeeting.meeting.min = 0;
      m->innMeeting.meeting.hour = util_Random(4) + 0x13;
      cm_SendExSetHE(0, e);
      return;
    }
  }
  if (m->innMeeting.state == 0) {
    cmd.op = 'cler';
    cmd.charId = -1;
    cmd.bldId = bld->id;
    cm_BeginGroup("stammtisch clear HE");
    cm_SendTableRequest(&cmd);
    cm_EndGroup("stammtisch clear HE");
    m->innMeeting.state++;
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 1, 0, 0);
  m->innMeeting.meeting = ai_Clock;
  gm_AddTime(&m->innMeeting.meeting, 0x18, 0, 0);
  m->innMeeting.meeting.min = 0;
  m->innMeeting.meeting.hour = util_Random(4) + 0x13;
  cm_SendExSetHE(0, e);
}
/* 0x542490, a Ghidra miss (disassembled): the event of the building `from`: sets its end clock to a day ahead at 7:00;
   with the building gone it is posted again (key -1), else a building without an object of kind 0x1b5 gets one
   (cm_SendCreateSermon, its value all -1) and the event is posted (key 0).
   The port's: a shared kind (docs/events.md, the town's daily affairs), its sends in place. The new object's value
   is cleared: the original's left its `enabled` (paid for) the stack's, which the message carried to every machine */
void he_AllocChurchService(HEEVENT *e) {
  AIBLD *bld = 0;
  G17B7 v;

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.hour = 7;
  e->end.min = 0;
  gm_FindById(&bld, 0, 0, e->fromId);
  if (bld == 0) {
    cm_SendExSetHE(-1, e);
    return;
  }
  if (gm_Query(AI_BLD_OBJECTS(bld), 1, 0, ob_THEMA_PREDIGT) == 0) {
    memset(&v, 0, sizeof(v));
    v.sermon.text1 = -1;
    v.sermon.text2 = -1;
    v.sermon.target = -1;
    cm_SendCreateSermon(bld->id, v);
  }
  cm_SendExSetHE(0, e);
}

/* 0x542590, a Ghidra miss (disassembled): the run handler of the church service event 0x2b (HE_GOTTESDIENST) of the
   building `from` (no owner: again in a day at 7:00). Stage 0: a computer owner may set the sermon of the church's
   sermon object 0x1b5 (ai_ChooseObjectTarget), a human's is held when he paid for it (enabled): then stage 1 in an
   hour, else again in a day. Stage 1 waits 1 .. 2 hours. Stage 2: the sermon is held: with a target its news
   (ai_ShowSermonNews), the object is reset (not paid, no texts, no target), and the collection
   (gm_TakeChurchCollection), which turns its donors against the target, goes to the owner (the news 0x19a7 for a
   human) and the building's day sum; again in a day at 7:00.
   The port's: it runs in the events' region on every machine; its sends apply in place, so no post waits (exSlot),
   and its news are notices */
void he_RunChurchService(HEEVENT *e) {
  AIBLD *bld = 0;
  AIOBJ *sermon;
  char buf[0x100];

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  gm_FindById(&bld, 0, 0, e->fromId);
  if (bld == 0) {
    cm_SendExSetHE(-1, e);
    return;
  }
  if (bld->owner == 0xffff) {
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.hour = 7;
    cm_SendExSetHE(0, e);
    return;
  }
  sermon = gm_Query(AI_BLD_OBJECTS(bld), 1, 0, ob_THEMA_PREDIGT);
  switch (e->stage) {
  case 0:
    if (AICHAR_IS_HUMAN(ai_Chars[bld->owner].kind)) {
      if (sermon != 0 && sermon->sermon.enabled != 0) {
        gm_AddTime(&e->end, 1, 0, 0);
        cm_SendExSetHE(1, e);
      } else {
        gm_AddTime(&e->end, 0x18, 0, 0);
        e->end.hour = 7;
        cm_SendExSetHE(0, e);
      }
    } else {
      if (sermon != 0) {
        if (ai_ChooseObjectTarget(&ai_Chars[bld->owner], sermon) != 0) {
          gm_AddTime(&e->end, 1, 0, 0);
          cm_SendExSetHE(1, e);
        } else {
          gm_AddTime(&e->end, 0x18, 0, 0);
          e->end.hour = 7;
          cm_SendExSetHE(0, e);
        }
      } else {
        gm_AddTime(&e->end, 0x18, 0, 0);
        e->end.hour = 7;
        cm_SendExSetHE(0, e);
      }
    }
    return;
  case 1:
    gm_AddTime(&e->end, util_Random(2) + 1, 0, 0);
    cm_SendExSetHE(2, e);
    return;
  case 2:
    if (sermon != 0 && sermon->sermon.enabled != 0) {
      GMCOLLECTION out;
      unsigned char notPaid = 0, noText = 0xff;
      int noTarget = -1;

      out.target = gm_FindChar(sermon->sermon.target);
      if (out.target != 0)
        ai_ShowSermonNews(&ai_Chars[bld->owner], out.target, (int)bld);
      cm_BeginFieldBlock(sermon, sermon->objId);
      cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.enabled), &notPaid);
      cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.text1), &noText);
      cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.text2), &noText);
      cm_AddFieldDelta(4, 1, AI_FIELD(AIOBJ, sermon.target), &noTarget);
      cm_SendFieldDeltas();
      if (gm_TakeChurchCollection(bld, &out) != 0) {
        if (AICHAR_IS_HUMAN(ai_Chars[bld->owner].kind)) {
          txt_Format(buf, TXT_MN_GOTTESDIENST_ABRECHNUNG, out.count, out.sum);
          he_Notice(ai_Chars[bld->owner].netId, -1, buf, 0, 0x5ff, "");
        }
        cm_SendMoveGoods(ai_Chars[bld->owner].netId, -1, ai_TownSlot, out.sum);
        cm_BeginFieldBlock(bld, bld->id);
        cm_AddFieldDelta(4, 1, AI_FIELD(AIBLD, daySum), &out.sum);
        cm_SendFieldDeltas();
      }
    }
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.hour = 7;
    cm_SendExSetHE(0, e);
  }
}
/* 0x542960, the alloc handler of the trial event 0x2c of the accuser (+0xac) against the accused (+0xb0): sets the
   event's end clock to ai_Clock and the trial's clock (+0xc5) to now + 0x18 units, hour 0xa, minute 0; when opts
   bit 2 is set it walks the other pending 0x2c trials of the same kind: a trial of the same accuser only shows the
   news 0x1bbe and re-posts this event at once, an older one of another accuser moves our clock to its time; at the
   end the crimes are handed over (cm_SendHandOverCrimes, +0xd4) and the event posted.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   walked the offers and handed the crimes over: its sends and post in place, its news a notice. The hand-over's
   answer is kept in trial.crimesAnswer (CM_SLOT_DONE, CM_SLOT_REFUSED), where the original kept its send slot for the
   run to ask */
void he_AllocTrial(HEEVENT *e) {
  HEEVENT *o2;
  AICHAR *q, *p;
  HEEVENT *r;
  char buf[0x100];

  q = gm_FindChar(e->trial.seats[1]);
  p = gm_FindChar(e->trial.seats[0]);
  e->trial.at.clock = ai_Clock;
  gm_AddTime(&e->trial.at.clock, 0x18, 0, 0);
  e->trial.at.clock.hour = 0xa;
  e->trial.at.clock.min = 0;
  e->end = ai_Clock;
  r = he_FindEvent(1, 0, HE_PROZESS);
  while (r != 0) {
    o2 = r;
    if (o2->id != e->id && o2->trial.at.kind == e->trial.at.kind) {
      if (o2->trial.seats[0] == e->trial.seats[0]) {
        txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_KLAGE_ABGE, p->id, q->id);
        he_Notice(p->netId, p->netId, buf, 0, 0x5f5, (char *)0);
        e->end = ai_Clock;
        cm_SendExSetHE(-1, e);
        return;
      }
      if (e->trial.at.clock.year <= o2->trial.at.clock.year) {
        e->trial.at.clock = o2->trial.at.clock;
        gm_AddTime(&e->trial.at.clock, 0x18, 0, 0);
        e->trial.at.clock.hour = 0xa;
        e->trial.at.clock.min = 0;
      }
    }
    r = he_NextEvent();
  }
  e->trial.crimesAnswer = cm_GetSlotState(cm_SendHandOverCrimes(e->trial.seats[0], e->trial.seats[1], e->id, 1));
  cm_SendExSetHE(0, e);
}
/* whether the trial's accuser hears of its answer: the original asked its active copy's machine, the accuser's home,
   whether he is its player or the accused another machine's (0x542dd8, 0x542f7c) */
static int he_TrialAccuserTold(AICHAR *accuser, AICHAR *accused) {
  return AICHAR_IS_HUMAN(accuser->kind) ||
         (AICHAR_IS_HUMAN(accused->kind) && accused != ai_HomePlayer(accuser));
}
/* 0x542b60, a Ghidra miss (disassembled): the run handler of the trial event (see 0x542960; HEEVENT.trial*). Stage 0
   waits for the answer to the hand-over (cm_GetSlotState of its slot: 1 accepted, 2 refused). Accepted: the end
   clock becomes the trial's clock, the accused and the accuser get the news 0x1bc0 / 0x1bbf ("_NACHRICHTEN_HS_16" /
   "_NACHRICHTEN_HS_15"), the assessors trial.seats[3] / [4] the news 0x1bc1 (HS_11) and the judge and the office
   holder trial.seats[2] / [5] the news 0x1bc2 (HS_12) when they are players, and the event goes on to stage 1.
   Refused: the accuser hears 0x1bbe and the event is posted again two minutes on. Stage 1 sends the trial's party
   (CMPARTY, kind 2, flags 0xa2, its 5 or 6 members, 45 minutes from now, hosted by the player) and posts the event
   again.
   The port's: a shared kind, run in the events' region on every machine: the hand-over's answer is the one its alloc
   kept (trial.crimesAnswer), its sends and posts in place, its news notices; the party is made in place with the
   accuser's home's human its host (ai_HomePlayer), the active copy's machine's.
   A gone participant at stage 0 ends it, its crimes handed back: fixes the original's bug, which read the accuser,
   the accused and the assessors through null pointers (0x542d6d, 0x542d80 on) */
void he_RunTrial(HEEVENT *e) {
  AICHAR *accused, *accuser, *judge, *assessor1, *assessor2, *officeHolder, *host;
  int ok;
  CMPARTY m;
  char buf[0x200];

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    ok = e->trial.crimesAnswer;
    accused = gm_FindChar(e->trial.seats[1]);
    accuser = gm_FindChar(e->trial.seats[0]);
    judge = gm_FindChar(e->trial.seats[2]);
    assessor1 = gm_FindChar(e->trial.seats[3]);
    assessor2 = gm_FindChar(e->trial.seats[4]);
    officeHolder = gm_FindChar(e->trial.seats[5]);
    if (accused == 0 || accuser == 0 || judge == 0 || assessor1 == 0 || assessor2 == 0 ||
        (e->trial.seats[5] != -1 && officeHolder == 0)) {
      gv_HandOverCrimes(e->trial.seats[0], e->trial.seats[1], e->id, 0);
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      return;
    }
    if (ok == CM_SLOT_DONE) {
      e->end = e->trial.at.clock;
      if (AICHAR_IS_HUMAN(accused->kind)) {
        txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_AN_OPFER, accuser->id, &e->end,
                   e->end.hour, judge->id, assessor1->id, assessor2->id);
        he_Notice(accused->netId, accused->netId, buf, 0, 0x5f5, "_NACHRICHTEN_HS_16");
      }
      if (he_TrialAccuserTold(accuser, accused)) {
        txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_KLAGE_AUFG, accused->id,
                   &e->end, e->end.hour, judge->id, assessor1->id, assessor2->id);
        he_Notice(accuser->netId, accuser->netId, buf, 1, 0x5f5, "_NACHRICHTEN_HS_15");
      }
      txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_AN_BEISITZER, accuser->id,
                 accused->id, &e->end, e->end.hour);
      if (AICHAR_IS_HUMAN(assessor1->kind))
        he_Notice(assessor1->netId, assessor1->netId, buf, 0, 0x5f5, "_NACHRICHTEN_HS_11");
      if (AICHAR_IS_HUMAN(assessor2->kind))
        he_Notice(assessor2->netId, assessor2->netId, buf, 0, 0x5f5, "_NACHRICHTEN_HS_11");
      txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_AN_RICHTER, accuser->id,
                 accused->id, &e->end, e->end.hour);
      if (AICHAR_IS_HUMAN(judge->kind))
        he_Notice(judge->netId, judge->netId, buf, 0, 0x5f5, "_NACHRICHTEN_HS_12");
      if (officeHolder != 0 && AICHAR_IS_HUMAN(officeHolder->kind))
        he_Notice(officeHolder->netId, officeHolder->netId, buf, 0, 0x5f5, "_NACHRICHTEN_HS_12");
      cm_SendExSetHE(1, e);
      return;
    }
    if (he_TrialAccuserTold(accuser, accused)) {
      txt_Format(buf, TXT_NEV_PROZESS_NACHRICHT_KLAGE_ABGE, accused->id);
      he_Notice(accuser->netId, accuser->netId, buf, 0, 0x5f5, 0);
    }
    e->end = ai_Clock;
    e->end.min += 2;
    cm_SendExSetHE(-1, e);
    return;
  case 1:
    memset(&m, 0, sizeof(m));
    m.offerKind = e->trial.at.kind;
    m.eventId = e->id;
    m.members[0] = e->trial.seats[0];
    m.members[1] = e->trial.seats[1];
    m.members[2] = e->trial.seats[2];
    m.members[3] = e->trial.seats[3];
    m.members[4] = e->trial.seats[4];
    m.members[5] = e->trial.seats[5];
    m.used = (e->trial.seats[5] != -1) + 5;
    m.kind = 2;
    m.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
    m.targetId = -1;
    accuser = gm_FindChar(e->trial.seats[0]);
    host = accuser != 0 ? ai_HomePlayer(accuser) : ai_FirstHomePlayer();
    m.host = host != 0 ? host->netId : -1;
    m.time = ai_Clock;
    gm_AddTime(&m.time, 0, 0x2d, 0);
    cm_SendNewParty(&m);
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x543020, the alloc handler of the quarrel event 0x2e between its victim and its threatener:
   re-posts the event in 0x30 units, lowers the victim's opinion of the threatener by 0x14, tells the victim (news
   0x175a) and reports the crime (gv_Accuse 0x13, 1, threatener, victim) with the home building (AICHAR.residence) id of
   the threatener, else of the victim. A gone partner ends it at once: fixes the original's bug, which posted the end
   and read on through the null pointer (0x54306c, 0x5430db).
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its posts and sends in place, its news a notice */

void he_AllocThreat(HEEVENT *e) {
  AICHAR *a, *b;
  AIBLD *t;
  int id;
  char buf[0x200];

  a = gm_FindChar(e->threat.victim);
  b = gm_FindChar(e->threat.threatener);
  he_View(e)->exSlot = -1;
  if (a == 0 || b == 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x30, 0, 0);
  cm_SendExSetHE(0, e);
  cm_SendRelations(b->netId, a->netId, -20, 1);
  if (AICHAR_IS_HUMAN(a->kind)) {
    txt_Format(buf, TXT_MN_DROHBRIEF_EVENT_OPFER, b->id, b->id);
    he_Notice(a->netId, -1, buf, 0, 0x5fb, "");
  }
  t = ai_BuildingOf(b->residence);
  id = -1;
  if (t != 0) {
    id = t->id;
  } else {
    t = ai_BuildingOf(a->residence);
    if (t != 0)
      id = t->id;
  }
  gv_Accuse(0x13, 1, e->threat.threatener, e->threat.victim, id);
}
/* 0x543180, the run handler of the quarrel event 0x2e: tells the threatener (news 0x175d, message 0x5fa) when its
   option 2 is set, then re-posts the event in one unit (stage 0 only); a missing partner ends it at the current time.
   The port's: a shared kind, run in the events' region on every machine: its posts in place, its news a notice */

void he_RunThreat(HEEVENT *e) {
  AICHAR *a, *b;
  char buf[0x100];

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  a = gm_FindChar(e->threat.victim);
  b = gm_FindChar(e->threat.threatener);
  if (b == 0 || a == 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  if (e->stage == 0) {
    txt_Format(buf, TXT_MN_DROHBRIEF_EVENT_ENDE, a->id);
    he_Notice(b->netId, -1, buf, 0, 0x5fa, (char *)0);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 1, 0);
    cm_SendExSetHE(-1, e);
  }
}
/* tl:0x5318e0, the run handler of the event types 0x29 / 0x2f / 0x25 (the master exam event's init): sets the
   event's end clock (HEEVENT.end) to ai_Clock, so it is due at once */
void he_RunDueNow(HEEVENT *ev) { ev->end = ai_Clock; }
/* the port's: the denunciation 0x2f's alloc in the events' region on every machine: due now (he_RunDueNow, the
   original's), and a human judge is asked for a day, as the original's window waited from its
   opening */
static void he_AllocDenounce(HEEVENT *e) {
  AICHAR *judge = gm_FindChar(e->denunciation.judge);

  he_RunDueNow(e);
  if (judge != 0 && AICHAR_IS_HUMAN(judge->kind))
    he_AskQuestion(e, 0x18);
}

/* 0x5432f0's stage 0, the window of the denunciation 0x2f (he.h HEWINDOW): "Berufe\Messagebox_Meisterpruefung"
   (news 0x5ec) with the text 0x1763 (the denouncer, the culprit) and the voice "_NACHRICHTEN_HS_20" */
static void he_DenounceWindow(HEEVENT *e) {
  AICHAR *p = gm_FindChar(e->denunciation.culprit);
  AICHAR *q = gm_FindChar(e->denunciation.denouncer);

  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0 || p == 0 || q == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  io_PrintText(TXT_MN_ANSCHWAERZEN_EVENT_MITTLER, q->id, p->id);
  snd_PlayVoice(-7, 0, "_NACHRICHTEN_HS_20", 0);
}

/* the judge r believes the denouncer q (the answer 0x1764 to q, r's opinion of the culprit p drops by 20), or not
   (0x1765, q and r drop by 15 each way) */
static void he_DenounceDecided(AICHAR *p, AICHAR *q, AICHAR *r, int believed) {
  char buf[0x100];

  txt_Format(buf, TXT_MN_ANSCHWAERZEN_EVENT_ANTWORT + !believed, r->id, p->id);
  he_Notice(q->netId, q->netId, buf, 0, 0x5fa, 0);
  if (believed) {
    cm_SendRelations(p->netId, r->netId, -20, 1);
    return;
  }
  cm_SendRelations(q->netId, r->netId, -15, 1);
  cm_SendRelations(r->netId, q->netId, -15, 1);
}

/* 0x5432f0, a Ghidra miss (disassembled): the run handler of the denunciation event 0x2f (its init he_RunDueNow) of
   the culprit p, the denouncer q and the judge r; gone ones end it, and
   a judge who is no player skips to stage 2. Stage 0 opens the window "Berufe\Messagebox_Meisterpruefung" (news
   0x5ec) with the text 0x1763 and the voice "_NACHRICHTEN_HS_20", due in a day. Stage 1 waits for the answer in that
   window (d2_ClickId 0: believed, 1: not) or for the due time (then stage 2). Stage 2 decides by chance
   (gm_Mix(q, p, 4) + a random 0 .. 1 below 1: not believed). Believed: q hears 0x1764 and r's opinion of p drops by
   20; not: 0x1765 and q and r drop by 15 each way.
   The port's: a shared question (he.h HE_QUESTION_ASKING) to a human judge, its window he_DenounceWindow, its click
   the command event_answer; this handler runs in the events' region on every machine: the answer decides as the
   original's buttons did, another click ends it, the day's end decides by chance; its draws from the events' stream,
   its sends in place, its news notices */
void he_RunDenounceMsg(HEEVENT *e) {
  AICHAR *p, *q, *r;
  float f;

  p = gm_FindChar(e->denunciation.culprit);
  q = gm_FindChar(e->denunciation.denouncer);
  r = gm_FindChar(e->denunciation.judge);
  if (e->stage == -2 || p == 0 || q == 0 || r == 0) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage == -1 || !AICHAR_IS_HUMAN(r->kind))
    e->stage = 2;
  switch (e->stage) {
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    he_DenounceDecided(p, q, r, 1);
    break;
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    he_DenounceDecided(p, q, r, 0);
    break;
  case 0:
  case HE_QUESTION_ASKING:
  case 2:
    f = gm_Mix(q, p, 4);
    he_DenounceDecided(p, q, r, util_RandomF() + f >= 1.0f);
    break;
  }
  he_FreeEvent(e);
}
/* 0x5436a0, the alloc handler of the feast event 0x37 (its run handler he_RunFeast): stage 0, end clock in 0x18
   units, hour 0x14; with inviteGuests set every guest gets the invitation message 0x36 carrying the feast time and
   event id (flag 9 for the players, else 1), then the event is posted.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's passive copies
   left it out: its messages and post in place */

void he_AllocFeast(HEEVENT *e) {
  AIMSG msg;
  AICHAR *c;
  int *pp;
  int k;

  e->stage = 0;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.hour = 0x14;
  e->end.min = 0;
  if (e->feast.inviteGuests == 1) {
    /* cleared, where the original sent the stack's leftover bytes in the unset fields: made in place on every
       machine they would differ */
    memset(&msg, 0, sizeof(msg));
    pp = e->feast.guests;
    for (k = 4; k != 0; k--, pp++) {
      c = gm_FindChar(*pp);
      if (c != 0) {
        msg.type = HE_FEST_MSG;
        msg.to = c->netId;
        msg.fromId = -1;
        msg.arg[4] = 1;
        msg.inviteWhen = e->end;
        msg.arg[5] = e->id;
        if (AICHAR_IS_HUMAN(c->kind))
          msg.flags = 9;
        else
          msg.flags = 1;
        cm_SendLongMessage(&msg);
      }
    }
  }
  cm_SendExSetHE(0, e);
}

/* 0x5437c0, the run handler of the feast event: the host is the event's character, the guests and the menu /
   musician picks come from the feast table object (gm_Query kind 0x17) of the building e->from, or from the event's
   own words when it names no building; a building without a feast table only re-posts the event. Stage 0 has the
   feast evaluated (ai_EvalFest, sending its effects) and, when that returns 0 for a player host (kind 6 / 7), tells
   the host the news 0x5fd: the text 0x1787 with the cost, then one line 0x1788 per guest (0x178f + 3 * the guest's
   verdict + a random 0 .. 2); it re-posts the event, as stage 1 does. The original clears only the group's first
   4 bytes, kept. Without a building it tests the event's own guests: fixes the original's bug, which tested the
   guests of a null table (*(int *)0x1c .., 0x543951) before it looked up the event's own.
   The port's: a shared kind, run in the events' region on every machine: the feast's evaluation draws from the
   events' stream and its sends apply in place, its news a notice */
void he_RunFeast(HEEVENT *e) {
  AIBLD *bld = 0;
  AIOBJ *table = 0;
  AICHAR *c;
  int k, n, verdict;
  char text[0x800];
  char line[0x100];

  if (e->stage == -2 || e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  gm_FindById(&bld, 0, 0, e->fromId);
  if (bld != 0 && (table = gm_Query(AI_BLD_OBJECTS(bld), 1, 0, ob_SALON)) == 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  switch (e->stage) {
  case 0: {
    AIGRP g;

    MEM_ZERO(&g, 4);
    n = 0;
    g.leader = &ai_Chars[e->charId];
    if (table != 0) {
      g.essen = table->feast.menu;
      g.musik = table->feast.music;
      for (k = 0; k < 4; k++) {
        if (table->feast.guests[k] != -1 &&
            (c = gm_FindChar(table->feast.guests[k])) != 0)
          g.mem[n++].ch = c;
      }
    } else {
      g.essen = e->feast.menu;
      g.musik = e->feast.music;
      for (k = 0; k < 4; k++) {
        if (e->feast.guests[k] != -1 && (c = gm_FindChar(e->feast.guests[k])) != 0)
          g.mem[n++].ch = c;
      }
    }
    g.n = (unsigned char)n;
    if (ai_EvalFest(&g, 1) == 0 &&
        (g.leader->kind == 6 || g.leader->kind == 7)) {
      txt_Format(text, TXT_MN_FEST_EVENT_AUSGANG, g.cost);
      for (k = 0; k < g.n; k++) {
        verdict = util_Random(3) + TXT_MN_FEST_NEUTRAL +
                  g.mem[k].d * 3; /* the guest's verdict text */
        txt_Format(line, TXT_MN_FEST_EVENT_AUSGANG + 1, g.mem[k].ch->id,
                   verdict);
        strcat(text, line);
      }
      he_Notice(g.leader->netId, -1, text, 0x20, 0x5fd, "");
    }
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  case 1:
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
}

/* tl:0x5320e0, the stage-0 start handler of the exam events 0x7e (the master exam question, its run handler
   he_RunExamQuestion) and 0x36 (the feast exam, he_RunFeastInvitation): the due clock is now + 2 hours and the
   stage 0 */
void he_AllocDueInTwo(HEEVENT *e) {

  e->end = ai_Clock;
  gm_AddTime(&e->end, 2, 0, 0);
  e->stage = 0;
}
void he_AllocDueInTwo(HEEVENT *e);

/* the feast invitation's time to answer (the original's stage 0 of 0x543ac0) and its stage that decides by the
   master exam (a computer's guest, a human's past that time) */
#define HE_INVITATION_ASK_HOURS 0x18
#define HE_INVITATION_EXAM 2

/* the port's alloc handler of the feast invitation 0x36: he_AllocDueInTwo, and a human guest is asked at once for a
   day (the original's stage 0, which the window's per-frame run took at once) */
void he_AllocFeastInvitation(HEEVENT *e) {
  he_AllocDueInTwo(e);
  if (e->charId != AI_NO_CHAR && AICHAR_IS_HUMAN(ai_Chars[e->charId].kind))
    he_AskQuestion(e, HE_INVITATION_ASK_HOURS);
}
/* the examiner of the feast invitation e and where its guests are: the owner of the building e->from with its feast
   table object (from 0), or the host of the feast event feast (from 1); 0 when gone */
static AICHAR *he_InvitationHost(HEEVENT *e, AIBLD **bld, AIOBJ **table, HEEVENT **feast) {
  *bld = 0;
  *table = 0;
  *feast = 0;
  if (e->feastInvitation.from == 0) {
    gm_FindById(bld, 0, 0, e->fromId);
    if (*bld == 0)
      return 0;
    *table = gm_Query(AI_BLD_OBJECTS((*bld)), 1, 0, ob_SALON);
    if (*table == 0 || (*bld)->owner == 0xffff)
      return 0;
    return &ai_Chars[(*bld)->owner];
  }
  if (e->feastInvitation.from == 1) {
    *feast = he_EventById(e->feastInvitation.feast);
    if (*feast == 0 || (*feast)->kind != HE_FEST)
      return 0;
    return &ai_Chars[(*feast)->charId];
  }
  return 0;
}
/* the guest place of the candidate cand in the feast's table or event, 4 none */
static int he_InvitedAt(HEEVENT *e, AIOBJ *table, HEEVENT *feast, AICHAR *cand) {
  int i;

  for (i = 0; i < 4; i++)
    if ((e->feastInvitation.from == 0 ? table->feast.guests[i] : feast->feast.guests[i]) == (int)cand->netId)
      break;
  return i;
}
/* the candidate stays a guest: the examiner hears it, while the candidate is a guest */
static void he_InvitationAccepted(HEEVENT *e, AIOBJ *table, HEEVENT *feast, AICHAR *master, AICHAR *cand) {
  char buf[0x200];

  if (he_InvitedAt(e, table, feast, cand) < 4) {
    txt_Format(buf, TXT_MN_FEST_EINLADUNG_ANGENOMMEN, cand->id);
    he_Notice(master->netId, -1, buf, 0, 0x5ec, 0);
  }
}
/* the candidate leaves the feast's guests (the table's field by a field delta, in place in the events' region, or
   the feast event's field in place on its every copy) and the examiner hears it, while the candidate is a guest */
static void he_InvitationDeclined(HEEVENT *e, AIOBJ *table, HEEVENT *feast, AICHAR *master, AICHAR *cand) {
  char buf[0x200];
  int none = -1;
  int i = he_InvitedAt(e, table, feast, cand);

  if (i == 4)
    return;
  if (e->feastInvitation.from == 0) {
    cm_BeginFieldBlock(table, table->objId);
    cm_AddFieldDelta(sizeof(int), 1, AI_FIELD(AIOBJ, feast.guests[i]), &none);
    cm_SendFieldDeltas();
  } else
    feast->feast.guests[i] = none;
  txt_Format(buf, TXT_MN_FEST_EINLADUNG_ABGELEHNT, cand->id);
  he_Notice(master->netId, -1, buf, 0, 0x5ec, 0);
}
/* the window of the feast invitation 0x36 (he.h HEWINDOW): the text 0x1770 / 0x1771 and the voice. The text 0x1771
   names the feast's host where the original read the owner of the null building (0x543fdc): fixes the original's
   bug */
static void he_FeastInvitationWindow(HEEVENT *e) {
  AIBLD *bld;
  AIOBJ *table;
  HEEVENT *feast;
  AICHAR *master = he_InvitationHost(e, &bld, &table, &feast);
  AICHAR *cand = &ai_Chars[e->charId];

  if (master == 0)
    return;
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  if (e->feastInvitation.from == 0)
    io_PrintText(TXT_MN_FEST_EVENT_EINLADUNG, bld->owner, cand->id, &e->feastInvitation.when, bld, master->id,
                 cand->id);
  else
    io_PrintText(TXT_MN_FEST_EVENT_EINLADUNG + 1, master->id, cand->id, &e->feastInvitation.when, master->id, cand->id);
  snd_PlayVoice(-7, 0, "_NACHRICHTEN_HS_28", 0);
}
/* 0x543ac0, a Ghidra miss (disassembled): the run handler of the master exam at a feast (kind 0x36). The examiner is
   the owner of the building e->from, the guests read from its feast table object (gm_Query kind 0x17), or (from
   1) the host of the feast event feast (kind 0x37) with that event's guests; the candidate is the event's
   character, and one who is no player (kind 6 / 7) skips to stage 2. Stage 0 opens the window
   "Berufe\Messagebox_Meisterpruefung" (news 0x5ec) with the text 0x1770 / 0x1771 and the voice "_NACHRICHTEN_HS_28",
   due in a day. Stage 1 waits for the answer in that window (d2_ClickId 0: passed, 1: failed) or for the due time
   (then stage 2); stage 2 decides by ai_MasterExamPassed. Passed: the examiner hears 0x1785; failed: the candidate
   leaves the feast's guests (the table's field, or the feast event re-posted) and the examiner hears 0x1786; either
   only while the candidate is a guest.
   The port's: a shared question (he.h HE_QUESTION_ASKING). The window is he_FeastInvitationWindow, its click the
   command event_answer; this handler runs in the events' region on every machine: the computer's exam draws from its
   stream, the news are he_Notice's, and a declined guest leaves the feast in place, where the original's one machine
   sent the table's field delta or posted the feast's whole record */
void he_RunFeastInvitation(HEEVENT *e) {
  AIBLD *bld;
  AIOBJ *table;
  HEEVENT *feast;
  AICHAR *master, *cand;

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  master = he_InvitationHost(e, &bld, &table, &feast);
  if (master == 0) {
    he_FreeEvent(e);
    return;
  }
  cand = &ai_Chars[e->charId];
  if (!AICHAR_IS_HUMAN(cand->kind))
    e->stage = HE_INVITATION_EXAM;
  switch (e->stage) {
  case 0:
    he_AskQuestion(e, HE_INVITATION_ASK_HOURS);
    return;
  case HE_QUESTION_ASKING:
  case HE_INVITATION_EXAM:
    if (ai_MasterExamPassed(master, cand) == 1)
      he_InvitationAccepted(e, table, feast, master, cand);
    else
      he_InvitationDeclined(e, table, feast, master, cand);
    break;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    he_InvitationAccepted(e, table, feast, master, cand);
    break;
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    he_InvitationDeclined(e, table, feast, master, cand);
    break;
  }
  he_FreeEvent(e);
}
/* 0x544070, a Ghidra miss (disassembled): the alloc handler of the pamphlet event 0x35, once it is started (opts bit
   4 clear). Without its victim the event is re-posted; with more than four pamphlet events running
   it is re-posted and the event's character hears the delay (ai_ShowTributeDelayedNews). Else it runs from now to a
   day later (until), the first round due in a minute; the character pays 1 AP (gm_SendApDelta) and the
   victim is accused (gv_Accuse 3, 1 with the character and the character's home building), the round robin over all
   0x300 characters starts at a random one with a random stride, and the character's skill 4 is kept. A victim
   holding the good 0x15c (ob_SCHUTZKREUZ) re-posts it and tells of the claim (ai_ShowTributeClaimNews), else
   ai_ShowTributeCollectNews and the event is posted with key 0.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its draws from the events' stream, its sends and posts in place, its news notices (ai_NoticeTributeClaim
   tells both humans where they play, where the original's test told its own machine's player alone) */
void he_AllocPamphlet(HEEVENT *e) {
  AICHAR *victim;
  int n = 0;

  victim = gm_FindChar(e->pamphlet.victim);
  if (victim == 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  if (he_FindEvent(1, 0, HE_PAMPHLET) != 0) {
    do
      n++;
    while (he_NextEvent() != 0);
    if (n > 4) {
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      ai_ShowTributeDelayedNews(&ai_Chars[e->charId]);
      return;
    }
  }
  e->end = ai_Clock;
  e->start = ai_Clock;
  e->pamphlet.until = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  gm_AddTime(&e->pamphlet.until, 0x18, 0, 0);
  gm_SendApDelta(ai_Chars[e->charId].netId, -1);
  gv_Accuse(3, 1, ai_Chars[e->charId].netId, e->pamphlet.victim,
            ai_BuildingOf(ai_Chars[e->charId].residence) != 0 ? ai_BuildingOf(ai_Chars[e->charId].residence)->id : -1);
  e->pamphlet.next = util_Random(0x300);
  e->pamphlet.stride = ai_CharWalkSteps[util_Random(0x10)];
  e->pamphlet.skill = gm_GetSkill(&ai_Chars[e->charId], 4);
  e->pamphlet.left = 0x300;
  if (ai_InventoryHas(victim, ob_SCHUTZKREUZ) != 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    ai_NoticeTributeClaim(victim, &ai_Chars[e->charId]);
    return;
  }
  ai_ShowTributeCollectNews(victim);
  cm_SendExSetHE(0, e);
}

/* ---- drafted out of address order (the big 0x53f6b0 / 0x541b40 / 0x5437c0 are still missing above this point; move the functions below into address order when those exist) ---- */

/* 0x544330, the run handler of the pamphlet event 0x35: ends it at stage -1 / -2; runs once started (opts bit 4
   clear) and once its last post is settled (exSlot -1 or cm_GetSlotState nonzero). Without its victim
   it re-posts itself a minute later. Else one round visits up to 0x10 of the characters left (from next,
   stepping stride mod 0x300): each living one (id not 0xffff, lifeState above 0) of a kind below 10 other than
   the victim changes its opinion of the victim by 1 - 10 * gm_Mix2(skill, its skill 4), doubled while the
   event's character holds the good 0x2c5. While until is later than now the next round is due in an hour,
   else the event is re-posted a minute later.
   The port's: a shared kind, run in the events' region on every machine: its sends and posts in place */
void he_RunPamphlet(HEEVENT *ev) {
  HEEVENT *e = ev;
  AICHAR *victim, *owner;
  int mul, left, next, i, delta;
  float f;

  victim = gm_FindChar(e->pamphlet.victim);
  owner = gm_FindChar(e->charNetId);
  mul = 1;
  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(ev);
    return;
  }
  if (victim == 0) {
    gm_AddTime(&e->end, 0, 1, 0);
    cm_SendExSetHE(-1, ev);
    return;
  }
  if (owner != 0)
    mul = (ai_InventoryHas(owner, ob_MAGISCHE_TINTE) != 0) + 1;
  left = e->pamphlet.left;
  next = e->pamphlet.next;
  for (i = 0; left != 0 && i < 0x10;
       i++, left = --e->pamphlet.left, next = (e->pamphlet.stride + next) % 0x300) {
    if (ai_Chars[next].id != 0xffff && (int)ai_Chars[next].netId != e->pamphlet.victim &&
        ai_Chars[next].kind < AICHAR_FIRST_SPECIAL && ai_Chars[next].lifeState > 0) {
      f = -gm_Mix2(e->pamphlet.skill, gm_GetSkill(&ai_Chars[next], 4));
      delta = (int)(f * 10.0f + 1.0f) * mul;
      cm_SendRelations(e->pamphlet.victim, ai_Chars[next].netId, delta, 1);
    }
  }
  e->pamphlet.next = next;
  e->end = ai_Clock;
  if (gm_CompareTime(&e->pamphlet.until, &ai_Clock) == 1) {
    gm_AddTime(&e->end, 1, 0, 0);
    return;
  }
  gm_AddTime(&e->end, 0, 1, 0);
  cm_SendExSetHE(-1, ev);
}
/* 0x544550, draws the three picks of the pair event 0x41 for the partners a and b (its handlers 0x544630 /
   0x544840): twelve values from half a's level (gm_CharLevel) on, shuffled; the first three go to picks with the
   prices (pick + 1) * (a's worth + b's worth, each at least 32000) / 640 in prices */
void he_DrawPairPicks(HEEVENT *e, AICHAR *a, AICHAR *b) {
  int tab[12];
  int base, i, wa, wb;

  base = gm_CharLevel(a->id, 0) / 2;
  wa = gm_GetWorth(a->id) > 32000 ? gm_GetWorth(a->id) : 32000;
  wb = gm_GetWorth(b->id) > 32000 ? gm_GetWorth(b->id) : 32000;
  for (i = 0; i < 12; i++)
    tab[i] = i + base;
  gm_Shuffle(12, tab);
  for (i = 0; i < 3; i++) {
    e->courtship.picks[i] = (unsigned char)tab[i];
    e->courtship.prices[i] = (int)((float)((unsigned char)tab[i] + 1) *
                            (float)(wa + wb) * 0.0015625f);
  }
}
/* 0x544630, the alloc handler of the courtship event 0x41, run when posted (opts bit 2): the suitor and the
   courted must exist and be of different sex, else it is re-posted two minutes later. Their relatives[0] links are
   cleared (sent as field deltas); while another courtship names the suitor as its courted it is re-posted two minutes
   later as well. Else its first round is due tomorrow at 8:00, the rounds start at 0 of 0x5c6620(suitor,
   courted), the picks are drawn (he_DrawPairPicks) and it is posted with key 0.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its draws from the events' stream, its sends and posts in place */
void he_AllocCourtship(HEEVENT *e) {
  AICHAR *a, *b;
  HEEVENT *r;

  e->stage = 0;
  a = gm_FindChar(e->courtship.suitor);
  b = gm_FindChar(e->courtship.courted);
  if (a == 0 || b == 0 || a->sex == b->sex) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  if (a->relatives[0] != -1) {
    int none = -1;

    cm_BeginFieldBlock(a, a->netId);
    cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, relatives[0]), &none); /* a->relatives[0] = -1 */
    cm_SendFieldDeltas();
  }
  if (b->relatives[0] != -1) {
    int none = -1;

    cm_BeginFieldBlock(b, b->netId);
    cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, relatives[0]), &none); /* b->relatives[0] = -1 */
    cm_SendFieldDeltas();
  }
  for (r = he_FindEvent(1, 0, HE_WERBUNG); r != 0; r = he_NextEvent()) {
    if (r->courtship.courted == (int)a->netId) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 2, 0);
      cm_SendExSetHE(-1, e);
      return;
    }
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.min = 0;
  e->stage = 0;
  e->courtship.round = 0;
  e->end.hour = 8;
  e->courtship.rounds = (char)ai_CourtshipRounds(e->courtship.suitor, e->courtship.courted);
  e->courtship.drawn = 0;
  he_DrawPairPicks(e, a, b);
  e->courtship.done = 0;
  cm_SendExSetHE(0, e);
}

int ai_MarriageTest(int param_1, int param_2);

/* 0x544840, a Ghidra miss (disassembled): the run handler of the courtship event 0x41 (see he_AllocCourtship) of
   the suitor (a) and the courted (b), of different sex. Ending it (stage -1 / -2) after it was posted clears the flag
   0x40000 of the one partner left when the other is gone. While a partner is missing it is re-posted two minutes
   later; it waits for its last post to settle (exSlot). Stage 0 asks ai_MarriageTest: -0x405 / -0x406 tell a the
   refusal 0x42f6 / 0x42f7; -0x403 and 0 tell a player a (kind 6) how b's family stands (0x1ceb .., naming b's
   relatives[1] while alive and b no kind 5, else b); 1 recomputes the rounds (ai_CourtshipRounds) and counts one;
   once round reaches rounds it is posted with key 1, else a player hears the rounds left (0x1cf3 / 0x1cf4),
   a kind 5 a counts 1 .. 2 rounds, others one by a chance of 1 in 4, and the next round is due tomorrow at 8:00 with
   new picks. Stage 1 links the partners (group "werbung": each other's relatives[0], b takes a's family familyId, both
   get the flag 0x40000) and posts it with key 5. Stage 4 re-posts it. Stage 5: when they are each other's
   relatives[0], both relations go to 0x7f, a player or kind 5 a hears 0x1d31 and the partner of sex 1 gets f07c 1.1,
   b's reserved grave entry is ordered, and the wedding party (CMPARTY kind 6, flags 0xb2, two hours on, between 7 and
   22 o'clock) is sent with the event posted with key 4; else a player a hears the family text again.
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   and posts in place (the grave entry's order too), its news notices. Where the original's active
   copy read its own player, it reads a human a (AICHAR_IS_HUMAN), and the wedding party's host is a's home's human
   (ai_HomePlayer), the active copy's machine's. The interface's posts (lcamt.c ai_CourtshipWindow) reach every
   machine as messages */
void he_RunCourtship(HEEVENT *e) {
  AICHAR *a, *b;
  int r;
  char news[0x200];
  char gave[0x200];

  a = gm_FindChar(e->courtship.suitor);
  b = gm_FindChar(e->courtship.courted);
  if (e->stage == -1 || e->stage == -2) {
    if (b != 0 && (b->standing & AI_STANDING_COURTING) && a == 0)
      cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_COURTING);
    else if (a != 0 && (a->standing & AI_STANDING_COURTING) && b == 0)
      cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_COURTING);
    he_FreeEvent(e);
  } else {
    if (a == 0 || b == 0 || a->sex == b->sex) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 2, 0);
      cm_SendExSetHE(-1, e);
      return;
    }
    switch (e->stage) {
    case 0:
      r = ai_MarriageTest(e->courtship.suitor, e->courtship.courted);
      if (r == -0x405) {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 2, 0);
        cm_SendExSetHE(-1, e);
        txt_Format(gave, TXT_WERBUNG_SPIELER_GEFAENGNIS, b->id);
        he_Notice(a->netId, a->netId, gave, 1, 0x5f4, 0);
        return;
      }
      if (r == -0x406) {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 2, 0);
        cm_SendExSetHE(-1, e);
        txt_Format(gave, TXT_WERBUNG_PARTNER_GEFAENGNIS, b->id);
        he_Notice(a->netId, a->netId, gave, 1, 0x5f4, 0);
        return;
      }
      if (r == -0x400 || r == -0x401 || r == -0x402) {
        e->end = ai_Clock;
        break;
      }
      if (r == -0x403) {
        if (AICHAR_IS_HUMAN(a->kind)) {
          AICHAR *c1, *c2;
          char line[0x200];

          c1 = gm_FindChar(b->relatives[1]);
          c2 = gm_FindChar(b->relatives[0]);
          if (c1 != 0 && c1->lifeState > 0 && b->kind != AICHAR_COMPUTER) {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, c1->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB + 1, b->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2 + 1, c2->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, c1->id);
          } else {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, b->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2);
            txt_Format(line + strlen(line), TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2 + 1, c2->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, b->id);
          }
          he_Notice(a->netId, a->netId, line, 1, 0x5f4, 0);
        }
        e->end = ai_Clock;
        break;
      }
      if (r == 0) {
        if (AICHAR_IS_HUMAN(a->kind)) {
          AICHAR *c1;
          char line[0x200];

          c1 = gm_FindChar(b->relatives[1]);
          if (c1 != 0 && c1->lifeState > 0 && b->kind != AICHAR_COMPUTER) {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, c1->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND1);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB + 1, b->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND1 + 1);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, c1->id);
          } else {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, b->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND1);
            txt_Format(line + strlen(line), TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND1 + 1);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, b->id);
          }
          he_Notice(a->netId, a->netId, line, 1, 0x5f4, 0);
        }
        e->end = ai_Clock;
        break;
      }
      if (r == 1) {
        e->courtship.rounds = (char)ai_CourtshipRounds(e->courtship.suitor, e->courtship.courted);
        e->courtship.round++;
      }
      if (e->courtship.round >= e->courtship.rounds) {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 2, 0);
        cm_SendExSetHE(1, e);
        return;
      }
      if (AICHAR_IS_HUMAN(a->kind)) {
        char line[0x200];

        txt_Format(line, TXT_PA_WERBUNG_EVENT_WERBUNG);
        txt_Format(line + strlen(line), TXT_PA_WERBUNG_EVENT_WERBUNG + 1, b->id,
                   TXT_QUARTAL, e->courtship.rounds - e->courtship.round, TXT_QUARTAL);
        he_Notice(a->netId, a->netId, line, 0, 0x5f4, 0);
      } else if (a->kind == AICHAR_COMPUTER) {
        e->courtship.round += (char)util_Random(2) + 1;
      } else if ((short)util_Random(4) == 0) {
        e->courtship.round++;
      }
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0x18, 0, 0);
      e->end.hour = 8;
      e->courtship.drawn = 1;
      he_DrawPairPicks(e, a, b);
      cm_SendExSetHE(0, e);
      return;
    case 1:
      cm_BeginGroup("werbung");
      cm_BeginFieldBlock(b, b->netId);
      cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, relatives[0]), &a->netId); /* b->relatives[0] = a->netId */
      cm_AddFieldDelta(2, 1, AI_FIELD(AICHAR, familyId), &a->familyId);  /* b->familyId = a->familyId */
      cm_SendFieldDeltas();
      cm_BeginFieldBlock(a, a->netId);
      cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, relatives[0]), &b->netId); /* a->relatives[0] = b->netId */
      cm_SendFieldDeltas();
      cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_COURTING, 0);
      cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_COURTING, 0);
      cm_EndGroup("werbung");
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 1, 0);
      cm_SendExSetHE(5, e);
      return;
    case 5:
      /* each other's relatives[0]: the original tests both, bitwise (and edx, eax; test dl, 1) */
      if (!((a->relatives[0] == (int)b->netId) & (b->relatives[0] == (int)a->netId) &
            1)) {
        if (AICHAR_IS_HUMAN(a->kind)) {
          AICHAR *c1, *c2;
          char line[0x200];

          c1 = gm_FindChar(b->relatives[1]);
          c2 = gm_FindChar(b->relatives[0]);
          if (c1 != 0 && c1->lifeState > 0 && b->kind != AICHAR_COMPUTER) {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, c1->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB + 1, b->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2 + 1, c2->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, c1->id);
          } else {
            txt_Format(line, TXT_PA_WERBUNG_EVENT_ABLEHNUNG, b->id, a->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2);
            txt_Format(line + strlen(line), TXT_PA_WERBUNG_EVENT_ABLEHNUNG_SUB,
                       b->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_GRUND2 + 1, c2->id);
            txt_Format(line + strlen(line),
                       TXT_PA_WERBUNG_EVENT_ABLEHNUNG_WEITER, b->id);
          }
          he_Notice(a->netId, a->netId, line, 1, 0x5f4, 0);
        }
        e->end = ai_Clock;
        break;
      }
      {
        AICHAR *who, *host;
        AIBLD *yard;
        GVENTRY *entry;
        CMPARTY party;

        cm_SendRelations(a->netId, b->netId, 0x7f - ai_Opinions[a->id][b->id],
                         1);
        cm_SendRelations(b->netId, a->netId, 0x7f - ai_Opinions[b->id][a->id],
                         1);
        if (AICHAR_IS_HUMAN(a->kind) || a->kind == AICHAR_COMPUTER) {
          who = a;
          if (a->sex != 1)
            who = b;
          txt_Format(news, TXT_PA_WERBUNG_EVENT_ZUSAGE, b->id);
          he_Notice(a->netId, a->netId, news, 0, 0x5f4, 0);
          cm_SendFloatDelta(who->netId, AI_FIELD(AICHAR, pregnancy), 1.1f - who->pregnancy);
        }
        if (gv_FindReservedEntry(b, &yard, &entry) != 0)
          gv_OrderSetGraveHolder(0, yard, entry->size, gv_EntryIndex(gv_Yard(yard), entry));
        MEM_ZERO(&party, sizeof(party));
        party.members[0] = a->netId;
        party.members[1] = b->netId;
        host = ai_HomePlayer(a);
        party.host = host != 0 ? host->netId : -1;
        party.kind = 6;
        party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_AT_BUILDING | CM_PARTYF_HOST_RUNS;
        party.targetId = -1;
        party.used = 2;
        party.time = ai_Clock;
        gm_AddTime(&party.time, 2, 0, 0);
        party.time.min = 0;
        if (party.time.hour > 0x16) {
          party.time.year++;
          party.time.hour = 0xb;
        } else if (party.time.hour < 7) {
          party.time.hour = 0xb;
        }
        e->end = party.time;
        e->courtship.done = 1;
        cm_SendExSetHE(4, e);
        cm_SendNewParty(&party);
        return;
      }
    case 4:
      gm_AddTime(&e->end, 0, 2, 0);
      cm_SendExSetHE(-1, e);
      return;
    default:
      return;
    }
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
  }
}
/* 0x5455e0, the alloc handler of the random-message event 0x42 (ai_PostRandomMessages wraps a random message in
   it): the due clock is now at a random hour 10 .. 19, minute 0 .. 0x3a and second 0 */

void he_AllocRandomMessage(HEEVENT *e) {

  e->end = ai_Clock;
  e->end.hour = (short)(util_Random(10) + 10);
  e->end.min = util_Random(0x3b);
  e->end.sec = 0;
}
/* 0x545640, the run handler of the random-message event 0x42: runs the message it wraps (HEEVENT.randomMessage at
   0xac) unless the event is cancelled (stage -2), then frees the event record */
void he_RunRandomMessage(HEEVENT *e) {

  /* the port's: a human who left the game gets no more of his own events (he.c he_MakeHumanEvents) */
  if (e->stage != -2 && e->charId != AI_NO_CHAR && !ai_HumanLeft(&ai_Chars[e->charId]))
    ai_RunMessage(&e->randomMessage);
  he_FreeEvent(e);
}
/* 0x545670, a Ghidra miss (disassembled): the alloc handler of the patrol event 0x43, once it is started (opts bit
   4 clear): the start clock is now; of the buildings of kind 6 (gm_BuildQuery 1, 6) up to 8 with a scene object,
   other than the target and the start and not of type 0x47, within 950 of the target's object are collected, and
   up to four of them in a random order (gm_Shuffled) become its way (patrol.way, -1 the rest); prints the
   "STREIFE_INIT" line (not shown), its first step is due in a second, and it is posted with key 0.
   The port's: a shared kind (he_errand.h), its alloc in the events' region on every machine: the way drawn from the
   events' stream and set as a patrol step in place (pcmd.h sim_PatrolStepHere). Without a building near the target
   the way is all -1 and the patrol stays at it: the original kept its message's words there, 0 from a computer's,
   a way through building 0 */
void he_AllocPatrol(HEEVENT *e) {
  AIBLD *target, *b;
  D3OBJECT *p, *q;
  int cand[8];
  int pick[8];
  int way[4];
  char buf[0x100];
  int n = 0;
  int k;
  float dx, dy, dz, dist;

  e->start = ai_Clock;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 0, 1);
  e->patrol.step = 0;
  e->patrol.round = 0;
  e->patrol.wait = HE_WATCH_FREE;
  memset(cand, -1, sizeof(cand));
  target = gm_BuildQuery(1, 1, e->patrol.target);
  /* the port's: fixes the original's target and its scene object, read without a test (0x5456f7; 0x545709,
     0x54570f): a watch whose target is gone by its message's arrival, or has no scene object (the transport
     buildings, one under construction), ends at its first run, which frees it as its other ends (he_FreePatrol) */
  if (target == 0 || AI_BLD_VIEW(target)->object == 0) {
    e->stage = HE_STAGE_ENDED;
    return;
  }
  for (b = gm_BuildQuery(1, 6); b != 0; b = gm_BuildNext()) {
    if (n >= 8)
      break;
    p = AI_BLD_VIEW(b)->object;
    if (p != 0 && b->id != target->id && b->id != e->patrol.start &&
        b->type != gb_KONTOR) {
      q = AI_BLD_VIEW(target)->object;
      dx = p->pos.x - q->pos.x;
      dy = p->pos.y - q->pos.y;
      dz = p->pos.z - q->pos.z;
      dist = (float)sqrt(dx * dx + dy * dy + dz * dz);
      if (dist <= 950.0f)
        cand[n++] = b->id;
    }
  }
  memset(way, -1, sizeof(way));
  if (n != 0) {
    gm_Shuffled((unsigned char)n, pick);
    for (k = 0; k < n && k < 4; k++)
      way[k] = cand[pick[k]];
  }
  sim_PatrolStepHere(e, HE_PATROL_SET_WAY, 0, 0, 0, 0, 0, 0, 0, way);
  sprintf(buf, "STREIFE_INIT: Target: %i, Way: %i, %i, %i, %i, Start: %i",
          e->patrol.target, e->patrol.way[0], e->patrol.way[1], e->patrol.way[2],
          e->patrol.way[3], e->patrol.start);
}

/* the port's: he_RunPatrol's post of the next stage, due mins minutes from now, the guards of drop (bit k:
   patrol.guards[k]) dropped and the parts of more (HE_PATROL_SET_STEP / _ROUND) set, as a patrol step in place */
static void he_PostPatrol(HEEVENT *e, int stage, int mins, int drop, int more, int step, int round) {
  sim_PatrolStepHere(e, HE_PATROL_SET_STAGE | HE_PATROL_SET_END | more, stage, 0, mins, 0, step, round, drop, 0);
}

/* the port's: fixes the original's patrol, which put its guards on the job (sv_MoveToGroup at 0x545a45, 0x545c10,
   0x545f5a) and freed itself (0x545862, 0x545885, 0x545a74) without taking them off it: they stayed busy for their
   master (ai.c ai_CalcMeisterWache counts the guards without a job) until something else moved them. They leave it as
   the other events' members do (he_errand.h he_ErrandFreeCrew) */
static void he_FreePatrol(HEEVENT *e) { he_ErrandFreeCrew(e); }

/* 0x545840, a Ghidra miss (disassembled): the run handler of the patrol event 0x43 (he_AllocPatrol); each stage
   posts the next one with cm_SendExSetHE, due after gm_AddTime (hours, minutes, seconds). While none of the four
   patrol.guards is found the event is put off a minute and ends (-1). Stage -2 runs stage 1 once and frees the event;
   a set patrol.wait enters stage 0x400. Stage 0 sends the guards with a scene character to the target building
   ("Streife"; "GOTO_TARGET: %i", not shown; the others are dropped) -> 2; stage 2 / 0x400 wait while a guard's
   scene character has actions queued (0x400 looks every 4 minutes and clears patrol.wait) -> 3; stage 3 sends them
   to the next way point (patrol.step) with a random gesture ("gestik/..." once or twice; "GOTO_NEXT: %i") -> 2, past
   the last one counts patrol.round and starts at the target again -> 0, and 8 hours (0x1e0 minutes) after the start
   turns home -> 1; stage 1 sends them to the start building's object 0x146 and pays the event's character for
   each guard 3 .. 6 rolls of random(v * (v + 1)) + 2v, v = skills[2] / 42 + 1 (gm_PlayerFactor of the sum: the news
   0x1a6a and cm_SendMoveGoods; "GOTO_START: %i") -> -1, the end; a building not found ends it as well.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, each post a patrol step in place (pcmd.h sim_PatrolStepHere, he_PostPatrol), its sends in place, its news
   a notice. An attack binds it in place (he_c.c he_WatchCatchesHere). A watch at stage -2 is freed in the same run,
   also bound or without guards */
void he_RunPatrol(HEEVENT *e) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  char line[0x40];
  char text[0x200];
  int i, k, v, pay, stage;
  int gone = 0, leaving = 0, paid, sum, drop = 0;

  if (e->stage == -1) {
    he_FreePatrol(e);
    return;
  }
  if (e->stage == -2)
    leaving = 1;
  for (i = 0; i < 4; i++) {
    if (gm_FindChar(e->patrol.guards[i]) != 0)
      break;
    gone++;
  }
  if (gone == 4) {
    if (leaving) {
      he_FreePatrol(e);
      return;
    }
    sim_PatrolStepHere(e, HE_PATROL_SET_STAGE | HE_PATROL_SET_END, HE_STAGE_ENDED, 1, 1, 0, 0, 0, 0, 0);
    return;
  }
  stage = e->stage;
  if (leaving)
    stage = HE_PATROL_HOME;
  else if (e->patrol.wait != HE_WATCH_FREE)
    stage = HE_PATROL_BOUND;
  switch (stage) {
  case HE_PATROL_TARGET:
    b = gm_BuildQuery(1, 1, e->patrol.target);
    if (b == 0) {
      he_PostPatrol(e, HE_STAGE_ENDED, 1, 0, 0, 0, 0);
      return;
    }
    for (i = 0; i < 4; i++) {
      if (e->patrol.guards[i] == -1)
        continue;
      c = gm_FindChar(e->patrol.guards[i]);
      if (c != 0 && AI_SCENE(c) != 0) {
        he_ErrandJoin(e, c);
        cm_SendChrStop(e->patrol.guards[i]);
        cm_SendChrGotoBuilding(e->patrol.guards[i], b->id, -1, 0, 1, "Streife");
      } else {
        drop |= 1 << i;
      }
    }
    sprintf(line, "GOTO_TARGET: %i", b->id);
    he_PostPatrol(e, HE_PATROL_WALKING, 2, drop, 0, 0, 0);
    return;
  case HE_PATROL_HOME:
    b = gm_BuildQuery(1, 1, e->patrol.start);
    if (b == 0) {
      if (leaving)
        he_FreePatrol(e);
      else
        he_PostPatrol(e, HE_STAGE_ENDED, 1, 0, 0, 0, 0);
      return;
    }
    o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_STADTWACHE_WACHZIMMER);
    paid = 0;
    sum = 0;
    for (i = 0; i < 4; i++) {
      if (e->patrol.guards[i] == -1)
        continue;
      c = gm_FindChar(e->patrol.guards[i]);
      if (c != 0 && AI_SCENE(c) != 0) {
        v = (int)((float)c->skills[AI_SKILL_STEALTH] * 0.023809524f + 1.0f);
        for (k = util_Random(4) + 3; k > 0; k--)
          sum += util_Random((v + 1) * v) + v * 2;
        paid++;
        cm_SendChrStop(e->patrol.guards[i]);
        /* the port's: fixes the original's guard room, read without a test (0x545a27; its query 0x54593f): a
           start building without one sends nobody home, and the watch ends as with it */
        if (o != 0)
          cm_SendChrGotoBuilding(e->patrol.guards[i], b->id, o->objId, 0, 0, "Streife");
        he_ErrandJoin(e, c);
      } else {
        drop |= 1 << i;
      }
    }
    if (leaving) {
      he_FreePatrol(e);
      return;
    }
    if (paid != 0) {
      pay = gm_PlayerFactor(sum, ai_TownSlot);
      txt_Format(text, TXT_MN_STADTWACHE_STREIFE_ENDE, pay);
      he_NoticeQuickjump(ai_Chars[e->charId].netId, -1, text, 0, 0x5ec, b->id, -1, 0, (char *)0);
      cm_SendMoveGoods(ai_Chars[e->charId].netId, -1, ai_TownSlot, pay);
    }
    he_PostPatrol(e, HE_STAGE_ENDED, 2, drop, 0, 0, 0);
    sprintf(line, "GOTO_START: %i", b->id);
    return;
  case HE_PATROL_WALKING:
    for (i = 0; i < 4; i++) {
      if (e->patrol.guards[i] != -1 &&
          (c = gm_FindChar(e->patrol.guards[i])) != 0 && AI_SCENE(c) != 0 &&
          AI_SCENE(c)->actions != 0)
        return;
    }
    he_PostPatrol(e, HE_PATROL_NEXT, 2, 0, 0, 0, 0);
    return;
  case HE_PATROL_BOUND:
    for (i = 0; i < 4; i++) {
      if (e->patrol.guards[i] != -1 &&
          (c = gm_FindChar(e->patrol.guards[i])) != 0 && AI_SCENE(c) != 0 &&
          AI_SCENE(c)->actions != 0) {
        sim_PatrolStepHere(e, HE_PATROL_SET_END, 0, 1, 4, 0, 0, 0, 0, 0);
        return;
      }
    }
    he_PostPatrol(e, HE_PATROL_NEXT, 2, 0, HE_PATROL_SET_RELEASE, 0, 0);
    return;
  case HE_PATROL_NEXT:
    if (e->patrol.step <= 3 && e->patrol.way[e->patrol.step] != -1) {
      if (gm_MinutesBetween(&e->start, &ai_Clock) > 0x1e0) {
        he_PostPatrol(e, HE_PATROL_HOME, 2, 0, 0, 0, 0);
        return;
      }
      b = gm_BuildQuery(1, 1, e->patrol.way[e->patrol.step]);
      if (b == 0) {
        he_PostPatrol(e, HE_PATROL_HOME, 2, 0, HE_PATROL_SET_STEP, e->patrol.step + 1, 0);
        return;
      }
      for (i = 0; i < 4; i++) {
        if (e->patrol.guards[i] == -1)
          continue;
        c = gm_FindChar(e->patrol.guards[i]);
        if (c != 0 && AI_SCENE(c) != 0) {
          char gestures[3][0x20] = {"gestik/kopf_kratzen",
                                    "gestik/durch_haar_fahr",
                                    "gestik/kinn_kratzen"};

          he_ErrandJoin(e, c);
          cm_SendChrStop(e->patrol.guards[i]);
          cm_SendChrGotoBuilding(e->patrol.guards[i], b->id, -1, 0, 1,
                                 "Streife");
          k = util_Random(2) + 1;
          cm_SendChrAnim(e->patrol.guards[i], gestures[util_Random(3)], k);
        } else {
          drop |= 1 << i;
        }
      }
      he_PostPatrol(e, HE_PATROL_WALKING, 2, drop, HE_PATROL_SET_STEP, e->patrol.step + 1, 0);
      sprintf(line, "GOTO_NEXT: %i", b->id);
      return;
    }
    if (gm_MinutesBetween(&e->start, &ai_Clock) > 0x1e0) {
      he_PostPatrol(e, HE_PATROL_HOME, 2, 0, 0, 0, 0);
      return;
    }
    he_PostPatrol(e, HE_PATROL_TARGET, 2, 0, HE_PATROL_SET_STEP | HE_PATROL_SET_ROUND, 0,
                  (unsigned char)(e->patrol.round + 1));
    return;
  }
}
/* 0x546100, the alloc handler of the raid event 0x44 ("Razzia", its run handler he_RunRaid): on its active copy,
   when its target building (gm_BuildQuery kind 1) is gone, it posts the event's end in a second; either way it then
   posts the stage 0 in a second, the post that counts. The port's: a shared kind (he_errand.h), its alloc in the
   events' region on every machine, its posts in place */

void he_AllocRaid(HEEVENT *e) {

  if (gm_BuildQuery(1, 1, e->raid.target) == 0) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 0, 1);
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x5461c0, a Ghidra miss (disassembled): the run handler of the raid event 0x44 ("Razzia"; the raiders are ids[],
   the buildings raid.target / raid.start). It waits for the event's cm send slot (exSlot); stage -2 (left) runs
   stage 1 once and frees the event. Stage 0 sends the raiders to the target ("Razzia"; the others are dropped) -> 2,
   while the target has an owner, else the event ends (-1, as when a building is not found); stage 2 waits until no
   raider's scene character has actions queued -> 3; stage 3 rolls random(0x4b) + 100 * the start building's spy
   report on the target (its object 0xca: (100 + reportKnow) / 100, 5 with gm_AllowAll) against 125 * (1 + 0.01 *
   gm_BuildingSkill(target, 5, 1)): above it a fight party of kind 3 (CMPARTY.raid: the target's living
   people against the raiders, half an hour on) is posted -> 4, but with no defender or no raider the target
   is looted (cm_LootStock, the news 0x1c54 / 0x1c55 to the players among owner and raider) -> 1; not above it
   the raid fails (the news 0x114b with the start building's fight role, 0x1c56 to a player owner) -> -1;
   stage 4 waits for the party's slot and keeps its id -> 5, stage 5 until the party is over -> 1; stage 1
   (only with opts 2) sends the living raiders back to the start building's object 0x146 -> -1; stage -1
   sends them to its main room and frees the event. The opts tests of the stages 0 and 2 are
   @original `(opts == 0) & 2`, never true.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine as the active copy ran it:
   its draws from the events' stream, its sends in place, the party too, whose id it keeps in the run that made it
   (stage 4 takes it at once); its news are notices. The party's host is the human of the first index still playing
   (ai_FirstHomePlayer), where the original's was its machine's player, as the attack's (he_c.c he_RunAttack) */
void he_RunRaid(HEEVENT *e) {
  AIBLD *b, *home;
  AICHAR *c, *raider, *host;
  AIOBJ *o;
  CMPARTY party, *made;
  char text[0x800];
  int i, n, k, loot, role;
  float chance = 1.0f, defence;
  int leaving = 0, idle;

  if (e->stage == -2) {
    leaving = 1;
    e->stage = 1;
  }
  switch (e->stage) {
  case 0:
    if ((e->opts == 0) & 2)
      return;
    b = gm_BuildQuery(1, 1, e->raid.target);
    if (b == 0 || b->owner == 0xffff) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    for (i = 0; i < 8; i++) {
      if (e->ids[i] == -1)
        continue;
      c = gm_FindChar(e->ids[i]);
      if (c != 0) {
        sv_MoveToGroup(b, 0, c->id, e);
        cm_SendChrStop(e->ids[i]);
        cm_SendChrGotoBuilding(e->ids[i], b->id, -1, 0, 0, "Razzia");
      } else {
        e->ids[i] = -1;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 1:
    home = gm_BuildQuery(1, 1, e->raid.start);
    /* the port's: fixes the original's guard room, read without a test (0x5463ed): without it the raid ends as
       without its start building */
    o = home != 0 ? gm_Query(AI_BLD_OBJECTS(home), 1, 0, ob_STADTWACHE_WACHZIMMER) : 0;
    if (o == 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    for (i = 0; i < 8; i++) {
      if (e->ids[i] == -1)
        continue;
      c = gm_FindChar(e->ids[i]);
      if (c != 0 && c->lifeState > 0) {
        cm_SendChrStop(e->ids[i]);
        cm_SendChrGotoBuilding(e->ids[i], home->id, o->objId, 0, 0, "Razzia");
        sv_MoveToGroup(home, 0, c->id, e);
      } else {
        e->ids[i] = -1;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    if (leaving) {
      he_FreeEvent(e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  case 2:
    if ((e->opts == 0) & 2)
      return;
    idle = 1;
    /* the port's: fixes the original's scene character, read without a test (0x5464b4): a raider without one is
       idle, as the attack's (he_c.c he_RunAttack) */
    for (i = 0; i < 8; i++) {
      if (e->ids[i] != -1 && (c = gm_FindChar(e->ids[i])) != 0 &&
          AI_SCENE(c) != 0 && AI_SCENE(c)->actions != 0) {
        idle = 0;
        break;
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    if (idle)
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
    else
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 3:
    b = gm_BuildQuery(1, 1, e->raid.target);
    home = gm_BuildQuery(1, 1, e->raid.start);
    /* the port's: fixes the original's stage 3, which read the target (0x546567) and the start building (0x5465c3)
       without a test: without its start building the raid is freed, as its end could send the raiders nowhere;
       without its target or the target's owner it ends, as at stage 0 */
    if (home == 0) {
      he_ErrandFreeCrew(e);
      return;
    }
    if (b == 0 || b->owner == 0xffff) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    c = &ai_Chars[b->owner];
    raider = &ai_Chars[e->charId];
    defence = (float)(gm_BuildingSkill(b, 5, 1) * 0.01 + 1.0);
    o = gm_Query(AI_BLD_OBJECTS(home), 1, 0, ob_WEIHPLAKETTE_1);
    for (; o != 0; o = gm_QueryNext())
      if (o->report.bld == b->id)
        break;
    if (o != 0)
      chance = (float)((o->report.know + 100.0) * 0.01);
    if (gm_AllowAll != 0)
      chance = 5.0f;
    if ((float)util_Random(0x4b) + chance * 100.0f > defence * 125.0f) {
      memset(&party, 0, sizeof(party));
      party.kind = 3;
      party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
      party.targetId = b->id;
      party.host = (host = ai_FirstHomePlayer()) != 0 ? host->netId : -1;
      party.used = 2;
      party.fight.flags = CM_FIGHT_ASSAULT;
      party.members[0] = raider->netId;
      party.members[1] = c->netId;
      for (i = 0; i < 16; i++) {
        party.fight.attackers[i] = -1;
        party.fight.defenders[i] = -1;
      }
      n = 0;
      for (i = 0; i < 768 && n < 16 && n < 6; i++) {
        if (ai_Chars[i].lifeState != 0 && ai_BuildingOf(ai_Chars[i].workplace) == b) {
          party.fight.defenders[n] = ai_Chars[i].netId;
          n++;
        }
      }
      for (i = 0; i < 3; i++)
        party.fight.carts[i] = -1;
      home = gm_BuildQuery(1, 1, e->raid.start);
      party.fight.attackerBld = home->id;
      k = 0;
      for (i = 0; i < 8 && k < 6; i++) {
        if (e->ids[i] != -1) {
          party.fight.attackers[k] = e->ids[i];
          k++;
        }
      }
      if (k != 0 && n != 0) {
        party.time = ai_Clock;
        gm_AddTime(&party.time, 0, 0x1e, 0);
        made = (CMPARTY *)cm_GetSlotValue(cm_SendNewParty(&party));
        e->raid.party = made != 0 ? made->id : -1;
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 0, 1);
        e->stage = 4;
        return;
      }
    } else {
      role = cm_FightRole(gm_BuildQuery(1, 1, e->raid.start)) +
             TXT_K_ALLGEMEIN_ORGAS;
      txt_Format(text, TXT_K_B2B_EVENT_ANGREIFER_TARNUNG_NICHT_DURCHSCHAUT,
                 role, b->owner, b, role);
      he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x5f0, (char *)0);
      if (AICHAR_IS_HUMAN(ai_Chars[b->owner].kind)) {
        txt_Format(text, TXT_NEV_KAMPF_TARNUNG, b);
        he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
      }
      e->stage = -1;
      return;
    }
    home = gm_BuildQuery(1, 1, e->raid.start);
    b = gm_BuildQuery(1, 1, e->raid.target);
    loot = cm_LootStock(b, home, &ai_Chars[e->charId], &ai_Chars[b->owner]);
    if (AICHAR_IS_HUMAN(ai_Chars[b->owner].kind)) {
      txt_Format(text, TXT_NEV_KAMPF_UEBERFALL_KEINE_SOELDNER_OPFER, b, loot);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, text, 0, 0x5f0, b->id, -1, 0, (char *)0);
    }
    if (AICHAR_IS_HUMAN(ai_Chars[e->charId].kind)) {
      txt_Format(text, TXT_NEV_KAMPF_UEBERFALL_KEINE_SOELDNER_TAETER, b->owner,
                 b, loot);
      he_Notice(ai_Chars[e->charId].netId, -1, text, 0, 0x5f0, (char *)0);
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    e->stage = 1;
    return;
  case 4:
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 1, 0);
    e->stage = 5;
    return;
  case 5:
    if (cm_PartyById(e->raid.party) != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      return;
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 0, 1);
    e->stage = 1;
    return;
  case -1:
    home = gm_BuildQuery(1, 1, e->raid.start);
    /* the port's: fixes the original's end, which read the start building (0x546b8c, 0x546bc8) and its main room
       (0x546bd2) without a test: without the building the raiders leave the job where they stand, without the room
       they are not sent */
    if (home == 0) {
      he_ErrandFreeCrew(e);
      return;
    }
    o = gm_GetGebaeudeHauptraum(home);
    for (i = 0; i < 8; i++) {
      if (e->ids[i] != -1 && (c = gm_FindChar(e->ids[i])) != 0) {
        cm_SendChrStop(e->ids[i]);
        if (o != 0)
          cm_SendChrGotoBuilding(e->ids[i], home->id, o->objId, 0, 0, "Razzia");
        sv_MoveToGroup(home, 0, c->id, 0);
      }
    }
    he_FreeEvent(e);
    return;
  }
}

/* 0x546c40, a Ghidra miss (disassembled): the alloc handler of the fight event 0x45 between the blackmailer (a) and the
   victim (b), its run handler 0x546ef0 the end: the event is due from now, stage 2. Unless it is started (opts 2)
   nothing more; with a or b gone, a already blackmailing (AI_STANDING_BLACKMAILER) or b already blackmailed
   (AI_STANDING_BLACKMAILED) it ends in two minutes. With +0xb4 set (interrogation) it runs a day and a player b hears
   the news 0x1e18 (code -4); else it runs four days, a player b hears 0x1d5b, a is accused of the crime 0x16 against b
   (at a's home, else b's: gv_Accuse), b's opinion of a rises by 0x34, up to three crimes of b whose evidence a holds
   are dropped (gv_HeldCrimeIdsOf in a random order, cm_SendDropEvidence), a player a counts the mission event 0xb, code
   -2. Both get their flag (the record's marks) and cm_SendApDelta(a, code). The port's: a shared kind, its alloc in the
   events' region on every machine, where the original's active copy alone ran it: its draws from the events' stream,
   its sends and posts in place, its news notices; a human a counts the mission event, where the active copy counted its
   own player */
void he_AllocBlackmail(HEEVENT *e) {
  AICHAR *a, *b;
  char text[0x100];
  int pick[16];
  int crimes[32];
  int code, place, n, i;
  AIBLD *home;

  e->end = ai_Clock;
  e->stage = 2;
  a = gm_FindChar(e->blackmail.blackmailer);
  b = gm_FindChar(e->blackmail.victim);
  if (a == 0 || (a->standing & AI_STANDING_BLACKMAILER) != 0 || b == 0 ||
      (b->standing & AI_STANDING_BLACKMAILED) != 0) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  if (e->blackmail.interrogation != 0) {
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.min = 0;
    if (AICHAR_IS_HUMAN(b->kind)) {
      txt_Format(text, TXT_PA_STADTRAT_EINFLUSS_EVENT_OPFER, a->id);
      he_Notice(b->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_NEU_04");
    }
    code = -4;
  } else {
    gm_AddTime(&e->end, 0x60, 0, 0);
    e->end.min = 0;
    code = -2;
    if (AICHAR_IS_HUMAN(b->kind)) {
      txt_Format(text, TXT_PA_ERPRESSUNG_EVENT_ERPRESST, a->id, a->id);
      he_Notice(b->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_HS_21");
    }
    place = -1;
    home = ai_BuildingOf(a->residence);
    if (home != 0)
      place = home->id;
    else {
      home = ai_BuildingOf(b->residence);
      if (home != 0)
        place = home->id;
    }
    gv_Accuse(0x16, 1, a->netId, b->netId, place);
    cm_SendRelations(a->netId, b->netId, 0x34, 1);
    n = gv_HeldCrimeIdsOf(b->netId, crimes, a->id);
    gm_Shuffled(n < 0x10 ? n : 0x10, pick);
    for (i = 0; i < 3 && n != 0; i++, n--)
      cm_SendDropEvidence(crimes[pick[i]], a->netId, 0);
    if (AICHAR_IS_HUMAN(a->kind))
      ai_CountMissionEvent(a, 0xb);
  }
  cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_BLACKMAILER, 0);
  cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_BLACKMAILED, 0);
  e->blackmail.marks = 1;
  cm_SendApDelta(a->netId, code);
}
/* the partners of the blackmail e lose their marks (AI_STANDING_BLACKMAILER / _BLACKMAILED), if e set them and has not
   cleared them yet. Fixes the original's bug: its end (0x5470fa) cleared them even when e was refused because a partner
   was marked already, which took the marks of the blackmail still running */
static void he_ClearBlackmailMarks(HEEVENT *e) {
  AICHAR *a, *b;

  if (e->blackmail.marks == 0)
    return;
  e->blackmail.marks = 0;
  a = gm_FindChar(e->blackmail.blackmailer);
  if (a != 0)
    cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_BLACKMAILER);
  b = gm_FindChar(e->blackmail.victim);
  if (b != 0)
    cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_BLACKMAILED);
}
/* the running blackmail 0x45 whose blackmailer is the character netId, 0 none. Fixes the original's bug:
   its partner lookups (the AI's 0x4a9a47, 0x4a9ff2, 0x4aa167, 0x4aa484, the privileges panel's 0x5c878e) took the
   first record naming him, which may be one refused in the two minutes before it is freed, and so named the wrong
   partner while his blackmail ran */
HEEVENT *he_BlackmailOf(int netId) {
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_ERPRESSUNG); e != 0; e = he_NextEvent()) {
    if (e->blackmail.blackmailer == netId && e->blackmail.marks != 0)
      return e;
  }
  return 0;
}
/* 0x546ef0, a Ghidra miss (disassembled): the run handler of the fight event 0x45 (he_AllocBlackmail): at stage 2
   (started, opts 2) both fighters lose their flag (AI_STANDING_BLACKMAILER / _BLACKMAILED, he_ClearBlackmailMarks);
   with both found the outcome interrogation tells: 1 / 2 a player victim (b) hears the news 0x1e19 / 0x1e20, else b's
   opinion of a drops by 0x68 and b hears 0x1d5d, a player a hears 0x1d5c; the event ends in two minutes. Stage -1 / -2
   (left) clears the flags (those the record still holds) and frees the event. The port's: a shared kind, run in the
   events' region on every machine: its sends and posts in place, its news notices */
void he_RunBlackmail(HEEVENT *e) {
  AICHAR *a, *b;
  char text[0x100];

  switch (e->stage) {
  case 2:
    he_ClearBlackmailMarks(e);
    a = gm_FindChar(e->blackmail.blackmailer);
    b = gm_FindChar(e->blackmail.victim);
    if (a != 0 && b != 0) {
      if (e->blackmail.interrogation == 1) {
        if (AICHAR_IS_HUMAN(b->kind)) {
          txt_Format(text, TXT_PA_STADTRAT_EINFLUSS_EVENT_OPFER + 1, a->id);
          he_Notice(b->netId, -1, text, 0, 0x5fb, (char *)0);
        }
      } else if (e->blackmail.interrogation == 2) {
        if (AICHAR_IS_HUMAN(b->kind)) {
          txt_Format(text, TXT_PA_KIRCHE_EINFLUSS_EVENT_OPFER + 1, a->id);
          he_Notice(b->netId, -1, text, 0, 0x5fb, (char *)0);
        }
      } else {
        cm_SendRelations(a->netId, b->netId, -0x68, 1);
        if (AICHAR_IS_HUMAN(b->kind)) {
          txt_Format(text, TXT_PA_ERPRESSUNG_EVENT_OPFER_ERPRESSUNG_BEENDET,
                     a->id);
          he_Notice(b->netId, b->netId, text, 0, 0x5fb, (char *)0);
        }
        /* fixes the original's bug: the news went to b (0x54708e), so a never heard it */
        if (AICHAR_IS_HUMAN(a->kind)) {
          txt_Format(text, TXT_PA_ERPRESSUNG_EVENT_TAETER_ERPRESSUNG_BEENDET,
                     b->id);
          he_Notice(a->netId, a->netId, text, 0, 0x5fb, (char *)0);
        }
      }
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  case -1:
  case -2:
    he_ClearBlackmailMarks(e);
    he_FreeEvent(e);
    return;
  }
}
/* 0x547170, the alloc handler of the duel challenge event 0x46 (its run handler he_RunDuelChallenge): the start and
   the due clock are now, the event runs two units later. The port's: in the events' region on every machine, the
   challenged asked for those two hours (he.h HE_QUESTION_ASKING), as the original's window waited from its opening */

void he_AllocDuelChallenge(HEEVENT *e) {

  e->start = ai_Clock;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 2, 0, 0);
  he_AskQuestion(e, 2);
}
/* 0x5471e0, the duel intro: lets both duellists (p2 / p3, 0x4c4a60 flag 0x400) hear the news 0x1d83 / 0x1d82
   (messages 0x5fa / 0x5fb, "_DUELL_INTRO_EVENT_DUELLANTEN_HS_00" for the first) and posts the event (state 2). The
   port's: in the events' region on every machine, its sends and post in place, its news notices */

void he_DuelAccepted(HEEVENT *e, AICHAR *p2, AICHAR *p3) {
  char buf[1024];

  cm_SendSetField(p2->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
  cm_SendSetField(p3->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
  e->insult.marks = 1;
  if (AICHAR_IS_HUMAN(p2->kind)) {
    txt_Format(buf, TXT_PA_BELEIDIGUNG_EVENT_TAETER_JA, p3->id, &e->end,
               p3->id);
    he_Notice(p2->netId, p2->netId, buf, 0, 0x5fa,
              "_DUELL_INTRO_EVENT_DUELLANTEN_HS_00");
  }
  if (AICHAR_IS_HUMAN(p3->kind)) {
    txt_Format(buf, TXT_PA_BELEIDIGUNG_OPFER_JA, p2->id, &e->end, p2->id);
    he_Notice(p3->netId, -1, buf, 0, 0x5fb,
              "_DUELL_INTRO_EVENT_DUELLANTEN_HS_00");
  }
  cm_SendExSetHE(2, e);
}

/* the partners of the insult e lose their quarrel marks (AI_STANDING_QUARREL), if e set them and has not cleared them
   yet. Fixes the original's bug: its end (0x547dff) cleared them also after a decline or a refusal, which never set
   them, and so took those of a duel challenge or an insult still running between them */
static void he_ClearInsultMarks(HEEVENT *e) {
  AICHAR *a, *b;

  if (e->insult.marks == 0)
    return;
  e->insult.marks = 0;
  a = gm_FindChar(e->insult.insulter);
  if (a != 0)
    cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_QUARREL);
  b = gm_FindChar(e->insult.insulted);
  if (b != 0)
    cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_QUARREL);
}

/* 0x5472d0, a Ghidra miss (disassembled): the challenge of the insult event ("Special\Beleidigung") is declined
   (the second choice, or no choice in time) by q, challenged by p (the insulter / the insulted of the
   event ev it runs for): a player p hears the news 0x1d81 (0x1d68 + 1 for a q of sex 1) and both lose the flag
   (AI_STANDING_QUARREL, he_ClearInsultMarks); q's district (the district of its office, else a random 1 .. 3) loses
   9 + 8 * p's skill 4 + random(8) of its opinion of q (amt_ChangeDistrictOpinion, district 0 without an office),
   q's opinion of p drops by 0x14, and ev ends now. The port's: in the events' region on every machine, its draws
   from the events' stream, its sends and post in place, its news a notice */
void he_DuelDeclined(HEEVENT *ev, AICHAR *p, AICHAR *q) {
  char text[0x400];
  AMTKIND office;
  AMTOFFICE seat;
  int district = 0, txt;

  if (AICHAR_IS_HUMAN(p->kind)) {
    if (q->sex != 0)
      txt = TXT_PA_BELEIDIGUNG_MENU_SEINENIHREN + 1;
    else
      txt = TXT_PA_BELEIDIGUNG_MENU_SEINENIHREN;
    txt_Format(text, TXT_PA_BELEIDIGUNG_EVENT_TAETER_NEIN, q->id, q->id, txt);
    he_Notice(p->netId, p->netId, text, 0, 0x5fb, (char *)0);
    he_ClearInsultMarks(ev);
  }
  if (q->officeKind != 0) {
    if (amt_FindOffice(q, &office, &seat) != 0)
      district = office.col;
    else
      district = util_Random(3) + 1;
  }
  amt_ChangeDistrictOpinion(
      q, district, -9 - (int)(gm_GetSkill(p, 4) * 8.0f) - util_Random(8));
  cm_SendRelations(p->netId, q->netId, -0x14, 1);
  ev->end = ai_Clock;
  cm_SendExSetHE(-1, ev);
}

/* 0x547430's stage 0, the window of the duel challenge 0x46 (he.h HEWINDOW): "Special\Beleidigung" (news 0x5ec), the
   sound "NeueMessage_s_01" (unless the game state is 2), the heading 0x1d6c, the challenger's special-amount row
   (ai_AmountRowStatus / ai_DrawAmountRow, its control clickable) and the challenge 0x1d6b */
static void he_DuelChallengeWindow(HEEVENT *e) {
  HEEVENT *insult = he_FindEvent(1, 1, e->duelChallenge.insult);
  AICHAR *p = insult != 0 ? gm_FindChar(insult->insult.insulter) : 0;
  LCAMOUNTROW row; /* p's special-amount row */

  if (p == 0)
    return;
  he_OpenEventSlot(e, 0, 0, "Special\\Beleidigung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  if (ai_GameState != 2)
    sb_PlaySample(snd_SystemBank, "NeueMessage_s_01", 1, 0x3f, 0x7f, 0, 0);
  d2_SetForm(he_View(e)->slot->win, 1);
  io_PrintText(TXT_PA_BELEIDIGUNG_FRAGE_OPFER_UEBERSCHRIFT);
  d2_SetForm(he_View(e)->slot->win, 2);
  row.rec = p;
  if (ai_AmountRowStatus(&row) != 0) {
    ai_DrawAmountRow(d2_LastWindowPtr->w / 2 - 0x28, 0, d2_LastWindow, &row);
    d2_Objs_ptr[row.ctl[0]].interactive = 1;
    d2_Objs_ptr[row.ctl[0]].style = 3;
    d2_Objs_ptr[row.ctl[0]].user = row.rec;
  }
  d2_SetForm(he_View(e)->slot->win, 3);
  io_PrintText(TXT_PA_BELEIDIGUNG_FRAGE_OPFER, insult->insult.occasion, p->id, insult->insult.text, p->id);
}

/* 0x547430, a Ghidra miss (disassembled): the run handler of the duel challenge event 0x46 (its alloc handler
   0x547170): insult names the insult event 0x47, its insulter the challenger p, its insulted the challenged q.
   With the stage -1 / -2 or the insult, p or q gone both events end (the slot released, the insult posted -1). Stage 0
   opens the event slot "Special\Beleidigung" (no slot: the event is freed), plays "NeueMessage_s_01" (unless the game
   state is 2), prints the news 0x1d6c, p's special-amount row (ai_AmountRowStatus / ai_DrawAmountRow, its control
   clickable) and the news 0x1d6b; the answer is due in two hours. Stage 1: past that time, or with the second
   choice, q declines (he_DuelDeclined); the first choice accepts (he_DuelAccepted); then the slot is released and
   the event freed.
   The port's: a shared question (he.h HE_QUESTION_ASKING), its window he_DuelChallengeWindow, its click the command
   event_answer; this handler runs in the events' region on every machine: the answer accepts or declines as the
   original's choices did, another click ends it alone, the two hours' end declines */
void he_RunDuelChallenge(HEEVENT *e) {
  HEEVENT *insult;
  AICHAR *q = 0, *p = 0;

  insult = he_FindEvent(1, 1, e->duelChallenge.insult);
  if (insult != 0) {
    q = gm_FindChar(insult->insult.insulted);
    p = gm_FindChar(insult->insult.insulter);
  }
  if (e->stage == -1 || e->stage == -2 || insult == 0 || q == 0 || p == 0) {
    if (insult != 0) {
      insult->end = ai_Clock;
      cm_SendExSetHE(-1, insult);
    }
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case HE_QUESTION_ASKING:
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    he_DuelDeclined(insult, p, q);
    break;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    he_DuelAccepted(insult, p, q);
    break;
  }
  he_FreeEvent(e);
}
/* 0x547750, a Ghidra miss (disassembled): the alloc handler of the insult event 0x47 (its run handler 0x547ba0),
   the insulter a insults b: it is due the next day at 6:30 (no cm slot yet). Once started (opts 2): when
   a or b is gone or already in a quarrel (AI_STANDING_QUARREL) it ends in two minutes, refused. Fixes the original's
   bugs: its quarrel test (0x5477e3) was reached only when a or b was gone (0x5477dd / 0x5477e1), so it read the gone
   one's flag and home (0x547802) through the null pointer, and two who quarrel already could be insulted again. a is
   accused of the crime 4 against b (at a's home, else b's). A player b gets the long message 0x46 (to b, the
   event's id in arg[0], its time six hours past zero) that starts the duel challenge (he_RunDuelChallenge) -> 1,
   both in a quarrel (the record's marks). Else b answers by
   itself: with util_RandomF() + gm_Mix(b, a, 3) of 1 or more it challenges (both in a quarrel, a player a hears the
   duel intro news 0x1d83) -> 2; below, it declines as he_DuelDeclined does (a hears 0x1d81, b's district's opinion
   and a's opinion of b drop) and the event ends in two minutes.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its draws from the events' stream, its sends and posts in place, the challenge 0x46 made in place, its news
   notices */
void he_AllocInsult(HEEVENT *e) {
  AICHAR *a, *b;
  AMTKIND office;
  AMTOFFICE seat;
  int place, district, amt;

  he_View(e)->exSlot = -1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.hour = 6;
  e->end.min = 0x1e;
  a = gm_FindChar(e->insult.insulter);
  b = gm_FindChar(e->insult.insulted);
  if (a == 0 || b == 0 || (a->standing & AI_STANDING_QUARREL) != 0 || (b->standing & AI_STANDING_QUARREL) != 0) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  place = -1;
  if (ai_BuildingOf(a->residence) != 0)
    place = ai_BuildingOf(a->residence)->id;
  else if (ai_BuildingOf(b->residence) != 0)
    place = ai_BuildingOf(b->residence)->id;
  gv_Accuse(4, 1, a->netId, b->netId, place);
  if (AICHAR_IS_HUMAN(b->kind)) {
    AIMSG msg;

    memset(&msg, 0, sizeof(msg));
    msg.to = b->netId;
    msg.fromId = b->netId;
    msg.type = HE_BELEIDIGUNG_MSG;
    msg.flags = 9;
    msg.arg[0] = e->id;
    gm_AddTime2(&msg.time, b->id, 6, 0, 0); /* the second argument unused */
    cm_SendLongMessage(&msg);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.hour = 6;
    e->end.min = 0x1e;
    e->insult.marks = 1;
    cm_SendExSetHE(1, e);
    cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
    cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
    return;
  }
  if (util_RandomF() + gm_Mix(b, a, 3) >= 1.0f) {
    cm_SendSetField(a->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
    cm_SendSetField(b->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_QUARREL, 0);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.hour = 6;
    e->end.min = 0x1e;
    if (AICHAR_IS_HUMAN(a->kind)) {
      char text[0x100];

      txt_Format(text, TXT_PA_BELEIDIGUNG_EVENT_TAETER_JA, b->id, &e->end,
                 b->id);
      he_Notice(a->netId, a->netId, text, 0, 0x5fa, "_DUELL_INTRO_EVENT_DUELLANTEN_HS_00");
    }
    e->insult.marks = 1;
    cm_SendExSetHE(2, e);
    return;
  }
  district = 0;
  if (AICHAR_IS_HUMAN(a->kind)) {
    char text[0x100];
    int txt;

    if (b->sex != 0)
      txt = TXT_PA_BELEIDIGUNG_MENU_SEINENIHREN + 1;
    else
      txt = TXT_PA_BELEIDIGUNG_MENU_SEINENIHREN;
    txt_Format(text, TXT_PA_BELEIDIGUNG_EVENT_TAETER_NEIN, b->id, b->id, txt);
    he_Notice(a->netId, a->netId, text, 0, 0x5fa, (char *)0);
  }
  if (b->officeKind != 0) {
    if (amt_FindOffice(b, &office, &seat) != 0)
      district = office.col;
    else
      district = util_Random(3) + 1;
  }
  amt = -9 - (int)(gm_GetSkill(a, 4) * 8.0f);
  amt -= util_Random(8);
  amt_ChangeDistrictOpinion(b, district, amt);
  cm_SendRelations(b->netId, a->netId, -0x14, 1);
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 2, 0);
  cm_SendExSetHE(-1, e);
}
/* 0x547ba0, a Ghidra miss (disassembled): the run handler of the insult event 0x47 (he_AllocInsult), once its cm
   slot is answered: stage 2 (the insulted challenged) posts a fight party of kind 4 between the insulter (a)
   and the insulted (b) half an hour from now (CMPARTY, held by the player's character, flags 0xa2); stages 2 and 1 (a
   player's challenge sent, he_RunDuelChallenge goes on) take AI_STANDING_QUARREL from both and end
   the event in two minutes; stage -1 / -2 (left) does the same when it was started and frees the event; all only
   once started (opts 2). The flags go only while the record holds them (he_ClearInsultMarks).
   The port's: a shared kind, run in the events' region on every machine: its sends and posts in place, the fight
   party made in place with a's home's human its host (ai_HomePlayer), the active copy's machine's */
void he_RunInsult(HEEVENT *e) {
  AICHAR *a, *b, *host;

  switch (e->stage) {
  case 2:
    a = gm_FindChar(e->insult.insulter);
    b = gm_FindChar(e->insult.insulted);
    if (a != 0 && b != 0) {
      CMPARTY party;

      memset(&party, 0, sizeof(party));
      host = ai_HomePlayer(a);
      party.host = host != 0 ? host->netId : -1;
      party.members[0] = a->netId;
      party.kind = 4;
      party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
      party.targetId = -1;
      party.used = 2;
      party.variant = 0;
      party.members[1] = b->netId;
      party.time = ai_Clock;
      gm_AddTime(&party.time, 0, 0x1e, 0);
      cm_SendNewParty(&party);
    }
    he_ClearInsultMarks(e);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  case 1:
    he_ClearInsultMarks(e);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  case -2:
  case -1:
    he_ClearInsultMarks(e);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    he_FreeEvent(e);
    return;
  }
}
/* 0x547ee0, the alloc handler of the "RndGeselle" (a random journeyman) event 0x4a (its run handler he_RunGeselle):
   the building g->randomJourneyman.building must exist (else the event is freed); the journeyman of the building's
   kind record byte at +0x22f (0x24d bytes per kind, ai_BldProtos) is hired (cm_SendHire); the clock is six units
   ahead.
   The port's: the hire applies in place in the events' region (a shared kind), so its character is known at once */

void he_AllocGeselle(HEEVENT *e) {
  HEEVENT *g = e;
  AIBLD *b = 0;
  const AIBLDPROTO *t;
  AICHAR *c;
  int slot;

  gm_FindById(&b, 0, 0, g->randomJourneyman.building);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  t = &ai_BldProtos[b->type];
  slot = cm_SendHire(b, AICHAR_WORKER, t->journeymanKind, 0);
  c = cm_GetSlotState(slot) == CM_SLOT_DONE ? (AICHAR *)cm_GetSlotValue(slot) : 0;
  g->randomJourneyman.hired = c != 0 ? (int)c->netId : -1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 6, 0);
}
/* 0x547f90, a Ghidra miss (disassembled): the run handler of the "RndGeselle" event 0x4a (a random journeyman):
   pushes the end four units ahead, frees the event at stage -2 or when its building is gone; at stage 0, once the
   cm slot is answered, sends the new character it holds to the building ("RndGeselle"), shows the news newsId
   (the character, its title text 0x20d / 0x230 by sex + title, the building) to the receiver in a quick-jump
   message box and frees the event; the receiver's record (chr) is looked up but never used.
   The port's: the journeyman is the hire's character (he_AllocGeselle); the walk applies in place in the events'
   region and the news is a notice */

void he_RunGeselle(HEEVENT *e) {
  char text[0x200];
  AICHAR *chr = 0;
  AIBLD *bld = 0;
  AICHAR *c;
  int title;

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 4, 0);
  gm_FindById(&bld, 0, 0, e->randomJourneyman.building);
  gm_FindById(0, 0, &chr, e->randomJourneyman.character);
  if (e->stage == -2 || bld == 0) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage == 0) {
    c = e->randomJourneyman.hired != -1 ? gm_FindChar(e->randomJourneyman.hired) : 0;
    if (c != 0) {
      title = (c->sex ? 0x230 : 0x20d) + (unsigned char)c->staffKind;
      cm_SendChrGotoBuilding(c->netId, e->randomJourneyman.building, e->randomJourneyman.room, 0, 0,
                             "RndGeselle");
      txt_Format(text, e->randomJourneyman.news, c->id, title, bld);
      he_NoticeQuickjump(e->randomJourneyman.character, e->randomJourneyman.character, text, 0, 0x5ec,
                         e->randomJourneyman.building, e->randomJourneyman.room, 0, "_NACHRICHTEN_HS_00");
    }
    he_FreeEvent(e);
  }
}
/* 0x548110, the alloc / start handler of the insult news event 0x4b (its run handler he_RunIntimidate): an event
   not started yet (opts 4 clear) gets the end clock 0x18 units ahead; once it is due (opts 2) both partners are
   looked up, a gone one ends it with the clock copied (posted -1), and for a player partner (kind 6 / 7) the news
   0x1d64 about the intimidator goes to the victim's netId; the event is then posted (state 0).
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its posts in place, its news a notice */

void he_AllocIntimidate(HEEVENT *e) {
  char text[0x400];
  AICHAR *a, *b;

  he_View(e)->exSlot = -1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  b = gm_FindChar(e->intimidation.victim);
  a = gm_FindChar(e->intimidation.intimidator);
  if (a == 0 || b == 0) {
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
  if (AICHAR_IS_HUMAN(b->kind)) {
    txt_Format(text, TXT_PA_FURCHT_EINFLOESSEN_EVENT_OPFER, a->id, &e->end, a->id);
    he_Notice(b->netId, -1, text, 0, 0x5fb, "_NACHRICHTEN_HS_20");
  }
  cm_SendExSetHE(0, e);
}

void gm_ChangeOfficeHoldersOpinion(unsigned short subject, int delta);
void ai_PlagueNews(void);
/* clang-format off */
int ai_PickActionBuilding(struct AICHAR *p, int a, __int64 mask, int lo, float hi, int *out);  /* 0x4a63f0, @original: amt_ai.c defines lo as a float; this unit passes it as an int, he_AllocBrawl its (null) home building through a register (push edi) */
/* clang-format on */

/* 0x548230, the run handler of the insult news event (type 0x4b, whose start handler is 0x548110): a pending cm
   slot still in state 0 keeps it; a freed state (-2) ends it, a negative one frees it, and in state 0 with opts
   bit 2 it is posted again two minutes later (the end time = the clock now, cm_SendExSetHE).
   The port's: a shared kind, run in the events' region on every machine: its post in place */
void he_RunIntimidate(HEEVENT *e) {
  int st;

  st = e->stage;
  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  he_FreeEvent(e);
}
/* 0x548300, the run handler of the countdown event 0x51 (he_AllocNextDay): while the stage is 0 it counts the
   event's byte +0xac down and returns; at 0 (or in the state -2) it frees the event. Its message's flag 0x10 has it
   run once a round (he.c he_RunRoundEvents), so it counts rounds */

void he_RunRobberKnights(HEEVENT *e) {
  HEEVENT *c = e;

  if (e->stage != -2) {
    if (e->stage != 0)
      return;
    if (c->robberKnights.runs > 0) {
      c->robberKnights.runs--;
      return;
    }
  }
  he_FreeEvent(e);
}
/* 0x548330, the alloc handler of the history comment event 0x52 (the KOMMENTARE text command, ai_CommandComments,
   posts the message): the end clock is one day (0x18 hours) ahead. The original also kept the entry index the
   message carries with its successor (entry + 1), which nothing reads */

void he_AllocComment(HEEVENT *e) {
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
}
/* 0x548380, the run handler of the history comment event 0x52 (he_AllocComment): it frees the record in the
   stage 0 or -2, at the next round (its message's flag 0x10, he.c he_RunRoundEvents) */

void he_RunComment(HEEVENT *e) {

  if (e->stage == -2 || e->stage == 0)
    he_FreeEvent(e);
}
/* 0x5483a0, the alloc handler of the character payouts event 0x53 (he_RunTownFestival): the
   end clock is the start clock with 2 .. 5 hours added, the stage is 0. The original also set the word +0xb0 to -1,
   which nothing reads */

void he_AllocTownFestival(HEEVENT *e) {
  e->end = e->start;
  e->end.hour += (short)util_Random(4) + 2;
  e->stage = 0;
}
/* 0x5483f0 (the Ghidra function 0x548410 starts after the free in the state -2), the run handler of event 0x53:
   formats the news 0x10c2 (the home town's name text at +0x20, one of the texts 0x10c4 .. 0x10c6); every
   living character (lifeState >= 2) of kind 5 / 6 / 7 looks for a building of the kinds 7 / 22
   (ai_PickActionBuilding); kinds 6 / 7 get the news; with a building found it is paid 1% of its worth times
   2 .. 5 by the own player (cm_SendMoveGoodsUnchecked) and kinds 6 / 7 get the news 0x10c3 (the building, the
   amount); then frees the event. The port's: one record for the town in the events' region on every machine, its
   payments in place and its news notices, where the original's ran on the machine of the player it was posted to */

void he_RunTownFestival(HEEVENT *ev) {
  char news[0x800];
  char line[0x200];
  AICHAR *c;
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } kinds;
  AIBLD *bld;
  int i, at, amount;

  if (ev->stage == -2) {
    he_FreeEvent(ev);
    return;
  }
  txt_Format(news, TXT_H2_FEST, ai_Towns[ai_TownSlot].townName,
             util_Random(3) + TXT_H2_FEST_REPLACE);
  kinds.s.lo =
      (1 << 22) |
      (1
       << 7); /* ai_PassesBuildingFilter's kind mask: the building kinds 22 and 7 */
  kinds.s.hi = 0;
  bld = 0;
  for (i = 0; i < 0x300; i++) {
    c = &ai_Chars[i];
    if (c->id != 0xffff && c->lifeState >= 2 &&
        (c->kind == AICHAR_PLAYER || c->kind == AICHAR_NETPLAYER || c->kind == AICHAR_COMPUTER)) {
      if (ai_PickActionBuilding(c, 4, kinds.q, 0, 100.0f, &at) != 0)
        gm_FindById(&bld, 0, 0, at);
      if (AICHAR_IS_HUMAN(c->kind))
        he_Notice(c->netId, -1, news, 0x20, 0x601, (char *)0);
      if (bld != 0) {
        amount = (int)(gm_GetWorth(c->id) * 0.01f) * (util_Random(4) + 2);
        cm_SendMoveGoodsUnchecked(c->netId, -1, ai_TownSlot, amount);
        if (AICHAR_IS_HUMAN(c->kind)) {
          txt_Format(line, TXT_H2_FEST + 1, bld, amount);
          he_Notice(c->netId, -1, line, 0, 0x5ff, (char *)0);
        }
      }
    }
    bld = 0;
  }
  he_FreeEvent(ev);
}
/* the share of his worth the donation 0x54 asks of its human (the original's 0.03f) and the investment 0x55 (0.05f) */
#define HE_DONATION_SHARE 0.03f
#define HE_INVESTMENT_SHARE 0.05f
/* how a donation's yes and no change the opinion every office holder has of the donor
   (gm_ChangeOfficeHoldersOpinion) */
#define HE_DONATION_YES_RELATION 8
#define HE_DONATION_NO_RELATION (-6)
/* the investment offer's time to answer (the original's due clock, its start + 3 hours) */
#define HE_INVESTMENT_ASK_HOURS 3
/* the investment's return 0x56 message's AIMSG.investment.wait: the runs it waits before it pays
   (HEEVENT.investmentReturn.wait) */
#define HE_INVESTMENT_RETURN_WAIT 4

/* the window of the donation 0x54 (he.h HEWINDOW): the news 0x10b1 with the character and the fee */
static void he_DonationWindow(HEEVENT *e) {
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_H2_SPENDE_ANSEHEN, e->charId, (int)(gm_GetWorth(e->charId) * HE_DONATION_SHARE));
}
/* 0x5485b0, the run handler of the donation event 0x54 (the SPENDE_ANSEHEN text command, hst.c
   ai_CommandViewDonation, posts it to the first eight humans): stage -1 / -2 releases its slot and frees it; once
   started, stage 0 opens the message box "Berufe\Messagebox_Meisterpruefung" with the news 0x10b1 (the character, the
   fee: 3% of its worth) and goes to stage 1; stage 1 waits for the answer without an end: yes (0) moves the fee
   from the event's character to the town's (reguild's ai_PlayerChar, cm_SendMoveGoods) and changes the opinion every
   office holder has of the character by +8 (gm_ChangeOfficeHoldersOpinion), no (1) by -6; both release the slot and
   free the event.
   The port's: a shared question (he.h HE_QUESTION_ASKING) without an end, as the original's box waited for its click.
   The window is he_DonationWindow, its click the command event_answer; this handler runs in the events' region on
   every machine and asks while its human plays; another click frees it, as the feast invitation's does */

void he_RunDonation(HEEVENT *e) {
  AICHAR *c = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;

  if (c == 0 || !AICHAR_IS_HUMAN(c->kind) || ai_HumanLeft(c)) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    he_AskQuestion(e, 0);
    return;
  case HE_QUESTION_ASKING:
    e->end = ai_Clock;
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    cm_SendMoveGoods(ai_TownChar->netId, c->netId, ai_TownSlot, (int)(gm_GetWorth(e->charId) * HE_DONATION_SHARE));
    gm_ChangeOfficeHoldersOpinion(e->charId, HE_DONATION_YES_RELATION);
    break;
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    gm_ChangeOfficeHoldersOpinion(e->charId, HE_DONATION_NO_RELATION);
    break;
  }
  he_FreeEvent(e);
}
/* 0x548750, the alloc handler of the investment offer event 0x55 (he_RunInvestmentOffer): the due (end) clock is
   the start clock 3 hours ahead. The port's: due at its start, when it asks for those 3 hours, where the original's
   window ran every frame from its start */

void he_AllocInvestmentOffer(HEEVENT *e) { e->end = e->start; }
/* the window of the investment offer 0x55 (he.h HEWINDOW): the news 0x10b4 with the character and the fee */
static void he_InvestmentOfferWindow(HEEVENT *e) {
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_H2_BETEILIGUNG, e->charId, e->investmentOffer.fee);
}
/* 0x548790, a Ghidra miss: the run handler of the investment offer event 0x55 (the BETEILIGUNG text command, hst.c
   ai_CommandParticipation, posts it to the first eight humans): stage -1 / -2 releases its slot and frees it; once
   started, stage 0 keeps the fee (5% of the character's worth), opens the message box
   "Berufe\Messagebox_Meisterpruefung" with the news 0x10b4 and goes to stage 1 (no box: frees the event); stage 1
   ends the event past its end time, else waits for the answer: yes (0) moves the fee from the event's character to
   the town's (reguild's ai_PlayerChar, cm_SendMoveGoodsUnchecked) and posts the AI message 0x56 (flags 0x11) with it
   to the character, no (1) only ends it.
   The port's: a shared question (he.h HE_QUESTION_ASKING) for 3 hours. The window is he_InvestmentOfferWindow, its
   click the command event_answer; this handler runs in the events' region on every machine, where the return 0x56
   is made in place */

void he_RunInvestmentOffer(HEEVENT *e) {
  AICHAR *c = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;
  AIMSG m;

  if (c == 0 || !AICHAR_IS_HUMAN(c->kind)) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    e->investmentOffer.fee = (int)(gm_GetWorth(e->charId) * HE_INVESTMENT_SHARE);
    he_AskQuestion(e, HE_INVESTMENT_ASK_HOURS);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
    cm_SendMoveGoodsUnchecked(ai_TownChar->netId, c->netId, ai_TownSlot, e->investmentOffer.fee);
    memset(&m, 0, sizeof(m));
    m.type = HE_EVT_BETEILIGUNG;
    m.fromId = -1;
    m.to = c->netId;
    m.flags = 0x11;
    m.investment.wait = HE_INVESTMENT_RETURN_WAIT;
    m.investment.amount = e->investmentOffer.fee;
    cm_SendLongMessage(&m);
    break;
  }
  he_FreeEvent(e);
}
/* tl:0x536fd0, the shared alloc / start handler of the event types 0x51 and 0x56 (the payment event,
   he_RunInvestmentReturn): the end clock is the game time one day (0x18 hours) ahead */
void he_AllocNextDay(HEEVENT *e) {

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
}
/* 0x5489b0, a Ghidra miss: the run handler of the payment event 0x56: stage -2 frees it; at stage 0 it counts
   wait down, then rolls random(0x100) against the character's first skill / 2 + 64: below it the character gets
   twice the amount (the news 0x10b5), else half of it (the news 0x10b6), both by cm_SendMoveGoods from the own
   player; then frees the event. Its message's flag 0x10 has it run once a round, so it waits rounds. The port's: in
   the events' region on every machine, at the round's pass (he.c he_RunRoundEvents), its payment in place and its
   news notices */

void he_RunInvestmentReturn(HEEVENT *e) {
  HEEVENT *p = e;
  char text[0x418];
  int r;

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage != 0)
    return;
  if (p->investmentReturn.wait > 0) {
    p->investmentReturn.wait--;
    return;
  }
  r = util_Random(0x100);
  if (r < ai_Chars[e->charId].skills[AI_SKILL_NEGOTIATION] * 0.5 + 64.0) {
    txt_Format(text, TXT_H2_BETEILIGUNG + 1, p->investmentReturn.stake * 2);
    he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5ff, (char *)0);
    cm_SendMoveGoods(ai_Chars[e->charId].netId, -1, ai_TownSlot,
                     p->investmentReturn.stake * 2);
  } else {
    txt_Format(text, TXT_H2_BETEILIGUNG + 2, (int)(p->investmentReturn.stake * 0.5f));
    he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5ff, (char *)0);
    cm_SendMoveGoods(ai_Chars[e->charId].netId, -1, ai_TownSlot,
                     (int)(p->investmentReturn.stake * 0.5f));
  }
  he_FreeEvent(e);
}
/* 0x548bb0, a Ghidra miss: the run handler of event 0x57: stage -2 frees it; at stage 0 it collects up to 16 of
   the character's buildings (owner query, gm_BuildQuery key 4) of class 1 or of type kind 9, picks one at random
   and sells a quarter (at least 1) of every good in its store object (0x2a, else 0x116) for the own player
   (cm_SendExSellObject, logged as "cm_RequestSellObjekt(..)" into a buffer nobody reads), adding up their prices;
   a character of kind 6 with a total gets the news 0x10b7 (the building, the total) in a quick-jump box; then frees
   the event. The port's: in the events' region on every machine, its sales in place and its news a notice to a human
   owner, where the original's ran on the machine of its human, or a computer's on the history's */

void he_RunMercenaryPlunder(HEEVENT *e) {
  char text[0x418];
  char log[0x400];
  AIBLD *sel[16];
  int n = 0, total = 0, amount;
  AIBLD *b;
  const AIBLDPROTO *t;
  AIOBJ *store;
  AIOBJ *good;

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage != 0)
    return;
  b = gm_BuildQuery(1, 4, e->charId);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  do {
    if (n >= 16)
      break;
    t = &ai_BldProtos[b->type];
    if (gm_BuildingClass(b->type) == 1 || t->kind == gt_LAGERHAUS)
      sel[n++] = b;
  } while ((b = gm_BuildNext()) != 0);
  if (n == 0) {
    he_FreeEvent(e);
    return;
  }
  b = sel[util_Random(n)];
  if (b != 0) {
    store = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
    if (store == 0)
      store = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    if (store != 0) {
      for (good = gm_Query(AI_OBJ_LINKS(store)->list, 1, 5); good != 0;
           good = gm_QueryNext()) {
        amount = (int)(gm_ListAmount(store, good) * 0.25f);
        if (amount < 1)
          amount = 1;
        sprintf(log, "cm_RequestSellObjekt(%i, %i, %i, %i, %i, %i)", -1,
                store->objId, good->proto, amount, ai_TownSlot, 0);
        cm_SendExSellObject(-1, store->objId, good->proto, amount, ai_TownSlot,
                            0);
        total = (int)(gm_GoodsPrice(good->proto, ai_TownSlot) * amount + total);
      }
    }
  }
  if (AICHAR_IS_HUMAN(ai_Chars[e->charId].kind) && total != 0) {
    txt_Format(text, TXT_H2_SOELDNER_PLUENDERN, b, total);
    he_NoticeQuickjump(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5ec, b->id, -1, 0, (char *)0);
  }
  he_FreeEvent(e);
}
/* tl:0x537400, the alloc handler shared by the store sale event 0x57 (he_RunMercenaryPlunder) and the building decay
   event 0x58 (he_RunMercenaryMarauding): the due clock is the start clock, and on half of the calls it frees the event
   at once */
void he_AllocRandomHalf(HEEVENT *e) {

  e->end = e->start;
  if ((short)util_Random(2) != 0)
    he_FreeEvent(e);
}
/* 0x548de0, a Ghidra miss: the run handler of event 0x58: stage -2 frees it; at stage 0 it collects up to 16 of
   the character's buildings (gm_BuildQuery key 4) of class 6, picks one at random and lowers its state by 50
   (gm_ChangeBuildingCondition); a character of kind 6 gets the news 0x10b8 (the building) in a quick-jump box; then
   frees the event. The port's: as he_RunMercenaryPlunder's */

void he_RunMercenaryMarauding(HEEVENT *e) {
  char text[0x418];
  AIBLD *sel[16];
  int n = 0;
  AIBLD *b;

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage != 0)
    return;
  b = gm_BuildQuery(1, 4, e->charId);
  if (b == 0) {
    he_FreeEvent(e);
    return;
  }
  do {
    if (n >= 16)
      break;
    if (gm_BuildingClass(b->type) == 6)
      sel[n++] = b;
  } while ((b = gm_BuildNext()) != 0);
  if (n == 0) {
    he_FreeEvent(e);
    return;
  }
  b = sel[util_Random(n)];
  if (b != 0)
    gm_ChangeBuildingCondition(b, -50);
  if (AICHAR_IS_HUMAN(ai_Chars[e->charId].kind)) {
    txt_Format(text, TXT_H2_SOELDNER_MARODIEREN, b);
    he_NoticeQuickjump(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5ec, b->id, -1, 0, (char *)0);
  }
  he_FreeEvent(e);
}
/* 0x548ef0, the alloc handler of the repost event 0x5a (he_RunPreventEscort): the due clock is the game time 0x60
   hours (four days) ahead */

void he_AllocPreventEscort(HEEVENT *e) {

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x60, 0, 0);
}
/* 0x548f30, the run handler of the HE event type 0x5a, a one-shot event without the pending-slot check of
   0x548230: a freed state (-2) ends it, a negative one frees it, and in state 0 with opts bit 2 it is posted
   again two minutes later (the end time = the clock now, cm_SendExSetHE) */

void he_RunPreventEscort(HEEVENT *e) {
  int st = e->stage;

  if (st < -2)
    return;
  if (st >= 0) {
    if (st != 0)
      return;
    if ((e->opts & HE_OPT_POST) == 0)
      return;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
  he_FreeEvent(e);
}
/* 0x549040, the alloc handler of the trial-punishment events 0x5b and 0x5c (he_RunFinePayment,
   he_RunPilloryPunishment): the due clock +0x52 is the clock now, five minutes on */

void he_AllocPunishment(HEEVENT *e) {

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 5, 0);
}
/* tl:0x537640, the run handler of the fine event 0x5b (the trial's sentence 1, gv_PassSentence: 3% of the
   character's worth): a stage of -2 or below ends it, a negative one frees it, and at stage 0 it takes the amount
   +0xac from the event's character (cm_SendMoveGoods with -1 as the destination, under the own player) and counts one
   payment down; with payments left it is posted again 0x18 hours on, else it is freed.
   The port's: a shared kind, made where its message arrives and run in the events' region on every machine, its
   payment in place; the original's was the machine's of its character (flag 1), a computer's the trial host's */
void he_RunFinePayment(HEEVENT *e) {
  int st = e->stage;

  if (st >= -2) {
    if (st >= 0) {
      if (st != 0)
        return;
      cm_SendMoveGoods(-1, ai_Chars[e->charId].netId, ai_TownSlot,
                       e->punishment.amount);
      e->punishment.paymentsLeft = e->punishment.paymentsLeft - 1;
      if (e->punishment.paymentsLeft != 0) {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0x18, 0, 0);
        return;
      }
    }
    he_FreeEvent(e);
  }
}
/* 0x549080, the run handler of the pillory-punishment event 0x5c (the trial's sentences 0 and 2, gv_PassSentence):
   a stage of -2 or below ends it, a negative one frees it, and at stage 0 it registers an AP event of the event's
   character (e->chr) named TXT_MESSAGES_PRANGER, the negated amount +0xac as its income, counts one payment down
   and, with payments left, posts the event again 0x18 hours on, else frees it.
   The port's: a shared kind as the fine, its AP event registered in place on every machine (he_AddApEvent) */

void he_RunPilloryPunishment(HEEVENT *e) {
  int st = e->stage;

  if (st >= -2) {
    if (st >= 0) {
      if (st != 0)
        return;
      he_AddApEvent(e->charId, txt_Ptrs[TXT_MESSAGES_PRANGER], -e->punishment.amount, 0);
      e->punishment.paymentsLeft = e->punishment.paymentsLeft - 1;
      if (e->punishment.paymentsLeft != 0) {
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0x18, 0, 0);
        return;
      }
    }
    he_FreeEvent(e);
  }
}
/* 0x549110, the alloc handler of the offspring event 0x5d (he_RunOffspring): the event starts at stage 0 with no
   chance built up */

void he_AllocOffspring(HEEVENT *e) {
  HEEVENT *s = e;

  e->stage = 0;
  s->offspring.progress = 0;
}
/* 0x549120, a Ghidra miss (disassembled): the run handler of the offspring event 0x5d: frees it when the character or
   its partner (relatives[0]) is dead or at stage -2. Stage 0 counts the living children (relatives[3..7]); with all
   five it frees the event, else f = ((5 - n) * 0.2)^2 and a roll random + (1 - f) < f * chance moves it to stage 1
   (one year on), otherwise chance grows by f * 0.1. Stage 1 waits three runs (a year each); then a character of kind
   6 gets a party of kind 7 (flags 0x20) with its partner half an hour from now, and cm_SendCreateCharacter creates the
   child (the two parents in an order by the character's sex, the home building's id or -1); back to stage 0, 1 .. 8 years on */

void he_RunOffspring(HEEVENT *e) {
  HEEVENT *s = e;
  int home = -1;
  AICHAR *c, *partner;
  int i, n;
  float f, odds;

  c = &ai_Chars[e->charId];
  partner = gm_FindChar(c->relatives[0]);
  if (partner == 0 || partner->lifeState == 0 || c->lifeState == 0 ||
      e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage != 0) {
    if (e->stage == 1) {
      if (s->offspring.progress >= 3.0) {
        if (c->kind == AICHAR_PLAYER) {
          CMPARTY party;

          memset(&party, 0, sizeof(party));
          party.host = c->netId;
          party.members[0] = c->netId;
          party.members[1] = partner->netId;
          party.kind = 7;
          party.flags = CM_PARTYF_CINEMASCOPE;
          party.targetId = -1;
          party.used = 2;
          party.time = ai_Clock;
          gm_AddTime(&party.time, 0, 0x1e, 0);
          cm_SendNewParty(&party);
        }
        s->offspring.progress = 0;
        if (ai_BuildingOf(c->residence) != 0)
          home = ai_BuildingOf(c->residence)->id;
        if (c->sex == 0)
          cm_SendCreateCharacter(8, c->netId, partner->netId, 0, home, 0, 0, 2);
        else
          cm_SendCreateCharacter(8, partner->netId, c->netId, 0, home, 0, 0, 2);
        e->stage = 0;
        e->end.year += util_Random(8) + 1;
      } else {
        s->offspring.progress += 1.0;
        e->end.year++;
      }
    }
  } else {
    n = 0;
    for (i = 0; i < 5; i++) {
      if (c->relatives[3 + i] != -1 && gm_FindChar(c->relatives[3 + i]) != 0)
        n++;
    }
    if (n == 5) {
      he_FreeEvent(e);
      return;
    }
    f = (5.0f - n) * 0.2f;
    f = f * f;
    odds = f * s->offspring.progress;
    if (util_RandomF() + (1.0f - f) < odds) {
      e->stage = 1;
      e->end.year++;
      s->offspring.progress = 0;
    } else
      s->offspring.progress += f * 0.1;
  }
}
/* 0x5493a0, the alloc handler of the apprenticeship (type 0x5e, the run handler 0x549430): it looks for another
   running 0x5e event of its player (he_FindEvent (2, 0, 0x5e, 2, chr), skipping itself); none: the event starts
   in state 0 with apprenticeship.rounds cleared and is posted, else it ends at the clock now (posted as failed). The
   port's: no post (docs/simulation.md, seam B): the event is on every machine (message flags 0x12) and this handler
   runs on each, so each sets the stage the post would have (cm_ExSetHE: the stage, the times and the block as this
   copy has them). Every machine posted it in the original, and a late copy could set a running apprenticeship back to
   stage 0 and 0 rounds; the end now frees the event at the next minute on every machine, not once its post came
   back */

void he_StartApprenticeship(HEEVENT *e) {
  HEEVENT *found = he_FindEvent(2, 0, HE_BERUFSAUSBILDUNG, 2, e->charId);

  if (found != 0) {
    do {
      if (found == e) {
        found = he_NextEvent();
      } else {
        e->end = ai_Clock;
        e->stage = HE_STAGE_ENDED;
        return;
      }
    } while (found != 0);
  }
  e->stage = 0;
  e->apprenticeship.rounds = 0;
}
/* 0x549430, a Ghidra miss (disassembled): the run handler of the apprenticeship 0x5e (the child e->chr learning a
   job, paid by the parent, a character found by its netId): stage -2 / -1 frees it; nothing while it is not started or
   its last post is not settled. Stage 0 holds a round: the news 0x1a9b, a day on, the round's cost to the
   parent's AP events; the third round posts the event to stage 1. Stage 1 raises the two abilities of the job's
   title group (gm_JobSlots) by 16 .. 31 each, gives the character the job and tells the parent (the news 0x1a9c
   with the job title, the female forms 0x5f on); without the parent it ends now. Its message's flag 0x10 has it run
   at the round's start alone (he_RunEveryFrameEvents).
   The port's: a shared kind, run by the round in the events' region on every machine (he.c he_RunRoundEvents): its
   draws from the events' stream, its sends and posts in place, its AP event registered in place, its news a notice */

void he_RunApprenticeship(HEEVENT *e) {
  HEEVENT *t = e;
  char text[0x100];
  AICHAR *c, *parent;
  int skillA, skillB;
  unsigned char raise;

  if (e->stage == -2 || e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    c = &ai_Chars[e->charId];
    parent = gm_FindChar(t->apprenticeship.parent);
    if (parent == 0) {
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, TXT_CHILDREN_TRAINING_STATUS, c->id);
    e->apprenticeship.rounds++;
    e->end.hour += 0x18;
    cm_SendExSetHE(e->apprenticeship.rounds >= 3, e);
    he_AddApEvent(parent->id, text, 0, -t->apprenticeship.cost);
    return;
  case 1:
    c = &ai_Chars[e->charId];
    gm_JobSlots(gm_TitleGroup(t->apprenticeship.job), &skillA, &skillB);
    cm_BeginFieldBlock(c, c->netId);
    raise = (unsigned char)(util_Random(0x10) + 0x10);
    cm_AddFieldValues(1, 1, AI_FIELD(AICHAR, skills) + skillA, &raise);
    raise = (unsigned char)(util_Random(0x10) + 0x10);
    cm_AddFieldValues(1, 1, AI_FIELD(AICHAR, skills) + skillB, &raise);
    cm_SendFieldDeltas();
    cm_SendSetJob(c->netId, t->apprenticeship.job);
    parent = gm_FindChar(t->apprenticeship.parent);
    if (parent == 0) {
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, TXT_CHILDREN_TRAINING_STATUS + 1, c->id,
               (c->sex != 0 ? TXT_BERUFE_WEIBLICH : TXT_BERUFE_MAENNLICH) +
                   t->apprenticeship.job);
    he_Notice(parent->netId, parent->netId, text, 0, 0x5f4, (char *)0);
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x5496f0, the alloc handler of the university event (type 0x5f, the run handler 0x549770), like the
   apprenticeship's alloc handler 0x5493a0 without the posting: it looks for another running 0x5f event of its player
   (he_FindEvent (2, 0, 0x5f, 2, chr), skipping itself); none: the event starts in state 0 with its step count
   cleared, else it ends at the clock now (posted as failed; the port's: no post, the stage set on every machine, as
   he_StartApprenticeship) */

void he_StartUniversity(HEEVENT *e) {
  HEEVENT *found = he_FindEvent(2, 0, HE_UNI, 2, e->charId);

  if (found != 0) {
    do {
      if (found == e) {
        found = he_NextEvent();
      } else {
        e->end = ai_Clock;
        e->stage = HE_STAGE_ENDED;
        return;
      }
    } while (found != 0);
  }
  e->stage = 0;
  e->university.steps = 0;
}
/* 0x549770, a Ghidra miss (disassembled): the run handler of the university event 0x5f (the child e->chr
   paid for by the parent, a character found by its netId): stage -2 / -1 frees it; nothing while it is not started
   or its last post is not settled. Stage 0 is a step: both skills (ai_ApplyTrialStep) raised, the news 0x1a9e, a
   day on, the step's cost to the parent's AP events; the fifth step moves it to stage 1. Stage 1 tells the
   parent (the news 0x1a9f), counts the course in the parent's player record and ends the event now; without
   the parent it ends now. Its message's flag 0x10 has it run at the round's start alone (he_RunEveryFrameEvents).
   The port's: a shared kind, run by the round in the events' region on every machine (he.c he_RunRoundEvents): its
   draws from the events' stream, its sends in place, its AP event registered in place, its news a notice */

void he_RunUniversity(HEEVENT *e) {
  HEEVENT *t = e;
  char text[0x100];
  AICHAR *c, *parent;
  AIPLAYERREC *fin;

  if (e->stage == -2 || e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    c = &ai_Chars[e->charId];
    parent = gm_FindChar(t->university.parent);
    if (parent == 0) {
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      return;
    }
    ai_ApplyTrialStep(c, t->university.skills[0]);
    ai_ApplyTrialStep(c, t->university.skills[1]);
    txt_Format(text, TXT_CHILDREN_STUDY_STATUS, c->id);
    e->university.steps++;
    e->stage = e->university.steps >= 5;
    e->end.hour += 0x18;
    he_AddApEvent(parent->id, text, 0, -t->university.cost);
    return;
  case 1:
    c = &ai_Chars[e->charId];
    parent = gm_FindChar(t->university.parent);
    if (parent == 0) {
      e->end = ai_Clock;
      cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, TXT_CHILDREN_STUDY_STATUS + 1, c->id);
    he_Notice(parent->netId, parent->netId, text, 0, 0x5f4, (char *)0);
    fin = gm_PlayerRecord(parent);
    if (fin != 0)
      fin->coursesFinished++;
    e->end = ai_Clock;
    cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x549970, a Ghidra miss (disassembled): the alloc handler of the training event 0x60: frees it when the trained
   skill of its character is at the cap 252 already, or when the character has another 0x60 event running
   (he_FindEvent (2, 2, chr, 0, 0x60), skipping itself); else it raises the skill by 0x15 less a random part of
   2 * (skill / 42 + 3), starts at stage 0, due 5 hours from now (a second with gm_AllowAll), started now */

void he_StartTraining(HEEVENT *e) {
  HEEVENT *t = e;
  HEEVENT *found;

  if ((float)ai_Chars[e->charId].skills[t->talentTraining.skill] >= 252.0f) {
    he_FreeEvent(e);
    return;
  }
  found = he_FindEvent(2, 2, e->charId, 0, HE_TALENT_SPIELER);
  if (found != 0) {
    do {
      if (found != e) {
        he_FreeEvent(e);
        return;
      }
      found = he_NextEvent();
    } while (found != 0);
  }
  t->talentTraining.range = (unsigned char)((int)(ai_Chars[e->charId].skills[t->talentTraining.skill] *
                                            (1.0f / 42.0f) +
                                        1.0f) +
                                  2) *
                  2;
  t->talentTraining.base = 0x15;
  e->stage = 0;
  e->end = ai_Clock;
  if (gm_AllowAll != 0)
    gm_AddTime(&e->end, 0, 0, 1);
  else
    gm_AddTime(&e->end, 5, 0, 0);
  e->start = ai_Clock;
}
/* 0x549aa0, the run handler of the training event 0x60: stage -2 frees it; at stage 0 the skill rises by base less
   a random part of range, at most to the cap 252 (cm_SendAddSkill). For a player character (kind 6) a new level
   (the value / 42) posts the AI message 0x6a (flags 9) with the skill and its level, else the news 0x16f2 with
   the skill's name 0x16f3 + skill and the sound "tal_0<skill>"; then the skills' message (cm_SendSkillsChanged)
   and the event is freed.
   The port's: a shared kind (he_errand.h), its alloc and runs in the events' region on every machine: its draw from
   the events' stream, its sends in place, its news a notice. The original's machine's player (kind 6) was the
   character's own, on whose machine alone its record was: here any human (kind 6 / 7); the level's message 0x6a, a
   shared question, makes its record in place */

void he_RunTraining(HEEVENT *e) {
  HEEVENT *t = e;
  char text[0x800];
  char sound[0x20];
  AIMSG msg;
  AICHAR *c;
  int rise, skill, cur, level;

  switch (e->stage) {
  case -2:
    he_FreeEvent(e);
    return;
  case 0:
    rise = t->talentTraining.base - util_Random(t->talentTraining.range);
    c = &ai_Chars[e->charId];
    skill = t->talentTraining.skill;
    cur = c->skills[skill];
    if ((float)(cur + rise) > 252.0f)
      rise = (int)(252.0f - (float)cur);
    cm_SendAddSkill(c->netId, skill, rise);
    if (AICHAR_IS_HUMAN(c->kind)) {
      /* the skill before the rise, which the in-place send has added already; the original read it here, before
         its message came back */
      level = (int)((cur + rise) * (1.0f / 42.0f));
      if (level > (int)(cur * (1.0f / 42.0f))) {
        MEM_ZERO(&msg, sizeof(msg));
        msg.type = HE_AMT_VERGABE;
        msg.to = c->netId;
        msg.fromId = -1;
        msg.time = ai_Clock;
        msg.flags = 9;
        msg.skillLevel.skill = t->talentTraining.skill;
        msg.skillLevel.level = level;
        cm_SendLongMessage(&msg);
      } else {
        sprintf(sound, "tal_0%i", skill);
        txt_Format(text, (intptr_t)"%s%s", TXT_SKILLMSG_SMALL_HEAD,
                   t->talentTraining.skill + TXT_SKILLMSG_SMALL_TEXT);
        he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5fd, sound);
      }
    }
    cm_SendSkillsChanged(c->netId);
    he_FreeEvent(e);
  }
}
/* the port's: the reaper 0x78 of the plague msg is the display of the human it names, made where he plays and in
   the frames' rand() (its flight follows the frames), its event id counted on every machine, as a notice's (cm.c
   cm_MakeNoticeEvent). The original's plague sent it to every human, flag 1: made on his machine alone */
static void he_ShowReaper(AIMSG *msg) {
  AISHARED region = ai_SharedSuspend();

  cm_MakeNoticeEvent(msg, "");
  ai_SharedEnd(region);
}
/* the plague's carriers */
#define HE_PLAGUE_CARRIERS 4

/* the netId of the carrier the spawn's send slot made (in place, he_BeginPlague), -1 none */
static int he_SpawnedCarrier(int slot) {
  AICHAR *r;

  if (cm_GetSlotState(slot) == CM_SLOT_DONE && (r = cm_GetSlotValue(slot)) != 0)
    return r->netId;
  return -1;
}
/* 0x549ce0, begins the plague event 0x59 (its run handler 0x54a020 calls it at stage 5): from a random one of the
   0x100 buildings on, the first whose type is of kind 7 starts it: a random walk index and step, the AI message
   0x78 (flags 9) about it to every player character (kind 6 / 7), four carriers ("PEST", kind 0xe, job 0x12)
   created at it, it is their home; due a minute from now, posted at stage 0, and the plague news
   (ai_PlagueNews). Without such a building the event is posted as failed. The port's: the reaper is each human's
   display (he_ShowReaper), the carriers are made in place and kept by their netIds at once, where the original kept
   their send slots until stage 0 (the slots differ between machines) */

void he_BeginPlague(HEEVENT *e) {
  HEEVENT *p = e;
  AIMSG msg;
  AIBLD *b;
  int n = 0x100;
  int i;

  e->end = ai_Clock;
  i = util_Random(0x100);
  do {
    b = &ai_Buildings[i];
    if (ai_BldProtos[b->type].kind == gt_KIRCHE) {
      p->plague.walk = util_Random(0x100);
      p->plague.step = ai_RandomStrides[util_Random(0x10)];
      D3_ZERO(&msg, sizeof(msg));
      msg.plague.bld = b->id;
      msg.plague.target = b->id;
      msg.plague.next = -1;
      msg.plague.walk = p->plague.walk;
      msg.plague.step = p->plague.step;
      msg.plague.left = p->plague.left;
      msg.fromId = -1;
      msg.type = HE_SENSENMANN;
      msg.flags = 9;
      msg.time = ai_Clock;
      for (i = 0; i < 768; i++) {
        if (AICHAR_IS_HUMAN(ai_Chars[i].kind)) {
          msg.to = ai_Chars[i].netId;
          he_ShowReaper(&msg);
        }
      }
      for (i = 0; i < HE_PLAGUE_CARRIERS; i++)
        p->plague.carriers[i] =
            he_SpawnedCarrier(cm_SendSpawnCharacter(AICHAR_SPAWN_CARRIER, b->id, -1, 0x12, 0, 0, "PEST"));
      p->plague.home = b->id;
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(0, e);
      ai_PlagueNews();
      return;
    }
    n--;
    i = (i + 1) % 0x100;
  } while (n != 0);
  he_View(e)->exSlot = cm_SendExSetHE(-1, e);
}

void ai_PlagueMessage(struct AICHAR *c, void *bld);
/* 0x549f70, the alloc handler of the plague event 0x59 ("Pest", he_RunPlague): opts bit 2 leaves it alone; another
   running 0x59 event (skipping itself) ends it at the clock now, posted as failed (cm_SendExSetHE -1, its slot
   kept); else it starts at stage 5 with the due clock at its start clock, its slot -1, and is posted (5) */

void he_StartPlague(HEEVENT *e) {
  HEEVENT *found;

  found = he_FindEvent(1, 0, HE_EVT_PEST);
  while (found != 0) {
    if (found != e) {
      e->end = ai_Clock;
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    found = he_NextEvent();
  }
  e->stage = 5;
  e->end = e->start;
  he_View(e)->exSlot = -1;
  cm_SendExSetHE(5, e);
}
/* 0x54a020, a Ghidra miss (disassembled; 1720 B): the run handler of the plague event 0x59 ("Pest"): stage -1 / -2
   stops and kills the four carriers when the event is freed with the option 2, and frees it; nothing while it is
   not started or its last post is not settled. Stage 5 begins it (he_BeginPlague). Stage 0 turns the carriers'
   creation slots into their ids (-1: not created). Stage 1 walks the 0x100 buildings by the step from the walk
   index to the next owned building of a kind in the mask (kinds 4, 8, 14, 18 .. 22, 31, 32; the debug text
   "EvtPest: next target = %G") and sends the carriers there ("Pest"); none: it ends. Stage 2 waits until every
   carrier is at the target's door, then infects: of the target's owner's building up to 16 characters of kind 0 in
   it, a random share of them (at least one) and with 1 in 8 a character of kind 1 in it catch the plague
   (gm_CatchPlague), the owner with 1 in 256; any infection posts the plague message, and each value below 1000
   makes the character ill (he_CharIllness, illness 1). While left counts down it goes on to the next target,
   else the carriers go home. Stage 3 waits until every carrier is home, then the event ends.
   The port's: one record for the town in the events' region on every machine, its posts, the carriers' walks, their
   infections and the sick workers' leave in place, its news notices; the original's copy on every machine took its
   active copy's posts, which alone ran it. Stage 0 finds the carriers' ids (he_BeginPlague) */

void he_RunPlague(HEEVENT *e) {
  HEEVENT *p = e;
  AIBLD *o;
  const AIBLDPROTO *bt;
  AICHAR *c, *owner, *other;
  int *carrier;
  unsigned lo, hi;
  int i, n, k, cnt, m, any;
  float a, otherValue;
  float value[16];
  int ids[16];
  char text[0x200];

  if (e->stage == -1 || e->stage == -2) {
    carrier = p->plague.carriers;
    for (i = 4; i != 0; i--) {
      c = gm_FindChar(*carrier);
      if (c != 0) {
        cm_SendChrStop(c->netId);
        cm_SendKillCharacter(c->netId, 1);
      }
      carrier++;
    }
    he_FreeEvent(e);
    return;
  }
  if (he_View(e)->exSlot != -1 && cm_GetSlotState(he_View(e)->exSlot) == CM_SLOT_PENDING)
    return;
  if (e->stage == 5)
    he_BeginPlague(e);
  switch (e->stage) {
  case 0:
    gm_AddTime(&e->end, 0, 1, 0);
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    break;
  case 1:
    n = 0x100;
    k = p->plague.walk;
    do {
      o = &ai_Buildings[k];
      hi = 0;
      bt = &ai_BldProtos[o->type];
      lo = 0;
      if ((unsigned char)bt->kind > 0x1f)
        hi = 1 << ((unsigned char)bt->kind - 0x20);
      else
        lo = 1 << (unsigned char)bt->kind;
      if (o->owner != 0xffff && ((lo & 0x807c4110) != 0 || (hi & 1) != 0))
        break;
      o = 0;
      n--;
      k = (k + p->plague.step) % 0x100;
    } while (n != 0);
    p->plague.walk = (p->plague.step + k) % 0x100;
    if (o == 0) {
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, (intptr_t)"EvtPest: next target = %G", o);
    n = 0;
    carrier = p->plague.carriers;
    for (i = 4; i != 0; i--) {
      c = gm_FindChar(*carrier);
      if (c != 0) {
        cm_SendChrStop(c->netId);
        cm_SendChrGotoBuilding(c->netId, o->id, -1, 0, 1, "Pest");
        n++;
      }
      carrier++;
    }
    gm_AddTime(&e->end, 0, n > 0 ? 5 : 0x14, 0);
    p->plague.target = o->id;
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    break;
  case 2:
    gm_FindById(&o, 0, 0, p->plague.target);
    gm_AddTime(&e->end, 0, 5, 0);
    if (o == 0) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    for (i = 0; i < 4; i++) {
      c = gm_FindChar(p->plague.carriers[i]);
      if (c != 0 && sv_IsAtDoor(c, o) == 0) {
        e->stage = 2;
        gm_AddTime(&e->end, 0, 5, 0);
        he_View(e)->exSlot = cm_SendExSetHE(2, e);
        return;
      }
    }
    if (o->owner != 0xffff) {
      any = 0;
      other = 0;
      otherValue = 1000.0f;
      owner = &ai_Chars[o->owner];
      memset(ids, -1, sizeof(ids));
      cnt = 0;
      for (k = 0; k < 768; k++) {
        if (cnt >= 16)
          break;
        if (ai_Chars[k].kind == AICHAR_WORKER && ai_BuildingOf(ai_Chars[k].workplace) == o) {
          value[cnt] = 1000.0f;
          ids[cnt] = k;
          cnt++;
        } else if (ai_Chars[k].kind == AICHAR_FOREMAN && ai_BuildingOf(ai_Chars[k].workplace) == o)
          other = &ai_Chars[k];
      }
      if (cnt != 0) {
        a = util_RandomF2();
        if (a > 0.8f)
          a = 1.0f;
        a = a * cnt;
        if (!(a > 1.0f))
          a = 1.0f;
        m = (int)a;
        for (i = 0; i < m; i++) {
          any = 1;
          value[i] = gm_CatchPlague(&ai_Chars[ids[i]]);
        }
        if (other != 0 && util_Random(8) == 0) {
          otherValue = gm_CatchPlague(other);
          any = 1;
        }
        if (util_Random(0x100) == 0)
          gm_CatchPlague(owner);
        if (any)
          ai_PlagueMessage(owner, o);
        for (i = 0; i < m; i++) {
          if (value[i] < 1000.0f)
            he_CharIllness(e, &ai_Chars[ids[i]], owner, o, 1, value[i]);
        }
        if (otherValue < 1000.0f)
          he_CharIllness(e, other, owner, o, 1, otherValue);
      }
    }
    if (--p->plague.left <= 0) {
      gm_FindById(&o, 0, 0, p->plague.home);
      if (o == 0) {
        he_View(e)->exSlot = cm_SendExSetHE(-1, e);
        return;
      }
      n = 0;
      carrier = p->plague.carriers;
      for (i = 4; i != 0; i--) {
        c = gm_FindChar(*carrier);
        if (c != 0) {
          cm_SendChrStop(c->netId);
          cm_SendChrGotoBuilding(c->netId, o->id, -1, 0, 1, "Pest");
          n++;
        }
        carrier++;
      }
      gm_AddTime(&e->end, 0, n > 0 ? 1 : 10, 0);
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    break;
  case 3:
    gm_AddTime(&e->end, 0, 5, 0);
    gm_FindById(&o, 0, 0, p->plague.home);
    if (o == 0) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    for (i = 0; i < 4; i++) {
      c = gm_FindChar(p->plague.carriers[i]);
      if (c != 0 && sv_IsAtDoor(c, o) == 0) {
        e->stage = 3;
        gm_AddTime(&e->end, 0, 5, 0);
        he_View(e)->exSlot = cm_SendExSetHE(3, e);
        return;
      }
    }
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    break;
  }
}
/* 0x54a6f0, a Ghidra miss: the alloc handler of the pickpocket gang event 0x61: counts the members (the ids[]
   not -1); without any it frees the event, else no targets yet, the first member next, started now and due two
   minutes from now */

void he_StartGang(HEEVENT *e) {
  HEEVENT *g = e;
  int *id;
  int i;

  g->pickpocketGang.members = 0;
  id = e->ids;
  for (i = 6; i != 0; i--) {
    if (*id++ != -1)
      g->pickpocketGang.members++;
  }
  if (g->pickpocketGang.members == 0) {
    he_FreeEvent(e);
    return;
  }
  for (i = 0; i < (int)(sizeof(g->pickpocketGang.targets) / sizeof(g->pickpocketGang.targets[0]));
       i++)
    g->pickpocketGang.targets[i] = -1;
  g->pickpocketGang.next = 0;
  g->pickpocketGang.start = ai_Clock;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 2, 0);
}

/* 0x54a7b0, a Ghidra miss (disassembled; 1646 B): the run handler of the pickpocket gang event 0x61 ("Taschendieb";
   the gang is ids[0..5], its home building e->from, whose owner is the leader when it has one). Freed (stage -2),
   without a leader or 0x1e0 minutes after the start it goes to stage 1, else it takes the next member found (none:
   back to the first, wait) and is due in six minutes. Stage 1 calls the gang home: each member's take (3 .. 6
   rolls of its skill 2's level) adds up, the leader gets it (gm_PlayerFactor, + 1% per skill point of the home
   building), the building's round sum and the leader's player record count it, and a leader of kind 6 without a
   master with the flag 1 gets the news 0x19f4; then the event is freed. Stage 0 lets an idle member steal at its
   target: of up to 32 random characters (alive, kind below 10, not of title 1 / 2, not the leader) the first
   whose goods are worth the take; it notices the thief when its skill 2 beats the thief's by more than a roll of
   0x7e (the news 0x19f3), else it loses the take (the news 0x19f2); then the member walks to a random building of
   a random other kind (10 / 5 / 7 / 0x16 / 0xf, kind 10 when there is none).
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its sends in place, its news notices. The leader's own takings and news went to the original's machine's
   player (kind 6), the issuer's: here the leader where he is his home's human (aishared.h ai_HomePlayer) */

void he_RunGang(HEEVENT *e) {
  HEEVENT *g = e;
  AICHAR *member, *leader, *c, *victim;
  AIBLD *s, *b, *o;
  const AIBLDPROTO *bt;
  AIOBJ *room;
  AIPLAYERREC *fin;
  int dt, idx, i, k, n, r, lvl, loot, sum, v, amt, tries, kind, diff;
  union {
    int kinds[5];   /* the building kinds to pick from */
    AIBLD *blds[5]; /* then the buildings of the kind (the same slots) */
  } pick;
  char text[0x400];

  dt = gm_MinutesBetween(&g->pickpocketGang.start, &ai_Clock);
  idx = 0;
  member = 0;
  leader = gm_FindChar(g->pickpocketGang.leader);
  s = gm_BuildQuery(1, 1, e->fromId);
  if (s != 0 && s->owner != 0xffff)
    leader = &ai_Chars[s->owner];
  if (e->stage == -2 || leader == 0) {
    e->stage = 1;
  } else {
    member = 0;
    for (;;) {
      if (g->pickpocketGang.next < 6) {
        member = gm_FindChar(e->ids[g->pickpocketGang.next]);
        idx = g->pickpocketGang.next;
        g->pickpocketGang.next++;
        if (member == 0)
          continue;
      } else if (member == 0) {
        g->pickpocketGang.next = 0;
        return;
      }
      break;
    }
    e->stage = dt > 0x1e0;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 6, 0);
    g->pickpocketGang.next = g->pickpocketGang.next % 6;
  }
  switch (e->stage) {
  case 0:
    if (member == 0 || AI_SCENE(member)->actions != 0)
      return;
    b = gm_BuildQuery(1, 1, g->pickpocketGang.targets[idx]);
    n = 0;
    pick.kinds[0] = gt_MARKTPLATZ;
    pick.kinds[1] = gt_GELDLEIHE;
    pick.kinds[2] = gt_KIRCHE;
    pick.kinds[3] = gt_WIRTSHAUS;
    pick.kinds[4] = gt_RATHAUS;
    kind = pick.kinds[util_Random(5)];
    if (b != 0) {
      lvl = (int)(member->skills[AI_SKILL_STEALTH] * (1.0f / 42.0f) + 1.0f);
      loot = (util_Random((lvl + 1) * lvl) + lvl * 2) * 2;
      v = gm_PlayerFactor(loot, ai_TownSlot);
      if (g->pickpocketGang.members != 0) {
        victim = 0;
        tries = 0x20;
        do {
          r = util_Random(0x300);
          tries--;
          if (ai_Chars[r].id != 0xffff && ai_Chars[r].lifeState > 0 &&
              ai_Chars[r].kind < AICHAR_FIRST_SPECIAL && ai_Chars[r].staffKind != 2 &&
              ai_Chars[r].staffKind != 1 && ai_Chars[r].netId != leader->netId) {
            victim = &ai_Chars[r];
            if (gm_CharCash(victim) < v)
              victim = 0;
          }
        } while (victim == 0 && tries != 0);
        g->pickpocketGang.members--;
        if (victim != 0) {
          diff = victim->skills[AI_SKILL_STEALTH] - member->skills[AI_SKILL_STEALTH];
          if (diff > util_Random(0x7e)) {
            if (AICHAR_IS_HUMAN(victim->kind)) {
              txt_Format(text,
                         TXT_MN_DIEBESGILDE_TDIEBSTAHL_EVENT_OPFER_ABWEHR);
              he_Notice(victim->netId, victim->netId, text, 0, 0x5f0, (char *)0);
            }
          } else {
            cm_SendMoveGoodsUnchecked(-1, victim->netId, ai_TownSlot, v);
            if (AICHAR_IS_HUMAN(victim->kind)) {
              txt_Format(text, TXT_MN_DIEBESGILDE_TDIEBSTAHL_EVENT_OPFER, v);
              he_Notice(victim->netId, victim->netId, text, 0, 0x5f0, "_NACHRICHTEN_HS_19");
            }
          }
        }
      }
      bt = &ai_BldProtos[b->type];
      do
        kind = pick.kinds[util_Random(5)];
      while ((unsigned char)bt->kind == kind);
    }
    o = gm_BuildQuery(1, 5, kind);
    if (o == 0)
      o = gm_BuildQuery(1, 5, gt_MARKTPLATZ);
    else {
      do {
        if (n >= 4)
          break;
        pick.blds[n++] = o;
      } while ((o = gm_BuildNext()) != 0);
      o = pick.blds[util_Random(n)];
    }
    he_ErrandJoin(e, member);
    cm_SendChrStop(member->netId);
    cm_SendChrGotoBuilding(member->netId, o->id, -1, 0, 1, "Taschendieb");
    g->pickpocketGang.targets[idx] = o->id;
    return;
  case 1:
    s = gm_BuildQuery(1, 1, e->fromId);
    sum = 0;
    if (s != 0 && leader != 0) {
      room = gm_GetGebaeudeHauptraum(s);
      for (i = 0; i < 6; i++) {
        c = gm_FindChar(e->ids[i]);
        if (c != 0) {
          lvl = (int)(c->skills[AI_SKILL_STEALTH] * (1.0f / 42.0f) + 1.0f);
          for (k = util_Random(4) + 3; k > 0; k--)
            sum += (util_Random((lvl + 1) * lvl) + lvl * 2) * 2;
          cm_SendChrStop(c->netId);
          cm_SendChrGotoBuilding(c->netId, s->id, room->objId, 0, 0,
                                 "Taschendieb");
          he_ErrandMoveOut(e, c);
        }
      }
      sum = gm_PlayerFactor(sum, ai_TownSlot);
      amt = (int)((gm_BuildingSkill(s, 1, 1) * 0.01f + 1.0f) * sum);
      cm_SendMoveGoodsUnchecked(leader->netId, -1, ai_TownSlot, amt);
      cm_SendRoundIncome(s, amt); /* the port's: on every machine (cm.c) */
      if (leader == ai_HomePlayer(leader)) {
        fin = gm_PlayerRecord(leader);
        if (fin != 0)
          fin->gangTakings += amt;
        c = gm_FindCharacterByMaster(s);
        if (c == 0 || (c->workSet.flags & AI_WORK_ORDER_ACTIVE) == 0) {
          txt_Format(text, TXT_MN_DIEBESGILDE_TDIEBSTAHL_BEUTE, amt);
          he_Notice(leader->netId, leader->netId, text, 0, 0x5f0, "");
        }
      }
    }
    he_FreeEvent(e);
    return;
  }
}

/* the protection question's time to answer (the original's stage 0 of 0x54ae60); the stage of the protection
   money event 0x62 that waits for the answer and its answer then (he_RunProtection's stage 2 for a player owner) */
#define HE_PROTECTION_ASK_HOURS 3
#define HE_PROTECTION_ASKED 3
#define HE_PROTECTION_ASKED_PLAYER 2

/* 0x54ae20, the alloc handler of the protection-ask event 0x63 (he_RunProtectionAsk): the due clock +0x52 is the
   clock now, two minutes on. The port's: the question asks at once for its three hours (the original's stage 0, which
   the window's per-frame run took at once) */

void he_AllocProtectionAsk(HEEVENT *e) {
  he_AskQuestion(e, HE_PROTECTION_ASK_HOURS);
}
/* the protection money event the question 0x63 e answers and its victim building, both or 0 */
static HEEVENT *he_ProtectionAsked(HEEVENT *e, AIBLD **b) {
  HEEVENT *p = he_EventById(e->protectionQuestion.protection);

  *b = p != 0 ? gm_FindBuildingById(p->protection.victim) : 0;
  return *b != 0 ? p : 0;
}
/* the window of the question 0x63 (he.h HEWINDOW): the news 0x1a8c with the collector, the amount and the
   building, their order by the language, and the voice */
static void he_ProtectionAskWindow(HEEVENT *e) {
  AIBLD *b;
  HEEVENT *p = he_ProtectionAsked(e, &b);

  if (p == 0)
    return;
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_SCHUTZGELD", 0x5f3);
  if (he_View(e)->slot == 0)
    return;
  d2_SetForm(he_View(e)->slot->win, 0);
  switch (ls_GetLanguage()) {
  case 0:
    io_PrintText(TXT_MN_RAEUBER_SCHUTZGELD_MSGS, p->charId, p->protection.amount, b);
    break;
  case 1:
    io_PrintText(TXT_MN_RAEUBER_SCHUTZGELD_MSGS, p->charId, b, p->protection.amount);
    break;
  }
  snd_QueueVoice(-7, 0, "_NACHRICHTEN_HS_34", 0, 0);
}
/* 0x54ae60, a Ghidra miss: the run handler of the event 0x63, the protection money question to a player victim
   ("Berufe\Messagebox_SCHUTZGELD"): it answers the protection money event 0x62 whose id it holds (HEEVENT.protection*).
   A gone event or victim building frees it. Stage 0 opens the window with the news 0x1a8c (the collector, the
   amount and the building, their order by the language) and gives the answer three hours; stage 1 frees it when
   that is over, else waits for a button: 0 pays (the event 0x62 goes on in stage 3 with the answer 1), 1 refuses
   (the answer 0); the answer's time is now. The port's: the payment is stage 3's alone. The original's button also
   set the building's flag 0x100, moved the money and counted it in the home building, and stage 3 did all of it
   again: the owner paid twice and the collector's home counted it twice.
   The port's: a shared question (he.h HE_QUESTION_ASKING). The window is he_ProtectionAskWindow, its click the
   command event_answer; this handler runs in the events' region on every machine and writes the answer into the
   event 0x62 in place, where the original's asked machine posted its whole record. An answer counts only while the
   event 0x62 still waits for it (stage 3, answer 2): the original's answer in the last minute came after the event's
   own three hours had reported no answer and ran its stage 3 again. Freed, it returns: the original went on into
   the switch with the cleared record (stage 0) and freed it a second time */

void he_RunProtectionAsk(HEEVENT *e) {
  AIBLD *b;
  HEEVENT *p = he_ProtectionAsked(e, &b);

  if (e->stage == -2 || e->stage == -1 || p == 0) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    he_AskQuestion(e, HE_PROTECTION_ASK_HOURS);
    return;
  case HE_QUESTION_ANSWERED + HE_ANSWER_YES:
  case HE_QUESTION_ANSWERED + HE_ANSWER_NO:
    if (p->stage == HE_PROTECTION_ASKED && p->protection.answer == HE_PROTECTION_ASKED_PLAYER) {
      p->protection.answer = e->stage == HE_QUESTION_ANSWERED + HE_ANSWER_YES;
      p->end = ai_Clock;
    }
    break;
  }
  he_FreeEvent(e);
}
/* 0x54b170, the alloc handler of the protection-money event 0x62 (he_RunProtection): its slot is -1 and, when its
   opts bit 2 is clear, its answer is -1 (open), its due clock two minutes on, stage 1, and it is posted
   (cm_SendExSetHE 1, the slot kept). The port's: a shared kind (he_errand.h), its alloc in the events' region on
   every machine, its post in place */

void he_StartProtection(HEEVENT *e) {
  HEEVENT *p = e;

  he_View(e)->exSlot = -1;
  p->protection.answer = -1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 2, 0);
  e->stage = 1;
  he_View(e)->exSlot = cm_SendExSetHE(1, e);
}
/* 0x54b1e0, a Ghidra miss: the run handler of the protection money event 0x62 ("Schutzgeld", HEEVENT.protection*: the
   collector +0xac, the victim building +0xb0, the amount, the answer, the collector's home building and room).
   Freed (stage -1 / -2) it clears the building's flag 0x100 at +0x5a (a posted event only) and frees the event;
   it waits while not started or while its cm slot is busy; without the collector, the building or its owner it
   ends in two minutes. Stage 1 sends the collector to the building, stage 2 (once the collector is idle) sizes
   the amount (6.5% of the building's equipment value) and asks: a player owner gets the question event 0x63
   (he_RunProtectionAsk) and three hours, else the answer is 2 for a building already paying (the flag 0x100),
   1 (pays) for an owner whose currentDesire is AI_DESIRE_SICHERHEIT or when a roll stays below 0.001 * its
   desires[AI_DESIRE_SICHERHEIT].value, else a coin toss. Stage 3 reports: paid, the building gets the flag 0x100, the
   owner pays the collector, the home building counts it, the news 0x1a8d, stage 4 in 48 hours; refused (0x1a8e) or else
   (0x1a8f), stage 4 in five minutes. Stage 4 shows the news 0x1a90 to both when paid and sends the collector home.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its posts and sends in place, the question 0x63 made in place; its news are notices */

void he_RunProtection(HEEVENT *e) {
  AIBLD *b, *home;
  AICHAR *c;
  int owner;
  char text[0x200];

  b = gm_BuildQuery(1, 1, e->protection.victim);
  c = gm_FindChar(e->protection.collector);
  if (e->stage == -1 || e->stage == -2) {
    if (b != 0)
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_PROTECTED);
    /* the port's: fixes the original's free with the collector on the job (0x54b984), where stage 4 did not move
       him out: a cancel, or the victim's building gone or without an owner (the end posted at 0x54b909). He stayed
       on the freed job, idle for his master; he leaves it as the patrol's guards do */
    he_ErrandFreeCrew(e);
    return;
  }
  /* fixes the original's bug at 0x54b318: stage 2 read the collector's scene object unchecked, and a collector
     without one crashed the game; it ends the event as a missing collector does */
  if (c == 0 || b == 0 || b->owner == 0xffff || (e->stage == 2 && AI_SCENE(c) == 0)) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    e->stage = -1;
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
  switch (e->stage) {
  case 1:
    he_ErrandJoin(e, c);
    cm_SendChrStop(c->netId);
    cm_SendChrGotoBuilding(c->netId, b->id, -1, 0, 1, "Schutzgeld");
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    e->stage = 2;
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 2:
    if (AI_SCENE(c)->actions != 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 4, 0);
      e->stage = 2;
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
      return;
    }
    e->protection.amount = (int)((float)gm_EquipmentValue(b, 100) * 0.065f);
    owner = b->owner;
    if (AICHAR_IS_HUMAN(ai_Chars[owner].kind)) {
      AIMSG msg;

      memset(&msg, 0, sizeof(msg));
      msg.type = HE_SCHUTZGELD_MSG;
      msg.to = ai_Chars[owner].netId;
      msg.fromId = b->id;
      msg.flags = 9;
      msg.arg[0] = e->id;
      msg.time = ai_Clock;
      cm_SendLongMessage(&msg);
      e->end = ai_Clock;
      gm_AddTime(&e->end, 3, 0, 0);
      e->stage = 3;
      e->protection.answer = 2;
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, util_Random(0x10) + 2, 0);
    e->stage = 3;
    if ((b->marks & AIBLD_FL_PROTECTED) != 0)
      e->protection.answer = 2;
    else if (ai_Chars[b->owner].currentDesire != 0xb &&
             !(ai_Chars[b->owner].desires[AI_DESIRE_SICHERHEIT].value * 0.001f > util_RandomF()))
      e->protection.answer = util_Random(2);
    else
      e->protection.answer = 1;
    he_View(e)->exSlot = cm_SendExSetHE(3, e);
    return;
  case 3:
    if (e->protection.answer == 1) {
      cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_PROTECTED, 0);
      cm_SendMoveGoodsUnchecked(ai_Chars[e->charId].netId,
                                ai_Chars[b->owner].netId, 0,
                                e->protection.amount);
      if (e->protection.home != -1) {
        home = gm_BuildQuery(1, 1, e->protection.home);
        cm_SendRoundIncome(home, e->protection.amount); /* the port's: on every machine (cm.c) */
      }
      e->end = ai_Clock;
      e->start = ai_Clock;
      gm_AddTime(&e->end, 0x30, 0, 0);
      e->stage = 4;
      he_View(e)->exSlot = cm_SendExSetHE(4, e);
      txt_Format(text, TXT_MN_RAEUBER_SCHUTZGELD_MSGS + 1, b->owner, b,
                 e->protection.amount);
      he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f3, "_NACHRICHTEN_HS_84");
      return;
    }
    if (e->protection.answer == 0) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      e->stage = 4;
      he_View(e)->exSlot = cm_SendExSetHE(4, e);
      txt_Format(text, TXT_MN_RAEUBER_SCHUTZGELD_MSGS + 2, b->owner, b);
      he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f3, "_NACHRICHTEN_HS_85");
      return;
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 5, 0);
    e->stage = 4;
    he_View(e)->exSlot = cm_SendExSetHE(4, e);
    txt_Format(text, TXT_MN_RAEUBER_SCHUTZGELD_MSGS + 3, b->owner, b);
    he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f3, "_NACHRICHTEN_HS_85");
    return;
  case 4:
    if (e->protection.answer == 1) {
      txt_Format(text, TXT_MN_RAEUBER_SCHUTZGELD_MSGS + 4, b);
      he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f3, (char *)0);
      he_Notice(ai_Chars[b->owner].netId, ai_Chars[b->owner].netId, text, 0, 0x5f3, (char *)0);
    }
    he_ErrandMoveOut(e, c);
    cm_SendChrStop(c->netId);
    cm_SendChrGotoBuilding(c->netId, e->protection.home, e->protection.homeRoom,
                           0, 0, "Schutzgeld");
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 2, 0);
    e->stage = -1;
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x54b9b0, the alloc handler of the audit event 0x64 (he_RunAudit): the due clock is the clock now, two minutes
   on; the audited building (HEEVENT.audit.building), when it is still there, gets its field 0x5a (size 2) set to 0x800
   (cm_SendSetField) */

void he_StartAudit(HEEVENT *e) {
  HEEVENT *a = e;
  AIBLD *b = gm_BuildQuery(1, 1, a->audit.building);

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 2, 0);
  if (b != 0)
    cm_SendSetField(b->id, AI_FIELD(AIBLD, marks), 2, AIBLD_FL_AUDITED, 0);
}
/* 0x54ba20, a Ghidra miss: the run handler of the audit event 0x64 ("BetriebsPr\xfc" "fung", HEEVENT.audit: the
   inspector +0xac checks the building +0xb0 for the character HEEVENT.chr). A freed event, a gone inspector or
   building or a building without an owner frees it. Stage 0 sends the inspector to the building (stage 1 in ten
   minutes); stage 1 waits (four minutes) while the inspector is busy, then judges: the shortfall is
   (100 - the building's condition) * 0.01; when it is at most 0.2 and no cart (gm_Query kind 0x1d) of the building
   is filled below 80%, nobody is fined (the news 0x1a76 to the character, 0x1a78 to the owner); else the owner
   pays the character equipment value * shortfall * 0.07 (the news 0x1a75 / 0x1a77 to players). Stage 2 sends the
   inspector home and frees the event.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its sends in place, its news
   notices */
void he_RunAudit(HEEVENT *e) {
  HEEVENT *a = e;
  AIBLD *b;
  AICHAR *c;
  AIOBJ *o;
  int found, fine;
  float shortfall;
  char text[0x400];

  b = gm_BuildQuery(1, 1, a->audit.building);
  c = gm_FindChar(a->audit.inspector);
  if (e->stage == -2 || c == 0 || b == 0 || b->owner == 0xffff) {
    /* the port's: fixes the original's cancel and missing building or owner, which freed the event with the
       inspector on it (0x54ba59 .. 0x54ba75 to the free at 0x54be06; only stage 2 moves him out): he would have
       stayed on the freed job, idle for his master. He leaves it as at stage 2 */
    he_ErrandFreeMember(e, c);
    return;
  }
  switch (e->stage) {
  case 0:
    he_ErrandJoin(e, c);
    cm_SendChrStop(c->netId);
    cm_SendChrGotoBuilding(c->netId, b->id, -1, 0, 1,
                           "BetriebsPr\xfc"
                           "fung");
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    e->stage = 1;
    return;
  case 1:
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 4, 0);
    if (AI_SCENE(c)->actions != 0) {
      e->stage = 1;
      return;
    }
    shortfall = (100.0f - gm_BuildingCondition(b)) * 0.01f;
    found = 0;
    for (o = gm_Query(0, 2, 7, 4, 0x1d); o != 0; o = gm_QueryNext()) {
      if (o->cart.buildingId == b->id && o->fill < 0x50) {
        found = 1;
        break;
      }
    }
    if (!(shortfall > 0.2) && found == 0) {
      txt_Format(text, TXT_MN_STADTWACHE_BETRIEBSPRUEFUNG_MB_PRUEFER_NIX,
                 b->owner, b);
      he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f0, "_NACHRICHTEN_HS_88");
      txt_Format(text, TXT_MN_STADTWACHE_BETRIEBSPRUEFUNG_MB_BESITZER_NIX,
                 e->charId, b);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, ai_Chars[b->owner].netId, text, 0, 0x5f0, b->id, -1, 0,
                         "_NACHRICHTEN_HS_86");
      e->stage = 2;
      return;
    }
    fine = (int)(gm_EquipmentValue(b, 100) * shortfall * 0.07f);
    cm_SendMoveGoodsUnchecked(ai_Chars[e->charId].netId, ai_Chars[b->owner].netId,
                              0, fine);
    if (AICHAR_IS_HUMAN(ai_Chars[e->charId].kind)) {
      txt_Format(text, TXT_MN_STADTWACHE_BETRIEBSPRUEFUNG_MB_PRUEFER, fine,
                 b->owner, b);
      he_Notice(ai_Chars[e->charId].netId, ai_Chars[e->charId].netId, text, 0, 0x5f0, "_NACHRICHTEN_HS_87");
    }
    if (AICHAR_IS_HUMAN(ai_Chars[b->owner].kind)) {
      txt_Format(text, TXT_MN_STADTWACHE_BETRIEBSPRUEFUNG_MB_BESITZER, e->charId,
                 b, fine);
      he_NoticeQuickjump(ai_Chars[b->owner].netId, ai_Chars[b->owner].netId, text, 0, 0x5f0, b->id, -1, 0,
                         "_NACHRICHTEN_HS_86");
    }
    e->stage = 2;
    return;
  case 2:
    he_ErrandMoveOut(e, c);
    cm_SendChrStop(c->netId);
    cm_SendChrGotoBuilding(c->netId, a->audit.home, a->audit.homeRoom, 0, 0,
                           "BetriebsPr\xfc"
                           "fung");
    he_FreeEvent(e);
    return;
  }
}
/* 0x54be20, the allocation handler of the patrol gathering event 0x65: unless the event is paused (opts 4) it clears
   the fight party (-1), sets the start and due clocks to now, makes it due a minute later and posts it at once
   (cm_SendExSetHE 0, state 0, the slot in exSlot). The original also cleared a byte at +0x30, which nothing reads */

void he_StartCountryPatrol(HEEVENT *e) {
  HEEVENT *g = e;

  g->countryPatrol.party = -1;
  e->start = ai_Clock;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x54bec0, a Ghidra miss: the run handler of the patrol gathering event 0x65 ("Patrol", HEEVENT.countryPatrol: the
   figures ids[0..5] gather at the scene object named place). Freed (stage -2) it frees a not yet started event, else it
   sends the figures home once (stage 5) and then frees it; stage -1 frees it. Each step is due from now. Stage 0
   sends the figures there (stage 1 in five minutes); stage 1 waits (four minutes) while one is busy, then starts
   the gathering (stage 2 in ten minutes); stage 2 gives up a day after the start (stage 5), else looks for an
   event 0x48 at the same place of another character: on a coin toss the two meet in a fight party (CMPARTY kind 3,
   in 30 minutes: the opponent's figures defend, ours raid, stage 3), else the figures idle about the place
   (he_CharacterBehavior) for ten minutes more. Stage 3 waits for the party's slot (stage 4 with its id, stage 5
   without), stage 4 waits until the party is over, stage 5 sends the figures home and ends the event.
   The port's: a shared kind (he_errand.h), run in the events' region on every machine: its draws from the events'
   stream, its posts and sends in place, the party too, whose id it keeps in the run that made it (stage 3 takes it).
   The party's host is the human of the first index still playing (ai_FirstHomePlayer), where the original's was its
   machine's player, as the attack's (he_c.c he_RunAttack) */
void he_RunCountryPatrol(HEEVENT *e) {
  HEEVENT *g = e;
  HEEVENT *p, *q;
  AICHAR *c, *host;
  D3OBJECT *o;
  int *id;
  int i, k, n, freeIt, scene;
  unsigned short mine, theirs;
  CMPARTY party, *made;
  AITIME giveUp;
  D3VECTOR4 pos;

  freeIt = 0;
  if (e->stage == -2) {
    e->stage = 5;
    freeIt = 1;
  }
  if (e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  e->end = ai_Clock;
  switch (e->stage) {
  case 0:
    for (id = e->ids, k = 6; k != 0; k--, id++) {
      c = gm_FindChar(*id);
      if (c != 0 && AI_SCENE(c) != 0) {
        he_ErrandJoin(e, c);
        cm_SendChrStop(c->netId);
        cm_SendChrGotoBuilding(c->netId, -1, -1, g->countryPatrol.place, 1,
                               "Patrol");
      }
    }
    gm_AddTime(&e->end, 0, 5, 0);
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    return;
  case 1:
    for (i = 0; i < 6; i++) {
      c = gm_FindChar(e->ids[i]);
      if (c != 0 && AI_SCENE(c) != 0 && AI_SCENE(c)->actions != 0) {
        gm_AddTime(&e->end, 0, 4, 0);
        he_View(e)->exSlot = cm_SendExSetHE(1, e);
        return;
      }
    }
    e->start = ai_Clock;
    gm_AddTime(&e->end, 0, 10, 0);
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 2:
    giveUp = e->start;
    gm_AddTime(&giveUp, 0x18, 0, 0);
    if (gm_CompareTime(&ai_Clock, &giveUp) > 0) {
      gm_AddTime(&e->end, 0, 2, 0);
      he_View(e)->exSlot = cm_SendExSetHE(5, e);
      return;
    }
    q = he_FindEvent(1, 0, HE_UEBERFALL);
    p = q;
    if (q != 0) {
      do {
        if (strcmp(g->countryPatrol.place, q->countryPatrol.place) == 0 &&
            e->charId != q->charId)
          break;
        q = he_NextEvent();
        p = q;
      } while (q != 0);
    }
    if (p != 0 && (short)util_Random(2) != 0) {
      theirs = p->charId;
      mine = e->charId;
      if (theirs != mine) {
        memset(&party, 0, sizeof(party));
        party.kind = 3;
        party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
        party.targetId = -1;
        party.used = 2;
        party.fight.flags = CM_FIGHT_PATROL;
        party.host = (host = ai_FirstHomePlayer()) != 0 ? host->netId : -1;
        party.members[0] = ai_Chars[mine].netId;
        party.members[1] = ai_Chars[theirs].netId;
        for (i = 0; i < 16; i++) {
          party.fight.attackers[i] = -1;
          party.fight.defenders[i] = -1;
        }
        for (n = 0, i = 0; i < 8 && n < 6; i++) {
          if (p->ids[i] != -1)
            party.fight.defenders[n++] = p->ids[i];
        }
        for (n = 0, i = 0; i < 6 && n < 6; i++) {
          if (e->ids[i] != -1)
            party.fight.attackers[n++] = e->ids[i];
        }
        party.fight.carts[0] = -1;
        party.fight.carts[1] = -1;
        party.fight.carts[2] = -1;
        party.fight.attackerBld = g->countryPatrol.home;
        party.time = ai_Clock;
        gm_AddTime(&party.time, 0, 0x1e, 0);
        made = (CMPARTY *)cm_GetSlotValue(cm_SendNewParty(&party));
        g->countryPatrol.party = made != 0 ? made->id : -1;
        e->stage = 3;
        gm_AddTime(&e->end, 0, 10, 0);
        he_View(e)->exSlot = cm_SendExSetHE(3, e);
        return;
      }
    }
    gm_AddTime(&e->end, 0, 10, 0);
    /* the port's: the place found in the town whatever scene the machine shows; the original idled the figures only
       on a machine showing the town (he_CharacterBehavior) */
    scene = d3_CurrentScene;
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    if ((o = d3_FindObject(0, 0x140, 0, g->countryPatrol.place)) != 0) {
      d3_PointToWorld(o, &o->pos, &pos.v);
      he_CharacterBehavior(e, &pos.v);
    }
    d3if_SelectScene(scene, 1);
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 3:
    gm_AddTime(&e->end, 0, 1, 0);
    he_View(e)->exSlot = cm_SendExSetHE(g->countryPatrol.party == -1 ? 5 : 4, e);
    return;
  case 4:
    gm_AddTime(&e->end, 0, 5, 0);
    if (cm_PartyById(g->countryPatrol.party) != 0) {
      he_View(e)->exSlot = cm_SendExSetHE(4, e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(5, e);
    return;
  case 5:
    for (id = e->ids, k = 6; k != 0; k--, id++) {
      c = gm_FindChar(*id);
      if (c != 0 && AI_SCENE(c) != 0) {
        he_ErrandMoveOut(e, c);
        cm_SendChrStop(c->netId);
        cm_SendChrGotoBuilding(c->netId, g->countryPatrol.home, g->countryPatrol.homeRoom,
                               0, 0, "Patrol");
      }
    }
    gm_AddTime(&e->end, 0, 2, 0);
    if (freeIt) {
      he_FreeEvent(e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x54c4c0, the allocation handler of the simulation events 0x66 (the accident simulation) and 0x70 (the disease
   simulation): the due clock is now at hour 0xa with its minute and second cleared, and HEEVENT.townSim's cursor,
   step and done are cleared (the run starts at the first character) */
void he_AllocSim(HEEVENT *e) {

  e->end = ai_Clock;
  e->end.hour = 0xa;
  e->end.min = 0;
  e->end.sec = 0;
  e->townSim.cursor = 0;
  e->townSim.step = 0;
  e->townSim.done = 0;
}

/* 0x54c510, the test of a character for the accident simulation: alive (id not 0xffff, health not 0), kind 0, with
   a building whose id is the building of its model record (the one it was sent to). The original then asked its
   gate 0x47e840 (the owner's netId share) whether this machine's copy of the simulation runs it; the port's town
   simulation runs every character on every machine */
int he_IsAtWork(AICHAR *rec) {
  AICHAR *c = rec;
  int ok = 1;

  if (c->id == 0xffff)
    ok = 0;
  if (c->lifeState == 0)
    ok = 0;
  return c->kind == AICHAR_WORKER && ok && ai_BuildingOf(c->workplace) != 0 && AI_SCENE(c) != 0 &&
         AI_SCENE(c)->group == ai_BuildingOf(c->workplace)->id;
}
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* 0x54c570, a Ghidra miss: the run handler of the work accident simulation, event 0x66 (HEEVENT.sim*; the text
   "RunSimUnfall: calculating at <Day ..>" is formatted and never shown). Freed (stage -2) it frees the event.
   A round starts with a random stride of 16 numbers prime to 0x300 and a random first character; each run (stage
   0) visits the next 12 characters of the round: a worker at its building (he_IsAtWork) whose building has an
   owner has an accident (he_CharAccident) when a roll of 0 .. 100 stays below 25 - 20 * the building's skill 2
   * 0.0125: it loses 50 + random(1 + 255 * (2 - skill * 0.0125), clamped to 0 .. 2) health, and the accident
   gets the health gm_AddHealth leaves. After all 0x300 the round is over: due the next day at 10:00, else due in
   30 minutes, the next day at 10:00 once that is 18:00 or later */
void he_RunAccidentSim(HEEVENT *e) {
  AIBLD *b;
  int n, cur, skill;
  float roll, lim, health;
  int primes[16];
  char text[0x200];

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  txt_Format(text,
             (intptr_t)"-------> RunSimUnfall: calculating at <Day = %i Time = "
                       "%i.2:%i.2>",
             ai_Clock.year, ai_Clock.hour, ai_Clock.min);
  if (e->townSim.step == 0) {
    primes[0] = 1;
    primes[1] = 3;
    primes[2] = 5;
    primes[3] = 7;
    primes[4] = 0xb;
    primes[5] = 0xd;
    primes[6] = 0x11;
    primes[7] = 0x13;
    primes[8] = 0x2ed;
    primes[9] = 0x2ef;
    primes[10] = 0x2f3;
    primes[11] = 0x2f5;
    primes[12] = 0x2f9;
    primes[13] = 0x2fb;
    primes[14] = 0x2fd;
    primes[15] = 0x2ff;
    e->townSim.step = primes[util_Random(0x10)];
    e->townSim.cursor = util_Random(0x300);
  }
  if (e->stage != 0)
    return;
  cur = e->townSim.cursor;
  for (n = 12; n != 0; n--) {
    if (he_IsAtWork(&ai_Chars[cur]) != 0 &&
        ai_BuildingOf(ai_Chars[cur].workplace)->owner != 0xffff) {
      roll = util_RandomF() * 100.0f;
      skill = gm_BuildingSkill(ai_BuildingOf(ai_Chars[cur].workplace), 2, 1);
      if (25.0f - 20.0f * (skill * 0.0125f) > roll) {
        lim = MIN(MAX(2.0f - skill * 0.0125f, 0.0f), 2.0f);
        health =
            gm_AddHealth(cur, -50 - util_Random((int)(lim * 255.0f + 1.0f)));
        b = ai_BuildingOf(ai_Chars[cur].workplace);
        he_CharAccident(e, &ai_Chars[cur], &ai_Chars[b->owner], b, health, 0);
      }
    }
    cur = (e->townSim.step + cur) % 0x300;
    e->townSim.done++;
  }
  e->townSim.cursor = cur;
  if (e->townSim.done >= 0x300) {
    e->townSim.cursor = 0;
    e->townSim.step = 0;
    e->townSim.done = 0;
    e->end.year++;
    e->end.min = 0;
    e->end.hour = 0xa;
    return;
  }
  gm_AddTime(&e->end, 0, 0x1e, 0);
  if (e->end.hour >= 0x12) {
    e->end.min = 0;
    e->end.hour = 0xa;
    e->end.year++;
  }
}
/* 0x54c870, the allocation handler of the auction event 0x67: unless the event is paused (opts 4) its due clock is
   now plus a day at 9:00, and it is posted at once (cm_SendExSetHE 0, state 0, the slot in exSlot). The port's: a
   shared kind (docs/events.md, the town's daily affairs), its post in place */
void he_StartLeaseAuction(HEEVENT *e) {
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.hour = 9;
  e->end.min = 0;
  cm_SendExSetHE(0, e);
}
/* 0x54c8e0, a Ghidra miss: the run handler of the auction event 0x67 (HEEVENT.leaseAuction: the building +0xac, the
   start price +0xb0). Stage -1 frees it; a not yet started event waits. Stage 0 announces the auction (the news 0x11be
   with the building and the price, 0x601, to every living player character; no building: the event ends) and
   is due the next day at 13:30 (stage 1). Stage 1 invites as bidders up to 8 living player characters (kind 6 /
   7, not held, worth at least the price), then the 8 worthiest such characters of the kinds 3 .. 5, and posts the
   auction party (CMPARTY kind 10, cm_RunAuction) for 30 minutes from now when there is one; the event ends.
   The port's: it runs in the events' region on every machine, its news notices, the party made in place; its host
   is the first index's human still playing (ai_FirstHomePlayer), where the original's was the day master's player */
void he_RunLeaseAuction(HEEVENT *e) {
  HEEVENT *a = e;
  AIBLD *b;
  int n, i, j, k, v, found;
  int best[8];
  int val[8];
  CMPARTY party;
  AICHAR *host;
  char text[0x200];

  if (e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    b = gm_BuildQuery(1, 1, a->leaseAuction.building);
    if (b == 0) {
      cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, TXT_CUTSCENES_MB_PACHT, b, a->leaseAuction.price);
    for (k = 0; k < 0x300; k++) {
      if (AICHAR_IS_HUMAN(ai_Chars[k].kind) &&
          ai_Chars[k].lifeState > 0)
        he_Notice(ai_Chars[k].netId, ai_Chars[k].netId, text, 0, 0x601, (char *)0);
    }
    e->end.year++;
    e->end.hour = 0xd;
    e->end.min = 0x1e;
    cm_SendExSetHE(1, e);
    return;
  case 1:
    memset(best, -1, sizeof(best));
    memset(val, 0, sizeof(val));
    memset(&party, 0, sizeof(party));
    n = 0;
    for (k = 0; k < 0x300 && n < 8; k++) {
      if (AICHAR_IS_HUMAN(ai_Chars[k].kind) &&
          ai_Chars[k].lifeState > 0 && ai_Chars[k].heldRounds == 0 &&
          gm_CharCash(&ai_Chars[k]) >= a->leaseAuction.price)
        party.members[n++] = ai_Chars[k].netId;
    }
    for (k = 0; k < 0x300; k++) {
      if (ai_Chars[k].lifeState > 0 && ai_Chars[k].heldRounds == 0 &&
          (ai_Chars[k].kind == AICHAR_COMPUTER || ai_Chars[k].kind == AICHAR_CITIZEN ||
           ai_Chars[k].kind == AICHAR_FOUNDER)) {
        v = gm_CharCash(&ai_Chars[k]);
        if (v < a->leaseAuction.price)
          continue;
        found = 0;
        for (i = 0; i < 8; i++) {
          if (best[i] == -1) {
            found = 1;
            break;
          }
          if (v > val[i]) {
            for (j = 7; j > i; j--) {
              best[j] = best[j - 1];
              val[j] = val[j - 1];
            }
            found = 1;
            break;
          }
        }
        if (found) {
          best[i] = ai_Chars[k].netId;
          val[i] = v;
        }
      }
    }
    for (i = 0; i < 8 && n < 8; i++) {
      if (best[i] != -1)
        party.members[n++] = best[i];
    }
    if (n != 0) {
      host = ai_FirstHomePlayer();
      party.host = host != 0 ? host->netId : -1;
      party.auction.price = a->leaseAuction.price;
      party.kind = 0xa;
      party.flags = CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
      party.targetId = -1;
      party.used = n;
      party.auction.building = a->leaseAuction.building;
      party.time = ai_Clock;
      gm_AddTime(&party.time, 0, 0x1e, 0);
      cm_SendNewParty(&party);
      e->end = ai_Clock;
    } else
      e->end = ai_Clock;
    gm_AddTime(&e->end, 0x18, 0, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
}
/* 0x54cc20, the allocation handler of the title ceremony event 0x69: the due clock copies the start clock, the stage is
   0 and the sent flag is cleared */
void he_StartTitleCeremony(HEEVENT *e) {
  HEEVENT *t = e;

  e->end = e->start;
  e->stage = 0;
  t->titleCeremony.sent = 0;
}
/* the ceremony e still holds: its character a human still in the game, the titled character there */
static int he_TitleCeremonyHolds(HEEVENT *e) {
  HEEVENT *t = e;
  AICHAR *own = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;

  return own != 0 && own->id != 0xffff && AICHAR_IS_HUMAN(own->kind) && !ai_HumanLeft(own) &&
         gm_FindChar(t->titleCeremony.character) != 0;
}

/* 0x54cc50's stage 0, the window of the title ceremony 0x69 (he.h HEWINDOW): "SPECIAL\TITEL" for the asked
   character's own title, "SPECIAL\TITEL_ANDERE" for another one's, its news and voices; the clock it names is the
   title's, the start the question took */
static void he_TitleCeremonyWindow(HEEVENT *e) {
  HEEVENT *t = e;
  AICHAR *own, *c;
  int text;

  own = &ai_Chars[e->charId];
  c = gm_FindChar(t->titleCeremony.character);
  if (c == 0)
    return;
  if (c == own)
    he_OpenEventSlot(e, 0, 0, "SPECIAL\\TITEL", 0x5fd);
  else
    he_OpenEventSlot(e, 0, 0, "SPECIAL\\TITEL_ANDERE", 0x5fe);
  if (he_View(e)->slot == 0)
    return;
  d2_CentreViewWindows(he_View(e)->slot->win);
  d2_SetForm(he_View(e)->slot->win, 1);
  if (c == own) {
    if (t->titleCeremony.title == 9)
      io_PrintText(TXT_NEW_TITEL_REICHSFUERST, &e->start);
    else if (t->titleCeremony.title == 8)
      io_PrintText(TXT_NEW_TITEL_FUERST, &e->start);
    else if (t->titleCeremony.title == 7)
      io_PrintText(TXT_NEW_TITEL_HERZOG, &e->start);
    else if (t->titleCeremony.title != 2)
      io_PrintText(
          TXT_VERLEIHUNG_TITEL_ERHALTEN,
          ai_Towns[ai_TownSlot].townName, &e->start, c->id,
          (c->sex == 0 ? t->titleCeremony.title + TXT_TITEL_MAENNLICH : t->titleCeremony.title + TXT_TITEL_WEIBLICH));
    else {
      if (c->sex != 0)
        text = TXT_TITEL_WEIBLICH + 2;
      else
        text = TXT_TITEL_MAENNLICH + 2;
      io_PrintText(TXT_VERLEIHUNG_TITEL_ERHALTEN + 1,
                   ai_Towns[ai_TownSlot].townName, &e->start, c->id,
                   text);
    }
    if (t->titleCeremony.title == 2) {
      snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftKurz", 0, 100);
      snd_QueueVoice(-8, 0, "_VERLEIHUNG_BUERGERRECHT", 0, 0xfa);
      snd_QueueVoice(-8, 0,
                     c->sex == 0 ? "_TITEL_MAENNLICH" : "_TITEL_WEIBLICH",
                     t->titleCeremony.title, 100);
      snd_QueueVoice(-7, 0, "MausclickLinks_s_01", -1, 0);
    } else {
      if (t->titleCeremony.title <= 3)
        snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftKurz", 0, 100);
      else if (t->titleCeremony.title < 6)
        snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftMittel", 0, 100);
      else
        snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftLang", 0, 100);
      if (t->titleCeremony.title < 7) {
        snd_QueueVoice(-8, 0, "_VERLEIHUNG_TITEL", 0, 0xfa);
        snd_QueueVoice(-8, 0,
                       c->sex == 0 ? "_TITEL_MAENNLICH" : "_TITEL_WEIBLICH",
                       t->titleCeremony.title, 100);
      } else if (t->titleCeremony.title == 7)
        snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_ERHALTEN_HS_02", -1, 100);
      else if (t->titleCeremony.title == 8)
        snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_ERHALTEN_HS_03", -1, 100);
      else if (t->titleCeremony.title == 9)
        snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_ERHALTEN_HS_04", -1, 100);
      snd_QueueVoice(-7, 0, "MausclickLinks_s_01", -1, 0);
    }
  } else {
    if (t->titleCeremony.title == 9) {
      if (c->sex != 0)
        text = TXT_TITEL_WEIBLICH + 9;
      else
        text = TXT_TITEL_MAENNLICH + 9;
      io_PrintText(TXT_NEW_TITEL_REICHSFUERST_FB, c->id, text, c->id);
    } else if (t->titleCeremony.title == 8) {
      if (c->sex != 0)
        text = TXT_TITEL_WEIBLICH + 8;
      else
        text = TXT_TITEL_MAENNLICH + 8;
      io_PrintText(TXT_NEW_TITEL_FUERST_FB, c->id, text, c->id);
    } else if (t->titleCeremony.title == 7) {
      if (c->sex != 0)
        text = TXT_TITEL_WEIBLICH + 7;
      else
        text = TXT_TITEL_MAENNLICH + 7;
      io_PrintText(TXT_NEW_TITEL_HERZOG_FB, c->id, text, c->id);
    } else if (t->titleCeremony.title != 2)
      io_PrintText(TXT_VERLEIHUNG_TITEL_FB, c->id, c->id,
                   (c->sex == 0 ? t->titleCeremony.title + TXT_TITEL_MAENNLICH
                                : t->titleCeremony.title + TXT_TITEL_WEIBLICH),
                   c->id);
    else
      io_PrintText(TXT_VERLEIHUNG_TITEL_FB + 1, c->id);
    if (t->titleCeremony.title == 2)
      snd_QueueVoice(-8, 0, "_VERLEIHUNG_BUERGERRECHT_KONKURENT", 0, 100);
    else if (t->titleCeremony.title < 7) {
      snd_QueueVoice(-8, 0, "_VERLEIHUNG_TITEL_KONKURENT", 0, 100);
      snd_QueueVoice(-8, 0,
                     c->sex == 0 ? "_TITEL_MAENNLICH" : "_TITEL_WEIBLICH",
                     t->titleCeremony.title, 100);
    } else if (t->titleCeremony.title == 7)
      snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_FB_HS_02", -1, 100);
    else if (t->titleCeremony.title == 8)
      snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_FB_HS_03", -1, 100);
    else if (t->titleCeremony.title == 9)
      snd_QueueVoice(-7, 0, "_VERLEIHUNG_TITEL_FB_HS_04", -1, 100);
  }
  d2_SetForm(he_View(e)->slot->win, 2);
  io_PrintText(TXT_VERLEIHUNG_TITEL_CMD);
}

/* 0x54cc50, a Ghidra miss: the run handler of the title ceremony event 0x69 (HEEVENT.titleCeremony: the character +0xb0
   gets the title +0xac), run only on the game of its player (HEEVENT.chr is ai_PlayerId) in a running game once it is
   due. Freed, ended, without its player or its character it frees the event. Stage 0 opens the window
   ("SPECIAL\TITEL" when the character is the player's own, "SPECIAL\TITEL_ANDERE" for another one): for the own
   character it sends the title once (field 0xd) and shows the news 0x42a3 / 0x42a1 / 0x429f (titles 9 / 8 / 7),
   0x1618 (the citizenship, 2) or 0x1617 (with the player's name, the end clock, the character and the title's
   text by sex) with the fanfare by the title's height and the herald's voice, then the click sound; for another
   character the news 0x42a4 / 0x42a2 / 0x42a0, 0x161b or 0x161a with the rival's voice; then the news 0x161c below
   (stage 1). Stage 1 frees the event when the window is answered (button 0, or the event bar's confirmation of
   its slot); without a window it starts over.
   The port's: a shared question (he.h HE_QUESTION_ASKING), its window he_TitleCeremonyWindow, its click the command
   event_answer; this handler runs in the events' region on every machine: once due the title goes to its character
   in place, where the original sent it when its player's window opened, and the record asks its human while it
   holds (he_TitleCeremonyHolds); any answer or any other stage frees it */
void he_RunTitleCeremony(HEEVENT *e) {
  HEEVENT *t = e;
  AICHAR *c;

  switch (e->stage) {
  case 0:
    c = gm_FindChar(t->titleCeremony.character);
    if (!he_TitleCeremonyHolds(e)) {
      he_FreeEvent(e);
      return;
    }
    if (c == &ai_Chars[e->charId] && t->titleCeremony.sent == 0) {
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, titleLevel), &t->titleCeremony.title);
      cm_SendFieldDeltas();
      t->titleCeremony.sent = 1;
    }
    he_AskQuestion(e, 0);
    return;
  case HE_QUESTION_ASKING:
    if (he_TitleCeremonyHolds(e)) {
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
/* 0x54d190, the allocation handler of the inn simulation event 0x68 ("SIM_WIRTSHAUS"; HEEVENT.townSim): the due
   clock is now at 22:30 with its second cleared, and HEEVENT.townSim's cursor and step are cleared (the round starts
   at the first character) */
void he_StartInnSim(HEEVENT *e) {

  e->end = ai_Clock;
  e->end.hour = 0x16;
  e->end.min = 0x1e;
  e->end.sec = 0;
  e->townSim.cursor = 0;
  e->townSim.step = 0;
}

typedef struct
    HEINN { /* he_RunInnSim's list of the inns (he_FindGuestInn walks it, 12 bytes each) */
  AIBLD
  *inn; /* 0x0, the inn (a building of kind 0x16), 0: the end of the list */
  AIOBJ *drink1; /* 0x4, its bar's good 0x179, 0: none */
  AIOBJ *drink2; /* 0x8, its bar's good 0x17a, 0: none */
} HEINN;

/* 0x54d1e0, looks a character up in the inn simulation's list: finds the inn whose building id is the building of the
   character's model record and whose building has an owner; stores its index in *out and returns 1, else 0 */
int he_FindGuestInn(AICHAR *rec, HEINN *tab, int *out) {
  AICHAR *c = rec;
  AIBLD *b;
  int i;

  if (c->id == 0xffff || c->lifeState == 0 || c->kind != AICHAR_WORKER)
    return 0;
  /* the original's gate 0x47e7f0 (its netId share, or the own player) chose this machine's copy of the simulation;
     the port's town simulation keeps only the gate's leaving out of the history's characters */
  if (AI_SCENE(c) == 0 || AI_IS_HISTORY_CHAR(rec))
    return 0;
  for (i = 0; i < 16; i++) {
    b = tab[i].inn;
    if (b == 0)
      return 0;
    if (b->id == AI_SCENE(c)->group && b->owner != 0xffff) {
      *out = i;
      return 1;
    }
  }
  return 0;
}

/* he_RunInnSim's guest count: the inn's field +0x69 counts `guests` more */
#define HE_INN_GUEST(r)                                                        \
  {                                                                            \
    cm_BeginFieldBlock((r).inn, (r).inn->id);                                  \
    cm_AddFieldValues(2, 1, (char *)&(r).inn->guests - cm_FieldObject,     \
                      &guests);                                                \
    cm_SendFieldDeltas();                                                      \
  }
/* he_RunInnSim's sale of a drink to the guest ai_Chars[i] (cm_SendExSellObject: one of the good): 0.65 of the
   price from the guest, the price to the inn's owner, the takings (+0x65) and the guests (+0x6b) of the inn, then the guest count */
#define HE_INN_SALE(r, drink, good, price)                                     \
  {                                                                            \
    cm_BeginGroup("SIM_WIRTSHAUS");                                            \
    cm_SendExSellObject(-1, (r).drink->heldBy, good, 1, ai_TownSlot, 0);      \
    cm_SendMoveGoodsUnchecked(-1, ai_Chars[i].netId, ai_TownSlot,             \
                              (int)((float)price * 0.65f));                    \
    cm_SendMoveGoodsUnchecked(ai_Chars[(r).inn->owner].netId, -1,              \
                              ai_TownSlot, price);                            \
    cm_BeginFieldBlock((r).inn, (r).inn->id);                                  \
    cm_AddFieldValues(4, 1, (char *)&(r).inn->takings - cm_FieldObject,    \
                      &price);                                                 \
    cm_AddFieldValues(2, 1, (char *)&(r).inn->served - cm_FieldObject,     \
                      &guests);                                                \
    cm_SendFieldDeltas();                                                      \
    cm_EndGroup("SIM_WIRTSHAUS");                                              \
    HE_INN_GUEST(r);                                                           \
  }
/* 0x54d260, a Ghidra miss: the run handler of the inn simulation, event 0x68 ("SIM_WIRTSHAUS"; HEEVENT.townSim.cursor).
   Freed (stage -2) it frees the event. It lists up to 16 inns (buildings of kind 0x16) with their bar object (kind
   0x2a, 6) and its two drinks (the goods 0x179 / 0x17a, 0: none); each run (stage 0) visits the next 0x180
   characters: one sitting in an inn (he_FindGuestInn) whose wealth (gm_CharCash) is above 0.65 * the dearer
   drink (the prices 1.5 * gm_GoodsPrice) buys either drink at random when the inn has both, else the first one it
   can afford, else the second: the inn sells one (cm_SendExSellObject), the guest pays 0.65 of the price, the
   inn's owner gets the price, and the inn's fields +0x65 (the takings) / +0x6b (3 .. 6 guests) count it; a guest
   counts at +0x69 too, so does one who could afford the first drink of an inn without the second. After the last
   character the round is over (due the next day at 22:30), else due in 15 minutes */

void he_RunInnSim(HEEVENT *e) {
  unsigned int first;
  HEINN inns[16];
  int i, n, end, idx, wealth, price1, price2, lim, guests;

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  D3_ZERO(inns, sizeof(inns));
  n = 0;
  inns[0].inn = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
  while (inns[n].inn != 0 && n < 16) {
    AIOBJ *bar = gm_Query((void *)AI_BLD_OBJECTS(inns[n].inn), 2, 0, ob_LAGERFLAECHE, 6);

    if (bar != 0) {
      inns[n].drink1 = gm_Query(AI_OBJ_LINKS(bar)->list, 1, 0, ob_KOERNERMAHZEIT);
      inns[n].drink2 = gm_Query(AI_OBJ_LINKS(bar)->list, 1, 0, ob_DUENNBIER);
    }
    n++;
    inns[n].inn = gm_BuildNext();
  }
  if (e->stage != 0)
    return;
  first = e->townSim.cursor;
  end = first + 0x180;
  for (i = first; i < end; i++) {
    if (he_FindGuestInn(&ai_Chars[i], inns, &idx) == 0)
      continue;
    price1 = (int)(gm_GoodsPrice(ob_KOERNERMAHZEIT, ai_TownSlot) * 1.5);
    price2 = (int)(gm_GoodsPrice(ob_DUENNBIER, ai_TownSlot) * 1.5);
    guests = util_Random(4) + 3;
    wealth = gm_CharCash(&ai_Chars[i]);
    lim = price1 > price2 ? price1 : price2;
    if ((float)wealth > (float)lim * 0.65f && inns[idx].drink1 != 0 &&
        inns[idx].drink2 != 0) {
      if (util_Random(2) != 0) {
        HE_INN_SALE(inns[idx], drink1, 0x179, price1);
      } else {
        HE_INN_SALE(inns[idx], drink2, 0x17a, price2);
      }
    } else if (wealth > price1 && inns[idx].drink1 != 0) {
      HE_INN_SALE(inns[idx], drink1, 0x179, price1);
    } else if (wealth > price2) {
      if (inns[idx].drink2 != 0) {
        HE_INN_SALE(inns[idx], drink2, 0x17a, price2);
      } else if (wealth > price1) {
        HE_INN_GUEST(inns[idx]);
      }
    }
  }
  e->townSim.cursor = end;
  if (end >= 0x300) {
    e->townSim.cursor = 0;
    e->townSim.step = 0;
    e->end.year++;
    e->end.hour = 0x16;
    e->end.min = 0x1e;
    return;
  }
  gm_AddTime(&e->end, 0, 0xf, 0);
}

unsigned short hmt_RecordCount(void);
unsigned short hmt_RandomSong(short k);
unsigned short hmt_RandomTextOffset(unsigned short k);
const struct HMTSONG *hmt_GetSong(unsigned short k);

/* 0x54d790, the allocation handler of the skill level-up event 0x6a: the due clock copies the start clock and the
   variant is a random 0 .. 5 (one of six texts per skill) */
void he_StartSkillUp(HEEVENT *e) {
  HEEVENT *s = e;

  e->end = e->start;
  s->skillUp.variant = util_Random(6);
}
/* 0x54d7d0's stage 0, the window of the skill level-up 0x6a (he.h HEWINDOW): "SPECIAL\TALENT_STUFE" with its
   news and voices */
static void he_SkillUpWindow(HEEVENT *e) {
  HEEVENT *s = e;

  he_OpenEventSlot(e, 0, 0, "SPECIAL\\TALENT_STUFE", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_CentreViewWindows(he_View(e)->slot->win);
  d2_SetForm(he_View(e)->slot->win, 1);
  io_PrintText(TXT_SKILLMSG_HEAD);
  io_PrintText(s->skillUp.variant + s->skillUp.skill * 6 + TXT_SKILLMSG_TAL0);
  snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftKurz", 0, 100);
  snd_QueueVoice(-8, 0, "_TALENT_MAIN",
                 s->skillUp.variant + s->skillUp.skill * 6, 0xfa);
  if (s->skillUp.level < 6) {
    io_PrintText(s->skillUp.level + (TXT_SKILLMSG_TAL4 + 5));
    snd_QueueVoice(-8, 0, "_TALENT_STUFE", s->skillUp.level - 1, 100);
  } else {
    io_PrintText(s->skillUp.skill + TXT_SKILLMSG_MAX);
    snd_QueueVoice(-8, 0, "_TALENT_MAX", s->skillUp.skill, 100);
  }
  snd_QueueVoice(-7, 0, "MausclickLinks_s_01", -1, 0);
  d2_SetForm(he_View(e)->slot->win, 2);
  io_PrintText(TXT_SKILLMSG_CMD);
}

/* 0x54d7d0, the run handler of the skill level-up event 0x6a of the own player ("SPECIAL\TALENT_STUFE"): shows the
   news 0x16c8, one of six texts of the skill (0x16c9 + skill * 6 + variant) with the fanfare and its voice
   ("_TALENT_MAIN"), the level's news and voice ("_TALENT_STUFE") or below level 6 the skill's master news
   ("_TALENT_MAX"), then 0x16f1; stage 1 waits for the click and frees the event.
   The port's: a shared question (he.h HE_QUESTION_ASKING), its window he_SkillUpWindow, its click the command
   event_answer; this handler runs in the events' region on every machine: once due the record asks its human while
   he plays, any answer or any other stage frees it */

void he_RunSkillUp(HEEVENT *e) {
  AICHAR *own = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;
  int holds = own != 0 && own->id != 0xffff && AICHAR_IS_HUMAN(own->kind) && !ai_HumanLeft(own);

  if (e->stage == 0 && holds) {
    he_AskQuestion(e, 0);
    return;
  }
  if (e->stage == HE_QUESTION_ASKING && holds) {
    e->end = ai_Clock;
    return;
  }
  he_FreeEvent(e);
}
/* 0x54da20, a Ghidra miss: the init of the bard event 0x6b (its run handler he_RunBard): unless the event is not
   started yet (opts bit 2), +0xac = the number of the hmt records (the song's subject is drawn from them), +0xb4 =
   -1 (no script yet), the due clock is the clock now and the event is posted in state 0; it does nothing while
   opts still says the event is not started yet (bit 4) */

void he_StartBard(HEEVENT *e) {
  HEEVENT *b = e;

  b->bard.song = (unsigned short)hmt_RecordCount();
  b->bard.script = -1;
  e->end = ai_Clock;
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x54da80, the run handler of the bard event: stage 0 draws the song's subject (an hmt record and its text) and
   sets the due clock 3 + random(4) ahead at 10:00; stage 1 shows the news 0x1e29 to every player figure (kinds 6 /
   7); stage 2 creates the bard (SpecialEvents\barde\barde_create.esc, marked 'DrBh', run with the record's text
   set) and keeps it until 20:00, then stops it; it frees the gfx info once the own player has the flag 0x20000;
   stage 3 clears the flag 0x20000 of everybody and ends the event a day later at 6:00. The port's: the town's
   record runs on every machine (he.c he_MakeTownDay); its news are notices, the flags clear in place */

void he_RunBard(HEEVENT *e) {
  char text[0x200];
  HEEVENT *b = e;
  int i;
  EVTSCRIPT *sc;
  const struct HMTSONG *rec;
  int scene;

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (he_View(e)->exSlot != -1 && cm_GetSlotState(he_View(e)->exSlot) == CM_SLOT_PENDING)
    return;
  he_View(e)->exSlot = -1;
  switch (e->stage) {
  case 0:
    b->bard.song = hmt_RandomSong(b->bard.song);
    b->bard.textOffset = hmt_RandomTextOffset(b->bard.song);
    e->end = ai_Clock;
    e->end.year += util_Random(4) + 3;
    e->end.hour = 0xa;
    e->end.min = 0;
    cm_SendExSetHE(1, e);
    he_View(e)->exSlot = -1;
    return;
  case 1:
    txt_Format(text, TXT_GEDICHT_MSG);
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].id != 0xffff &&
          AICHAR_IS_HUMAN(ai_Chars[i].kind))
        he_Notice(ai_Chars[i].netId, e->id, text, 0, 0x601, "");
    }
    gm_AddTime(&e->end, 0, 5, 0);
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    return;
  case 2:
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 5, 0);
    sc = evt_FindById(b->bard.script);
    if (e->end.hour < 0x14) {
      if (sc == 0 || sc->tag[0] != HE_BARD_MARK) {
        b->bard.script = -1;
        rec = hmt_GetSong(b->bard.song);
        sprintf(text, "%i", rec->textSet);
        scene = d3_CurrentScene;
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        sc = evt_Load("SpecialEvents\\barde\\barde_create.esc");
        if (sc != 0) {
          evt_Share(sc);
          sc->tag[0] = HE_BARD_MARK;
          b->bard.script = sc->id;
          evt_RunScriptArgs(sc, 1, rec->textSet);
          sc->group = 0;
        }
        d3if_SelectScene(scene, 1);
      }
      e->stage = 2;
      if (he_View(e)->gfx != 0 && (ai_Chars[ai_PlayerId].standing & AI_STANDING_BARD_SONG) != 0) {
        he_FreeGfxInfo(he_View(e)->gfx);
        he_View(e)->gfx = 0;
      }
      return;
    }
    if (sc != 0 && sc->tag[0] == HE_BARD_MARK)
      evt_Stop(sc);
    gm_AddTime(&e->end, 0, 5, 0);
    e->stage = 3;
    return;
  case 3:
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].id != 0xffff && (ai_Chars[i].standing & AI_STANDING_BARD_SONG) != 0)
        cm_SendSetField(ai_Chars[i].netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_BARD_SONG);
    }
    e->end = ai_Clock;
    e->end.year++;
    e->end.hour = 6;
    e->end.min = 0;
    if (he_View(e)->gfx != 0) {
      he_FreeGfxInfo(he_View(e)->gfx);
      he_View(e)->gfx = 0;
    }
    he_View(e)->exSlot = cm_SendExSetHE(0, e);
    he_View(e)->exSlot = -1;
    return;
  }
}

struct ORDSTATS;

/* 0x54de60, a Ghidra miss: the init of the population event 0x6d (its run handler he_RunPopulation): the due clock
   is the clock now, the round's count and the newcomer chance are cleared and the event is posted in state 0; it
   does nothing while opts still says the event is not started yet (bit 4) */
void he_StartPopulation(HEEVENT *e) {
  HEEVENT *p = e;

  e->end = ai_Clock;
  p->population.count = 0;
  p->population.chance = 0.0f;
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x54dec0, the run handler of the population event: stage 1 rates the town (ord_GetStatistics: the free room
   (sumA - chars) / sumA, the share without a home col[3]): few homeless (< 0.1) -> stage 2, newcomers; many
   (> 0.3) -> stage 6, deaths; else stage 7 from 15:00. Stage 2 draws against chance every hour until 20:00: a
   newcomer is created (cm_SendCreateCharacter, stage 3: it gets a free home, (51 .. 100) * 32 money and its fields
   2 / 0xc set); stage 6 likewise kills a homeless figure of kind 0 without a workplace (-2000 health); stage 7 gives
   a homeless figure of kind 0 / 1 a free home every ten minutes until 22:00, then the event rests until 6:00. The
   port's: the town's record runs on every machine (he.c he_MakeTownDay), its sends in place */

void he_RunPopulation(HEEVENT *e) {
  HEEVENT *p = e;
  AIBLD *b;
  AICHAR *c;
  int found, zero, id, n, i, j, slot;
  ORDKIND kind;
  ORDSTATS st;
  float x;

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    p->population.chance *= 0.0f;
    p->population.step = 0.0f;
    p->population.count = 0;
    gm_AddTime(&e->end, 0, 0, 5);
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    break;
  case 1:
    ord_GetStatistics(&st);
    x = (float)(st.sumA - st.chars) / st.sumA;
    p->population.chance = 1.0f - x;
    p->population.step = x / (p->population.count + 2);
    gm_AddTime(&e->end, 1, 0, 0);
    if (st.col[3] < 0.1) {
      p->population.chance = (2.0f - st.score) * p->population.chance;
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
      break;
    }
    if (st.col[3] > 0.3) {
      p->population.chance =
          (float)fabs((st.score + 1.0f) * p->population.chance);
      p->population.step = (float)fabs(p->population.step);
      he_View(e)->exSlot = cm_SendExSetHE(6, e);
      break;
    }
    e->end = ai_Clock;
    e->end.hour = 0xf;
    he_View(e)->exSlot = cm_SendExSetHE(7, e);
    break;
  case 2:
    if (ai_Clock.hour >= 0x14) {
      e->end = ai_Clock;
      e->end.min++;
      he_View(e)->exSlot = cm_SendExSetHE(7, e);
      return;
    }
    if (util_RandomF() > p->population.chance) {
      p->population.newcomer = -1;
      slot = cm_SendCreateCharacter(0xff, -1, -1, util_Random(0xc) + 0xf, -1, 0, 0, 2);
      c = cm_GetSlotState(slot) == CM_SLOT_DONE ? (AICHAR *)cm_GetSlotValue(slot) : 0;
      if (c != 0)
        p->population.newcomer = c->netId;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 0, 1);
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      break;
    }
    p->population.chance -= p->population.step;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 1, 0, 0);
    he_View(e)->exSlot = cm_SendExSetHE(2, e);
    break;
  case 3:
    /* the original waited here for the creation's slot; a refused one went on as no newcomer */
    c = gm_FindChar(p->population.newcomer);
    b = 0;
    id = util_Random(2);
    zero = 0;
    if (c == 0) {
      gm_AddTime(&e->end, 1, 0, 0);
      p->population.newcomer = -1;
      he_View(e)->exSlot = cm_SendExSetHE(6, e);
      return;
    }
    found = 0;
    n = 0x100;
    i = util_Random(0x100);
    while (found == 0 && n != 0) {
      b = &ai_Buildings[i];
      if (ai_BldProtos[b->type].kind == gt_PERSONALWOHNUNG &&
          ord_GetKindRecord(b->type, &kind) != 0 &&
          (unsigned short)b->residents < kind.residents)
        found = 1;
      n--;
      i = (i + 1) % 0x100;
    }
    if (found != 0)
      cm_SendBoss(c->netId, b->id);
    cm_SendMoveGoodsUnchecked(c->netId, -1, ai_TownSlot,
                              (util_Random(0x32) + 0x33) << 5);
    cm_BeginFieldBlock(c, c->netId);
    cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, kind), &zero);
    cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, faith), &id);
    cm_SendFieldDeltas();
    e->end = ai_Clock;
    gm_AddTime(&e->end, 1, 0, 0);
    p->population.count++;
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    break;
  case 6:
    if (ai_Clock.hour >= 0x14) {
      e->end = ai_Clock;
      e->end.min++;
      he_View(e)->exSlot = cm_SendExSetHE(7, e);
      return;
    }
    if (util_RandomF() > p->population.chance) {
      i = util_Random(0x300);
      n = 0x300;
      do {
        if (ai_Chars[i].id != 0xffff && ai_Chars[i].lifeState != 0 &&
            ai_Chars[i].kind == AICHAR_WORKER && ai_BuildingOf(ai_Chars[i].workplace) == 0) {
          gm_AddHealth(i, -2000);
          p->population.count++;
          break;
        }
        n--;
        i = (i + 1) % 0x300;
      } while (n != 0);
      p->population.newcomer = -1;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 0x1e, 0);
      he_View(e)->exSlot = cm_SendExSetHE(1, e);
      return;
    }
    p->population.chance -= p->population.step;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 1, 0, 0);
    he_View(e)->exSlot = cm_SendExSetHE(6, e);
    break;
  case 7:
    b = 0;
    found = 0;
    i = util_Random(0x300);
    n = 0x300;
    do {
      if (ai_Chars[i].id != 0xffff && ai_Chars[i].lifeState != 0 &&
          ((ai_Chars[i].kind == AICHAR_WORKER && ai_BuildingOf(ai_Chars[i].residence) == 0) ||
           (ai_Chars[i].kind == AICHAR_FOREMAN && ai_BuildingOf(ai_Chars[i].residence) == 0))) {
        found = 1;
        break;
      }
      n--;
      i = (i + 1) % 0x300;
    } while (n != 0);
    if (found != 0) {
      found = 0;
      n = 0x100;
      j = util_Random(0x100);
      while (found == 0 && n != 0) {
        b = &ai_Buildings[j];
        if (ai_BldProtos[b->type].kind == gt_PERSONALWOHNUNG &&
            ord_GetKindRecord(b->type, &kind) != 0 &&
            (unsigned short)b->residents < kind.residents)
          found = 1;
        n--;
        j = (j + 1) % 0x100;
      }
      if (found != 0)
        cm_SendBoss(ai_Chars[i].netId, b->id);
    }
    gm_AddTime(&e->end, 0, 0xa, 0);
    if (e->end.hour >= 0x16) {
      e->end = ai_Clock;
      e->end.year++;
      e->end.min = 0;
      e->end.hour = 6;
      he_View(e)->exSlot = cm_SendExSetHE(0, e);
      break;
    }
    if (e->end.hour < 0xf) {
      e->end = ai_Clock;
      e->end.min++;
      he_View(e)->exSlot = cm_SendExSetHE(0, e);
      break;
    }
    he_View(e)->exSlot = cm_SendExSetHE(7, e);
    break;
  }
}

/* 0x54e770, the allocation handler of the "Geliebte" (lover) event 0x6f (its run handler he_RunLover): looks up its
   keeper +0xac and its lover +0xb0 (both even while the event is not started yet), then, unless opts still says so
   (bit 4), the due clock is the clock now + a day and the event is posted at once. A gone lover or one already kept
   (AICHAR flag 0x800000) ends it (posted -1); else the lover is marked kept (cm_SendSetField 0x1c8 bit 0x800000), the
   lover's opinion of the keeper rises by 0x32, the rounds / the daily pay / the spare id are set (0 / 2 / -1) and
   the event is posted with the key 2.
   The port's: a shared kind, its alloc in the events' region on every machine, where the original's active copy alone
   ran it: its group and posts in place */
void he_StartLover(HEEVENT *e) {
  HEEVENT *l = e;
  AICHAR *lover = gm_FindChar(l->lover.lover);
  AICHAR *keeper = gm_FindChar(l->lover.keeper);

  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  if (lover == 0) {
    cm_SendExSetHE(-1, e);
    return;
  }
  if ((lover->standing & AI_STANDING_KEPT) != 0) {
    cm_SendExSetHE(-1, e);
    return;
  }
  cm_BeginGroup("Alloc_Geliebte");
  cm_SendSetField(lover->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_KEPT, 0);
  cm_SendRelations(keeper->netId, lover->netId, 0x32, 1);
  cm_EndGroup("Alloc_Geliebte AI");
  l->lover.days = 0;
  l->lover.pay = 2;
  e->lover.affairYear = -1;
  cm_SendExSetHE(HE_LOVER_STARTING, e);
}
/* 0x54e890, the run handler of the lover event ("Geliebte"): stage 2 waits for the posting (cm_GetSlotState: 1 goes
   on, 2 ends it); while the keeper lives, every day the keeper pays the lover (an AP event of -pay with the news
   0xb4 / 0xb5 by the lover's sex) and the rounds count up; stage 1 or a dead keeper ends the affair (the lover's
   flag 0x800000 cleared, at stage 1 the relation falls by (2 + rounds) * 5); stage -2 frees it with the relation
   -(8 + rounds) * 5.
   The port's: a shared kind, run in the events' region on every machine: its sends and posts in place, so stage 2
   goes on as the posting done, and the AP event registered in place (he_AddApEvent). The mistress window's
   buttons (lc.c ai_MistressAffairWindow, stages 1 and 3) reach every machine as player commands (pcmd.h
   pcmd_LoverEnd, pcmd_LoverAffair) */

void he_RunLover(HEEVENT *e) {
  char text[0x200];
  HEEVENT *l = e;
  AICHAR *lover, *keeper;

  lover = gm_FindChar(l->lover.lover);
  keeper = gm_FindChar(l->lover.keeper);
  if (e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage == -2) {
    if (lover != 0) {
      cm_SendSetField(lover->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_KEPT);
      if (keeper != 0)
        cm_SendRelations(keeper->netId, lover->netId, (-8 - l->lover.days) * 5,
                         1);
    }
    he_FreeEvent(e);
    return;
  }
  if (lover == 0) {
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(-1, e);
    return;
  }
  if (e->stage == HE_LOVER_STARTING) {
    gm_AddTime(&e->end, 0, 2, 0);
    cm_SendExSetHE(HE_LOVER_RUNNING, e);
    return;
  }
  if (keeper != 0 && keeper->lifeState != 0) {
    if (e->stage == HE_LOVER_ENDING) {
      cm_SendSetField(lover->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_KEPT);
      cm_SendRelations(keeper->netId, lover->netId, (-2 - l->lover.days) * 5,
                       1);
      gm_AddTime(&e->end, 0, 2, 0);
      cm_SendExSetHE(-1, e);
      return;
    }
    if (e->stage == HE_LOVER_AFFAIR) {
      e->end = ai_Clock;
      cm_SendExSetHE(HE_LOVER_RUNNING, e);
      return;
    }
    if (lover->sex == 1)
      txt_Format(text, TXT_M_VERSCHIEDENE_GELIEBTE, lover->id);
    else
      txt_Format(text, TXT_M_VERSCHIEDENE_GELIEBTE + 1, lover->id);
    he_AddApEvent(e->charId, text, -l->lover.pay, 0);
    l->lover.days++;
    gm_AddTime(&e->end, 0x18, 0, 0);
    cm_SendExSetHE(HE_LOVER_RUNNING, e);
    return;
  }
  cm_SendSetField(lover->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_KEPT);
  gm_AddTime(&e->end, 0, 2, 0);
  cm_SendExSetHE(-1, e);
}
/* 0x54eb80, a Ghidra miss: the figure record test of the street simulation: alive, kind below 10, and (0x47e840 or
   0x47e7f0 non zero). The original's two gates chose this machine's copy of the simulation and could pick two
   machines for one character (a worker by his owner's netId share and by his own, a human by his own machine and his
   netId share), each simulating his disease; the port's town simulation runs every character once, keeping only the
   gates' leaving out of the history's characters (a worker counts whatever his flags, as 0x47e840 let him) */

int he_IsSimCandidate(AICHAR *rec) {
  AICHAR *c = rec;

  if (c->id == 0xffff)
    return 0;
  if (c->lifeState == 0)
    return 0;
  if (c->kind >= AICHAR_FIRST_SPECIAL)
    return 0;
  return c->kind == AICHAR_WORKER || c->kind == AICHAR_FOREMAN || !AI_IS_HISTORY_CHAR(c);
}
/* 0x54ebd0, the run handler of the disease simulation, event 0x70 (HEEVENT.sim*, the twin of he_RunAccidentSim; the
   text "RunSimKrankheiten: calculating at <Day ..>" is formatted and never shown). Freed (stage -2) it frees the event.
   A round starts with a random stride of 16 numbers prime to 0x300 and a random first character; each run (stage
   0) visits the next 12 characters of the round: a candidate (he_IsSimCandidate) falls ill when a roll of 0 .. 100
   stays below its risk: without a home 25 - 10 * random (three quarters of it with the item 0x2b3), less the home's
   skill 8 * 0.0125 * 20 (0.02 for a home of kind other than 2). gm_CatchDisease draws the disease and its health;
   a worker whose building has an owner is reported (he_CharIllness), else a player figure (kind 6 / 7) healthier
   than that hears the news 0x163c. After all 0x300 the round is over: due the next day at 10:00, else due in 30
   minutes, the next day at 10:00 once that is 18:00 or later. The port's: the town's one record, run in the events'
   region (he.h he_KindShared), its news a notice */
void he_RunDiseaseSim(HEEVENT *e) {
  AICHAR *c;
  AIBLD *b;
  int n, cur, kind;
  float roll, immunity, risk, health;
  int primes[16];
  char text[0x200];

  if (e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  txt_Format(text,
             (intptr_t)"-------> RunSimKrankheiten: calculating at <Day = %i "
                       "Time = %i.2:%i.2>",
             ai_Clock.year, ai_Clock.hour, ai_Clock.min);
  if (e->townSim.step == 0) {
    primes[0] = 1;
    primes[1] = 3;
    primes[2] = 5;
    primes[3] = 7;
    primes[4] = 0xb;
    primes[5] = 0xd;
    primes[6] = 0x11;
    primes[7] = 0x13;
    primes[8] = 0x2ed;
    primes[9] = 0x2ef;
    primes[10] = 0x2f3;
    primes[11] = 0x2f5;
    primes[12] = 0x2f9;
    primes[13] = 0x2fb;
    primes[14] = 0x2fd;
    primes[15] = 0x2ff;
    e->townSim.step = primes[util_Random(0x10)];
    e->townSim.cursor = util_Random(0x300);
  }
  if (e->stage != 0)
    return;
  cur = e->townSim.cursor;
  for (n = 12; n != 0; n--) {
    c = &ai_Chars[cur];
    if (he_IsSimCandidate(c) != 0) {
      roll = util_RandomF() * 100.0f;
      risk = 0.0f;
      immunity = 0.0f;
      if (ai_BuildingOf(ai_Chars[cur].residence) != 0) {
        if (ai_BldProtos[ai_BuildingOf(ai_Chars[cur].residence)->type].kind == gt_WOHNUNG)
          immunity =
              20.0f * (gm_BuildingSkill(ai_BuildingOf(ai_Chars[cur].residence), 8, 1) * 0.0125f);
        else
          immunity =
              20.0f * (gm_BuildingSkill(ai_BuildingOf(ai_Chars[cur].residence), 8, 1) * 0.02f);
      } else
        risk = (float)(25.0 - util_RandomF() * 20.0f * 0.5);
      if (ai_InventoryHas(c, ob_WOLLUMHANG) != 0)
        risk *= 0.75f;
      if (roll < risk - immunity && gm_CatchDisease(c, &kind, &health) != 0) {
        b = ai_BuildingOf(ai_Chars[cur].workplace);
        if (b != 0 && b->owner != 0xffff && &ai_Chars[b->owner] != 0)
          he_CharIllness(e, c, &ai_Chars[b->owner], b, kind, health);
        else if (gm_CharacterHealth(c) > health &&
                 AICHAR_IS_HUMAN(ai_Chars[cur].kind)) {
          txt_Format(text, TXT_NEV_SPIELER_KRANK,
                     kind + TXT_NEV_ARBEITER_KRANK_TOD);
          he_Notice(ai_Chars[cur].netId, -1, text, 0, 0x5f7, "");
        }
      }
    }
    cur = (e->townSim.step + cur) % 0x300;
    e->townSim.done++;
  }
  e->townSim.cursor = cur;
  if (e->townSim.done >= 0x300) {
    e->end.hour = 0xa;
    e->townSim.cursor = 0;
    e->townSim.step = 0;
    e->townSim.done = 0;
    e->end.year++;
    return;
  }
  gm_AddTime(&e->end, 0, 0x1e, 0);
  if (e->end.hour >= 0x12) {
    e->end.min = 0;
    e->end.hour = 0xa;
    e->end.year++;
  }
}
/* 0x54ef70, the init of the "Dunkle Ecke" (dark corner) robbery event 0x74: no carrier, a random walk over the
   buildings, 5 + random(4) steps, due a minute from now; it ends at once when another player's robbery runs at the
   same victim, or the victim building or its job table (object 0x12c) is gone; else the job table gets the year,
   and the carrier figure (cm_SendSpawnCharacter 0xe "DunkleEcke") is spawned at the victim.
   The port's: a shared kind, its alloc in the events' region on every machine, no copies (no opts 4): its draws from
   the events' stream, the group applied in place at its end, so the carrier's netId is kept at once (the original
   kept the spawn's slot for its run's stage 0) */

void he_StartDarkCorner(HEEVENT *e) {
  HEEVENT *d = e;
  HEEVENT *o;
  AIBLD *bld;
  AIOBJ *jt;
  AICHAR *c;
  int slot;

  d->darkCorner.carrier = -1;
  d->darkCorner.cursor = util_Random(0x100);
  d->darkCorner.step = ai_RandomStrides[util_Random(0x10)];
  d->darkCorner.steps = util_Random(4) + 5;
  d->darkCorner.loot = 0;
  d->darkCorner.target = -1;
  e->end = ai_Clock;
  e->start = ai_Clock;
  gm_AddTime(&e->end, 0, 1, 0);
  for (o = he_FindEvent(1, 0, HE_DUNKLE_ECKE); o != 0; o = he_NextEvent()) {
    if (o->id != e->id && o->darkCorner.victim == d->darkCorner.victim) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
  }
  gm_FindById(&bld, 0, 0, d->darkCorner.victim);
  if (bld == 0 || (jt = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_DUNKLE_ECKE)) == 0) {
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
  {
    int year;

    year = ai_Clock.year;
    cm_BeginFieldBlock(jt, jt->objId);
    cm_AddFieldDelta(4, 1, (char *)&jt->corner.orderYear - cm_FieldObject, &year);
    cm_SendFieldDeltas();
  }
  cm_BeginGroup("Dunkle Ecke");
  slot = cm_SendSpawnCharacter(AICHAR_SPAWN_CARRIER, bld->id, -1, 0, 0, 0, "DunkleEcke");
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
  cm_EndGroup("Dunkle Ecke");
  c = slot != -1 ? (AICHAR *)cm_GetSlotValue(slot) : 0;
  if (c != 0)
    d->darkCorner.carrier = c->netId;
}

/* the port's: the open crimes of others since the robbery's start (state 1, not the victim owner's) the dark corner
   takes as proofs, up to want of them into loot, the lowest crime ids first; their count. The original walked
   ai_Crimes from a random slot with a random stride (0x54f632, 0x54f901) */
static int he_DarkCornerProofs(const HEEVENT *e, const AIBLD *bld, int want, int *loot) {
  int i, k, pick, last = -1;

  for (k = 0; k < want; k++) {
    pick = -1;
    for (i = 0; i < 0x200; i++)
      if (ai_Crimes[i].id != -1 && ai_Crimes[i].id > last && ai_Crimes[i].state == 1 &&
          ai_Crimes[i].culprit != (int)ai_Chars[bld->owner].netId &&
          gm_CompareTime(&e->start, &ai_Crimes[i].time) != 1 &&
          (pick == -1 || ai_Crimes[i].id < ai_Crimes[pick].id))
        pick = i;
    if (pick == -1)
      break;
    last = loot[k] = ai_Crimes[pick].id;
  }
  return k;
}
/* 0x54f160, the run handler of the "Dunkle Ecke" robbery event 0x74 (HEEVENT.darkCorner*): stage 0 waits for the
   carrier figure (its id once spawned, else a day later stage 4); stage 1 walks the buildings to the next target of a
   kind in the mask 0x1a7fcc3a6 other than the victim ("Dunkle Ecke: next target = %G") and sends the carrier there;
   stage 2 waits until it is at the door, counts the steps down and raises the loot level by the chance of the
   target owner's skill 2, then sends the carrier on (stage 1) or, its steps done, to the victim (stage 3); stage 3
   at the victim (stage 4 at once) takes up to loot (0 .. 3; stage 4 draws it against the victim owner's skill 2)
   open crimes of others from ai_Crimes as proofs (cm_SendProofExecuted), writes them into the victim's job table
   and tells its owner (the news 0x18a9 / 0x18aa); freed with the flag 2 it removes the carrier.
   @original the stage 2 reads the skill of a target's owner unchecked (gm_GetSkill of ai_Chars[0xffff], 0x54f482);
   the walk takes ownerless buildings of its kinds too (an empty house, the town hall).
   The port's: a shared kind, run in the events' region on every machine: its draws from the events' stream, its sends
   in place, its news notices; the carrier, kept by the alloc, is killed by every machine's run, where the original's
   active copy killed it (its passive copies had no carrier). An ownerless target counts a skill of 0, where the
   port's read would leave the character table, each machine's own memory. The proofs are the lowest crime ids
   (he_DarkCornerProofs) */

void he_RunDarkCorner(HEEVENT *e) {
  char text[0x400];
  HEEVENT *d = e;
  AIBLD *bld;
  AICHAR *c;
  AIOBJ *jt;
  unsigned lo, hi;
  const AIBLDPROTO *bt;
  int n, idx, i, k;
  int loot[3];
  float skill;

  if (e->stage == -1 || e->stage == -2) {
    c = gm_FindChar(d->darkCorner.carrier);
    if (c != 0) {
      cm_SendChrStop(c->netId);
      cm_SendKillCharacter(c->netId, 1);
    }
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    if (gm_FindChar(d->darkCorner.carrier) != 0) {
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(1, e);
      return;
    }
    gm_AddTime(&e->end, 0x18, 0, 0);
    he_View(e)->exSlot = cm_SendExSetHE(4, e);
    return;
  case 1:
    idx = d->darkCorner.cursor;
    n = 0x100;
    do {
      bld = &ai_Buildings[idx];
      lo = 0;
      bt = &ai_BldProtos[bld->type];
      hi = 0;
      if ((unsigned char)bt->kind > 0x1f)
        hi = 1 << ((unsigned char)bt->kind - 0x20);
      else
        lo = 1 << (unsigned char)bt->kind;
      if (((lo & 0xa7fcc3a6) != 0 || (hi & 1) != 0) &&
          bld->id != d->darkCorner.victim)
        break;
      bld = 0;
      n--;
      idx = (idx + d->darkCorner.step) % 0x100;
    } while (n != 0);
    d->darkCorner.cursor = (d->darkCorner.step + idx) % 0x100;
    if (bld == 0) {
      gm_AddTime(&e->end, 0, 1, 0);
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    txt_Format(text, (intptr_t)"Dunkle Ecke: next target = %G", bld);
    c = gm_FindChar(d->darkCorner.carrier);
    if (c != 0) {
      cm_SendChrStop(c->netId);
      cm_SendChrGotoBuilding(c->netId, bld->id, -1, 0, 1, "Dunkle Ecke");
      gm_AddTime(&e->end, 0, 5, 0);
      d->darkCorner.target = bld->id;
      he_View(e)->exSlot = cm_SendExSetHE(2, e);
      return;
    }
    gm_AddTime(&e->end, 0, 1, 0);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  case 2:
    gm_FindById(&bld, 0, 0, d->darkCorner.target);
    gm_AddTime(&e->end, 0, 5, 0);
    if (bld == 0) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    c = gm_FindChar(d->darkCorner.carrier);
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
    d->darkCorner.steps--;
    skill = bld->owner != 0xffff ? gm_GetSkill(&ai_Chars[bld->owner], 2) : 0.0f;
    if (d->darkCorner.loot < 1)
      d->darkCorner.loot++;
    else
      d->darkCorner.loot += util_RandomF() * 0.5f < skill ? 1 : 0;
    if (d->darkCorner.loot > 2)
      d->darkCorner.steps = 0;
    gm_FindById(&bld, 0, 0, d->darkCorner.victim);
    if (bld == 0 || bld->owner == 0xffff) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    if (d->darkCorner.steps <= 0) {
      cm_SendChrStop(c->netId);
      cm_SendChrGotoBuilding(c->netId, bld->id, d->darkCorner.room, 0, 0,
                             "Dunkle Ecke");
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    he_View(e)->exSlot = cm_SendExSetHE(1, e);
    return;
  case 3:
    gm_AddTime(&e->end, 0, 5, 0);
    gm_FindById(&bld, 0, 0, d->darkCorner.victim);
    if (bld == 0 || bld->owner == 0xffff) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    c = gm_FindChar(d->darkCorner.carrier);
    if (c != 0 && sv_IsAtDoor(c, bld) == 0) {
      e->stage = 3;
      gm_AddTime(&e->end, 0, 5, 0);
      he_View(e)->exSlot = cm_SendExSetHE(3, e);
      return;
    }
    d->darkCorner.loot = MAX(MIN(d->darkCorner.loot, 3), 0);
    if (d->darkCorner.loot != 0) {
      loot[0] = -1;
      loot[1] = -1;
      loot[2] = -1;
      i = he_DarkCornerProofs(e, bld, d->darkCorner.loot, loot);
      d->darkCorner.loot = i;
      for (k = 0; k < i; k++)
        cm_SendProofExecuted(loot[k], ai_Chars[bld->owner].netId);
      jt = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_DUNKLE_ECKE);
      if (jt != 0) {
        cm_BeginFieldBlock(jt, jt->objId);
        for (k = 0; k < 3; k++)
          cm_AddFieldDelta(4, 1, (char *)&jt->corner.evidence[k] - cm_FieldObject,
                           &loot[k]);
        cm_SendFieldDeltas();
      }
    }
    if (d->darkCorner.loot != 0) {
      txt_Format(text, TXT_MN_DUNKLE_ECKE_EVENT);
      he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5ec, bld->id, d->darkCorner.room, 0, "");
    } else {
      txt_Format(text, TXT_MN_DUNKLE_ECKE_EVENT + 1);
      he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5ec, bld->id, d->darkCorner.room, 0, "");
    }
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    break;
  case 4:
    gm_FindById(&bld, 0, 0, d->darkCorner.victim);
    if (bld == 0 || bld->owner == 0xffff) {
      he_View(e)->exSlot = cm_SendExSetHE(-1, e);
      return;
    }
    d->darkCorner.loot = 0;
    for (k = 3; k != 0; k--) {
      float s = gm_GetSkill(&ai_Chars[bld->owner], 2);
      d->darkCorner.loot += util_RandomF() * 0.66f < s ? 1 : 0;
    }
    if (d->darkCorner.loot != 0) {
      loot[0] = -1;
      loot[1] = -1;
      loot[2] = -1;
      i = he_DarkCornerProofs(e, bld, d->darkCorner.loot, loot);
      d->darkCorner.loot = i;
      for (k = 0; k < i; k++)
        cm_SendProofExecuted(loot[k], ai_Chars[bld->owner].netId);
      jt = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_DUNKLE_ECKE);
      if (jt != 0) {
        cm_BeginFieldBlock(jt, jt->objId);
        for (k = 0; k < 3; k++)
          cm_AddFieldDelta(4, 1, (char *)&jt->corner.evidence[k] - cm_FieldObject,
                           &loot[k]);
        cm_SendFieldDeltas();
      }
    }
    if (d->darkCorner.loot != 0) {
      txt_Format(text, TXT_MN_DUNKLE_ECKE_EVENT);
      he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5ec, bld->id, d->darkCorner.room, 0, "");
    } else {
      txt_Format(text, TXT_MN_DUNKLE_ECKE_EVENT + 1);
      he_NoticeQuickjump(ai_Chars[bld->owner].netId, -1, text, 0, 0x5ec, bld->id, d->darkCorner.room, 0, "");
    }
    e->end = ai_Clock;
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
}

/* 0x54fb50, a Ghidra miss: the init of the effect event: the object +0xac (0x4fea50) must have a scene record (+0x61) and the effect word +0xc2 a table record (0x5ba620) with a duration (+4): +0xb4 = now + that duration (0x4fe140), +0xb0 = 0, state 0; else the event is freed */
void he_StartEffectEvent(HEEVENT *e) {
  AIBLD *bld;
  G9DOMIZIL *d;

  gm_FindById(&bld, 0, 0, e->effect.building);
  if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 &&
      (d = ai_FindUsableGood(e->effect.good)) != 0) {
    if (d->minutes != 0) {
      e->effect.end = ai_Clock;
      gm_AddTime(&e->effect.end, 0, d->minutes, 0);
      he_View(e)->effectObj = 0;
      e->stage = 0;
      return;
    }
  }
  he_FreeEvent(e);
}
/* 0x54fc00, the smoke emitter of the effect event: creates the effect 0x177 ("Rauch", the colour 0x64ffa0, a
   30 / 2 / 7.5 / 0.4 / 1 emitter) on the scene record (AIBLD.object) of the building o and returns its handle */

D3PARTSYS *he_CreateSmokeEffect(AIBLD *o) {
  AIBLD *bld = o;
  unsigned char col[4];
  int *color = (int *)col;
  D3VECTOR4 v;

  col[2] = 0xa0;
  col[1] = 0xff;
  col[0] = 0x64;
  v.x = 0.0f;
  v.y = 200.0f;
  v.z = 0.0f;
  return d3t_CreateEmitter(AI_BLD_VIEW(bld)->object, "Rauch", 1, *color, &v.v, 0x12c, 1,
                           30.0f, 2.0f, 7.5f, 0.4f, 1.0f);
}
/* 0x54fc70, the points emitter of the effect event (like he_CreateSmokeEffect, the other colour 0x321e50 and
   size): creates the effect 0x178 ("punkte_nm_2", a 50 / 1 / 2 / 0.5 / 0.5 emitter) on the scene record
   (AIBLD.object) of the building o and returns its handle */

D3PARTSYS *he_CreatePointsEffect(AIBLD *o) {
  AIBLD *bld = o;
  unsigned char col[4];
  int *color = (int *)col;
  D3VECTOR4 v;

  col[2] = 0x50;
  col[1] = 0x1e;
  col[0] = 0x32;
  v.x = 0.0f;
  v.y = 50.0f;
  v.z = 0.0f;
  return d3t_CreateEmitter(AI_BLD_VIEW(bld)->object, "punkte_nm_2", 1, *color, &v.v, 0x12c,
                           1, 50.0f, 1.0f, 2.0f, 0.5f, 0.5f);
}
/* the port's: the callback of an effect's emitter whose event has ended (he_RunEffectEvent): it spawns no more, and
   once its particles have run out (flag 2) it returns 0, so that the drawing deletes it (par_Draw, par_StepAll) */
static char he_EffectRunOutCB(D3PARTSYS *ps, unsigned long time) {
  d3t_EmitterCB(ps, time);
  return (ps->flags & 2) == 0;
}

/* the port's: this machine's emitter of the effect event e on its building (he_RunEffectEvent's stage 0), each
   machine's display; none where the building has no scene object */
static void he_ShowEffect(HEEVENT *e) {
  AIBLD *bld;
  int scene;

  gm_FindById(&bld, 0, 0, e->effect.building);
  if (bld == 0 || AI_BLD_VIEW(bld)->object == 0)
    return;
  scene = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  if (e->effect.good == ob_KROETENSCHLEIM)
    he_View(e)->effectObj = he_CreateSmokeEffect(bld);
  else if (e->effect.good == ob_UNKENDUNK)
    he_View(e)->effectObj = he_CreatePointsEffect(bld);
  d3if_SelectScene(scene, 1);
}

/* 0x54fce0, the run handler of the effect event 0x76: stage 0 creates the emitter on the building's scene object
   (he_CreateSmokeEffect for the Domizil good 0x177, he_CreatePointsEffect for 0x178, in scene 0) and goes on to 1
   (no emitter: -1); stage 1 waits for the end time effect.end, then stops the emitter's spawning and goes to 2; stage
   2 waits until the emitter has run out (flag 2) and ends; freed (-1 / -2) it deletes a valid emitter.
   The port's: a shared kind, run in the events' region on every machine. The emitter (effectObj) is each machine's
   display: its particles spawn per drawn frame, so its run-out came at another time on each machine and not at all
   where the town was not drawn. The stages go by the game's time alone: a good without an effect ends at stage 0, a
   machine without the emitter makes it again during stage 1, and stage 2 lasts one pass. The stopped emitter runs
   out on its own (he_EffectRunOutCB) as it did while the original's stage 2 waited, so it shows as it did */

void he_RunEffectEvent(HEEVENT *e) {
  AIBLD *bld;
  int scene;

  switch (e->stage) {
  case 0:
    gm_FindById(&bld, 0, 0, e->effect.building);
    if (bld == 0 || AI_BLD_VIEW(bld)->object == 0) {
      he_FreeEvent(e);
      return;
    }
    if (e->effect.good != ob_KROETENSCHLEIM && e->effect.good != ob_UNKENDUNK) {
      e->stage = -1;
      return;
    }
    he_ShowEffect(e);
    e->stage = 1;
    return;
  case 1:
    if (gm_CompareTime(&ai_Clock, &e->effect.end) == 1) {
      if (he_View(e)->effectObj != 0 && mem_IsValid(he_View(e)->effectObj) != 0) {
        he_View(e)->effectObj->spawnCount = 0;
        he_View(e)->effectObj->callback = he_EffectRunOutCB;
      }
      he_View(e)->effectObj = 0;
      e->stage = 2;
      return;
    }
    if (he_View(e)->effectObj == 0)
      he_ShowEffect(e);
    return;
  case 2:
    e->stage = -1;
    return;
  case -2:
  case -1:
    gm_FindById(&bld, 0, 0, e->effect.building);
    if (he_View(e)->effectObj != 0 && mem_IsValid(he_View(e)->effectObj) != 0) {
      scene = d3_CurrentScene;
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      par_Delete(he_View(e)->effectObj);
      d3if_SelectScene(scene, 1);
    }
    he_FreeEvent(e);
    return;
  }
}
/* 0x54fe80, the init of the send-home event 0x77 (its run handler he_RunSendHomeEvent): the due clock is now and
   sendHome.until (+0xb0) is now + the minutes of the Domizil record 0x178; without that record (or without minutes) the
   event is freed. The port's: a shared kind, made on every machine, where the original's was its user's machine's
   alone */

void he_StartSendHomeEvent(HEEVENT *e) {
  G9DOMIZIL *goods;

  e->end = ai_Clock;
  goods = ai_FindUsableGood(ob_UNKENDUNK);
  if (goods != 0 && goods->minutes != 0) {
    e->sendHome.until = ai_Clock;
    gm_AddTime(&e->sendHome.until, 0, goods->minutes, 0);
    return;
  }
  he_FreeEvent(e);
}
/* 0x54ff20, the run handler of the send-home event 0x77 (its init 0x54fe80): every 30 minutes until sendHome.until,
   each living character standing in the building bldId and sent there (model->bldId) who has a home goes home with a
   chance of one half: its action is cleared (messages 0x47 / 0x4d) and it walks to its home object ("Unkendunk");
   a missing building or a freed event (-1 / -2) frees it. The port's: a shared kind, run in the events' region on
   every machine: its draws from the events' stream, its sends in place */

void he_RunSendHomeEvent(HEEVENT *e) {
  AIBLD *bld;
  AIOBJ *home;
  AICHAR *c;
  int i;

  if (e->stage < -2)
    return;
  if (e->stage < 0) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage != 0)
    return;
  bld = gm_FindBuildingById(e->sendHome.building);
  if (bld == 0) {
    he_FreeEvent(e);
    return;
  }
  for (i = 0; i < 768; i++) {
    if (ai_Chars[i].lifeState > 0 && AI_SCENE(&ai_Chars[i]) != 0 &&
        ai_BuildingOf(ai_Chars[i].workplace) == bld && ai_BuildingOf(ai_Chars[i].residence) != 0 &&
        util_RandomF() > 0.5 && AI_SCENE(&ai_Chars[i])->group == e->sendHome.building) {
      c = &ai_Chars[i];
      home = gm_HomeObject(ai_BuildingOf(c->residence));
      cm_SendCharClear(c->netId, 0, 0);
      cm_SendCharHalt(c->netId);
      if (home != 0)
        cm_SendChrGotoBuilding(c->netId, ai_BuildingOf(c->residence)->id, home->objId, 0, 0,
                               "Unkendunk");
    }
  }
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 0x1e, 0);
  if (gm_CompareTime(&ai_Clock, &e->sendHome.until) == 1)
    he_FreeEvent(e);
}

/* 0x550070, creates the reaper object ("Sensenmann", in scene 0) of the reaper event: both buildings reaper.from and
   reaper.to must have a 3D object with a mesh driver; the first time it stands above reaper.from's object (its height
   + 80) turned (y angle) towards the same point above reaper.to's, later at the cached reaper.pos / reaper.rot; the
   object's position and angles are cached (reaper.placed = 1), its flags set and "*sensenmann.baf" played, the clock
   reaper.clock started (the port's: only the first time). 1 = created, 0 = a building or the object missing */
int he_CreateReaper(HEEVENT *e) {
  int scene = d3_CurrentScene;
  AIBLD *bld, *from, *to;
  D3VECTOR4 pos, target, rot,
      dir; /* padded to 16 bytes, as the engine keeps them */
  D3OBJECT *obj;
  int placed;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  gm_FindById(&bld, 0, 0, e->reaper.from);
  if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->info != 0 &&
      AI_BLD_VIEW(bld)->object->info->mesh != 0) {
    from = bld;
    gm_FindById(&bld, 0, 0, e->reaper.to);
    if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->info != 0 &&
        AI_BLD_VIEW(bld)->object->info->mesh != 0) {
      to = bld;
      if (e->reaper.placed == 0) {
        d3_PointToWorld(AI_BLD_VIEW(from)->object, &AI_BLD_VIEW(from)->object->pos, &pos.v);
        pos.y = pos.y + AI_BLD_VIEW(from)->object->info->mesh->radius + 80.0f;
        d3_PointToWorld(AI_BLD_VIEW(to)->object, &AI_BLD_VIEW(to)->object->pos, &target.v);
        target.y = target.y + AI_BLD_VIEW(to)->object->info->mesh->radius + 80.0f;
        rot.x = 0.0f;
        rot.y = 0.0f;
        rot.z = 0.0f;
        dir.x = target.x - pos.x;
        dir.y = target.y - pos.y;
        dir.z = target.z - pos.z;
        rot.y = d3_VecAngle2(&d3_ZAxis.v, &dir.v);
      } else {
        rot.x = e->reaper.rot.x;
        rot.y = e->reaper.rot.y;
        rot.z = e->reaper.rot.z;
        pos.x = e->reaper.pos.x;
        pos.y = e->reaper.pos.y;
        pos.z = e->reaper.pos.z;
        d3_PointToWorld(AI_BLD_VIEW(to)->object, &AI_BLD_VIEW(to)->object->pos, &target.v);
        target.y = target.y + AI_BLD_VIEW(to)->object->info->mesh->radius + 80.0f;
        dir.x = target.x - pos.x;
        dir.y = target.y - pos.y;
        dir.z = target.z - pos.z;
      }
      obj = d3_CreateObject(0, &pos.v, &rot.v, "Sensenmann");
      he_View(e)->reaper = obj;
      if (obj != 0) {
        placed = e->reaper.placed;
        e->reaper.placed = 1;
        e->reaper.rot.x = obj->rotation.x;
        e->reaper.rot.y = obj->rotation.y;
        e->reaper.rot.z = obj->rotation.z;
        e->reaper.pos.x = obj->pos.x;
        e->reaper.pos.y = obj->pos.y;
        e->reaper.pos.z = obj->pos.z;
        obj->D3OF_SCENESAVED_B &= ~D3OF_SCENESAVED;
        he_View(e)->reaper->stateFlags |= D3OF_TRANSIENT;
        he_View(e)->reaper->flags &= ~D3OF_INQUAD;
        d3t_PlayAnim(he_View(e)->reaper, "*sensenmann.baf", 1);
        /* the port's: a flight that goes on (the object made again after a load) keeps its clock, which counts the
           game's tick and comes with the save, so its next step covers the time since its last one as without the
           load; the original restarted it here, the step after a load moved nothing */
        if (!placed)
          e->reaper.clock = tb_GameTicks;
        d3if_SelectScene(scene, 1);
        return 1;
      } else {
        d3if_SelectScene(scene, 1);
        return 0;
      }
    }
  }
  d3if_SelectScene(scene, 1);
  return 0;
}

/* 0x550370, one step of the reaper's flight to the building reaper.to (in scene 0): while the object follows a path
   animation only the clock reaper.clock is refreshed; else the target is the point 80 above the ground under
   reaper.to's object: closer than 45 (horizontally) the flight ends (reaper.placed = 0, returns 2); otherwise the
   object moves along the direction by the time since reaper.clock times a speed of 0.5 + 0.25 per cm_SpeedLevel,
   rising (0.978 per time unit, with a tenth of the step) while it is less than 80 above the ground there, and its
   position and angles are cached; 1 = flying, 0 = the object or the building missing */
int he_MoveReaper(HEEVENT *e) {
  int scene = d3_CurrentScene;
  AIBLD *bld;
  D3VECTOR4 target, at, dir;
  float dist, step;
  int ret;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  if (he_View(e)->reaper != 0 && he_View(e)->reaper->info != 0 && he_View(e)->reaper->info->mesh != 0) {
    gm_FindById(&bld, 0, 0, e->reaper.to);
    if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->info != 0 &&
        AI_BLD_VIEW(bld)->object->info->mesh != 0) {
      if (he_View(e)->reaper->path != 0) {
        e->reaper.clock = tb_GameTicks;
        d3if_SelectScene(scene, 1);
        return 1;
      }
      d3_PointToWorld(AI_BLD_VIEW(bld)->object, &AI_BLD_VIEW(bld)->object->pos, &target.v);
      d3_PointToWorld(he_View(e)->reaper, &he_View(e)->reaper->pos, &at.v);
      dir.x = target.x - at.x;
      /* @original: the full difference, then flattened; the dead y difference
         reads at.y before dir.y's first store, which sets the fld order of
         target.y = dir.y + at.y below */
      dir.y = target.y - at.y;
      dir.y = 0.0f;
      dir.z = target.z - at.z;
      dist = (float)sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
      {
        int x, z;
        float ground;

        d3_GetHeightAt(d3_Scenes_afa5[0].hmap, &target.v, &x, &z, &ground);
        target.y = ground + 80.0f;
      }
      dir.x = target.x - at.x;
      dir.y = target.y - at.y;
      dir.z = target.z - at.z;
      if (dist < 45.0f) {
        ret = 2;
        e->reaper.placed = 0;
      } else {
        D3SM *hm = d3_Scenes_afa5[0].hmap;
        int x, z;
        float h;

        ret = 1;
        step = (float)tb_GameTicks - e->reaper.clock;
        step = ((float)cm_GetSpeedLevel() * 0.25f + 0.5f) * step;
        e->reaper.clock = tb_GameTicks;
        d3_Normalize(&dir.v);
        dir.x = step * dir.x;
        dir.y = step * dir.y;
        dir.z = step * dir.z;
        target.x = dir.x + at.x;
        target.y = dir.y + at.y;
        target.z = dir.z + at.z;
        d3_GetHeightAt(hm, &target.v, &x, &z, &h);
        if (h + 80.0f > target.y) {
          target.y = step * 0.978 + target.y;
          target.x = step * dir.x * 0.1f + at.x;
          target.z = step * dir.z * 0.1f + at.z;
        }
        e->reaper.rot.x = he_View(e)->reaper->rotation.x;
        e->reaper.rot.y = he_View(e)->reaper->rotation.y;
        e->reaper.rot.z = he_View(e)->reaper->rotation.z;
        e->reaper.pos.x = target.x;
        e->reaper.pos.y = target.y;
        e->reaper.pos.z = target.z;
        d3_SetObjectPos(he_View(e)->reaper, &target.v);
      }
      d3if_SelectScene(scene, 1);
      return ret;
    }
  }
  d3if_SelectScene(scene, 1);
  return 0;
}
/* 0x5506c0, turns the reaper towards its next target: both the reaper object and the building reaper.to's object
   need a mesh driver; the target is the point above reaper.to's object (its height + 80), the object's angles are
   set from the direction to it (d3_VecAngle2 writes them), cached in reaper.rot with the reaper's own world
   position in reaper.pos, and reaper.placed = 1. 1 = done, 0 = an object missing */
int he_AimReaper(HEEVENT *e) {
  int scene = d3_CurrentScene;
  AIBLD *bld;
  D3VECTOR4 target, at, dir;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  if (he_View(e)->reaper != 0 && he_View(e)->reaper->info != 0 && he_View(e)->reaper->info->mesh != 0) {
    gm_FindById(&bld, 0, 0, e->reaper.to);
    if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->info != 0 &&
        AI_BLD_VIEW(bld)->object->info->mesh != 0) {
      d3_PointToWorld(AI_BLD_VIEW(bld)->object, &AI_BLD_VIEW(bld)->object->pos, &target.v);
      target.y = target.y + AI_BLD_VIEW(bld)->object->info->mesh->radius + 80.0f;
      d3_PointToWorld(he_View(e)->reaper, &he_View(e)->reaper->pos, &at.v);
      dir.x = target.x - at.x;
      dir.y = target.y - at.y;
      dir.z = target.z - at.z;
      d3_VecAngle2(&dir.v, &he_View(e)->reaper->rotation);
      e->reaper.rot.x = he_View(e)->reaper->rotation.x;
      e->reaper.rot.y = he_View(e)->reaper->rotation.y;
      e->reaper.rot.z = he_View(e)->reaper->rotation.z;
      e->reaper.pos.x = at.x;
      e->reaper.pos.y = at.y;
      e->reaper.pos.z = at.z;
      e->reaper.placed = 1;
      d3if_SelectScene(scene, 1);
      return 1;
    }
  }
  d3if_SelectScene(scene, 1);
  return 0;
}

/* 0x550850, turns the reaper around towards the building reaper.to once it arrived: both objects need a mesh driver;
   the angle between the object's forward axis (its z axis in the world) and the direction to the point above
   reaper.to's object (its height + 80) is added to its y angle, and d3t_PlaceObjectV moves it to its own position
   with those angles over 0x78 (flags 8). 1 = done, 0 = an object missing */
int he_TurnReaper(HEEVENT *e) {
  int scene = d3_CurrentScene;
  AIBLD *bld;
  D3VECTOR4 rot, target, at, dir;
  float angle;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  if (he_View(e)->reaper != 0 && he_View(e)->reaper->info != 0 && he_View(e)->reaper->info->mesh != 0) {
    gm_FindById(&bld, 0, 0, e->reaper.to);
    if (bld != 0 && AI_BLD_VIEW(bld)->object != 0 && AI_BLD_VIEW(bld)->object->info != 0 &&
        AI_BLD_VIEW(bld)->object->info->mesh != 0) {
      d3_PointToWorld(AI_BLD_VIEW(bld)->object, &AI_BLD_VIEW(bld)->object->pos, &target.v);
      target.y = target.y + AI_BLD_VIEW(bld)->object->info->mesh->radius + 80.0f;
      d3_PointToWorld(he_View(e)->reaper, &he_View(e)->reaper->pos, &at.v);
      dir.x = target.x - at.x;
      dir.y = target.y - at.y;
      dir.z = target.z - at.z;
      d3_DirToWorld(he_View(e)->reaper, &d3_ZAxis.v, &rot.v);
      angle = d3_VecAngle2(&rot.v, &dir.v);
      if (he_View(e)->reaper == 0) {
        d3if_SelectScene(scene, 1);
        return 0;
      }
      rot.x = he_View(e)->reaper->rotation.x;
      rot.y = he_View(e)->reaper->rotation.y;
      rot.z = he_View(e)->reaper->rotation.z;
      rot.y = rot.y + angle;
      d3t_PlaceObjectV(he_View(e)->reaper, &at.v, &rot.v, 0x78, 8);
      d3if_SelectScene(scene, 1);
      return 1;
    }
  }
  d3if_SelectScene(scene, 1);
  return 0;
}
void ai_PlagueMessageAll(void);

/* 0x5509f0, the allocation handler of the reaper event ("Sensenmann"): due now; from reaper.next it walks the 0x100
   buildings by reaper.step (mod 0x100) for the next one in use whose kind is in the 64-bit mask 0x1807c4110 (as the
   plague event, he_RunPlague), notes where the next walk starts, and flies the reaper to it (reaper.to) by creating its
   object; nothing found or no object: the record is freed (the original read on through the freed record and, with
   none found, the null building). Posted again 15 minutes later */
void he_StartReaper(HEEVENT *e) {
  char text[0x200];
  AIBLD *o;
  const AIBLDPROTO *bt;
  unsigned int lo, hi;
  int n, k;

  e->end = ai_Clock;
  n = 0x100;
  k = e->reaper.next;
  do {
    o = &ai_Buildings[k];
    hi = 0;
    bt = &ai_BldProtos[o->type];
    lo = 0;
    if ((unsigned char)bt->kind > 0x1f)
      hi = 1 << ((unsigned char)bt->kind - 0x20);
    else
      lo = 1 << (unsigned char)bt->kind;
    if (o->owner != 0xffff && ((lo & 0x807c4110) != 0 || (hi & 1) != 0))
      break;
    o = 0;
    n--;
    k = (k + e->reaper.step) % 0x100;
  } while (n != 0);
  e->reaper.next = (e->reaper.step + k) % 0x100;
  if (o == 0) {
    he_FreeEvent(e);
    return;
  }
  txt_Format(text, (intptr_t)"EvtSensenmann: next target = %G", o);
  e->reaper.to = o->id;
  if (he_CreateReaper(e) == 0) {
    he_FreeEvent(e);
    return;
  }
  gm_AddTime(&e->end, 0, 0xf, 0);
}
/* 0x550b60, the run handler of the reaper event ("Sensenmann"): freed (-1 / -2) it deletes the reaper object, stops
   its track and frees the record; it (re)creates the object when there is none (failing: freed) and starts the track
   "cd2\DerSeuchenzug.mp3" once (he_ReaperMusic). Stage 0 flies (he_MoveReaper, again in 2 minutes); arrived, the
   target becomes reaper.from and while reaper.left > 0 the next building of the kind mask is the new target (none:
   -1), at 0 the reaper turns back to reaper.home; turned (he_TurnReaper) it goes to stage 2 in 15 minutes, else -1.
   Stage 2 aims it (he_AimReaper) and flies on (0), or ends with the plague message to all (-1) */
void he_RunReaper(HEEVENT *e) {
  char text[0x200];
  AIBLD *o;
  const AIBLDPROTO *bt;
  unsigned int lo, hi;
  int n, k, r;

  if (e->stage == -2 || e->stage == -1) {
    if (he_View(e)->reaper != 0)
      d3if_Delete(he_View(e)->reaper);
    if (he_ReaperMusic != 0)
      cm_EndSpecialTrack();
    he_ReaperMusic = 0;
    he_FreeEvent(e);
    return;
  }
  if (he_View(e)->reaper == 0 && he_CreateReaper(e) == 0) {
    he_FreeEvent(e);
    if (he_ReaperMusic != 0)
      cm_EndSpecialTrack();
    he_ReaperMusic = 0;
    return;
  }
  if (he_ReaperMusic == 0) {
    cm_PlaySpecialTrack("cd2\\DerSeuchenzug.mp3");
    if (snd_TrackHandles.current != 0)
      he_ReaperMusic = 1;
  }
  e->end = ai_Clock;
  switch (e->stage) {
  case 0:
    r = he_MoveReaper(e);
    if (r == 1) {
      e->stage = 0;
      gm_AddTime(&e->end, 0, 2, 0);
      return;
    }
    if (r == 2) {
      e->reaper.from = e->reaper.to;
      if (e->reaper.left <= 0) {
        if (e->reaper.left == 0) {
          e->reaper.to = e->reaper.home;
          if (he_TurnReaper(e) != 0) {
            gm_AddTime(&e->end, 0, 0xf, 0);
            e->reaper.left--;
            e->stage = 2;
            return;
          }
          gm_AddTime(&e->end, 0, 2, 0);
        }
        e->stage = -1;
        return;
      }
      n = 0x100;
      k = e->reaper.next;
      do {
        o = &ai_Buildings[k];
        lo = 0;
        bt = &ai_BldProtos[o->type];
        hi = 0;
        if ((unsigned char)bt->kind > 0x1f)
          hi = 1 << ((unsigned char)bt->kind - 0x20);
        else
          lo = 1 << (unsigned char)bt->kind;
        if (o->owner != 0xffff && ((lo & 0x807c4110) != 0 || (hi & 1) != 0))
          break;
        o = 0;
        n--;
        k = (k + e->reaper.step) % 0x100;
      } while (n != 0);
      e->reaper.next = (e->reaper.step + k) % 0x100;
      if (o == 0) {
        e->stage = -1;
        return;
      }
      txt_Format(text, (intptr_t)"EvtSensenmann: next target = %G", o);
      e->reaper.to = o->id;
      e->reaper.left--;
      if (he_TurnReaper(e) != 0) {
        gm_AddTime(&e->end, 0, 0xf, 0);
        e->stage = 2;
      } else {
        gm_AddTime(&e->end, 0, 2, 0);
        e->stage = -1;
      }
      return;
    }
    gm_AddTime(&e->end, 0, 2, 0);
    e->stage = -1;
    return;
  case 2:
    gm_AddTime(&e->end, 0, 2, 0);
    if (he_AimReaper(e) != 0) {
      e->stage = 0;
    } else {
      ai_PlagueMessageAll();
      e->stage = -1;
    }
  }
}
/* 0x550ea0, the init of the ranking event 0x79 (its run handler he_RunRanking): stage 0 and the due clock today at
   7:00 (hour 7, minute 0) */

void he_StartRanking(HEEVENT *e) {

  e->stage = 0;
  e->end = ai_Clock;
  e->end.hour = 7;
  e->end.min = 0;
}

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

/* 0x550ee0, the run handler of the ranking event: in the stage 0, every hour of the day, it ranks the players
   (gm_RankPlayers) and sends the ranking over the network (udp_Send): a head packet with the column titles and the own
   player's name, then a line per ranked player; at 21 o'clock it goes to stage 1, which waits a day (0x18 hours) and
   starts again at 7:00 */
void he_RunRanking(HEEVENT *e) {
  int cnt = 8;
  GMRANK recs[8];
  HERANKHEAD head;
  HERANKLINE line;
  char tmp[0x100];
  AICHAR *c;
  int i;

  switch (e->stage) {
  case 1:
    gm_AddTime(&e->end, 0x18, 0, 0);
    e->end.hour = 7;
    e->end.min = 0;
    e->stage = 0;
    return;
  case 0:
    gm_RankPlayers(&cnt, recs);
    head.one = 1;
    head.kind = 3;
    head.size = 0xcf;
    for (i = 0; i < 5; i++) {
      txt_Format(tmp, (intptr_t)"%s", TXT_TALENTE + i);
      strncpy(head.titles[i], tmp, sizeof(head.titles[i]));
      head.titles[i][0x17] = 0;
    }
    strcpy(head.player, ai_Towns[ai_TownSlot].townName);
    strcpy(head.worthTitle, "Verm\xf6gen");
    strcpy(head.pointsTitle, "Gewinnpunkte");
    head.count = (unsigned char)cnt;
    udp_Send((char *)&head, head.size);
    for (i = 0; i < cnt; i++) {
      line.one = 1;
      line.kind = 2;
      line.size = 0xb9;
      c = &ai_Chars[recs[i].id];
      line.netId = c->netId;
      line.worth = gm_ConvertMoney(recs[i].worth, ai_TownSlot);
      line.points = recs[i].points;
      line.count = (unsigned char)cnt;
      if (AICHAR_IS_HUMAN(c->kind))
        line.player = 1;
      else
        line.player = 2;
      memcpy(line.skills, c->skills, sizeof(line.skills));
      strncpy(line.name, c->first, sizeof(line.name));
      line.name[0x17] = 0;
      txt_Format(tmp, (intptr_t)"%s",
                 (c->sex != 0 ? TXT_BERUFE_WEIBLICH : TXT_BERUFE_MAENNLICH) +
                     c->professionTitle);
      strncpy(line.job, tmp, sizeof(line.job));
      line.job[0x1f] = 0;
      txt_Format(tmp, (intptr_t)"%s",
                 (c->sex != 0 ? TXT_TITEL_WEIBLICH : TXT_TITEL_MAENNLICH) +
                     c->titleLevel);
      strncpy(line.rank, tmp, sizeof(line.rank));
      line.job[0x1f] = 0; /* sic: the original ends job again, not rank */
      txt_Format(tmp, (intptr_t)"%s",
                 (c->sex != 0 ? TXT_AEMTER_WEIBLICH : TXT_AEMTER_MAENNLICH) +
                     c->officeKind);
      strncpy(line.office, tmp, sizeof(line.office));
      line.office[0x23] = 0;
      txt_Format(tmp, (intptr_t)"%s",
                 (c->sex != 0 ? TXT_AEMTER_WEIBLICH : TXT_AEMTER_MAENNLICH) +
                     c->secondOffice);
      strncpy(line.office2, tmp, sizeof(line.office2));
      line.office2[0x23] = 0;
      udp_Send((char *)&line, line.size);
    }
    e->end = ai_Clock;
    gm_AddTime(&e->end, 1, 0, 0);
    if (e->end.hour >= 0x15)
      e->stage++;
  }
}
/* 0x5512c0, the alloc handler of the walk event 0x7a (its run handler he_RunWalk): stage 0; unless opts still says
   the event is not started yet (bit 4) it frees the ten walk slots (+0xac: character and target -1, stage / state /
   step / building index 0), sets the due clock today at 11:00 and posts the event (handle in exSlot) */

void he_StartWalk(HEEVENT *e) {
  HEEVENT *w = e;
  int i;

  e->stage = 0;
  for (i = 0; i < 10; i++) {
    w->walk.slots[i].chr = -1;
    w->walk.slots[i].target = -1;
    w->walk.slots[i].stage = 0;
    w->walk.slots[i].state = 0;
    w->walk.slots[i].step = 0;
    w->walk.slots[i].bldIndex = 0;
  }
  e->end = ai_Clock;
  e->end.hour = 0xb;
  e->end.min = 0;
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}

/* 0x551340, steps one slot of the walk event 0x5512c0: a free slot gives 0; the character (gm_FindChar) walks to
   its building (gm_FindById): while it is not at the door yet (sv_IsAtDoor) and the hour is before 22 the result is
   2 (still on its way); else, or when the character or the building is gone, the slot is freed, a character with a
   scene model is stopped (cm_SendChrStop, message 0x57) and its field 0x1c8 loses the bit 0x40000000, result 0 */
int he_StepWalkSlot(HEWALKSLOT *s) {
  AICHAR *c;
  AIBLD *bld;

  if (s->chr == -1)
    return 0;
  c = gm_FindChar(s->chr);
  if (c == 0) {
    s->chr = -1;
    s->target = -1;
    s->stage = 0;
    s->state = 0;
    s->step = 0;
    s->bldIndex = 0;
    return 0;
  }
  gm_FindById(&bld, 0, 0, s->target);
  if (bld == 0) {
    if (AI_SCENE(c) != 0) {
      cm_SendChrDelete(s->chr);
      cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_WALKING);
    }
    s->chr = -1;
    s->target = -1;
    s->stage = 0;
    s->state = 0;
    s->step = 0;
    s->bldIndex = 0;
    return 0;
  }
  if (sv_IsAtDoor(c, bld) == 0 && ai_Clock.hour < 0x16)
    return 2;
  if (AI_SCENE(c) != 0) {
    cm_SendChrStop(c->netId);
    cm_SendChrDelete(s->chr);
  }
  s->chr = -1;
  s->target = -1;
  s->stage = 0;
  s->state = 0;
  s->step = 0;
  s->bldIndex = 0;
  cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_WALKING);
  return 0;
}

/* 0x551440, fills a free slot of the walk event 0x5512c0 with a character on a walk through town: none (-1) when
   the n walkers plus the weather (snow 1, rain 4) reach 10, the slot is in use or it is before 11 o'clock; a
   partner for the player's character is looked for (ai_FindPartnersRandomWalk, the two kind masks 0x20a0 /
   0x402c20, the second first when (n - m) / (n + 1) is below 0.66); its building is its own (residence)
   or one picked for the player (ai_PickActionBuilding); a random roll below n / 10 gives none; else the character
   gets the bit 0x40000000 of field 0x1c8, the slot its id, the building, stage 1, state 9 (0x29 with +0x1f0), a
   random step and the building's index, and it is placed on the stage there: the result is the message's handle. The
   port's: the town's record runs on every machine (he.c he_MakeTownDay), its partner and building looked for the
   human of the first index still playing, the host's, whose machine ran the original's active copy */
int he_FillWalkSlot(HEWALKSLOT *slot, int n, int m) {
  AICHAR *host = ai_FirstHomePlayer();
  int kinds[2];
  int tgt = -1;
  unsigned short id;
  AICHAR *ch;
  int idx;
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } mask;

  kinds[0] = HE_WALK_PARTNERS1;
  kinds[1] = HE_WALK_PARTNERS2;
  if (n + sv_HasSnow() + (sv_HasRain() ? 2 : 0) * 2 >= 10 ||
      slot->state != 0 || ai_Clock.hour < 0xb || host == 0)
    return -1;
  if ((float)(n - m) / (float)(n + 1) < 0.66f) {
    kinds[0] = HE_WALK_PARTNERS2;
    kinds[1] = HE_WALK_PARTNERS1;
  }
  if (ai_FindPartnersRandomWalk(host, 1, &kinds[0], 0.0f, 100.0f, &id) == 0 &&
      ai_FindPartnersRandomWalk(host, 1, &kinds[1], 0.0f, 100.0f, &id) == 0)
    return -1;
  ch = &ai_Chars[id];
  mask.s.lo = 0xa7f4c3a0;
  mask.s.hi = 1; /* HE_WALK_BUILDINGS, set as two dwords */
  if (ai_BuildingOf(ch->residence) != 0)
    tgt = ai_BuildingOf(ch->residence)->id;
  else if (ai_PickActionBuilding(host, 0, mask.q, 0, 100.0f, &tgt) == 0)
    return -1;
  if (util_RandomF() > n * 0.1f) {
    AIBLD *bld;

    gm_FindById(&bld, 0, 0, tgt);
    if (bld == 0)
      return -1;
    idx = bld - ai_Buildings;
    cm_SendSetField(ch->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_WALKING, 0);
    slot->chr = ch->netId;
    slot->target = tgt;
    slot->stage = 1;
    slot->state = 9;
    if (ch->avatarId != 0)
      slot->state = 0x29;
    slot->step = (unsigned char)ai_RandomStrides[util_Random(0x10)];
    slot->bldIndex = (unsigned char)idx;
    slot->holdHour = 0xff;
    return cm_SendPlaceOnStage(ch->netId, tgt, -1);
  }
  return -1;
}
/* 0x5516a0, plays a random gesture animation (cm_SendChrAnim) on the character c: one of four draws, each queuing one
   to three animations ("gestik/haende_reiben" ends every one) */
void he_PlayGestures(AICHAR *c) {
  switch (util_Random(4)) {
  case 0:
    cm_SendChrAnim(c->netId, "gestik/haende_reiben", 1);
    break;
  case 1:
    cm_SendChrAnim(c->netId, "gestik/herranwinken", 1);
    cm_SendChrAnim(c->netId, "gestik/haende_reiben", 1);
    break;
  case 2:
    cm_SendChrAnim(c->netId, "gestik/kinn_kratzen", 1);
    cm_SendChrAnim(c->netId, "gestik/haende_reiben", 1);
    break;
  case 3:
    cm_SendChrAnim(c->netId, "gestik/durch_haar_fahr", 1);
    cm_SendChrAnim(c->netId, "gestik/herranwinken", 1);
    cm_SendChrAnim(c->netId, "gestik/haende_reiben", 1);
    break;
  }
}

int he_PickNearBuilding(AICHAR *c, int n, AIBLD **blds, int *bldId, int *objId);

/* 0x551780, steps a character's walk through town (a slot of the walk event 0x5512c0): a character that is gone frees
   the slot; one whose building is gone looks for the next one at once; else it waits until it is at the building's
   door, a character whose scene model stands in a building is held there (bit 0x1000 of field 0x1c8 cleared, its hour
   noted) until the hour after the next begins, then released (the bit set, cm_SendCharHalt); a walk with more stages
   than 10 less the budget (2 + a random 0 .. 5 + the weather) ends (state 4); every budget / 2 + 1 stages it plays an
   animation (he_PlayGestures) instead of walking on. The next building: above an even roll one of the up to 0x20 inns
   (gm_BuildQuery 1, 5, 0x16) the one he_PickNearBuilding picks (none picked: the walk keeps its building), else the
   next of the 0x100 buildings in steps of the slot's step whose kind is in HE_WALK_BUILDINGS; the character is sent
   there (cm_SendChrGotoBuilding "Sim Politicians", its flag 0 for the kinds 0x16 / 7 / 0xf, else 1).
   The original looked the picked inn up and dropped it, so the walk went to its own building again, and its hold
   never held: the hour's byte was signed, so its test for 0xff failed and each step released the character */
void he_StepWalk(HEWALKSLOT *s) {
  AIBLD *b = 0;
  int held;
  int budget;
  AIBLD *inns[0x20];
  AICHAR *c;
  CHARACTER *model;
  int weather, n, hour;
  int idx = 0;
  unsigned int lo, hi;
  const AIBLDPROTO *bt;

  c = gm_FindChar(s->chr);
  if (c == 0) {
    s->chr = -1;
    s->target = -1;
    s->stage = 0;
    s->state = 0;
    s->step = 0;
    s->bldIndex = 0;
    s->holdHour = 0xff;
    return;
  }
  gm_FindById(&b, 0, 0, s->target);
  held = 0;
  if (b != 0) {
    weather = (sv_HasRain() ? 2 : 0) + sv_HasSnow();
    budget = weather + util_Random(6) + 2;
    if (sv_IsAtDoor(c, b) == 0)
      return;
    model = AI_SCENE(c);
    if (model != 0 && model->group != -1 && model->scriptGroup != -1) {
      hour = s->holdHour;
      s->state |= 0x40;
      held = 1;
      if (hour == 0xff) {
        s->holdHour = (unsigned char)ai_Clock.hour;
        cm_SendSetField(c->netId, AI_FIELD(AICHAR, roundDeeds), 4, 0, AI_DEED_SENT_TO_WORK);
        return;
      }
      if (ai_Clock.hour <= hour + 1)
        return;
      s->state &= ~0x40;
      cm_SendSetField(c->netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_SENT_TO_WORK, 0);
      cm_SendCharHalt(c->netId);
      s->holdHour = 0xff;
    }
    if (10 - s->stage < budget) {
      s->state |= 4;
      return;
    }
    if ((s->state & 0x10) == 0) {
      budget = budget / 2 + 1;
      if ((s->stage + 2) % budget == 0 && held == 0) {
        s->stage++;
        he_PlayGestures(c);
        s->state |= 0x10;
        return;
      }
    }
  }
  s->state &= ~0x10;
  cm_SendChrStop(c->netId);
  if (util_RandomF() > 0.5f) {
    AIBLD *e = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
    int bldId, objId;

    n = 0;
    if (e != 0) {
      do {
        if (n >= 0x20)
          break;
        if (e->owner != 0xffff && AI_BLD_VIEW(e)->object != 0)
          inns[n++] = e;
        e = gm_BuildNext();
      } while (e != 0);
      if (n != 0 && he_PickNearBuilding(c, n, inns, &bldId, &objId) != 0)
        b = gm_FindBuildingById(bldId);
    }
  } else {
    /* the budget is the step from here, held the buildings left */
    held = 0x100;
    idx = s->bldIndex;
    budget = s->step;
    idx = (idx + budget) % 0x100;
    do {
      b = &ai_Buildings[idx];
      if (b->type != 0) {
        bt = &ai_BldProtos[b->type];
        lo = 0;
        hi = 0;
        if (bt->kind > 0x1f)
          hi = 1 << (bt->kind - 0x20);
        else
          lo = 1 << bt->kind;
        if (AI_BLD_VIEW(b)->object != 0 &&
            ((lo & (unsigned int)HE_WALK_BUILDINGS) != 0 ||
             (hi & (unsigned int)(HE_WALK_BUILDINGS >> 32)) != 0))
          break;
        b = 0;
      }
      held--;
      idx = (idx + budget) % 0x100;
    } while (held != 0);
  }
  if (b == 0) {
    s->state |= 4;
    return;
  }
  s->bldIndex = (unsigned char)idx;
  s->target = b->id;
  s->stage++;
  bt = &ai_BldProtos[b->type];
  if (bt->kind == gt_WIRTSHAUS || bt->kind == gt_KIRCHE || bt->kind == gt_RATHAUS)
    cm_SendChrGotoBuilding(s->chr, s->target, -1, 0, 0, "Sim Politicians");
  else
    cm_SendChrGotoBuilding(s->chr, s->target, -1, 0, 1, "Sim Politicians");
}
/* 0x551b70, the run handler of the walk event 0x7a (its alloc handler he_StartWalk): the state -1 / -2 frees the
   record, and a record with the option 4 or a pending cm slot (exSlot, cm_GetSlotState) does nothing; else the due
   clock is set to now and posted 5 minutes later, and after 17:00 the ten slots are stepped by he_StepWalkSlot (a
   slot still walking counts; when none walks, the due clock moves to midnight of the next day), before that each
   slot is stepped by he_StepWalkSlot (state 4, done) or he_StepWalk and the ones with state 1 counted; then up to
   ten tries to fill a free slot (he_FillWalkSlot) post the event again 1 minute later */
void he_RunWalk(HEEVENT *e) {
  HEEVENT *w = e;
  int st = e->stage;
  int n, i, r;
  HEWALKSLOT *s;

  if (st == -1 || st == -2) {
    he_FreeEvent(e);
    return;
  }
  if (he_View(e)->exSlot != -1 && cm_GetSlotState(he_View(e)->exSlot) == CM_SLOT_PENDING)
    return;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0, 5, 0);
  he_View(e)->exSlot = -1;
  n = 0;
  if (e->end.hour >= 0x11) {
    s = w->walk.slots;
    for (i = 10; i != 0; i--) {
      if (he_StepWalkSlot(s) == 2)
        n++;
      s++;
    }
    if (n == 0) {
      e->end.hour = (unsigned short)n; /* n is 0 here */
      e->end.year = e->end.year + 1;
    }
    cm_SendExSetHE(0, e);
    return;
  }
  for (i = 0; i < 10; i++) {
    if ((w->walk.slots[i].state & 4) != 0)
      he_StepWalkSlot(&w->walk.slots[i]);
    else
      he_StepWalk(&w->walk.slots[i]);
    if ((w->walk.slots[i].state & 1) != 0)
      n++;
  }
  for (i = 0; i < 10; i++) {
    r = he_FillWalkSlot(&w->walk.slots[i], n, 0);
    he_View(e)->exSlot = r;
    if (r != -1) {
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 1, 0);
      break;
    }
  }
  cm_SendExSetHE(0, e);
}
/* 0x551d00, the alloc handler of the six-group event (type 0x7d, the run handler 0x551d70 walks its six figure
   groups at +0xb0): gm_Shuffled fills the six ids and each is incremented (0 -> the first figure), the due time
   is the clock now with hour 9 / min 0, and the state becomes 0xc */

void he_InitSixGroupEvent(HEEVENT *e) {
  int i;
  int *q;

  gm_Shuffled(6, e->riot.groups);
  for (q = e->riot.groups, i = 0; i < 6; i++)
    *q++ += 1;
  e->end = ai_Clock;
  e->stage = 0xc;
  e->end.hour = 9;
  e->end.min = 0;
}

/* 0x551d70, the run handler of the six-group event 0x7d (he_InitSixGroupEvent): at stage 0xc it tells every player
   character (kind 6 / 7) the news (text 0x10bc, of the variant 1 0x10be, with the own player's name) and starts
   stage 0 an hour later; the stages 0 .. 5 take the officials of the column groups[stage] (amt_GetColumnOffices, up
   to 6): of the variant 1 an official of level 9 / 6 sends an office message two times in three; every official who
   is not of kind 3 loses 3 x level + random(3 x level) of the opinion of each character working in a building he
   owns, and a player character among them who lost any is told (0x10bd / 0x10bf); then the next stage an hour
   later. Other stages free the event. The port's: one record for the town in the events' region on every machine,
   its office messages and opinions in place and its news notices, where the original's ran on the machine of the
   player it was posted to */
void he_RunSixGroupEvent(HEEVENT *ev) {
  AMTKIND kind;
  AMTOFFICE offices[6];
  char text[0x800];
  AMTOFFICE *o;
  int col;
  AICHAR *p, *c;
  int n, i, k, hit;

  if (ev->stage == 0xc) {
    if (ev->riot.mode == 0)
      txt_Format(text, TXT_H2_AUFRUHR, ai_Towns[ai_TownSlot].townName);
    else
      txt_Format(text, TXT_H2_AUFSTAND, ai_Towns[ai_TownSlot].townName);
    for (i = 0; i < 768; i++) {
      if (AICHAR_IS_HUMAN(ai_Chars[i].kind))
        he_Notice(ai_Chars[i].netId, -1, text, 0x20, 0x600, "");
    }
    ev->stage = 0;
    gm_AddTime(&ev->end, 1, 0, 0);
    return;
  }
  if (ev->stage < 0 || ev->stage >= 6) {
    he_FreeEvent(ev);
    return;
  }
  col = ev->riot.groups[ev->stage];
  n = amt_GetColumnOffices(col, 6, offices);
  for (k = 0; k < n; k++) {
    o = &offices[k];
    p = gm_FindChar(o->holder);
    if (p != 0 && amt_GetKind(o->kind, &kind) != 0) {
      if (ev->riot.mode == 1 && (kind.level == 9 || kind.level == 6) &&
          util_Random(3) != 0)
        amt_SendOfficeMessage(o->number, 0, 0, 4, 0xff);
      if (p->kind != AICHAR_CITIZEN) {
        hit = 0;
        for (i = 0; i < 768; i++) {
          c = &ai_Chars[i];
          if (ai_BuildingOf(c->workplace) != 0 && c->netId != p->netId && ai_BuildingOf(c->workplace)->owner == p->id) {
            hit++;
            cm_SendRelations(p->netId, c->netId,
                             -util_Random(kind.level * 3) - kind.level * 3, 1);
          }
        }
        if (hit != 0 && AICHAR_IS_HUMAN(p->kind)) {
          if (ev->riot.mode == 0) {
            txt_Format(text, TXT_H2_AUFRUHR + 1, p->id);
            he_Notice(p->netId, -1, text, 1, 0x5fd, "");
          } else {
            txt_Format(text, TXT_H2_AUFSTAND + 1, p->id);
            he_Notice(p->netId, -1, text, 1, 0x5fd, "");
          }
        }
      }
    }
  }
  ev->stage++;
  gm_AddTime(&ev->end, 1, 0, 0);
}
/* the siege's exam question's time to answer (the original's due clock, he_AllocDueInTwo) */
#define HE_EXAM_QUESTION_HOURS 2

/* the port's alloc handler of the exam offer's question 0x7e: he_AllocDueInTwo, and its human is asked at once for
   those two hours (the original's stage 0, which the window's per-frame run took at once) */
void he_AllocExamQuestion(HEEVENT *e) {
  he_AllocDueInTwo(e);
  he_AskQuestion(e, HE_EXAM_QUESTION_HOURS);
}
/* the window of the exam offer's question 0x7e (he.h HEWINDOW): the question 0x10b9 with the own player's town and
   the character */
static void he_ExamQuestionWindow(HEEVENT *e) {
  he_OpenEventSlot(e, 0, 0, "Berufe\\Messagebox_Meisterpruefung", 0x5ec);
  if (he_View(e)->slot == 0)
    return;
  d2_CentreViewWindows(he_View(e)->slot->win);
  d2_SetForm(he_View(e)->slot->win, 0);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_H2_BELAGERUNG_START, ai_Towns[ai_TownSlot].townName, e->charId);
}
/* 0x552090, the run handler of the master exam question 0x7e (its alloc handler he_AllocDueInTwo): the stages -1 / -2
   free it (and its slot); stage 0 opens the slot "Berufe\Messagebox_Meisterpruefung" (none: the event is freed),
   centres it and prints the question 0x10b9 (the own player's name, the character), then waits in stage 1: past
   the due time, or on the second answer, it ends; the first answer marks the character's exam event (examId, found
   with he_FindEvent) accepted. No slot in stage 1 opens it again.
   The port's: a shared question (he.h HE_QUESTION_ASKING) for two hours. The window is he_ExamQuestionWindow, its
   click the command event_answer; this handler runs in the events' region on every machine and marks the offer
   0x7f, a shared kind too, in place; another click frees it, as the feast invitation's does. The original's yes read
   the offer it found without a check: one gone meanwhile crashed it */
void he_RunExamQuestion(HEEVENT *e) {
  HEEVENT *offer;

  if (e->stage == HE_QUESTION_ANSWERED + HE_ANSWER_YES) {
    offer = he_EventById(e->examQuestion.offer);
    if (offer != 0 && offer->kind == HE_MEISTER_PRUEFUNG_ANGEBOT && offer->charId == e->charId)
      offer->examOffer.accepted = 1;
  }
  he_FreeEvent(e);
}

/* 0x552200, the stage-0 start handler of the master exam offer event 0x7f (its run handler he_RunExamOffer): the
   stage 0, the due clock now with the hour 9 + random(3) and the minute random(4) * 15, no answer yet */
void he_StartExamOffer(HEEVENT *e) {
  HEEVENT *o = e;
  int r;

  e->stage = 0;
  e->end = ai_Clock;
  e->end.hour = (unsigned short)(util_Random(3) + 9);
  r = util_Random(4);
  o->examOffer.accepted = 0;
  e->end.min = r * 15;
}
/* 0x552270, the run handler of the exam offer event 0x7f (its alloc handler he_StartExamOffer): stage 0 asks the
   character (+0xac) the master exam question, the message 0x7e that becomes he_RunExamQuestion's event (the
   character, this event's id, due in two hours, flags 9), and waits 8 hours (stage 1); then, accepted (he_RunExamQuestion
   set accepted), the character loses (1 - skill 3) / 2 of its health (the skill at least 0.1), the own player is
   paid 6% of its worth times the skill (cm_SendMoveGoodsUnchecked) and the character is told 0x10ba, else 0x10bb;
   then, as any other stage, the event is freed. The port's: in the events' region on every machine, its question made
   and its payment in place, its news notices, where the original's ran on the machine of its human (flag 1) */
void he_RunExamOffer(HEEVENT *e) {
  float skill;
  int worth, pay;
  AIMSG m;
  char text[0x800];
  AICHAR *c;

  if (e->stage < 0 || e->stage > 1) {
    he_FreeEvent(e);
    return;
  }
  if (e->stage == 0) {
    memset(&m, 0, sizeof(m));
    m.type = HE_MEISTER_PRUEFUNG_FRAGE;
    m.fromId = -1;
    m.time = ai_Clock;
    m.to = e->examOffer.character;
    m.exam.chr = e->examOffer.character;
    m.flags = 9;
    m.exam.examId = e->id;
    m.exam.due = ai_Clock;
    gm_AddTime(&m.exam.due, 2, 0, 0);
    cm_SendLongMessage(&m);
    e->stage = 1;
    e->end = ai_Clock;
    gm_AddTime(&e->end, 8, 0, 0);
  } else if (e->stage == 1) {
    if (e->examOffer.accepted != 0) {
      c = &ai_Chars[e->charId];
      if (gm_GetSkill(c, 3) > 0.1f)
        skill = gm_GetSkill(c, 3);
      else
        skill = 0.1f;
      worth = gm_GetWorth(c->id);
      gm_AddHealth(
          c->id, -(int)((int)gm_CharacterHealth(c) * ((1.0f - skill) * 0.5f)));
      pay = (int)(worth * skill * 0.06f);
      cm_SendMoveGoodsUnchecked(e->examOffer.character, -1, ai_TownSlot, pay);
      txt_Format(text, TXT_H2_BELAGERUNG_START + 1, pay);
      he_Notice(e->examOffer.character, -1, text, 0x20, 0x5fd, "");
    } else {
      txt_Format(text, TXT_H2_BELAGERUNG_START + 2);
      he_Notice(e->examOffer.character, -1, text, 0x20, 0x5fd, "");
    }
    he_FreeEvent(e);
  }
}
/* 0x5524e0, the stage-0 start handler shared by the events 0x80 and 0x81 (the conversion): unless its option 4
   says it is not started yet, the due clock is a copy of the start clock and the event is posted at once (its
   cm slot kept in exSlot) */

void he_StartDue(HEEVENT *e) {

  e->end = e->start;
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}

/* 0x552520, the run handler of the delay event 0x80 (its start handler he_StartDue): a negative stage or no day
   left (HEEVENT.delay.days) frees the record; a record with the option 4 does nothing; else a day is counted off and
   the event is posted a day later (its cm slot kept in exSlot) */
void he_RunDelay(HEEVENT *e) {
  HEEVENT *d = e;

  if (e->stage < 0 || d->delay.days <= 0) {
    he_FreeEvent(e);
    return;
  }
  d->delay.days = d->delay.days - 1;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x5525a0, the run handler of the conversion event 0x81 (its alloc handler he_StartDue): while it has rounds and
   characters left, each round (a day apart) turns n = ceil(left / rounds) characters whose b00c (the kind the person
   tooltip names) is `from` to the other kind (1 - from, a field delta of AICHAR +0xc), walking the 0x300 characters
   from a random one (ids in use, kinds up to 4); found fewer than n, it is posted with stage -1 5 minutes later,
   which ends it. A negative stage, no rounds or no characters left free the event.
   The original's n was min(left, ceil(left + rounds)), every one left in the first round, and a short round did not
   count off the ones it turned */
void he_RunConversion(HEEVENT *e) {
  HEEVENT *cv = e;
  int cnt = 0;
  int to = 1 - cv->conversion.from;
  int n, ring, left;
  AICHAR *c;

  if (e->stage < 0 || cv->conversion.rounds <= 0 || cv->conversion.left <= 0) {
    he_FreeEvent(e);
    return;
  }
  n = (cv->conversion.left + cv->conversion.rounds - 1) / cv->conversion.rounds;
  ring = util_Random(0x300);
  left = 0x300;
  while (left != 0) {
    if (cnt >= n)
      break;
    if (ai_Chars[ring].id != 0xffff && ai_Chars[ring].kind <= 4 &&
        ai_Chars[ring].faith == cv->conversion.from) {
      c = &ai_Chars[ring];
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, faith), &to);
      cm_SendFieldDeltas();
      cnt++;
    }
    left--;
    ring = (ring + 1) % 0x300;
  }
  cv->conversion.left -= cnt;
  if (cnt < n) {
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 5, 0);
    he_View(e)->exSlot = cm_SendExSetHE(-1, e);
    return;
  }
  cv->conversion.rounds--;
  e->end = ai_Clock;
  gm_AddTime(&e->end, 0x18, 0, 0);
  he_View(e)->exSlot = cm_SendExSetHE(0, e);
}
/* 0x5527c0, the stage-0 start handler of the skill-bonus event 0x82 (its run handler 0x552820; HEEVENT.skillBonus
   hold the bonus words): unless its option 4 says it is not started yet, the due clock is now + the
   bonus's duration (HEEVENT.skillBonus.hours) and the event is posted at once (its cm slot kept in exSlot). The port's:
   a shared kind, its alloc in the events' region on every machine, its post in place */

void he_StartSkillBonus(HEEVENT *e) {
  HEEVENT *b = e;

  e->end = ai_Clock;
  gm_AddTime(&e->end, b->skillBonus.hours, 0, 0);
  cm_SendExSetHE(0, e);
}
/* 0x552820, the run handler of the skill-bonus event 0x82 (its start handler he_StartSkillBonus): the states -1 / -2
   free the record; else, unless its option 4 says it is not started yet, the bonus is over: the due clock is set to
   now and the event is ended with the cm slot handle -1 (the next call frees it). The port's: a shared kind, run in
   the events' region on every machine, its post in place */

void he_RunSkillBonus(HEEVENT *e) {
  int st = e->stage;

  if (st == -1 || st == -2) {
    he_FreeEvent(e);
    return;
  }
  e->end = ai_Clock;
  cm_SendExSetHE(-1, e);
}
/* 0x552880, the start handler of the applicants event 0x86 (its run handler he_RunApplicants): unless its option 4
   says it is not started yet, the due clock is now at 17:00, moved a day on when it was already past 17:00; the
   office is unset, the highest kind looked at is 0x1b, both applicant handles are -1 and the event is posted at
   once (its cm slot kept in exSlot). The port's: a shared kind (docs/events.md, the town's daily affairs), its post
   in place */

void he_StartApplicants(HEEVENT *e) {
  HEEVENT *a = e;

  e->end = ai_Clock;
  if (e->end.hour >= 0x11)
    gm_AddTime(&e->end, 0x18, 0, 0);
  e->end.hour = 0x11;
  e->end.min = 0;
  a->applicants.office = 0;
  a->applicants.maxKind = 0x1b;
  a->applicants.applicants[0] = -1;
  a->applicants.applicants[1] = -1;
  cm_SendExSetHE(0, e);
}

/* the port's: an applicant amt_CreateApplicant made in place, by his netId (-1 none or refused), where the original
   kept the creation's send slot, which is each machine's */
static int he_ApplicantMade(int slot) {
  AICHAR *c;

  if (slot == -1 || cm_GetSlotState(slot) != CM_SLOT_DONE || (c = cm_GetSlotValue(slot)) == 0)
    return -1;
  return c->netId;
}

/* the applicant of the netId made at stage 0 is set up for the office (-1 none); the original's stage 1 did it once
   his creation had arrived, or let go of a refused one */
static void he_InitApplicant(HEEVENT *ap, int k) {
  AICHAR *c = gm_FindChar(ap->applicants.applicants[k]);

  if (c != 0)
    amt_InitApplicant(c, ap->applicants.office);
  ap->applicants.applicants[k] = -1;
}

/* 0x552920, the run handler of the applicants event 0x86 (its alloc handler he_StartApplicants): stage -1 / -2 free it,
   flag 4 of opts or a pending post (exSlot) holds it. Stage 0 asks for the highest office kind up to maxKind that is
   open for one more applicant (amt_GetOpenOffice) and creates two applicants for it (amt_CreateApplicant; the second
   only two times in three); no kind (or maxKind 0): it starts over a day later at 17 o'clock with maxKind 0x1b.
   Stage 1 waits for both created characters (cm_GetSlotState 1: initialised as applicants, amt_InitApplicant; 2: gone)
   and when both are done posts the event 5 minutes later; else, as after stage 0, the event is posted again now
   (cm_SendExSetHE 1).
   The port's: it runs in the events' region on every machine. The applicants are made in place at stage 0 and kept
   by their netIds, which stage 1 sets up, a minute on as before; no post waits */
void he_RunApplicants(HEEVENT *e) {
  HEEVENT *ap = e;

  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  switch (e->stage) {
  case 0:
    if (ap->applicants.maxKind == 0) {
      gm_AddTime(&e->end, 0x18, 0, 0);
      e->end.hour = 0x11;
      e->end.min = 0;
      ap->applicants.office = 0;
      ap->applicants.maxKind = 0x1b;
      ap->applicants.applicants[0] = -1;
      ap->applicants.applicants[1] = -1;
      cm_SendExSetHE(0, e);
      return;
    }
    ap->applicants.office = amt_GetOpenOffice(ap->applicants.maxKind);
    if (ap->applicants.office == 0) {
      gm_AddTime(&e->end, 0x18, 0, 0);
      e->end.hour = 0x11;
      e->end.min = 0;
      ap->applicants.office = 0;
      ap->applicants.maxKind = 0x1b;
      ap->applicants.applicants[0] = -1;
      ap->applicants.applicants[1] = -1;
      cm_SendExSetHE(0, e);
      return;
    }
    ap->applicants.applicants[0] = he_ApplicantMade(amt_CreateApplicant(ap->applicants.office));
    ap->applicants.applicants[1] =
        util_Random(3) != 0 ? he_ApplicantMade(amt_CreateApplicant(ap->applicants.office)) : -1;
    break;
  case 1:
    he_InitApplicant(ap, 0);
    he_InitApplicant(ap, 1);
    e->end = ai_Clock;
    gm_AddTime(&e->end, 0, 5, 0);
    cm_SendExSetHE(0, e);
    return;
  default:
    return;
  }
  e->end = ai_Clock;
  cm_SendExSetHE(1, e);
}

/* 0x552b90, the alloc handler of the tutorial intro event 0x87: makes the record the tutorial's host (0x578120);
   when the tutorial is not running the record is freed, else it starts in stage 0 */
void he_AllocTutorialIntro(HEEVENT *ev) {
  if (ai_TutorialSetHost(ev) != 0) {
    he_FreeEvent(ev);
    return;
  }
  ev->stage = 0;
}
/* 0x552bc0, the run handler of the tutorial intro event 0x87 (only in a running game, ai_GameState): stage 0
   opens the tutorial's main event (ai_TutorialOpenIntro: 0 -> stage 1, nonzero -> 2), stage 1 ticks it
   (nonzero -> 2), stage 2 closes it and detaches its host, frees the record, sets ai_GameOver and pops back
   to main_GameLoop */

void he_RunTutorialIntro(HEEVENT *ev) {
  if (ai_GameState == 0)
    return;
  switch (ev->stage) {
  case 0:
    ev->stage = (ai_TutorialOpenIntro() != 0) + 1;
    break;
  case 1:
    if (ai_TutorialTick() != 0)
      ev->stage = 2;
    break;
  case 2:
    ai_TutorialCloseIntro();
    ai_TutorialClearHost();
    he_FreeEvent(ev);
    ai_GameOver = 1;
    sv_PopTo(main_GameLoop);
    break;
  }
}
/* 0x552c30, the alloc handler of the imperial office award event 0xa5 (HEEVENT.officeAward): the due clock HEEVENT.end
   and the award's clock (0xac) are now, stage 0. The port's: a shared question (he.h HE_QUESTION_ASKING) that asks a
   human from its start, without an end, as the original's window waited for its click */

void he_StartOfficeAward(HEEVENT *e) {
  HEEVENT *a = e;

  e->end = ai_Clock;
  a->officeAward.when = ai_Clock;
  e->stage = 0;
  if (e->charId != AI_NO_CHAR && AICHAR_IS_HUMAN(ai_Chars[e->charId].kind))
    he_AskQuestion(e, 0);
}

/* the award e still holds: its character a human still in the game and the awarded character there */
static int he_OfficeAwardHolds(HEEVENT *e) {
  AICHAR *own = e->charId != AI_NO_CHAR ? &ai_Chars[e->charId] : 0;

  return own != 0 && own->id != 0xffff && AICHAR_IS_HUMAN(own->kind) && !ai_HumanLeft(own) &&
         gm_FindChar(e->officeAward.character) != 0;
}

/* 0x552ca0's stage 0, the window of the imperial office award 0xa5 (he.h HEWINDOW): "SPECIAL\TITEL" when the
   awarded character HEEVENT.officeAward.character is the asked one, "SPECIAL\TITEL_ANDERE" for another one; for the
   own character it plays the fanfare, the herald's address by the character's title (9 / 8 / other: _02 / _01 / _00)
   and sex, the office's voice (the voice buffer keeps the address for another office kind) and the click sound and
   shows the news 0x42ab / 0x42af / 0x42ad (offices 0x25 / 0x24 / 0x23) with the address text 0x42a5 .. 0x42aa, the
   award's clock and the office's text by sex; for another character the news 0x42ac / 0x42b0 / 0x42ae with the
   character; then the news 0x161c below */
static void he_OfficeAwardWindow(HEEVENT *e) {
  HEEVENT *a = e;
  AICHAR *own, *c;
  int addrNews, officeNews;

  own = &ai_Chars[e->charId];
  c = gm_FindChar(a->officeAward.character);
  if (c == 0)
    return;
  if (c == own)
    he_OpenEventSlot(e, 0, 0, "SPECIAL\\TITEL", 0x5fd);
  else
    he_OpenEventSlot(e, 0, 0, "SPECIAL\\TITEL_ANDERE", 0x5fe);
  if (he_View(e)->slot == 0)
    return;
  d2_CentreViewWindows(he_View(e)->slot->win);
  d2_SetForm(he_View(e)->slot->win, 1);
  if (c == own) {
    char voice[0x200];

    officeNews = 0;
    if (c->titleLevel == 9) {
      addrNews = 0x42a9;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_W_02");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_M_02");
    } else if (c->titleLevel == 8) {
      addrNews = 0x42a7;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_W_01");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_M_01");
    } else {
      addrNews = 0x42a5;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_W_00");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_ANREDE_HS_M_00");
    }
    if (c->sex == 1)
      addrNews++;
    snd_QueueVoice(-7, 0, "FanfarePositivHeldenhaftLang", 0, 100);
    snd_QueueVoice(-7, 0, voice, 0, 100);
    if (a->officeAward.office == 0x25) {
      officeNews = TXT_NEW_AMT_REICHSKANZLER;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_WEIBLICH_HS_00");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_MAENNLICH_HS_00");
    } else if (a->officeAward.office == 0x24) {
      officeNews = TXT_NEW_AMT_GRAUE_EMINENZ;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_WEIBLICH_HS_02");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_MAENNLICH_HS_02");
    } else if (a->officeAward.office == 0x23) {
      officeNews = TXT_NEW_AMT_REICHSMARSCHALL;
      if (c->sex == 1)
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_WEIBLICH_HS_01");
      else
        strcpy(voice, "_VERLEIHUNG_REICHSAMT_MAENNLICH_HS_01");
    }
    snd_QueueVoice(-7, 0, voice, 0, 100);
    snd_QueueVoice(-7, 0, "MausclickLinks_s_01", -1, 0);
    /* the news' tokens take the award's clock (%D), the address (%s) and the office (%2s) in this order; the
       decompiled call passed the address first, which %D read as a clock's address, and the male office as
       "(Ohne Amt)" (amt.c amt_OfficeNewsText: the sex's table plus the office) */
    io_PrintText(officeNews, &a->officeAward.when, addrNews,
                 (c->sex == 0 ? TXT_AEMTER_MAENNLICH : TXT_AEMTER_WEIBLICH) + a->officeAward.office);
  } else {
    officeNews = 0;
    if (a->officeAward.office == 0x25)
      officeNews = TXT_NEW_AMT_REICHSKANZLER + 1;
    else if (a->officeAward.office == 0x24)
      officeNews = TXT_NEW_AMT_GRAUE_EMINENZ + 1;
    else if (a->officeAward.office == 0x23)
      officeNews = TXT_NEW_AMT_REICHSMARSCHALL + 1;
    io_PrintText(officeNews, c->id, (c->sex == 0 ? TXT_AEMTER_MAENNLICH : TXT_AEMTER_WEIBLICH) + a->officeAward.office);
  }
  d2_SetForm(he_View(e)->slot->win, 2);
  io_PrintText(TXT_VERLEIHUNG_TITEL_CMD);
}

/* 0x552ca0, the run handler of the imperial office award event 0xa5 (HEEVENT.officeAward: the character +0xbc gets the
   office +0xc0, 0x23 .. 0x25), run only on the game of its player (HEEVENT.chr is ai_PlayerId) in a running game once
   it is due. Freed, ended, without its player or its character it frees the event. Stage 0 opens the window
   (he_OfficeAwardWindow; none: the event is freed). Stage 1 frees the event when the window is answered (button 0,
   or the event bar's confirmation of its slot); without a window it starts over.
   The port's: a shared question (he.h HE_QUESTION_ASKING), its window he_OfficeAwardWindow, its click the command
   event_answer; this handler runs in the events' region on every machine: the record asks while it holds
   (he_OfficeAwardHolds), any answer or any other stage frees it. A computer's award, which the original's day
   master made and never ran nor freed, is freed at its first run */
void he_RunOfficeAward(HEEVENT *e) {
  if (e->stage == HE_QUESTION_ASKING && he_OfficeAwardHolds(e)) {
    e->end = ai_Clock;
    return;
  }
  he_FreeEvent(e);
}

void he_FreeEventNow(HEEVENT *r); /* 0x56f040 */

/* 0x553060, registers the alloc / run handler pairs of the event types 0x22 .. 0xa5 (he_SetEventHandlers; the pair of a type is (alloc, run); 1 = a registration failed; 0x52b350 (type, 0, 0, 0x507 / 0x50e, -1) registers the message type of a few of them). The handlers above 0x553060 are the ones of this file; 0x56f040 is a forwarder to the free (0x53e1f0); the rest lives in the stretch 0x553880 .. 0x575700 (drafts to come) */
int he_RegisterEventTypes22(void) {
  if (he_SetEventHandlers(HE_SITZUNG, he_NoHandler, he_NoHandler) != 0)
    return 1;
  if (he_SetEventHandlers(HE_STAMMTISCH_MSG, he_RunDueNow, he_FreeEventNow) != 0)
    return 1;
  if (he_SetEventHandlers(HE_STAMMTISCH, he_AllocStammtisch, he_RunStammtisch) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GOTTESDIENST, he_AllocChurchService, he_RunChurchService) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PROZESS, he_AllocTrial, he_RunTrial) != 0)
    return 1;
  if (he_SetEventHandlers(HE_DROHEN_MSG, he_FreeEventNow, he_FreeEventNow) != 0)
    return 1;
  if (he_SetEventHandlers(HE_DROHEN, he_AllocThreat, he_RunThreat) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ANSCHWAERZEN_MSG, he_AllocDenounce, he_RunDenounceMsg) != 0)
    return 1;
  he_SetQuestionWindow(HE_ANSCHWAERZEN_MSG, he_DenounceWindow);
  if (he_SetEventHandlers(HE_BUCH_SCHREIBEN, he_FreeEventNow, he_FreeEventNow) != 0)
    return 1;
  if (he_SetEventHandlers(HE_FEST, he_AllocFeast, he_RunFeast) != 0)
    return 1;
  if (he_SetEventHandlers(HE_FEST_MSG, he_AllocFeastInvitation, he_RunFeastInvitation) != 0)
    return 1;
  he_SetQuestionWindow(HE_FEST_MSG, he_FeastInvitationWindow);
  if (he_SetEventHandlers(HE_PAMPHLET, he_AllocPamphlet, he_RunPamphlet) != 0)
    return 1;
  if (he_SetEventHandlers(HE_WERBUNG, he_AllocCourtship, he_RunCourtship) != 0)
    return 1;
  if (he_SetEventHandlers(HE_RANDOM_EVENT, he_AllocRandomMessage, he_RunRandomMessage) !=
      0)
    return 1;
  if (he_SetEventHandlers(HE_STREIFE, he_AllocPatrol, he_RunPatrol) != 0)
    return 1;
  sv_RegisterActivity(0x43, 0x0, 0x0, 0x507, -1);
  if (he_SetEventHandlers(HE_RAZZIA, he_AllocRaid, he_RunRaid) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ERPRESSUNG, he_AllocBlackmail, he_RunBlackmail) != 0)
    return 1;
  if (he_SetEventHandlers(HE_BELEIDIGUNG_MSG, he_AllocDuelChallenge, he_RunDuelChallenge) !=
      0)
    return 1;
  he_SetQuestionWindow(HE_BELEIDIGUNG_MSG, he_DuelChallengeWindow);
  if (he_SetEventHandlers(HE_BELEIDIGUNG, he_AllocInsult, he_RunInsult) != 0)
    return 1;
  if (he_SetEventHandlers(HE_RANDOM_GESELLE, he_AllocGeselle, he_RunGeselle) != 0)
    return 1;
  if (he_SetEventHandlers(HE_FURCHT_EINFLOESSEN, he_AllocIntimidate, he_RunIntimidate) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_RAUBRITTER, he_AllocNextDay, he_RunRobberKnights) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_KOMMENTARE, he_AllocComment, he_RunComment) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_STADTFEST, he_AllocTownFestival, he_RunTownFestival) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_SPENDE, he_AllocDueIsStart, he_RunDonation) != 0)
    return 1;
  he_SetQuestionWindow(HE_EVT_SPENDE, he_DonationWindow);
  if (he_SetEventHandlers(HE_EVT_BETEILIGUNG_MSG, he_AllocInvestmentOffer, he_RunInvestmentOffer) !=
      0)
    return 1;
  he_SetQuestionWindow(HE_EVT_BETEILIGUNG_MSG, he_InvestmentOfferWindow);
  if (he_SetEventHandlers(HE_EVT_BETEILIGUNG, he_AllocNextDay, he_RunInvestmentReturn) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_SOELDNER_PLUENDERN, he_AllocRandomHalf, he_RunMercenaryPlunder) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_SOELDNER_MARODIEREN, he_AllocRandomHalf, he_RunMercenaryMarauding) != 0)
    return 1;
  if (he_SetEventHandlers(HE_ESKORTE_VERHINDERN, he_AllocPreventEscort, he_RunPreventEscort) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GELDSTRAFE, he_AllocPunishment, he_RunFinePayment) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PRANGER, he_AllocPunishment, he_RunPilloryPunishment) !=
      0)
    return 1;
  if (he_SetEventHandlers(HE_NACHWUCHS, he_AllocOffspring, he_RunOffspring) != 0)
    return 1;
  if (he_SetEventHandlers(HE_BERUFSAUSBILDUNG, he_StartApprenticeship, he_RunApprenticeship) != 0)
    return 1;
  if (he_SetEventHandlers(HE_UNI, he_StartUniversity, he_RunUniversity) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TALENT_SPIELER, he_StartTraining, he_RunTraining) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EVT_PEST, he_StartPlague, he_RunPlague) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TASCHENDIEB, he_StartGang, he_RunGang) != 0)
    return 1;
  sv_RegisterActivity(0x61, 0x0, 0x0, 0x507, -1);
  if (he_SetEventHandlers(HE_SCHUTZGELD_MSG, he_AllocProtectionAsk, he_RunProtectionAsk) !=
      0)
    return 1;
  he_SetQuestionWindow(HE_SCHUTZGELD_MSG, he_ProtectionAskWindow);
  if (he_SetEventHandlers(HE_SCHUTZGELD, he_StartProtection, he_RunProtection) != 0)
    return 1;
  sv_RegisterActivity(0x62, 0x0, 0x0, 0x50e, -1);
  if (he_SetEventHandlers(HE_BETRIEBS_PRUEFUNG, he_StartAudit, he_RunAudit) != 0)
    return 1;
  sv_RegisterActivity(0x64, 0x0, 0x0, 0x507, -1);
  if (he_SetEventHandlers(HE_UMLAND_PATROL, he_StartCountryPatrol, he_RunCountryPatrol) != 0)
    return 1;
  sv_RegisterActivity(0x65, 0x0, 0x0, 0x507, -1);
  if (he_SetEventHandlers(HE_SIM_UNFALL, he_AllocSim, he_RunAccidentSim) != 0)
    return 1;
  if (he_SetEventHandlers(HE_PACHT, he_StartLeaseAuction, he_RunLeaseAuction) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SIM_WIRTSHAUS, he_StartInnSim, he_RunInnSim) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TITEL_VERGABE, he_StartTitleCeremony, he_RunTitleCeremony) !=
      0)
    return 1;
  he_SetQuestionWindow(HE_TITEL_VERGABE, he_TitleCeremonyWindow);
  if (he_SetEventHandlers(HE_AMT_VERGABE, he_StartSkillUp, he_RunSkillUp) != 0)
    return 1;
  he_SetQuestionWindow(HE_AMT_VERGABE, he_SkillUpWindow);
  if (he_SetEventHandlers(HE_BARDE, he_StartBard, he_RunBard) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SIM_EINWANDERUNG, he_StartPopulation, he_RunPopulation) != 0)
    return 1;
  if (he_SetEventHandlers(HE_GELIEBTE, he_StartLover, he_RunLover) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SIM_KRANKHEITEN, he_AllocSim, he_RunDiseaseSim) != 0)
    return 1;
  if (he_SetEventHandlers(HE_DUNKLE_ECKE, he_StartDarkCorner, he_RunDarkCorner) != 0)
    return 1;
  if (he_SetEventHandlers(HE_EFFEKT, he_StartEffectEvent, he_RunEffectEvent) != 0)
    return 1;
  if (he_SetEventHandlers(HE_HEIMSCHICKEN, he_StartSendHomeEvent, he_RunSendHomeEvent) !=
      0)
    return 1;
  if (he_SetEventHandlers(HE_SENSENMANN, he_StartReaper, he_RunReaper) != 0)
    return 1;
  if (he_SetEventHandlers(HE_RANGLISTE, he_StartRanking, he_RunRanking) != 0)
    return 1;
  if (he_SetEventHandlers(HE_SPAZIERGANG, he_StartWalk, he_RunWalk) != 0)
    return 1;
  if (he_SetEventHandlers(HE_DUMMY_7B, he_FreeEventNow, he_FreeEventNow) != 0)
    return 1;
  if (he_SetEventHandlers(HE_AUFRUHR, he_InitSixGroupEvent, he_RunSixGroupEvent) != 0)
    return 1;
  if (he_SetEventHandlers(HE_MEISTER_PRUEFUNG_FRAGE, he_AllocExamQuestion, he_RunExamQuestion) != 0)
    return 1;
  he_SetQuestionWindow(HE_MEISTER_PRUEFUNG_FRAGE, he_ExamQuestionWindow);
  if (he_SetEventHandlers(HE_MEISTER_PRUEFUNG_ANGEBOT, he_StartExamOffer, he_RunExamOffer) != 0)
    return 1;
  if (he_SetEventHandlers(HE_VERZOEGERUNG, he_StartDue, he_RunDelay) != 0)
    return 1;
  if (he_SetEventHandlers(HE_BEKEHRUNG, he_StartDue, he_RunConversion) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TALENT_BONUS, he_StartSkillBonus, he_RunSkillBonus) != 0)
    return 1;
  if (he_SetEventHandlers(HE_BEWERBER, he_StartApplicants, he_RunApplicants) != 0)
    return 1;
  if (he_SetEventHandlers(HE_TUTORIAL_INTRO, he_AllocTutorialIntro, he_RunTutorialIntro) !=
      0)
    return 1;
  if (he_SetEventHandlers(HE_REICHSAMT_VERGABE, he_StartOfficeAward, he_RunOfficeAward) != 0)
    return 1;
  he_SetQuestionWindow(HE_REICHSAMT_VERGABE, he_OfficeAwardWindow);
  return 0;
}
