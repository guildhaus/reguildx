/* anm.c -- Animals. */
#include <stdio.h>
#include <string.h>
#include "anm.h"
#include "d3.h"
#include "f3gm.h"
#include "mem.h"
#include "tr.h"
#include "ch.h"
#include "d3_engine.h"
#include "d3_interface.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "d3_pose.h"
#include "menu.h"
#include "ai_bld.h" /* AIBLD */
#include "rng.h"    /* rng_ScopeBegin */
#include "simrng.h" /* simrng_State */
#include "ai.h"
#include "worldguard.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */

/* the port's: the animals are every machine's in a network game (docs/simulation.md, the fixed sim tick):
   the town's walks step around them. They step per tick (sv_SimTick), draw from a generator of their own, seeded
   alike on every machine, and age by the count of their steps, not by d3_Time, which each machine's own timer moves
   in the lobby and the loading. A save holds them, their bodies with the others' (ls.c ls_WriteBodies). */
WORLD_BEGIN
static unsigned int anm_Rng;
static int anm_Seeded;
static unsigned int anm_Clock;
WORLD_END
/* each animal's body (ch_Create), 0 for a free record: beside the World's records, as a character's (AI_SCENE) */
static struct CHARACTER *anm_Bodies[ANM_MAX];
#define ANM_BODY(a) anm_Bodies[(a) - anm_Animals]

struct CHARACTER *anm_Body(int i) { return anm_Bodies[i]; }

/* the animal limits of the detail levels (ai_GfxDetail 0, 1, 2) */
#define ANM_LIMIT_LOW 0
#define ANM_LIMIT_MID 0x10
#define ANM_LIMIT_HIGH 0x20

/* 0x4bb810, allocates the animal list ("anm:animals") and resets the animal count and the first record. The port's:
   every record cleared (the original cleared the first: mem_Alloc does not clear), the animals' generator and clock
   reset */
void anm_Alloc(void) {
  memset(anm_Animals, 0, sizeof(anm_Animals));
  memset(anm_Bodies, 0, sizeof(anm_Bodies));
  anm_Live = 1;
  anm_NAnimals = 0;
  anm_NextAnimal = 0;
  anm_LastSpawn = 0;
  anm_Seeded = 0;
  anm_Clock = 0;
}
/* 0x4bb840, frees the animal list */

void anm_Free(void) { anm_Live = 0; }

unsigned int *anm_RngBegin(void) { return rng_ScopeBegin(&anm_Rng); }

void anm_RngEnd(unsigned int *prev) { rng_ScopeEnd(prev); }

unsigned int anm_RngState(void) { return anm_Rng; }

unsigned int anm_ClockValue(void) { return anm_Clock; }

void anm_GetState(ANMSTATE *s) {
  s->rng = anm_Rng;
  s->seeded = (unsigned int)anm_Seeded;
  s->clock = anm_Clock;
  s->lastSpawn = anm_LastSpawn;
  s->count = anm_NAnimals;
  s->next = anm_NextAnimal;
  memcpy(s->recs, anm_Animals, sizeof(s->recs));
}

void anm_SetState(const ANMSTATE *s) {
  anm_Rng = s->rng;
  anm_Seeded = s->seeded != 0;
  anm_Clock = s->clock;
  anm_LastSpawn = s->lastSpawn;
  anm_NAnimals = s->count;
  anm_NextAnimal = s->next;
  memcpy(anm_Animals, s->recs, sizeof(anm_Animals));
}

void anm_SetBody(int i, struct CHARACTER *ch) { anm_Bodies[i] = ch; }

/* anm_Clock from which the record may be flagged for removal (remove): 2100 ticks after its birth */
#define ANM_AGE_TIME(rec) ((rec).birth + 0x834)

/* the most animals: the original's by this machine's detail option; in a network game every machine steps the same
   animals, so there the highest detail's */
static int anm_Limit(void) {
  if ((ai_GameFlags & GAME_NETWORK) != 0)
    return ANM_LIMIT_HIGH;
  if (ai_GfxDetail == 0)
    return ANM_LIMIT_LOW;
  return ai_GfxDetail == 1 ? ANM_LIMIT_MID : ANM_LIMIT_HIGH;
}

/* the port's: whether a flagged animal may go now. The original waited until it was off this machine's screen (its
   material's clip flag 0x40, set by the drawing), which differs between machines; it fades out instead (action
   0x38) and goes once hidden, or once its actions ended without (a fade of a body without a surface ends at once) */
static int anm_FadedOut(ANMREC *a) {
  if (!a->fading) {
    ch_AddAction(ANM_BODY(a), 0x38, 0);
    a->fading = 1;
    return 0;
  }
  return ch_Flag(ANM_BODY(a), CH_HIDDEN) || CH_ACTIONS(ANM_BODY(a)) == 0;
}

