/* he.c -- The event system: the event bar, event records, the alloc / run handler tables and the handlers of the
   single event types. */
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
#include "he_errand.h" /* the port's: the AI's errands on every machine */
#include "aishared.h"  /* the port's: a shared region's searches */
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
  0x1a7f4c3a0i64 /* the building kinds of a walk (bit k: ai_BldProtos kind k; he_StepWalk tests the same mask) */

int he_RegisterEventTypes22(void);
int he_RegisterEventTypes02(void);
int he_RegisterEventTypes03(void);
int he_RegisterEventTypes88(void);
int he_RegisterEventTypes95(void);
int he_RegisterEventTypes99(void);
int he_RegisterEventTypes9d(void);
int he_RegisterEventTypeA2(void);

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
#include "netsum.h"
#include "gv.h"
#include "ahm.h"
#include "am.h"
#include "amt.h"
#include "mission.h"
#include "rmsg.h"
#include "pcmd.h"
#include "worldguard.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
#define util_RandomInt ((int (*)(unsigned short))util_Random)  /* 0x42ec00 as tr.c defines it (the headers declare it unsigned short): @original he_RunInnSim reads the full int result (util_Random(4) + 3, no 16-bit mask); every other caller of this unit reads 16 bits */
/* clang-format on */
int gm_SumListMoney(
    void *
        list); /* f3gmt.c, folded into gm_SumListAmounts 0x509e30: he_AllocBuildingSale pushes only the list */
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
/* 0x53d430, the allocation handler of an event of an unknown type (debug text only) */

void he_AllocNone(HEEVENT *e) {
  char buf[256];

  sprintf(buf, "he_AllocNone(): Invalid HE-Type : %i, von Spieler %s", e->kind,
          ai_Chars[e->charId].first);
}
/* 0x53d470, the run handler of an event of an unknown type (debug text only) */

void he_RunNone(HEEVENT *e) {
  char buf[256];

  sprintf(buf, "he_RunNone(): Invalid HE-Type : %i, von Spieler %s", e->kind,
          ai_Chars[e->charId].first);
}
/* 0x53d4b0, the init of the event module: registers the alloc / run handlers of the types 0 and 1, runs the init of the other event modules (0x553060 .. 0x573260; non 0 = failed) and clears the tables */

int he_InitEvents(void) {
  if (he_SetEventHandlers(0, he_AllocNone, he_RunNone) != 0)
    return 1;
  if (he_SetEventHandlers(HE_HISTORIE, he_NoHandler, he_NoHandler) != 0)
    return 1;
  if (he_RegisterEventTypes22() != 0)
    return 1;
  if (he_RegisterEventTypes02() != 0)
    return 1;
  if (he_RegisterEventTypes03() != 0)
    return 1;
  if (he_RegisterEventTypes88() != 0)
    return 1;
  if (he_RegisterEventTypes95() != 0)
    return 1;
  if (he_RegisterEventTypes99() != 0)
    return 1;
  if (he_RegisterEventTypes9d() != 0)
    return 1;
  if (he_RegisterEventTypeA2() != 0)
    return 1;
  memset(gm_CarryRecords, 0, sizeof(gm_CarryRecords));
  memset(he_ApEvents, 0, sizeof(he_ApEvents));
  memset(he_GraphicsInfos_arr, 0, sizeof(he_GraphicsInfos_arr));
  return 0;
}
/* 0x53d590, frees every used record (0x14c bytes each from 0x6fab40) up to 0x6f261c */

void he_FreeEvents(void) {
  HEEVENT *p;
  int i = 0;

  he_ErrandsFreeAll(1);
  if (he_EventTop >= 0) {
    do {
      if (i >= HE_ALL_EVENTS)
        break;
      p = he_EventAt((unsigned)i);
      if (p->kind != 0)
        he_FreeEvent(p);
      i++;
    } while (i <= he_EventTop);
  }
  he_ErrandsFreeAll(0);
}
/* 0x53d5d0, frees the records, then asks 0x52a040 three times */

int he_ReleaseEvents(void) {
  he_FreeEvents();
  if (sv_ReturnZero() != 0)
    return 1;
  if (sv_ReturnZero() != 0)
    return 1;
  return sv_ReturnZero() != 0;
}
/* 0x53d600, sets the alloc / run handlers of the event type `type` (0 .. 0xa6; 1 = type out of range) */

int he_SetEventHandlers(int type, HEHANDLER alloc, HEHANDLER run) {
  if (type >= 0 && type < 0xa7) {
    he_AllocHandlersTbl[type] = alloc;
    he_aRunHandlers[type] = run;
    return 0;
  }
  return 1;
}
/* 0x53d630, makes room in the 16 slots: finds the slot whose event started earliest, releases the slot and frees the event (he_ReleaseSlot / he_FreeEvent) and returns 0xf; -1 when no slot holds an event */

int he_FreeOldestSlot(void) {
  AITIME oldest;
  HEEVENT *best = 0;
  int bi = -1;
  int i;

  oldest = ai_Clock;
  for (i = 0; i < 16; i++) {
    /* the port's: a shared kind's record is the same on every machine, so a window's room frees none */
    if (he_EventSlots_tbl[i].ev != 0 && he_EventSlots_tbl[i].obj != -1 &&
        !he_KindShared(he_EventSlots_tbl[i].ev->kind) &&
        gm_CompareTime(&he_EventSlots_tbl[i].ev->start, &oldest) < 0) {
      oldest = he_EventSlots_tbl[i].ev->start;
      best = he_EventSlots_tbl[i].ev;
      bi = i;
    }
  }
  if (best != 0) {
    he_ReleaseSlot(best);
    he_FreeEvent(best);
    return 0xf;
  }
  if (bi != -1) {
    /* clang-format off */
    __debugbreak();
    /* clang-format on */
  }
  return bi;
}
/* 0x53d6f0, gives the event `ev` a slot of the event bar (only with its option 8; 1: not shown in the bar, 2: no slot free
   nor freed by he_FreeOldestSlot): the slot's picture object (pic, at 32 * the slot index) and its event window, the view
   form opened at (x, y); the slot is kept in the event's slot field; 0 */

int he_OpenEventSlot(HEEVENT *job, short x, short y, char *form, int pic) {
  int i;

  if ((job->opts & 8) == 0) {
    he_View(job)->slot = 0;
    return 1;
  }
  for (i = 0; i < 16; i++)
    if (he_EventSlots_tbl[i].obj == -1)
      break;
  if (i >= 16)
    i = he_FreeOldestSlot();
  if (i == -1) {
    he_View(job)->slot = 0;
    return 2;
  }
  if (i > he_LastSlot)
    he_LastSlot = i;
  d2_SetForm(he_BarView_val, 0);
  he_View(job)->slot = &he_EventSlots_tbl[i];
  he_View(job)->slot->ev = job;
  he_View(job)->slot->obj = d2_WinOpenPic(i << 5, 0, pic, d2_LastWindow);
  d2_Objs_ptr[he_View(job)->slot->obj].checkable = 1;
  he_View(job)->slot->win = d2_OpenForm(x, y, form);
  d2_PlaceMainWindow(he_View(job)->slot->win, 3);
  d2_SetViewEnabled(he_View(job)->slot->win, 0);
  if (he_View(job)->slot->obj == -1) {
    /* clang-format off */
    __debugbreak();
    /* clang-format on */
  }
  if (he_View(job)->slot->win == -1) {
    /* clang-format off */
    __debugbreak();
    /* clang-format on */
  }
  return 0;
}
/* 0x53d800, releases the slot of the event `ev`: removes its picture object and closes its window, moves the events of
   the slots after the first free one down by one (their objects 32 to the left, d2_MoveObj) and sets he_LastSlot to the
   highest slot still used */

void he_ReleaseSlot(HEEVENT *job) {
  int i, k;

  if (he_View(job)->slot == 0)
    return;
  if (he_View(job)->slot->obj != -1) {
    d2_SetForm(he_BarView_val, 0);
    d2_RemoveObj(he_View(job)->slot->obj);
    he_View(job)->slot->obj = -1;
  } else {
    /* clang-format off */
    __debugbreak();
    /* clang-format on */
  }
  if (he_View(job)->slot->win != -1) {
    d2_CloseView(he_View(job)->slot->win);
    he_View(job)->slot->win = -1;
  }
  if (he_ActiveSlot == he_View(job)->slot)
    he_ActiveSlot = 0;
  he_View(job)->slot = 0;
  for (i = 0; i < 16; i++)
    if (he_EventSlots_tbl[i].obj == -1)
      break;
  if (i < 16) {
    do {
      if (i < 15 && he_EventSlots_tbl[i + 1].obj != -1) {
        he_EventSlots_tbl[i].obj = he_EventSlots_tbl[i + 1].obj;
        he_EventSlots_tbl[i].ev = he_EventSlots_tbl[i + 1].ev;
        he_EventSlots_tbl[i].win = he_EventSlots_tbl[i + 1].win;
        he_View(he_EventSlots_tbl[i].ev)->slot = &he_EventSlots_tbl[i];
        he_EventSlots_tbl[i + 1].obj = -1;
        he_EventSlots_tbl[i + 1].ev = 0;
        he_EventSlots_tbl[i + 1].win = -1;
        if (he_EventSlots_tbl[i].obj == -1 && he_EventSlots_tbl[i].ev != 0) {
          /* clang-format off */
          __debugbreak();
          /* clang-format on */
        }
      }
      k = he_EventSlots_tbl[i].obj;
      if (k != -1)
        d2_MoveObj(d2_Objs_ptr[k].x - 0x20, d2_Objs_ptr[k].y, k);
    } while (++i < 16);
  }
  for (i = 0; i < 16; i++)
    if (he_EventSlots_tbl[i].obj != -1)
      he_LastSlot = i;
}
/* 0x53d930, creates the panel "Panel\Event_Leiste" (bottom right: screen size - 0x7d / - 0x21) and frees all slots */

void he_CreateEventBar(void) {
  int i;

  he_BarView_val = d2_OpenForm(0, 0, "Panel\\Event_Leiste");
  d2_SetForm(he_BarView_val, 0);
  d2_MoveObj(d2_ScreenWidth - 0x7d, d2_ScreenHVar - 0x21,
             d2_WinsTbl[d2_LastWindow].parent);
  for (i = 0; i < 16; i++)
    he_EventSlots_tbl[i].obj = -1;
  d2_SetViewEnabled(he_BarView_val, 0);
}
/* 0x53d9b0, closes every used slot and the event bar panel */

void he_CloseEventSlots(void) {
  HEEVSLOT *s;

  for (s = he_EventSlots_tbl; (int)s < (int)(he_EventSlots_tbl + 16); s++)
    if (s->obj != -1)
      he_ReleaseSlot(s->ev);
  d2_CloseView(he_BarView_val);
}
/* 0x53d9f0, shows / hides the event bar for the player slot `pl` (0xffff = hide): a bar already shown first hides its
   event windows and moves to the bottom right of the screen hidden; shown, he_LastSlot is the first free slot and
   he_BarShown the bar's view, hidden both are -1 */

void he_ShowEventBar(int pl) {
  int i;

  if (he_BarShown != -1) {
    for (i = 0; i < 16; i++)
      if (he_EventSlots_tbl[i].obj != -1 && he_EventSlots_tbl[i].win != -1)
        d2_SetViewEnabled(he_EventSlots_tbl[i].win, 0);
    d2_SetForm(he_BarView_val, 0);
    d2_MoveObj(d2_ScreenWidth - 0x7d, d2_ScreenHVar - 0x21,
               d2_WinsTbl[d2_LastWindow].parent);
    d2_SetViewEnabled(he_BarView_val, 0);
  }
  if (pl != 0xffff) {
    d2_SetViewEnabled(he_BarView_val, 1);
    for (i = 0; i < 16; i++)
      if (he_EventSlots_tbl[i].obj == -1)
        break;
    he_LastSlot = i;
    he_BarShown = he_BarView_val;
    return;
  }
  he_LastSlot = -1;
  he_BarShown = -1;
}
/* 0x53dad0, sets the state of the event bar panel */

void he_SetBarEnabled(int state) {
  if (he_BarShown != -1)
    d2_SetViewEnabled(he_BarView_val, state);
}

/* the quick jump marker (0x6333e0): set when the active event is a type 0x11 record with bit 0x40 at +0xf0 or a type 0x87 record, outside the network games */
#define HE_PAUSES(e)                                                           \
  ((e) != 0 &&                                                                 \
   ((e)->kind == 0x11 && ((e)->messageBox.flags & 0x40) != 0 || (e)->kind == 0x87) &&     \
   (ai_GameFlags & GAME_NETWORK) ==                                                       \
       0) /* the event pauses the game while its window is active (kinds 0x11 with mode 0x40, 0x87; not with game flag 4) */

/* 0x53daf0, picks the active event window (he_ActiveSlot): drops the active slot whose object is no longer checked (hides
   its window, unpauses), then activates each used slot whose object is checked: the previous one's window hidden and
   its object unchecked, the new one's window shown and raised; an event of HE_PAUSES pauses the game (tb_Paused) */
void he_PickActiveEvent(void) {
  int i;

  if (he_BarShown != -1) {
    if (he_ActiveSlot != 0 && he_ActiveSlot->obj != -1 &&
        d2_Objs_ptr[he_ActiveSlot->obj].checked == 0) {
      if (he_ActiveSlot->win != 0)
        d2_SetViewEnabled(he_ActiveSlot->win, 0);
      if (HE_PAUSES(he_ActiveSlot->ev))
        tb_Paused = 0;
      he_ActiveSlot = 0;
    }
    for (i = 0; i < 16; i++) {
      if (he_EventSlots_tbl[i].obj != -1 && he_ActiveSlot != &he_EventSlots_tbl[i] &&
          d2_Objs_ptr[he_EventSlots_tbl[i].obj].checked != 0) {
        if (he_ActiveSlot != 0 && he_ActiveSlot->win != -1) {
          if (he_ActiveSlot->win != 0)
            d2_SetViewEnabled(he_ActiveSlot->win, 0);
          if (he_ActiveSlot->obj != -1) {
            d2_Objs_ptr[he_ActiveSlot->obj].checked = 0;
            d2_Objs_ptr[he_ActiveSlot->obj].highlighted = 0;
          }
          if (HE_PAUSES(he_ActiveSlot->ev))
            tb_Paused = 0;
          he_ActiveSlot = &he_EventSlots_tbl[i];
        } else
          he_ActiveSlot = &he_EventSlots_tbl[i];
        d2_SetViewEnabled(he_ActiveSlot->win, 1);
        d2_RaiseViewWindows(he_ActiveSlot->win);
        if (HE_PAUSES(he_ActiveSlot->ev))
          tb_Paused = 1;
      }
    }
  }
}
/* 0x53dcb0, makes the slot `sl` the active event window (0x6f262c), closing the previous one */

void he_ActivateSlot(HEEVSLOT *sl) {
  HEEVSLOT *s = sl;

  if (he_BarShown != -1) {
    if (he_ActiveSlot != 0) {
      if (he_ActiveSlot->obj != -1)
        d2_SetObjValue(he_ActiveSlot->obj, 0);
      d2_SetViewEnabled(he_ActiveSlot->win, 0);
      if (HE_PAUSES(he_ActiveSlot->ev))
        tb_Paused = 0;
      he_ActiveSlot = 0;
    }
    if (s != 0 && s->win != -1) {
      if (s->obj != -1)
        d2_SetObjValue(s->obj, 1);
      d2_SetViewEnabled(s->win, 1);
      d2_RaiseViewWindows(s->win);
      if (HE_PAUSES(s->ev))
        tb_Paused = 1;
    }
    he_ActiveSlot = s;
  }
}

/* the port's: the news message of he_ShowNews into msg and its texts into buf (the second behind the first's NUL);
   the texts' length with their NULs, 0 when `pid` is no character of kind 6 / 7 */
static int he_NewsMessage(AIMSG *msg, char *buf, int pid, int from, char *text,
                          int tflags, int news, char *text2) {
  unsigned char *ch;
  unsigned char fl;
  int n;

  ch = (unsigned char *)gm_FindChar(pid);
  if (ch == 0 || (ch[2] != 6 && ch[2] != 7)) /* AICHAR.kind */
    return 0;
  fl = (unsigned char)tflags;
  memset(msg, 0, sizeof(*msg));
  msg->to = pid;
  msg->fromId = from;
  msg->type = HE_MESSAGEBOX;
  msg->flags = 9;
  msg->arg[0] = news;
  msg->textFlags = fl;
  strcpy(buf, text);
  n = strlen(text) + 1;
  if (text2 == 0 || *text2 == 0)
    return n;
  memcpy(buf + n, text2, strlen(text2) + 1);
  msg->textFlags = fl | 0x10;
  return strlen(text2) + n + 1;
}
/* 0x53dda0, sends the news message 0x11 (message flags 9) to the character `pid`, which must be of kind 6 / 7 (else
   -1): from `from`, the news id `news` (arg[0]), the text flags `tflags` (| 0x10 when `text2` follows the text behind
   its NUL); cm_SendLongMessageText's result */
int he_ShowNews(int pid, int from, char *text, int tflags, int news,
                char *text2) {
  AIMSG msg;
  char buf[HE_NEWS_TEXT_MAX];
  int n;

  n = he_NewsMessage(&msg, buf, pid, from, text, tflags, news, text2);
  if (n == 0)
    return -1;
  return cm_SendLongMessageText(&msg, n, buf);
}
/* the port's: he_ShowNews as a local output (docs/simulation.md, seam A). The original's message made the box on the
   machine of `pid` only, so code that runs on every machine (a message handler, the minute step) sent one per machine
   and its player saw as many; he_Notice is called on every machine alike and makes the box where `pid` plays, as the
   message would have (cm_MakeNoticeEvent), and counts the message's event id on every machine. Where he_ShowNews
   sends nothing (`pid` no player character), it counts nothing either: -1, else 0 */
int he_Notice(int pid, int from, char *text, int tflags, int news,
              char *text2) {
  AIMSG msg;
  char buf[HE_NEWS_TEXT_MAX];
  int id = ai_Ids.nextEventId;
  int r;

  if (he_NewsMessage(&msg, buf, pid, from, text, tflags, news, text2) == 0)
    return -1;
  r = cm_MakeNoticeEvent(&msg, buf);
  netsum_Trace("notice: event %d to %d news 0x%x %s", id, pid, news,
               r == 0 ? "here" : "elsewhere");
  return 0;
}
/* the port's: he_Notice to every player character but the one of the netId `except` (-1: none), in the order of
   ai_Chars, where each machine's code told its own player (AICHAR_PLAYER) */
void he_NoticeAll(int except, int from, char *text, int tflags, int news,
                  char *text2) {
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++)
    if (AICHAR_IS_HUMAN(ai_Chars[i].kind) && (int)ai_Chars[i].netId != except)
      he_Notice(ai_Chars[i].netId, from, text, tflags, news, text2);
}
/* the port's: the quick jump news message of he_MessageBoxQuickjump into msg and its texts into buf (the second
   behind the first's NUL); the texts' length with their NULs */
static int he_QuickjumpMessage(AIMSG *msg, char *buf, int pid, int from, char *text, int tflags, int news, int obj,
                               int obj2, char *jump, char *text2) {
  int n;
  unsigned char fl;

  memset(msg, 0, sizeof(*msg));
  msg->type = HE_MESSAGEBOX;
  msg->to = pid;
  msg->fromId = from;
  msg->flags = 9;
  if (jump != 0) {
    if (strlen(jump) + 1 > 0x30)
      err_Message("he_MessageBoxQuickjump(): contactname is too long!");
    else
      strcpy((char *)&msg->arg[4],
             jump); /* 0x68: the contact name, over arg[4..] (up to 0x98) */
  }
  msg->arg[0] = news;
  fl = (unsigned char)tflags | 2;
  msg->arg[1] = obj;
  msg->textFlags = fl;
  msg->arg[2] = obj2;
  strcpy(buf, text);
  n = strlen(text) + 1;
  if (text2 == 0 || *text2 == 0)
    return n;
  memcpy(buf + n, text2, strlen(text2) + 1);
  msg->textFlags = fl | 0x10;
  return strlen(text2) + n + 1;
}
/* 0x53dee0, sends the news message 0x11 (message flags 9) with a quick jump to the player `pid`: from `from`, the news
   id `news` (arg[0], as he_ShowNews), the object `obj` and the second id `obj2` (arg[1] / arg[2]; callers pass a
   building id and an item object or -1), the contact name `jump` at +0x68 (at most 0x30 bytes with its NUL, else
   an error), the text flags `tflags` | 2 (| 0x10 when `text2` follows the text behind its NUL) */
