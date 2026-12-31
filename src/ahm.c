/* ahm.c -- The alchemist building and its recipes. */
#include "sdl3_profile.h"
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ahm.h"
#include "ai_char.h"
#include "f3gm.h"
#include "net.h"
#include "vfs.h"
#include "he.h"
#include "ls.h"
#include "main.h"
#include "mem.h"
#include "tr.h"
#include "simrng.h"
#include "ai.h"


/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: the function masks its argument to 16 bits (0x42ec00: test si,si; and esi,0xffff) and the shuffler passes the count through mov cx,WORD PTR ds:0x6f0e28 (0x4eadd8), so this TU's callers were compiled against the 16-bit parameter and result; every calling unit declares it so) */
/* clang-format on */

/* 0x4eaa50, the character the alchemist object p (building kind 0x1e) belongs to: the character with the id of the record at +0x65; 0 when p is another kind or has no record */
AICHAR *ahm_OwnerChar(AIBLD *p) {
  AIBLD *o = p;

  if (ai_BldProtos[o->type].kind == gt_DOMIZIL && ahm_Record(o) != 0)
    return gm_FindChar(ahm_Record(o)->alchemist);
  return 0;
}
/* 0x4eaa90, the number of the recipes in use (the six AHMRECIPE at +0xc of the record) of the object of the character c (0x4eaad0), 0 when it has none */

int ahm_RecipeCount(AICHAR *c) {
  int n, i;
  AHMRECIPE *p;

  if (ahm_HasRecord(c) == 0)
    return 0;
  n = 0;
  p = ahm_Record(ai_BuildingOf(c->workplace))->recipes;
  for (i = 6; i != 0; i--) {
    if (p->good != 0)
      n++;
    p++;
  }
  return n;
}
/* 0x4eaad0, 1 when the character c (flag 4 of +0x1cc) has an object (+0x16c) of the building kind 0x1e with a record at +0x65 */

int ahm_HasRecord(AICHAR *c) {
  AICHAR *ch = c;

  if ((ch->standing & AI_STANDING_ALCHEMIST) != 0 && ai_BuildingOf(ch->workplace) != 0) {
    if (ai_BldProtos[ai_BuildingOf(ch->workplace)->type].kind == gt_DOMIZIL)
      return ahm_Record(ai_BuildingOf(ch->workplace)) != 0;
    return 0;
  }
  return 0;
}
/* 0x4eab20, the talent (byte / 252) number i (0 .. 3) of the record of the character c's object (+8 .. +0xb); -1.0 when it has none */

float ahm_Talent(AICHAR *c, int i) {
  if (ahm_HasRecord(c) != 0) {
    if (i == 0)
      return (float)ahm_Record(ai_BuildingOf((c)->workplace))->talents[0] * 0.003968254f;
    if (i == 1)
      return (float)ahm_Record(ai_BuildingOf((c)->workplace))->talents[1] * 0.003968254f;
    if (i == 2)
      return (float)ahm_Record(ai_BuildingOf((c)->workplace))->talents[2] * 0.003968254f;
    if (i == 3)
      return (float)ahm_Record(ai_BuildingOf((c)->workplace))->talents[3] * 0.003968254f;
  }
  return -1.0f;
}
/* 0x4eabd0, the recipe of c's record with the id (a forwarding function to 0x4eabe0) */

AHMRECIPE *ahm_OwnRecipeOf(AICHAR *c, int id) { return ahm_FindOwnRecipe(c, id); }
/* 0x4eabe0, the recipe of the record of the character c with the good id; 0 when there is none */

AHMRECIPE *ahm_FindOwnRecipe(AICHAR *c, int id) {
  int i;

  if (ahm_HasRecord(c) != 0) {
    for (i = 0; i < 6; i++) {
      if (ahm_Record(ai_BuildingOf(c->workplace))->recipes[i].good == id)
        return ahm_Record(ai_BuildingOf(c->workplace))->recipes + i;
    }
  }
  return 0;
}
/* 0x4eac20, 1 when the number of the recipes in use (ahm_RecipeCount) is below the limit (the talent 2 times the six recipes) */

int ahm_HasRoomForRecipe(AICHAR *c) {
  int n;

  if (ahm_HasRecord(c) == 0)
    return 0;
  n = ahm_RecipeCount(c);
  return (int)(ahm_Talent(c, 2) * 6.0f) > n;
}
/* 0x4eac60, offers the three candidates: the next prototypes of the walk's order with the running positions on the
   25 x 25 name grid; when the walk has taken every prototype it is shuffled and restarted (ahm_ShufflePlayers) */

