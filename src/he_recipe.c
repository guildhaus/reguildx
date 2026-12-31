/* he_recipe.c -- Alchemist events: recipe research, training talents and the alchemist's day. */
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
#include "he_b.h"
#include "he_recipe.h"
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
#include "gv.h"
#include "ahm.h"
#include "am.h"
#include "amt.h"
#include "mission.h"
#include "rmsg.h"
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

/* unit split: the declarations of he_b before the moved functions */
struct D3OBJECT *
ai_FindNearestObject(float *ref, struct D3OBJECT **list); /* 0x58fe10 (lc.c) */
void he_AllocRecipeResearch(HEEVENT *ev);
void he_RunRecipeResearch(HEEVENT *ev);
void he_AllocResearchRecipe(HEEVENT *ev);
void he_RunResearchRecipe(HEEVENT *ev);
void he_AllocTrainShare(HEEVENT *ev);
void he_RunTrainShare(HEEVENT *ev);
void he_AllocAlchemistDay(HEEVENT *ev);
void he_RunAlchemistDay(HEEVENT *ev);

/* 0x56d220, registers the research event types 0x95 .. 0x98 (called by 0x53d4b0) and the texts of 0x95 / 0x96; 0 = ok, 1 = a registration failed */
int he_RegisterEventTypes95(void) {
  if (he_SetEventHandlers(HE_ALCHIMIST_NEUES_REZEPT, he_AllocRecipeResearch, he_RunRecipeResearch) ==
      0) {
    if (he_SetEventHandlers(HE_ALCHIMIST_REZEPT_VERBESSERN, he_AllocResearchRecipe,
                            he_RunResearchRecipe) == 0) {
      if (he_SetEventHandlers(HE_ALCHIMIST_TRAINIEREN, he_AllocTrainShare, he_RunTrainShare) ==
          0) {
        if (he_SetEventHandlers(HE_ALCHIMIST_LABOR, he_AllocAlchemistDay,
                                he_RunAlchemistDay) == 0) {
          sv_RegisterActivity(0x95, "erforschen", 1, 0x500, -1);
          sv_RegisterActivity(0x96, "erforschen", 1, 0x500, -1);
          return 0;
        }
      }
    }
  }
  return 1;
}

void snd_PlayFavourComment(void);

/* 0x56d2d0, the allocation handler of the research event 0x95 (he_RunRecipeResearch): the character (alchemist) and
   a random recipe it has no place for yet (ahm_RandomRecipe) set the recipe id and the research minutes (left /
   total), both clocks (worked and end) start at the game clock, the end is 5 minutes later, the stage is 0, and the
   character is registered in its building's group (gm_Query / sv_MoveToGroup); without a character or recipe the
   event frees itself */

void he_AllocRecipeResearch(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;
  AHMGRID *p;
  int v;

  c = gm_FindChar(r->recipeResearch.alchemist);
  if (c != 0) {
    p = ahm_RandomRecipe(c);
    if (p != 0) {
      r->recipeResearch.recipe = p->rcp.id;
      v = ahm_ResearchMinutes(c, p);
      r->recipeResearch.left = v;
      r->recipeResearch.total = v;
      r->recipeResearch.worked = ai_Clock;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      e->stage = 0;
      he_MoveToGroup(e, ai_BuildingOf(c->workplace),
                     gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0,
                              ob_ALCHIMISTENKAMMER), c->id);
      if (e->charId == ai_PlayerId)
        snd_PlayFavourComment();
      return;
    }
  }
  he_FreeEvent(e);
}

void ai_DomizilMessage(struct AICHAR *to, struct AICHAR *c, struct AIOBJ *obj,
                       int level);