void he_MessageBoxQuickjump(int pid, int from, char *text, int tflags, int news,
                            int obj, int obj2, char *jump, char *text2) {
  AIMSG msg;
  char buf[HE_NEWS_TEXT_MAX];
  int n;

  n = he_QuickjumpMessage(&msg, buf, pid, from, text, tflags, news, obj, obj2, jump, text2);
  cm_SendLongMessageText(&msg, n, buf);
}
/* the port's: he_MessageBoxQuickjump as a local output, as he_Notice is he_ShowNews' (docs/simulation.md, seam A):
   called on every machine alike, the box with its jump where `pid` plays, the event id counted everywhere.
   Where the message would not be sent (`pid` no character, cm_SendLongMessageText) it counts nothing: -1, else 0 */
int he_NoticeQuickjump(int pid, int from, char *text, int tflags, int news, int obj, int obj2, char *jump,
                       char *text2) {
  AIMSG msg;
  char buf[HE_NEWS_TEXT_MAX];
  int id = ai_Ids.nextEventId;
  int r;

  if (gm_FindChar(pid) == 0)
    return -1;
  he_QuickjumpMessage(&msg, buf, pid, from, text, tflags, news, obj, obj2, jump, text2);
  r = cm_MakeNoticeEvent(&msg, buf);
  netsum_Trace("notice: event %d to %d news 0x%x with a jump %s", id, pid, news, r == 0 ? "here" : "elsewhere");
  return 0;
}
/* the port's: the original's active copy left a news out where its machine's display showed what it told (the
   transport window on the cart's goal). That display is each machine's, so every machine counts the event id alike,
   and only where `pid` plays does `shown` 0 leave the box out */
int he_NoticeQuickjumpShown(int shown, int pid, int from, char *text, int tflags, int news, int obj, int obj2,
                            char *jump, char *text2) {
  if (shown)
    return he_NoticeQuickjump(pid, from, text, tflags, news, obj, obj2, jump, text2);
  if (gm_FindChar(pid) == 0)
    return -1;
  cm_CountEventId(ai_Ids.nextEventId);
  netsum_Trace("notice: event %d to %d news 0x%x left out", ai_Ids.nextEventId - 1, pid, news);
  return 0;
}

#include <stdarg.h>
#include <math.h>
void he_AllocDueIsStart(HEEVENT *ev);

struct D3OBJECT;
int sprintf(char *buf, const char *fmt, ...);

/* HE_SET_CLOCK: the game clock (0x770ae0 ..) into a message at +0x28 .. +0x34, flag byte 2 at +0x36 */

/* 0x53e040, creates the event record of the message `m`: its type needs both an alloc and a run handler (< 0xa7) and its
   receiver `to` (unless -1) must be a character; takes the first free of the 0x400 records he_Evts (raising
   he_EventTop), copies the message into it (the character's index and netId, the new event id ai_Ids.nextEventId, the
   words, the time, the flags, the ids and the arguments 0x58.. to 0xac..), lists it in he_QuickList when it is
   shown in the event bar (flags 8, he_QuickTop), calls the alloc handler and counts it (he_EventCnt); 0 when it
   cannot. The port's: the record comes from its kind's pool (he_FreeRecord) */
static HEEVENTVIEW he_EventViews[HE_ALL_EVENTS];
/* the texts by the record's slot: the shared kinds' the World's, the others' each machine's own */
WORLD_BEGIN
static HEEVENTTEXT he_EventTexts[HE_EVENTS];
WORLD_END
static HEEVENTTEXT he_LocalEventTexts[HE_LOCAL_EVENTS];

HEEVENTVIEW *he_View(const HEEVENT *ev) { return &he_EventViews[he_EventSlot(ev)]; }

HEEVENTTEXT *he_Text(const HEEVENT *ev) {
  unsigned slot = he_EventSlot(ev);

  return slot < HE_EVENTS ? &he_EventTexts[slot] : &he_LocalEventTexts[slot - HE_EVENTS];
}

/* a record's own state as a new record has it: the handles' -1 is a script's none */
static void he_ResetView(const HEEVENT *ev) {
  HEEVENTVIEW *v = he_View(ev);

  memset(v, 0, sizeof(*v));
  v->exSlot = -1;
  v->harvestScript = -1;
  v->meetSceneObj = -1;
}

HEEVENT *he_FreeRecord(int kind) {
  int shared = he_KindShared((unsigned char)kind), i, end = shared ? HE_EVENTS : HE_ALL_EVENTS;

  for (i = shared ? 0 : HE_EVENTS; i < end; i++)
    if (he_EventAt((unsigned)i)->kind == 0) {
      if (i > he_EventTop)
        he_EventTop = i;
      he_ResetView(he_EventAt((unsigned)i));
      return he_EventAt((unsigned)i);
    }
  return 0;
}

/* a field of a kind's data from the message word at its place, for the kinds whose senders fill AIMSG.arg as their
   record lays it out */
#define HE_TAKE(f)                                                                                                     \
  memcpy(&ev->f, (const char *)msg->arg + (offsetof(HEEVENT, f) - offsetof(HEEVENT, tail)), sizeof(ev->f))

/* the port's: a kind's own data (HEEVENT's variants, src/zig/world/event.zig) from the message words its senders
   fill; the other kinds take the words 0x58..0xf8 as they are */
static void he_TakeKindData(HEEVENT *ev, const AIMSG *msg) {
  int k;

  switch (msg->type) {
  case HE_ABBAU:
    ev->extraction.good = msg->itemId;
    ev->extraction.building = msg->arg[3];
    ev->extraction.source = msg->arg[4];
    ev->extraction.store = msg->arg[5];
    break;
  case HE_PRODUKTION:
    ev->production.good = msg->itemId;
    ev->production.building = msg->arg[4];
    ev->production.store = msg->arg[5];
    break;
  case HE_VORKOMMEN_SUCHEN:
    ev->depositSearch.good = msg->itemId;
    ev->depositSearch.building = msg->arg[1];
    ev->depositSearch.store = msg->arg[2];
    break;
  case HE_NEUE_VORKOMMEN_SUCHEN:
    ev->newDepositSearch.building = msg->arg[0];
    ev->newDepositSearch.source = msg->arg[1];
    ev->newDepositSearch.store = msg->arg[2];
    break;
  case HE_NEUE_VORKOMMEN_SUCHEN_MSG:
    ev->occurrenceNews.good = msg->arg[0];
    break;
  case HE_AI_WATCH_TRANSPORT:
    ev->trade.cart = msg->cart;
    ev->trade.building = msg->startBld;
    ev->trade.trader = msg->target;
    for (k = 0; k < 3; k++) {
      ev->trade.sellBuilding[k] = msg->dst[k];
      ev->trade.buyBuilding[k] = msg->dst[3 + k];
      ev->trade.sell[k] = msg->item[k];
      ev->trade.buy[k] = msg->item[3 + k];
      ev->trade.buyAmount[k] = msg->amount[k];
    }
    ev->trade.deferred = msg->deferTrade;
    break;
  case HE_OBJEKT_BAUEN:
    ev->buildObject.building = msg->arg[0];
    ev->buildObject.good = msg->arg[2];
    break;
  case HE_GEBAEUDE_BAUEN:
    ev->construction.payer = msg->build.owner;
    ev->construction.buildingKind = msg->build.kind;
    ev->construction.carry = msg->build.cost;
    for (k = 0; k < 3; k++) {
      ev->construction.pos[k] = msg->build.pos.v.e[k];
      ev->construction.rot[k] = msg->build.rot[k];
    }
    memcpy(ev->construction.model, msg->build.path, sizeof(ev->construction.model));
    break;
  case HE_MEISTER_PRUEFUNG:
    HE_TAKE(masterExam.character);
    HE_TAKE(masterExam.runsLeft);
    break;
  case HE_MEISTER_PRUEFUNG_MSG:
    HE_TAKE(examNotice.character);
    break;
  case HE_MEISTER_BESTANDEN:
    HE_TAKE(examPassed.character);
    break;
  case HE_GELDBOTE:
    ev->moneyMessenger.building = msg->payment.bld;
    ev->moneyMessenger.town = msg->payment.town;
    ev->moneyMessenger.amount = msg->payment.amount;
    break;
  case HE_ENTLASSEN:
    HE_TAKE(dismissal.worker);
    break;
  case HE_BEFOERDERN:
    HE_TAKE(promotion.character);
    break;
  case HE_PERSONAL_KUENDIGEN:
    HE_TAKE(workerQuits.character);
    break;
  case HE_PERSONAL_STEHLEN:
    HE_TAKE(workerTheft.character);
    break;
  case HE_KRAEUTER_SAMMELN:
    ev->herbGathering.count = msg->goodsOrder.count;
    ev->herbGathering.good = msg->goodsOrder.item;
    ev->herbGathering.room = msg->goodsOrder.obj;
    break;
  case HE_GETIER_FANGEN:
    ev->animalHunt.count = msg->goodsOrder.count;
    ev->animalHunt.good = msg->goodsOrder.item;
    ev->animalHunt.room = msg->goodsOrder.room;
    break;
  case HE_SPIELER_TRAINIEREN:
    HE_TAKE(study.skill);
    HE_TAKE(study.character);
    HE_TAKE(study.room);
    break;
  case HE_GEHEIM_TREFFEN:
    HE_TAKE(secretMeeting.due);
    break;
  case HE_SPIONAGE:
    ev->spying.target = msg->espionage.bld;
    ev->spying.victim = msg->espionage.target;
    ev->spying.fee = msg->espionage.price;
    ev->spying.days = msg->espionage.length;
    break;
  case HE_SABOTAGE:
    ev->sabotage.target = msg->sabotage.bld;
    ev->sabotage.fee = msg->sabotage.price;
    break;
  case HE_PRUEGEL:
    ev->brawl.place = msg->beatUp.obj;
    ev->brawl.victim = msg->beatUp.ch;
    ev->brawl.fee = msg->beatUp.cost;
    break;
  case HE_GELAGE:
    HE_TAKE(carousal.spent);
    break;
  case HE_KERKER_MEISTER_BESTECHEN:
    HE_TAKE(bribe.held);
    HE_TAKE(bribe.jailer);
    HE_TAKE(bribe.amount);
    break;
  case HE_ENTFUEHREN:
    HE_TAKE(kidnap.victim);
    HE_TAKE(kidnap.target);
    HE_TAKE(kidnap.guild);
    break;
  case HE_SPIELER_ENTFUEHRT:
    HE_TAKE(ransom.victim);
    HE_TAKE(ransom.guild);
    break;
  case HE_LOESEGELD:
    HE_TAKE(ransomDemand.victim);
    HE_TAKE(ransomDemand.master);
    HE_TAKE(ransomDemand.ransom);
    break;
  case HE_EINBRUCH:
    HE_TAKE(burglary.target);
    HE_TAKE(burglary.guild);
    break;
  case HE_UPGRADE_DUMMY:
    HE_TAKE(objectUpgrade.good);
    HE_TAKE(objectUpgrade.from);
    HE_TAKE(objectUpgrade.notify);
    break;
  case HE_GEB_VERKAUFEN:
    HE_TAKE(buildingSale.building);
    HE_TAKE(buildingSale.price);
    break;
  case HE_GEB_RENOVIEREN:
    HE_TAKE(renovation.building);
    HE_TAKE(renovation.points);
    break;
  case HE_GEB_UPGRADEN:
    HE_TAKE(buildingUpgrade.building);
    break;
  case HE_GEB_RAUM_UPGRADEN:
    ev->roomUpgrade.building = msg->roomUpgrade.bld;
    ev->roomUpgrade.good = msg->roomUpgrade.good;
    break;
  case HE_GEB_ABREISSEN:
    HE_TAKE(demolition.building);
    break;
  case HE_GEB_KAUFANGEBOT:
    HE_TAKE(purchaseOffer.building);
    HE_TAKE(purchaseOffer.price);
    HE_TAKE(purchaseOffer.buyer);
    break;
  case HE_KREDIT:
    ev->loan.building = msg->credit.bld;
    ev->loan.partner = msg->credit.from;
    ev->loan.amount = msg->credit.amount;
    ev->loan.days = msg->credit.term;
    ev->loan.interest = msg->credit.interest;
    break;
  case HE_ERNTEN:
    HE_TAKE(harvest.building);
    HE_TAKE(harvest.worker);
    HE_TAKE(harvest.plant);
    break;
  case HE_ARBEITER_EINSTELLEN:
    ev->workerHire.title = msg->hireTitle;
    for (k = 0; k < HE_HIRE_ROWS; k++)
      ev->workerHire.requests[k] = msg->hireRows[k];
    ev->workerHire.target = msg->hireRoom;
    break;
  case HE_MEISTER_EINSTELLEN:
    ev->masterHire.job = msg->hireTitle;
    ev->masterHire.left = msg->hireMaster;
    ev->masterHire.target = msg->hireMasterRoom;
    break;
  case HE_TRANSPORT:
    ev->transport.cart = msg->cart;
    ev->transport.start = msg->startBld;
    ev->transport.goal = msg->target;
    ev->transport.escorts = msg->dst[5];
    ev->transport.quiet = msg->flag9e;
    ev->transport.order = msg->postingEvent;
    break;
  case HE_REPARATUR:
    ev->cartRepair.cart = msg->repair.car;
    ev->cartRepair.points = msg->repair.n;
    ev->cartRepair.per = msg->repair.mode;
    ev->cartRepair.notify = msg->repair.cost;
    break;
  case HE_MESSAGEBOX:
    HE_TAKE(messageBox.picture);
    HE_TAKE(messageBox.building);
    HE_TAKE(messageBox.object);
    HE_TAKE(messageBox.party);
    HE_TAKE(messageBox.selected);
    ev->messageBox.flags = msg->textFlags;
    break;
  case HE_LAGERSLOTS_BAUEN:
    HE_TAKE(slotOrder.object);
    HE_TAKE(slotOrder.first);
    HE_TAKE(slotOrder.second);
    break;
  case HE_LAGER_ERWEITERN:
    HE_TAKE(storeExtension.store);
    HE_TAKE(storeExtension.rounds);
    break;
  case HE_GEB_SPIONAGE:
    HE_TAKE(buildingSpying.target);
    HE_TAKE(buildingSpying.home);
    break;
  case HE_UEBERFALL:
    HE_TAKE(ambush.place);
    break;
  case HE_ANGRIFF:
    HE_TAKE(attack.target);
    HE_TAKE(attack.start);
    break;
  case HE_EVT_GROSS_BRAND:
    ev->fire.buildings[0] = msg->disaster.target;
    ev->fire.radius = msg->disaster.radius;
    break;
  case HE_EVT_BRAND:
    HE_TAKE(burning.building);
    HE_TAKE(burning.duration);
    ev->burning.fire = msg->srcEvent;
    ev->burning.news = msg->ownerNews;
    break;
  case HE_EVT_WIRBELSTURM:
    ev->storm.buildings[0] = msg->disaster.target;
    ev->storm.radius = msg->disaster.radius;
    break;
  case HE_HEILEN:
    HE_TAKE(healing.character);
    HE_TAKE(healing.room);
    break;
  case HE_INIT_BETRIEB:
    HE_TAKE(newWorker.building);
    HE_TAKE(newWorker.share);
    break;
  case HE_DIE_PLAYER:
    HE_TAKE(playerDeath.character);
    break;
  case HE_KILL_PLAYER:
    HE_TAKE(kill.character);
    break;
  case HE_RAUBZUG:
    HE_TAKE(robbery.target);
    HE_TAKE(robbery.home);
    break;
  case HE_SPUK:
    HE_TAKE(haunting.home);
    HE_TAKE(haunting.victim);
    HE_TAKE(haunting.haunter);
    HE_TAKE(haunting.paid);
    break;
  case HE_HAUCH_DES_VERFALLS:
    HE_TAKE(decay.home);
    HE_TAKE(decay.victim);
    HE_TAKE(decay.agent);
    HE_TAKE(decay.paid);
    break;
  case HE_PAKT_MIT_DEM_TOD:
    HE_TAKE(plunder.agent);
    break;
  case HE_PAKT_ANGEBOT:
    HE_TAKE(plunderOffer.deal);
    break;
  case HE_MEISTER_PRODUKTION:
    ev->masterwork.good = msg->itemId;
    break;
  case HE_GRABPFLEGE:
    ev->graveCare.size = msg->graveWork.size;
    ev->graveCare.entry = msg->graveWork.index;
    break;
  case HE_PAKT_FRIST:
    HE_TAKE(pactDue.price);
    break;
  case HE_FRIEDHOF_TRAINIEREN:
    HE_TAKE(graveTraining.trainee);
    HE_TAKE(graveTraining.skill);
    HE_TAKE(graveTraining.object);
    break;
  case HE_TREFFEN:
    HE_TAKE(meeting.building);
    HE_TAKE(meeting.radius);
    HE_TAKE(meeting.kind);
    break;
  case HE_TREFFEN_SZENE:
    HE_TAKE(meetingScene.partner);
    HE_TAKE(meetingScene.kind);
    break;
  case HE_GRABPACHT:
    ev->graveLease.building = msg->lease.bld;
    ev->graveLease.size = msg->lease.size;
    ev->graveLease.entry = msg->lease.entry;
    ev->graveLease.price = msg->lease.price;
    ev->graveLease.years = (unsigned short)msg->lease.years;
    break;
  case HE_FRIEDHOF_DIEBSTAHL:
    HE_TAKE(graveyardTheft.worker);
    break;
  case HE_FRIEDHOF_ARBEITER:
  case HE_ZIGEUNER_BESUCH:
    HE_TAKE(gypsyApproach.approach);
    HE_TAKE(gypsyApproach.figure);
    break;
  case HE_ZIGEUNER_FLUCH:
    HE_TAKE(gypsyCurse.gypsy);
    HE_TAKE(gypsyCurse.cursed);
    break;
  case HE_THEATERSTUECK:
    HE_TAKE(theaterPlay.play);
    break;
  case HE_GAUKLER_VORSTELLUNG:
  case HE_ZIGEUNER_TRAEGHEIT:
  case HE_KLEINER_VERLUST:
  case HE_EREIGNIS_WARE:
  case HE_GEHEIMRAUM:
    HE_TAKE(secretRoom.target);
    HE_TAKE(secretRoom.home);
    HE_TAKE(secretRoom.victim);
    HE_TAKE(secretRoom.agent);
    HE_TAKE(secretRoom.way);
    HE_TAKE(secretRoom.strength);
    break;
  case HE_GEHEIMRAUM_SPERRE:
    HE_TAKE(secretRoomBlock.building);
    HE_TAKE(secretRoomBlock.character);
    break;
  case HE_DOMIZIL:
    HE_TAKE(domicile.victim);
    HE_TAKE(domicile.owner);
    break;
  case HE_ALCHIMIST_NEUES_REZEPT:
    HE_TAKE(recipeResearch.alchemist);
    HE_TAKE(recipeResearch.total);
    break;
  case HE_ALCHIMIST_REZEPT_VERBESSERN:
  case HE_ALCHIMIST_TRAINIEREN:
    HE_TAKE(alchemistStudy.character);
    HE_TAKE(alchemistStudy.id);
    HE_TAKE(alchemistStudy.start);
    break;
  case HE_EVT_RAUBRITTER:
    ev->robberKnights.runs = msg->countdownRuns;
    break;
  case HE_EVT_BETEILIGUNG:
    ev->investmentReturn.wait = msg->investment.wait;
    ev->investmentReturn.stake = (unsigned)msg->investment.amount;
    break;
  case HE_EVT_PEST:
    HE_TAKE(plague.left);
    break;
  case HE_BERUFSAUSBILDUNG:
    ev->apprenticeship.parent = msg->apprenticeship.parent;
    ev->apprenticeship.job = msg->apprenticeship.bldClass;
    ev->apprenticeship.cost = msg->apprenticeship.price;
    break;
  case HE_UNI:
    ev->university.parent = msg->study.parent;
    ev->university.cost = msg->study.price;
    ev->university.skills[0] = msg->study.subject;
    ev->university.skills[1] = msg->study.level;
    break;
  case HE_TALENT_SPIELER:
    ev->talentTraining.skill = msg->training.talent;
    break;
  case HE_AMT_VERGABE:
    ev->skillUp.skill = msg->skillLevel.skill;
    ev->skillUp.level = msg->skillLevel.level;
    break;
  case HE_BARDE:
    break;
  case HE_SIM_UNFALL:
  case HE_SIM_WIRTSHAUS:
  case HE_SIM_KRANKHEITEN:
  case HE_SIM_EINWANDERUNG:
  case HE_SPAZIERGANG:
    break;
  case HE_EFFEKT:
    ev->effect.building = msg->effect.target;
    ev->effect.good = msg->effect.good;
    break;
  case HE_HEIMSCHICKEN:
    ev->sendHome.building = msg->effect.target;
    break;
  case HE_SENSENMANN:
    ev->reaper.home = msg->plague.bld;
    ev->reaper.from = msg->plague.target;
    ev->reaper.to = msg->plague.next;
    ev->reaper.next = msg->plague.walk;
    ev->reaper.step = msg->plague.step;
    ev->reaper.left = msg->plague.left;
    break;
  case HE_AUFRUHR:
    HE_TAKE(riot.mode);
    break;
  case HE_BETRIEBS_PRUEFUNG:
    HE_TAKE(audit.inspector);
    HE_TAKE(audit.building);
    HE_TAKE(audit.home);
    HE_TAKE(audit.homeRoom);
    break;
  case HE_UMLAND_PATROL:
    HE_TAKE(countryPatrol.place);
    HE_TAKE(countryPatrol.home);
    HE_TAKE(countryPatrol.homeRoom);
    break;
  case HE_PACHT:
    HE_TAKE(leaseAuction.building);
    HE_TAKE(leaseAuction.price);
    break;
  case HE_TITEL_VERGABE:
    ev->titleCeremony.title = msg->rankUp.rank;
    ev->titleCeremony.character = msg->rankUp.ch;
    break;
  case HE_MEISTER_PRUEFUNG_FRAGE:
    ev->examQuestion.offer = msg->exam.examId;
    break;
  case HE_MEISTER_PRUEFUNG_ANGEBOT:
    HE_TAKE(examOffer.character);
    break;
  case HE_VERZOEGERUNG:
    HE_TAKE(delay.days);
    break;
  case HE_BEKEHRUNG:
    HE_TAKE(conversion.left);
    HE_TAKE(conversion.rounds);
    HE_TAKE(conversion.from);
    break;
  case HE_SITZUNG:
  case HE_STAMMTISCH_MSG:
  case HE_GOTTESDIENST:
  case HE_DROHEN_MSG:
  case HE_BUCH_SCHREIBEN:
  case HE_RANGLISTE:
  case HE_DUMMY_7B:
  case HE_TUTORIAL_RUNDGANG:
  case HE_TUTORIAL_INTRO:
  case HE_BEWERBER:
    break;
  case HE_REICHSAMT_VERGABE:
    HE_TAKE(officeAward.character);
    HE_TAKE(officeAward.office);
    break;
  case HE_RANDOM_EVENT:
    ev->randomMessage.id = msg->aiMsg.chr;
    ev->randomMessage.type = msg->aiMsg.type;
    break;
  case HE_RANDOM_GESELLE:
    ev->randomJourneyman.character = msg->freeBuilding.chr;
    ev->randomJourneyman.building = msg->freeBuilding.bld;
    ev->randomJourneyman.room = msg->freeBuilding.obj;
    ev->randomJourneyman.news = msg->freeBuilding.textId;
    break;
  case HE_GELDSTRAFE:
  case HE_PRANGER:
    HE_TAKE(punishment.amount);
    HE_TAKE(punishment.paymentsLeft);
    break;
  case HE_NACHWUCHS:
    break;
  case HE_TASCHENDIEB:
    HE_TAKE(pickpocketGang.leader);
    break;
  case HE_SCHUTZGELD:
    HE_TAKE(protection.collector);
    HE_TAKE(protection.victim);
    HE_TAKE(protection.home);
    HE_TAKE(protection.homeRoom);
    break;
  case HE_SCHUTZGELD_MSG:
    HE_TAKE(protectionQuestion.protection);
    break;
  case HE_DUNKLE_ECKE:
    HE_TAKE(darkCorner.victim);
    HE_TAKE(darkCorner.room);
    break;
  case HE_TALENT_BONUS:
    ev->skillBonus.skill1 = msg->skillBonus.skill1;
    ev->skillBonus.skill2 = msg->skillBonus.skill2;
    ev->skillBonus.add1 = msg->skillBonus.bonus1;
    ev->skillBonus.add2 = msg->skillBonus.bonus2;
    ev->skillBonus.hours = msg->skillBonus.hours;
    break;
  case HE_STAMMTISCH:
    HE_TAKE(innMeeting.inn);
    break;
  case HE_PROZESS:
    HE_TAKE(trial.seats);
    HE_TAKE(trial.at.kind);
    break;
  case HE_ANSCHWAERZEN_MSG:
    HE_TAKE(denunciation.culprit);
    HE_TAKE(denunciation.denouncer);
    HE_TAKE(denunciation.judge);
    break;
  case HE_PAMPHLET:
    ev->pamphlet.victim = msg->pamphlet.about;
    ev->pamphlet.text = msg->pamphlet.variant;
    break;
  case HE_FEST_MSG:
    ev->feastInvitation.when = msg->inviteWhen;
    HE_TAKE(feastInvitation.from);
    HE_TAKE(feastInvitation.feast);
    break;
  case HE_FEST:
    HE_TAKE(feast.guests);
    HE_TAKE(feast.menu);
    HE_TAKE(feast.music);
    HE_TAKE(feast.inviteGuests);
    break;
  case HE_STREIFE:
    HE_TAKE(patrol.target);
    HE_TAKE(patrol.start);
    HE_TAKE(patrol.way);
    HE_TAKE(patrol.guards);
    break;
  case HE_RAZZIA:
    HE_TAKE(raid.target);
    HE_TAKE(raid.start);
    break;
  case HE_DROHEN:
    HE_TAKE(threat.victim);
    HE_TAKE(threat.threatener);
    break;
  case HE_FURCHT_EINFLOESSEN:
    HE_TAKE(intimidation.intimidator);
    HE_TAKE(intimidation.victim);
    break;
  case HE_WERBUNG:
    HE_TAKE(courtship.suitor);
    HE_TAKE(courtship.courted);
    break;
  case HE_ERPRESSUNG:
    HE_TAKE(blackmail.blackmailer);
    HE_TAKE(blackmail.victim);
    HE_TAKE(blackmail.interrogation);
    break;
  case HE_BELEIDIGUNG_MSG:
    HE_TAKE(duelChallenge.insult);
    break;
  case HE_BELEIDIGUNG:
    ev->insult.insulter = msg->letter.from;
    ev->insult.insulted = msg->letter.victim;
    ev->insult.occasion = msg->letter.text1;
    ev->insult.text = msg->letter.text2;
    break;
  case HE_GELIEBTE:
    HE_TAKE(lover.keeper);
    HE_TAKE(lover.lover);
    break;
  case HE_ALCHIMIST_LABOR:
  case HE_HANSE_POLITIK:
  case HE_NACHTWAECHTER:
  case HE_TITEL_FRIST:
  case HE_TUTORIAL_HINWEIS:
  case HE_TIPP:
  case HE_STADTWACHE_STREIFE:
  case HE_SIM_PERSONAL:
  case HE_MARKT_SUPERVISOR:
  case HE_HISTORIE:
  case HE_PRODUKTION_FERTIG_MSG:
  case HE_MAUER_BAUEN:
  case HE_MISSION_SUPERVISOR:
  case HE_MISSION_DONE_MSG:
  case HE_EVT_KOMMENTARE:
  case HE_EVT_STADTFEST:
  case HE_EVT_SPENDE:
  case HE_EVT_BETEILIGUNG_MSG:
  case HE_EVT_SOELDNER_PLUENDERN:
  case HE_EVT_SOELDNER_MARODIEREN:
  case HE_ESKORTE_VERHINDERN:
    break;
  default:
    memcpy(ev->tail, msg->arg, sizeof(ev->tail));
  }
}