void ahm_FillSteps(void) {
  AHMCANDIDATE *c;
  const AHMGRID *g;
  int k;

  if (ai_PlayerPrototypeCount != 0) {
    for (k = 0; k < AHM_CANDIDATES; k++) {
      c = &ahm_CandidateWalk.candidates[k];
      g = &ai_PlayerPrototypes[ahm_CandidateWalk.order[ahm_CandidateWalk.nextPrototype++ % ai_PlayerPrototypeCount]];
      c->offered = 1;
      c->creativity = g->plr.attr[0];
      c->craft = g->plr.attr[1];
      c->knowledge = g->plr.attr[2];
      c->reason = g->plr.attr[3];
      c->age = g->plr.attr[4];
      c->good = g->plr.id;
      c->familyName = ahm_CandidateWalk.familyName;
      c->firstName = ahm_CandidateWalk.firstName;
      ahm_CandidateWalk.familyName = (ahm_CandidateWalk.familyNameStep + ahm_CandidateWalk.familyName) % 0x19;
      ahm_CandidateWalk.firstName = (ahm_CandidateWalk.firstNameStep + ahm_CandidateWalk.firstName) % 0x19;
    }
    if (ahm_CandidateWalk.nextPrototype >= ai_PlayerPrototypeCount)
      ahm_ShufflePlayers();
  }
}
/* 0x4ead20, shuffles the walk's order and restarts the walk: random start positions on the grid, the steps taken from
   the table 0x60f1b0. The port's: its draws are the walk's generator's, where the original seeded each machine's
   rand() from its clock */

void ahm_ShufflePlayers(void) {
  unsigned int t;

  ahm_ShuffleTable();
  ahm_CandidateWalk.firstName = simrng_WalkRandom(0x19);
  ahm_CandidateWalk.firstNameStep = ahm_Tab[simrng_WalkRandom(8)];
  ahm_CandidateWalk.familyName = simrng_WalkRandom(0x19);
  t = simrng_WalkRandom(8);
  ahm_CandidateWalk.nextPrototype = 0;
  ahm_CandidateWalk.familyNameStep = ahm_Tab[t];
}
/* 0x4eadc0, shuffles the walk's order (2 * count random swaps of two entries); the original shuffled the prototype
   table itself, which no new game or load set back */

void ahm_ShuffleTable(void) {
  unsigned char t;
  int n, i, j;

  for (n = ai_PlayerPrototypeCount * 2; n > 0; n--) {
    i = simrng_WalkRandom(ai_PlayerPrototypeCount);
    j = simrng_WalkRandom(ai_PlayerPrototypeCount);
    if (i != j) {
      t = ahm_CandidateWalk.order[i];
      ahm_CandidateWalk.order[i] = ahm_CandidateWalk.order[j];
      ahm_CandidateWalk.order[j] = t;
    }
  }
}
/* the port's: the walk of a new game, alike on every machine and in every process: no candidates, the prototypes in
   their loaded order, the generator seeded from the game's (simrng_WalkBegin), then shuffled and started */
void ahm_StartWalk(void) {
  int i;

  memset(&ahm_CandidateWalk, 0, sizeof(ahm_CandidateWalk));
  for (i = 0; i < AHM_MAX_PROTOTYPES; i++)
    ahm_CandidateWalk.order[i] = (unsigned char)i;
  simrng_WalkBegin();
  ahm_ShufflePlayers();
}
/* 0x4eae60, the entry of the recipe prototype table (ai_RecipePrototypes, count ai_RecipePrototypeCount) with the id; 0 when there is none */

AHMGRID *ahm_FindRecipe(int id) {
  int i;

  for (i = 0; i < ai_RecipePrototypeCount; i++) {
    if (ai_RecipePrototypes[i].rcp.id == id)
      return &ai_RecipePrototypes[i];
  }
  return 0;
}
/* 0x4eaea0, a random entry of the recipe prototype table the character c has no place for yet (a random start and a step that is not a multiple of the count); 0 when
   c may not take more (ahm_HasRoomForRecipe) */

AHMGRID *ahm_RandomRecipe(AICHAR *c) {
  unsigned int step, pos, k, r;

  if (ahm_HasRoomForRecipe(c) != 0) {
    step = (util_Random(ai_RecipePrototypeCount & 0xffff) + 1);
    r = (int)step % ai_RecipePrototypeCount;
    while (r == 0) {
      step++;
      r = (int)step % ai_RecipePrototypeCount;
    }
    pos = util_Random(ai_RecipePrototypeCount);
    k = ai_RecipePrototypeCount;
    while (k != 0) {
      if (ahm_OwnRecipeOf(c, ai_RecipePrototypes[pos].rcp.id) == 0)
        return &ai_RecipePrototypes[pos];
      k--;
      pos = (int)(pos + step) % ai_RecipePrototypeCount;
    }
  }
  return 0;
}
/* 0x4eaf50, the research time of the recipe g for the character c, in tenths of minutes (0x3840 = the 1440 minutes of a day times 10): one to two days by the
   recipe's ATTR0 (the float at +4, 0 .. 1: 14400 * (2 - ATTR0)), reduced by up to half by the talent 0 (the alchemist's skill) */

int ahm_ResearchTime(AICHAR *c, AHMGRID *g) {
  int a, b;

  a = (int)((1.0f - g->rcp.a) * -14400.0f);
  b = 0x3840 - a;
  return b - (int)(ahm_Talent(c, 0) * b * 0.5f);
}
/* 0x4eafa0, the research time in minutes (ahm_ResearchTime / 10): the amount the research event 0x95 (0x56d2d0) counts down by the elapsed minutes (0x4fe280) */