/* 0x56d3d0, the run handler of the research event 0x95 (alloc he_AllocRecipeResearch): without its character or the
   character's alchemist record the event ends (stage -2); stages -2 / -1 free it; outside the day hours of the season
   (gm_DayStartHours .. gm_DayEndHours) it waits an hour, the work clock restarted; stage 1 finishes: the Domizil
   message about the recipe to the event's character, the recipe added (ahm_SendAddRecipe), the alchemist out of the
   laboratory group, the event freed; while the laboratory (room 0x24b of the character's building) is busy it waits
   15 minutes; stage 0 takes the minutes worked off the minutes left and goes on in 5 minutes, at none left stage 1.
   The port's for the three research events 0x95 .. 0x97: shared errands (he_errand.h), alloc and runs in the events'
   region on every machine: the recipe's draw from the events' stream, the room moves and the record's sends in
   place, the Domizil messages notices; the order's comment of the selected workers is the display of the machine
   whose player ordered it */
void he_RunRecipeResearch(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;
  AICHAR *to;
  AIOBJ *o;
  int season;

  season = gm_ClockSeason(&ai_Clock);
  c = gm_FindChar(r->recipeResearch.alchemist);
  if (c == 0 || ahm_HasRecord(c) == 0)
    e->stage = -2;
  if (e->stage == -2 || e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  if (!((float)ai_Clock.hour >= gm_DayEndHours[season] ||
        (float)ai_Clock.hour < gm_DayStartHours[season])) {
    if (e->stage == 1) {
      o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0, ob_ALCHIMISTENKAMMER);
      to = gm_FindChar(e->charNetId);
      if (to != 0)
        ai_DomizilMessage(to, c, o, r->recipeResearch.recipe);
      ahm_SendAddRecipe(c, r->recipeResearch.recipe);
      sv_MoveToGroup(0, 0, c->id, 0);
      he_FreeEvent(e);
      return;
    }
    if (he_RoomBusy(ai_BuildingOf(c->workplace), 0x24b) != 0) {
      r->recipeResearch.worked = ai_Clock;
      gm_AddTime(&e->end, 0, 0xf, 0);
      return;
    }
    if (e->stage == 0) {
      r->recipeResearch.left -= gm_MinutesBetween(&r->recipeResearch.worked, &ai_Clock);
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      r->recipeResearch.worked = ai_Clock;
      if (r->recipeResearch.left <= 0)
        e->stage = 1;
    }
    return;
  }
  r->recipeResearch.worked = ai_Clock;
  gm_AddTime(&e->end, 1, 0, 0);
}

/* 0x56d610, the alloc of the alchemist research event 0x96: the character (chr), the recipe (id) and the minutes the
   research takes (start) are looked up (gm_FindChar, ahm_FindRecipe, ahm_ResearchProgress into progress); when that
   progress is above ai_FloatZero the amount = the minutes it started with, both clocks (clock / end) = now, due 5,
   stage 0, and the character is registered in its building's group (gm_Query / sv_MoveToGroup); else the event
   frees itself */
void he_AllocResearchRecipe(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;
  AHMGRID *p;

  c = gm_FindChar(r->alchemistStudy.character);
  if (c != 0) {
    p = ahm_FindRecipe(r->alchemistStudy.id);
    if (p != 0) {
      r->alchemistStudy.progress = ahm_ResearchProgress(c, p, &r->alchemistStudy.start);
      if (!(r->alchemistStudy.progress <= 0.0f)) {
        r->alchemistStudy.amount = r->alchemistStudy.start;
        r->alchemistStudy.clock = ai_Clock;
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 5, 0);
        e->stage = 0;
        he_MoveToGroup(e, ai_BuildingOf(c->workplace),
                     gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0,
                              ob_ALCHIMISTENKAMMER), c->id);
        if (e->charId == ai_PlayerId)
        snd_PlayFavourComment();
        return;
      }
    }
  }
  he_FreeEvent(e);
}

void ai_DomizilMessageResearchKind(struct AICHAR *param_1,
                                   struct AICHAR *param_2,
                                   struct AIOBJ *param_3, int param_4);