HEEVENT *he_CreateEvent(AIMSG *msg) {
  AICHAR *ch = 0;
  HEEVENT *ev;
  int j, k;

  if (msg->type >= 0xa7 || he_AllocHandlersTbl[msg->type] == 0 ||
      he_aRunHandlers[msg->type] == 0)
    return 0;
  if (msg->to != -1 && (ch = gm_FindChar(msg->to)) == 0)
    return 0;
  ev = he_FreeRecord(msg->type);
  if (ev == 0)
    return 0;
  if (msg->to == -1) {
    ev->charNetId = -1;
    ev->charId = 0xffff;
  } else {
    ev->charNetId = ch->netId;
    ev->charId = ch->id;
  }
  if (msg->flags & 8) {
    for (j = 0; j < 0x100; j++)
      if (he_QuickList[j] == 0)
        break;
    /* the port's: a shared kind's record is made on every machine whatever its list holds, unlisted when full (no
       window) */
    if (j == 0x100 && !he_KindShared(msg->type))
      return 0;
    if (j < 0x100) {
      he_QuickList[j] = ev;
      if (j > he_QuickTop)
        he_QuickTop = j;
    }
  }
  ev->kind = msg->type;
  ev->id = ai_Ids.nextEventId;
  ai_Ids.nextEventId++;
  ev->fromId = msg->fromId;
  for (k = 0; k < 0xc; k++)
    ev->words[k] = (&msg->nIds)[k]; /* the message words +0x10..+0x3f */
  ev->start = msg->time;
  ev->opts = msg->flags;
  ev->stage = 0;
  for (k = 0; k < 8; k++)
    ev->ids[k] = msg->ids[k];
  he_TakeKindData(ev, msg);
  he_EventCnt++;
  if (he_KindShared(ev->kind)) {
    AISHARED region = ai_SharedBegin(AI_PART_EVENTS);

    he_AllocHandlersTbl[msg->type](ev);
    ai_SharedEnd(region);
  } else
    he_AllocHandlersTbl[msg->type](ev);
  return ev;
}
unsigned char he_JobKind(HEEVENT_REF job) {
  const HEEVENT *e = he_EventOf(job);

  return e != 0 ? e->kind : 0;
}

/* the port's: the job of a character whose record was freed under him. The original left his job on the freed slot,
   which the next record made takes: his next move left that unrelated record (sv.c sv_MoveMember), whose kind may end
   it, free it or drop a member. In a network game a record of a kind that is not shared takes its slot from each
   machine's own pool (ai.h HE_LOCAL_EVENTS), so that move could also hit another record on each machine. His job is
   WORLD_REF_FREED instead, the slot's references stop resolving; his next move leaves nothing, as the cleared slot's
   kind 0 did */
static void he_DetachFreedJob(HEEVENT *ev) {
  HEEVENT_REF r = he_EventRef(ev);
  AICHAR *c;

  for (c = ai_Chars; c < &ai_Chars[AI_MAX_CHARS]; c++)
    if (c->job == r)
      c->job = WORLD_REF_FREED;
  he_EventRetire(ev);
}

/* 0x53e1f0, frees the event record `ev`: its message box text (+0x7c), its entry in he_QuickList when it is shown in the
   event bar (flags 8: releases its slot first, shrinks he_QuickTop), counts it off (he_EventCnt), clears it and,
   when it was the last used record, shrinks he_EventTop */
void he_FreeEvent(HEEVENT *ev) {
  HEEVENT *q;
  int i, t;
  unsigned short gen;

  if (ev == 0)
    return;
  he_ErrandAtFree(ev);
  if (he_Text(ev)->text != 0)
    mem_Free(he_Text(ev)->text);
  memset(he_Text(ev), 0, sizeof(HEEVENTTEXT));
  if ((ev->opts & 8) != 0 && he_KindShared(ev->kind)) {
    /* the port's: a shared kind's record, unlisted where the list was full (he_CreateEvent), is freed alike */
    if (he_View(ev)->slot != 0)
      he_ReleaseSlot(ev);
    for (i = 0; i < 0x100; i++)
      if (he_QuickList[i] == ev)
        he_QuickList[i] = 0;
    for (t = he_QuickTop; t >= 0 && he_QuickList[t] == 0; t--)
      ;
    he_QuickTop = t < 0 ? 0 : t;
  } else if (ev->opts & 8) {
    for (i = 0; i < 0x100; i++)
      if (he_QuickList[i] == ev)
        break;
    q = he_QuickList[i];
    if (q != ev)
      return;
    if (he_View(q)->slot != 0 && he_View(q)->slot->win != -1)
      he_ReleaseSlot(q);
    t = he_QuickTop;
    he_QuickList[i] = 0;
    if (i == t) {
      for (; t >= 0 && he_QuickList[t] == 0; t--)
        ;
      he_QuickTop = t < 0 ? 0 : t;
    }
  }
  he_EventCnt--;
  he_DetachFreedJob(ev);
  gen = ev->generation;
  memset(ev, 0, sizeof(HEEVENT));
  ev->generation = gen;
  if (ev == he_EventAt((unsigned)he_EventTop)) {
    t = he_EventTop;
    for (; t >= 0 && he_EventAt((unsigned)t)->kind == 0; t--)
      ;
    he_EventTop = t < 0 ? 0 : t;
  }
}

/* the port's (docs/simulation.md, the shared region): a shared region's searches (aishared.h). Each machine makes its
   display's records (the kinds that are not shared: the news boxes, the reaper) in its own record slots, so the slots'
   order differs between the machines, and a network game's display record exists where its human plays only; a part
   that runs on every machine walks the records by their event id, which is the same everywhere, and does not see such
   a record */
char he_FindOrdered;
int he_FindAfter;
static char he_FindById;

int he_SeenShared(const HEEVENT *e) {
  return !ai_InShared() || GAME_SOLO() || he_KindShared(e->kind);
}

/* he_NextEvent's filter: every key set matches, and at least one is set (the original's loop matches nothing
   without a key) */
static int he_FindMatches(const HEEVENT *e) {
  int keys = 0;

  if (e->kind == 0)
    return 0;
  if (he_FindKind != 0xff) {
    if ((unsigned char)e->kind != he_FindKind)
      return 0;
    keys++;
  }
  if (he_FindId != -1) {
    if (e->id != he_FindId)
      return 0;
    keys++;
  }
  if (he_FindChr != 0xffff) {
    if (e->charId != he_FindChr)
      return 0;
    keys++;
  }
  if (he_FindFrom != -1) {
    if (e->fromId != he_FindFrom)
      return 0;
    keys++;
  }
  return keys != 0;
}

/* the match of the lowest id after the last one found (he_FindAfter) */
static HEEVENT *he_NextEventById(void) {
  HEEVENT *e, *best = 0;
  int i;

  if (main_CursorPtr == 0)
    return 0;
  for (i = 0; i <= he_EventTop && i < HE_ALL_EVENTS; i++) {
    e = he_EventAt((unsigned)i);
    if (!he_FindMatches(e) || !he_SeenShared(e) || (!he_FindFirst && e->id <= he_FindAfter))
      continue;
    if (best == 0 || e->id < best->id)
      best = e;
  }
  he_FindFirst = 0;
  main_CursorPtr = best;
  if (best != 0)
    he_FindAfter = best->id;
  return best;
}

/* 0x53e300, the next event record after main_CursorPtr that passes he_FindEvent's filter (he_FindKind, he_FindId, he_FindChr,
   he_FindFrom; a record whose first filters matched stays matched through the free records after it), up to the last
   used record he_EventTop (an error when that is out of range); 0 at the end */
HEEVENT *he_NextEvent(void) {
  char ok = 0;
  HEEVENT *last = 0;
  char match;

  if (he_FindOrdered)
    return he_NextEventById();
  if (he_EventTop < 0 || he_EventTop >= HE_ALL_EVENTS)
    err_Message("he_fn_Handlung(): invalid Handlungen_LAST");
  else
    last = he_EventAt((unsigned)he_EventTop);
  if (main_CursorPtr == 0 || last == 0 || he_EventSlot(main_CursorPtr) >= he_EventSlot(last))
    return 0;
  if (he_FindFirst != 0)
    he_FindFirst = 0;
  else
    main_CursorPtr = he_EventAt(he_EventSlot(main_CursorPtr) + 1);
  for (;;) {
    if (main_CursorPtr->kind != 0) {
      match = 1;
      if (he_FindKind != 0xff) {
        if ((unsigned char)main_CursorPtr->kind == he_FindKind)
          ok = 1;
        else {
          ok = 0;
          match = 0;
        }
      }
      if (match && he_FindId != -1) {
        if (main_CursorPtr->id == he_FindId)
          ok = 1;
        else {
          ok = 0;
          match = 0;
        }
      }
      if (match && he_FindChr != 0xffff) {
        if (main_CursorPtr->charId == he_FindChr)
          ok = 1;
        else {
          ok = 0;
          match = 0;
        }
      }
      if (match && he_FindFrom != -1) {
        if (main_CursorPtr->fromId == he_FindFrom)
          ok = 1;
        else {
          ok = 0;
          match = 0;
        }
      }
    }
    if (ok)
      break;
    if (he_EventSlot(main_CursorPtr) >= he_EventSlot(last)) {
      main_CursorPtr = 0;
      break;
    }
    main_CursorPtr = he_EventAt(he_EventSlot(main_CursorPtr) + 1);
  }
  return main_CursorPtr;
}
/* 0x53e400, starts a search of the event records: n pairs (key, value) set the filter, key 0 the kind (he_FindKind),
   1 the event id (he_FindId), 2 the character index (he_FindChr), 3 the sending building (he_FindFrom), the others
   unset; puts main_CursorPtr on the first used record (0 when there is none) and returns he_NextEvent's first match */
HEEVENT *he_FindEvent(int n, ...) {
  va_list ap;
  int i;

  he_FindKind = 0xff;
  he_FindId = -1;
  he_FindChr = 0xffff;
  he_FindFrom = -1;
  he_FindFirst = 1;
  he_FindUnused = 0;
  he_FindOrdered = (char)(ai_InShared() || he_FindById);
  va_start(ap, n);
  for (i = n; i > 0; i--) {
    switch ((unsigned char)va_arg(ap, int)) {
    case HE_FIND_KIND:
      he_FindKind = (unsigned char)va_arg(ap, int);
      break;
    case HE_FIND_ID:
      he_FindId = va_arg(ap, int);
      break;
    case HE_FIND_CHR:
      he_FindChr = (unsigned short)va_arg(ap, int);
      break;
    case HE_FIND_FROM:
      he_FindFrom = va_arg(ap, int);
      break;
    }
  }
  va_end(ap);
  for (i = 0; i < HE_ALL_EVENTS && he_EventAt((unsigned)i)->kind == 0; i++)
    ;
  main_CursorPtr = he_EventAt((unsigned)(i < HE_ALL_EVENTS ? i : HE_ALL_EVENTS - 1));
  if (i >= 0x400)
    main_CursorPtr = 0;
  return he_NextEvent();
}

HEEVENT *he_FindKindById(int kind) {
  HEEVENT *e;

  he_FindById = 1;
  e = he_FindEvent(1, HE_FIND_KIND, kind);
  he_FindById = 0;
  return e;
}

HEEVENT *he_FindCharKindById(int chr, int kind) {
  HEEVENT *e;

  he_FindById = 1;
  e = he_FindEvent(2, HE_FIND_CHR, chr, HE_FIND_KIND, kind);
  he_FindById = 0;
  return e;
}