int ahm_ResearchMinutes(AICHAR *c, AHMGRID *g) {
  return (int)(ahm_ResearchTime(c, g) * 0.1f);
}
/* 0x4eafd0, the progress the character c makes researching the recipe g in *cap minutes (*cap gets the minutes used): ahm_ResearchTime * (1 - talent 2 / 2) * (1 - the
   value of the character's recipe of g) is the time t the rest of the recipe needs; min(*cap, t) are used and the progress they are worth ((used / t) * (1 - value)) is
   returned; 0.0 when the recipe is researched / not there / nothing is left */

float ahm_ResearchProgress(AICHAR *c, AHMGRID *g, int *cap) {
  float s2;
  AHMRECIPE *slot;
  int n, b, t, m;

  s2 = ahm_Talent(c, 2);
  slot = ahm_OwnRecipeOf(c, g->rcp.id);
  if (slot == 0)
    return 0.0f;
  if (slot->progress >= 1.0f)
    return 0.0f;
  n = *cap;
  if (n <= 0)
    return 0.0f;
  b = ahm_ResearchTime(c, g);
  t = (int)(b * (1.0f - s2 * 0.5f) * (1.0f - slot->progress));
  if (t <= 0)
    return 0.0f;
  m = n < t ? n : t;
  *cap = m;
  return ((float)m / t) * (1.0f - slot->progress);
}
/* 0x4eb0b0, the progress the character c makes training the share i in *cap minutes (*cap gets the minutes used): 14400 * (1 - share) is the time the rest of the
   share needs; returns (used / time) * (1 - share), 0.0 when the share is not in [0, 1) */

float ahm_TalentProgress(AICHAR *c, int i, int *cap) {
  float f;
  int t, m;

  f = ahm_Talent(c, i);
  if (f < 0.0f || f >= 1.0f)
    return 0.0f;
  t = (int)(14400.0f * (1.0f - f));
  m = *cap < t ? *cap : t;
  *cap = m;
  return (float)m / t * (1.0f - f);
}
/* 0x4eb130, the factor of the recipe with the good id of the character c: 1.0 + talent 1 * the value of the recipe; 1.0 when it has no recipe */

float ahm_RecipeFactor(AICHAR *c, int id) {
  AHMRECIPE *slot;

  slot = ahm_FindOwnRecipe(c, id);
  if (ahm_HasRecord(c) == 0)
    return 1.0f;
  if (slot == 0)
    return 1.0f;
  return ahm_Talent(c, 1) * slot->progress + 1.0f;
}
/* 0x4eb180, the research state of the object o: the first research event (kinds 4, 0x95 .. 0x97) of the event list 0x53e400 (1, 3, *(o + 1)) decides: 4 (only with
   flag: *a = 0, *f = 0.0), 1 (the share of the research done in *f, 0 .. 1), 2 / 3 (the same, with the recipe / talent id (+0xb0) in *a); 0 when there is none.
   The clamp is max(min(share, 1), 0) written out (each operand evaluated twice, as a MIN / MAX macro pair expands); the share lives in a stack slot,
   case 0x95 in its own variable (the original keeps it in the dead `a` argument slot, 0x96 / 0x97 in the `o` slot).
   The port's: the first by id, not by slot: the records are shared, in other slots on each machine */

static int ahm_IsStateKind(const HEEVENT *ev) {
  return ev->kind == HE_ALCHIMIST_NEUES_REZEPT || ev->kind == HE_ALCHIMIST_REZEPT_VERBESSERN ||
         ev->kind == HE_ALCHIMIST_TRAINIEREN || ev->kind == HE_PRODUKTION;
}

int ahm_ResearchState(AIBLD *o, int *a, float *f, int flag) {
  HEEVENT *ev, *first = 0;
  float s, v;

  for (ev = he_FindEvent(1, 3, o->id); ev != 0; ev = he_NextEvent())
    if (ahm_IsStateKind(ev) && (first == 0 || ev->id < first->id))
      first = ev;
  ev = first;
  if (ev != 0) {
    switch (ev->kind) {
    case HE_ALCHIMIST_NEUES_REZEPT:
      s = ((float)ev->recipeResearch.total - (float)ev->recipeResearch.left) /
          (float)ev->recipeResearch.total;
      *f = s;
      *f = (1.0f < s ? 1.0f : s) > 0.0f ? (1.0f < s ? 1.0f : s) : 0.0f;
      return 1;
    case HE_ALCHIMIST_REZEPT_VERBESSERN:
      v = ((float)ev->alchemistStudy.start - (float)ev->alchemistStudy.amount) /
          (float)ev->alchemistStudy.start;
      *f = v;
      *f = (1.0f < v ? 1.0f : v) > 0.0f ? (1.0f < v ? 1.0f : v) : 0.0f;
      *a = ev->alchemistStudy.id;
      return 2;
    case HE_ALCHIMIST_TRAINIEREN:
      v = ((float)ev->alchemistStudy.start - (float)ev->alchemistStudy.amount) /
          (float)ev->alchemistStudy.start;
      *f = v;
      *f = (1.0f < v ? 1.0f : v) > 0.0f ? (1.0f < v ? 1.0f : v) : 0.0f;
      *a = ev->alchemistStudy.id;
      return 3;
    case HE_PRODUKTION:
      if (flag == 0)
        return 0;
      *f = 0.0f;
      *a = 0;
      return 4;
    }
  }
  return 0;
}
/* 0x4eb410, restarts the research events (kinds 0x95 .. 0x97) of the object o: the due clock (+0x52) is set to the game clock ai_Clock and the event is told
   (0x4c4c60, -2). The port's: the end goes with the post (he_SendDueNow), the window's end of shared records */