/* 0x4bb860, the animal step: every 350 ticks maybe a new animal (not in season 3), then one of the 32 records is
   updated by kind and removed when flagged. The port's: per tick in a round (sv_SimTick), on the animals' own
   generator and clock (above) */
void anm_Update(void) {
  int scene, s, m;
  unsigned int *prev;

  if (!anm_Live)
    return;
  if (!anm_Seeded) {
    /* read, not drawn: the shared generator's draws stay as they were */
    anm_Rng = simrng_State();
    anm_Seeded = 1;
  }
  anm_Clock++;
  prev = anm_RngBegin();
  scene = d3_CurrentScene;
  s = gm_ClockSeason(&ai_Clock);
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  m = anm_Limit();
  if (anm_Clock > anm_LastSpawn + 0x15e) {
    ANMREC *a;

    if ((int)(util_Random(m * 2) - m) > anm_NAnimals && s != 3 &&
        (a = anm_NewAnimal()) != 0) {
      switch (util_Random(100) > 0x1e ? util_Random(5) + 3 : util_Random(2)) {
      case 1:
        anm_CreateCat(a);
        break;
      case 0:
        anm_CreateDog(a);
        break;
      case 4:
        anm_CreateSheep(a);
        break;
      case 3:
        anm_CreateCow(a);
        break;
      case 6:
        anm_CreateAnimal(a, 6);
        break;
      case 7:
        anm_CreateAnimal(a, 7);
        break;
      }
    }
    anm_LastSpawn = anm_Clock;
  }
  if (anm_Bodies[anm_NextAnimal] != 0) {
    if (!anm_Animals[anm_NextAnimal].fading) {
      switch (anm_Animals[anm_NextAnimal].kind) {
      case 0:
      case 1:
        anm_UpdateCat(&anm_Animals[anm_NextAnimal]);
        break;
      case 3:
      case 4:
      case 5:
      case 6:
      case 7:
        anm_UpdateSheep(&anm_Animals[anm_NextAnimal]);
        break;
      case 2:
        anm_UpdateBird(&anm_Animals[anm_NextAnimal]);
        break;
      }
    }
    if (s == 3)
      anm_Animals[anm_NextAnimal].remove = 1;
    /* the expression written out each time, no local for it or for the record: VC6 then reloads unk20 and
       recomputes the record address inside the block, as the original does */
    if (anm_Clock > ANM_AGE_TIME(anm_Animals[anm_NextAnimal])) {
      if (util_RandomF() >
          ANM_AGE_TIME(anm_Animals[anm_NextAnimal]) /
              (anm_Clock - ANM_AGE_TIME(anm_Animals[anm_NextAnimal])))
        anm_Animals[anm_NextAnimal].remove = 1;
    }
    if (anm_Animals[anm_NextAnimal].remove &&
        (s == 3 || anm_NAnimals > m || anm_FadedOut(&anm_Animals[anm_NextAnimal])))
      anm_RemoveAnimal(&anm_Animals[anm_NextAnimal]);
  }
  d3if_SelectScene(scene, 1);
  anm_NextAnimal = (anm_NextAnimal + 1) % 32;
  anm_RngEnd(prev);
}

/* the port's: the record of ch, -1 when ch is not an animal's character */
int anm_Index(const struct CHARACTER *ch) {
  int i;

  if (!anm_Live || ch == 0)
    return -1;
  for (i = 0; i < ANM_MAX; i++)
    if (anm_Bodies[i] == ch)
      return i;
  return -1;
}
/* 0x4bbb00, a free animal record (counted, time stamped), 0 if all 32 are taken */

ANMREC *anm_NewAnimal(void) {
  int i;

  for (i = 0; i < 32; i++) {
    if (anm_Bodies[i] == 0)
      break;
  }
  if (i == 32)
    return 0;
  anm_NAnimals++;
  anm_Animals[i].birth = anm_Clock;
  return &anm_Animals[i];
}
/* 0x4bbb50, removes animal a (ch_Delete of its object) */

void anm_RemoveAnimal(ANMREC *a) {
  ch_Delete(ANM_BODY(a));
  ANM_BODY(a) = 0;
  memset(a, 0, sizeof(ANMREC));
  anm_NAnimals--;
}
/* 0x4bbb80, kind 2 (once, unk08 -1): picks one of the buildings of the 0x501190(1, 6) list with a scene object
   and collects the positions of the others within 6000 of it (into a local list, which is dropped); unk08 = their
   count * 3 */