/* 0x53e4e0, spreads the gfx infos over the object `obj` (at most 0x20) on a circle around its position: radius 100 (0 for
   a single one), each at half its own height above obj's top */
void he_SpreadGfxInfos(D3OBJECT *obj) {
  int cnt = 0;
  HEGFXINFO *list[32];
  D3VECTOR4 pos;
  float lo, hi, rad, ang;
  int i;
  D3VECTOR4 at;

  for (i = 0; i < 0x40; i++) {
    if (cnt >= 0x20)
      break;
    if (he_GraphicsInfos_arr[i].parent == obj)
      list[cnt++] = &he_GraphicsInfos_arr[i];
  }
  rad = 0.0f;
  if (cnt != 1)
    rad = 100.0f;
  d3_PointToWorld(obj, &obj->pos, &pos.v);
  d3t_GetHeightRange(obj, &lo, &hi);
  pos.y = hi;
  for (i = 0; i < cnt; i++) {
    d3t_GetHeightRange(list[i]->obj, &lo, &hi);
    ang = i * 6.2831855f / (float)cnt;
    at.x = (float)(sin(ang) * rad + pos.x);
    at.y = (float)((hi - lo) * 0.5 + pos.y);
    at.z = (float)(cos(ang) * rad + pos.z);
    d3_SetObjectPos(list[i]->obj, &at.v);
  }
}
/* 0x53e5f0, creates the model object `name` of the gfx info `e` at the top of `obj` (its world position, at its
   height's top), parent obj: shadow mask bits 0xc on, saved-with-scene and flag 4 off, kind 5, alpha 0x80, vertex
   colour (0xc0, 0xa0, 0x80), and a two-key path that turns it about y by 64 pi in 0x8c0; then re-spreads obj's
   gfx infos (he_SpreadGfxInfos). The object, 0 when it could not be created */
D3OBJECT *he_CreateGfxObject(HEGFXINFO *e, char *name, D3OBJECT *obj) {
  D3TEXFLAGS alpha;
  D3ANIMFLAGS f;
  D3VECTOR4 pos; /* the engine's padded vector */
  float lo, hi;
  D3OBJECT *o;
  D3ANIMKEY keys[2];

  d3_PointToWorld(obj, &obj->pos, &pos.v);
  d3t_GetHeightRange(obj, &lo, &hi);
  pos.y = hi;
  o = d3_CreateObject(0, &pos.v, &d3_Origin.v, name);
  e->obj = o;
  e->parent = obj;
  if (o != 0) {
    o->D3OF_SCENESAVED_B &= ~D3OF_SCENESAVED;
    o->stateFlags |= D3OF_TRANSIENT;
    o->flags &= ~D3OF_INQUAD;
    o->kind = 5;
    alpha.all = 0;
    alpha.b[2] = 1;
    alpha.b[0] = 0x80;
    d3_SetObjectAlpha(o, o->info, alpha);
    d3t_SetColor(o, 0xc0, 0xa0, 0x80);
    memset(&f, 0, sizeof(f));
    keys[0].time = 0x8c0;
    keys[1].rot.y = 201.06193f; /* 64 pi */
    f.b[1] &= ~0x14;
    f.b[8] |= 2;
    f.b[1] &= ~8;
    f.b[0] = 0;
    f.b[1] &= ~1;
    keys[0].rot.x = 0.0f;
    keys[0].rot.y = 0.0f;
    keys[0].rot.z = 0.0f;
    keys[0].pos.x = 0.0f;
    keys[0].pos.y = 0.0f;
    keys[0].pos.z = 0.0f;
    keys[1].rot.x = 0.0f;
    keys[1].rot.z = 0.0f;
    keys[1].pos.x = 0.0f;
    keys[1].pos.y = 0.0f;
    keys[1].pos.z = 0.0f;
    d3anim_CreatePath(o, f, 2, keys);
    he_SpreadGfxInfos(obj);
  }
  return o;
}
/* 0x53e780, adds a gfx info for the event `ev`: the model `name` over the object `parent` in the first free of the 0x40
   he_GraphicsInfos_arr (he_CreateGfxObject), with the 3D option (ai_GameSwitches byte 3) only; an unknown parent gives the
   message "he_CreateGfxInfo(): invalid parent :%s" (formatted, never shown; %s prints the parent's name at its
   offset 0). Selects scene 0 meanwhile */
void he_CreateGfxInfo(HEEVENT *ev, char *name, D3OBJECT *parent) {
  int scene = d3_CurrentScene;
  int i;
  HEGFXINFO *e;
  char buf[0x200];

  if (ai_GameSwitches.byte[3] != 0) {
    for (i = 0; i < 0x40; i++) {
      if (he_GraphicsInfos_arr[i].ev == 0)
        break;
    }
    if (i != 0x40) {
      e = &he_GraphicsInfos_arr[i];
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      if (d3_FindObject(0, 0x40, parent, 0) == 0) {
        sprintf(buf, "he_CreateGfxInfo(): invalid parent :%s", parent->name);
        d3if_SelectScene(scene, 1);
      } else {
        e->ev = ev;
        e->eventId = ev->id;
        e->parent = 0;
        he_View(ev)->gfx = e;
        he_CreateGfxObject(e, name, parent);
        d3if_SelectScene(scene, 1);
      }
    }
  }
}
/* 0x53e840, removes the gfx info `e` (frees its object, re-spreads the others on the same parent) */

void he_FreeGfxInfo(HEGFXINFO *g) {
  int sv;
  D3OBJECT *par = g->parent;

  if (g->obj != 0) {
    sv = d3_CurrentScene;
    g->parent = 0;
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    if (par != 0) {
      if (d3_FindObject(0, 0x1c0, par, 0) != 0)
        he_SpreadGfxInfos(par);
    }
    d3if_Delete(g->obj);
    g->obj = 0;
    d3if_SelectScene(sv, 1);
  }
  g->ev = 0;
  g->eventId = -1;
}
/* 0x53e8b0, adds the gfx info of the event `ev` by its kind when it has none (3D option only): 0x1b a coin, 0x1c / 0x1e
   a gold (saw) hammer, 0x1f / 2 a plus hammer, 0x40 binoculars (the player's), 0x1a blows over the event's building;
   an exclamation mark over the notice board (0x35, the pamphlet's victim, scene 0), the tribune (0x6b at stage
   2, scene 0, unless the player's flags1c8 has 0x20000) or the building of a kind 4 event of the player with
   production.lacking */
void he_AddEventGfxInfo(HEEVENT *ev) {
  AIBLD *b;
  unsigned short *ch;
  D3OBJECT *o;

  if (ai_GameSwitches.byte[3] == 0)
    return;
  if (he_View(ev)->gfx != 0)
    return;
  switch ((unsigned char)ev->kind) {
  case HE_GEB_VERKAUFEN:
    b = gm_FindBuildingById(ev->buildingSale.building);
    if (b != 0)
      he_CreateGfxInfo(ev, "he_muenze", AI_BLD_VIEW(b)->object);
    break;
  case HE_GEB_RENOVIEREN:
    b = gm_FindBuildingById(ev->renovation.building);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0)
      he_CreateGfxInfo(ev, "he_hammer_gold", AI_BLD_VIEW(b)->object);
    break;
  case HE_GEB_UPGRADEN:
    b = gm_FindBuildingById(ev->buildingUpgrade.building);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0)
      he_CreateGfxInfo(ev, "he_saege_hammer_gold", AI_BLD_VIEW(b)->object);
    break;
  case HE_GEB_RAUM_UPGRADEN:
    b = gm_FindBuildingById(ev->roomUpgrade.building);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0)
      he_CreateGfxInfo(ev, "he_plus_hammer", AI_BLD_VIEW(b)->object);
    break;
  case HE_UPGRADE_DUMMY:
    b = gm_FindBuildingById(ev->fromId);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0)
      he_CreateGfxInfo(ev, "he_plus_hammer", AI_BLD_VIEW(b)->object);
    break;
  case HE_GEB_SPIONAGE:
    b = gm_FindBuildingById(ev->buildingSpying.target);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0 && ev->charId == ai_PlayerId)
      he_CreateGfxInfo(ev, "he_fernglas", AI_BLD_VIEW(b)->object);
    break;
  case HE_PAMPHLET:
    ch = (unsigned short *)gm_FindChar(ev->pamphlet.victim);
    if (ch != 0 && *ch == ai_PlayerId && d3_CurrentScene == 0) {
      o = d3_FindObject(0, 0x40, 0, "ob_SCHWARZES_BRETT");
      if (o != 0)
        he_CreateGfxInfo(ev, "he_ausrufezeichen", o);
    }
    break;
  case HE_BARDE:
    if (ev->stage == 2 && d3_CurrentScene == 0 &&
        (ai_Chars[ai_PlayerId].flags1c8 & AI_CHF_BARD_SONG) == 0) {
      o = d3_FindObject(0, 0x40, 0, "ob_TRIBUENE");
      if (o != 0)
        he_CreateGfxInfo(ev, "he_ausrufezeichen", o);
    }
    break;
  case HE_PRUEGEL:
    b = gm_FindBuildingById(ev->brawl.meet);
    if (b != 0 && AI_BLD_VIEW(b)->object != 0)
      he_CreateGfxInfo(ev, "he_schlaege", AI_BLD_VIEW(b)->object);
    break;
  case HE_PRODUKTION:
    if (ev->charId == ai_PlayerId && ev->production.lacking != 0) {
      b = gm_FindBuildingById(ev->production.building);
      if (b != 0 && AI_BLD_VIEW(b)->object != 0)
        he_CreateGfxInfo(ev, "he_ausrufezeichen", AI_BLD_VIEW(b)->object);
    }
    break;
  }
}
/* 0x53eba0, removes the gfx infos whose parent changed or when the 3D option is off */

void he_RemoveStaleGfxInfos(void) {
  HEGFXINFO *p;

  for (p = he_GraphicsInfos_arr; (int)p < (int)(he_GraphicsInfos_arr + 0x40); p++)
    if (p->ev != 0 && (p->ev->id != p->eventId || ai_GameSwitches.byte[3] == 0))
      he_FreeGfxInfo(p);
}
/* 0x53ebe0, removes the gfx infos of the object `obj` */

void he_RemoveGfxInfos(D3OBJECT *obj) {
  HEGFXINFO *p = he_GraphicsInfos_arr;

  do {
    if (p->parent == obj)
      he_FreeGfxInfo(p);
    p++;
  } while ((intptr_t)p < (intptr_t)&he_GraphicsInfos_arr[0x40]);
}
/* 0x53ec10, calls 0x4471b0 for the gfx infos of the object `obj` */

void he_ShowObjectInfos(D3OBJECT *obj, int a) {
  HEGFXINFO *p = he_GraphicsInfos_arr;

  do {
    if (p->parent == obj)
      d3if_Show(p->obj, a);
    p++;
  } while ((intptr_t)&p->obj < (intptr_t)&he_GraphicsInfos_arr[0x40].obj);
}
/* 0x53ec40, makes the event `r` due now (stage -2, end = the game clock) when its character is gone (another netId
   or kind 0xf) or dead (lifeState 0) for the kinds of the list */

void he_RecheckEventPerson(HEEVENT *ev) {
  unsigned short us = ev->charId;

  if (us == 0xffff)
    return;
  if ((int)ai_Chars[us].netId != ev->charNetId || ai_Chars[us].kind == AICHAR_DEAD)
    goto reset;
  if (ai_Chars[us].lifeState > 0)
    return;
  switch ((unsigned char)ev->kind) {
  case HE_SPIELER_TRAINIEREN:
  case HE_SPIONAGE:
  case HE_SABOTAGE:
  case HE_PRUEGEL:
  case HE_DROHEN_MSG:
  case HE_DROHEN:
  case HE_ANSCHWAERZEN_MSG:
  case HE_PAMPHLET:
  case HE_FEST_MSG:
  case HE_FEST:
  case HE_GELAGE:
  case HE_WERBUNG:
  case HE_ERPRESSUNG:
  case HE_BELEIDIGUNG_MSG:
  case HE_BELEIDIGUNG:
  case HE_RANDOM_GESELLE:
  case HE_FURCHT_EINFLOESSEN:
  case HE_BERUFSAUSBILDUNG:
  case HE_UNI:
  case HE_TALENT_SPIELER:
  case HE_TITEL_VERGABE:
  case HE_AMT_VERGABE:
  case HE_GELIEBTE:
  case HE_MEISTER_PRUEFUNG_FRAGE:
    break;
  default:
    return;
  }
reset:
  ev->stage = -2;
  ev->end = ai_Clock;
}
/* 0x53ed40, runs 0x53ec40 on every record of the player *pl (type 2 filter) */

void he_RecheckPersonEvents(unsigned short *pl) {
  HEEVENT *iv = he_FindEvent(1, 2, *pl);

  while (iv != 0) {
    he_RecheckEventPerson(iv);
    iv = he_NextEvent();
  }
}
HEEVENT *he_EventById(int id) {
  int i;

  for (i = 0; i <= he_EventTop && i < HE_ALL_EVENTS; i++)
    if (he_EventAt((unsigned)i)->kind != 0 && he_EventAt((unsigned)i)->id == id)
      return he_EventAt((unsigned)i);
  return 0;
}

/* the original's round posted each simulation to its own player (main.c main_EndRound), so a network game held one
   record per machine, each over the characters of its machine */
static const unsigned char he_TownSimKinds[] = {HE_SIM_UNFALL, HE_SIM_KRANKHEITEN, HE_SIM_WIRTSHAUS};
static int he_TownSimsDropped;
/* the graveyards' workers: the original's round posted their event to its own player (main.c main_EndRound's
   MAIN_NOTE, flag 1), each machine's over every graveyard */
static const unsigned char he_GraveyardWorkerKinds[] = {HE_FRIEDHOF_ARBEITER};
static int he_GraveyardWorkersDropped;

/* a human's own events: the original's machine made them for its own player alone (main.c main_EndRound's MAIN_NOTE,
   flag 1; a random message's journeyman, the title period's announcement), so a network game's save holds its
   player's only */
static const unsigned char he_HumanKinds[] = {HE_TITEL_FRIST, HE_MEISTER_PRUEFUNG_MSG, HE_RANDOM_EVENT,
                                              HE_RANDOM_GESELLE, HE_MISSION_SUPERVISOR};
/* of those, the kinds whose record the port reads otherwise than the original wrote it: the announcement's asked job
   (he_c.c he_RunMasterExamNotice), the journeyman's character in place of his hire's slot (he_person.c
   he_AllocGeselle) */
static const unsigned char he_RecastKinds[] = {HE_MEISTER_PRUEFUNG_MSG, HE_RANDOM_GESELLE};
/* the town's routines of the day: the original's round posted the routine 0x3a, the market supervisor 0x3b and the
   guard patrol 0xa6 from the day master's machine to its player, the night watchman 0x73 from every machine to its
   own (main.c main_GameLoop, flag 1), so a network game's save holds that machine's only */
static const unsigned char he_TownDayKinds[] = {HE_SIM_PERSONAL, HE_MARKT_SUPERVISOR, HE_STADTWACHE_STREIFE,
                                                HE_NACHTWAECHTER};
static int he_TownDayDropped;
/* the town's and the history's events whose network game's record was one machine's (the fire 0x4e, the festival
   0x53, the riot 0x7d, the mercenaries 0x57 / 0x58, the siege's exam offer 0x7f and its question 0x7e, the donation
   0x54, the investment 0x55 and its return 0x56: flag 1, on the machine of its player or of the computer's message) or
   whose copies followed each machine's own draws and frames (a burning 0x4f, the storm 0x50, the comment 0x52, the
   robber knights' countdown 0x51). The plague 0x59's copies took every change from its active copy's posts */
static const unsigned char he_HistoryKinds[] = {
    HE_EVT_GROSS_BRAND,        HE_EVT_BRAND,       HE_EVT_WIRBELSTURM,          HE_EVT_RAUBRITTER,
    HE_EVT_KOMMENTARE,         HE_EVT_STADTFEST,   HE_EVT_SPENDE,               HE_EVT_BETEILIGUNG_MSG,
    HE_EVT_BETEILIGUNG,        HE_EVT_SOELDNER_PLUENDERN, HE_EVT_SOELDNER_MARODIEREN, HE_AUFRUHR,
    HE_MEISTER_PRUEFUNG_ANGEBOT, HE_MEISTER_PRUEFUNG_FRAGE};
/* the town's daily affairs (he_DailyEventChecks): a network game's copies were made on every machine from the day
   master's message to his player (flag 2), his copy active and the others following its posts, which carry what
   the handlers keep; they are kept as the town's */
static const unsigned char he_DailyKinds[] = {HE_GOTTESDIENST, HE_BEWERBER, HE_HANSE_POLITIK, HE_ALCHIMIST_LABOR,
                                              HE_PACHT};
/* the election's award 0xa5: the original's was one machine's (flag 1) without a window of the event bar, which the
   port's question needs (hmt.c hmt_DecideElection) */
static const unsigned char he_AwardKinds[] = {HE_REICHSAMT_VERGABE};
/* the ransom demand 0x3e, the trial's sentences 0x5b and 0x5c, the denunciation 0x2f, the duel challenge 0x46, a
   kontor's carousal 0x38, a healing 0x6c, a gypsy camp's show 0xa1, the gypsy's curse 0x9e and slowdown 0x9f, a
   petty loss 0xa3, the event good 0xa4, a building's people sent home 0x77, a research's object 0x0c, a room upgrade
   0x1f, a demolition 0x20, a bought building's new master 0x6e, a master's hire 0x07, a money messenger 0x27, the
   staff's dismissal 0x31, quitting 0x33 and theft 0x34, the alchemist's research 0x95 .. 0x97, a building's offer
   0x21, a bribe 0x39 and the ceremonies of a passed exam 0x26, a title 0x69 and a skill's level 0x6a: the original
   made each on the machine of its character (flag 1), a computer's on its sender's */
static const unsigned char he_OneMachineKinds[] = {
    HE_LOESEGELD, HE_GELDSTRAFE, HE_PRANGER, HE_ANSCHWAERZEN_MSG, HE_BELEIDIGUNG_MSG, HE_GELAGE, HE_HEILEN,
    HE_GAUKLER_VORSTELLUNG, HE_ZIGEUNER_FLUCH, HE_ZIGEUNER_TRAEGHEIT, HE_KLEINER_VERLUST, HE_EREIGNIS_WARE,
    HE_HEIMSCHICKEN, HE_OBJEKT_BAUEN, HE_GEB_RAUM_UPGRADEN, HE_GEB_ABREISSEN, HE_INIT_BETRIEB,
    HE_MEISTER_EINSTELLEN, HE_GELDBOTE, HE_ENTLASSEN, HE_PERSONAL_KUENDIGEN, HE_PERSONAL_STEHLEN,
    HE_ALCHIMIST_NEUES_REZEPT, HE_ALCHIMIST_REZEPT_VERBESSERN, HE_ALCHIMIST_TRAINIEREN, HE_GEB_KAUFANGEBOT,
    HE_KERKER_MEISTER_BESTECHEN, HE_MEISTER_BESTANDEN, HE_TITEL_VERGABE, HE_AMT_VERGABE};
/* the pamphlet 0x35, the blackmail 0x45, a child's university 0x5f, the domicile 0x9b and the credit 0x23: their
   active copy changed its record without a post (the pamphlet's rounds, the blackmail's due time, the university's
   steps, the credit's days left), which its passive copies never saw, or its passive copies ended before the alloc's
   post came (the domicile's, whose alloc set no due time there), so a network game's copies differ */
static const unsigned char he_UnpostedKinds[] = {HE_PAMPHLET, HE_ERPRESSUNG, HE_UNI, HE_DOMIZIL, HE_KREDIT};
/* set by the round (he_TownDayBegins), kept by the save: the next minute makes the day's routines */
WORLD_BEGIN
static int he_TownDayDue;
WORLD_END