void ahm_RescheduleResearch(AIBLD *o) {
  HEEVENT *ev;

  ev = he_FindEvent(1, 3, o->id);
  while (ev != 0) {
    if (0x95 <= ev->kind && ev->kind <= 0x97)
      he_SendDueNow(-2, ev);
    ev = he_NextEvent();
  }
}
/* 0x4eb480, loads the prototype tables at start: with mode 0 from "/gamedata/ai/alchemy.dfn" (ahm_LoadDfn), else from "alchemy_data.ini" and then written back
   to the .dfn (ahm_SaveDfn); 0 when the ini load failed, else 1. The port's: the walk over them starts with a game
   (ahm_StartWalk), not here */

int ahm_LoadPrototypes(int mode) {
  if (mode != 0) {
    if (ahm_LoadIni() != 0)
      return ahm_SaveDfn();
    return 0;
  }
  ahm_LoadDfn();
  return 1;
}

/* unlinked; the mask zeroes 0 and below, the cap is 0xfc (the original's cmp eax,0xfc / jl) */
static __inline int ahm_ClampAttr(char *s) {
  int v;

  v = atoi(s);
  v = v & ((v <= 0) - 1);
  if (v >= 0xfc)
    v = 0xfc;
  return v;
}

/* unlinked; the original evaluates atof(s) again at every use (the min/max are macros) and does it in double (the constants are QWORDs,
   only the store to the float table field narrows) */
#define ahm_min(a, b) (((a) < (b)) ? (a) : (b))
#define ahm_max(a, b) (((a) > (b)) ? (a) : (b))
static __inline double ahm_ClampTalent(char *s) {
  return ahm_min(ahm_max(atof(s) * 0.01, 0.0), 1.0);
}

/* 0x4eb4c0, reads the player and recipe prototypes from "alchemy_data.ini" (next to the exe): [MAIN_PLAYER_SPECS] NUM_OF_PLAYER_PROTOTYPES, then [PLR_%li] ATTR0 .. ATTR3
   (0 .. 252, bytes 0 .. 3), ATTR4 (18 .. 30, byte 4), ATTR5 (an object name, 0x4ebf50, int +8) into the table 0x6f0e2c (12 bytes each); [MAIN_RECIPES_SPECS]
   NUM_OF_RECIPES_PROTOTYPES, then [RCP_%li] ATTR0 / ATTR1 (percent, 0 .. 1 floats +4 / +8) and RCPID (an object name, int +0) into 0x6f0e34; 1 when all was read,
   else the tables are freed and 0. The clamps: ahm_ClampAttr keeps 1 .. 0xfb and caps at 0xfc, ATTR4 is 0x12 .. 0x1e; ahm_ClampTalent is min(max(atof / 100, 0), 1)
   in double, re-evaluating atof (0x4eb8d7 .. is four atof calls per check).
   @original the cleanup sits inside the recipe-alloc test, before the recipe loop (0x4eb83b), and every failure jumps into it (fail: frees both tables,
   fail2: the player alloc failed, only the recipe table); the gotos reproduce that block order, a cleanup after the loops is placed last by VC6. */