void anm_UpdateBird(ANMREC *a) {
  AIBLD *b, *f;
  unsigned short n, k;
  int i;
  D3VECTOR4 p;
  struct D3OBJECT *e;
  D3VECTOR4 q;
  D3VECTOR4 pts[16];
  AIBLD *bs[256];

  if (a->nPoints != -1)
    return;
  n = 0;
  for (b = gm_BuildQuery(1, 6); b != 0; b = gm_BuildNext()) {
    if (!gm_IsCountrySite(b) && !gm_IsMarketplace(b) && AI_BLD_VIEW(b)->object != 0)
      bs[n++] = b;
  }
  f = bs[util_Random(n)];
  e = AI_BLD_VIEW(f)->object;
  d3_PointToWorld(e, &e->pos, &q.v);
  k = 0;
  for (i = 0; i < n && k < 0x10; i++) {
    b = bs[i];
    e = AI_BLD_VIEW(b)->object;
    d3_PointToWorld(e, &e->pos, &p.v);
    if (b != f && d3_VecEqual(&q.v, &p.v, 6000.0f)) {
      pts[k++].x = p.x;
      pts[k++].y = p.y;
      pts[k++].z = p.z;
    }
  }
  a->nPoints = k;
}
/* 0x4bbcd0, creates a cat (kind 1) at a free place (0x4bc2e0) */

void anm_CreateCat(ANMREC *a) {
  D3VECTOR4 pos;

  if (!rd_DoorPos(&pos.v))
    return;
  ANM_BODY(a) = ch_Create("katze_KATZE", &pos.v);
  if (ANM_BODY(a) == 0)
    return;
  ANM_BODY(a)->walkSpeed = 1.0f;
  a->pos.x = pos.x;
  a->pos.y = pos.y;
  a->pos.z = pos.z;
  a->kind = 1;
  ANM_BODY(a)->kind = 2;
  CH_OBJ(ANM_BODY(a))->mask = 0;
  ch_AddAction(ANM_BODY(a), 0x38, 1);
}
/* 0x4bbd60, creates a dog (kind 0) at a free place (0x4bc2e0) */

void anm_CreateDog(ANMREC *a) {
  D3VECTOR4 pos;

  if (!rd_DoorPos(&pos.v))
    return;
  ANM_BODY(a) = ch_Create("hund_HUND", &pos.v);
  if (ANM_BODY(a) == 0)
    return;
  ANM_BODY(a)->walkSpeed = 1.0f;
  a->pos.x = pos.x;
  a->pos.y = pos.y;
  a->pos.z = pos.z;
  a->kind = 0;
  ANM_BODY(a)->kind = 2;
  CH_OBJ(ANM_BODY(a))->mask = 0;
  ch_AddAction(ANM_BODY(a), 0x38, 1);
}
/* 0x4bbde0, creates a sheep (kind 4) at the dummy "dummy_SHEEP" */

void anm_CreateSheep(ANMREC *a) {
  struct D3OBJECT *o;
  D3VECTOR4 pos;

  o = rd_RandomNamedObject("dummy_SHEEP");
  if (o == 0)
    return;
  d3_PointToWorld(o, &o->pos, &pos.v);
  ANM_BODY(a) = ch_Create("schaf_SCHAF", &pos.v);
  if (ANM_BODY(a) == 0)
    return;
  ANM_BODY(a)->walkSpeed = 1.5f;
  a->pos.x = pos.x;
  a->pos.y = pos.y;
  a->pos.z = pos.z;
  a->kind = 4;
  ANM_BODY(a)->kind = 2;
  CH_OBJ(ANM_BODY(a))->mask = 0;
  ch_AddAction(ANM_BODY(a), 0x38, 1);
}
/* 0x4bbe70, creates a cow (kind 3) at the dummy "dummy_COW" */

void anm_CreateCow(ANMREC *a) {
  struct D3OBJECT *o;
  D3VECTOR4 pos;

  o = rd_RandomNamedObject("dummy_COW");
  if (o == 0)
    return;
  d3_PointToWorld(o, &o->pos, &pos.v);
  ANM_BODY(a) = ch_Create("kuh_KUH", &pos.v);
  if (ANM_BODY(a) == 0)
    return;
  ANM_BODY(a)->walkSpeed = 1.5f;
  a->pos.x = pos.x;
  a->pos.y = pos.y;
  a->pos.z = pos.z;
  a->kind = 3;
  ANM_BODY(a)->kind = 2;
  CH_OBJ(ANM_BODY(a))->mask = 0;
  ch_AddAction(ANM_BODY(a), 0x38, 1);
}
/* 0x4bbf00, creates an animal of kind k at the dummy "dummy_<name of k>" (cows, pigs and horses with their own
   models, the others with the dummy's name) */