/* 0x56d730, the run handler of the alchemist research event 0x96 (alloc he_AllocResearchRecipe): without its character,
   the character's alchemist record or its own entry of the recipe (ahm_OwnRecipeOf) the event ends (stage -2, freed);
   outside the day hours of the season it waits an hour, the clock restarted; while the laboratory (room 0x24b of the
   character's building) is busy it waits 15 minutes; stage 1 finishes: the Domizil message about the research to the
   event's character, the recipe's value raised by the progress (ahm_SendSetRecipeProgress), the alchemist out of the
   laboratory group, the event freed; stage 0 takes the minutes worked off the amount and goes on in 5 minutes, at
   none left stage 1 */
void he_RunResearchRecipe(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;
  AICHAR *to;
  AHMRECIPE *p;
  struct AIOBJ *o;
  int season;

  season = gm_ClockSeason(&ai_Clock);
  p = 0;
  c = gm_FindChar(r->alchemistStudy.character);
  if (c == 0 || ahm_HasRecord(c) == 0 ||
      (p = ahm_OwnRecipeOf(c, r->alchemistStudy.id)) == 0)
    e->stage = -2;
  if (e->stage != -2) {
    if (!((float)ai_Clock.hour >= gm_DayEndHours[season] ||
          (float)ai_Clock.hour < gm_DayStartHours[season])) {
      if (he_RoomBusy(ai_BuildingOf(c->workplace), 0x24b) != 0) {
        r->alchemistStudy.clock = ai_Clock;
        gm_AddTime(&e->end, 0, 0xf, 0);
        return;
      }
      if (e->stage == 1) {
        o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0, ob_ALCHIMISTENKAMMER);
        to = gm_FindChar(e->charNetId);
        if (to != 0)
          ai_DomizilMessageResearchKind(to, c, o, r->alchemistStudy.id);
        ahm_SendSetRecipeProgress(c, r->alchemistStudy.id,
                              r->alchemistStudy.progress + p->progress);
        sv_MoveToGroup(0, 0, c->id, 0);
        he_FreeEvent(e);
        return;
      }
      if (e->stage == 0) {
        r->alchemistStudy.amount -=
            gm_MinutesBetween(&r->alchemistStudy.clock, &ai_Clock);
        e->end = ai_Clock;
        gm_AddTime(&e->end, 0, 5, 0);
        r->alchemistStudy.clock = ai_Clock;
        if (r->alchemistStudy.amount <= 0)
          e->stage = 1;
      }
      return;
    }
    r->alchemistStudy.clock = ai_Clock;
    gm_AddTime(&e->end, 1, 0, 0);
    return;
  }
  he_FreeEvent(e);
}

void ai_DomizilMessageResearch(struct AICHAR *param_1, struct AICHAR *param_2,
                               struct AIOBJ *param_3, int param_4);

/* 0x56d990, the alloc of the alchemist training event 0x97: the character (chr) and the talent (id) are looked up
   (gm_FindChar, ahm_TalentProgress into progress, its minutes into start); when that progress is above ai_FloatZero
   the amount = the minutes it started with, both clocks (clock / end) = now, due 5, stage 0, and the character is
   registered in its building's group (gm_Query / sv_MoveToGroup); else the event frees itself */
void he_AllocTrainShare(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;

  c = gm_FindChar(r->alchemistStudy.character);
  if (c != 0) {
    r->alchemistStudy.progress =
        ahm_TalentProgress(c, r->alchemistStudy.id, &r->alchemistStudy.start);
    if (!(r->alchemistStudy.progress <= 0.0f)) {
      r->alchemistStudy.amount = r->alchemistStudy.start;
      r->alchemistStudy.clock = ai_Clock;
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      e->stage = 0;
      he_MoveToGroup(e, ai_BuildingOf(c->workplace),
                     gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0,
                              ob_ALCHIMISTENKAMMER), c->id);
      if (e->charId == ai_PlayerId)
        snd_PlayFavourComment();
      return;
    }
  }
  he_FreeEvent(e);
}
/* 0x56daa0, the run handler of the alchemist training event 0x97 (alloc he_AllocTrainShare): without its character,
   the character's alchemist record or a talent above ai_FloatZero (ahm_Talent) the event ends (stage -2); stages -2 /
   -1 free it; outside the day hours of the season it waits an hour, the clock restarted; stage 1 finishes: the Domizil
   message about the training to the event's character, the talent raised by the progress (ahm_SendSetTalent), the
   alchemist out of the laboratory group, the event freed; while the laboratory (room 0x24b of the character's
   building) is busy it waits 15 minutes; stage 0 takes the minutes worked off the amount and goes on in 5 minutes, at
   none left stage 1 */