static int he_KindIn(int kind, const unsigned char *kinds, unsigned int n) {
  unsigned int k;

  for (k = 0; k < n; k++)
    if (kinds[k] == kind)
      return 1;
  return 0;
}

#define HE_KIND_IN(kind, kinds) he_KindIn(kind, kinds, sizeof(kinds))

/* an older save's record e of a shared kind that is no state every machine can keep: each machine's save held its own
   copy under its own id. Single player's one machine held every human's, so it keeps those it reads as written */
static int he_LoadedCopyDropped(const HEEVENT *e) {
  if ((e->opts & HE_OPT_COPY_MARKS) == 0)
    return 0;
  if (HE_KIND_IN(e->kind, he_TownSimKinds) || HE_KIND_IN(e->kind, he_GraveyardWorkerKinds) ||
      HE_KIND_IN(e->kind, he_AwardKinds))
    return 1;
  if (HE_KIND_IN(e->kind, he_TownDayKinds) || HE_KIND_IN(e->kind, he_HistoryKinds) ||
      HE_KIND_IN(e->kind, he_OneMachineKinds) || HE_KIND_IN(e->kind, he_UnpostedKinds))
    return !GAME_SOLO();
  return HE_KIND_IN(e->kind, he_HumanKinds) && (!GAME_SOLO() || HE_KIND_IN(e->kind, he_RecastKinds));
}

/* an older save's record of the town's daily affairs as the port's: the town's, of no character, but an
   alchemist's day; the council's passive copy that its post has not reached yet takes the due its active copy's
   alloc set (he_council.c he_ShareLoadedCouncil); the applicants' send slots (stage 1), which no load keeps, none */
static void he_ShareLoadedDaily(HEEVENT *e) {
  if (e->kind != HE_ALCHIMIST_LABOR) {
    e->charId = AI_NO_CHAR;
    e->charNetId = -1;
  }
  if (e->kind == HE_HANSE_POLITIK)
    he_ShareLoadedCouncil(e);
  if (e->kind == HE_BEWERBER && e->stage == 1) {
    e->applicants.applicants[0] = -1;
    e->applicants.applicants[1] = -1;
  }
}

/* an older save's shared errand (he_errand.h) as the port's: the send slots it kept, which no load keeps, none, a
   production's done make as sent; a sale's made object, which its slot alone named, none (the sale ends without its
   effects); a worker hire's spawn, which its slot alone named, spawned anew; a burglary's accusation, which its slot
   alone named, none (it ends as an unreported one), a robbery's too; an attack's, a raid's, an ambush's party, which
   its slot alone named, none (each ends as after its fight; a patrol of the surroundings waiting on it goes home) */
static void he_ShareLoadedErrand(HEEVENT *e) {
  switch (e->kind) {
  case HE_RAUBZUG:
    e->robbery.crime = -1;
    break;
  case HE_RAZZIA:
    if (e->stage == 4)
      e->raid.party = -1;
    break;
  case HE_UEBERFALL:
    if (e->stage == 2) {
      e->ambush.party = -1;
      e->stage = 3;
    }
    break;
  case HE_EINBRUCH:
    if (e->stage == 3)
      e->burglary.crime = -1;
    break;
  case HE_ANGRIFF:
    if (e->stage == 3)
      e->attack.party = -1;
    break;
  case HE_PRODUKTION:
    if (e->production.slot >= 0)
      e->production.slot = HE_PRODUCTION_SENT;
    else
      e->production.slot = HE_PRODUCTION_NONE;
    break;
  case HE_UPGRADE_DUMMY:
    e->objectUpgrade.made = -1;
    break;
  case HE_ARBEITER_EINSTELLEN:
    if (e->stage == 2)
      e->stage = 1;
    break;
  }
}

/* single player's older master hire 0x07 as the port's: a hire waiting for its spawn, which its slot alone named,
   spawns anew. A passed exam's ceremony
   0x26 waiting for its window's click (stage 2) asks again, as one at stage 1 (its voices played) does: the other
   ceremonies' and offers' stage 1, their window shown, is the asking stage */
static void he_ShareLoadedStaff(HEEVENT *e) {
  if (e->kind == HE_MEISTER_EINSTELLEN && e->stage == 2)
    e->stage = 1;
  if (e->kind == HE_MEISTER_BESTANDEN && e->stage == 2)
    e->stage = HE_QUESTION_ASKING;
}

/* an older save's dark deed as the port's: the send slots it kept, which no load keeps, none. A sabotage's, a
   beating's accusation, which its slot alone named, none (it ends as an unreported one); a spy or carrier its stage 0
   still waits for, which its slot alone named, none (the spying is due at its end, the dark corner a day later) */
static void he_ShareLoadedDeed(HEEVENT *e) {
  switch (e->kind) {
  case HE_SABOTAGE:
    e->sabotage.crime = -1;
    break;
  case HE_PRUEGEL:
    e->brawl.crime = -1;
    break;
  case HE_SPIONAGE:
    if (e->stage == 0)
      e->spying.spy = -1;
    break;
  case HE_DUNKLE_ECKE:
    if (e->stage == 0)
      e->darkCorner.carrier = -1;
    break;
  }
}

/* an older save's haunting as the port's: its haunter on his way (the stages 2 to 4) on its job on every machine,
   where only the active copy's machine had moved him (the job kind came to every machine by its field value). The
   job still holds the loaded event id here, which ls.c ls_FixupAfterLoad resolves */
static void he_ShareLoadedHaunting(HEEVENT *e) {
  AICHAR *c = gm_FindChar(e->haunting.haunter);

  if (c != 0 && e->stage >= 2 && e->stage <= 4) {
    c->job = (HEEVENT_REF)e->id;
    c->jobKind = HE_SPUK;
  }
}

/* an older save's plunder offer 0x8b or grave lease offer 0x92 as the port's question, asked until its due time:
   the original's stage 0 opened the window that its stage 1, HE_QUESTION_ASKING, waited on */
static void he_ShareLoadedOffer(HEEVENT *e) {
  if (e->stage == 0)
    e->stage = HE_QUESTION_ASKING;
}

/* single player's older ransom demand 0x3e to the human as the port's question: the original's stage 0 opened the
   window that its stage 1, HE_QUESTION_ASKING, waited on */
static void he_ShareLoadedDemand(HEEVENT *e) {
  if (e->stage == 0 && e->charId != AI_NO_CHAR && AICHAR_IS_HUMAN(ai_Chars[e->charId].kind))
    e->stage = HE_QUESTION_ASKING;
}

/* single player's older denunciation 0x2f or duel challenge 0x46 to a human as the port's question: the original's
   stage 0 opened the window, due in a day / two hours from then, that its stage 1, HE_QUESTION_ASKING, waited on */
static void he_ShareLoadedChallenge(HEEVENT *e) {
  if (e->stage == 0 && e->charId != AI_NO_CHAR && AICHAR_IS_HUMAN(ai_Chars[e->charId].kind))
    he_AskQuestion(e, e->kind == HE_ANSCHWAERZEN_MSG ? 0x18 : 2);
}

/* a network game's older blackmail 0x45, dropped: its partners' marks go with it, so that both may blackmail and be
   blackmailed again */
static void he_DropLoadedBlackmail(const HEEVENT *e) {
  AICHAR *a = gm_FindChar(e->blackmail.blackmailer);
  AICHAR *b = gm_FindChar(e->blackmail.victim);

  if (a != 0)
    a->flags1c8 &= ~AI_CHF_BLACKMAILER;
  if (b != 0)
    b->flags1c8 &= ~AI_CHF_BLACKMAILED;
}

/* a network game's older university 0x5f, dropped: its child loses the mark of the study offered, so that he may be
   sent again */
static void he_DropLoadedUniversity(const HEEVENT *e) {
  if (e->charId != AI_NO_CHAR)
    ai_Chars[e->charId].flags1c8 &= ~AI_CHF_STUDY_OFFERED;
}

/* a network game's older healing 0x6c or show 0xa1, dropped: its workers, whose jobs still hold the loaded event id
   here (ls.c ls_FixupAfterLoad resolves them), leave it */
static void he_DropLoadedWorkers(const HEEVENT *e) {
  AICHAR *c;

  for (c = ai_Chars; c < &ai_Chars[AI_MAX_CHARS]; c++)
    if (c->id != 0xffff && c->job != 0 && (int)c->job == e->id) {
      c->job = (HEEVENT_REF)-1;
      c->jobKind = 0;
    }
}

/* a dropped room upgrade 0x1f or demolition 0x20 takes back its building's mark, which every machine got by its
   alloc's message and which would block the building's next one */
static void he_DropLoadedBuildingMark(const HEEVENT *e) {
  AIBLD *b;

  if (e->kind == HE_GEB_RAUM_UPGRADEN && (b = gm_FindBuildingById(e->roomUpgrade.building)) != 0)
    b->marks &= ~AIBLD_FL_ROOM_UPGRADE;
  if (e->kind == HE_GEB_ABREISSEN && (b = gm_FindBuildingById(e->demolition.building)) != 0)
    b->marks &= ~AIBLD_FL_DEMOLISH;
}

/* an older transport 0xf, construction 0xd, research's object 0xc or new master 0x6e as the port's: the send slots
   and the window it kept, which no load keeps, none. A construction that waited for its payment goes on as paid; one
   that waited for its building ends (the building, which only its slot named, stays without a construction); one
   past it takes the building as its `from`, which the original set on its active copy only. A new master's worker,
   which only its slot named, none (the record ends) */
static void he_ShareLoadedBuildWork(HEEVENT *e) {
  switch (e->kind) {
  case HE_TRANSPORT:
    e->transport.route = -1;
    break;
  case HE_GEBAEUDE_BAUEN:
    if (e->stage == 1)
      e->stage = 2;
    else if (e->stage == 3)
      e->stage = -1;
    else if (e->stage >= 4)
      e->fromId = e->construction.building;
    break;
  case HE_OBJEKT_BAUEN:
    e->buildObject.slot = -1;
    break;
  case HE_INIT_BETRIEB:
    e->newWorker.worker = -1;
    break;
  }
}

/* an older trial 0x2c at its stage 0 as the port's: the hand-over's answer, which its send slot alone named, as the
   crimes now show it: some handed over to the trial (the crime's state its id), done (he_person.c he_AllocTrial) */
static void he_ShareLoadedTrial(HEEVENT *e) {
  int k;

  if (e->stage != 0)
    return;
  e->trial.crimesAnswer = CM_SLOT_REFUSED;
  for (k = 0; k < 0x200; k++)
    if (ai_Crimes[k].id != -1 && (int)ai_Crimes[k].state == e->id)
      e->trial.crimesAnswer = CM_SLOT_DONE;
}

/* an older secret room 0x99 as the port's: at stage 0 its agent, which its spawn's slot alone named, none (it
   ends); the due time of the walks' waits (the stages 1 and 5),
   which its active copy moved without a post, now on every machine; a spy hunt's tries, which it counted in the
   followed spying's id, none yet */
static void he_ShareLoadedSecretRoom(HEEVENT *e) {
  e->secretRoom.tries = 0;
  if (e->stage == 0)
    e->secretRoom.agent = -1;
  if (e->stage == 1 || e->stage == 5)
    e->end = ai_Clock;
}

/* a loaded blackmail 0x45 at its stage 2 holds its partners' marks (he_person.c he_ClearBlackmailMarks), which an
   older save's record did not note */
static void he_ShareLoadedBlackmail(HEEVENT *e) {
  if (e->stage == 2)
    e->blackmail.marks = 1;
}

/* a loaded insult 0x47 at its stage 1 or 2 holds its partners' quarrel marks (he_person.c he_ClearInsultMarks),
   which an older save's record did not note */
static void he_ShareLoadedInsult(HEEVENT *e) {
  if (e->stage == 1 || e->stage == 2)
    e->insult.marks = 1;
}

void he_ShareLoadedEvents(void) {
  HEEVENT *e;
  int i;

  for (i = 0; i <= he_EventTop && i < HE_EVENTS; i++) {
    e = &he_Evts[i];
    if (e->kind == 0 || !he_KindShared(e->kind))
      continue;
    if (he_LoadedCopyDropped(e)) {
      if (HE_KIND_IN(e->kind, he_TownSimKinds))
        he_TownSimsDropped = 1;
      if (HE_KIND_IN(e->kind, he_GraveyardWorkerKinds))
        he_GraveyardWorkersDropped = 1;
      if (HE_KIND_IN(e->kind, he_TownDayKinds))
        he_TownDayDropped = 1;
      if (e->kind == HE_ERPRESSUNG)
        he_DropLoadedBlackmail(e);
      if (e->kind == HE_UNI)
        he_DropLoadedUniversity(e);
      if (e->kind == HE_HEILEN || e->kind == HE_GAUKLER_VORSTELLUNG)
        he_DropLoadedWorkers(e);
      he_DropLoadedBuildingMark(e);
      he_FreeEvent(e);
      continue;
    }
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && HE_KIND_IN(e->kind, he_DailyKinds))
      he_ShareLoadedDaily(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && he_IsSharedErrand(e->kind))
      he_ShareLoadedErrand(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && e->kind == HE_SPUK)
      he_ShareLoadedHaunting(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0)
      he_ShareLoadedDeed(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && (e->kind == HE_PAKT_ANGEBOT || e->kind == HE_GRABPACHT))
      he_ShareLoadedOffer(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && e->kind == HE_LOESEGELD)
      he_ShareLoadedDemand(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && (e->kind == HE_ANSCHWAERZEN_MSG || e->kind == HE_BELEIDIGUNG_MSG))
      he_ShareLoadedChallenge(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && e->kind == HE_PROZESS)
      he_ShareLoadedTrial(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0 && e->kind == HE_GEHEIMRAUM)
      he_ShareLoadedSecretRoom(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0)
      he_ShareLoadedBuildWork(e);
    if ((e->opts & HE_OPT_COPY_MARKS) != 0)
      he_ShareLoadedStaff(e);
    if (e->kind == HE_ERPRESSUNG)
      he_ShareLoadedBlackmail(e);
    if (e->kind == HE_BELEIDIGUNG)
      he_ShareLoadedInsult(e);
    e->opts &= ~HE_OPT_COPY_MARKS;
  }
}

/* the town's record of the shared kind `kind`, made in place; one event id counted whether it is made or not, as a
   message's (cm.c cm_ExLongMessage), so the counter stays alike where one machine's records are full */
static void he_MakeTownEvent(int kind) {
  AIMSG msg;
  int id = ai_Ids.nextEventId;

  memset(&msg, 0, sizeof(msg));
  msg.type = (unsigned char)kind;
  msg.to = -1;
  msg.fromId = -1;
  msg.time = ai_Clock;
  he_CreateEvent(&msg);
  cm_CountEventId(id);
}

void he_MakeTownSims(void) {
  unsigned int k;

  for (k = 0; k < sizeof(he_TownSimKinds); k++)
    if (he_FindEvent(1, 0, he_TownSimKinds[k]) == 0)
      he_MakeTownEvent(he_TownSimKinds[k]);
}

void he_RemakeLoadedTownSims(void) {
  if (he_GraveyardWorkersDropped) {
    he_GraveyardWorkersDropped = 0;
    he_MakeGraveyardWorkers();
  }
  if (!he_TownSimsDropped)
    return;
  he_TownSimsDropped = 0;
  he_MakeTownSims();
}

void he_MakeGraveyardWorkers(void) {
  if (he_FindEvent(1, 0, HE_FRIEDHOF_ARBEITER) == 0)
    he_MakeTownEvent(HE_FRIEDHOF_ARBEITER);
}

/* the town's lasting routines where there are none (the population 0x6d, the bard 0x6b, the walk 0x7a; the original's
   new game posted them once, f3init.c init_OpenTown), then the day's */
static void he_MakeTownRoutines(void) {
  he_PostEvent6d();
  he_PostEvent6b();
  he_PostEvent7a();
  he_PostEvent3a();
  he_PostEvent3b();
  he_PostEventA6();
  he_PostEvent73();
}

void he_TownDayBegins(void) { he_TownDayDue = 1; }

int he_TownDayIsDue(void) { return he_TownDayDue; }

void he_SetTownDayDue(int due) { he_TownDayDue = due != 0; }

void he_MakeTownDay(void) {
  if (!he_TownDayDue)
    return;
  he_TownDayDue = 0;
  he_MakeTownRoutines();
}

void he_RemakeLoadedTownDay(void) {
  HEEVENT *market;
  int i;

  if (!he_TownDayDropped)
    return;
  he_TownDayDropped = 0;
  /* the routine's "sent to work" was the day master's own bit, set on his machine alone */
  for (i = 0; i < AI_MAX_CHARS; i++)
    ai_Chars[i].flags1c8 &= ~AI_CHF_SENT_TO_WORK;
  he_MakeTownRoutines();
  /* the supervisor trades the minutes since its last run: from now, not from the morning's 5:00 */
  market = he_FindEvent(1, 0, HE_MARKT_SUPERVISOR);
  if (market != 0)
    market->workClock = ai_Clock;
}

/* the random messages a human gets at most each day (the original's ai_PostRandomMessages(3, ...)) */
#define HE_RANDOM_MESSAGES_MAX 3

/* a human whose own events run: one who left the game gets none, as his machine took its records with it */
static int he_HumanPlays(const AICHAR *h) {
  return h->id != 0xffff && AICHAR_IS_HUMAN(h->kind) && !ai_HumanLeft(h);
}

/* the human h's own record of the kind, made from its message, which a shared kind's region applies in place */
static void he_SendHumanEvent(const AICHAR *h, int kind, int from) {
  AIMSG msg;

  memset(&msg, 0, sizeof(msg));
  msg.type = (unsigned char)kind;
  msg.to = h->netId;
  msg.fromId = from;
  msg.time = ai_Clock;
  cm_SendLongMessage(&msg);
}

/* in the events' region: the title period's check 0x7c and, while the missions run (not the single mission of the
   mode 5, which the game's start makes), the mission check 0x4c, for every human still playing who has none */
static void he_MakeHumanChecks(void) {
  AICHAR *h;
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    h = &ai_Chars[i];
    if (!he_HumanPlays(h))
      continue;
    if (he_FindEvent(2, 0, HE_TITEL_FRIST, 2, h->id) == 0)
      he_SendHumanEvent(h, HE_TITEL_FRIST, -1);
    if (ai_MissionMode != 5 && ai_MissionMode > -1 && he_FindEvent(2, 0, HE_MISSION_SUPERVISOR, 2, h->id) == 0)
      he_SendHumanEvent(h, HE_MISSION_SUPERVISOR, h->netId);
  }
}

void he_MakeHumanEvents(void) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);
  int i;

  he_MakeHumanChecks();
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (he_HumanPlays(&ai_Chars[i]))
      ai_PostRandomMessages(HE_RANDOM_MESSAGES_MAX, ai_Chars[i].netId);
  ai_SharedEnd(region);
}

void he_MakeLoadedHumanEvents(void) {
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);

  he_MakeHumanChecks();
  ai_SharedEnd(region);
}

/* a shared record whose message asked for a run every frame (0x10) that the original's round start alone gave it (its
   one caller of he_RunEveryFrameEvents, main.c main_BeginPlayerRound): the kidnapping's ransom 0x3d, a child's
   apprenticeship 0x5e and university 0x5f, a running credit 0x23, the robber knights' countdown 0x51, the history's
   comment 0x52, the investment's return 0x56 and a computer's master exam 0x24. An ended credit (paid back by its
   post, its partner gone) runs at the next minute, which frees it, where the original's borrower freed his own at
   once (lc.c ai_RepayLoan) */
static int he_RunsByRound(const HEEVENT *e) {
  return e->kind == HE_SPIELER_ENTFUEHRT || e->kind == HE_BERUFSAUSBILDUNG || e->kind == HE_UNI ||
         e->kind == HE_EVT_RAUBRITTER || e->kind == HE_EVT_KOMMENTARE || e->kind == HE_EVT_BETEILIGUNG ||
         e->kind == HE_MEISTER_PRUEFUNG ||
         (e->kind == HE_KREDIT && e->stage == 0);
}