int ahm_LoadIni(void) {
  char ini[260], buf[256], sec[256], *p;
  int i, n;

  GetModuleFileNameA((HMODULE)main_pInstance, ini, 0x104);
  p = strrchr(ini, '\\');
  p[1] = 0;
  strcat(ini, "alchemy_data.ini");
  GetPrivateProfileStringA("MAIN_PLAYER_SPECS", "NUM_OF_PLAYER_PROTOTYPES",
                           "", buf, sizeof(buf), ini);
  /* the port's: at most the .dfn's bound, the walk's order's size */
  ai_PlayerPrototypeCount = min(atoi(buf), AHM_MAX_PROTOTYPES);
  if (ai_PlayerPrototypeCount <= 0)
    goto fail;
  if (ai_PlayerPrototypes != 0) {
    mem_Free(ai_PlayerPrototypes);
    ai_PlayerPrototypes = 0;
  }
  ai_PlayerPrototypes =
      mem_Alloc(ai_PlayerPrototypeCount * 12, "ahm_AllocPlayerPrototypes");
  if (ai_PlayerPrototypes == 0)
    goto fail2;
  for (i = 0; i < ai_PlayerPrototypeCount; i++) {
    sprintf(sec, "PLR_%i", i);
    GetPrivateProfileStringA(sec, "ATTR0", "42", buf, sizeof(buf), ini);
    ai_PlayerPrototypes[i].plr.attr[0] = ahm_ClampAttr(buf);
    GetPrivateProfileStringA(sec, "ATTR1", "42", buf, sizeof(buf), ini);
    ai_PlayerPrototypes[i].plr.attr[1] = ahm_ClampAttr(buf);
    GetPrivateProfileStringA(sec, "ATTR2", "42", buf, sizeof(buf), ini);
    ai_PlayerPrototypes[i].plr.attr[2] = ahm_ClampAttr(buf);
    GetPrivateProfileStringA(sec, "ATTR3", "42", buf, sizeof(buf), ini);
    ai_PlayerPrototypes[i].plr.attr[3] = ahm_ClampAttr(buf);
    GetPrivateProfileStringA(sec, "ATTR4", "20", buf, sizeof(buf), ini);
    n = atoi(buf);
    ai_PlayerPrototypes[i].plr.attr[4] = (unsigned char)min(max(n, 0x12), 0x1e);
    GetPrivateProfileStringA(sec, "ATTR5", "ob_NULL", buf, sizeof(buf), ini);
    ai_PlayerPrototypes[i].plr.id = ahm_ObjectId(buf);
  }
  GetPrivateProfileStringA("MAIN_RECIPES_SPECS", "NUM_OF_RECIPES_PROTOTYPES",
                           "", buf, sizeof(buf), ini);
  ai_RecipePrototypeCount = atoi(buf);
  if (ai_RecipePrototypeCount <= 0)
    goto fail;
  if (ai_RecipePrototypes != 0) {
    mem_Free(ai_RecipePrototypes);
    ai_RecipePrototypes = 0;
  }
  ai_RecipePrototypes =
      mem_Alloc(ai_RecipePrototypeCount * 12, "ahm_AllocRecipePrototypes");
  if (ai_RecipePrototypes == 0) {
  fail:
    if (ai_PlayerPrototypes != 0) {
      mem_Free(ai_PlayerPrototypes);
      ai_PlayerPrototypes = 0;
    }
  fail2:
    if (ai_RecipePrototypes != 0) {
      mem_Free(ai_RecipePrototypes);
      ai_RecipePrototypes = 0;
    }
    ai_RecipePrototypeCount = 0;
    ai_PlayerPrototypeCount = 0;
    return 0;
  }
  for (i = 0; i < ai_RecipePrototypeCount; i++) {
    sprintf(sec, "RCP_%i", i);
    GetPrivateProfileStringA(sec, "ATTR0", "50", buf, sizeof(buf), ini);
    ai_RecipePrototypes[i].rcp.a = ahm_ClampTalent(buf);
    GetPrivateProfileStringA(sec, "ATTR1", "25", buf, sizeof(buf), ini);
    ai_RecipePrototypes[i].rcp.b = ahm_ClampTalent(buf);
    GetPrivateProfileStringA(sec, "RCPID", "ob_NULL", buf, sizeof(buf), ini);
    ai_RecipePrototypes[i].rcp.id = ahm_ObjectId(buf);
  }
  return 1;
}
/* 0x4eba80, reads the prototypes from "/gamedata/ai/alchemy.dfn" (the magic 0x61486d52, the counts 1 .. 100, the player entries (5 bytes + the id) and the recipe
   entries (3 ints)); 1 when all was read, else the tables are freed and 0 */