void he_RunTrainShare(HEEVENT *e) {
  HEEVENT *r = e;
  AICHAR *c;
  AICHAR *to;
  struct AIOBJ *o;
  float share;
  int season;

  season = gm_ClockSeason(&ai_Clock);
  share = 0;
  c = gm_FindChar(r->alchemistStudy.character);
  if (c == 0 || ahm_HasRecord(c) == 0 ||
      (share = ahm_Talent(c, r->alchemistStudy.id)) <= 0.0f)
    e->stage = -2;
  if (e->stage == -2 || e->stage == -1) {
    he_FreeEvent(e);
    return;
  }
  if (!((float)ai_Clock.hour >= gm_DayEndHours[season] ||
        (float)ai_Clock.hour < gm_DayStartHours[season])) {
    if (e->stage == 1) {
      o = gm_Query((void *)AI_BLD_OBJECTS(ai_BuildingOf(c->workplace)), 2, 6, 0, ob_ALCHIMISTENKAMMER);
      to = gm_FindChar(e->charNetId);
      if (to != 0)
        ai_DomizilMessageResearch(to, c, o, r->alchemistStudy.id);
      ahm_SendSetTalent(c, r->alchemistStudy.id, share + r->alchemistStudy.progress);
      sv_MoveToGroup(0, 0, c->id, 0);
      he_FreeEvent(e);
      return;
    }
    if (he_RoomBusy(ai_BuildingOf(c->workplace), 0x24b) != 0) {
      r->alchemistStudy.clock = ai_Clock;
      gm_AddTime(&e->end, 0, 0xf, 0);
      return;
    }
    if (e->stage == 0) {
      r->alchemistStudy.amount -= gm_MinutesBetween(&r->alchemistStudy.clock, &ai_Clock);
      e->end = ai_Clock;
      gm_AddTime(&e->end, 0, 5, 0);
      r->alchemistStudy.clock = ai_Clock;
      if (r->alchemistStudy.amount <= 0)
        e->stage = 1;
    }
    return;
  }
  r->alchemistStudy.clock = ai_Clock;
  gm_AddTime(&e->end, 1, 0, 0);
}
/* 0x56dd20, the alloc of the research event 0x98 (not while paused, flags +0x78 & 4): the clock +0x52 = now, the hour
   set to a random 9 .. 16 (or 13 on the next day from 20 on), alchemistDay.bonus = 0, and the handler
   scheduled (0x4c4c60) into +0x84.
   The port's: a shared kind (docs/events.md, the town's daily affairs), its draw the events' stream's */

void he_AllocAlchemistDay(HEEVENT *e) {
  HEEVENT *d = e;
  int h;

  e->end = ai_Clock;
  if (e->end.hour > 0x13) {
    e->end.hour = 0xd;
    e->end.year += 1;
  } else if (e->end.hour < 9) {
    h = util_Random(8);
    e->end.hour = h + 9;
  }
  d->alchemistDay.bonus = 0;
  cm_SendExSetHE(0, e);
}
/* 0x56ddc0, true when the room `kind` of the building b (0x24b the alchemist's laboratory, 0x256 the cannon
   room, 0x266 the cabinet) is locked (a task runs in it): its object (0x4ffe90 (b->objList, 2, 6, 0, kind))
   has a nonzero locked; the calls outside those three kinds answer 0 */

int he_RoomBusy(AIBLD *b, unsigned short kind) {
  AIOBJ *o;

  if (kind == 0x24b || kind == 0x256 || kind == 0x266) {
    o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, kind);
    if (o != 0 && o->room.locked > 0)
      return 1;
  }
  return 0;
}