/* whether the record e of a shared kind is due at a minute's pass: one that runs by the round at none, another whose
   message asked for a run every frame at every one */
static int he_SharedDue(const HEEVENT *e) {
  if (he_RunsByRound(e))
    return 0;
  return (e->opts & HE_OPT_EVERY_FRAME) != 0 || gm_CompareTime(&ai_Clock, &e->end) > 0;
}

/* a pass's shared records in the order of their ids: an id and its record's slot */
typedef struct HESHAREDREC {
  int id, slot;
} HESHAREDREC;

static HESHAREDREC he_SharedPass[HE_EVENTS];

static int he_SharedPassOrder(const void *a, const void *b) {
  int x = ((const HESHAREDREC *)a)->id, y = ((const HESHAREDREC *)b)->id;

  return (x > y) - (x < y);
}

/* the port's: the shared kinds' records on every machine, in the events' region: at a minute's pass those that are
   due, at the round's those that run by the round, whatever their due clock. The original's pass went by the
   records' slots, which differ between machines; the ids do not. A record made during the pass (its id at or above
   the counter at its start) runs from the next pass on, as one made into a slot the pass had passed did. The
   records are listed by id once; each one's slot is looked at afresh when its turn comes, so a handler may free any
   record, its own too, or make one due that comes later. A record waits for no send slot (exSlot): its sends applied
   in place, and the slot number it kept is each machine's, whose send ring may by now have lent it to a send of its
   own still on the way */
static void he_RunSharedPass(int round) {
  int below = ai_Ids.nextEventId, n = 0, i;
  AISHARED region;
  HEEVENT *e;

  for (i = 0; i <= he_EventTop && i < HE_EVENTS; i++) {
    e = &he_Evts[i];
    if (e->kind != 0 && (unsigned char)e->kind < HE_KINDS && he_KindShared(e->kind) && e->id < below &&
        he_RunsByRound(e) == round) {
      he_SharedPass[n].id = e->id;
      he_SharedPass[n].slot = i;
      n++;
    }
  }
  qsort(he_SharedPass, n, sizeof(he_SharedPass[0]), he_SharedPassOrder);
  region = ai_SharedBegin(AI_PART_EVENTS);
  for (i = 0; i < n; i++) {
    e = &he_Evts[he_SharedPass[i].slot];
    if (e->kind == 0 || e->id != he_SharedPass[i].id || (!round && !he_SharedDue(e)))
      continue;
    ai_CountEventRun(e->kind, 1);
    he_RecheckEventPerson(e);
    he_View(e)->exSlot = -1;
    he_aRunHandlers[(unsigned char)e->kind](e);
  }
  ai_SharedEnd(region);
}

void he_RunRoundEvents(void) { he_RunSharedPass(1); }

/* 0x53ed70, the per-frame run of the event records: updates the gfx infos, then calls the run handler (0x758600) of
   every record (not 0x18 flagged) that is due. The port's: the shared kinds' records run first, by
   he_RunSharedPass */

void he_RunEvents(void) {
  int iv, i;
  HEEVENT *pb;

  he_RemoveStaleGfxInfos();
  he_RunSharedPass(0);
  i = 0;
  if (he_EventTop >= 0) {
    do {
      if (i >= HE_ALL_EVENTS)
        return;
      pb = he_EventAt((unsigned)i);
      if (pb->kind != 0 && (pb->opts & 0x18) == 0) {
        he_AddEventGfxInfo(pb);
        iv = gm_CompareTime(&ai_Clock, &pb->end);
        if (iv > 0 && (unsigned char)pb->kind < HE_KINDS && !he_KindShared(pb->kind)) {
          ai_CountEventRun(pb->kind, 0);
          he_RecheckEventPerson(pb);
          he_aRunHandlers[(unsigned char)pb->kind](pb);
        }
      }
      i++;
    } while (i <= he_EventTop);
  }
}
/* ---- the questions (he.h HE_QUESTION_ASKING) ------------------------------------------------------------------ */

static HEWINDOW he_QuestionWindows[HE_KINDS];
static HECLICK he_QuestionClicks[HE_KINDS];
/* the questions this machine's player answered whose command has not arrived yet: their windows stay shut. A ring
   of event ids + 1 (0 empty; the ids only grow), as many as the bar's slots */
#define HE_ANSWERS_SENT 16
static int he_AnswersSent[HE_ANSWERS_SENT];
static int he_AnswersSentNext;

void he_SetQuestionWindow(int kind, HEWINDOW open) {
  if (kind >= 0 && kind < HE_KINDS)
    he_QuestionWindows[kind] = open;
}

void he_SetQuestionClick(int kind, HECLICK click) {
  if (kind >= 0 && kind < HE_KINDS)
    he_QuestionClicks[kind] = click;
}

void he_AskQuestion(HEEVENT *ev, int hours) {
  ev->start = ai_Clock;
  ev->end = ai_Clock;
  gm_AddTime(&ev->end, hours, 0, 0);
  ev->stage = HE_QUESTION_ASKING;
}

static int he_AnswerSent(int id) {
  int i;

  for (i = 0; i < HE_ANSWERS_SENT; i++)
    if (he_AnswersSent[i] == id + 1)
      return 1;
  return 0;
}

int he_AnswerQuestion(HEEVENT *ev, int answer) {
  int slot = pcmd_EventAnswer(ev, ev->stage, answer);

  if (slot < 0)
    return slot;
  he_AnswersSent[he_AnswersSentNext] = ev->id + 1;
  he_AnswersSentNext = (he_AnswersSentNext + 1) % HE_ANSWERS_SENT;
  if (he_View(ev)->slot != 0)
    he_ReleaseSlot(ev);
  return slot;
}

HEEVENT *he_QuestionFor(int chr, int kind) {
  HEEVENT *e, *best = 0;
  int i;

  for (i = 0; i <= he_EventTop && i < HE_ALL_EVENTS; i++) {
    e = he_EventAt((unsigned)i);
    if (e->kind == kind && e->kind != 0 && e->charId == chr && e->stage == HE_QUESTION_ASKING &&
        (best == 0 || e->id < best->id))
      best = e;
  }
  return best;
}

/* the window of a shared question per frame, its presentation only: open while the record asks this machine's
   player, its click the answer. The record's stage, end and fate are the events' region's (he_RunEvents) */
static void he_RunQuestionWindow(HEEVENT *ev) {
  HEWINDOW open = he_QuestionWindows[(unsigned char)ev->kind];
  HECLICK click;
  int asks, answer;

  if (open == 0)
    return;
  asks = ev->stage == HE_QUESTION_ASKING && ev->charId != AI_NO_CHAR && ai_Chars[ev->charId].kind == AICHAR_PLAYER &&
         !he_AnswerSent(ev->id);
  if (!asks) {
    if (he_View(ev)->slot != 0)
      he_ReleaseSlot(ev);
    return;
  }
  if (he_View(ev)->slot == 0) {
    open(ev);
    return;
  }
  /* a ceremony's window (the passed exam, the title) takes a right click or Enter on it as its button
     (sv.c sv_HandleRightClick) */
  if (he_SlotConfirmed != 0 && he_ActiveSlot == he_View(ev)->slot) {
    he_SlotConfirmed = 0;
    answer = HE_ANSWER_YES;
  } else if (gfx_ClickedForm != he_View(ev)->slot->win || d2_ClickId == -1)
    return;
  else
    answer = d2_ClickId == D2CLICK_TEXT ? HE_ANSWER_YES : d2_ClickId == 1 ? HE_ANSWER_NO : HE_ANSWER_DISMISS;
  click = he_QuestionClicks[(unsigned char)ev->kind];
  if (click != 0)
    click(ev, answer);
  he_AnswerQuestion(ev, answer);
}

/* 0x53edf0, runs the run handler of the quick list records (0x74db40). The port's: a shared kind's record only its
   question's window (he_RunQuestionWindow); the others are each machine's own display: a notice's box 0x11, the
   plague's reaper 0x78, the tutorial's host 0x87 */

void he_RunQuickList(void) {
  HEEVENT *pb;
  int i = 0;

  if (he_QuickTop >= 0) {
    do {
      if (i >= 0x100)
        return;
      pb = he_QuickList[i];
      if (pb != 0 && pb->kind < HE_KINDS && he_KindShared(pb->kind))
        he_RunQuestionWindow(pb);
      else if (pb != 0 && pb->kind < HE_KINDS) {
        he_RecheckEventPerson(pb);
        he_aRunHandlers[pb->kind](pb);
      }
      i++;
    } while (i <= he_QuickTop);
  }
}
/* 0x53ee40, runs the run handler of the records with the option 0x10 (runs every frame) */

void he_RunEveryFrameEvents(void) {
  HEEVENT *pb;
  int i = 0;

  if (he_EventTop >= 0) {
    do {
      if (i >= HE_ALL_EVENTS)
        return;
      pb = he_EventAt((unsigned)i);
      if (pb->kind != 0 && (pb->opts & HE_OPT_EVERY_FRAME) != 0 && (unsigned char)pb->kind < HE_KINDS &&
          !he_KindShared(pb->kind)) {
        he_RecheckEventPerson(pb);
        he_aRunHandlers[(unsigned char)pb->kind](pb);
      }
      i++;
    } while (i <= he_EventTop);
  }
}
/* 0x53eea0, counts the time to live of the 0x100 carried-goods records (gm_CarryRecords) down, freeing (ref 0) each one
   that reaches 0 */
void he_AgeCarryRecs(void) {
  int i;

  for (i = 0; i < 0x100; i++) {
    if (--gm_CarryRecords[i].ttl == 0)
      gm_CarryRecords[i].ref = 0;
  }
}
/* 0x53eec0, registers the AP event `name` of the character slot `chr` with `apIncome` and `cost` in the first free (no
   apIncome, cost or name) of the 0x100 he_ApEvents, for 2 rounds; 0 when all are used */
HEAPEVENT *he_AddApEvent(int chr, char *name, int apIncome, int cost) {
  int i;
  HEAPEVENT *e;

  for (i = 0; i < 0x100; i++) {
    if (he_ApEvents[i].apIncome == 0 && he_ApEvents[i].cost == 0 &&
        he_ApEvents[i].name[0] == 0)
      break;
  }
  if (i >= 0x100) {
    err_Message("he_RegisterApEvent(): Too many ApEvents...");
    return 0;
  }
  e = &he_ApEvents[i];
  e->chr = chr;
  e->apIncome = apIncome;
  e->cost = cost;
  e->roundsLeft = 2;
  strncpy(e->name, name, 0x3f);
  return e;
}
/* 0x53ef50, counts the rounds of the he_ApEvents down; an expired one loses its apIncome, cost and name (is free) */
void he_CountDownApEvents(void) {
  int i;

  for (i = 0; i < 0x100; i++) {
    if (--he_ApEvents[i].roundsLeft <= 0) {
      he_ApEvents[i].apIncome = 0;
      he_ApEvents[i].cost = 0;
      he_ApEvents[i].name[0] = 0;
    }
  }
}

/* 0x53ef80, the sum of the values (+8) of the AP events of the character slot `chr` (+4) */

int he_SumApEvents(int chr) {
  int sum = 0;
  HEAPEVENT *p = he_ApEvents;

  do {
    if (p->apIncome != 0 && p->chr == chr)
      sum += p->apIncome;
    p++;
  } while ((intptr_t)&p->apIncome < (intptr_t)&he_ApEvents[0x100].apIncome);
  return sum;
}
/* 0x53efb0, the sum of the values (+0xc) of the AP events of the character slot `chr` (+4) */

int he_SumApEventCosts(int chr) {
  int sum = 0;
  HEAPEVENT *p = he_ApEvents;

  do {
    if (p->cost != 0 && p->chr == chr)
      sum += p->cost;
    p++;
  } while ((intptr_t)&p->cost < (intptr_t)&he_ApEvents[0x100].cost);
  return sum;
}

/* the 0x6d / 0x6b / 0x7a events when none exists yet. The original posted them to the current player (flag 2: the
   host's copy active); the port's are the town's records, made in place on every machine (he_MakeTownDay) */
#define HE_ONCE(typ)                                                           \
  if (he_FindEvent(1, 0, typ) == 0)                                            \
    he_MakeTownEvent(typ);

/* 0x53efe0, posts the event 0x6d (once) */
void he_PostEvent6d(void) { HE_ONCE(0x6d) }
/* 0x53f070, posts the event 0x6b (once) */

void he_PostEvent6b(void) { HE_ONCE(0x6b) }
/* 0x53f100, posts the event 0x7a (once) */

void he_PostEvent7a(void) { HE_ONCE(0x7a) }
/* 0x53f190, posts the church service event 0x2b (HE_GOTTESDIENST) for every church (gt_KIRCHE) that has none yet (the message's fromId is the
   building); once one building has its event, the rest of the walk posts nothing. The port's: the town's record, of
   no character, where the original's went to its machine's player; in the day's turn it is made in place
   (he_DailyEventChecks) */
void he_PostChurchServices(void) {
  AIMSG m;
  int found = 0;
  HEEVENT *ev;
  AIBLD *b;

  memset(&m, 0, sizeof(m));
  for (b = gm_BuildQuery(1, 5, gt_KIRCHE); b != 0; b = gm_BuildNext()) {
    for (ev = he_FindEvent(1, 0, HE_GOTTESDIENST); ev != 0; ev = he_NextEvent()) {
      if (ev->fromId == b->id) {
        found = 1;
        break;
      }
    }
    if (!found) {
      m.type = HE_GOTTESDIENST;
      m.time = ai_Clock;
      m.to = -1;
      m.fromId = b->id;
      m.service.mode = 0;
      cm_SendLongMessage(&m);
    }
  }
}
/* 0x53f270, posts the events 0x86 and 0xa2 to the player's character, each when none exists yet. The port's: the
   town's records, of no character. The original's recheck (he_RecheckEventPerson) ended the records of the day
   master's character at its death: the council, which has no ended stage, stood still for good */
void he_PostPlayerEvents86a2(void) {
  AIMSG m;

  if (he_FindEvent(1, 0, HE_BEWERBER) == 0) {
    memset(&m, 0, sizeof(m));
    m.type = HE_BEWERBER;
    m.to = -1;
    m.fromId = -1;
    m.time = ai_Clock;
    cm_SendLongMessage(&m);
  }
  if (he_FindEvent(1, 0, HE_HANSE_POLITIK) == 0) {
    memset(&m, 0, sizeof(m));
    m.type = HE_HANSE_POLITIK;
    m.to = -1;
    m.fromId = -1;
    m.time = ai_Clock;
    cm_SendLongMessage(&m);
  }
}
/* 0x53f370, posts the event 0x98 for every building of kind 0x1e (workshop) that has none (he_FindEvent key 3, the
   message's fromId: the building) and an owner (ahm_OwnerChar), to that owner */
void he_PostWorkshopEvents98(void) {
  AIBLD *b;
  AICHAR *o;

  for (b = gm_BuildQuery(1, 5, gt_DOMIZIL); b != 0; b = gm_BuildNext()) {
    AIMSG m;

    if (he_FindEvent(2, 0, HE_ALCHIMIST_LABOR, 3, b->id) == 0 &&
        (o = ahm_OwnerChar(b)) != 0) {
      memset(&m, 0, sizeof(m));
      m.type = HE_ALCHIMIST_LABOR;
      m.to = o->netId;
      m.fromId = b->id;
      m.time = ai_Clock;
      cm_SendLongMessage(&m);
    }
  }
}
/* 0x53f430, for every inn building (type 0x16) sends the table request "leav" to the four seats of its table (the
   object 0x12d) whose figure is gone, dead (lifeState 0) or a corpse (kind 0xf) ("stammtisch supervisor") */

void he_InnStaffLeave(void) {
  AIBLD *f;
  AIOBJ *r;
  AICHAR *o;
  int k;
  int *p;

  f = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
  while (f != 0) {
    r = gm_Query(AI_BLD_OBJECTS(f), 1, 0, ob_WIRTSHAUS_ARBEITSRAUM);
    if (r != 0 && (r = gm_Query(AI_OBJ_LINKS(r)->list, 1, 0, ob_STAMMTISCH)) != 0) {
      p = r->seats;
      for (k = 4; k != 0; k--) {
        if (*p != -1 &&
            ((o = gm_FindChar(*p)) == 0 || o->lifeState == 0 || o->kind == AICHAR_DEAD)) {
          G17TABLEMSG arg;

          arg.op = 'leav';
          arg.bldId = f->id;
          arg.charId = *p;
          cm_BeginGroup("stammtisch supervisor");
          cm_SendTableRequest(&arg);
          cm_EndGroup("stammtisch supervisor");
        }
        p++;
      }
    }
    f = gm_BuildNext();
  }
}
/* 0x53f500, for every inn building (type 0x16) whose job table (object 0x12c) was started more than one year ago sends
   the script message "cler" to clear its dark corner ("clear dunkle ecke") */

void he_ClearInnDarkCorner(void) {
  AIBLD *f;
  AIOBJ *r;

  f = gm_BuildQuery(1, 5, gt_WIRTSHAUS);
  while (f != 0) {
    r = gm_Query(AI_BLD_OBJECTS(f), 1, 0, ob_WIRTSHAUS_ARBEITSRAUM);
    if (r != 0 && (r = gm_Query(AI_OBJ_LINKS(r)->list, 1, 0, ob_DUNKLE_ECKE)) != 0 &&
        ai_Clock.year - r->corner.orderYear > 1) {
      int arg
          [5]; /* the 0x14-byte record cm_SendScriptMessage copies; arg[4] left unset */

      arg[0] = 'cler';
      arg[2] = f->id;
      arg[1] = -1;
      arg[3] = -1;
      cm_BeginGroup("clear dunkle ecke");
      cm_SendScriptMessage(arg);
      cm_EndGroup("clear dunkle ecke");
    }
    f = gm_BuildNext();
  }
}
/* 0x53f5b0, tops up the money of the characters of kind 5 and 4 (kind 2 when the year % 4 is its net id & 3) to the
   level 0x640 * (difficulty * 5 + 0x14), from the own player (no source); after 0x20 transfers it waits for the last
   one's send slot */
void he_TopUpCharMoney(void) {
  int i, level, have, n, slot = -1;

  if (ai_Clock.year % (ai_Clock.year / 10 + 1) == 0) {
    level = (ai_Difficulty * 5 + 0x14) * 0x640;
    n = 0;
    for (i = 0; i < 768; i++) {
      if (ai_Chars[i].kind == AICHAR_COMPUTER) {
        have = gm_CharCash(&ai_Chars[i]);
        if (have < level) {
          slot = cm_SendMoveGoods(ai_Chars[i].netId, -1, ai_TownSlot,
                                  level - have);
          n++;
        }
      } else if (ai_Chars[i].kind == AICHAR_FOUNDER ||
                 (ai_Chars[i].kind == AICHAR_MASTER &&
                  ai_Clock.year % 4 == (int)(ai_Chars[i].netId & 3))) {
        have = gm_CharCash(&ai_Chars[i]);
        if (have < level) {
          slot = cm_SendMoveGoods(ai_Chars[i].netId, -1, ai_TownSlot,
                                  level - have);
          n++;
        }
      }
      if (n >= 0x20 && slot != -1) {
        cm_AwaitSlot(slot, SV_FRAME_ROUND_WAIT); /* the port's: in place in the round's region, done at once */
        slot = -1;
        n = 0;
      }
    }
  }
}

/* the ai_Buildings walk of he_SpawnFounders: i is the first building of the kind k that is the player's or nobody's
   (owner 0xffff), 0x100 when there is none (the original reuses the option loop's i for it) */
#define HE_FIND_OWN(k)                                                         \
  for (i = 0, b = ai_Buildings; i < 0x100; i++, b++) {                              \
    if (b->type != 0) {                                                        \
      bt = &ai_BldProtos[b->type];                                                \
      if (bt->kind == (k) &&                                                   \
          (b->owner == 0xffff || b->owner == ai_TownChar->id))               \
        break;                                                                 \
    }                                                                          \
  }