void anm_CreateAnimal(ANMREC *a, int k) {
  D3VECTOR4 pos;
  char buf[0x80];
  struct D3OBJECT *o;

  sprintf(buf, "dummy_%s", anm_KindNames[k]);
  o = rd_RandomNamedObject(buf);
  if (o == 0)
    return;
  d3_PointToWorld(o, &o->pos, &pos.v);
  if (k == 3)
    strcpy(buf, "kuh_KUH");
  else if (k == 7)
    strcpy(buf, "pferd_PFERD");
  else if (k == 6)
    strcpy(buf, "schwein_SCHWEIN");
  ANM_BODY(a) = ch_Create(buf, &pos.v);
  if (ANM_BODY(a) == 0)
    return;
  ANM_BODY(a)->walkSpeed = 1.0f;
  a->pos.x = pos.x;
  a->pos.y = pos.y;
  a->pos.z = pos.z;
  a->kind = k;
  ANM_BODY(a)->kind = 2;
  CH_OBJ(ANM_BODY(a))->mask = 0;
  ch_AddAction(ANM_BODY(a), 0x38, 1);
}
/* 0x4bc030, dogs and cats (kinds 0 / 1; name from the string it puts into its actions): mostly stand (dogs also
   bark), else walk to 1..3 points near where they were created */

void anm_UpdateCat(ANMREC *a) {
  int px;
  D3SM *h;
  int pz;
  float py;
  int n;
  D3VECTOR4 pts[8];
  D3VECTOR4 *p;

  if (CH_ACTIONS(ANM_BODY(a)) != 0)
    return;
  if (util_Random(100) > 0x1e) {
    if (a->kind == 0) {
      if (util_Random(100) > 0x32)
        ch_QueueAnim(ANM_BODY(a), "bewegung/stehen", util_Random(3) + 1);
      else
        ch_QueueAnim(ANM_BODY(a), "bewegung/bellen", util_Random(3) + 1);
    } else
      ch_QueueAnim(ANM_BODY(a), "bewegung/stehen", util_Random(3) + 1);
    return;
  }
  h = d3_DefaultScene->hmap;
  n = util_Random(3) + 1;
  n = rd_PointsNear(&a->pos, n, pts);
  if (n > 0) {
    for (p = pts; n != 0; n--, p++) {
      if (d3_GetHeightAt(h, &p->v, &px, &pz, &py)) {
        ch_AddAction(ANM_BODY(a), 0x2d, px, pz, 0);
      }
    }
  }
}
/* 0x4bc1a0, the farm animals (kinds 3..7; name from the string it puts into its actions): mostly stand or graze,
   else walk to 1..3 points near where they were created */

void anm_UpdateSheep(ANMREC *a) {
  int px;
  D3SM *h;
  int pz;
  float py;
  int n;
  D3VECTOR4 pts[8];
  D3VECTOR4 *p;

  if (CH_ACTIONS(ANM_BODY(a)) != 0)
    return;
  if (util_Random(100) > 0x14) {
    if (util_Random(100) > 0x32)
      ch_QueueAnim(ANM_BODY(a), "bewegung/stehen", util_Random(3) + 1);
    else
      ch_QueueAnim(ANM_BODY(a), "bewegung/fressen", util_Random(3) + 1);
    return;
  }
  h = d3_DefaultScene->hmap;
  n = util_Random(3) + 1;
  n = rd_PointsNear(&a->pos, n, pts);
  if (n > 0) {
    for (p = pts; n != 0; n--, p++) {
      if (d3_GetHeightAt(h, &p->v, &px, &pz, &py)) {
        ch_AddAction(ANM_BODY(a), 0x2d, px, pz, 0);
      }
    }
  }
}

char anm_KindNames[8][0x20] = {
    "DOG",   "CAT", "BIRD", "COW", "SHEEP",
    "CHICK", "PIG", "HORSE"}; /* 0x602688, "DOG", "CAT", "BIRD", "COW", "SHEEP", "CHICK", "PIG", "HORSE" */
WORLD_BEGIN
int anm_NAnimals; /* 0x6f0734, the number of animals */
/* 0x6f0738, the original's animal list (32 records, "anm:animals"); the port's a table of the World's, its records
   used while anm_Live (anm_Alloc .. anm_Free) */
ANMREC anm_Animals[ANM_MAX];
int anm_Live;
int anm_NextAnimal;         /* 0x6f073c, the animal updated next */
unsigned int anm_LastSpawn; /* 0x6f0740, the clock of the last spawn try (the port's: anm_Clock) */
WORLD_END