/* 0x56de10, the run handler of the alchemist's daily laboratory event 0x98 (alloc he_AllocAlchemistDay; the character
   HEEVENT.netId): stages -1 / -2 free it, a paused event (opts & 4) waits; without the character or its alchemist
   record the event is ended through cm_SendExSetHE (-1); it is due again next year at a random hour of the next
   season's day hours and a random quarter hour; a pending bonus adds 0.25 .. 0.5 to the alchemist's contentment; else a
   roll of 0.25 .. 0.5 above the contentment runs the laboratory scene he_LabIncident with the research state
   (ahm_ResearchState), otherwise the value changes by the state: 1 -0.1 .. -0.2, 2 -0.1 .. -0.25, 3 / 4 -0.1 .. -0.3,
   none +0.05 .. +0.2 (ahm_SendAddContentment); then the event goes on (cm_SendExSetHE 0).
   The port's: it runs in the events' region on every machine, its sends in place, the incident's news notices; the
   research events 0x95 .. 0x97 it reads are shared as well */
void he_RunAlchemistDay(HEEVENT *e) {
  HEEVENT *d = e;
  AICHAR *c;
  AHMREC *rec;
  float done;
  int id;
  float delta;
  int season, state;

  season = (gm_ClockSeason(&ai_Clock) + 1) % 4;
  c = gm_FindChar(e->charNetId);
  if (e->stage == -1 || e->stage == -2) {
    he_FreeEvent(e);
    return;
  }
  if (c == 0 || ahm_HasRecord(c) == 0 || e->stage == -2 || e->stage == -1) {
    cm_SendExSetHE(-1, e);
    return;
  }
  rec = ahm_Record(ai_BuildingOf(c->workplace));
  e->end = ai_Clock;
  e->end.year++;
  e->end.hour =
      util_Random((int)(gm_DayEndHours[season] - gm_DayStartHours[season])) +
      (int)gm_DayStartHours[season];
  e->end.min = util_Random(4) * 15;
  if (d->alchemistDay.bonus != 0) {
    ahm_SendAddContentment(c, (util_RandomF() + 1.0f) * 0.25f);
    d->alchemistDay.bonus = 0;
    cm_SendExSetHE(0, e);
    return;
  }
  state = ahm_ResearchState(ai_BuildingOf(c->workplace), &id, &done, 1);
  if ((util_RandomF() + 1.0f) * 0.25f > rec->contentment) {
    he_LabIncident(c, e, ai_BuildingOf(c->workplace), state);
    cm_SendExSetHE(0, e);
    return;
  }
  switch (state) {
  case 1:
    delta = -((util_RandomF() + 1.0f) * 0.1f);
    break;
  case 2:
    delta = -(util_RandomF() * 0.15f + 0.1f);
    break;
  case 3:
  case 4:
    delta = -(util_RandomF() * 0.2f + 0.1f);
    break;
  default:
    delta = util_RandomF() * 0.15f + 0.05f;
    break;
  }
  ahm_SendAddContentment(c, delta);
  cm_SendExSetHE(0, e);
}

void ai_DomizilMessageTask(struct AICHAR *to, struct AICHAR *c,
                           struct AIBLD *bld, struct AIOBJ *obj);
void ai_DomizilMessage04(struct AICHAR *to, struct AICHAR *c,
                         struct AIBLD *bld);
void ai_DomizilMessageAge(struct AICHAR *param_1, struct AICHAR *param_2,
                          struct AIBLD *param_3);
void ai_DomizilMessageRecipe(struct AICHAR *to, struct AICHAR *c,
                            struct AIBLD *bld, int placeId);