/* that building b (of the type bt)'s offer: twice its equipment value, the title of the group at its type's level */
#define HE_OFFER_FOUND(group)                                                  \
  do {                                                                         \
    amt = gm_EquipmentValue(b, 100) * 2;                                       \
    title = gm_TitleNumber(group, bt->level * 2 - 1);                         \
  } while (0)

/* the offer without a building: twice the value of the building kind bk, the title (group, rank) */
#define HE_OFFER_KIND(bk, group, rank)                                         \
  do {                                                                         \
    amt = gm_BuildingKindValue(bk) * 2;                                        \
    title = gm_TitleNumber(group, rank);                                       \
  } while (0)

/* creates the founder (a kind 4 character with the title), waits for its send slot and, when it was created, gives it
   amt from the own player and sets its field 0xd to 2 (and what `extra` adds). A plain block (used without a `;`):
   as a do { } while (0) statement its end is one more block in front of the option loops' step, and VC6 splits the
   live ranges there another way */
#define HE_SEND_FOUNDER(rnd, extra)                                            \
  {                                                                            \
    slot = cm_SendCreateCharacter(AICHAR_FOUNDER, -1, -1, util_Random(4) + 0xf, -1, title,  \
                                  0, rnd);                                     \
    cm_AwaitSlot(slot, SV_FRAME_ROUND_WAIT);                                            \
    if (cm_GetSlotState(slot) == CM_SLOT_DONE) {                                          \
      int two;                                                                 \
      two = 2;                                                                 \
      c = (AICHAR *)cm_GetSlotValue(slot);                                     \
      cm_SendMoveGoods(c->netId, -1, ai_TownSlot, amt);                       \
      cm_BeginFieldBlock(c, c->netId);                                         \
      cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, titleLevel), &two);              \
      extra;                                                                   \
      cm_SendFieldDeltas();                                                    \
    }                                                                          \
  }

const float he_FounderOdds[5] = {
    4.0f, 3.0f, 2.5f, 1.5f,
    1.0f}; /* 0x5eebc4, the odds of a founder by the difficulty: x / (x + odds) (he_SpawnFounders, its only reader; first in he.c's .rdata literals) */

/* he's .data block (0x625708..0x626680, then its strings): the event search filter and bar state, the ambush
   spots ai.c reads, the event names cm.c reads (the block's object owns them) */
unsigned char he_FindKind = 0xff;   /* 0x625708, he.h */
int he_FindId = -1;                 /* 0x62570c, he.h */
unsigned short he_FindChr = 0xffff; /* 0x625710, he.h */
int he_FindFrom = -1;               /* 0x625714, he.h */
int he_LastSlot = -1;               /* 0x625718, he.h */
int he_BarShown = -1;               /* 0x62571c, he.h */
char ai_AmbushSpots[8][32] = {
    "sp_AUFLAUERLEGEN_NORDEN",
    "sp_AUFLAUERLEGEN_OSTEN",
    "sp_AUFLAUERLEGEN_SUEDEN",
    "sp_AUFLAUERLEGEN_WESTEN",
    "sp_AUFLAUERLEGEN_STADT_1",
    "sp_AUFLAUERLEGEN_STADT_2",
    "sp_AUFLAUERLEGEN_STADT_3",
    "sp_AUFLAUERLEGEN_STADT_4"}; /* 0x625720, "sp_AUFLAUERLEGEN_NORDEN" ... */
char cm_EventNames[115][0x20] = {
    "HE_NULL",
    "HE_HISTORIE",
    "HE_UPGRADE_DUMMY",
    "HE_ABBAU",
    "HE_PRODUKTION",
    "HE_PRODUKTION_FERTIG_MSG",
    "HE_ARBEITER_EINSTELLEN",
    "HE_MEISTER_EINSTELLEN",
    "HE_VORKOMMEN_SUCHEN",
    "HE_NEUE_VORKOMMEN_SUCHEN",
    "HE_NEUE_VORKOMMEN_SUCHEN_MSG",
    "HE_AI_WATCH_TRANSPORT",
    "HE_OBJEKT_BAUEN",
    "HE_GEBAEUDE_BAUEN",
    "HE_MAUER_BAUEN",
    "HE_TRANSPORT",
    "HE_REPARATUR",
    "HE_MESSAGEBOX",
    "HE_LAGERSLOTS_BAUEN",
    "HE_LAGER_ERWEITERN",
    "HE_KRAEUTER_SAMMELN",
    "HE_GETIER_FANGEN",
    "HE_SPIELER_TRAINIEREN",
    "HE_GEHEIM_TREFFEN",
    "HE_SPIONAGE",
    "HE_SABOTAGE",
    "HE_PRUEGEL",
    "HE_GEB_VERKAUFEN",
    "HE_GEB_RENOVIEREN",
    "HE_GEB_VERMIETEN_DUMMY",
    "HE_GEB_UPGRADEN",
    "HE_GEB_RAUM_UPGRADEN",
    "HE_GEB_ABREISSEN",
    "HE_GEB_KAUFANGEBOT",
    "HE_SITZUNG",
    "HE_KREDIT",
    "HE_MEISTER_PRUEFUNG",
    "HE_MEISTER_PRUEFUNG_MSG",
    "HE_MEISTER_BESTANDEN",
    "HE_GELDBOTE",
    "HE_ERNTEN",
    "HE_STAMMTISCH_MSG",
    "HE_STAMMTISCH",
    "HE_GOTTESDIENST",
    "HE_PROZESS",
    "HE_DROHEN_MSG",
    "HE_DROHEN",
    "HE_ANSCHWAERZEN_MSG",
    "HE_BUCH_SCHREIBEN",
    "HE_ENTLASSEN",
    "HE_BEFOERDERN",
    "HE_PERSONAL_KUENDIGEN",
    "HE_PERSONAL_STEHLEN",
    "HE_PAMPHLET",
    "HE_FEST_MSG",
    "HE_FEST",
    "HE_GELAGE",
    "HE_KERKER_MEISTER_BESTECHEN",
    "HE_SIM_PERSONAL",
    "HE_MARKT_SUPERVISOR",
    "HE_ENTFUEHREN",
    "HE_SPIELER_ENTFUEHRT",
    "HE_LOESEGELD",
    "HE_EINBRUCH",
    "HE_GEB_SPIONAGE",
    "HE_WERBUNG",
    "HE_RANDOM_EVENT",
    "HE_STREIFE",
    "HE_RAZZIA",
    "HE_ERPRESSUNG",
    "HE_BELEIDIGUNG_MSG",
    "HE_BELEIDIGUNG",
    "HE_UEBERFALL",
    "HE_ANGRIFF",
    "HE_RANDOM_GESELLE",
    "HE_FURCHT_EINFLOESSEN",
    "HE_MISSION_SUPERVISOR",
    "HE_MISSION_DONE_MSG",
    "HE_EVT_GROSS_BRAND",
    "HE_EVT_BRAND",
    "HE_EVT_WIRBELSTURM",
    "HE_EVT_RAUBRITTER",
    "HE_EVT_KOMMENTARE",
    "HE_EVT_STADTFEST",
    "HE_EVT_SPENDE",
    "HE_EVT_BETEILIGUNG_MSG",
    "HE_EVT_BETEILIGUNG",
    "HE_EVT_SOELDNER_PLUENDERN",
    "HE_EVT_SOELDNER_MARODIEREN",
    "HE_EVT_PEST",
    "HE_ESKORTE_VERHINDERN",
    "HE_GELDSTRAFE",
    "HE_PRANGER",
    "HE_NACHWUCHS",
    "HE_BERUFSAUSBILDUNG",
    "HE_UNI",
    "HE_TALENT_SPIELER",
    "HE_TASCHENDIEB",
    "HE_SCHUTZGELD",
    "HE_SCHUTZGELD_MSG",
    "HE_BETRIEBS_PRUEFUNG",
    "HE_UMLAND_PATROL",
    "HE_SIM_UNFALL",
    "HE_PACHT",
    "HE_SIM_WIRTSHAUS",
    "HE_TITEL_VERGABE",
    "HE_AMT_VERGABE",
    "HE_BARDE",
    "HE_HEILEN",
    "HE_SIM_EINWANDERUNG",
    "HE_INIT_BETRIEB",
    "HE_GELIEBTE",
    "HE_SIM_KRANKHEITEN",
    "HE_DIE_PLAYER",
    "HE_KILL_PLAYER"}; /* 0x625820, names ("HE_NULL", ..) */

/* 0x53f6b0, the founders of the round (main_BeginPlayerRound): tops up the money of the characters (he_TopUpCharMoney),
   counts the buildings per kind (all, and the player's or nobody's; of kind 7 the others' by their owner's b00c) and
   by the year % 5 looks at a group of building kinds (1: 4 / 0x13 / 0x10, 2: 0x12 / 0x15 / 0x14 / 0xe, 3: 8 / 0x16,
   0: 9 / 7 / 5, 4: 0x20 / 0x1f / 0x1d); the kinds the town has few of (fewer than 3, or the player's share at least
   a half) are eligible, the missing ones always, else one at random when util_RandomF() <= x / (x + odds[level]),
   x = year / 4 + 1; for each chosen kind it creates a founder character paid twice the value of the player's first
   building of the kind (or of the building kind) (reasoned: the character of kind 4 that he_TopUpCharMoney keeps in
   money, its title from the kind's group).
   The port's: every machine runs it in the round's region at the day's barrier (main.c main_DayTurn), each
   founder created in place and read from the region's slot. The player whose buildings count with nobody's is the
   town's character "STADT" (ai_TownChar), the same on every machine */
void he_SpawnFounders(void) {
  int cnt[0x21]; /* the buildings per kind */
  int own[0x21]; /* the player's or nobody's per kind */
  int lvl, x, i, t;
  int n7a = 0,
      n7b; /* the others' buildings of kind 7: owner's b00c 0 / not 0 */
  float gate;
  int amt, title, slot;
  AIBLD *b;
  const AIBLDPROTO *bt;
  AICHAR *c;

  n7b = 0;
  lvl = max(min(4, ai_Difficulty), 0);
  x = ai_Clock.year / 4 + 1;
  gate = (float)x / ((float)x + he_FounderOdds[lvl]);
  he_TopUpCharMoney();
  memset(cnt, 0, sizeof(cnt));
  memset(own, 0, sizeof(own));
  for (i = 0, b = ai_Buildings; i < 0x100; i++, b++) {
    if (b->type != 0) {
      bt = &ai_BldProtos[b->type];
      if (bt->kind < 0x21) {
        cnt[bt->kind]++;
        if (b->owner == 0xffff || b->owner == ai_TownChar->id)
          own[bt->kind]++;
        else if (bt->kind == gt_KIRCHE) {
          if (ai_Chars[b->owner].faith == 0)
            n7a++;
          else
            n7b++;
        }
      }
    }
  }
  t = ai_Clock.year % 5;
  if (t == 1) {
    int d4, d13, d10, mask, zero, pick;
    int r, n;
    /* the others' buildings of the kinds 4 / 0x13 / 0x10 */
    d4 = cnt[4] - own[4];
    d10 = cnt[0x10] - own[0x10];
    d13 = cnt[0x13] - own[0x13];
    mask = 0;
    pick = 0;
    zero = 0;
    if (d4 < 3)
      mask |= 1;
    if (d4 == 0)
      zero |= 1;
    if (d13 < 3)
      mask |= 2;
    if (d13 == 0)
      zero |= 2;
    if (d10 < 3)
      mask |= 4;
    if (d10 == 0)
      zero |= 4;
    if (zero != 0) {
      r = util_Random(3);
      for (n = 3; n != 0; n--, r = (r + 1) % 3) {
        if (mask & (1 << r)) {
          pick = mask = 1 << r;
          break;
        }
      }
    } else {
      if (util_RandomF() > gate)
        return;
      if (d4 + d10 > d13 * 2 && (mask & 2))
        pick = 2;
      else if (d4 + d10 < d13 * 2) {
        if (d4 < d10) {
          if (mask & 1)
            pick = 1;
        } else if (mask & 4)
          pick = 4;
      } else
        pick = 1 << util_Random(3);
    }
    if (!(mask & pick))
      return;
    if (pick == 1) {
      if (cnt[4] < 3) {
        amt = gm_BuildingKindValue(0xb) * 2;
        title = 6;
      } else {
        HE_FIND_OWN(4);
        if (i >= 0x100)
          return;
        HE_OFFER_FOUND(0xb);
      }
    } else if (pick == 2) {
      if (cnt[0x13] < 3) {
        amt = gm_BuildingKindValue(0x2c) * 2;
        title = 0x39;
      } else {
        HE_FIND_OWN(0x13);
        if (i >= 0x100)
          return;
        HE_OFFER_FOUND(10);
      }
    } else {
      title = 0x2d;
      amt = gm_BuildingKindValue(0x27) * 2;
    }
    HE_SEND_FOUNDER(0, (void)0)
  } else if (t == 2) {
    float r0, r1, r2, r3;
    int elig, zero, bit;
    int r, n;
    /* the kinds 0x12 / 0x15 / 0x14 / 0xe */
    r0 = cnt[0x12] > 0 ? (float)own[0x12] / cnt[0x12] : 0.0f;
    r1 = cnt[0x15] > 0 ? (float)own[0x15] / cnt[0x15] : 0.0f;
    r2 = cnt[0x14] > 0 ? (float)own[0x14] / cnt[0x14] : 0.0f;
    r3 = cnt[0xe] > 0 ? (float)own[0xe] / cnt[0xe] : 0.0f;
    elig = 0;
    zero = 0;
    if (cnt[0x12] < 3 || r0 >= 0.5f) {
      elig |= 1;
      if (cnt[0x12] == 0)
        zero |= 1;
    }
    if (cnt[0x15] < 3 || r1 >= 0.5f) {
      elig |= 2;
      if (cnt[0x15] == 0)
        zero |= 2;
    }
    if (cnt[0x14] < 3 || r2 >= 0.5f) {
      elig |= 4;
      if (cnt[0x14] == 0)
        zero |= 4;
    }
    if (cnt[0xe] < 3 || r3 >= 0.5f) {
      elig |= 8;
      if (cnt[0xe] == 0)
        zero |= 8;
    }
    if (zero != 0)
      elig = zero;
    else {
      if (util_RandomF() > gate)
        return;
      r = util_Random(4);
      for (n = 4; n != 0; n--, r = (r + 1) % 4) {
        if (elig & (1 << r)) {
          elig = 1 << r;
          break;
        }
      }
    }
    for (i = 0; i < 4; i++) {
      if (elig == 0)
        return;
      bit = elig & (1 << i);
      if (bit == 1) {
        if (cnt[0x12] < 3)
          HE_OFFER_KIND(0x29, 1, 1);
        else {
          HE_FIND_OWN(0x12);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(1);
        }
      } else if (bit == 2) {
        if (cnt[0x15] < 3)
          HE_OFFER_KIND(0x32, 3, 1);
        else {
          HE_FIND_OWN(0x15);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(3);
        }
      } else if (bit == 4) {
        if (cnt[0x14] < 3)
          HE_OFFER_KIND(0x2f, 2, 1);
        else {
          HE_FIND_OWN(0x14);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(2);
        }
      } else if (bit == 8) {
        if (cnt[0xe] < 3)
          HE_OFFER_KIND(0x21, 5, 1);
        else {
          HE_FIND_OWN(0xe);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(5);
        }
      } else
        continue;
      HE_SEND_FOUNDER(util_Random(2), (void)0)
    }
  } else if (t == 3) {
    float r0, r1;
    int elig, zero, bit;
    int r, n;
    /* the kinds 8 / 0x16 */
    r0 = cnt[8] > 0 ? (float)own[8] / cnt[8] : 0.0f;
    r1 = cnt[0x16] > 0 ? (float)own[0x16] / cnt[0x16] : 0.0f;
    elig = 0;
    zero = 0;
    if (cnt[8] < 3 || r0 >= 0.5f) {
      elig |= 1;
      if (cnt[8] == 0)
        zero |= 1;
    }
    if (cnt[0x16] < 3 || r1 >= 0.5f) {
      elig |= 2;
      if (cnt[0x16] == 0)
        zero |= 2;
    }
    if (zero != 0)
      elig = zero;
    else {
      if (util_RandomF() > gate)
        return;
      r = util_Random(2);
      for (n = 2; n != 0; n--, r = (r + 1) % 2) {
        if (elig & (1 << r)) {
          elig = 1 << r;
          break;
        }
      }
    }
    for (i = 0; i < 2; i++) {
      if (elig == 0)
        return;
      bit = elig & (1 << i);
      if (bit == 1) {
        if (cnt[8] < 3)
          HE_OFFER_KIND(0x17, 6, 1);
        else {
          HE_FIND_OWN(8);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(6);
        }
      } else if (bit == 2) {
        if (cnt[0x16] < 3)
          HE_OFFER_KIND(0x35, 4, 1);
        else {
          HE_FIND_OWN(0x16);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(4);
        }
      } else
        continue;
      HE_SEND_FOUNDER(util_Random(2), (void)0)
    }
  } else if (t == 0) {
    float r0, r2;
    int elig, zero, bit;
    int r, n;
    int fl;
    /* the kinds 9 / 7 / 5; kind 7 also when the others' kind 7 buildings are all of one b00c class */
    r0 = cnt[9] > 0 ? (float)own[9] / cnt[9] : 0.0f;
    r2 = cnt[5] > 0 ? (float)own[5] / cnt[5] : 0.0f;
    elig = 0;
    zero = 0;
    fl = util_Random(2);
    if (cnt[9] < 2 || r0 >= 0.5f) {
      elig |= 1;
      if (cnt[9] == 0)
        zero |= 1;
    }
    if (cnt[7] < 2 || (cnt[7] < 3 && (n7a == 0 || n7b == 0))) {
      elig |= 2;
      if (cnt[7] == 0)
        zero |= 2;
    }
    if (cnt[5] < 2 || r2 >= 0.5f) {
      elig |= 4;
      if (cnt[5] == 0)
        zero |= 4;
    }
    if (zero != 0)
      elig = zero;
    else {
      if (util_RandomF() > gate)
        return;
      r = util_Random(3);
      for (n = 3; n != 0; n--, r = (r + 1) % 3) {
        if (elig & (1 << r))
          break;
      }
    }
    for (i = 0; i < 3; i++) {
      if (elig == 0)
        return;
      bit = elig & (1 << i);
      if (bit == 1) {
        if (cnt[9] < 2)
          HE_OFFER_KIND(0x1a, 8, 1);
        else {
          HE_FIND_OWN(9);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(8);
        }
      } else if (bit == 2) {
        /* the field 0xc: the b00c class of the fewer others' kind 7 buildings (random when even) */
        if (n7a < n7b)
          fl = 0;
        else if (n7a > n7b)
          fl = 1;
        for (i = 0, b = ai_Buildings; i < 0x100; i++, b++) {
          if (b->type != 0) {
            bt = &ai_BldProtos[b->type];
            if (bt->kind == gt_KIRCHE &&
                (b->owner == 0xffff || b->owner == ai_TownChar->id)) {
              HE_OFFER_FOUND(7);
              break;
            }
          }
        }
        if (i >= 0x100) {
          if (cnt[7] < 2)
            HE_OFFER_KIND(0x14, 7, 1);
          else
            HE_OFFER_KIND(0x15, 7, 3);
        }
      } else if (bit == 4) {
        if (cnt[5] < 1)
          HE_OFFER_KIND(0xe, 9, 1);
        else {
          HE_FIND_OWN(5);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(9);
        }
      } else
        continue;
      HE_SEND_FOUNDER(util_Random(2), cm_AddFieldDelta(1, 1, AI_FIELD(AICHAR, faith), &fl))
    }
  } else if (t == 4) {
    float r0, r1, r2;
    int elig, zero, bit;
    int r, n;
    int rnd;
    /* the kinds 0x20 / 0x1f / 0x1d */
    r0 = cnt[0x20] > 0 ? (float)own[0x20] / cnt[0x20] : 0.0f;
    r1 = cnt[0x1f] > 0 ? (float)own[0x1f] / cnt[0x1f] : 0.0f;
    r2 = cnt[0x1d] > 0 ? (float)own[0x1d] / cnt[0x1d] : 0.0f;
    elig = 0;
    zero = 0;
    if (cnt[0x20] < 3 || r0 >= 0.5f) {
      elig |= 1;
      if (cnt[0x20] == 0)
        zero |= 1;
    }
    if (cnt[0x1f] < 3 || r1 >= 0.5f) {
      elig |= 2;
      if (cnt[0x1f] == 0)
        zero |= 2;
    }
    if (cnt[0x1d] < 3 || r2 >= 0.5f) {
      elig |= 4;
      if (cnt[0x1d] == 0)
        zero |= 4;
    }
    if (zero != 0)
      elig = zero;
    else {
      if (util_RandomF() > gate)
        return;
      r = util_Random(3);
      for (n = 3; n != 0; n--, r = (r + 1) % 3) {
        if (elig & (1 << r)) {
          elig = 1 << r;
          break;
        }
      }
    }
    for (i = 0; i < 3; i++) {
      if (elig == 0)
        return;
      rnd = 0;
      bit = elig & (1 << i);
      if (bit == 1) {
        rnd = util_Random(2);
        if (cnt[0x20] < 3)
          HE_OFFER_KIND(0x51, 0xf, 1);
        else {
          HE_FIND_OWN(0x20);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(0xf);
        }
      } else if (bit == 2) {
        if (cnt[0x1f] < 3)
          HE_OFFER_KIND(0x4e, 0xe, 1);
        else {
          HE_FIND_OWN(0x1f);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(0xe);
        }
      } else if (bit == 4) {
        if (cnt[0x1d] < 3)
          HE_OFFER_KIND(0x48, 0xd, 1);
        else {
          HE_FIND_OWN(0x1d);
          if (i >= 0x100)
            return;
          HE_OFFER_FOUND(0xd);
        }
      } else
        continue;
      HE_SEND_FOUNDER(rnd, (void)0)
    }
  }
}