int ahm_LoadDfn(void) {
  void *f;
  int magic, i;

  f = vfs_Tfopen("/gamedata/ai/alchemy.dfn", "rb", vfs_Root);
  if (f != 0) {
    if (0 < vfs_fread(&magic, sizeof(magic), 1, f) && magic == 'aHmR' &&
        0 < vfs_fread(&ai_PlayerPrototypeCount, sizeof(ai_PlayerPrototypeCount), 1, f) &&
        ai_PlayerPrototypeCount >= 1 && ai_PlayerPrototypeCount <= 0x64) {
      if (ai_PlayerPrototypes != 0) {
        mem_Free(ai_PlayerPrototypes);
        ai_PlayerPrototypes = 0;
      }
      ai_PlayerPrototypes =
          mem_Alloc(ai_PlayerPrototypeCount * 12, "ahm_AllocPlayerPrototypes");
      if (ai_PlayerPrototypes != 0) {
        for (i = 0; i < ai_PlayerPrototypeCount; i++) {
          if (vfs_fread(&ai_PlayerPrototypes[i].plr.attr[0], 1, 1, f) <= 0 ||
              vfs_fread(&ai_PlayerPrototypes[i].plr.attr[1], 1, 1, f) <= 0 ||
              vfs_fread(&ai_PlayerPrototypes[i].plr.attr[2], 1, 1, f) <= 0 ||
              vfs_fread(&ai_PlayerPrototypes[i].plr.attr[3], 1, 1, f) <= 0 ||
              vfs_fread(&ai_PlayerPrototypes[i].plr.attr[4], 1, 1, f) <= 0 ||
              vfs_fread(&ai_PlayerPrototypes[i].plr.id, sizeof(ai_PlayerPrototypes[i].plr.id), 1, f) <= 0)
            goto bad;
        }
        if (0 < vfs_fread(&ai_RecipePrototypeCount, sizeof(ai_RecipePrototypeCount), 1, f) &&
            ai_RecipePrototypeCount >= 1 && ai_RecipePrototypeCount <= 0x64) {
          if (ai_RecipePrototypes != 0) {
            mem_Free(ai_RecipePrototypes);
            ai_RecipePrototypes = 0;
          }
          ai_RecipePrototypes = mem_Alloc(ai_RecipePrototypeCount * 12,
                                          "ahm_AllocRecipePrototypes");
          if (ai_RecipePrototypes != 0) {
            for (i = 0; i < ai_RecipePrototypeCount; i++) {
              if (vfs_fread(&ai_RecipePrototypes[i].rcp.id, sizeof(ai_RecipePrototypes[i].rcp.id), 1, f) <= 0 ||
                  vfs_fread(&ai_RecipePrototypes[i].rcp.a, sizeof(ai_RecipePrototypes[i].rcp.a), 1, f) <= 0 ||
                  vfs_fread(&ai_RecipePrototypes[i].rcp.b, sizeof(ai_RecipePrototypes[i].rcp.b), 1, f) <= 0)
                goto bad;
            }
            vfs_fclose(f);
            return 1;
          }
        }
      }
    }
  bad:
    vfs_fclose(f);
  }
  if (ai_PlayerPrototypes != 0) {
    mem_Free(ai_PlayerPrototypes);
    ai_PlayerPrototypes = 0;
  }
  if (ai_RecipePrototypes != 0) {
    mem_Free(ai_RecipePrototypes);
    ai_RecipePrototypes = 0;
  }
  ai_RecipePrototypeCount = 0;
  ai_PlayerPrototypeCount = 0;
  return 0;
}
/* 0x4ebd60, writes the prototypes to "/gamedata/ai/alchemy.dfn" in the format 0x4eba80 reads; 1 when all was written */

int ahm_SaveDfn(void) {
  void *f;
  int magic, i;

  magic = 'aHmR';
  f = vfs_Tfopen("/gamedata/ai/alchemy.dfn", "wb", vfs_Root);
  if (f != 0) {
    if (vfs_fwrite(&magic, sizeof(magic), 1, f) > 0 &&
        vfs_fwrite(&ai_PlayerPrototypeCount, sizeof(ai_PlayerPrototypeCount), 1, f) > 0) {
      for (i = 0; i < ai_PlayerPrototypeCount; i++) {
        if (vfs_fwrite(&ai_PlayerPrototypes[i].plr.attr[0], 1, 1, f) <= 0 ||
            vfs_fwrite(&ai_PlayerPrototypes[i].plr.attr[1], 1, 1, f) <= 0 ||
            vfs_fwrite(&ai_PlayerPrototypes[i].plr.attr[2], 1, 1, f) <= 0 ||
            vfs_fwrite(&ai_PlayerPrototypes[i].plr.attr[3], 1, 1, f) <= 0 ||
            vfs_fwrite(&ai_PlayerPrototypes[i].plr.attr[4], 1, 1, f) <= 0 ||
            vfs_fwrite(&ai_PlayerPrototypes[i].plr.id, sizeof(ai_PlayerPrototypes[i].plr.id), 1, f) <= 0)
          goto bad;
      }
      if (vfs_fwrite(&ai_RecipePrototypeCount, sizeof(ai_RecipePrototypeCount), 1, f) > 0) {
        for (i = 0; i < ai_RecipePrototypeCount; i++) {
          if (vfs_fwrite(&ai_RecipePrototypes[i].rcp.id, sizeof(ai_RecipePrototypes[i].rcp.id), 1, f) <= 0 ||
              vfs_fwrite(&ai_RecipePrototypes[i].rcp.a, sizeof(ai_RecipePrototypes[i].rcp.a), 1, f) <= 0 ||
              vfs_fwrite(&ai_RecipePrototypes[i].rcp.b, sizeof(ai_RecipePrototypes[i].rcp.b), 1, f) <= 0)
            goto bad;
        }
        vfs_fclose(f);
        return 1;
      }
    }
  bad:
    vfs_fclose(f);
  }
  return 0;
}
/* 0x4ebf50, the object id of the name without its "ob_" prefix (0x4fe900; the tail call) */

int ahm_ObjectId(char *name) { return gm_FindObjectProto(name + 3); }
/* 0x4ebf60, frees the prototype tables and clears the counts */

void ahm_FreePrototypes(void) {
  if (ai_PlayerPrototypes != 0) {
    mem_Free(ai_PlayerPrototypes);
    ai_PlayerPrototypes = 0;
  }
  if (ai_RecipePrototypes != 0) {
    mem_Free(ai_RecipePrototypes);
    ai_RecipePrototypes = 0;
  }
  ai_RecipePrototypeCount = 0;
  ai_PlayerPrototypeCount = 0;
}
/* 0x4ebfb0, writes the walk state to the save file f (the save game 0x5190b0 in ls.c calls it): the five ints, the
   original's seed word, then the three candidates (offered as an int, the names, the four talents and the age, the
   recipe's good); 1 when all was written, 0 when a write failed. The port's walk keeps its order and generator in
   the state block (ls.c), as the original's seed word held neither: it writes 0 there */