/* 0x56e070, the laboratory incident of the alchemist's daily event 0x98 (he_RunAlchemistDay, only for a building
   type of kind 0x1e): of four mishaps it picks the first possible one from a random start (1 .. 4, in turn):
   1 a running task object of the building (0x24b / 0x256 / 0x266 with its state 0) is advanced (state +1,
   +0x20 by 3 .. 6), 2 the building's condition drops by 4 .. 6 / 6 .. 8 / 8 .. 10 by the type's level 3 / 2 / other
   (only above condition 10), 3 the alchemist ages by 1 .. 3 years (he_SetLifeByAge; always possible), 4 a recipe of
   the alchemist record above 0.2 loses 0.05 .. 0.15 (not in research state 2); the owner gets the message of the
   mishap; the mishap (0 none) goes to HEEVENT.alchemistDay.bonus */
void he_LabIncident(AICHAR *c, HEEVENT *ev, AIBLD *b, int state) {
  HEEVENT *d = ev;
  const AIBLDPROTO *bt;
  AHMREC *rec;
  AIOBJ *task[3];
  int mishap = 0;
  int i, n, k, pick;
  char drop;
  float v;

  bt = &ai_BldProtos[b->type];
  if (bt->kind == gt_DOMIZIL) {
    int possible[5];

    for (i = 0; i < 5; i++)
      possible[i] = 0;
    possible[3] = 1;
    if (b->condition > 10)
      possible[2] = 1;
    rec = ahm_Record(b);
    if (state != 2) {
      for (i = 0; i < 6; i++) {
        if (rec->recipes[i].good != 0 && rec->recipes[i].progress > 0.2f) {
          possible[4] = 1;
          break;
        }
      }
    }
    task[0] = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_ALCHIMISTENKAMMER);
    if (task[0] != 0 && task[0]->lab.broken == 0)
      possible[1] = 1;
    task[1] = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_KANONENTURM);
    if (task[1] != 0 && task[1]->lab.broken == 0)
      possible[1] = 1;
    task[2] = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_GEHEIMKABINETT);
    if (task[2] != 0 && task[2]->lab.broken == 0)
      possible[1] = 1;
    pick = util_Random(4) + 1;
    for (n = 5; n != 0; n--) {
      if (pick != 0 && possible[pick] != 0) {
        mishap = pick;
        break;
      }
      pick = (pick + 1) % 5;
    }
    switch (mishap) {
    case 1:
      k = util_Random(3);
      for (n = 3; n != 0; n--) {
        if (task[k] != 0 && task[k]->lab.broken == 0) {
          int one = 1;

          (void)util_Random(4); /* the incident's repair time, which nothing reads: the shared stream keeps its draw */
          cm_BeginFieldBlock(task[k], task[k]->objId);
          cm_AddFieldDelta(4, 1, AI_FIELD(AIOBJ, lab.broken), &one);
          cm_SendFieldDeltas();
          ai_DomizilMessageTask(&ai_Chars[b->owner], c, b, task[k]);
          break;
        }
        k = (k + 1) % 3;
      }
      break;
    case 2:
      if (bt->level == 3)
        drop = -4 - util_Random(3);
      else if (bt->level == 2)
        drop = -6 - util_Random(3);
      else
        drop = -8 - util_Random(3);
      cm_BeginFieldBlock(b, b->id);
      cm_AddFieldValues(1, 1, AI_FIELD(AIBLD, condition), &drop);
      cm_SendFieldDeltas();
      ai_DomizilMessage04(&ai_Chars[b->owner], c, b);
      break;
    case 3:
      he_SetLifeByAge(c, util_Random(3) + 1);
      ai_DomizilMessageAge(&ai_Chars[b->owner], c, b);
      break;
    case 4:
      k = util_Random(6);
      for (n = 6; n != 0; n--) {
        if (rec->recipes[k].good != 0 && rec->recipes[k].progress > 0.2f) {
          v = rec->recipes[k].progress - (util_RandomF() * 0.1f + 0.05f);
          ahm_SendSetRecipeProgress(c, rec->recipes[k].good, v);
          ai_DomizilMessageRecipe(&ai_Chars[b->owner], c, b, rec->recipes[k].good);
          break;
        }
        k = (k + 1) % 6;
      }
      break;
    default:
      return;
    }
    d->alchemistDay.bonus = mishap;
  }
}