/* 0x540c90, from the year 8 on, in 1 of 4 calls, when no event 0x67 runs: posts the auction message 0x67 about one of
   the player's buildings of the kinds 0x20 / 0x1e / 0x1f (the first of each kind, gm_BuildQuery; one of them at
   random): arg[0] its id, arg[1] its daySum plus ((5 - the AI decision 7's cur) * 0.1 + 0.7) * 0.5 * (earnings +
   daySum), or, when that is not positive, 1 .. 2 times its equipment value.
   The port's: the player is the first index's still playing (ai_FirstHomePlayer), where the original's was the day
   master's; the record is the town's, of no character, and its message is cleared (the original's words and ids
   were its stack's) */
void he_PostEvent67(void) {
  AIMSG m;
  AIDEC dec;
  AIBLD *cand[3];
  AIBLD *a, *b, *c, *f;
  AICHAR *p = ai_FirstHomePlayer();
  int n, amt, pick;

  if (p != 0 && ai_Clock.year >= 8 && util_Random(4) == 0 &&
      he_FindEvent(1, 0, HE_PACHT) == 0) {
    a = gm_BuildQuery(1, 0, gb_MINE);
    b = gm_BuildQuery(1, 0, gb_WALDSTUECK);
    c = gm_BuildQuery(1, 0, gb_STEINBRUCH);
    n = 0;
    if (a != 0 && a->owner == p->id)
      cand[n++] = a;
    if (b != 0 && b->owner == p->id)
      cand[n++] = b;
    if (c != 0 && c->owner == p->id)
      cand[n++] = c;
    if (n != 0) {
      pick = util_Random(n);
      gv_GetTableRecord(7, &dec);
      f = cand[pick];
      amt = (int)((f->earnings + f->daySum) *
                  (((5 - dec.cur) * 0.1f + 0.7f) * 0.5f));
      memset(&m, 0, sizeof(m));
      m.type = HE_PACHT;
      m.time = ai_Clock;
      m.to = -1;
      m.fromId = f->id;
      m.arg[0] = f->id;
      m.arg[1] = f->daySum + amt;
      if (m.arg[1] <= 0) {
        amt = gm_EquipmentValue(f, 100);
        m.arg[1] = (int)((util_RandomF() + 1.0f) * amt);
      }
      cm_SendLongMessage(&m);
    }
  }
}
/* 0x540e40, the inn report of the round: for every inn (kind 5 / 0x16) with an owner and not AIBLD_FL_UNBUILT, when
   the owner is a character of kind 6 / 7 and the inn had guests, sends the owner the report 0x18a1 (fewer than half of
   the guests bought, with the jump "_NACHRICHTEN_HS_82") or 0x18a2 (the guests, the takings); then moves the takings to
   lastTakings and clears the round's counters (field deltas) */
void he_InnReport(void) {
  AIBLD *b;
  unsigned short owner;
  int none, noneW, guests, served;
  char buf1[512], buf2[512];

  for (b = gm_BuildQuery(1, 5, gt_WIRTSHAUS); b != 0; b = gm_BuildNext()) {
    owner = b->owner;
    if (owner != 0xffff && (b->marks & AIBLD_FL_UNBUILT) == 0) {
      none = 0;
      noneW = 0;
      if (AICHAR_IS_HUMAN(ai_Chars[owner].kind) &&
          b->guests > 0) {
        served = b->served;
        guests = b->guests;
        if ((double)served / guests < 0.5) {
          txt_Format(buf1, TXT_MN_VERZEHR_EVENT, b, guests, b->takings);
          he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, buf1, 0, 0x5fc, b->id, -1, 0, "_NACHRICHTEN_HS_82");
        } else {
          txt_Format(buf2, TXT_MN_VERZEHR_ERGEBNIS, b, guests, b->takings);
          he_NoticeQuickjump(ai_Chars[b->owner].netId, -1, buf2, 0, 0x5fc, b->id, -1, 0, "");
        }
      }
      cm_BeginFieldBlock(b, b->id);
      cm_AddFieldDelta(4, 1, (char *)&b->lastTakings - cm_FieldObject,
                       &b->takings);
      cm_AddFieldDelta(4, 1, (char *)&b->takings - cm_FieldObject, &none);
      cm_AddFieldDelta(2, 1, (char *)&b->served - cm_FieldObject, &noneW);
      cm_AddFieldDelta(2, 1, (char *)&b->guests - cm_FieldObject, &noneW);
      cm_SendFieldDeltas();
    }
  }
}
/* 0x540fe0, the daily event checks: the town's daily affairs (docs/events.md) and the inns' day. The port's: in place
   on every machine in the day's turn (main.c main_DayTurn), where the original's day master ran them */

void he_DailyEventChecks(void) {
  he_PostChurchServices();
  he_PostPlayerEvents86a2();
  he_PostEvent67();
  he_ClearInnDarkCorner();
  he_InnStaffLeave();
  he_InnReport();
  he_PostWorkshopEvents98();
}
/* 0x541010, posts the message 0x3a (from -1, flag 1) to the player's character. The port's (as he_PostEvent3b,
   he_PostEvent73, he_PostEventA6): the town's record, made in place on every machine (he_MakeTownDay) */

void he_PostEvent3a(void) { he_MakeTownEvent(HE_SIM_PERSONAL); }
/* 0x541060, posts the message 0x3b (now, from -1, flag 1) to the player's character, after freeing a running event 0x3b */

void he_PostEvent3b(void) {
  HEEVENT *ev;

  ev = he_FindEvent(1, 0, HE_MARKT_SUPERVISOR);
  if (ev != 0)
    he_FreeEvent(ev);
  he_MakeTownEvent(HE_MARKT_SUPERVISOR);
}
/* 0x5410f0, posts the event 0x73 to the player character (its netId), from -1, flag 1, at the current ai_Clock;
   replaces a running event 0x73 first */

void he_PostEvent73(void) {
  HEEVENT *r;

  r = he_FindEvent(1, 0, HE_NACHTWAECHTER);
  if (r != 0)
    he_FreeEvent(r);
  he_MakeTownEvent(HE_NACHTWAECHTER);
}
/* 0x541170, posts the message 0xa6 (now, from -1, flag 1) to the player's character, after freeing a running event 0xa6 */

void he_PostEventA6(void) {
  HEEVENT *ev;

  ev = he_FindEvent(1, 0, HE_STADTWACHE_STREIFE);
  if (ev != 0)
    he_FreeEvent(ev);
  he_MakeTownEvent(HE_STADTWACHE_STREIFE);
}
void he_MoveToGroup(HEEVENT *e, AIBLD *o, AIOBJ *it, int c) {
  /* a shared errand's room move goes by its messages, applied in place in the events' region (he_errand.h) */
  if (he_IsSharedErrand(e->kind))
    sv_SendToGroup(o, it, c, e);
  else
    sv_MoveToGroup(o, it, c, e);
}
/* 0x541200, sets the end clock (HEEVENT.end) of the event record to ai_Clock and posts it again when its opts bit 2
   (post when due) is set. The port's: a shared kind's record, which every machine ends alike where this runs (a
   character's release, f3gmt.c gm_ReleaseCharacter), ends in place, as its post would have */

void he_EndEventNow(HEEVENT *r) {
  r->end = ai_Clock;
  if (he_KindShared(r->kind))
    r->stage = HE_STAGE_ENDED;
  else if (r->opts & HE_OPT_POST)
    cm_SendExSetHE(-1, r);
}
/* the port's: posts the event e with the stage key and its end at the clock now (cm_SendExSetHE) and returns the
   message's slot. For the interface's ends of an event every machine shares: the originals stamped the end into
   e first, so that this machine's minute step could run a round of e (or its owner's round with sends of its own)
   that the others did not run, until the message reached them; e now changes on every machine with the message */

int he_SendDueNow(int key, HEEVENT *e) {
  HEEVENT due = *e;

  due.end = ai_Clock;
  return cm_SendExSetHE(key, &due);
}
/* 0x541250, sets the character slot (HEEVENT.chr, +0x8) of the event record and its netId (+0xc), -1 for 0xffff */

void he_SetEventChar(HEEVENT *e, int pl) {

  e->charId = (unsigned short)pl;
  if (pl != 0xffff) {
    e->charNetId = ai_Chars[pl].netId;
    return;
  }
  e->charNetId = -1;
}

/* 0x541280, the idle behaviour of the event's characters (ids[], 8 of them) in the default scene: each one whose scene
   character has no queued action either walks to 1 .. 3 points near pos (rd_PointsNear, actions 0x2d tagged
   "he_CharacterBehavior"; 41 of 100) or plays one of three gestures twice, each 1 .. 3 times.
   The port's: its callers, the ambush and the patrol of the surroundings, are shared kinds, run in the events'
   region on every machine: the draws from the events' stream, the walks and gestures (cm_SendChrWalkTo,
   cm_SendChrAnim) applied in place, whatever scene the machine shows. The original queued them in place on any
   machine whose run reached here while it showed the town: the town's bodies walked there only */
void he_CharacterBehavior(HEEVENT *ev, D3VECTOR *pos) {
  int *id;
  int k, n;
  AICHAR *c;
  struct D3SM *h;
  int px, pz;
  float py;
  D3VECTOR4 *p;

  for (id = ev->ids, k = 8; k != 0; k--, id++) {
    if (*id != -1 && (c = gm_FindChar(*id)) != 0 && c->scene != 0 && c->scene->actions == 0) {
      if (util_Random(100) > 40) {
        char gest[3][0x20] = {"gestik/durch_haar_fahr", "gestik/kopf_kratzen", "gestik/mit_faust_droh"};

        cm_SendChrAnim(c->netId, gest[util_Random(3)], util_Random(3) + 1);
        cm_SendChrAnim(c->netId, gest[util_Random(3)], util_Random(3) + 1);
      } else {
        D3VECTOR4 pts[8];

        h = d3_DefaultScene->hmap;
        n = util_Random(3) + 1;
        n = rd_PointsNear(pos, n, pts);
        if (n > 0) {
          for (p = pts; n != 0; n--, p++) {
            if (d3_GetHeightAt(h, &p->v, &px, &pz, &py))
              cm_SendChrWalkTo(c->netId, px, pz, D3_DEFAULT_SCENE);
          }
        }
      }
    }
  }
}
/* the port's: a worker an accident or illness takes from his job leaves it by the message 0x47 (cm_ExChangePlayerHe),
   which every machine applies, where one machine rolls it (a graveyard's, he_grave.c), as the job of a business whose
   masters run on every machine is alike everywhere (ai.c ai_BuildingRunsMasters); the original left it in place on
   its machine. The town's simulations and the plague run in the events' region on every machine, and there the leave
   is in place */
static void he_LeaveJob(AICHAR *c) {
  if (ai_InShared())
    sv_MoveToGroup(0, 0, c->id, 0);
  else
    cm_SendCharClear(c->netId, 0, 0);
}

/* the port's: the boss's news of an accident or illness at the building bldId. The town's simulations and the plague
   run in the events' region on every machine, so theirs is a notice (seam A); a graveyard's runs on one machine,
   which sends it */
static void he_WorkerNews(int pid, int bldId, char *text, int news, char *text2) {
  if (ai_InShared())
    he_NoticeQuickjump(pid, bldId, text, 0, news, bldId, -1, 0, text2);
  else
    he_MessageBoxQuickjump(pid, bldId, text, 0, news, bldId, -1, 0, text2);
}

/* the death message 0x71 of c: to the event ev's character, else the boss. The port's: the town's simulations have
   no character (he_MakeTownSims) */
static void he_SendDie(HEEVENT *ev, AICHAR *c, AICHAR *boss) {
  AIMSG m;

  memset(&m, 0, sizeof(m));
  m.type = HE_DIE_PLAYER;
  if (ev != 0 && ev->charId != AI_NO_CHAR)
    m.to = ai_Chars[ev->charId].netId;
  else
    m.to = boss->netId;
  m.fromId = -1;
  m.time = ai_Clock;
  m.flags = 2;
  m.arg[0] = c->netId;
  cm_SendLongMessage(&m);
}

/* 0x5414a0, the accident of the character c at its workplace bld (the accident simulation he_RunAccidentSim rolls it):
   for value <= 0 it dies (its script stopped, the death message 0x71 posted, from the event ev's character or
   else the boss), and a playing boss (kind 6 / 7) gets the news 0x1bb0, or 0x414a for a kind 0x14 character,
   unless quiet; for a value below half its base health with a place to carry it to (he_FindFigurePlace) it is
   carried there ("Unfall") and the boss gets the news 0x1baf; else the boss gets 0x1bae, or 0x4149 for kind 0x14.
   value: the float the simulation rolls (reasoned guess: what is left of the character after the accident) */

void he_CharAccident(HEEVENT *ev, AICHAR *c, AICHAR *boss, AIBLD *bld,
                     float value, int quiet) {
  char buf[0x800];
  int place, obj;
  float half;

  if (value <= 0.0f) {
    he_LeaveJob(c);
    if (c->scene != 0 && c->scene->scriptId != -1)
      evt_Stop(evt_FindById(c->scene->scriptId));
    he_SendDie(ev, c, boss);
    if (!AICHAR_IS_HUMAN(boss->kind))
      return;
    if (quiet != 0)
      return;
    if (c->kind == AICHAR_UNDEAD) {
      txt_Format(buf, TXT_NEV_GEHILFE_TOT, c->id, bld);
      he_WorkerNews(boss->netId, bld->id, buf, 0x60a, "_NACHRICHTEN_FRIEDHOF_05");
      return;
    }
    txt_Format(buf, TXT_NEV_ARBEITER_UNFALL_TOD, c->id, bld);
    he_WorkerNews(boss->netId, bld->id, buf, 0x60a, "_NACHRICHTEN_HS_62");
    return;
  }
  half = gm_CharacterBaseHealth(c) * 0.5f;
  if (value < half && he_FindFigurePlace(c, &place, &obj, 0) != 0 &&
      c->scene != 0) {
    he_LeaveJob(c);
    if (c->scene->scriptId != -1)
      evt_Stop(evt_FindById(c->scene->scriptId));
    cm_SendSetField(c->netId, AI_FIELD(AICHAR, flags1c8), 4, AI_CHF_SENT_HOME, 0);
    if (obj == -1)
      cm_SendChrGotoBuilding(c->netId, place, obj, 0, 1, "Unfall");
    else
      cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0, "Unfall");
    if (!AICHAR_IS_HUMAN(boss->kind))
      return;
    txt_Format(buf, TXT_NEV_ARBEITER_UNFALL_GEHT, c->id, bld);
    he_WorkerNews(boss->netId, bld->id, buf, 0x60a, "_NACHRICHTEN_HS_61");
    return;
  }
  if (!AICHAR_IS_HUMAN(boss->kind))
    return;
  if (c->kind == AICHAR_UNDEAD) {
    txt_Format(buf, TXT_NEV_GEHILFE_UNFALL, c->id, bld);
    he_WorkerNews(boss->netId, bld->id, buf, 0x60a, "_NACHRICHTEN_FRIEDHOF_04");
    return;
  }
  txt_Format(buf, TXT_NEV_ARBEITER_UNFALL, c->id, bld);
  he_WorkerNews(boss->netId, bld->id, buf, 0x60a, "_NACHRICHTEN_HS_61");
}
/* 0x5417d0, the illness of the character c at the workplace bld (the callers roll it: gm_CatchDisease's disease
   and value, the plague): for value <= 0 a playing boss (kind 6 / 7) gets the news 0x1632 and the death message
   0x71 is posted (to the event ev's character, else the boss); for a value below half its base health with a place
   to carry it to (he_FindFigurePlace) it is carried there ("Unfall") and the boss gets the news 0x1631, else
   0x1630; both name the disease (text 0x1626 + disease) */

void he_CharIllness(HEEVENT *ev, AICHAR *c, AICHAR *boss, AIBLD *bld, int disease,
                    float value) {
  char buf[0x800];
  int place, obj;
  float half;

  if (value <= 0.0f) {
    if (AICHAR_IS_HUMAN(boss->kind)) {
      txt_Format(buf, TXT_NEV_ARBEITER_KRANK_TOD, c->id, bld);
      he_WorkerNews(boss->netId, bld->id, buf, 0x5ed, 0);
    }
    he_SendDie(ev, c, boss);
    return;
  }
  half = gm_CharacterBaseHealth(c) * 0.5f;
  if (value < half && he_FindFigurePlace(c, &place, &obj, 0) != 0 &&
      c->scene != 0) {
    he_LeaveJob(c);
    if (c->scene->scriptId != -1)
      evt_Stop(evt_FindById(c->scene->scriptId));
    if (obj == -1)
      cm_SendChrGotoBuilding(c->netId, place, obj, 0, 1, "Unfall");
    else
      cm_SendChrGotoBuilding(c->netId, place, obj, 0, 0, "Unfall");
    if (!AICHAR_IS_HUMAN(boss->kind))
      return;
    txt_Format(buf, TXT_NEV_ARBEITER_KRANK_GEHT, c->id, bld, disease + TXT_GESUNDHEIT_KRANKHEITEN_KNOCHENBRUCH);
    he_WorkerNews(boss->netId, bld->id, buf, 0x5ed, 0);
    return;
  }
  if (!AICHAR_IS_HUMAN(boss->kind))
    return;
  txt_Format(buf, TXT_NEV_ARBEITER_KRANK, c->id, bld, disease + TXT_GESUNDHEIT_KRANKHEITEN_KNOCHENBRUCH);
  he_WorkerNews(boss->netId, bld->id, buf, 0x5ed, 0);
}
/* unit split: the declarations that moved to he_person (copies: drop what he does not use) */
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

/* unit split: the declarations that moved to he_c (copies: drop what he does not use) */
typedef struct
    HETRANSPORTERS { /* the transporter dummies he_RandomTransporter collects (0x84 bytes) */
  struct D3OBJECT *obj[0x20]; /* 0x00 */
  int n;                      /* 0x80, the count */
} HETRANSPORTERS;

/* unlinked: the empty alloc / run handler of the event types without one; LINK folds it (/OPT:ICF) into
   d3io_NoopCallback, 0x44ee40, where the original's registrations (he_SetEventHandlers) point */
void he_NoHandler(HEEVENT *ev) {
  (void)ev;
}