int ahm_SaveWalk(void *f) {
  const AHMCANDIDATE *c;
  unsigned short seed = 0;
  int i, offered;

  if (vfs_fwrite(&ahm_CandidateWalk.firstName, sizeof(ahm_CandidateWalk.firstName), 1, f) <= 0 ||
      vfs_fwrite(&ahm_CandidateWalk.firstNameStep, sizeof(ahm_CandidateWalk.firstNameStep), 1, f) <= 0 ||
      vfs_fwrite(&ahm_CandidateWalk.familyName, sizeof(ahm_CandidateWalk.familyName), 1, f) <= 0 ||
      vfs_fwrite(&ahm_CandidateWalk.familyNameStep, sizeof(ahm_CandidateWalk.familyNameStep), 1, f) <= 0 ||
      vfs_fwrite(&ahm_CandidateWalk.nextPrototype, sizeof(ahm_CandidateWalk.nextPrototype), 1, f) <= 0 ||
      vfs_fwrite(&seed, sizeof(seed), 1, f) <= 0)
    return 0;
  for (i = 0; i < AHM_CANDIDATES; i++) {
    c = &ahm_CandidateWalk.candidates[i];
    offered = c->offered;
    if (vfs_fwrite(&offered, sizeof(offered), 1, f) <= 0 ||
        vfs_fwrite(&c->firstName, sizeof(c->firstName), 1, f) <= 0 ||
        vfs_fwrite(&c->familyName, sizeof(c->familyName), 1, f) <= 0 ||
        vfs_fwrite(&c->creativity, 1, 1, f) <= 0 || vfs_fwrite(&c->craft, 1, 1, f) <= 0 ||
        vfs_fwrite(&c->knowledge, 1, 1, f) <= 0 || vfs_fwrite(&c->reason, 1, 1, f) <= 0 ||
        vfs_fwrite(&c->age, 1, 1, f) <= 0 || vfs_fwrite(&c->good, sizeof(c->good), 1, f) <= 0)
      return 0;
  }
  return 1;
}
/* 0x4ec140, reads the walk state written by ahm_SaveWalk (0x4ebfb0, the load game 0x51c950 in ls.c calls it from
   version 0x10049); 1 when all was read, 0 when a read failed. The port's: the order is the prototypes' loaded one
   shuffled by a generator of the seed word, as the original reshuffled its table at a load; the state block (ls.c)
   of a save that holds them sets the walk's order and generator after */

int ahm_LoadWalk(void *f) {
  AHMCANDIDATE *c;
  unsigned short seed;
  int i, offered;

  if (ls_Read(&ahm_CandidateWalk.firstName, sizeof(ahm_CandidateWalk.firstName), 1, f) == 0 ||
      ls_Read(&ahm_CandidateWalk.firstNameStep, sizeof(ahm_CandidateWalk.firstNameStep), 1, f) == 0 ||
      ls_Read(&ahm_CandidateWalk.familyName, sizeof(ahm_CandidateWalk.familyName), 1, f) == 0 ||
      ls_Read(&ahm_CandidateWalk.familyNameStep, sizeof(ahm_CandidateWalk.familyNameStep), 1, f) == 0 ||
      ls_Read(&ahm_CandidateWalk.nextPrototype, sizeof(ahm_CandidateWalk.nextPrototype), 1, f) == 0 ||
      ls_Read(&seed, sizeof(seed), 1, f) == 0)
    return 0;
  for (i = 0; i < AHM_CANDIDATES; i++) {
    c = &ahm_CandidateWalk.candidates[i];
    if (ls_Read(&offered, sizeof(offered), 1, f) == 0 || ls_Read(&c->firstName, sizeof(c->firstName), 1, f) == 0 ||
        ls_Read(&c->familyName, sizeof(c->familyName), 1, f) == 0 || ls_Read(&c->creativity, 1, 1, f) == 0 ||
        ls_Read(&c->craft, 1, 1, f) == 0 || ls_Read(&c->knowledge, 1, 1, f) == 0 ||
        ls_Read(&c->reason, 1, 1, f) == 0 || ls_Read(&c->age, 1, 1, f) == 0 ||
        ls_Read(&c->good, sizeof(c->good), 1, f) == 0)
      return 0;
    c->offered = offered != 0;
  }
  for (i = 0; i < AHM_MAX_PROTOTYPES; i++)
    ahm_CandidateWalk.order[i] = (unsigned char)i;
  simrng_WalkSeed(seed);
  ahm_ShuffleTable();
  return 1;
}
/* 0x4ec2d0, the candidate i (0 .. 2); 0 for others */

AHMCANDIDATE *ahm_WalkStep(int i) {
  if (i >= 0 && i < AHM_CANDIDATES)
    return &ahm_CandidateWalk.candidates[i];
  return 0;
}
/* the port's: the candidate an alchemist's creation hired (its prototype and its names), cleared on every machine;
   the original's hirer cleared it alone (alchwin.c ai_AlchemistSendHire), so the machines offered different
   candidates until the round's end filled the steps again */
void ahm_ClearHiredStep(const AHMCREATEMSG *m) {
  AHMCANDIDATE *c;
  int i;

  for (i = 0; i < AHM_CANDIDATES; i++) {
    c = &ahm_CandidateWalk.candidates[i];
    if (c->offered && c->good == m->proto.plr.id && c->firstName == m->firstName && c->familyName == m->familyName) {
      c->offered = 0;
      return;
    }
  }
}
/* 0x4ec320, the value of the candidate s, used by the candidates window (0x57bf00 passes it to the text builder
   0x5176d0): the four talents (each / 252 = 0x5ecee0) squared and added, plus the two values of the recipe entry of his
   good (ahm_FindRecipe) when there is one, both times 500 (0x5ed098), as an int shifted by 5. The two sums are added,
   not chosen (the 0.0 at 0x5eb788 is the FPU value the branch does or does not replace). */

int ahm_StepValue(const AHMCANDIDATE *s) {
  float v, sum, x;
  AHMGRID *g;

  v = 0.0f;
  g = ahm_FindRecipe(s->good);
  x = (float)s->creativity * 0.003968254f;
  sum = x * x;
  x = (float)s->craft * 0.003968254f;
  sum += x * x;
  x = (float)s->knowledge * 0.003968254f;
  sum += x * x;
  x = (float)s->reason * 0.003968254f;
  sum += x * x;
  if (g != 0)
    v = g->rcp.b + g->rcp.a;
  v = v * 500.0f;
  return (int)(v + sum * 500.0f) << 5;
}
/* 0x4ec3d0, the value of the alchemist object p (the same formula as ahm_StepValue, for a whole building): the four talents of its record squared and added,
   plus the recipe value of each of its six recipes (ahm_FindRecipe) added to the recipe's value, both sums times 500 (0x5ed098), as an int shifted by 5. Used
   by the alchemist's windows (0x57cf90, 0x57de60) as the value they build their texts from (0x5176d0). -1 when p has no owner character (ahm_OwnerChar).
   Matching notes: the two products are separate statements with the recipe sum first (`v = sum2 * 500.0f; v = v + sum * 500.0f;`) - one expression made
   VC6 factor them into (sum + sum2) * 500 and left an extra fxch; sum2 = 0.0f is assigned before the ahm_OwnerChar call, as the original clears the slot
   before the call. */

int ahm_ObjectValue(AIBLD *p) {
  AIBLD *o = p;
  AHMREC *rec;
  AICHAR *c;
  float s, sum, sum2, v;
  AHMGRID *g;
  int i;

  sum2 = 0.0f;
  c = ahm_OwnerChar(p);
  if (c == 0)
    return -1;
  rec = ahm_Record(o);
  s = ahm_Talent(c, 0);
  sum = s * s;
  s = ahm_Talent(c, 1);
  sum = s * s + sum;
  s = ahm_Talent(c, 2);
  sum = s * s + sum;
  s = ahm_Talent(c, 3);
  sum = s * s + sum;
  for (i = 0; i < 6; i++) {
    g = ahm_FindRecipe(rec->recipes[i].good);
    if (g != 0)
      sum2 = g->rcp.a + rec->recipes[i].progress + sum2;
  }
  v = sum2 * 500.0f;
  v = v + sum * 500.0f;
  return (int)v << 5;
}

int ahm_Tab[8] = {1, 3, 7, 11, 13, 17, 19, 21}; /* 0x60f1b0 */
int ai_PlayerPrototypeCount = 0;                /* 0x6f0e28 */
AHMGRID *ai_PlayerPrototypes = 0;               /* 0x6f0e2c */
int ai_RecipePrototypeCount = 0;                /* 0x6f0e30 */
AHMGRID *ai_RecipePrototypes = 0;               /* 0x6f0e34 */

AHMREC *ahm_Record(const AIBLD *b) {
  if (b == 0 || (b->type != gb_DOMIZIL && b->type != gb_BURG && b->type != gb_SCHLOSS))
    return 0;
  return ahm_AlchemistOf(b->alchemist);
}

void ahm_ClearRecord(AHMREC *r) {
  r->alchemist = 0;
  r->contentment = 0.0f;
  memset(r->talents, 0, sizeof(r->talents));
  memset(r->recipes, 0, sizeof(r->recipes));
}

AHMREC *ahm_AllocRecord(void) {
  size_t i;

  for (i = 0; i < sizeof(ahm_Alchemists) / sizeof(ahm_Alchemists[0]); i++)
    if (!ahm_Alchemists[i].used) {
      ahm_Alchemists[i].used = 1;
      ahm_ClearRecord(&ahm_Alchemists[i]);
      return &ahm_Alchemists[i];
    }
  return 0;
}

void ahm_FreeRecord(AIBLD *b) {
  AHMREC *r = ahm_Record(b);

  if (r != 0) {
    r->used = 0;
    ahm_AlchemistRetire(r);
  }
  b->alchemist = WORLD_REF_NONE;
}
