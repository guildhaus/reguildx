/* cmfight.c -- Fights in raid and brawl scenes: weapons, bombs, portraits and info windows, orders and fight AI,
   actions, loot and dialogs. */
#include "sdl3_string.h"
#include "d2_types.h"
#include "txt_views.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <windows.h>
#include "net.h"
#include "cm.h"
#include "cmfight.h"
#include "d2.h"
#include "d3.h"
#include "d3_tools.h"
#include "d3_quad.h"
#include "d3_light.h"
#include "di_input.h"
#include "evt.h"
#include "data_views.h"
#include "menu_types.h"

/* the block at 0x936420 is 0x24 bytes: the count then the eight player states at +4 (one object, so the
   0x24-byte memset / memcpy in 0x4cd580 and 0x4cdxx cannot run over a neighbour that LINK placed there) */

#include "f3init.h"
#include "sv.h"
#include "ahm.h"
#include "ai.h"
#include "ch.h"
#include "d3_anim.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_int_io.h"
#include "d3_interface.h"
#include "d3_io_a.h"
#include "d3_io_t.h"
#include "d3_sky.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "err.h"
#include "f3snd.h"
#include "io_text.h"
#include "ls.h"
#include "main.h"
#include "mem.h"
#include "msx.h"
#include "rd.h"
#include "sblib.h"
#include "tb.h"
#include "tr.h"
#include "d3_pose.h"
#include "sv_t.h"
#include "lc.h"
#include "shp.h"
#include "f3gm_types.h"
#include "f3gm.h"
#include "he.h"
#include "amt.h"
#include "am_types.h"
#include "mission.h"
#include "gv.h"
#include "poker.h"
#include "gfx.h"
#include "rng.h"
#include "netsum.h"
#include "aishared.h" /* ai_InShared */
#include "testplay.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
typedef struct
    CMCUTTYPEMSG { /* 0x7c bytes, the data of the system message 0x11 the original's 0x4e3830 sent */
  int party;       /* 0x00, the party's id (CMPARTY.id) */
  char text[0x78]; /* 0x04, "cut_type:%i" with the scene kind */
} CMCUTTYPEMSG;
typedef struct
    CMFIELD { /* the head of one field of a field block (G17FIELDS.buf); its values follow at 0x04 */
  signed char size;      /* 0x00, a value's size: 1, 2 or 4 bytes */
  signed char n;         /* 0x01, the values */
  unsigned short offset; /* 0x02, the field's offset in the record */
  int values[1];         /* 0x04, the values */
} CMFIELD;
typedef struct
    CMGRENADE {  /* 0x10 bytes, one of the 32 thrown bombs of cm_GrenadesArr */
  D3OBJECT *obj; /* the object "ob_BOMBE", 0 = a free slot */
  D3PATH *anim;  /* 0x04, its flight path (d3anim_CreatePath) */
  int x, y;      /* 0x08, the target cell */
} CMGRENADE;

/* unit split: the declarations of cm before the moved functions */

/* clang-format off */
AIWEAPON ai_WeaponRecords[10] = {  /* 0x60c7c0, the ten records ai_FindWeaponRecord searches; the last has id 0, the fallback */
    { ob_DOLCH, 120, 5, 20, 0, 1, 4, 1, 0, 80.0f, 2, "kampf/stich", TXT_K_EINHEITEN, 0 },
    { ob_RAPIER, 95, 10, 15, 0, 1, 4, 1, 0, 80.0f, 5, "kampf/streich", TXT_K_EINHEITEN + 1, 0 },
    { ob_GROSSSCHWERT, 80, 20, 40, 0, 1, 4, 1, 0, 80.0f, 10, "kampf/hieb", TXT_K_EINHEITEN + 2, 0 },
    { ob_SCHATTENDOLCH, 110, 5, 10, 0, 1, 5, 0, 0, 80.0f, 10, "kampf/stich", TXT_K_EINHEITEN + 3, 0 },
    { ob_GIFTDOLCH, 100, 5, 10, 0, 1, 5, 0, 0, 80.0f, 10, "kampf/stich", TXT_K_EINHEITEN + 4, 0 },
    { ob_BOMBE, 100, 0, 30, 1, 2, 6, 0, 0, 200.0f, 2, "kampf/werfen", TXT_K_EINHEITEN + 5, 2 },
    { ob_TOPFGRANATE, 90, 0, 30, 1, 1, 6, 0, 0, 200.0f, 2, "kampf/werfen", TXT_K_EINHEITEN + 6, 2 },
    { ob_PISTOLE, 60, 5, 20, 1, 1, 3, 0, 0, 400.0f, 5, "kampf/schiessen_pistole", TXT_K_EINHEITEN + 7, 1 },
    { ob_ARMBRUST, 70, 10, 30, 1, 1, 3, 0, 0, 600.0f, 5, "kampf/schiessen_armbrust", TXT_K_EINHEITEN + 8, 1 },
    { 0x0, 150, 2, 8, 0, 1, 5, 1, 0, 80.0f, 2, "kampf/schlagen1", TXT_K_EINHEITEN, 0 }
};
/* clang-format on */
float cm_DefenseFactor = 1.0f;     /* 0x60cb58 */
int cm_FightOwner = -1;            /* 0x60cb5c */
int cm_FightView = -1;             /* 0x60cb60 */
int cm_FightTimeBar = -1;          /* 0x60cb64 */
int cm_FightButton = -1;           /* 0x60cb68 */
struct D3OBJECT *cm_PointList[32]; /* 0x930380 */
CMPORTRAIT cm_arPortraits[6];        /* 0x930400 */
G18POP cm_DamagePops_arr[16];          /* 0x9304c0 */
char cm_ScratchFight
    [0x1000]; /* 0x934980, cleared by the fight setup (cm_SetupFightScene); no other reader known */
struct D3OBJECT *cm_FlagObjects[32]; /* 0x935980 */
CMGRENADE cm_GrenadesArr[32];           /* 0x935a00, the thrown bombs */
CMBOMB cm_Bombs[32];          /* 0x935c00, the 32 bomb records (object, time) */
float cm_CellFightScale;      /* 0x935d00 */
int cm_CharInfoWindows[32];      /* 0x935d20 */
D3OBJECT *cm_HoverObject = 0; /* 0x6f0ce0 */
int cm_FightPaused = 0;       /* 0x6f0ce4, fight paused */
AICHAR *cm_FightDefender = 0; /* 0x6f0ce8, the defending side's leader */
AICHAR *cm_FightAttacker = 0; /* 0x6f0cec, the attacking side's leader */

AICHAR *cm_SideOf(const AICHAR *c) { return c->sideId == AI_SIDE_NONE ? 0 : &ai_Chars[c->sideId - 1]; }

unsigned int cm_SideId(const AICHAR *leader) {
  return leader == 0 ? AI_SIDE_NONE : (unsigned int)(leader - ai_Chars) + 1;
}
D3OBJECT *cm_PickMarker = 0;  /* 0x6f0cf0 */
AICHAR *cm_FightWinner = 0;   /* 0x6f0cf4 */
CMPARTY *cm_FightRecord = 0;                 /* 0x6f0d04 */
int cm_SelectedCount = 0;                   /* 0x6f0d08 */
struct SBBANK *cm_FightSounds = 0;          /* 0x6f0d0c */
struct SBBANK *cm_CrossbowSounds = 0;       /* 0x6f0d10 */
struct SBBANK *cm_BombSounds = 0;           /* 0x6f0d14 */
struct SBBANK *cm_DaggerSounds = 0;         /* 0x6f0d18 */
struct SBBANK *cm_PistolSounds = 0;         /* 0x6f0d1c */
struct SBBANK *cm_SwordSounds = 0;          /* 0x6f0d20 */
struct SBBANK *cm_AttackerClickVoices = 0;  /* 0x6f0d24 */
struct SBBANK *cm_DefenderClickVoices = 0;  /* 0x6f0d28 */
struct SBBANK *cm_AttackerAttackVoices = 0; /* 0x6f0d2c */
struct SBBANK *cm_DefenderAttackVoices = 0; /* 0x6f0d30 */
struct SBBANK *cm_AttackerOrderVoices = 0;  /* 0x6f0d34 */
struct SBBANK *cm_DefenderOrderVoices = 0;  /* 0x6f0d38 */
struct SBBANK *cm_AttackerTauntVoices = 0;  /* 0x6f0d3c */
struct SBBANK *cm_DefenderTauntVoices = 0;  /* 0x6f0d40 */
struct SBBANK *cm_AttackerPainVoices = 0;   /* 0x6f0d44 */
struct SBBANK *cm_DefenderPainVoices = 0;   /* 0x6f0d48 */
struct MSXTRACK *cm_FightAmbient = 0;       /* 0x6f0d4c */
int cm_AttackerRole = 0;                    /* 0x6f0d50 */
int cm_DefenderRole = 0;                    /* 0x6f0d54 */
int cm_FlagObjectCount = 0;                 /* 0x6f0d58 */
struct D3BGF *cm_BootsObject = 0;           /* 0x6f0d5c */
int cm_PointCount = 0;                      /* 0x6f0d60 */
int cm_FightForm = 0;                       /* 0x6f0d64 */

/* the port's: the fight's sounds and texts are its display, played where it is shown alone (cm_Sim.shown) */
static void cm_FightSample(struct SBBANK *bank, char *name, int a, int b, int c, int d, int e) {
  if (cm_Sim.shown)
    sb_PlaySample(bank, name, a, b, c, d, e);
}
static void cm_FightVoice(int id, struct SBBANK *bank, char *name, int a, unsigned int b) {
  if (cm_Sim.shown)
    snd_QueueVoice(id, bank, name, a, b);
}
static void cm_FightStatus(char *text) {
  if (cm_Sim.shown)
    sv_SetStatusText(text);
}
/* the port's: a fighter's character fought (AI_STANDING_FOUGHT), set in place on every machine, where the original's
   fight owner sent it */
void cm_FightMarkFought(AICHAR *c) {
  AICHAR *k = gm_FindChar(c->netId);

  if (k != 0)
    k->standing |= AI_STANDING_FOUGHT;
}
/* the port's: a shot or a throw of the fighter c uses up one of its weapon item's uses, in place on every machine,
   where the original's fight owner sent it */
static void cm_FightUseWeapon(AICHAR *c) {
  AIOBJ *item = cm_CharWeaponItem(c);

  if (item != 0)
    item->weapon.usesLeft--;
}

/* 0x4cd9d0, the weapon record (AIWEAPON) of the ten at ai_WeaponRecords with the goods item id id, 0: none */

AIWEAPON *ai_FindWeaponRecord(int id) {
  int i = 0;
  AIWEAPON *p;

  for (p = ai_WeaponRecords; (intptr_t)p < (intptr_t)(ai_WeaponRecords + 10);
       p++) {
    if (p->id == id)
      return ai_WeaponRecords + i;
    i++;
  }
  return 0;
}
/* 0x4cda00, the first weapon record (ai_FindWeaponRecord) of the kind 5 items of the character c's inventory */

AIWEAPON *cm_CharWeaponAny(AICHAR *c) {
  AIOBJ *q;
  AIWEAPON *r;

  for (q = gm_Query(AI_CHAR_OBJECTS(c), 1, 5); q != 0; q = gm_QueryNext()) {
    r = ai_FindWeaponRecord(q->proto);
    if (r != 0)
      return r;
  }
  return ai_FindWeaponRecord(0);
}
/* 0x4cda50, as cm_CharWeaponAny; a record of kind 1 / 2 whose item has nothing left (AIOBJ.weapon.usesLeft) is not taken */

AIWEAPON *cm_CharWeapon(AICHAR *c) {
  AIOBJ *q;
  AIWEAPON *r;

  for (q = gm_Query(AI_CHAR_OBJECTS(c), 1, 5); q != 0; q = gm_QueryNext()) {
    r = ai_FindWeaponRecord(q->proto);
    if (r != 0) {
      if ((r->kind == AI_WEAPON_KIND_SHOTS || r->kind == AI_WEAPON_KIND_THROWS) && q->weapon.usesLeft <= 0)
        return ai_FindWeaponRecord(0);
      return r;
    }
  }
  return ai_FindWeaponRecord(0);
}
/* 0x4cdac0, the inventory entry (AIOBJ, not its weapon record) of the search cm_CharWeapon does, 0: none */

AIOBJ *cm_CharWeaponItem(AICHAR *c) {
  AIOBJ *q;
  AIWEAPON *r;

  for (q = gm_Query(AI_CHAR_OBJECTS(c), 1, 5); q != 0; q = gm_QueryNext()) {
    r = ai_FindWeaponRecord(q->proto);
    if (r != 0) {
      if ((r->kind == AI_WEAPON_KIND_SHOTS || r->kind == AI_WEAPON_KIND_THROWS) && q->weapon.usesLeft <= 0)
        return 0;
      return q;
    }
  }
  return 0;
}
/* 0x4cdb20, gives up every weapon item of the character c's inventory: sends each as sold to nobody (cm_SendExSellObject, buyer -1) */

void cm_DiscardWeapons(AICHAR *c) {
  AICHAR *ch = c;
  AIOBJ *q;
  int ids[32][2], n = 0, i;

  /* the port's: the weapons listed first, as the sales apply in place and take an item the walk is at */
  for (q = gm_Query(AI_CHAR_OBJECTS(ch), 1, 5); q != 0 && n < 32; q = gm_QueryNext()) {
    if (ai_FindWeaponRecord(q->proto) != 0) {
      ids[n][0] = q->proto;
      ids[n][1] = q->count;
      n++;
    }
  }
  for (i = 0; i < n; i++)
    cm_SendExSellObject(-1, ch->netId, ids[i][0], ids[i][1], ai_TownSlot, 0);
}
/* the port's: what a fight booked, for netsum's fight table, by its party's record until another party takes the
   record (cm_FightOutcome): its winner, the start dialog's loot, each fighter's health carried back, the weapons lost
   and the end's choice and value */
typedef struct CMOUTCOME {
  int set; /* 0: none */
  int party;
  int winner;
  int loot;
  int nHealth;
  int health[2 * 32]; /* netId, the health added */
  int nLost;
  int lost[32]; /* netIds */
  int end;      /* the capture's choice, -1 none */
  int endValue; /* the loot, robbery or bounty the end booked */
} CMOUTCOME;
static unsigned int cm_LossRandom(unsigned int n);
static void cm_FightRest(void);
static CMOUTCOME cm_Outcome = {.party = -1};      /* the fight running here */
static CMOUTCOME cm_Outcomes[CM_PARTY_RECORDS]; /* the fights run here, by their party's record */

/* the port's: the end's outcome as every machine booked it (cm_FightFinish), which the end dialog shows on the members'
   machines: the bookings move the carts' and the stores' goods at once, where the original's dialog listed them before
   its owner's messages moved them */
#define CM_END_GOODS 48
typedef struct CMFIGHTEND {
  int booked;
  int choice;                   /* the capture: the attacker's (cm_MessageBox's n) or the computer's k; -1 none */
  int money;                    /* the robbery's share of the defender's money */
  int nGoods;                   /* the robbery's goods: id, count */
  int goods[CM_END_GOODS][2];
  int nCart;                    /* the carts' goods before the end: id, count, holder (cm_WareHolder) */
  int cart[CM_END_GOODS][3];
} CMFIGHTEND;

/* the port's: the fights built (docs/simulation.md, the fight between machines), each with the state the original
   kept in globals for its one fight. A fight with a scene has a human member playing, who is in one ready party at a
   time (cmscene.c cm_DecideParty), so there are at most MAIN_NET_PLAYERS_MAX at once. The globals hold one fight's
   state at a time (cm_FightSwitch): the one whose code runs, else the one this machine shows */
_Static_assert(CM_FIGHTS == MAIN_NET_PLAYERS_MAX, "a fight for each human player");
typedef struct CMFIGHT {
  CMFIGHTSIM sim;
  CMPARTY rec; /* cm_FightRecord: the party record as the fight opened, its gone characters dropped */
  AICHAR fighters[32];
  CMMEMBERSTATE cuts[CM_FIGHT_MEMBERS];
  AICHAR *sceneChars[32];
  AICHAR *attacker, *defender, *winner;
  unsigned int rng; /* cm_CutRandom's generator (cut_RandomState) while the fight's code runs */
  D3OBJECT *flags[32];
  int nFlags;
  CMBOMB bombs[32];
  CMGRENADE grenades[32];
  float cellScale, defenseFactor;
  int paused, orderTicks, attackerRole, defenderRole;
  unsigned int autoAt[32];
  CMOUTCOME outcome;
  struct D3BGF *boots;
  int *ground; /* its walk map's ground types as built (cm_FightGround) */
  CMFIGHTEND end;
} CMFIGHT;
/* beside the fight slots (0 .. CM_FIGHTS - 1), which every machine fills alike: the fight this machine still shows
   after its end, for its end dialog and outro (cm_FightKeep), and the globals while they hold no fight, the other
   cutscenes' (ai_SceneCharsEntries, ..) */
#define CM_FIGHT_KEPT CM_FIGHTS
#define CM_FIGHT_IDLE (CM_FIGHTS + 1)
/* a fight's state and its scene (D3_FIGHT_SCENE0 + its index) stay in one store; at its end a shown fight's store
   moves from its slot to CM_FIGHT_KEPT, the kept one's to the slot, so that the copies and their actions keep their
   addresses */
static CMFIGHT cm_FightStores[CM_FIGHTS + 2];
_Static_assert(CM_FIGHTS + 1 == D3_FIGHT_SCENES, "a scene for each fight and the kept one");
_Static_assert(CM_FIGHTS == 8, "a store for each slot");
static CMFIGHT *cm_Fights[CM_FIGHTS + 2] = {
    &cm_FightStores[0], &cm_FightStores[1], &cm_FightStores[2], &cm_FightStores[3], &cm_FightStores[4],
    &cm_FightStores[5], &cm_FightStores[6], &cm_FightStores[7], &cm_FightStores[8], &cm_FightStores[9]};
/* 0x930600, the fight copies of the characters in the fight */
AICHAR *cm_FightersTbl = cm_FightStores[CM_FIGHT_IDLE].fighters;
CMMEMBERSTATE *cm_FightCuts = cm_FightStores[CM_FIGHT_IDLE].cuts;
/* View, beside the stores by store and fighter slot: the ware a fighter copy carries (cm_PickUpAction), a scene
   object of each machine's, the original's AICHAR +0x1ac; the copy's body (AI_SCENE); whether the player has it
   selected (AI_SELECTED) */
static D3OBJECT *cm_FightWares[CM_FIGHTS + 2][32];
static CHARACTER *cm_FightScenes[CM_FIGHTS + 2][32];
static unsigned char cm_FightSelected[CM_FIGHTS + 2][32];
static int cm_FightCur = CM_FIGHT_IDLE; /* the fight the globals hold */
static int cm_FightDepth;    /* cm_FightEnter's nesting */
static unsigned int cm_OutsideRng; /* cut_RandomState outside the fights' code */
static int cm_FightNext;     /* the slot the next fight looks for a free one from */
#define CM_AUTOFIGHT_SLOTS 32
static unsigned int cm_AutoFightAt[CM_AUTOFIGHT_SLOTS];

/* the store and slot of the fighter copy c in whichever store it is, 0 for a record that is none */
static int cm_FighterAt(const AICHAR *c, int *k, int *i) {
  uintptr_t at = (uintptr_t)c - (uintptr_t)cm_FightStores, in;

  if ((uintptr_t)c < (uintptr_t)cm_FightStores || at >= sizeof(cm_FightStores))
    return 0;
  *k = (int)(at / sizeof(CMFIGHT));
  in = at % sizeof(CMFIGHT) - offsetof(CMFIGHT, fighters);
  if (in >= sizeof(cm_FightStores[0].fighters))
    return 0;
  *i = (int)(in / sizeof(AICHAR));
  return 1;
}
static D3OBJECT **cm_FightWare(const AICHAR *c) {
  int k, i;

  return cm_FighterAt(c, &k, &i) ? &cm_FightWares[k][i] : 0;
}
CHARACTER **cm_FighterScene(const AICHAR *c) {
  int k, i;

  return cm_FighterAt(c, &k, &i) ? &cm_FightScenes[k][i] : 0;
}
unsigned char *cm_FighterSelected(const AICHAR *c) {
  int k, i;

  return cm_FighterAt(c, &k, &i) ? &cm_FightSelected[k][i] : 0;
}
int cm_FighterCarries(const AICHAR *c) { return *cm_FightWare(c) != 0; }

static void cm_FightStore(CMFIGHT *f, int rng) {
  f->sim = cm_Sim;
  memcpy(f->sceneChars, ai_SceneCharsEntries, sizeof(f->sceneChars));
  f->attacker = cm_FightAttacker;
  f->defender = cm_FightDefender;
  f->winner = cm_FightWinner;
  memcpy(f->flags, cm_FlagObjects, sizeof(f->flags));
  f->nFlags = cm_FlagObjectCount;
  memcpy(f->bombs, cm_Bombs, sizeof(f->bombs));
  memcpy(f->grenades, cm_GrenadesArr, sizeof(f->grenades));
  f->cellScale = cm_CellFightScale;
  f->defenseFactor = cm_DefenseFactor;
  f->paused = cm_FightPaused;
  f->orderTicks = cm_OrderTicksVal;
  f->attackerRole = cm_AttackerRole;
  f->defenderRole = cm_DefenderRole;
  memcpy(f->autoAt, cm_AutoFightAt, sizeof(f->autoAt));
  f->outcome = cm_Outcome;
  f->boots = cm_BootsObject;
  if (rng)
    f->rng = cut_RandomState;
}
static void cm_FightLoad(CMFIGHT *f, int rng) {
  cm_Sim = f->sim;
  memcpy(ai_SceneCharsEntries, f->sceneChars, sizeof(f->sceneChars));
  cm_FightAttacker = f->attacker;
  cm_FightDefender = f->defender;
  cm_FightWinner = f->winner;
  memcpy(cm_FlagObjects, f->flags, sizeof(f->flags));
  cm_FlagObjectCount = f->nFlags;
  memcpy(cm_Bombs, f->bombs, sizeof(f->bombs));
  memcpy(cm_GrenadesArr, f->grenades, sizeof(f->grenades));
  cm_CellFightScale = f->cellScale;
  cm_DefenseFactor = f->defenseFactor;
  cm_FightPaused = f->paused;
  cm_OrderTicksVal = f->orderTicks;
  cm_AttackerRole = f->attackerRole;
  cm_DefenderRole = f->defenderRole;
  memcpy(cm_AutoFightAt, f->autoAt, sizeof(f->autoAt));
  cm_Outcome = f->outcome;
  cm_BootsObject = f->boots;
  cm_FightRecord = &f->rec;
  cm_FightersTbl = f->fighters;
  cm_FightCuts = f->cuts;
  if (rng)
    cut_RandomState = f->rng;
}
/* the globals hold the fight k's state; rng: inside cm_FightEnter, where cut_RandomState is the fight's generator */
static void cm_FightSwitch(int k, int rng) {
  if (k == cm_FightCur)
    return;
  cm_FightStore(cm_Fights[cm_FightCur], rng);
  cm_FightCur = k;
  cm_FightLoad(cm_Fights[k], rng);
}
/* the fight k's code runs: its state and its generator; cm_FightLeave(the result) ends it */
static int cm_FightEnter(int k) {
  int was = cm_FightCur;

  if (cm_FightDepth++ == 0) {
    cm_OutsideRng = cut_RandomState;
    cm_FightSwitch(k, 0);
    cut_RandomState = cm_Fights[k]->rng;
  } else
    cm_FightSwitch(k, 1);
  return was;
}
static void cm_FightLeave(int was) {
  if (--cm_FightDepth == 0) {
    cm_Fights[cm_FightCur]->rng = cut_RandomState;
    cut_RandomState = cm_OutsideRng;
    cm_FightSwitch(was, 0);
  } else
    cm_FightSwitch(was, 1);
}
/* the fight of the party id, -1 none */
static int cm_FightOfParty(int id) {
  int k;

  if (id == -1)
    return -1;
  for (k = 0; k < CM_FIGHTS; k++) {
    const CMFIGHTSIM *s = k == cm_FightCur ? &cm_Sim : &cm_Fights[k]->sim;

    if (s->phase != CM_FIGHT_NONE && s->partyId == id)
      return k;
  }
  return -1;
}
int cm_FightIsShared(int partyId) { return cm_FightOfParty(partyId) != -1; }
static void cm_FightSaveGround(CMFIGHT *f, const D3SM *h) {
  int i;

  f->ground = mem_Alloc(h->size * h->size * (int)sizeof(int), "cm:FightGround");
  for (i = 0; i < h->size * h->size; i++)
    f->ground[i] = h->entries[i].type;
}

static void cm_OutcomeBegin(const CMPARTY *a) {
  memset(&cm_Outcome, 0, sizeof(cm_Outcome));
  cm_Outcome.party = a->id;
  cm_Outcome.winner = -1;
  cm_Outcome.end = -1;
}

static void cm_OutcomeHealth(const AICHAR *c, int added) {
  if (cm_Outcome.party == -1 || cm_Outcome.nHealth == 32)
    return;
  cm_Outcome.health[2 * cm_Outcome.nHealth] = c->netId;
  cm_Outcome.health[2 * cm_Outcome.nHealth + 1] = added;
  cm_Outcome.nHealth++;
}

static void cm_OutcomeDone(void) {
  CMPARTY *p = cm_PartyById(cm_Outcome.party);

  cm_Outcome.set = 1;
  if (p != 0)
    cm_Outcomes[p - cm_Parties_arr] = cm_Outcome;
  cm_Outcome.party = -1;
}

int cm_FightOutcome(int slot, int *head, const int **health, const int **lost) {
  CMOUTCOME *o = &cm_Outcomes[slot];

  if (o->set && cm_Parties_arr[slot].id != -1 && o->party != cm_Parties_arr[slot].id)
    o->set = 0;
  if (!o->set)
    return 0;
  head[0] = o->party;
  head[1] = o->winner;
  head[2] = o->loot;
  head[3] = o->nHealth;
  head[4] = o->nLost;
  head[5] = o->end;
  head[6] = o->endValue;
  *health = o->health;
  *lost = o->lost;
  return 1;
}
/* 0x4cdb80, after a fight, of a character c with the flag 0x20000000: with the chance c->weaponWear in 10 its
   weapons are taken (cm_DiscardWeapons), weaponWear is cleared and the owner of its building (a character of kind 6 /
   7) gets the news 0x1bca naming the weapon; returns 1. Else weaponWear grows by 1, the flag is cleared; returns 0. The
   port's: in place on every machine, the news a notice; the weapon is named before it goes, which the original's
   message left */

char cm_FightWeaponLoss(AICHAR *ch) {
  char buf[0x800];
  char v = 1; /* the value added to weaponWear: 1, or the negated chance */
  char neg;
  AICHAR *c = ch;
  AICHAR *owner;
  AIWEAPON *w;

  if (c != 0 && (c->standing & AI_STANDING_FOUGHT) != 0) {
    neg = c->weaponWear;
    if (cm_LossRandom(10) < (unsigned char)neg) {
      v = -neg;
      if (cm_Outcome.party != -1 && cm_Outcome.nLost < 32)
        cm_Outcome.lost[cm_Outcome.nLost++] = c->netId;
      w = cm_CharWeapon(c);
      cm_DiscardWeapons(c);
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldValues(1, 1, (char *)&c->weaponWear - cm_FieldObject, &v);
      cm_SendFieldDeltas();
      if (ai_BuildingOf(c->workplace) != 0 && ai_BuildingOf(c->workplace)->owner != 0xffff) {
        owner = &ai_Chars[ai_BuildingOf(c->workplace)->owner];
        if (ai_IsHuman(owner) && w->id != 0) {
          txt_Format(buf, TXT_NEV_WAFFE_WEG, w->id * 2 + TXT_OBJ_KEIN_OBJEKT_NAME, c->id, ai_BuildingOf(c->workplace));
          he_Notice(owner->netId, -1, buf, 0, 0x5f2, 0);
        }
      }
      return 1;
    }
    cm_BeginFieldBlock(c, c->netId);
    cm_AddFieldValues(1, 1, (char *)&c->weaponWear - cm_FieldObject, &v);
    cm_SendFieldDeltas();
    cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, 0, AI_STANDING_FOUGHT);
  }
  return 0;
}
/* 0x4cdcf0, the fighting strength of the character c: its health ratio times its skill 3 times a factor of the
   weapon it carries (cm_CharWeapon's item: 0x158 1.0, 0x154 0.5, 0x156 / 0x16e / 0x172 0.8, 0x174 / 0x176 0.9,
   0x15e / 0x160 0.7, another 0.3; none 0.5) */

float cm_FightStrength(AICHAR *c) {
  float f = 0.5f;
  float skill;
  AIWEAPON *w;

  skill = gm_GetSkill(c, 3);
  w = cm_CharWeapon(c);
  if (w != 0) {
    switch (w->id) {
    case ob_GROSSSCHWERT:
      f = 1.0f;
      break;
    case ob_DOLCH:
      f = 0.5f;
      break;
    case ob_RAPIER:
    case ob_GIFTDOLCH:
    case ob_SCHATTENDOLCH:
      f = 0.8f;
      break;
    case ob_BOMBE:
    case ob_TOPFGRANATE:
      f = 0.9f;
      break;
    case ob_PISTOLE:
    case ob_ARMBRUST:
      f = 0.7f;
      break;
    default:
      f = 0.3f;
    }
  }
  return gm_HealthRatio(c) * skill * f;
}
/* 0x4cde20, puts the weapon the character c carries (cm_CharWeapon) into its scene character's right hand as the
   model "ob_<GOOD NAME>" (unless it holds that already); without a weapon the hand is emptied */

void cm_UpdateHandObject(AICHAR *ch) {
  char buf[0x80];
  AICHAR *c = ch;
  AIWEAPON *w;
  const AIOBJPROTO *g;

  w = cm_CharWeapon(ch);
  if (w != 0 && w->id != 0) {
    g = &ai_ObjProtos[w->id];
    if (AI_SCENE(c) == 0)
      return;
    sprintf(buf, "ob_%s", gm_UpperName(g->name));
    if (AI_SCENE(c)->rightHand != 0 &&
        strcmpi(AI_SCENE(c)->rightHand->name, buf) == 0)
      return;
    if (AI_SCENE(c)->rightHand != 0)
      ch_SetHandObject(AI_SCENE(c), 2, 0);
    ch_SetHandObject(AI_SCENE(c), 2, buf);
    return;
  }
  if (AI_SCENE(c) != 0 && AI_SCENE(c)->rightHand != 0)
    ch_SetHandObject(AI_SCENE(c), 2, 0);
}
/* 0x4cdf00, the record of the character c in the 16 records (0x2c bytes, id at +0) of rec + 0x94, else a free one
   (id -1), 0: none */

CMFIGHTORDER *cm_FightOrderSlot(CMMEMBERSTATE *rec, AICHAR *c) {
  CMMEMBERSTATE *r = rec;
  int id = c->netId;
  int i;

  for (i = 0; i < 16; i++) {
    if (r->entries[i].charId == id)
      return &r->entries[i];
  }
  for (i = 0; i < 16; i++) {
    if (r->entries[i].charId == -1) {
      memset(&r->entries[i], 0, sizeof(CMFIGHTORDER));
      r->entries[i].charId = c->netId;
      r->entries[i].state = 0;
      return &r->entries[i];
    }
  }
  return 0;
}
/* 0x4cdf80, the entry (CMFIGHTORDER) of the character c in the first cm_FightRecord[0x30] member states
   (cm_FightCuts), 0: none */

CMFIGHTORDER *cm_FighterOrder(AICHAR *c) {
  int n = cm_FightRecord->used;
  CMMEMBERSTATE *r;
  int i, j;

  for (i = 0; i < n; i++) {
    r = &cm_FightCuts[i];
    for (j = 0; j < 16; j++) {
      if (r->entries[j].charId == (int)c->netId)
        return &r->entries[j];
    }
  }
  return 0;
}
/* 0x4cdfe0, 1 when the cell (x, y) of the height map d3_DefaultScene->hmap is inside and passable */

int cm_CellUsable(int x, int y) {
  D3SM *g = d3_DefaultScene->hmap;
  int w = g->size;
  int type;

  if (x > w || x < 0 || y < 0 || y > w || x >= w || y >= w)
    return 0;
  type = g->entries[w * y + x].type;
  if (type == 0 || type == 0xd)
    return 0;
  return 1;
}
/* 0x4ce040, the nearest usable cell (cm_CellUsable) of the current scene's height map around the cell (a, b), in
   diamonds of the distance d = 0 .. 0x3f, rows top to bottom: *ox, *oy, returns 1; 0: none */

int cm_FindNearCell(int a, int b, int *ox, int *oy) {
  D3SM *hmap = d3_DefaultScene->hmap;
  int d, y, x, k, ylo, yhi, xlo, xhi;

  for (d = 0; d < 0x40; d++) {
    yhi = hmap->size - 1 < b + d ? hmap->size - 1 : b + d;
    ylo = b - d < 0 ? 0 : b - d;
    for (y = ylo; y <= yhi; y++) {
      k = d - abs(b - y);
      xhi = hmap->size - 1 < k + a ? hmap->size - 1 : k + a;
      xlo = a - k < 0 ? 0 : a - k;
      for (x = xlo; x <= xhi; x++) {
        if (cm_CellUsable(x, y) != 0) {
          *ox = x;
          *oy = y;
          return 1;
        }
      }
    }
  }
  return 0;
}
/* 0x4ce130, the fighter (an AICHAR, 0x21c bytes) with the netId id among the 32 of cm_FightersTbl, 0 when none */

struct AICHAR *cm_FindFighter(int id) {
  int i = 0;
  AICHAR *p;

  for (p = cm_FightersTbl; (intptr_t)&p->netId < (intptr_t)&cm_FightersTbl[32].netId;
       p++) {
    if (p->id != 0xffff && (int)p->netId == id)
      return &cm_FightersTbl[i];
    i++;
  }
  return 0;
}
/* 0x4ce170, the select bits of the fighter c: 0x800 when its side leader (bld in a fight) is the character idx,
   or when gm_AllowAll is set */

int ai_LedSelectBits(int idx, AICHAR *c) {
  int r = 0;

  if (cm_SideOf(c) == &ai_Chars[idx])
    r = 0x800;
  if (gm_AllowAll != 0)
    r = 0x800;
  return r;
}
/* 0x4ce1b0, the distance of the character c's model to the object o (x / z) */

float cm_CharObjDistXZ(AICHAR *c, D3OBJECT *o) {
  D3VECTOR4 v, d;

  v.x = o->pos.x;
  v.z = o->pos.z;
  d.x = AI_SCENE(c)->obj->pos.x;
  d.z = AI_SCENE(c)->obj->pos.z;
  d.x = v.x - d.x;
  d.z = v.z - d.z;
  return (float)sqrt(d.z * d.z + d.x * d.x);
}
/* 0x4ce200, the distance in the x / z plane of the character c's body to the vertex of cell (x, y) (the frame holds two 16-byte vectors) */

float cm_CharCellDistXZ(AICHAR *c, int x, int y) {
  D3VECTOR4 v, d;
  D3VECTOR b;

  d3sm_GetVertex(d3_DefaultScene->hmap, x, y, &v.v);
  v.y = 0;
  b.x = AI_SCENE(c)->obj->pos.x;
  b.z = AI_SCENE(c)->obj->pos.z;
  d.x = v.x - b.x;
  d.z = v.z - b.z;
  return (float)sqrt(d.z * d.z + d.x * d.x);
}
/* 0x4ce270, 1 when the two fighters are on different sides: the original compared the pointers its fighter copies
   held at +0x16c, the sides' leaders (sideId) */

int cm_OtherSide(AICHAR *a, AICHAR *b) { return a->sideId != b->sideId; }

/* the original's display shows the shadow dagger's holder to the other side only while a living fighter of another
   building stands this close (0x4cf000) */
#define CM_SHADOW_REACH 100.0f

/* the port's: whether the fighter c, holding the shadow dagger, is hidden from the other side: its scent confuses the
   thief's opponents so that they cannot find him unless one stands close by (the dagger's text in Text_E_Objekte).
   The original hid his model in the display by each machine's viewer (cm_UpdateSceneChars) and the fight read the
   model; here it follows from the bodies' positions, alike on every machine */
int cm_Unseen(AICHAR *c) {
  AICHAR *d;
  int i;

  if (c->lifeState == 0 || cm_CharWeapon(c)->id != ob_SCHATTENDOLCH)
    return 0;
  for (i = 0; i < 32; i++) {
    d = ai_SceneCharsEntries[i];
    if (d != 0 && cm_OtherSide(c, d) != 0 && d->lifeState != 0 &&
        cm_CharObjDistXZ(c, AI_SCENE(d)->obj) < CM_SHADOW_REACH)
      return 0;
  }
  return 1;
}
/* the port's: whether the fighter c left the fight, his cheer at the escape having hidden him (cm_CheerAction,
   ch_SetVisible). The original read his model's type (1: hidden), which the shadow dagger's display sets too */
int cm_Gone(AICHAR *c) { return ch_Flag(AI_SCENE(c), CH_HIDDEN); }
/* 0x4ce290, a bomb object "ob_BOMBE" at the position p in a free slot of the 32 (object, time) of cm_Bombs. The
   port's time is the fight's clock (cm_Sim.clock), where the original took d3_Time: each machine's own clock, which
   the steps a poll owes run behind */

CMBOMB *cm_LayBomb(D3VECTOR *p) {
  D3VECTOR rot;
  int i;
  CMBOMB *b;

  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  for (i = 0; i < 32; i++) {
    if (cm_Bombs[i].obj == 0) {
      b = &cm_Bombs[i];
      b->obj = d3_CreateObject(0, p, &rot, "ob_BOMBE");
      cm_Bombs[i].time = cm_Sim.clock;
      return b;
    }
  }
  return 0;
}
/* 0x4ce300, updates the bombs of cm_Bombs: a bomb older than 0x15e ticks explodes (the sound "Explosion_s", smoke,
   earth and explosion effects at its position) and hurts every scene character within 170.0 by a random weapon damage
   (0x174) scaled by its life value and the distance; returns the number of used slots */

int cm_UpdateBombs(void) {
  int cnt;
  AIWEAPON *w;
  CMBOMB *rec;
  AICHAR *c;
  CHARACTER *ch;
  D3OBJECT *bo;
  /* clang-format off */
  struct { union { struct { float x, y, z; }; D3VECTOR v; }; int w; } a, b;   /* @original the pad word is an int: its 0 stores use the cached zero register */
  /* clang-format on */
  D3COLOR col;
  float dist;
  int i, j, t, amt;

  cnt = 0;
  w = ai_FindWeaponRecord(ob_BOMBE);
  for (i = 0; i < 32; i++) {
    rec = &cm_Bombs[i];
    if (rec->obj == 0)
      continue;
    cnt++;
    if (cm_Sim.clock <= rec->time + 0x15e)
      continue;
    a.x = -243.0f;
    a.y = -90.0f;
    a.z = 190.0f;
    a.w = 0;
    b.x = -50.0f;
    b.y = 0.0f;
    b.z = 38.0f;
    b.w = 0;
    cm_FightSample(cm_BombSounds, "Explosion_s", 1, 0x3f, 0x7f, 0, 0);
    col.r = 0xc0;
    col.g = 0xc0;
    col.b = 0xc0;
    col.a = 0x3f;
    a.x = rec->obj->pos.x;
    a.y = rec->obj->pos.y;
    a.z = rec->obj->pos.z;
    d3t_CreateSmoke(0, &a.v, 0x1e, 15.0f, 50.0f, 100.0f, 150.0f, 140.0f, 35.0f,
                    &b.v, 0x190, 6, col);
    d3t_CreateEarth(0, &a.v, 0x1e, 5.0f, 2.5f, 1.0f, 3.0f, -3.0f, 4.0f, 7.0f,
                    8.0f, col);
    d3t_CreateExplosion(0, &a.v, 0x1e, 120.0f, 80.0f, 20.0f, 60.0f, 0x3c);
    for (j = 0; j < 32; j++) {
      if (ai_SceneCharsEntries[j] == 0)
        continue;
      ch = AI_SCENE(ai_SceneCharsEntries[j]);
      c = ai_SceneCharsEntries[j];
      if (c->lifeState == 0)
        continue;
      bo = rec->obj;
      a.x = bo->pos.x - ch->obj->pos.x;
      a.y = bo->pos.y - ch->obj->pos.y;
      a.z = bo->pos.z - ch->obj->pos.z;
      dist = (float)sqrt(a.z * a.z + a.y * a.y + a.x * a.x);
      if (dist < 170.0f) {
        t = (int)((cm_CutRandom(w->dmgMax - w->dmgMin) + w->dmgMin) *
                  (c->vitality * 0.01));
        amt = (int)(t * (1.0 - dist * 0.0058823530562222f));
        ai_SceneCharsEntries[j]->healthOffset -= amt;
        if (cm_SideOf(ai_SceneCharsEntries[j]) == cm_FightAttacker)
          cm_ShowDamage(ai_SceneCharsEntries[j], amt, 1);
        else
          cm_ShowDamage(ai_SceneCharsEntries[j], amt, 2);
        if (cm_CheckDeath(c) == 0)
          ch_QueueAnim(ch, "kampf/bauch_greifen", 1);
      }
    }
    d3if_Delete(rec->obj);
    rec->obj = 0;
  }
  return cnt;
}
/* 0x4ce5d0, throws a bomb: the first free slot of cm_GrenadesArr gets the object "ob_BOMBE" at p (60.0 higher) and a
   4-key path animation (up to half way + 50.0, then down) to the vertex of the cell (x, y); 0 when all 32 are used */

CMGRENADE *cm_ThrowGrenade(D3VECTOR *p, int x, int y) {
  D3ANIMKEY keys[4];
  D3VECTOR4 mid;
  D3VECTOR4 pos;
  D3VECTOR rot;
  D3ANIMFLAGS af;
  D3VECTOR4 d;
  struct D3SM *g;
  int i;

  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  g = d3_DefaultScene->hmap;
  for (i = 0; i < 32; i++) {
    if (cm_GrenadesArr[i].obj != 0)
      continue;
    pos.x = p->x;
    pos.y = p->y + 60.0;
    pos.z = p->z;
    cm_GrenadesArr[i].obj = d3_CreateObject(0, &pos.v, &rot, "ob_BOMBE");
    cm_GrenadesArr[i].obj->objectFlags |= D3OF_SHADOWCASTER;
    d3sm_GetVertex(g, x, y, &d.v);
    d.x -= p->x;
    d.y -= p->y;
    d.z -= p->z;
    memset(keys, 0, sizeof(keys));
    mid.x = d.x * 0.5;
    mid.y = d.y * 0.5;
    mid.z = d.z * 0.5;
    mid.y += 50.0;
    D3_ZERO(&af, sizeof(af));
    af.b[1] |= 0x14;
    af.b[8] |= 2;
    af.b[1] |= 8;
    keys[1].pos.x = mid.x;
    keys[1].pos.y = mid.y;
    keys[1].pos.z = mid.z;
    keys[1].rot.x = 3.1415927f;
    keys[1].rot.y = 3.1415927f;
    keys[1].rot.z = 3.1415927f;
    d.y -= 60.0;
    keys[2].pos.x = d.x;
    keys[2].pos.y = d.y;
    keys[2].pos.z = d.z;
    keys[2].rot.x = 3.1415927f;
    keys[2].rot.y = 3.1415927f;
    keys[2].rot.z = 3.1415927f;
    keys[3].pos.x = d.x;
    keys[3].pos.y = d.y;
    keys[3].pos.z = d.z;
    keys[3].rot.x = 3.1415927f;
    keys[3].rot.y = 3.1415927f;
    keys[3].rot.z = 3.1415927f;
    keys[0].time = 0x12;
    keys[1].time = 0x12;
    keys[2].time = 1;
    cm_GrenadesArr[i].anim = d3anim_CreatePath(cm_GrenadesArr[i].obj, af, 4, keys);
    cm_GrenadesArr[i].x = x;
    cm_GrenadesArr[i].y = y;
    return &cm_GrenadesArr[i];
  }
  return 0;
}
/* 0x4ce830, updates the thrown bombs of cm_GrenadesArr: one whose path has ended (flag 0x20 of D3PATH.flags.b[1]) explodes
   (smoke, earth and explosion effects at its position), lowers the terrain at its cell by 5 and clears the cell's
   type there (the map rebuilt), sounds "Explosion_s" and hurts every scene character within 100.0 of the cell's
   vertex by a random weapon damage (0x176) scaled by its life value and the distance; returns the number of used
   slots */

int cm_UpdateGrenades(void) {
  int cnt, k;
  AIWEAPON *w;
  struct D3SM *g;
  CMGRENADE *rec;
  AICHAR *c;
  CHARACTER *ch;
  /* clang-format off */
  struct { union { struct { float x, y, z; }; D3VECTOR v; }; int w; } a, b;   /* @original the pad word is an int: its 0 stores use the cached zero register */
  /* clang-format on */
  D3COLOR col;
  float dist;
  int i, j, t, amt;

  g = d3_DefaultScene->hmap;
  cnt = 0;
  w = ai_FindWeaponRecord(ob_TOPFGRANATE);
  for (i = 0; i < 32; i++) {
    rec = &cm_GrenadesArr[i];
    if (rec->obj == 0)
      continue;
    cnt++;
    if (!(rec->anim->flags.b[1] & 0x20))
      continue;
    a.x = -243.0f;
    a.y = -90.0f;
    a.z = 190.0f;
    a.w = 0;
    b.x = -50.0f;
    b.y = 0.0f;
    b.z = 38.0f;
    b.w = 0;
    col.r = 0xc0;
    col.g = 0xc0;
    col.b = 0xc0;
    col.a = 0x3f;
    a.x = rec->obj->pos.x;
    a.y = rec->obj->pos.y;
    a.z = rec->obj->pos.z;
    d3t_CreateSmoke(0, &a.v, 0x1e, 15.0f, 50.0f, 100.0f, 150.0f, 140.0f, 35.0f,
                    &b.v, 0x190, 6, col);
    d3t_CreateEarth(0, &a.v, 0x1e, 5.0f, 2.5f, 1.0f, 3.0f, -3.0f, 4.0f, 7.0f,
                    8.0f, col);
    d3t_CreateExplosion(0, &a.v, 0x1e, 70.0f, 50.0f, 20.0f, 60.0f, 0x3c);
    /* @original 0x4ce830 indexed the floor map (64 points a side) with the walk map's cell (128 a side), past the
       floor's end once the cell lies beyond its half: the port scales the cell to the floor's, so that the crater
       is where the bomb fell */
    k = rec->x * d3_Terrain->size / g->size + rec->y * d3_Terrain->size / g->size * d3_Terrain->size;
    if (d3_Terrain->types[k] != 0) {
      d3_Terrain->height[k] -= 5;
      d3_Terrain->types[k] = 0;
      d3fl_MakeDivide(d3_Terrain);
      d3fl_MakeLight(d3_Terrain);
    }
    cm_FightSample(cm_BombSounds, "Explosion_s", 1, 0x3f, 0x7f, 0, 0);
    for (j = 0; j < 32; j++) {
      if (ai_SceneCharsEntries[j] == 0)
        continue;
      ch = AI_SCENE(ai_SceneCharsEntries[j]);
      c = ai_SceneCharsEntries[j];
      if (c->lifeState == 0)
        continue;
      d3sm_GetVertex(g, rec->x, rec->y, &a.v);
      a.x -= ch->obj->pos.x;
      a.y -= ch->obj->pos.y;
      a.z -= ch->obj->pos.z;
      dist = (float)sqrt(a.z * a.z + a.y * a.y + a.x * a.x);
      if (dist < 100.0f) {
        t = (int)((cm_CutRandom(w->dmgMax - w->dmgMin) + w->dmgMin) *
                  (c->vitality * 0.01));
        amt = (int)(t * (1.0 - dist * 0.01f));
        ai_SceneCharsEntries[j]->healthOffset -= amt;
        if (cm_SideOf(ai_SceneCharsEntries[j]) == cm_FightAttacker)
          cm_ShowDamage(ai_SceneCharsEntries[j], amt, 1);
        else
          cm_ShowDamage(ai_SceneCharsEntries[j], amt, 2);
        if (cm_CheckDeath(c) == 0)
          ch_QueueAnim(ch, "kampf/arm_greifen", 1);
      }
    }
    d3if_Delete(rec->obj);
    rec->obj = 0;
  }
  return cnt;
}
/* 0x4ceb70, the game record the object c stands for (its owner) */

void *cm_ObjectOwner(D3OBJECT *c) { return c->owner; }

/* the port's: the holder the fight gave the good q (a pick-up, a carrier's death), else its AIOBJ.belongsTo. The
   original wrote AIOBJ.belongsTo in place, on the fight's machines alone and partly in an animation's callback, so
   the machines that do not run the fight kept the old holder until the goods moved on. The fight's outcome reaches
   every machine by the sale of the end dialog (cm_FightEndDialog) */
static int cm_WareHolder(const AIOBJ *q) {
  int i;

  for (i = 0; i < cm_Sim.nWares; i++) {
    if (cm_Sim.wares[i].objId == q->objId)
      return cm_Sim.wares[i].holder;
  }
  return q->belongsTo;
}

static void cm_SetWareHolder(const AIOBJ *q, int holder) {
  int i;

  for (i = 0; i < cm_Sim.nWares && cm_Sim.wares[i].objId != q->objId; i++)
    ;
  if (i == CM_FIGHT_WARES)
    return;
  if (i == cm_Sim.nWares)
    cm_Sim.nWares++;
  cm_Sim.wares[i].objId = q->objId;
  cm_Sim.wares[i].holder = holder;
}
/* 0x4ceb80, waits for the event id to end, then stops it */

/* the party whose fight's intro plays (cm_FightIntro), -1 none */
static int cm_IntroOf = -1;

void cm_WaitEventStop(int id) {
  EVTSCRIPT *e;

  if (cm_SkipEvents != 0)
    return;
  if (sv_RunFrame(0, 0x7d6c6) != 0) {
    do {
      if (dm_L.rup != 0 || dii_Last != 0)
        break;
      /* the port's: the fight's start dialog is over on every machine (its time ran out or all answered) */
      if (cm_IntroOf != -1 && !cm_FightAsking(cm_IntroOf, CM_FIGHT_PHASE_START))
        break;
      if (evt_FindById(id) == 0)
        return;
    } while (sv_RunFrame(0, 0x7d6c6) != 0);
  }
  e = evt_FindById(id);
  if (e != 0)
    evt_Stop(e);
  di_ClearButtons();
}
/* 0x4cec00, closes the 32 windows of cm_CharInfoWindows */

void cm_CloseCharInfoWins(void) {
  int *p;

  for (p = cm_CharInfoWindows; (int)p < (int)(cm_CharInfoWindows + 0x20); p++) {
    if (*p != -1) {
      d2_RemoveWindow(*p);
      *p = -1;
    }
  }
}
/* 0x4cec30, the info window of the character c: a window 16 pixels around the screen box of its body (at least 110
   wide; pictures 0x7b0 / 0x7b1 in its corners) with the value bar of skill 3 and the health slider (0..100), in a free
   slot of cm_CharInfoWindows; first the record of c in a (cm_FightOrderSlot) is looked up or taken */

void cm_OpenCharInfoWin(CMMEMBERSTATE *a, AICHAR *c) {
  D3RECT r;
  int x0, y0, w, h, i, hp, bar;

  if (d3if_ScreenBox(AI_SCENE(c)->obj, &r) == 0)
    return;
  x0 = r.left - 0x10;
  y0 = r.top - 0x10;
  w = r.right - r.left + 0x20;
  if (w <= 0x6e)
    w = 0x6e;
  h = r.bottom - r.top + 0x20;
  for (i = 0; i < 0x20; i++) {
    if (cm_CharInfoWindows[i] != -1)
      continue;
    cm_FightOrderSlot(a, c);
    cm_CharInfoWindows[i] = d2_CreateWindow(x0, y0, w, h, 0x10);
    d2_WinOpenPic(0, 0, 0x7b0, d2_LastWindow);
    d2_WinOpenPic(w - 0x18, 0, 0x7b1, d2_LastWindow);
    d2_WinsTbl[d2_LastWindow].font = 0x54;
    sv_ValueBar(4, 4, gm_SkillPoints(c, 3), 0x4df);
    hp = (int)(gm_HealthRatio(c) * 100.0);
    bar = d2_WinOpenSlider(0, 0xe, 0x40, 0, 0x64, 0x75, 0x442, d2_LastWindow);
    d2_SetObjValue(bar, 0, 0x64, hp);
    return;
  }
}
/* 0x4ced80, refreshes the character info windows: closes them, then opens one for every selected fighter (a: the
   fight record the cut entries go to) */

void cm_UpdateCharInfoWins(CMMEMBERSTATE *a) {
  AICHAR *p;

  cm_CloseCharInfoWins();
  for (p = cm_FightersTbl; (intptr_t)p < (intptr_t)&cm_FightersTbl[32]; p++) {
    if (AI_SELECTED(p) != 0)
      cm_OpenCharInfoWin(a, p);
  }
}
/* 0x4cedc0, shows the damage v over the character c as a floating number (v relative to its life value vitality, in
   percent) in a free slot of the 16 of cm_DamagePops_arr (kind 1 / 2 drawn with signs, else plain) */

void cm_ShowDamage(AICHAR *c, int v, int kind) {
  int i;

  if (!cm_Sim.shown)
    return;
  for (i = 0; i < 16; i++) {
    if (cm_DamagePops_arr[i].v != 0)
      continue;
    cm_DamagePops_arr[i].v = (int)((double)v / (c->vitality * 0.01));
    cm_DamagePops_arr[i].c = c;
    cm_DamagePops_arr[i].t = 64.0f;
    cm_DamagePops_arr[i].kind = kind;
    return;
  }
}
/* 0x4cee20, shows / moves the damage numbers of cm_ShowDamage over their characters (created on first show, kind 1 /
   2 between sign glyphs); each rises half a pixel a step and is removed after 128 steps; a character off screen hides
   its number and ends the pass */

void cm_UpdateDamagePops(void) {
  char buf[0x40];
  D3RECT box;
  int i, x, y0;
  AICHAR *c;

  for (i = 0; i < 16; i++) {
    if (cm_DamagePops_arr[i].v == 0)
      continue;
    c = cm_DamagePops_arr[i].c;
    if (d3if_ScreenBox(AI_SCENE(c)->obj, &box) == 0) {
      if (cm_DamagePops_arr[i].h != -1)
        d2_EnableObject(cm_DamagePops_arr[i].h, 0);
      return;
    }
    x = box.left + 0x10;
    y0 = box.top - 0x30;
    if (cm_DamagePops_arr[i].h == -1) {
      if (cm_DamagePops_arr[i].kind == 1)
        sprintf(buf, "%c-%i%c", 0x5c, cm_DamagePops_arr[i].v, 0x5d);
      else if (cm_DamagePops_arr[i].kind == 2)
        sprintf(buf, "%c-%i%c", 0x5e, cm_DamagePops_arr[i].v, 0x5f);
      else
        sprintf(buf, "-%i", cm_DamagePops_arr[i].v);
      cm_DamagePops_arr[i].h =
          d2_CreateScreenText(x, (int)(y0 + cm_DamagePops_arr[i].t), buf);
    } else
      d2_MoveObj(x, (int)(y0 + cm_DamagePops_arr[i].t), cm_DamagePops_arr[i].h);
    if (cm_DamagePops_arr[i].h != -1)
      d2_EnableObject(cm_DamagePops_arr[i].h, 1);
    cm_DamagePops_arr[i].t = (float)(cm_DamagePops_arr[i].t - 0.5);
    if (cm_DamagePops_arr[i].t <= 0.0f) {
      d2_RemoveObj(cm_DamagePops_arr[i].h);
      cm_DamagePops_arr[i].v = 0;
      cm_DamagePops_arr[i].h = -1;
      cm_DamagePops_arr[i].c = 0;
    }
  }
}
/* 0x4cef80, clears the 16 damage numbers of cm_DamagePops_arr (no screen text, no value, no character) */

void cm_InitDamagePops(void) {
  int i;

  for (i = 0; i < 16; i++) {
    cm_DamagePops_arr[i].h = -1;
    cm_DamagePops_arr[i].v = 0;
    cm_DamagePops_arr[i].c = 0;
  }
}
/* 0x4cefa0, removes all damage numbers of cm_DamagePops_arr (their screen texts too) */

void cm_ClearDamagePops(void) {
  int i;

  for (i = 0; i < 16; i++) {
    if (cm_DamagePops_arr[i].h != -1)
      d2_RemoveObj(cm_DamagePops_arr[i].h);
    cm_DamagePops_arr[i].h = -1;
    cm_DamagePops_arr[i].v = 0;
    cm_DamagePops_arr[i].c = 0;
  }
}
/* 0x4cefe0, closes the fight view (cm_FightView) and marks it closed (-1) */

void cm_CloseFightView(void) {
  if (cm_FightView != -1) {
    d2_CloseView(cm_FightView);
    cm_FightView = -1;
  }
}
/* the ticks between two poison steps (cm_PoisonStep): the original's 0x15e */
#define CM_POISON_TICKS 0x15e

/* 0x4cf000's poison, the port's per tick of the fight's simulation (cm_FightTick), on every machine:
   every CM_POISON_TICKS ticks a character whose lifeState is 2..4 loses one point and the damage of weapon 0x16e (the
   poison, reasoned) is taken (lifeState 1 is reset to 100). The original tested d3_Time in the fight loop's frames on
   the fight owner's machine, which sent the damage (message 0x52): a frame that took several ticks skipped the poison,
   and its draw moved the owner's fight generator alone */
static void cm_PoisonStep(void) {
  AICHAR *c;
  AIWEAPON *w;
  int i, dmg;
  unsigned int n;
  unsigned char b;

  if (cm_Sim.clock % CM_POISON_TICKS != 0)
    return;
  for (i = 0; i < 32; i++) {
    c = ai_SceneCharsEntries[i];
    if (c == 0)
      continue;
    b = c->lifeState;
    if (b > 4 || b <= 0)
      continue;
    b--;
    c->lifeState = b;
    if (b == 1)
      c->lifeState = 100;
    else {
      w = ai_FindWeaponRecord(ob_GIFTDOLCH);
      n = cm_CutRandom(w->dmgMax - w->dmgMin) + w->dmgMin;
      dmg = (int)(n * c->vitality * 0.01);
      cm_ShowDamage(c, dmg, 0);
      c->healthOffset -= dmg;
    }
  }
}
/* 0x4cf000's turn, the port's per tick (cm_FightTick): a fighter in cutscene state 2 turns towards its partner by a
   quarter of the angle left. The original turned once per frame of the fight loop, so the fighters turned at the
   frame rate's speed */
static void cm_TurnFighters(void) {
  AICHAR *c, *o;
  CMFIGHTORDER *e;
  CHARACTER *g;
  D3OBJECT *body;
  float ang;
  int i;

  for (i = 0; i < 32; i++) {
    c = ai_SceneCharsEntries[i];
    if (c == 0)
      continue;
    e = cm_FighterOrder(c);
    if (e != 0 && e->state == 2 && e->turn != 0) {
      o = cm_FindFighter(e->stateArg);
      if (o != 0) {
        if (d3_VecEqual(&AI_SCENE(c)->obj->pos, &AI_SCENE(o)->obj->pos, 10.0f) == 0) {
          ang = d3_YawTo(AI_SCENE(c)->obj, &AI_SCENE(o)->obj->pos);
          g = AI_SCENE(c);
          if (g->actions == 0 ||
              (g->actions->type != 0x2d && g->actions->type != 0x3a)) {
            if (fabs(ang) > 0.08) {
              ang *= 0.25;
              body = g->obj;
              d3_SetObjectRotXYZ(body, body->rotation.x, body->rotation.y + ang,
                                 body->rotation.z);
            }
          }
        }
      }
    }
  }
}
/* 0x4cf000, the update of the scene characters (ai_SceneCharsEntries) in the fight loop's frames: a character
   holding weapon 0x172 is shown to the others only near them (faded by the distance to the nearest one in another
   building, rest 255) or half-transparent when cm_CutChar sees it (0x800); ends with the damage numbers. The port's:
   the poison and the fighters' turn run per tick (cm_PoisonStep, cm_TurnFighters by cm_FightTick). The holder's
   hiding here is the drawing alone, by this machine's viewer; the fight finds him by cm_Unseen. A holder gone from
   the fight stays hidden (the original showed him again) */

void cm_UpdateSceneChars(void) {
  AICHAR *c, *d;
  AIWEAPON *w;
  D3TEXFLAGS col;
  int i, j, fl, found;
  float best, dist;

  for (i = 0; i < 32; i++) {
    c = ai_SceneCharsEntries[i];
    if (c == 0)
      continue;
    w = cm_CharWeapon(c);
    if (w != 0 && w->id == ob_SCHATTENDOLCH && !cm_Gone(c)) {
      fl = 0;
      if (cm_CutChar != 0)
        fl = ai_LedSelectBits(cm_CutChar->id, c);
      if (fl & 0x800) {
        col.all = 0;
        col.b[2] = 0;
        col.b[0] = 0x80;
        d3if_ShowTree(AI_SCENE(c)->obj, 1);
        AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B &= ~D3OF_VERTEXCOLORS;
        d3_SetObjectAlpha(AI_SCENE(c)->obj, AI_SCENE(c)->obj->info, col);
        AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B |= D3OF_VERTEXCOLORS;
      } else {
        best = 999999.0f;
        found = 0;
        for (j = 0; j < 32; j++) {
          d = ai_SceneCharsEntries[j];
          if (d != 0 && cm_OtherSide(c, d) != 0 && d->lifeState != 0) {
            dist = cm_CharObjDistXZ(c, AI_SCENE(d)->obj);
            if (dist < 100.0f) {
              found = 1;
              if (dist < best)
                best = dist;
            }
          }
        }
        d3if_ShowTree(AI_SCENE(c)->obj, found);
        if (found != 0) {
          col.all = 0;
          col.b[2] = 0;
          col.b[0] = (unsigned char)(int)(255.0f - 255.0f * (best * 0.01f));
          AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B &= ~D3OF_VERTEXCOLORS;
          d3_SetObjectAlpha(AI_SCENE(c)->obj, AI_SCENE(c)->obj->info, col);
          AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B |= D3OF_VERTEXCOLORS;
        }
      }
    }
  }
  cm_UpdateDamagePops();
}
/* 0x4cf370, draws the scroll arrows (sprite ids 0 .. 7 of the sheet d2_GetPic(0x52c)): the mouse hit tests and
   whether the camera's preset views d3_pCamera->views[1] .. [4] are set (their position not d3_Origin) pick the
   pressed (2) or the free (1) look; the top and bottom arrows sit 75 screen units in from the edge (the top one's
   sprite 30 units tall) */

void cm_DrawScrollArrows(void) {
  int up = 0, e = 0, a = 0, b = 0;
  void *t;

  t = d2_GetPic(0x52c);
  if (sv_BorderViewX == -1) {
    up = 1;
    if (d3_VecEqual(&d3_pCamera->views[4].pos, &d3_Origin.v, 0.2f) == 0)
      up = 2;
  } else if (sv_BorderViewX == 1) {
    e = 1;
    if (d3_VecEqual(&d3_pCamera->views[3].pos, &d3_Origin.v, 0.2f) == 0)
      e = 2;
  } else if (sv_BorderViewX == 0) {
    if (d3_VecEqual(&d3_pCamera->views[3].pos, &d3_Origin.v, 0.2f) == 0)
      e = 1;
    if (d3_VecEqual(&d3_pCamera->views[4].pos, &d3_Origin.v, 0.2f) == 0)
      up = 1;
  }
  if (sv_BorderViewY == -1) {
    a = 1;
    if (d3_VecEqual(&d3_pCamera->views[1].pos, &d3_Origin.v, 0.2f) == 0)
      a = 2;
  } else if (sv_BorderViewY == 1) {
    b = 1;
    if (d3_VecEqual(&d3_pCamera->views[2].pos, &d3_Origin.v, 0.2f) == 0)
      b = 2;
  } else if (sv_BorderViewY == 0) {
    if (d3_VecEqual(&d3_pCamera->views[1].pos, &d3_Origin.v, 0.2f) == 0)
      a = 1;
    if (d3_VecEqual(&d3_pCamera->views[2].pos, &d3_Origin.v, 0.2f) == 0)
      b = 1;
  }
  d2_SetClipRect(0, 0, d2_ScreenSurf->w, d2_ScreenSurf->h);
  if (a == 2)
    d2_DrawShape(d2_ScreenWidth / 2 - 0x14, (int)(d2_ScreenScale * 525.0f - 30.0f),
                 d2_ScreenSurf, t, 0);
  else if (a == 1)
    d2_DrawShape(d2_ScreenWidth / 2 - 0x14, (int)(d2_ScreenScale * 525.0f - 30.0f),
                 d2_ScreenSurf, t, a);
  if (e == 2)
    d2_DrawShape(8, d2_ScreenHVar / 2 + 0x14, d2_ScreenSurf, t, e);
  else if (e == 1)
    d2_DrawShape(8, d2_ScreenHVar / 2 + 0x14, d2_ScreenSurf, t, 3);
  if (up == 2)
    d2_DrawShape(d2_ScreenWidth - 0x28, d2_ScreenHVar / 2 + 0x14, d2_ScreenSurf, t, 4);
  else if (up == 1)
    d2_DrawShape(d2_ScreenWidth - 0x28, d2_ScreenHVar / 2 + 0x14, d2_ScreenSurf, t, 5);
  if (b == 2)
    d2_DrawShape(d2_ScreenWidth / 2 - 0x14, (int)(d2_ScreenScale * 75.0f),
                 d2_ScreenSurf, t, 6);
  else if (b == 1)
    d2_DrawShape(d2_ScreenWidth / 2 - 0x14, (int)(d2_ScreenScale * 75.0f),
                 d2_ScreenSurf, t, 7);
}
/* 0x4cf670, the mouse pick: the object under the cursor (ai_PickedObject; with characters selected and nothing picked,
   the ground cell under the cursor is looked up, else the pick marker is hidden) and the cursor look d2_PointerLook:
   by the weapon of the selected characters cm_CutChar sees (0x160 -> 0x18 .. 0x176 -> 0x25; more than one: 0x23) over
   a character it does not see (or with DIK_RSHIFT down), "sp_ESCAPE" 0x1c, "sp_CONQUER" 0x1b, "WARE" 0xe;
   cm_HoverObject keeps the object the look was decided for */

void cm_UpdatePointer(void) {
  int i, n = 0, cur = 0x23;
  AICHAR *c;
  AIWEAPON *w;
  struct D3SM *map;
  int z, x;
  D3VECTOR4 v;

  map = d3_DefaultScene->hmap;
  ai_PickedObject = 0;
  d2_PointerLook = 0;
  if (dm_L.x > 0 && dm_L.x < d2_ScreenWidth && dm_L.y > 0 && dm_L.y < d2_ScreenHVar &&
      d2_PointerObj == -1) {
    ai_PickedObject = d3if_Pick((float)dm_L.x, (float)dm_L.y, 0x40, 1);
    if (ai_PickedObject == 0 && cm_SelectedCount != 0) {
      /* @original: if ((d3sm_Pick(map, ...) & 0xff) != -1), always true: the char result read as an int and
         masked to a byte */
      d3sm_Pick(map, dm_L.x + 0x1a, dm_L.y + 0x1a, &x, &z);
      d3sm_GetVertex(map, x, z, &v.v);
      v.y += 10.0f;
      d2_PointerLook = 0;
    } else if (cm_PickMarker != 0) {
      d3if_Show(cm_PickMarker, 0);
    }
  }
  if (ai_PickedObject == 0) {
    cm_HoverObject = 0;
    ai_PickedChar = 0;
    return;
  }
  for (i = 0; i < 31; i++) {
    c = ai_SceneCharsEntries[i];
    if (c != 0 && AI_SELECTED(c) != 0) {
      if (ai_LedSelectBits(cm_CutChar->id, c) & 0x800) {
        if (kb_Down[DIK_RSHIFT] == 0) {
          w = cm_CharWeapon(c);
          if (w != 0) {
            if (w->id == ob_ARMBRUST)
              cur = 0x18;
            else if (w->id == ob_BOMBE)
              cur = 0x19;
            else if (w->id == ob_GIFTDOLCH)
              cur = 0x1e;
            else if (w->id == ob_DOLCH)
              cur = 0x1a;
            else if (w->id == ob_GROSSSCHWERT)
              cur = 0x1f;
            else if (w->id == ob_PISTOLE)
              cur = 0x21;
            else if (w->id == ob_RAPIER)
              cur = 0x23;
            else if (w->id == ob_TOPFGRANATE)
              cur = 0x25;
          }
          n++;
        }
      }
    }
  }
  if (n > 1)
    cur = 0x23;
  if (ai_PickedObject != 0 && d2_PointerObj == -1) {
    if (strcmp(ai_PickedObject->name, "sp_ESCAPE") == 0 && n != 0)
      d2_PointerLook = 0x1c;
    else if (strncmp(ai_PickedObject->name, "sp_CONQUER", 10) == 0 && n != 0)
      d2_PointerLook = 0x1b;
    else if (strncmp(ai_PickedObject->name, "WARE", 4) == 0 && n != 0)
      d2_PointerLook = 0xe;
    else if (ai_PickedObject->kind == 2 && n != 0) {
      if (!(ai_LedSelectBits(cm_CutChar->id, ai_PickedObject->owner) & 0x800) ||
          kb_Down[DIK_RSHIFT] != 0)
        d2_PointerLook = cur;
    } else
      d2_PointerLook = 0;
    cm_HoverObject = ai_PickedObject;
    return;
  }
  d2_PointerLook = 0;
}

/* 0x4cf9c0, refreshes the portrait boxes cm_arPortraits: after a click a portrait's checked state becomes its
   character's selection; each box of a character gone (cm_Gone) hides its window and frame, the others
   show the selection, the name with the health in percent ("%1N1 %i%"), the picture of the weapon (replaced when the
   weapon changed) and, for a kind 1 / 2 weapon, the count left; cm_SelectedCount counts the selected ones */

void cm_UpdatePortraits(void) {
  char buf[0x100];
  int i;
  AICHAR *c;
  AIWEAPON *w;
  AIOBJ *item;

  if (d2_ClickId != -1) {
    for (i = 0; i < 6; i++) {
      if (cm_arPortraits[i].win != -1 &&
          d2_PointerObj == cm_arPortraits[i].portrait) {
        if (d2_Objs_ptr[cm_arPortraits[i].portrait].checked != 0)
          AI_SELECTED(cm_arPortraits[i].c) = 1;
        else
          AI_SELECTED(cm_arPortraits[i].c) = 0;
      }
    }
  }
  d2_ClearPointerItems();
  cm_SelectedCount = 0;
  for (i = 0; i < 6; i++) {
    if (cm_arPortraits[i].win == -1)
      continue;
    c = cm_arPortraits[i].c;
    if (cm_Gone(c)) {
      d2_EnableObject(d2_WinsTbl[cm_arPortraits[i].win].parent, 0);
      d2_EnableObject(d2_WinsTbl[cm_arPortraits[i].frame].parent, 0);
      continue;
    }
    if (AI_SELECTED(c) != 0) {
      d2_AddPointerItem(gm_Portrait(c), 1);
      d2_SetObjValue(cm_arPortraits[i].portrait, 1);
      cm_SelectedCount++;
    } else
      d2_SetObjValue(cm_arPortraits[i].portrait, 0);
    txt_Format(buf, (intptr_t)"%1N1 %i%", cm_arPortraits[i].c->id,
               (int)(gm_HealthRatio(cm_arPortraits[i].c) * 100.0));
    d2_SetObjText(cm_arPortraits[i].text, buf);
    w = cm_CharWeaponAny(cm_arPortraits[i].c);
    if (w == 0 || w->id == 0)
      continue;
    if (cm_arPortraits[i].weaponPic == -1 ||
        d2_Objs_ptr[cm_arPortraits[i].weaponPic].pic != w->id + 0xdf) {
      if (cm_arPortraits[i].weaponPic != -1)
        d2_RemoveObj(cm_arPortraits[i].weaponPic);
      d2_LastWindow = cm_arPortraits[i].win;
      cm_arPortraits[i].weaponPic =
          d2_WinOpenPic(0x54, 0xf, w->id + 0xdf, d2_LastWindow);
      d2_ScaleObject(cm_arPortraits[i].weaponPic, -2);
    }
    if (cm_arPortraits[i].countText != -1 && (w->kind == AI_WEAPON_KIND_SHOTS || w->kind == AI_WEAPON_KIND_THROWS)) {
      item = cm_CharWeaponItem(cm_arPortraits[i].c);
      if (item != 0) {
        sprintf(buf, "%i", item->weapon.usesLeft);
        d2_SetObjText(cm_arPortraits[i].countText, buf);
      } else if (cm_arPortraits[i].countText != -1)
        d2_SetObjText(cm_arPortraits[i].countText, "");
    } else if (cm_arPortraits[i].countText != -1)
      d2_SetObjText(cm_arPortraits[i].countText, "");
  }
}

/* 0x4cfc10, builds the portrait boxes cm_arPortraits (at most 6, 0x80 pixels apart) for the characters of
   ai_SceneCharsEntries that cm_CutChar sees (0x800): a frame picture, a window with the weapon picture and its uses left text
   (when the character has a weapon), the portrait (checkable), the name text and the value bar of skill 3; then
   cm_UpdatePortraits fills them */

void cm_BuildPortraits(void) {
  AICHAR *c;
  AIWEAPON *w;
  int i, n, x;
  float t;

  for (i = 0; i < 6; i++) {
    cm_arPortraits[i].win = -1;
    cm_arPortraits[i].portrait = -1;
    cm_arPortraits[i].unused0c = -1;
    cm_arPortraits[i].text = -1;
    cm_arPortraits[i].countText = -1;
    cm_arPortraits[i].weaponPic = -1;
  }
  x = 0;
  for (i = 0, n = 0; i < 31 && n < 6; i++) {
    c = ai_SceneCharsEntries[i];
    if (c == 0)
      continue;
    if (!(ai_LedSelectBits(cm_CutChar->id, c) & 0x800))
      continue;
    cm_arPortraits[n].frame = d2_CreatePicObj(x + 0x18, 0xf, 0x5da);
    cm_arPortraits[n].win = d2_CreateWindow(x, 0, 0x80, 0x4b, 0x110);
    w = cm_CharWeapon(c);
    if (w != 0 && w->id != 0) {
      cm_arPortraits[n].weaponPic =
          d2_WinOpenPic(0x54, 0xf, w->id + 0xdf, d2_LastWindow);
      d2_ScaleObject(cm_arPortraits[n].weaponPic, -2);
      cm_arPortraits[n].countText =
          d2_CreateWinText(0x54, 0x26, "", d2_LastWindow);
      d2_Objs_ptr[cm_arPortraits[n].countText].font = 0x54;
      d2_Objs_ptr[cm_arPortraits[n].countText].w = 0x18;
      d2_Objs_ptr[cm_arPortraits[n].countText].centred = 1;
    }
    cm_arPortraits[n].c = c;
    d2_WinsTbl[cm_arPortraits[n].win].mt = 0;
    d2_WinsTbl[cm_arPortraits[n].win].font = 0x54;
    cm_arPortraits[n].portrait =
        d2_WinOpenPic(0x28, 0x11, gm_Portrait(c), d2_LastWindow);
    d2_Objs_ptr[cm_arPortraits[n].portrait].checkable = 1;
    cm_arPortraits[n].text = d2_CreateWinText(0, 0, "", d2_LastWindow);
    d2_Objs_ptr[cm_arPortraits[n].text].font = 0x54;
    d2_Objs_ptr[cm_arPortraits[n].text].w = 0x80;
    d2_Objs_ptr[cm_arPortraits[n].text].centred = 1;
    t = gm_SkillPoints(c, 3);
    sv_ValueBar(0x24, 0x41, (int)t, 0x4df);
    x += 0x80;
    n++;
  }
  cm_UpdatePortraits();
}
/* 0x4cfe70, removes the portrait boxes cm_arPortraits[6] again */

void cm_ClosePortraits(void) {
  int i;
  int t;

  for (i = 0; i < 6; i++) {
    if (cm_arPortraits[i].win != -1) {
      d2_RemoveWindow(cm_arPortraits[i].win);
      t = cm_arPortraits[i].frame;
      cm_arPortraits[i].win = -1;
      d2_RemoveObj(t);
    }
  }
}
/* 0x4cfeb0, the click on an own character object (ai_PickedObject, D3OBJECT.kind 2) while characters are selected: the
   first selected standing scene character is marked (AI_SELECTED) and gets the click comment
   "_ARBEITER_KOMMENTARE_KLICK" from the attacker's or the defender's voice bank (by its building); the picked object becomes ai_ClickedObject. */

void cm_ClickSceneChar(void) {
  AICHAR *t = cm_CutChar;
  AICHAR *c, *o, **pp;
  D3OBJECT *sel;

  ai_ClickedObject = 0;
  for (pp = ai_SceneCharsEntries; (int)pp < (int)(ai_SceneCharsEntries + 32); pp++) {
    c = *pp;
    if (c != 0 && AI_SELECTED(c) != 0 && (ai_LedSelectBits(t->id, c) & 0x800) &&
        AI_SCENE(c) != 0 && c->lifeState != 0)
      break;
  }
  if (dm_L.lup != 0 && d2_PointerObj == -1) {
    sel = ai_PickedObject;
    if (sel != 0 && sel->kind == 2) {
      o = sel->owner;
      if ((ai_LedSelectBits(t->id, o) & 0x800) && kb_Down[DIK_RSHIFT] == 0 &&
          (c == 0 || cm_OtherSide(c, o) == 0)) {
        cm_ClearMarks();
        AI_SELECTED(o) = 1;
        if (cm_SideOf(o) == cm_FightAttacker)
          cm_FightVoice(o->id, cm_AttackerClickVoices,
                         "_ARBEITER_KOMMENTARE_KLICK", -1, 0);
        else
          cm_FightVoice(o->id, cm_DefenderClickVoices,
                         "_ARBEITER_KOMMENTARE_KLICK", -1, 0);
        sel = ai_PickedObject;
      }
    }
    ai_ClickedObject = sel;
  }
}
/* the port's: the entry e of an order copied into *order with stepSent (and, for held, held) cleared. The original
   cleared them in the record before the order's message went out: the fight's simulation keeps that (cm_FightLocal), a
   player's order changes the record only by its message, which every machine applies at the same turn */
static void cm_OrderCopy(CMFIGHTORDER *e, CMFIGHTORDER *order, int held) {
  if (cm_FightLocal) {
    e->stepSent = 0;
    if (held)
      e->held = 0;
  }
  memcpy(order, e, sizeof(*order));
  order->stepSent = 0;
  if (held)
    order->held = 0;
}
/* 0x4cffd0, orders the character c of the member state rec (CMMEMBERSTATE) to attack: its entry (cm_FightOrderSlot,
   stepSent and held cleared there) is copied with state 2 and tgt's netId, for the weapon kinds 0x15e / 0x160 also the
   cell (x, z) of tgt's body, for 0x174 / 0x176 that cell alone, and sent as message 0x50 (cm_SendFightOrder); held is
   set for the formation types 1 .. 3. A weapon of those kinds with no uses left shows its txt_WeaponEmpty text instead.
   -1 when c, tgt, its body or the entry is missing; else cm_SendFightOrder's result (the original's eax as that call
   left it) */

int cm_OrderAttack(CMMEMBERSTATE *rec, AICHAR *c, AICHAR *tgt, int x, int z) {
  D3SM *hmap = d3_DefaultScene->hmap;
  AICHAR *ch = c;
  AICHAR *t = tgt;
  AIWEAPON *w;
  AIOBJ *item;
  CMFIGHTORDER *e;
  CMFIGHTORDER order;
  float y;

  if (ch == 0)
    return -1;
  w = cm_CharWeapon(c);
  if (t == 0 || AI_SCENE(t)->obj == 0)
    return -1;
  if (d3_GetHeightAt(hmap, &AI_SCENE(t)->obj->pos, &x, &z, &y) == 0)
    return -1;
  e = cm_FightOrderSlot(rec, c);
  if (e == 0)
    return -1;
  cm_OrderCopy(e, &order, 1);
  if (w == 0 || w->id == ob_DOLCH || w->id == ob_RAPIER || w->id == ob_GROSSSCHWERT ||
      w->id == ob_GIFTDOLCH || w->id == ob_SCHATTENDOLCH || w->id == 0) {
    order.charId = ch->netId;
    order.stateArg = t->netId;
    order.state = 2;
  } else if (w->id == ob_PISTOLE || w->id == ob_ARMBRUST) {
    item = cm_CharWeaponItem(c);
    if (item != 0 && item->weapon.usesLeft <= 0) {
      cm_FightStatus(txt_Ptrs[TXT_K_WEITERE_MELDUNGEN_KEINE_MUNITION]);
      return -1;
    }
    order.charId = ch->netId;
    order.stateArg = t->netId;
    order.x = x;
    order.z = z;
    order.state = 2;
  } else if (w->id == ob_BOMBE) {
    item = cm_CharWeaponItem(c);
    if (item != 0 && item->weapon.usesLeft <= 0) {
      cm_FightStatus(txt_Ptrs[TXT_K_WEITERE_MELDUNGEN_KEINE_BOMBEN]);
      return -1;
    }
    order.charId = ch->netId;
    order.stateArg = 0;
    order.x = x;
    order.z = z;
    order.state = 2;
  } else if (w->id == ob_TOPFGRANATE) {
    item = cm_CharWeaponItem(c);
    if (item != 0 && item->weapon.usesLeft <= 0) {
      cm_FightStatus(txt_Ptrs[TXT_K_WEITERE_MELDUNGEN_KEINE_GRANATEN]);
      return -1;
    }
    order.stateArg = 0;
    order.charId = ch->netId;
    order.x = x;
    order.z = z;
    order.state = 2;
  }
  if (ch->formation == 1 || ch->formation == 2 || ch->formation == 3)
    order.held = 1;
  return cm_SendFightOrder(rec->memberId, &order);
}
/* 0x4d0200, orders the character c of the member state rec (CMMEMBERSTATE) to flee to the escape object tgt
   ("sp_ESCAPE"): its entry (cm_FightOrderSlot, stepSent cleared there) is copied with state 3 and the ground cell of
   tgt's world position in stateArg / x, and sent as message 0x50 (cm_SendFightOrder). -1 when tgt, c or rec is missing
   or the position has no cell; else cm_SendFightOrder's result (the original returns nothing; VC6 keeps x, z, y in the
   dead parameters' slots) */

int cm_OrderEscape(CMMEMBERSTATE *rec, AICHAR *c, D3OBJECT *tgt) {
  D3SM *hmap = d3_DefaultScene->hmap;
  CMFIGHTORDER *e;
  CMFIGHTORDER order;
  D3VECTOR4 v; /* d3_PointToWorld writes the point and the angle after it */
  int x, z;
  float y;

  if (tgt == 0 || c == 0 || rec == 0)
    return -1;
  d3_PointToWorld(tgt, &tgt->pos, &v.v);
  if (d3_GetHeightAt(hmap, &v.v, &x, &z, &y) == 0)
    return -1;
  e = cm_FightOrderSlot(rec, c);
  if (e == 0)
    return -1;
  cm_OrderCopy(e, &order, 0);
  order.charId = c->netId;
  order.stateArg = x;
  order.state = 3;
  order.x = z;
  return cm_SendFightOrder(rec->memberId, &order);
}
/* 0x4d02d0, an order kind 4 (the walk to a named dummy) for the character c with the name of the object tgt
   (CMFIGHTORDER.dummy) and its ground cell (cellX, cellZ); returns 1, 0 when the point is not on the ground. */

int cm_OrderConquer(CMMEMBERSTATE *rec, AICHAR *c, D3OBJECT *tgt) {
  D3SM *sc = d3_DefaultScene->hmap;
  CMFIGHTORDER *q;
  CMFIGHTORDER order;
  D3VECTOR4 v;
  int x, z;
  float h;

  cm_CharWeapon(c);
  d3_PointToWorld(tgt, &tgt->pos, &v.v);
  if ((char)d3_GetHeightAt(sc, &v.v, &x, &z, &h) == 0)
    return 0;
  q = cm_FightOrderSlot(rec, c);
  cm_OrderCopy(q, &order, 0);
  strcpy(order.dummy, tgt->name);
  order.charId = c->netId;
  order.state = 4;
  order.cellX = x;
  order.cellZ = z;
  /* the port's: a player's order goes as message 0x50 as the others do; the original wrote it into the record alone,
     on the clicking machine, which in a network game was not the one that ran the orders */
  if (cm_FightLocal)
    *q = order;
  else
    cm_SendFightOrder(rec->memberId, &order);
  return 1;
}
/* 0x4d0380, an order kind 6 (walk to the goods store) for the character c: its entry (cm_FightOrderSlot, stepSent
   cleared there) is copied with state 6, the name of the object tgt (dummy), the ground cell of tgt's point
   (d3_GetHeightAt's x / z) as storeX / storeZ, and sent as message 0x50 (cm_SendFightOrder, whose result it returns).
   -1 when the point is not on the ground or the character c carries a ware already (cm_FightWares). */

int cm_OrderWare(CMMEMBERSTATE *rec, AICHAR *c, D3OBJECT *tgt) {
  D3SM *hmap = d3_DefaultScene->hmap;
  CMFIGHTORDER *q;
  CMFIGHTORDER order;
  D3VECTOR4 v;
  int x, z;
  float y;

  cm_CharWeapon(c);
  d3_PointToWorld(tgt, &tgt->pos, &v.v);
  if (d3_GetHeightAt(hmap, &v.v, &x, &z, &y) == 0 || *cm_FightWare(c) != 0)
    return -1;
  q = cm_FightOrderSlot(rec, c);
  cm_OrderCopy(q, &order, 0);
  order.charId = c->netId;
  order.state = 6;
  strcpy(order.dummy, tgt->name);
  order.storeX = (unsigned char)x;
  order.storeZ = (unsigned char)z;
  return cm_SendFightOrder(rec->memberId, &order);
}
/* 0x4d0460, orders the character c of the member state rec (CMMEMBERSTATE) to the best ground cell within 8 rings of
   its own (cm_BestCellNear, formation type 4): its entry (cm_FightOrderSlot, stepSent cleared there) is copied with
   state 7 and that cell in stateArg / x, and sent as message 0x50 (cm_SendFightOrder). -1 when c's body is not on the
   ground or no cell is found; else cm_SendFightOrder's result (VC6 keeps x in c's dead parameter slot) */

int cm_OrderToBestCell(CMMEMBERSTATE *rec, AICHAR *c) {
  D3SM *hmap = d3_DefaultScene->hmap;
  AICHAR *ch = c;
  CMFIGHTORDER *e;
  CMFIGHTORDER order;
  int x, z;
  float y;

  if (d3_GetHeightAt(hmap, &AI_SCENE(ch)->obj->pos, &x, &z, &y) != 0 &&
      cm_BestCellNear(c, x, z, 8, &x, &z) != 0) {
    e = cm_FightOrderSlot(rec, c);
    cm_OrderCopy(e, &order, 0);
    order.charId = ch->netId;
    order.stateArg = x;
    order.state = 7;
    order.x = z;
    return cm_SendFightOrder(rec->memberId, &order);
  }
  return -1;
}
/* 0x4d0520, the formation type 3's order for the character c: its entry (cm_FightOrderSlot, stepSent cleared there) is
   copied with state 8 and no target and sent as message 0x50 (cm_SendFightOrder); case 8 of cm_RunCutOrders then sends
   fight command 6 once the previous order slot is done (the character waits). */

void cm_OrderWait(CMMEMBERSTATE *rec, AICHAR *c) {
  CMFIGHTORDER *q;
  CMFIGHTORDER order;

  q = cm_FightOrderSlot(rec, c);
  cm_OrderCopy(q, &order, 0);
  order.charId = c->netId;
  order.state = 8;
  cm_SendFightOrder(rec->memberId, &order);
}

/* 0x4d0570, the order of a mouse click (dm_L.lup) for the character c of the member state rec (CMMEMBERSTATE): on a
   character's body (D3OBJECT.kind 2) an attack (cm_OrderAttack) when it is not in c's building or shift is down; on
   "sp_ESCAPE" cm_OrderEscape, on "sp_CONQUER.." cm_OrderConquer, on "WARE.." cm_OrderWare; with nothing picked the ground
   cell under the pointer (d3sm_Pick) is sent in state 1 (stateArg / x), else TXT_K_WEITERE_MELDUNGEN_NOT_VALID is shown. Returns 1 when
   an order was given */
char cm_OrderClick(CMMEMBERSTATE *rec, AICHAR *c) {
  char ret = 0;
  D3OBJECT *sel;
  AICHAR *o;
  CMFIGHTORDER *e;
  CMFIGHTORDER order;
  int x, z;
  D3SM *map;

  if (dm_L.lup != 0) {
    sel = ai_ClickedObject;
    if (sel != 0) {
      if (sel->kind == 2) {
        o = sel->owner;
        if (cm_OtherSide(c, o) != 0 || kb_Down[DIK_RSHIFT] != 0) {
          if (cm_OrderAttack(rec, c, o, 0, 0) != -1)
            ret = 1;
        }
      } else if (strcmp(sel->name, "sp_ESCAPE") == 0) {
        cm_OrderEscape(rec, c, sel);
        ret = 1;
      } else if (strncmp(sel->name, "sp_CONQUER", 10) == 0) {
        cm_OrderConquer(rec, c, ai_ClickedObject);
        ret = 1;
      } else if (strncmp(ai_ClickedObject->name, "WARE", 4) == 0) {
        cm_OrderWare(rec, c, ai_ClickedObject);
        ret = 1;
      }
    } else {
      map = d3_DefaultScene->hmap;
      if (d3sm_Pick(map, dm_L.x + 0x1a, dm_L.y + 0x1a, &x, &z)) {
        e = cm_FightOrderSlot(rec, c);
        cm_OrderCopy(e, &order, 0);
        order.charId = c->netId;
        order.stateArg = x;
        order.state = 1;
        order.x = z;
        cm_SendFightOrder(rec->memberId, &order);
        ret = 1;
      } else
        cm_FightStatus(txt_Ptrs[TXT_K_WEITERE_MELDUNGEN_NOT_VALID]);
    }
  }
  return ret;
}
/* 0x4d0740, the per-tick mouse handling of the fight for the member state rec: the left button held starts the
   rubber band (sv_StartBand, the marks cleared first), its release ends it; a click gives every marked scene character
   (AI_SELECTED) that cm_CutChar may command (ai_LedSelectBits 0x800) and that is alive its order (cm_OrderClick),
   answered with the voice "_K_C2C_BEFEHL_ERHALTEN" of its side, and drops the mark. Then the marked characters' bodies
   are greyed (d3t_SetGrey, D3OBJECT.stateFlags bit 2) and the unmarked ones restored, unless the body is fading; a
   right click clears every mark (cm_ClearMarks) */

void cm_FightMouse(CMMEMBERSTATE *rec) {
  AICHAR **pp;
  AICHAR *c;

  if (dm_L.lhold == 0 && sv_BandActive != 0)
    sv_EndBand();
  if (dm_L.lhold != 0 && dm_L.rdown == 0) {
    if (sv_BandActive == 0 && di_Absolute != 0 && d2_PointerObj == -1) {
      cm_ClearMarks();
      sv_StartBand();
    }
  } else if (dm_L.lup != 0) {
    for (pp = ai_SceneCharsEntries; (int)pp < (int)(ai_SceneCharsEntries + 32); pp++) {
      c = *pp;
      if (c != 0 && AI_SELECTED(c) != 0 &&
          (ai_LedSelectBits(cm_CutChar->id, c) & 0x800) && AI_SCENE(c) != 0 &&
          c->lifeState != 0) {
        if (cm_OrderClick(rec, c)) {
          if (cm_CutChar == cm_FightAttacker)
            snd_PlayVoice(c->id, cm_AttackerOrderVoices,
                          "_K_C2C_BEFEHL_ERHALTEN", -1);
          else
            snd_PlayVoice(c->id, cm_DefenderOrderVoices,
                          "_K_C2C_BEFEHL_ERHALTEN", -1);
          AI_SELECTED(c) = 0;
        }
      }
    }
  }
  for (pp = ai_SceneCharsEntries; (int)pp < (int)(ai_SceneCharsEntries + 32); pp++) {
    c = *pp;
    if (c != 0 && !ch_Flag(AI_SCENE(c), CH_FADING)) {
      if (AI_SELECTED(c)) {
        if (!(AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B & D3OF_VERTEXCOLORS))
          d3t_SetGrey(AI_SCENE(c)->obj, 1);
      } else if ((AI_SCENE(c)->obj->D3OF_VERTEXCOLORS_B & D3OF_VERTEXCOLORS) == D3OF_VERTEXCOLORS)
        d3t_SetGrey(AI_SCENE(c)->obj, 0);
    }
  }
  if (dm_L.rup != 0)
    cm_ClearMarks();
}
/* 0x4d08c0, clears the marks (AI_SELECTED) of the 32 cm_FightersTbl and the grey highlight of their bodies
   (D3OBJECT.stateFlags bit 2: d3t_SetColor black), then the pointer items, the character info windows and the fight
   view */

void cm_ClearMarks(void) {
  AICHAR *r;
  D3OBJECT *body;

  for (r = cm_FightersTbl; r < cm_FightersTbl + 32; r++) {
    if (AI_SELECTED(r) != 0)
      AI_SELECTED(r) = 0;
    if (AI_SCENE(r) != 0) {
      body = AI_SCENE(r)->obj;
      if ((body->D3OF_VERTEXCOLORS_B & D3OF_VERTEXCOLORS) == D3OF_VERTEXCOLORS)
        d3t_SetColor(body, 0, 0, 0);
    }
  }
  d2_ClearPointerItems();
  cm_CloseCharInfoWins();
  cm_CloseFightView();
}
/* 0x4d0920, the fight copy of the character with the netId id: the first free record of cm_FightersTbl (id 0xffff; 0 when
   all 32 are taken) gets a copy of the AICHAR, without a ware (cm_FightWares) and scene character, and a new
   scene character (gm_CreateCharModel at the dummy object, path type 4, flag 0x8000) with its hand object, the speed of
   its weapon (AIWEAPON.speed * 2/7) and "cmb_<netId>" as its body's name; the weapon item's uses are reset to
   AI_WEAPON_THROWS (kind 2) or AI_WEAPON_SHOTS */

struct AICHAR *cm_AddFighter(int id, char *dummy) {
  AICHAR *c;
  AIWEAPON *w;
  AIOBJ *item;
  int i;

  c = gm_FindChar(id);
  for (i = 0; i < 32; i++) {
    if (cm_FightersTbl[i].id == 0xffff) {
      memcpy(&cm_FightersTbl[i], c, sizeof(AICHAR));
      AI_SELECTED(&cm_FightersTbl[i]) = AI_SELECTED(c);
      *cm_FightWare(&cm_FightersTbl[i]) = 0;
      AI_SCENE(&cm_FightersTbl[i]) = 0;
      gm_CreateCharModel(&cm_FightersTbl[i], d3_CurrentScene, 0, 0, 0, dummy);
      AI_SCENE(&cm_FightersTbl[i])->pathType = 4;
      AI_SCENE(&cm_FightersTbl[i])->flags |= CH_FIGHT_BODY;
      cm_UpdateHandObject(&cm_FightersTbl[i]);
      w = cm_CharWeapon(c);
      AI_SCENE(&cm_FightersTbl[i])->walkSpeed = w->speed * 0.2857142857142857;
      sprintf(AI_SCENE(&cm_FightersTbl[i])->obj->name, "cmb_%i", cm_FightersTbl[i].netId);
      item = cm_CharWeaponItem(c);
      /* the port's: in place on every machine; the original reset it on every machine that showed the fight */
      if (item != 0)
        item->weapon.usesLeft = w->kind == AI_WEAPON_KIND_THROWS ? AI_WEAPON_THROWS : AI_WEAPON_SHOTS;
      return &cm_FightersTbl[i];
    }
  }
  return 0;
}
/* 0x4d0a30, fills ai_SceneCharsEntries (32 pointers, cleared first) with the cm_FightersTbl whose scene character is in the scene
   d3_DefaultScene, in record order; at most 31 are taken */

void cm_CollectSceneChars(void) {
  AICHAR **p;
  AICHAR *r;

  memset(ai_SceneCharsEntries, 0, sizeof(ai_SceneCharsEntries));
  p = ai_SceneCharsEntries;
  for (r = cm_FightersTbl; r < cm_FightersTbl + 32; r++) {
    if ((intptr_t)p >= (intptr_t)&ai_SceneCharsEntries[31])
      break;
    if (AI_SCENE(r) != 0 && AI_SCENE(r)->scene == d3_DefaultScene)
      *p++ = r;
  }
}
/* 0x4d0a80, the object walk's callback for the flag dummies: "dummy_sp_ESCAPE" gets a flag object "ub_FLUCHTFLAGGE"
   (named "sp_ESCAPE", the animation "anim_FLUCHTFLAGGE.baf"), "dummy_CONQUER" one "ub_CONQUER" (named
   "sp_CONQUER_<n>"), both kind 4 with mask 1 and kept in cm_FlagObjects[cm_FlagObjectCount++]; returns 1. */

char cm_CreateDummyFlag(D3OBJECT *obj, void *ctx) {
  (void)ctx;
  D3OBJECT *r;
  D3VECTOR4 pos;
  D3VECTOR rot;

  if (strstr(obj->name, "dummy_sp_ESCAPE") != 0) {
    rot.x = 0;
    rot.y = 0;
    rot.z = 0;
    d3_PointToWorld(obj, &obj->pos, &pos.v);
    r = d3_CreateObject(0, &pos.v, &rot, "ub_FLUCHTFLAGGE");
    cm_FlagObjects[cm_FlagObjectCount] = r;
    strcpy(r->name, "sp_ESCAPE");
    cm_FlagObjects[cm_FlagObjectCount]->kind = 4;
    cm_FlagObjects[cm_FlagObjectCount]->mask = 1;
    cm_FlagObjects[cm_FlagObjectCount]->stateFlags =
        (cm_FlagObjects[cm_FlagObjectCount]->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
    cm_FlagObjects[cm_FlagObjectCount]->stateFlags |= D3OF_S6;
    d3t_PlayAnim(cm_FlagObjects[cm_FlagObjectCount],
                 "sonstiges/anim_FLUCHTFLAGGE.baf", 1);
    cm_FlagObjectCount++;
    return 1;
  }
  if (strstr(obj->name, "dummy_CONQUER") != 0) {
    rot.x = 0;
    rot.y = 0;
    rot.z = 0;
    d3_PointToWorld(obj, &obj->pos, &pos.v);
    r = d3_CreateObject(0, &pos.v, &rot, "ub_CONQUER");
    cm_FlagObjects[cm_FlagObjectCount] = r;
    d3if_SelectTextureSet(r, r->info, 1, 1);
    sprintf(cm_FlagObjects[cm_FlagObjectCount]->name, "sp_CONQUER_%i",
            cm_FlagObjectCount);
    cm_FlagObjects[cm_FlagObjectCount]->owner = 0;
    cm_FlagObjects[cm_FlagObjectCount]->kind = 4;
    cm_FlagObjects[cm_FlagObjectCount]->mask = 1;
    cm_FlagObjects[cm_FlagObjectCount]->stateFlags =
        (cm_FlagObjects[cm_FlagObjectCount]->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
    cm_FlagObjectCount++;
  }
  return 1;
}
/* 0x4d0ca0, walks the objects of the scene with the callback 0x4d0a80 (the flag dummies) */

void cm_PlaceFlagObjects(void) {
  cm_FlagObjectCount = 0;
  d3_ForEachObject(d3_DefaultScene, 0, 0x100, cm_CreateDummyFlag, 0);
}
/* 0x4d0cd0, the first free (-1) netId slot of the 16 of a fight party's defenders (CMPARTY.fight), else -1 */

int cm_FreeNetIdSlot(int *a) {
  int i;

  for (i = 0; i < 16; i++) {
    if (a[i] == -1)
      return i;
  }
  return -1;
}

/* arms the next guard: takes the first free slot i of rec, the character ai_KindBChars[i] gives up its weapons and
   gets the item ITEM, loses its healthOffset health and its skills[3] is set to SKILL (a field delta of the character).
   The original repeats this code inline (the four copies of 0x4d0cf0 reload ai_KindBChars[i] each time) */
#define CM_ARM_GUARD(ITEM, SKILL)                                              \
  i = cm_FreeNetIdSlot(rec->fight.defenders);                                  \
  rec->fight.defenders[i] = ai_KindBChars[i]->netId;                           \
  cm_DiscardWeapons(ai_KindBChars[i]);                                         \
  cm_SendExSellObject(ai_KindBChars[i]->netId, -1, ITEM, 1, ai_TownSlot, 0);  \
  gm_AddHealth(ai_KindBChars[i]->id, -ai_KindBChars[i]->healthOffset);         \
  skill = SKILL;                                                               \
  cm_BeginFieldBlock(ai_KindBChars[i], ai_KindBChars[i]->netId);               \
  cm_AddFieldDelta(                                                            \
      1, 1,                                                                    \
      (unsigned short)((char *)&ai_KindBChars[i]->skills[AI_SKILL_COMBAT] - cm_FieldObject),      \
      &skill);                                                                 \
  cm_SendFieldDeltas()

/* 0x4d0cf0, arms the guards of the town gate event: kind 1 two guards with the item 0x156 (skills[3] = 0xa8), kinds 2 / 3
   one with 0x158 and one with 0x160 (skills[3] = 0xd2); a nonzero kind is kept in rec->fight.escort (the fight party of the ambush,
   he_RunAmbush; reasoned: the items replace
   the weapons cm_DiscardWeapons sends away, the characters are the kind 0xb ones of ai_KindBChars) */
void ai_ArmGateGuards(CMPARTY *rec, unsigned char kind) {
  unsigned char skill;
  int i;

  if (kind != 0)
    rec->fight.escort = kind;
  if (kind == 1) {
    CM_ARM_GUARD(0x156, 0xa8);
    CM_ARM_GUARD(0x156, 0xa8);
  } else if (kind == 2 || kind == 3) {
    CM_ARM_GUARD(0x158, 0xd2);
    CM_ARM_GUARD(0x160, 0xd2);
  }
}
/* 0x4d0f80, the object walk's callback: an object of kind 3 gets its mask (D3OBJECT.mask) cleared */

void cm_ClearKind3MaskCB(D3OBJECT *o) {
  if (o->kind == 3)
    o->mask = 0;
}

/* the voice banks of a fight side: KIND is the role's suffix (DIEBE thieves, RAEUBER robbers, SOELDNER mercenaries) */
#define CM_LOAD_VOICES(SIDE, KIND)                                             \
  cm_##SIDE##ClickVoices =                                                     \
      snd_LoadVoiceBank("ARBEITER_KOMMENTARE_KLICK_" KIND ".sbf", 0);          \
  cm_##SIDE##AttackVoices =                                                    \
      snd_LoadVoiceBank("K_C2C_ANGRIFF_" KIND ".sbf", 0);                      \
  cm_##SIDE##OrderVoices =                                                     \
      snd_LoadVoiceBank("K_C2C_BEFEHL_ERHALTEN_" KIND ".sbf", 0);              \
  cm_##SIDE##TauntVoices = snd_LoadVoiceBank("K_C2C_HOHN_" KIND ".sbf", 0);    \
  cm_##SIDE##PainVoices = snd_LoadVoiceBank("K_C2C_SCHMERZ_" KIND ".sbf", 0)

/* the fight's own frame (cm_FightIntro .. cm_FightEndDialog) */
#define CM_FIGHT_FRAME 0x7d6c6
/* the port's: the fight's frame for its wait while the scene is half built (no fighters yet): without the world and
   the scripts, which would draw and run the scene ahead of them */

/* the port's: the fight's scene on every machine, whatever it shows: loaded into its fight slot's own scene
   (cm_Sim.scene, D3_FIGHT_SCENE0), which is selected while the fight's code runs, its floor at the highest detail
   whatever the graphics options.
   cm_LoadEventScene's display (the fade, the scene's scripts, the textures' precache) is the showing machine's
   (cm_FightShowScene) */
static void cm_FightLoadScene(char *name) {
  char path[0x80];

  cm_Sim.scene = D3_FIGHT_SCENE0 + (int)(cm_Fights[cm_FightCur] - cm_FightStores);
  d3if_SelectScene(cm_Sim.scene, 1);
  sprintf(path, "scenes/*%s", name);
  d3_LoadScene(path, 0, 0);
  if (d3_Terrain != 0) {
    d3_Terrain->lod = 1;
    d3fl_SetShift(d3_Terrain, 0, 1);
  }
}
/* 0x4d0fa0, sets up the fight scene for the fight record rec: the scenario "Kampfszenario_<place>.ed3" by the flags or
   the type of the defender's building (cm_LoadEventScene; a robbers' camp gets a 15 cells wide border), the fight
   tables cleared, the weapon sounds (kampf\*.sbf), the voices of both sides by their roles (cm_FightRole), the boots
   object, the attackers placed at "dummy_OFFENSE_ENTRY" and the defenders (walking 1.2 times as fast) at
   "dummy_DEFENSE_ENTRY", the scene characters collected, the carts "ob_KARREN_<size>_KAMPF.ogr" put at their
   dummies "dummy_KARREN_0<n>" with up to three of their goods shown as "WARE_0<n>" (shuffled), the border cells of the
   height map set to the ground type 0xd and cm_DefenseFactor from the defender's building */
void cm_SetupFightScene(CMPARTY *rec) {
  char name[0x100];
  D3VECTOR4 pos;
  signed char order[9];
  AIOBJ *goods[3];
  int k, n, border, i;
  int *cart;
  AIBLD *b;
  AIOBJ *obj, *load, *w;
  D3OBJECT *o;
  AICHAR *r;
  D3SM *sc;
  const AIBLDPROTO *t;
  signed char *p;

  char *scene = "Kampfszenario_BERGPASS.ed3";

  cm_Sim.nWares = 0;
  border = 10;
  if (rec->fight.flags & CM_FIGHT_AMBUSH) {
    if (rec->fight.flags & CM_FIGHT_IN_TOWN)
      scene = ("Kampfszenario_STADT.ed3");
    else
      scene = ("Kampfszenario_BERGPASS.ed3");
  } else if (rec->fight.flags & CM_FIGHT_PATROL) {
    scene = ("Kampfszenario_BERGPASS.ed3");
  } else {
    b = gm_BuildQuery(1, 1, rec->targetId);
    if (gm_IsCountrySite(b) != 0) {
      t = &ai_BldProtos[b->type];
      if (t->kind == gt_RAEUBERLAGER) {
        scene = ("Kampfszenario_RAEUBERLAGER.ed3");
        border = 15;
      } else if (t->kind == gt_STEINBRUCH)
        scene = ("Kampfszenario_STEINBRUCH.ed3");
      else if (t->kind == gt_WALDSTUECK)
        scene = ("Kampfszenario_WALDSTUECK.ed3");
      else if (t->kind == gt_MINE)
        scene = ("Kampfszenario_MINE.ed3");
    } else if (ai_BldProtos[b->type].kind == gt_DIEBESGILDE) {
      if (ai_BldProtos[b->type].level == 1)
        scene = ("Kampfszenario_SCHMUGGLERLOCH.ed3");
      else if (ai_BldProtos[b->type].level == 2)
        scene = ("Kampfszenario_UNTERSCHLUPF.ed3");
      else if (ai_BldProtos[b->type].level == 3)
        scene = ("Kampfszenario_DIEBESGILDE.ed3");
    } else if (ai_BldProtos[b->type].kind == gt_STADTWACHE) {
      if (ai_BldProtos[b->type].level == 1)
        scene = ("Kampfszenario_STADTWACHE_KLEIN.ed3");
      else if (ai_BldProtos[b->type].level == 2)
        scene = ("Kampfszenario_STADTWACHE_MITTEL.ed3");
      else if (ai_BldProtos[b->type].level == 3)
        scene = ("Kampfszenario_STADTWACHE_GROSS.ed3");
    }
  }
  cm_FightLoadScene(scene);
  sc = d3_DefaultScene->hmap;
  cm_ApplySeason();
  memset(cm_ScratchFight, 0, sizeof(cm_ScratchFight));
  memset(cm_Bombs, 0, sizeof(cm_Bombs));
  memset(cm_GrenadesArr, 0, sizeof(cm_GrenadesArr));
  memset(cm_FightersTbl, 0, 32 * sizeof(AICHAR));
  memset(cm_FightWare(cm_FightersTbl), 0, 32 * sizeof(D3OBJECT *));
  memset(cm_FighterScene(cm_FightersTbl), 0, 32 * sizeof(CHARACTER *));
  memset(cm_FighterSelected(cm_FightersTbl), 0, 32);
  for (i = 0; i < 32; i++)
    cm_FightersTbl[i].id = 0xffff;
  cm_BootsObject = d3io_LoadObjectRef("ub_STIEFEL", "ub_STIEFEL");
  if (sc == 0) {
    d3_DefaultScene->hmap =
        d3sm_Create(d3_Terrain, d3_DefaultScene->mapSize, 2);
    sc = d3_DefaultScene->hmap;
  }
  cm_CellFightScale = sc->cell.x * 1.1;
  cm_FightRecord = rec;
  cm_PlaceFlagObjects();
  cm_FightAttacker = gm_FindChar(rec->members[0]);
  cm_FightDefender = gm_FindChar(rec->members[1]);
  /* the port's: in place on every machine (the fight's run, in the events' region), where the fight's owner sent
     it and waited */
  if (rec->fight.flags & CM_FIGHT_AMBUSH) {
    for (i = 0; i < 3; i++) {
      if (rec->fight.carts[i] != -1)
        cm_SendExSellObject(-2, -1, ob_DOLCH, 1, ai_TownSlot, 0);
    }
  }
  for (i = 0; i < 16; i++) {
    if (rec->fight.attackers[i] != -1) {
      r = cm_AddFighter(rec->fight.attackers[i], "dummy_OFFENSE_ENTRY");
      r->sideId = cm_SideId(cm_FightAttacker); /* in a fight: the side's leader */
      r->workplace = WORLD_REF_NONE;
      if (AI_SCENE(r) != 0)
        d3if_SelectTextureSet(AI_SCENE(r)->obj, AI_SCENE(r)->obj->info, 5, 1);
    }
  }
  for (i = 0; i < 16; i++) {
    if (rec->fight.defenders[i] != -1) {
      r = cm_AddFighter(rec->fight.defenders[i], "dummy_DEFENSE_ENTRY");
      r->sideId = cm_SideId(cm_FightDefender);
      r->workplace = WORLD_REF_NONE;
      AI_SCENE(r)->walkSpeed *= 1.2;
      if (AI_SCENE(r) != 0)
        d3if_SelectTextureSet(AI_SCENE(r)->obj, AI_SCENE(r)->obj->info, 4, 1);
    }
  }
  d3_ForEachObject2(d3_DefaultScene, 0, 0xc0, cm_ClearKind3MaskCB);
  memset(ai_SceneCharsEntries, 0, sizeof(ai_SceneCharsEntries));
  n = 0;
  for (i = 0; i < 32; i++) {
    if (cm_FightersTbl[i].id != 0xffff && AI_SCENE(&cm_FightersTbl[i]) != 0 &&
        AI_SCENE(&cm_FightersTbl[i])->scene == d3_DefaultScene)
      ai_SceneCharsEntries[n++] = &cm_FightersTbl[i];
  }
  for (i = 0; i < 9; i++) {
    sprintf(name, "WARE_0%i", i + 1);
    o = d3_FindObject(0, 0x40, 0, name);
    if (o != 0)
      d3if_Show(o, 0);
  }
  for (i = 0, cart = rec->fight.carts; i < 3; i++, cart++) {
    goods[0] = 0;
    goods[1] = 0;
    goods[2] = 0;
    gm_ShuffledBytes(9, (unsigned char *)order);
    sprintf(name, "dummy_KARREN_0%i", i + 1);
    o = d3_FindObject(0, 0x100, 0, name);
    if (o != 0) {
      if (*cart != -1) {
        obj = gm_Query(0, 2, 7, 1, *cart);
        if (obj == 0) {
          gm_FindObjectInst(*cart);
          *cart = -1;
          continue;
        }
        load = gm_Query(AI_OBJ_LINKS(obj)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
        n = 0;
        for (w = gm_Query(AI_OBJ_LINKS(load)->list, 1, 5); n < 3 && w != 0;
             w = gm_QueryNext())
          goods[n++] = w;
        d3_PointToWorld(o, &o->pos, &pos.v);
        if (obj->proto == ob_KARREN)
          sprintf(name, "%s*ob_KARREN_KLEIN_KAMPF.ogr", ai_aDataPathname);
        else if (obj->proto == ob_KARREN_MITTEL)
          sprintf(name, "%s*ob_KARREN_MITTEL_KAMPF.ogr", ai_aDataPathname);
        else if (obj->proto == ob_KARREN_GROSS)
          sprintf(name, "%s*ob_KARREN_GROSS_KAMPF.ogr", ai_aDataPathname);
        o = d3_LoadGroup(name, 0, 0);
        d3_SetObjectPos(o, &pos.v);
        o->owner = obj;
        for (k = 0, p = order; k < 3; k++) {
          sprintf(name, "WARE_0%i", *p++ + 1); /* the shuffled goods places */
          o = d3_FindObject(0, 0xc0, 0, name);
          if (o != 0) {
            if (k > n - 1)
              d3if_Show(o, 0);
            else {
              o->owner = goods[k];
              d3if_Show(o, 1);
              o->mask = 1;
            }
          }
        }
      } else
        d3if_ShowTree(o, 0);
    }
  }
  d3sm_Build(d3_DefaultScene->hmap, d3_Terrain);
  for (i = 0; i < border; i++) {
    for (k = i; k < sc->size; k++) {
      sc->entries[(sc->size - 1) * i + k].type = 0xd;
      sc->entries[(sc->size - i - 1) * sc->size + k].type = 0xd;
      sc->entries[sc->size * k + i].type = 0xd;
      sc->entries[sc->size * (k + 1) - i - 1].type = 0xd;
    }
  }
  /* the port's: the ground the fighters' path searches restore (ch_RestoreGround) is the built map's, saved here on
     every machine, the fight's own. The original's ch_Update saved it at its first frame in a scene other than the
     last saved one (the town's is not counted): a machine whose last fight or cutscene had taken the same scene slot
     kept that one's ground, and the machines fought apart */
  cm_FightSaveGround(cm_Fights[cm_FightCur], sc);
  if (b != 0)
    cm_DefenseFactor = (float)gm_BuildingSkill(b, 6, 1) + 1.4f;
  else
    cm_DefenseFactor = 1.0f;
}
/* 0x4d1c20, places the fighters ids[16] (-1 = none) of one side of the fight (side "OFF" / "DEF") on the ground of the
   scene: a fighter with a ranged weapon (the goods 0x174 0x176 0x15e 0x160) at the next dummy "dummy_<side>_FERN_%02i",
   the others at "dummy_<side>_NAHK_%02i", each on the free cell nearest the dummy's height map cell (ch_FindFreeCell),
   turned the way the dummy faces; stops when a dummy lies off the height map */
void cm_PlaceFighters(int *ids, char *side) {
  int melee, ranged, i;
  int z, cz, cx, x;
  float h;
  D3VECTOR4 pos; /* d3_PointToWorld writes past the vector */
  D3VECTOR dir;
  char name[0x100];
  D3SM *sc;
  AICHAR *c;
  AIWEAPON *weapon;
  D3OBJECT *o;

  ranged = 1;
  melee = 1;
  sc = d3_DefaultScene->hmap;
  for (i = 0; i < 16; i++) {
    if (ids[i] == -1)
      continue;
    c = cm_FindFighter(ids[i]);
    if (c == 0)
      continue;
    weapon = cm_CharWeapon(c);
    if (weapon != 0 && (weapon->id == ob_BOMBE || weapon->id == ob_TOPFGRANATE ||
                        weapon->id == ob_PISTOLE || weapon->id == ob_ARMBRUST))
      sprintf(name, "dummy_%s_FERN_%02i", side, ranged++);
    else
      sprintf(name, "dummy_%s_NAHK_%02i", side, melee++);
    o = d3_FindObject(0, 0x100, 0, name);
    if (o == 0)
      continue;
    d3_PointToWorld(o, &o->pos, &pos.v);
    if (d3_GetHeightAt(sc, &pos.v, &x, &z, &h) == 0)
      return;
    ch_FindFreeCell(sc, &AI_SCENE(c)->obj->pos, &AI_SCENE(c)->obj->pos, x, z, &cx,
                    &cz, 2, 0);
    d3sm_GetVertex(sc, cx, cz, &pos.v);
    ch_SetPos(AI_SCENE(c), &pos.v, 1);
    {
      D3VECTOR rot;

      rot.x = 0;
      rot.y = 0;
      rot.z = 0;
      d3_DirToWorld(o, &d3_ZAxis.v, &dir);
      rot.y = d3_VecAngle(&d3_ZAxis.v, &dir);
      d3_SetObjectRot(AI_SCENE(c)->obj, &rot);
    }
  }
}
/* 0x4d1e00, the intro of the fight: a random fight track (when the music is on) and the cutscene "Kampf_Intro_Fluege".
   The port's: the track is drawn from the presentation generator (the original's rand(), which only the fight's
   machines drew) */

void cm_FightIntro(void) {
  int r;
  unsigned t;
  EVTSCRIPT *s;

  d2_CutsceneActive = 1;
  if (snd_MusicEnabled != 0) {
    r = rng_PresRandom(100);
    if (r < 0x14)
      snd_PlaySpecialTrack("cd2\\Krieg.mp3");
    else if (r < 0x28)
      snd_PlaySpecialTrack("cd1\\RuestetEuch.mp3");
    else if (r < 0x3c)
      snd_PlaySpecialTrack("cd1\\Flucht.mp3");
    else if (r < 0x50)
      snd_PlaySpecialTrack("cd2\\DerSeuchenzug.mp3");
    else
      snd_PlaySpecialTrack("cd2\\AmKuehlenGrabe.mp3");
  }
  sv_FrameMask = 0x7d6c6;
  sv_UpdateWeather();
  sv_UpdateSkyPhase(&ai_Clock);
  s = evt_Load("cutscenes\\kampf\\Kampf_Intro_Fluege.esc");
  if (s != 0) {
    t = tb_GameTicks;
    evt_RunScript(s);
    cm_IntroOf = cm_Sim.partyId;
    cm_WaitEventStop(s->id);
    cm_IntroOf = -1;
    netsum_Trace("fight: party %d's intro took %u ticks", cm_Sim.partyId, tb_GameTicks - t);
  }
  d2_CutsceneActive = 0;
}
/* 0x4d1eb0, the outro: stops the stream cm_FightAmbient and runs the cutscene "Kampf_outro_flug" */

void cm_FightOutro(void) {
  EVTSCRIPT *s;

  if (cm_FightAmbient != 0)
    msx_StopAmbient(cm_FightAmbient);
  sv_FrameMask = 0x7d6c6;
  d2_CutsceneActive = 1;
  s = evt_Load("cutscenes\\kampf\\Kampf_outro_flug.esc");
  if (s != 0) {
    evt_RunScript(s);
    cm_WaitEventStop(s->id);
  }
  d2_CutsceneActive = 0;
}
/* 0x4d1f10, the enemy of the fighter c to go for: among the scene characters ai_SceneCharsEntries of another side
   (cm_OtherSide) still alive, the one whose distance to c weighted by its health ratio (gm_HealthRatio) is less
   than the plain distance of the one found before (from 1e6 on); 0 when none. The loops for a weapon of kind 2 and
   for the others are the same. The port's: not a shadow dagger's holder his enemies cannot find (cm_Unseen); the
   original chose him and his attack order ended at its next step, the target's model hidden (cmorders.c) */

AICHAR *cm_NearestEnemy(AICHAR *c) {
  float best;
  AICHAR *res;
  int i;
  float d;

  best = 1000000.0f;
  res = 0;
  if (cm_CharWeapon(c)->kind != 2) {
    for (i = 0; i < 32; i++) {
      if (ai_SceneCharsEntries[i] != 0 && cm_OtherSide(c, ai_SceneCharsEntries[i]) != 0 &&
          ai_SceneCharsEntries[i]->lifeState != 0 && !cm_Unseen(ai_SceneCharsEntries[i])) {
        d = cm_CharObjDistXZ(c, AI_SCENE(ai_SceneCharsEntries[i])->obj);
        if (gm_HealthRatio(ai_SceneCharsEntries[i]) * d < best) {
          res = ai_SceneCharsEntries[i];
          best = d;
        }
      }
    }
  } else {
    for (i = 0; i < 32; i++) {
      if (ai_SceneCharsEntries[i] != 0 && cm_OtherSide(c, ai_SceneCharsEntries[i]) != 0 &&
          ai_SceneCharsEntries[i]->lifeState != 0 && !cm_Unseen(ai_SceneCharsEntries[i])) {
        d = cm_CharObjDistXZ(c, AI_SCENE(ai_SceneCharsEntries[i])->obj);
        if (gm_HealthRatio(ai_SceneCharsEntries[i]) * d < best) {
          res = ai_SceneCharsEntries[i];
          best = d;
        }
      }
    }
  }
  return res;
}
/* 0x4d2010, the threat at the height map vertex (a, b) for the fighter c: every living enemy within limit of it adds
   70 / its distance, every other living fighter of c's own side takes it off (the sides are the attackers / defenders
   of the fight record cm_FightRecord) */

float cm_ThreatAt(AICHAR *c, int a, int b, float limit) {
  float threat;
  D3VECTOR4 v;
  D3SM *sc;
  int *own, *enemies;
  AICHAR *o;
  float d, dx, dy, dz;
  int i;

  sc = d3_DefaultScene->hmap;
  threat = 0.0f;
  if (cm_SideOf(c) == cm_FightAttacker) { /* in a fight: the side's leader */
    own = cm_FightRecord->fight.attackers;
    enemies = cm_FightRecord->fight.defenders;
  } else {
    own = cm_FightRecord->fight.defenders;
    enemies = cm_FightRecord->fight.attackers;
  }
  d3sm_GetVertex(sc, a, b, &v.v);
  for (i = 0; i < 16; i++) {
    if (enemies[i] != -1) {
      o = cm_FindFighter(enemies[i]);
      if (o != 0 && o->lifeState > 0) {
        dx = v.x - AI_SCENE(o)->obj->pos.x;
        dy = v.y - AI_SCENE(o)->obj->pos.y;
        dz = v.z - AI_SCENE(o)->obj->pos.z;
        d = sqrt(dx * dx + dy * dy + dz * dz);
        if (d <= limit)
          threat += 70.0f / d;
      }
    }
  }
  for (i = 0; i < 16; i++) {
    if (own[i] != -1) {
      o = cm_FindFighter(own[i]);
      if (o != 0 && o->lifeState > 0 && o != c) {
        dx = v.x - AI_SCENE(o)->obj->pos.x;
        dy = v.y - AI_SCENE(o)->obj->pos.y;
        dz = v.z - AI_SCENE(o)->obj->pos.z;
        d = sqrt(dx * dx + dy * dy + dz * dz);
        if (d <= limit)
          threat -= 70.0f / d;
      }
    }
  }
  return threat;
}
/* 0x4d2170, the safest cell around (cx, cy) for the fighter c: walks the diamond rings 0 .. r - 1 around it inside the
   height map, rates every cell whose ground type is not 0 / 0xd (the border) with cm_ThreatAt (limit r cells: r * the
   cell size * 2) and puts the least rated one into (*ox, *oy); returns 0 when no cell was rated */

int cm_BestCellNear(AICHAR *c, int cx, int cy, int r, int *ox, int *oy) {
  D3SM *sc;
  float best;
  float f;
  int k, row, col, hi, hic, m, type;

  sc = d3_DefaultScene->hmap;
  k = 0;
  best = 1000000000.0f;
  for (; k < r; k++) {
    hi = sc->size - 1 < cy + k ? sc->size - 1 : cy + k;
    for (row = cy - k < 0 ? 0 : cy - k; row <= hi; row++) {
      m = k - abs(cy - row);
      hic = sc->size - 1 < cx + m ? sc->size - 1 : cx + m;
      for (col = cx - m < 0 ? 0 : cx - m; col <= hic; col++) {
        type = sc->entries[sc->size * row + col].type;
        if (type != 0 && type != 0xd) {
          f = cm_ThreatAt(c, col, row, r * sc->cell.x * 2.0);
          if (f < best) {
            best = f;
            *ox = col;
            *oy = row;
          }
        }
      }
    }
  }
  return best != 1000000000.0f;
}
/* 0x4d22d0, the most threatened cell around (cx, cy) for the fighter c: the rings of cm_BestCellNear, the cell with the
   greatest cm_ThreatAt rating goes into (*ox, *oy); returns 1 when that rating is above 5 (0 too when no cell rated
   above 0) */

int cm_MostThreatenedCellNear(AICHAR *c, int cx, int cy, int r, int *ox,
                              int *oy) {
  D3SM *sc;
  float best;
  float f;
  int k, row, col, hi, hic, m, type;

  sc = d3_DefaultScene->hmap;
  k = 0;
  best = 0.0f;
  for (; k < r; k++) {
    hi = sc->size - 1 < cy + k ? sc->size - 1 : cy + k;
    for (row = cy - k < 0 ? 0 : cy - k; row <= hi; row++) {
      m = k - abs(cy - row);
      hic = sc->size - 1 < cx + m ? sc->size - 1 : cx + m;
      for (col = cx - m < 0 ? 0 : cx - m; col <= hic; col++) {
        type = sc->entries[sc->size * row + col].type;
        if (type != 0 && type != 0xd) {
          f = cm_ThreatAt(c, col, row, r * sc->cell.x * 2.0);
          if (f > best) {
            best = f;
            *ox = col;
            *oy = row;
          }
        }
      }
    }
  }
  if (best != 0.0f && best > 5.0f)
    return 1;
  return 0;
}
/* 0x4d2450, a callback of the object walk: collects the objects named "sp_ESCAPE" into list[cm_PointCount++] */

char cm_CollectEscapeObject(D3OBJECT *o, void *ctx) {
  D3OBJECT **list = ctx;

  if (stricmp(o->name, "sp_ESCAPE") == 0) {
    list[cm_PointCount] = o;
    cm_PointCount++;
  }
  return 1;
}
/* 0x4d2490, the closest "sp_ESCAPE" object (0x4d2450) to the character c, or 0 (limit 1e6) */

D3OBJECT *cm_NearestEscapeObject(AICHAR *c) {
  D3OBJECT *list[0x20];
  D3VECTOR4 v;
  float best = 1000000.0f;
  float d, dx, dy, dz;
  D3OBJECT *res = 0;
  D3OBJECT *m, *o;
  int i;

  cm_PointCount = 0;
  d3_ForEachObject(d3_DefaultScene, 0, 0xc0, cm_CollectEscapeObject, list);
  m = AI_SCENE(c)->obj;
  d3_PointToWorld(m, &m->pos, &v.v);
  for (i = 0; i < cm_PointCount; i++) {
    o = list[i];
    dx = v.x - o->pos.x;
    dy = v.y - o->pos.y;
    dz = v.z - o->pos.z;
    d = (float)sqrt(dx * dx + dy * dy + dz * dz);
    if (d < best) {
      best = d;
      res = o;
    }
  }
  return res;
}
/* 0x4d2550, a callback: collects the objects "WARE_" whose good (its owner, +0x200) has a holder (cm_WareHolder, the
   original's +0xa) other than the side of the character c into cm_PointList[cm_PointCount++] */

char cm_CollectWareObject(D3OBJECT *o, void *ctx) {
  AICHAR *c = ctx;
  AICHAR *side = cm_SideOf(c);

  if (strncmp(o->name, "WARE_", 5) == 0 &&
      cm_WareHolder((AIOBJ *)o->owner) != side->id)
    cm_PointList[cm_PointCount++] = o;
  return 1;
}
/* 0x4d25a0, the closest object of 0x4d2550 to the character c, or 0 */

D3OBJECT *cm_NearestWareObject(AICHAR *c) {
  D3VECTOR4 v;
  float best = 1000000.0f;
  float d, dx, dy, dz;
  D3OBJECT *res = 0;
  D3OBJECT *m, *o;
  int i, n;

  cm_PointCount = 0;
  d3_ForEachObject(d3_DefaultScene, 0, 0x40, cm_CollectWareObject, c);
  m = AI_SCENE(c)->obj;
  d3_PointToWorld(m, &m->pos, &v.v);
  n = cm_PointCount;
  for (i = 0; i < n; i++) {
    o = cm_PointList[i];
    dx = v.x - o->pos.x;
    dy = v.y - o->pos.y;
    dz = v.z - o->pos.z;
    d = (float)sqrt(dx * dx + dy * dy + dz * dz);
    if (d < best) {
      best = d;
      res = o;
    }
  }
  return res;
}
/* 0x4d2650, a callback: collects the objects "sp_CONQUER*" into cm_PointList[cm_PointCount++] */

char cm_CollectConquerPoint(D3OBJECT *o, void *ctx) {
  (void)ctx;
  if (strncmp(o->name, "sp_CONQUER", 10) == 0)
    cm_PointList[cm_PointCount++] = o;
  return 1;
}
/* 0x4d2680, the conquer point (an "sp_CONQUER" object, cm_CollectConquerPoint) to go for: the least distance to the
   fighter c's body, weighted by the point's owner (10 for an owner of another side (cm_OtherSide), 15 for an
   owner of c's own side other than c, 25 for c itself); 0 when the point chosen is c's own */

D3OBJECT *cm_NearestConquerPoint(AICHAR *c) {
  D3VECTOR4 v;
  float best;
  D3OBJECT *res;
  D3OBJECT *body, *o;
  float d, dx, dy, dz;
  int i;

  best = 1000000.0f;
  res = 0;
  cm_PointCount = 0;
  d3_ForEachObject(d3_DefaultScene, 0, 0x40, cm_CollectConquerPoint, c);
  body = AI_SCENE(c)->obj;
  d3_PointToWorld(body, &body->pos, &v.v);
  for (i = 0; i < cm_PointCount; i++) {
    o = cm_PointList[i];
    dx = v.x - o->pos.x;
    dy = v.y - o->pos.y;
    dz = v.z - o->pos.z;
    d = (float)sqrt(dx * dx + dy * dy + dz * dz);
    if (o->owner != 0 && cm_OtherSide(c, o->owner) != 0)
      d = (float)(d * 10.0);
    else if (o->owner != 0 && cm_OtherSide(c, o->owner) == 0 &&
             o->owner != c)
      d = (float)(d * 15.0);
    else if (o->owner != 0)
      d = (float)(d * 25.0);
    if (d < best) {
      best = d;
      res = o;
    }
  }
  if (res->owner == c)
    res = 0;
  return res;
}
/* 0x4d27a0, builds the fight AI's order chances cm_OrderChancesTbl[6 kinds][5 strength levels][6 orders]: the
   percentages stored one by one, then each row made cumulative (v[k] = v[k] * 0.01 + v[k - 1]), and in each row
   a value equal to an earlier one cleared (an order that adds no chance is never drawn) */

void cm_InitOrderChances(void) {
  int k, b, i, j;

  memset(cm_OrderChancesTbl, 0, sizeof(cm_OrderChancesTbl));
  cm_OrderChancesTbl[0x0] = 10.0f;
  cm_OrderChancesTbl[0x1] = 10.0f;
  cm_OrderChancesTbl[0x4] = 30.0f;
  cm_OrderChancesTbl[0x5] = 50.0f;
  cm_OrderChancesTbl[0x6] = 40.0f;
  cm_OrderChancesTbl[0x7] = 20.0f;
  cm_OrderChancesTbl[0xa] = 20.0f;
  cm_OrderChancesTbl[0xb] = 20.0f;
  cm_OrderChancesTbl[0xc] = 80.0f;
  cm_OrderChancesTbl[0xd] = 20.0f;
  cm_OrderChancesTbl[0x10] = 0;
  cm_OrderChancesTbl[0x11] = 0;
  cm_OrderChancesTbl[0x12] = 70.0f;
  cm_OrderChancesTbl[0x13] = 30.0f;
  cm_OrderChancesTbl[0x16] = 0;
  cm_OrderChancesTbl[0x17] = 0;
  cm_OrderChancesTbl[0x18] = 50.0f;
  cm_OrderChancesTbl[0x19] = 50.0f;
  cm_OrderChancesTbl[0x1c] = 0;
  cm_OrderChancesTbl[0x1d] = 0;
  cm_OrderChancesTbl[0x1e] = 10.0f;
  cm_OrderChancesTbl[0x1f] = 10.0f;
  cm_OrderChancesTbl[0x22] = 30.0f;
  cm_OrderChancesTbl[0x23] = 50.0f;
  cm_OrderChancesTbl[0x24] = 80.0f;
  cm_OrderChancesTbl[0x25] = 20.0f;
  cm_OrderChancesTbl[0x28] = 0;
  cm_OrderChancesTbl[0x29] = 0;
  cm_OrderChancesTbl[0x2a] = 80.0f;
  cm_OrderChancesTbl[0x2b] = 20.0f;
  cm_OrderChancesTbl[0x2e] = 0;
  cm_OrderChancesTbl[0x2f] = 0;
  cm_OrderChancesTbl[0x30] = 60.0f;
  cm_OrderChancesTbl[0x31] = 40.0f;
  cm_OrderChancesTbl[0x34] = 0;
  cm_OrderChancesTbl[0x35] = 0;
  cm_OrderChancesTbl[0x36] = 50.0f;
  cm_OrderChancesTbl[0x37] = 50.0f;
  cm_OrderChancesTbl[0x3a] = 0;
  cm_OrderChancesTbl[0x3b] = 0;
  cm_OrderChancesTbl[0x3c] = 5.0f;
  cm_OrderChancesTbl[0x3e] = 5.0f;
  cm_OrderChancesTbl[0x40] = 20.0f;
  cm_OrderChancesTbl[0x41] = 70.0f;
  cm_OrderChancesTbl[0x42] = 50.0f;
  cm_OrderChancesTbl[0x44] = 10.0f;
  cm_OrderChancesTbl[0x46] = 20.0f;
  cm_OrderChancesTbl[0x47] = 20.0f;
  cm_OrderChancesTbl[0x48] = 80.0f;
  cm_OrderChancesTbl[0x4a] = 20.0f;
  cm_OrderChancesTbl[0x4c] = 0;
  cm_OrderChancesTbl[0x4d] = 0;
  cm_OrderChancesTbl[0x4e] = 70.0f;
  cm_OrderChancesTbl[0x50] = 30.0f;
  cm_OrderChancesTbl[0x52] = 0;
  cm_OrderChancesTbl[0x53] = 0;
  cm_OrderChancesTbl[0x54] = 50.0f;
  cm_OrderChancesTbl[0x56] = 50.0f;
  cm_OrderChancesTbl[0x58] = 0;
  cm_OrderChancesTbl[0x59] = 0;
  cm_OrderChancesTbl[0x5a] = 20.0f;
  cm_OrderChancesTbl[0x5c] = 80.0f;
  cm_OrderChancesTbl[0x5e] = 0;
  cm_OrderChancesTbl[0x5f] = 0;
  cm_OrderChancesTbl[0x60] = 30.0f;
  cm_OrderChancesTbl[0x62] = 70.0f;
  cm_OrderChancesTbl[0x64] = 0;
  cm_OrderChancesTbl[0x65] = 0;
  cm_OrderChancesTbl[0x66] = 40.0f;
  cm_OrderChancesTbl[0x68] = 60.0f;
  cm_OrderChancesTbl[0x6a] = 0;
  cm_OrderChancesTbl[0x6b] = 0;
  cm_OrderChancesTbl[0x6c] = 60.0f;
  cm_OrderChancesTbl[0x70] = 0;
  cm_OrderChancesTbl[0x71] = 0;
  cm_OrderChancesTbl[0x76] = 0;
  cm_OrderChancesTbl[0x77] = 0;
  cm_OrderChancesTbl[0x7a] = 0;
  cm_OrderChancesTbl[0x80] = 0;
  cm_OrderChancesTbl[0x86] = 0;
  cm_OrderChancesTbl[0x88] = 0;
  cm_OrderChancesTbl[0x89] = 0;
  cm_OrderChancesTbl[0x8c] = 0;
  cm_OrderChancesTbl[0x8e] = 0;
  cm_OrderChancesTbl[0x8f] = 0;
  cm_OrderChancesTbl[0x92] = 0;
  cm_OrderChancesTbl[0x94] = 0;
  cm_OrderChancesTbl[0x95] = 0;
  cm_OrderChancesTbl[0x98] = 0;
  cm_OrderChancesTbl[0x9e] = 0;
  cm_OrderChancesTbl[0xa4] = 0;
  cm_OrderChancesTbl[0xa6] = 0;
  cm_OrderChancesTbl[0xa7] = 0;
  cm_OrderChancesTbl[0xaa] = 0;
  cm_OrderChancesTbl[0xac] = 0;
  cm_OrderChancesTbl[0xad] = 0;
  cm_OrderChancesTbl[0xb0] = 0;
  cm_OrderChancesTbl[0xb2] = 0;
  cm_OrderChancesTbl[0xb3] = 0;
  cm_OrderChancesTbl[0x6e] = 40.0f;
  cm_OrderChancesTbl[0x72] = 70.0f;
  cm_OrderChancesTbl[0x74] = 30.0f;
  cm_OrderChancesTbl[0x78] = 20.0f;
  cm_OrderChancesTbl[0x7c] = 10.0f;
  cm_OrderChancesTbl[0x7d] = 70.0f;
  cm_OrderChancesTbl[0x7e] = 30.0f;
  cm_OrderChancesTbl[0x82] = 20.0f;
  cm_OrderChancesTbl[0x83] = 50.0f;
  cm_OrderChancesTbl[0x84] = 100.0f;
  cm_OrderChancesTbl[0x8a] = 100.0f;
  cm_OrderChancesTbl[0x90] = 100.0f;
  cm_OrderChancesTbl[0x96] = 20.0f;
  cm_OrderChancesTbl[0x9a] = 10.0f;
  cm_OrderChancesTbl[0x9b] = 70.0f;
  cm_OrderChancesTbl[0x9c] = 30.0f;
  cm_OrderChancesTbl[0xa0] = 20.0f;
  cm_OrderChancesTbl[0xa1] = 50.0f;
  cm_OrderChancesTbl[0xa2] = 100.0f;
  cm_OrderChancesTbl[0xa8] = 100.0f;
  cm_OrderChancesTbl[0xae] = 100.0f;
  for (b = 0; b < 6 * 5; b += 5) {
    for (i = 0; i < 5; i++) {
      for (k = 0; k < 6; k++) {
        cm_OrderChancesTbl[(b + i) * 6 + k] *= 0.01;
        if (k != 0)
          cm_OrderChancesTbl[(b + i) * 6 + k] +=
              cm_OrderChancesTbl[(b + i) * 6 + k - 1];
      }
    }
  }
  for (b = 0; b < 6; b++) {
    for (i = 0; i < 5; i++) {
      for (j = 0; j < 6; j++) {
        for (k = j + 1; k < 6; k++) {
          if (cm_OrderChancesTbl[(b * 5 + i) * 6 + k] ==
              cm_OrderChancesTbl[(b * 5 + i) * 6 + j])
            cm_OrderChancesTbl[(b * 5 + i) * 6 + k] = 0;
        }
      }
    }
  }
}
/* 0x4d2c00, the row of cm_OrderChancesTbl the fight AI draws the orders of side from: the kind by the fight flags (bit 0 /
   1 / 2, then side being the attacker cm_FightAttacker or the defender cm_FightDefender; 6 for neither), the level
   0 .. 4 by the ratio of the side's own strength to the enemy's (the sums of cm_FightStrength over the fighters still
   standing, lifeState neither 0 nor 4) against 1.75 / 1.25 / 0.75 / 0.5; the defender holding against the attacker's
   "sp_CONQUER" flags gets level 1 for one taken, 0 for two or three */

float *cm_OrderChancesFor(AICHAR *side) {
  int kind;
  float def, att, r;
  D3VECTOR4 v;
  AICHAR *o;
  int i, cnt, lvl;

  kind = 6;
  if ((cm_FightRecord->fight.flags & CM_FIGHT_AMBUSH) && cm_FightAttacker == side)
    kind = 0;
  else if ((cm_FightRecord->fight.flags & CM_FIGHT_AMBUSH) && cm_FightDefender == side)
    kind = 1;
  else if ((cm_FightRecord->fight.flags & CM_FIGHT_ASSAULT) && cm_FightAttacker == side)
    kind = 2;
  else if ((cm_FightRecord->fight.flags & CM_FIGHT_ASSAULT) && cm_FightDefender == side)
    kind = 3;
  else if ((cm_FightRecord->fight.flags & CM_FIGHT_PATROL) && cm_FightAttacker == side)
    kind = 4;
  else if ((cm_FightRecord->fight.flags & CM_FIGHT_PATROL) && cm_FightDefender == side)
    kind = 5;
  def = 0.0f;
  for (i = 0; i < 16; i++) {
    if (cm_FightRecord->fight.defenders[i] != -1) {
      o = cm_FindFighter(cm_FightRecord->fight.defenders[i]);
      if (o->lifeState != 0 && o->lifeState != 4)
        def = cm_FightStrength(o) + def;
    }
  }
  att = 0.0f;
  for (i = 0; i < 16; i++) {
    if (cm_FightRecord->fight.attackers[i] != -1) {
      o = cm_FindFighter(cm_FightRecord->fight.attackers[i]);
      if (o->lifeState != 0 && o->lifeState != 4)
        att = cm_FightStrength(o) + att;
    }
  }
  cnt = 0;
  for (i = 0; i < cm_FlagObjectCount; i++) {
    if (strstr(cm_FlagObjects[i]->name, "sp_CONQUER") != 0) {
      d3_PointToWorld(cm_FlagObjects[i], &cm_FlagObjects[i]->pos, &v.v);
      o = cm_FlagObjects[i]->owner;
      if (o != 0 && cm_SideOf(o) == cm_FightAttacker)
        cnt++;
    }
  }
  if (side == cm_FightAttacker)
    r = att / def;
  else
    r = def / att;
  if (r >= 1.75f)
    lvl = 4;
  else if (r >= 1.25f)
    lvl = 3;
  else if (r >= 0.75f)
    lvl = 2;
  else if (r >= 0.5f)
    lvl = 1;
  else
    lvl = 0;
  if (side == cm_FightDefender) {
    if (cnt == 1)
      lvl = cnt;
    else if (cnt == 2 || cnt == 3)
      lvl = 0;
  }
  return &cm_OrderChancesTbl[(kind * 5 + lvl) * 6];
}
/* 0x4d2e30, how well the fighter c suits the order 0 .. 5 (the fight AI gives each order drawn to the fighter rated
   highest): 0 (attack) its strength (cm_FightStrength) times 1, 0.5 when it has an order already, 0.2 with a used-up
   weapon; 1 the inverse (1 / strength times 0.4, 0.5 with another order, 1 while on order 1 or with a used-up weapon);
   2 1 on order 2, else 0.5; 3 1; 4 / 5 0.2 on order 2, else 1 / its health ratio (gm_HealthRatio); 0 for others */

float cm_OrderRating(AICHAR *c, int order) {
  float r;
  float f;
  int kind;
  unsigned char cur;

  r = 0.0f;
  switch (order) {
  case 0:
    if (c->formation == 0)
      f = 1.0f;
    else
      f = 0.5f;
    kind = cm_CharWeapon(c)->kind;
    if ((kind == AI_WEAPON_KIND_SHOTS || kind == AI_WEAPON_KIND_THROWS) && cm_CharWeaponItem(c)->weapon.usesLeft <= 0)
      f = 0.2f;
    r = cm_FightStrength(c) * f;
    break;
  case 1:
    cur = c->formation;
    if (cur == 1)
      f = 1.0f;
    else {
      f = 0.4f;
      if (cur != 0)
        f = 0.5f;
    }
    kind = cm_CharWeapon(c)->kind;
    if ((kind == AI_WEAPON_KIND_SHOTS || kind == AI_WEAPON_KIND_THROWS) && cm_CharWeaponItem(c)->weapon.usesLeft <= 0)
      f = 1.0f;
    r = f / cm_FightStrength(c);
    break;
  case 2:
    if (c->formation != 2)
      r = 0.5f;
    else
      r = 1.0f;
    break;
  case 4:
  case 5:
    if (c->formation == 2)
      r = 0.2f;
    else
      r = 1.0f / gm_HealthRatio(c);
    break;
  case 3:
    r = 1.0f;
    break;
  }
  return r;
}
/* 0x4d2f80, gives the fighters of the leading character side (cm_FightAttacker: the attackers, else the defenders of
   the fight record) their orders: once per fighter an order 0 .. 5 is drawn (util_RandomF against
   cm_OrderChancesFor) and given (AICHAR.formation) to the fighter still without a new order rated best for it
   (cm_OrderRating), a fighter holding an order already only on a second roll above 0.25; then each fighter carries
   out its order (cm_CarryOutOrder, with the leader's member state cm_FightCuts). The port's: the order is drawn from
   the fight's generator (cm_RandomFloat), as every machine gives the orders alike (cm_FightTick); the
   original drew rand() on each member's machine */

void cm_GiveFightOrders(AICHAR *side) {
  AICHAR *c[16];
  int *ids;
  float *row;
  CMMEMBERSTATE *cut;
  AICHAR *sel;
  float r, best, w;
  int i, j, order, n, left, selidx;

  n = 0;
  selidx = 0;
  order = 0;
  cut = 0;
  row = cm_OrderChancesFor(side);
  for (i = 0; i < cm_FightRecord->used; i++) {
    if (cm_FightRecord->members[i] == (int)side->netId) {
      cut = &cm_FightCuts[i];
      break;
    }
  }
  if (side == cm_FightAttacker)
    ids = cm_FightRecord->fight.attackers;
  else
    ids = cm_FightRecord->fight.defenders;
  for (i = 0; i < 16; i++) {
    if (ids[i] != -1) {
      c[i] = cm_FindFighter(ids[i]);
      n++;
    } else
      c[i] = 0;
  }
  for (left = n; left > 0; left--) {
    r = (float)cm_RandomFloat();
    for (j = 0; j < 6; j++) {
      if (r <= row[j]) {
        order = j;
        break;
      }
    }
    best = -1.0f;
    for (i = 0; i < 16; i++) {
      if (c[i] != 0) {
        w = cm_OrderRating(c[i], order);
        if (w > best) {
          best = w;
          selidx = i;
        }
      }
    }
    sel = c[selidx];
    if (sel->formation == 0 || cm_RandomFloat() > 0.25) {
      sel->formation = (unsigned char)order;
      c[selidx] = 0;
    }
  }
  for (i = 0; i < 16; i++) {
    if (ids[i] != -1)
      cm_CarryOutOrder(cut, cm_FindFighter(ids[i]));
  }
}
/* 0x4d3120, the formation order for the character c of the fight record rec by its formation type (AICHAR.formation):
   0 the best free cell near the character for a kind 2 weapon (cm_MostThreatenedCellNear), else the closest selected
   enemy (cm_NearestEnemy), then cm_OrderAttack; 1 the closest "WARE_" object (cm_NearestWareObject) -> cm_OrderWare3;
   2 the closest "sp_CONQUER" point (cm_NearestConquerPoint) -> cm_OrderConquer; 3 cm_OrderWait; 4 cm_OrderToBestCell;
   5 the closest "sp_ESCAPE" object (cm_NearestEscapeObject) -> cm_OrderEscape */

void cm_CarryOutOrder(CMMEMBERSTATE *rec, AICHAR *c) {
  D3SM *sc;
  AIWEAPON *k;
  AICHAR *e;
  D3OBJECT *o;
  int x, y;
  float h;

  if (c != 0 && AI_SCENE(c) != 0) {
    if (c->lifeState == 0)
      return;
    if (cm_Gone(c))
      return;
  }
  switch (c->formation) {
  case 0:
    k = cm_CharWeapon(c);
    if ((k->kind == AI_WEAPON_KIND_SHOTS || k->kind == AI_WEAPON_KIND_THROWS) && cm_CharWeaponItem(c)->weapon.usesLeft <= 0)
      return;
    if (k->kind == AI_WEAPON_KIND_THROWS) {
      sc = d3_DefaultScene->hmap;
      if ((char)d3_GetHeightAt(sc, &AI_SCENE(c)->obj->pos, &x, &y, &h) == 0)
        return;
      if (cm_MostThreatenedCellNear(c, x, y, (int)(500.0f / sc->cell.x), &x,
                                    &y) == 0)
        return;
      cm_OrderAttack(rec, c, 0, x, y);
      return;
    }
    e = cm_NearestEnemy(c);
    if (e == 0)
      return;
    cm_OrderAttack(rec, c, e, 0, 0);
    return;
  case 5:
    o = cm_NearestEscapeObject(c);
    if (o == 0)
      return;
    cm_OrderEscape(rec, c, o);
    return;
  case 1:
    o = cm_NearestWareObject(c);
    if (o == 0)
      return;
    cm_OrderWare(rec, c, o);
    return;
  case 2:
    o = cm_NearestConquerPoint(c);
    if (o == 0)
      return;
    cm_OrderConquer(rec, c, o);
    return;
  case 4:
    cm_OrderToBestCell(rec, c);
    return;
  case 3:
    cm_OrderWait(rec, c);
    return;
  }
}
/* 0x4d3300, a character falls: the sound "Koerperfaellt" and a blood puddle "ub_Blutlache" (random turn) at its place */

void cm_FallDownAction(CHACTION *a) {
  D3VECTOR rot;
  D3OBJECT *b;

  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  rot.y = (float)(cm_CutRandom(0x168) * 3.14159274f * 0.005555555555555556);
  cm_FightSample(0, "Koerperfaellt", 1, 0x3f, 0x7f, 0, 0);
  b = d3_CreateObject(0, &ch_ActBody(a)->obj->pos, &rot, "ub_Blutlache");
  d3t_PlayAnim(b, "sonstiges\\ub_Blutlache.baf", 0x12);
}
/* 0x4d3390, the death of the fighter c once its health ratio (gm_HealthRatio) is below 0.05: blood spray at the body
   (d3t_CreateBlood), its actions stopped and the fall queued (cm_FallDownAction with the sound "kampf/todumfallen"),
   lifeState 0, the body's kind cleared, the cry "Schmerzschrei", healthOffset set below zero (-life - 20 with a chance
   of a half, text 0x1181, else 10 - life, text 0x1182) and the text shown; a ware it carried (cm_FightWares) is put at
   the body, shown and handed to the defender. Returns 1, 0 while it lives */

int cm_CheckDeath(AICHAR *c) {
  char buf[0x100];
  CHACTION *a;
  D3OBJECT *ware;

  cm_CharWeapon(c);
  if (gm_HealthRatio(c) < 0.05) {
    d3t_CreateBlood(AI_SCENE(c)->obj, 0x40, 0.25f, 0.1f, 0.14f, 55.0f);
    ch_StopActions(AI_SCENE(c));
    a = ch_AddActionCB(AI_SCENE(c), CH_CB_FALL_DOWN, 0x14, 0x36, 1);
    strcpy(a->animName, "kampf/todumfallen");
    c->lifeState = 0;
    AI_SCENE(c)->obj->kind = 0;
    cm_FightSample(0, "Schmerzschrei", 1, 0x3f, 0x7f, 0, 0);
    if (cm_CutRandom(100) > 50) {
      c->healthOffset = (int)(-(int)c->vitality - 20.0);
      txt_Format(buf, TXT_K_C2C_EVENTS_PHASE_2_STIRBT, c->id);
    } else {
      c->healthOffset = (int)(10.0 - (int)c->vitality);
      txt_Format(buf, TXT_K_C2C_EVENTS_PHASE_2_WIRD_OHNMAECHTIG, c->id);
    }
    ware = *cm_FightWare(c);
    if (ware != 0) {
      d3_SetWorldPosRot(ware, &AI_SCENE(c)->obj->pos, &AI_SCENE(c)->obj->matrix);
      d3if_Show(ware, 1);
      *cm_FightWare(c) = 0;
      cm_SetWareHolder(cm_ObjectOwner(ware), cm_FightDefender->id);
    }
    cm_FightStatus(buf);
    return 1;
  }
  return 0;
}

/* 0x4d3550, the hit action of the fight (queued on the hitter, a's hit record): a hit counts only while the victim's
   body is within the range of the hitter's weapon; a used-up weapon item of the player's fight is synced (its uses
   field -1); a damage shows (cm_ShowDamage) with the pain voice "_K_C2C_SCHMERZ" of the victim's side (3 in 10) or
   the cry "Schmerzschrei" (3 in 10); while both stand, the sound of the hitter's weapon ("Treffer" for a hit, else
   "Daneben_s" of the sword / dagger bank, "schuss_s" for the pistol), then, unless the victim dies (cm_CheckDeath),
   blood and a random flinch "kampf/arm_greifen" / "kampf/bauch_greifen" for a hit (the weapon 0x16e stuns: lifeState 4,
   text 0x1188), "kampf/ausweichen_seite" (pistol, 0x160) or "kampf/stich_abwehr" for a miss, when the victim is idle */

void cm_HitAction(CHACTION *a) {
  int damage, ok;
  AIWEAPON *hw, *vw;
  char anims[2][0x20] = {"kampf/arm_greifen", "kampf/bauch_greifen"};
  char buf[0x100];
  AICHAR *victim, *hitter;
  int rnd;

  hitter = cm_FindFighter(a->hit.hitter);
  ok = 1;
  victim = cm_FindFighter(a->hit.victim);
  damage = a->hit.damage;
  vw = cm_CharWeapon(victim);
  hw = cm_CharWeapon(hitter);
  ch_GetHMap(AI_SCENE(victim));
  if (hw == 0 || cm_CharObjDistXZ(hitter, AI_SCENE(victim)->obj) > hw->range) {
    damage = 0;
    ok = 0;
  }
  if (hw->kind == AI_WEAPON_KIND_SHOTS || hw->kind == AI_WEAPON_KIND_THROWS)
    cm_FightUseWeapon(hitter);
  /* the port's: a blow that lands once the fight is decided (cm_Sim) does nothing more; the original's counted until
     each machine left the fight's scene at its own frame */
  if (cm_Sim.phase != CM_FIGHT_RUNNING)
    return;
  if (damage != 0) {
    rnd = cm_CutRandom(10);
    if (cm_SideOf(victim) == cm_FightAttacker)
      cm_ShowDamage(victim, damage, 1);
    else
      cm_ShowDamage(victim, damage, 2);
    if (rnd > 8) {
      if (a->hit.sideId != (int)cm_FightAttacker->netId)
        cm_FightVoice(victim->id, cm_AttackerPainVoices, "_K_C2C_SCHMERZ", -1,
                       500);
      else
        cm_FightVoice(victim->id, cm_DefenderPainVoices, "_K_C2C_SCHMERZ", -1,
                       500);
    } else if (rnd > 5)
      cm_FightSample(0, "Schmerzschrei", 1, 0x3f, 0x7f, 0, 0);
  }
  if (victim->lifeState != 0 && hitter->lifeState != 0 && ok != 0) {
    if (hw->id == ob_RAPIER || hw->id == ob_GROSSSCHWERT) {
      if (damage != 0)
        cm_FightSample(0, "Treffer", 1, 0x3f, 0x7f, 0, 0);
      else
        cm_FightSample(cm_SwordSounds, "Daneben_s", 1, 0x3f, 0x7f, 0, 0);
    } else if (hw->id == ob_DOLCH || hw->id == ob_GIFTDOLCH || hw->id == ob_SCHATTENDOLCH) {
      if (damage != 0)
        cm_FightSample(0, "Treffer", 1, 0x3f, 0x7f, 0, 0);
      else
        cm_FightSample(cm_DaggerSounds, "Daneben_s", 1, 0x3f, 0x7f, 0, 0);
    } else if (hw->id == ob_PISTOLE)
      cm_FightSample(cm_PistolSounds, "schuss_s", 1, 0x3f, 0x7f, 0, 0);
    else if (hw->id == ob_ARMBRUST) {
      if (damage != 0)
        cm_FightSample(0, "Treffer", 1, 0x3f, 0x7f, 0, 0);
    } else if (hw->id == 0)
      cm_FightSample(0, "Treffer", 1, 0x3f, 0x7f, 0, 0);
    if (cm_CheckDeath(victim) == 0) {
      if (damage != 0) {
        d3t_CreateBlood(AI_SCENE(victim)->obj, 0x40, 0.25f, 0.1f, 0.14f, 55.0f);
        if (AI_SCENE(victim)->actions == 0 ||
            AI_SCENE(victim)->actions->type == 0x3b) {
          ch_StopActions(AI_SCENE(victim));
          ch_QueueAnimSpeed(AI_SCENE(victim), anims[cm_CutRandom(2)], 1, 1.4f);
        }
        if (hw->id == ob_GIFTDOLCH) {
          victim->lifeState = 4;
          txt_Format(buf, TXT_K_C2C_EVENTS_PHASE_2_GIFTDOLCH, vw->unitName,
                     victim->id);
          cm_FightStatus(buf);
        }
      } else if (AI_SCENE(victim)->actions == 0 ||
                 AI_SCENE(victim)->actions->type == 0x3b) {
        ch_StopActions(AI_SCENE(victim));
        if (hw->id == ob_PISTOLE || hw->id == ob_ARMBRUST)
          ch_QueueAnimSpeed(AI_SCENE(victim), "kampf/ausweichen_seite", 1, 1.4f);
        else
          ch_QueueAnimSpeed(AI_SCENE(victim), "kampf/stich_abwehr", 1, 1.4f);
      }
    }
  }
}
/* 0x4d3980, an explosion event: the fuse sound "ZuendschnurBrennt_l_01", the attacker's worker count synced, 0x4ce290 */

void cm_LayBombAction(CHACTION *ev) {
  AICHAR *att = cm_FindFighter(ev->pot.thrower);
  AIWEAPON *k;

  k = cm_CharWeapon(att);
  cm_LayBomb(&AI_SCENE(att)->obj->pos);
  cm_FightSample(cm_BombSounds, "ZuendschnurBrennt_l_01", 3, 0x3f, 0x7f, 0, 0);
  if (k->kind == AI_WEAPON_KIND_SHOTS || k->kind == AI_WEAPON_KIND_THROWS)
    cm_FightUseWeapon(att);
}
/* 0x4d3a30, a bomb event: for the player's side the thrower's used weapon item is synced (its uses field -1),
   then a grenade (cm_ThrowGrenade, 0x4ce5d0) is thrown from the thrower's body to the cell aimed at */

void cm_ThrowBombAction(CHACTION *ev) {
  CHACTION *b = ev;
  AICHAR *att = cm_FindFighter(b->bomb.thrower);

  cm_FightUseWeapon(att);
  cm_ThrowGrenade(&AI_SCENE(att)->obj->pos, b->bomb.x, b->bomb.y);
}
/* 0x4d3ac0, a fighter's cheer (fight command 1, cm_FightSlotCheer with "gestik/jubeln"): the cheering character's
   model is hidden (ch_SetVisible, 0x402480) */

void cm_CheerAction(CHACTION *ev) {
  CHACTION *b = ev;

  ch_SetVisible(AI_SCENE(cm_FindFighter(b->cheer.fighter)), 0);
}
/* 0x4d3ae0, the end of a pick-up (fight command 4, cm_FightSlotPickUp): the object picked up gets the fight's
   attacker side as its holder (cm_SetWareHolder, the original's AIOBJ.belongsTo), is carried by the fighter
   (cm_FightWares) and hidden on the ground. The port's: it writes only the fight's own state, which steps by the
   tick on every machine (sv_SimTick) */

void cm_PickUpAction(CHACTION *ev) {
  CHACTION *b = ev;
  AICHAR *att = cm_FindFighter(b->pickUp.fighter);
  D3OBJECT *o = CH_ACTION_OBJECT(b);
  AIOBJ *p;

  p = cm_ObjectOwner(o);
  if (p != 0) {
    cm_SetWareHolder(p, cm_FightAttacker->id);
    *cm_FightWare(att) = o;
  }
  d3if_ShowTree(o, 0);
}
/* 0x4d3b30, decides the fight of rec: the winner known already (cm_FightWinner), else the attacker cm_FightAttacker
   when no attacker of rec stands any more (lifeState neither 0 nor 4, not gone: cm_Gone), the defender
   cm_FightDefender when no defender does, and the defender too when the attacker's side owns every "sp_CONQUER" flag;
   the winner's cutscene entry (cm_FightOrderSlot, the record of the first leader of cm_FightRecord) is sent with state
   5 (cm_SendFightOrder). Returns the winner, 0 while the fight goes on */

AICHAR *cm_CheckFightWinner(CMPARTY *rec) {
  AICHAR *winner;
  int flags, owned;
  int nDef, nAtt;
  D3VECTOR4 v;
  CMFIGHTORDER entry;
  AICHAR *c;
  CMFIGHTORDER *slot;
  int i, n;

  winner = 0;
  owned = 0;
  flags = 0;
  if (cm_FightWinner != 0)
    return cm_FightWinner;
  nDef = 0;
  for (i = 0; i < 16; i++) {
    if (rec->fight.defenders[i] != -1) {
      c = cm_FindFighter(rec->fight.defenders[i]);
      if (c->lifeState != 0 && c->lifeState != 4 && !cm_Gone(c))
        nDef++;
    }
  }
  nAtt = 0;
  for (i = 0; i < 16; i++) {
    if (rec->fight.attackers[i] != -1) {
      c = cm_FindFighter(rec->fight.attackers[i]);
      if (c->lifeState != 0 && c->lifeState != 4 && !cm_Gone(c))
        nAtt++;
    }
  }
  if (nAtt <= 0)
    winner = cm_FightAttacker;
  else if (nDef <= 0)
    winner = cm_FightDefender;
  for (i = 0; i < cm_FlagObjectCount; i++) {
    if (strstr(cm_FlagObjects[i]->name, "sp_CONQUER") != 0) {
      d3_PointToWorld(cm_FlagObjects[i], &cm_FlagObjects[i]->pos, &v.v);
      flags++;
      c = cm_FlagObjects[i]->owner;
      if (c != 0 && cm_SideOf(c) == cm_FightAttacker)
        owned++;
    }
  }
  if (flags != 0 && owned == flags)
    winner = cm_FightDefender;
  if (winner != 0) {
    n = cm_FightRecord->used;
    for (i = 0; i < n && cm_FightRecord->members[i] == -1; i++)
      ;
    slot = cm_FightOrderSlot(&cm_FightCuts[i], winner);
    entry = *slot;
    entry.charId = winner->netId;
    entry.state = 5;
    cm_SendFightOrder(cm_FightCuts[i].memberId, &entry);
  }
  return winner;
}

/* 0x4d3d10, loot of a won fight: a random share (0.07 + 0.001 * 0 .. 49 of the loser's goods value 0x509e60, at
   most 0x9c400) is moved from the loser's record to the winner's (money message 0x4c47e0), then each object of the
   loser's stock (0x4ffe90 list 1) is moved to the winner (0x4c4880, 80 .. 99 % of its count) and its price added; the
   value goes to the winner's record (0x506430, AIPLAYERREC.lootTakings) */
/* the loot's draw: the fight's generator, but in a shared region (an attack of a shared kind's, he_c.c he_RunAttack,
   which loots without a fight) the region's stream: the fight's generator is its members' machines' alone */
static unsigned int cm_LootRandom(unsigned int n) {
  return ai_InShared() ? util_Random((unsigned short)n) : cm_CutRandom(n);
}

int cm_LootStock(AIBLD *a, AIBLD *b, AICHAR *d, AICHAR *t) {
  AIOBJ *oa, *ob, *q;
  AIPLAYERREC *fin;
  int cnt, v;

  oa = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
  ob = gm_Query(AI_BLD_OBJECTS(a), 2, 6, 0, ob_LAGERFLAECHE);
  v = gm_CharCash(t);
  v = v < 0 ? 0 : v;
  v = v < 0x9c400 ? v : 0x9c400;
  v = (int)(((double)(unsigned int)cm_LootRandom(0x32) * 0.001 + 0.07) * v);
  cm_SendMoveGoods(d->netId, t->netId, ai_TownSlot, v);
  if (ob != 0 && oa != 0) {
    for (q = gm_Query(AI_OBJ_LINKS(ob)->list, 1, 5); q != 0; q = gm_QueryNext()) {
      cnt = (int)(((double)(unsigned int)(cm_LootRandom(0x14) + 0x50) * 0.01) *
                  (double)q->count);
      if (cnt < 1)
        cnt = 1;
      cm_SendExSellObject(oa->objId, ob->objId, q->proto, cnt, ai_TownSlot, 0);
      v = (int)(gm_GoodsPrice(q->proto, ai_TownSlot) * cnt + v);
    }
  }
  fin = gm_PlayerRecord(d);
  if (fin != 0)
    fin->lootTakings += v;
  return v;
}
/* 0x4d3ea0, the loot of the carts of a won fight: for each of the 3 cart ids (CMPARTY.carts), the goods of the
   cart (0x4ffe90 chains) go to the winner (0x4c4880, at least 1, f of the count; a free pick-up with b == 0) and their
   price is added; with no winner record half of the value goes to the money message 0x4c47e0; the value goes to the
   record of the attacker side (0x506430, AIPLAYERREC.lootTakings) */
int cm_LootCarts(CMPARTY *a, AIBLD *b, AICHAR *d, float f) {
  AIOBJ *ob, *q, *p;
  AIPLAYERREC *fin;
  int cnt, i;
  int dmg = 0;
  float x;

  if (cm_FightAttacker == 0 || cm_FightDefender == 0)
    return 0;
  {
    ob = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    for (i = 0; i < 3; i++) {
      if (a->fight.carts[i] != -1) {
        p = gm_Query(0, 2, 7, 1, a->fight.carts[i]);
        p = gm_Query(AI_OBJ_LINKS(p)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
        for (q = gm_Query(AI_OBJ_LINKS(p)->list, 1, 5); q != 0; q = gm_QueryNext()) {
          gm_ObjectBuildingOwner(q);
          x = (float)q->count * f;
          if (1.0f > x)
            x = 1.0f;
          cnt = (int)x;
          if (ob != 0)
            cm_SendExSellObject(ob->objId, q->heldBy, q->proto, cnt, ai_TownSlot,
                                0);
          else
            cm_SendExSellObject(-1, q->heldBy, q->proto, cnt, ai_TownSlot, 0);
          dmg = (int)(gm_GoodsPrice(q->proto, ai_TownSlot) * cnt + dmg);
        }
        if (ob == 0) {
          dmg = (int)(dmg * 0.5);
          cm_SendMoveGoods(d->netId, -1, ai_TownSlot, dmg);
        }
        fin = gm_PlayerRecord(cm_FightAttacker);
        if (fin != 0)
          fin->lootTakings += dmg;
      }
    }
  }
  return dmg;
}
/* 0x4d4050, the fight role of a building kind (first byte of its 0x24d-byte record): 0x13 -> 0, 0x10 -> 1, 4 -> 2, else 0 */

int cm_FightRole(AIBLD *b) {
  const AIBLDPROTO *t = &ai_BldProtos[b->type];

  if (t->kind == gt_STADTWACHE)
    return 0;
  if (t->kind == gt_RAEUBERLAGER)
    return 1;
  return t->kind == gt_DIEBESGILDE ? 2 : 0;
}
/* 0x4d4090, the loot list of a won fight: for each of the 3 cart ids at +0x100 of cm_FightRecord the goods (mode 0 all,
   1 only those of the player, 2 only the others) get a cell of 5 per row (120 x 96 pixels from x, y): their picture
   (0x525 frame, 0xdf + id), the count "%i " plus a suffix, the value "%T"; returns the sum of the values */

int cm_LootList(int x, int y, int mode) {
  int i;
  int j = 0;
  int total = 0;
  int px, py;
  int t, t2;
  AIOBJ *q;
  char buf[0x100];

  for (i = 0; i < 3; i++) {
    if (cm_FightRecord->fight.carts[i] == -1)
      continue;
    q = gm_Query(0, 2, 7, 1, cm_FightRecord->fight.carts[i]);
    q = gm_Query(AI_OBJ_LINKS(q)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
    for (q = gm_Query(AI_OBJ_LINKS(q)->list, 1, 5); q != 0; q = gm_QueryNext()) {
      if (mode != 0 && !(mode == 1 && cm_WareHolder(q) == ai_PlayerId) &&
          !(mode == 2 && cm_WareHolder(q) != ai_PlayerId))
        continue;
      px = x + (j % 5) * 120;
      py = y + (j / 5) * 96;
      d2_WinOpenPic(px, py, 0x525, d2_LastWindow);
      d2_WinOpenPic(px, py, q->proto + 0xdf, d2_LastWindow);
      t = d2_CreateWinText(px - 0x10, py - 0xf, "", d2_LastWindow);
      d2_Objs_ptr[t].font = 0x56;
      d2_Objs_ptr[t].w = 0x50;
      d2_Objs_ptr[t].centred = 1;
      sprintf(buf, "%i ", q->count);
      strcat(buf, txt_Ptrs[TXT_MISC_STUFF_PIECES]);
      d2_SetObjText(t, buf);
      t2 = d2_CreateWinText(px - 0x10, py + 0x34, "", d2_LastWindow);
      d2_Objs_ptr[t2].font = 0x56;
      d2_Objs_ptr[t2].w = 0x50;
      d2_Objs_ptr[t2].centred = 1;
      txt_Format(buf, (intptr_t)"%T",
                 (int)gm_GoodsPrice(q->proto, ai_TownSlot) * q->count);
      d2_SetObjText(t2, buf);
      total = (int)(gm_GoodsPrice(q->proto, ai_TownSlot) * q->count + total);
      j++;
    }
  }
  return total;
}
/* 0x4d4340, the portrait row of the fight: for each of the 16 ids (-1 = none) a column (width = (0x6ed980 + 8 - 0x30) /
   (count + 1), 6 per row, rows of 100 pixels from x, y) with the frame 0x5da, the portrait, the health bar (0x504e00),
   the name and health text ("%1N1 %i%"), the building icon and the state icon (0x3b / 0x37) of the character */

void cm_FightPortraits(int *ids, int x, int y) {
  int i, n = 0;
  int w, px, py, v, t, f, ic;
  AICHAR *c;
  AIWEAPON *o;
  char buf[0x100];

  for (i = 0; i < 16; i++) {
    if (ids[i] != -1)
      n++;
  }
  w = (d2_LastWindowPtr->w - 0x30) / (n + 1);
  for (i = 0; i < 16; i++) {
    if (ids[i] == -1)
      continue;
    c = cm_FindFighter(ids[i]);
    px = (i % 6 + 1) * w + x;
    py = y + i / 6 * 100;
    d2_WinOpenPic(px - 0x10, py, 0x5da, d2_LastWindow);
    d2_WinOpenPic(px - 4, py, gm_Portrait(c), d2_LastWindow);
    v = gm_SkillPoints(c, 3);
    sv_ValueBar(px, py + 0x3c, (int)(double)(float)v, 0x4eb);
    t = d2_CreateWinText(px - 0x24, py - 0x11, "", d2_LastWindow);
    d2_Objs_ptr[t].w = 0x78;
    d2_Objs_ptr[t].centred = 1;
    d2_Objs_ptr[t].font = 0x56;
    txt_Format(buf, (intptr_t)"%1N1 %i%", c->id,
               (int)(gm_HealthRatio(c) * 100.0));
    d2_SetObjText(t, buf);
    o = cm_CharWeapon(c);
    if (o != 0 && o->id != 0) {
      ic = d2_WinOpenPic(px + 0x28, py + 0xf, o->id + 0xdf, d2_LastWindow);
      d2_ScaleObject(ic, -2);
    }
    if (c->lifeState == 0) {
      f = (int)-c->vitality;
      if ((double)c->healthOffset == (double)f - 20.0)
        d2_WinOpenPic(px, py + 6, 0x3b, d2_LastWindow);
      else
        d2_WinOpenPic(px, py + 6, 0x37, d2_LastWindow);
    }
  }
}
/* 0x4d4540, the dialog "cutscenes\combat_start" that ends a fight (a: the fight record; its flags bits 2 / 1 / 4 pick the
   text): when the attacker is a player's character, the line of the winner (texts 0x1138 .. 0x113c, 0x1125 + role),
   the portrait row (cm_FightPortraits) and two buttons (1: settle); then, for a raid in the open (flags bit 0) not
   settled yet: a player defender sees the carts' loot (cm_LootList, their value at 10 / 50 / 80 per cent) and picks the
   share 10 / 50 / 90 (taken when random 10 .. 99 is at most it, else refused), or the AI side picks one at random when
   it fights no defenders or its random 0 .. 4 is above the escort. The loot goes through cm_LootCarts into
   cm_FightLootValue (-1: refused), cm_FightSettled = 1 when it was taken. Returns 1 when the fight goes on.
   The port's: the dialog of this machine's player alone, while the start dialog's phase of the fight's run is open;
   it returns his answer (cm_FightSettle, which draws on every machine): the attacker's 1 settles, the defender's
   10 / 50 / 90 offers that share */

int cm_FightStartDialog(CMPARTY *a) {
  int mine = ai_Chars[ai_PlayerId].netId;
  int res = 0;
  int st = 0;
  int line = 0;
  int win, role, i, n, r, v, sel, k, total;
  int b1, b2, b3, b4;
  AIBLD *place, *home;
  float fv;
  HEEVENT *job;
  void *bld;

  win = d2_OpenForm(0, 0, "cutscenes\\combat_start");
  d2_PlaceMainWindow(win, 3);
  place = gm_BuildQuery(1, 1, a->targetId);
  home = gm_BuildQuery(1, 1, a->fight.attackerBld);
  role = cm_FightRole(home);
  d2_SetForm(win, 1);
  if (ai_IsLocalPlayer(cm_FightAttacker) && (int)cm_FightAttacker->netId == mine) {
    if (a->fight.flags & CM_FIGHT_ASSAULT) {
      io_PrintText(TXT_K_B1_EVENT_LOCATION, role + TXT_K_ALLGEMEIN_ORGAS, home,
                   cm_FightDefender->id, place);
      d2_SetForm(win, 2);
      line = io_PrintText(TXT_K_B1_EVENT_LOCATION + 2, cm_FightDefender->id,
                          place);
    } else if (a->fight.flags & CM_FIGHT_AMBUSH) {
      for (i = 0; i < 3; i++) {
        if (a->fight.carts[i] != -1)
          st++;
      }
      fv = gm_GetSkill(cm_FightAttacker, 3);
      io_PrintText(TXT_K_B1_EVENT_TRANSPORT, home, cm_FightDefender->id);
      d2_SetForm(win, 2);
      io_PrintText(TXT_K_B1_EVENT_TRANSPORT + 1, st, TXT_OBJ_KARREN_NAME);
      if (fv >= 0.5) {
        if (a->fight.escort != 0)
          io_PrintText(TXT_K_B1_EVENT_TRANSPORT_ESKORTE);
        else
          io_PrintText(TXT_K_B1_EVENT_TRANSPORT_ESKORTE + 1);
      }
      if (fv >= 0.75) {
        v = gm_SkillPoints(cm_FightDefender, 3);
        r = (int)(v * 0.023809524f);
        if (r > 4)
          r = 4;
        r = r < 0 ? 0 : r;
        io_PrintText(TXT_K_B1_EVENT_TRANSPORT + 3,
                     r + TXT_K_ALLGEMEIN_AUSBILDUNG);
      }
      if (cm_FightDefender->sex == 0)
        line = io_PrintText(TXT_K_B1_EVENT_TRANSPORT_FRAGE,
                            TXT_K_B1_EVENT_TRANSPORT_FREUND);
      else
        line = io_PrintText(TXT_K_B1_EVENT_TRANSPORT_FRAGE,
                            TXT_K_B1_EVENT_TRANSPORT_FREUND + 1);
    } else if (a->fight.flags & CM_FIGHT_PATROL) {
      io_PrintText(TXT_K_B1_EVENT_PATROL, home, cm_FightDefender->id);
      d2_SetForm(win, 2);
      line =
          io_PrintText(TXT_K_B1_EVENT_PATROL + 1, cm_FightDefender->id, place);
    }
    d2_SetForm(win, 1);
    io_PrintText(TXT_K_B1_EVENT_TRANSPORT + 4);
    cm_FightPortraits(a->fight.attackers, 0, 0xb4);
    d2_GetWinObj(win, 2, line);
    line++;
    d2_GetWinObj(win, 2, line);
    while (sv_RunFrame(cm_FightStartDialog, 0x7d6c6)) {
      if (dm_L.rup != 0) {
        sv_PopRequest = 1;
        res = 1;
      }
      if (d2_ClickId == D2CLICK_TEXT || main_AutoPlay != 0) { /* the port's AUTOPLAY: the fight's text, it is fought */
        res = 0;
        sv_PopRequest = 1;
      } else if (d2_ClickId == 1) {
        res = 1;
        sv_PopRequest = 1;
      }
    }
  }
  if ((a->fight.flags & CM_FIGHT_AMBUSH) && ai_IsLocalPlayer(cm_FightDefender) &&
      (int)cm_FightDefender->netId == mine) {
    AIGOODSLIST rc = {0};

    total = 0;
    for (i = 0; i < 3; i++) {
      if (a->fight.carts[i] != -1)
        st++;
    }
    job = he_EventOf(gm_Query(0, 2, 7, 1, a->fight.carts[0])->cart.job); /* the job the first cart runs */
    d2_SetForm(win, 1);
    io_PrintText((intptr_t)"$C");
    if (job != 0) {
      bld = gm_FindBuildingById(job->transport.goal);
      k = 0;
      for (i = 0; i < 16; i++) {
        if (a->fight.attackers[i] != -1)
          k++;
      }
      if (bld != 0)
        io_PrintText(TXT_K_B2A, st, TXT_OBJ_KARREN_NAME, bld, cm_FightAttacker->id, k);
    }
    v = gm_SkillPoints(cm_FightDefender, 3);
    r = (int)(v * 0.023809524f);
    if (r > 4)
      r = 4;
    if (a->fight.escort != 0)
      io_PrintText(TXT_K_B2A_ESKORTE,
                   (r < 0 ? 0 : r) + TXT_K_ALLGEMEIN_AUSBILDUNG);
    else
      io_PrintText(TXT_K_B2A_ESKORTE + 1);
    cm_LootList(0x10, 0x96, 0);
    for (i = 0; i < 3; i++) {
      n = a->fight.carts[i];
      if (n != -1) {
        bld = gm_FindObjectInst(n);
        if (bld != 0) {
          gm_CartGoodsList(bld, &rc);
          for (k = 0; k < rc.count; k++)
            total =
                (int)(gm_GoodsPrice(rc.item[k], ai_TownSlot) * rc.amount[k] +
                      total);
        }
      }
    }
    d2_SetForm(win, 2);
    io_PrintText((intptr_t)"$C");
    k = io_PrintText(TXT_K_B2A_ESKORTE + 3, (int)(total * 0.1),
                     (int)(total * 0.5), (int)(total * 0.8));
    b1 = d2_GetWinObj(win, 2, k);
    b2 = d2_GetWinObj(win, 2, k + 1);
    b3 = d2_GetWinObj(win, 2, k + 2);
    line = 0;
    for (i = 0; i < 16; i++) {
      if (a->fight.defenders[i] != -1)
        line++;
    }
    b4 = d2_GetWinObj(win, 2, k + 3);
    if (line == 0)
      d2_EnableObject(b4, 0);
    while (sv_RunFrame(cm_FightStartDialog, 0x7d6c6)) {
      /* the port's AUTOPLAY: the right click, which closes the robbery's offer, and the fight goes on */
      if (dm_L.rup != 0 || main_AutoPlay != 0) {
        sv_PopRequest = 1;
        res = 0;
      }
      if (d2_ClickId == -1 || main_AutoPlay != 0)
        continue;
      sel = d2_PointerObj;
      if (sel == b4) {
        sv_PopRequest = 1;
        res = 1;
      } else if (sel == b1 || sel == b2 || sel == b3) {
        st = 0;
        if (sel == b1)
          st = 10;
        else if (sel == b2)
          st = 50;
        else if (sel == b3)
          st = 90;
        sv_PopRequest = 1;
        res = st;
      }
    }
  }
  if (win != -1)
    d2_CloseView(win);
  return res;
}


/* the side 0x4d4d70 names (side): by cm_FightWinner, which holds the side left without fighters, else the one with
   more fighters standing */
static AICHAR *cm_FightSide(const CMPARTY *a) {
  AICHAR *c;
  int i, na = 0, nb = 0;

  if (cm_FightWinner != 0)
    return cm_FightWinner == cm_FightAttacker ? cm_FightDefender : cm_FightAttacker;
  for (i = 0; i < 16; i++) {
    if (a->fight.defenders[i] != -1) {
      c = cm_FindFighter(a->fight.defenders[i]);
      if (c->lifeState != 0 && c->lifeState != 4 && !cm_Gone(c))
        na++;
    }
  }
  for (i = 0; i < 16; i++) {
    if (a->fight.attackers[i] != -1) {
      c = cm_FindFighter(a->fight.attackers[i]);
      if (c->lifeState != 0 && c->lifeState != 4 && !cm_Gone(c))
        nb++;
    }
  }
  return nb > na ? cm_FightAttacker : cm_FightDefender;
}
/* the building a won fight of the flags 2 took, 0 none */
static AIBLD *cm_FightTaken(const CMPARTY *a) {
  if (!(a->fight.flags & CM_FIGHT_ASSAULT) || cm_FightSide(a) != cm_FightAttacker)
    return 0;
  return gm_BuildQuery(1, 1, a->targetId);
}
/* a wood, a mine or a quarry, which the capture's box offers no possession of */
static int cm_NoPossession(const AIBLD *ca) {
  return ca->type == gb_WALDSTUECK || ca->type == gb_MINE || ca->type == gb_STEINBRUCH;
}

int cm_FightCaptures(CMPARTY *a) {
  int k = cm_FightOfParty(a->id), r;

  if (k == -1)
    return 0;
  cm_FightSwitch(k, 0);
  r = (cm_Sim.phase == CM_FIGHT_OVER && cm_FightTaken(cm_FightRecord) != 0 &&
       ai_IsHuman(cm_FightAttacker) && cm_HumanPlaying(cm_FightAttacker));
  cm_FightRest();
  return r;
}

/* the goods of the list (its cursor) into ids: id, count, the owner; at most CM_END_GOODS. The bookings move them in
   place, which takes a good the list is walked by out of it */
static int cm_ListGoods(AIOBJ *list, int ids[CM_END_GOODS][3]) {
  AIOBJ *q;
  int n = 0;

  for (q = gm_Query(list, 1, 5); q != 0 && n < CM_END_GOODS; q = gm_QueryNext()) {
    ids[n][0] = q->proto;
    ids[n][1] = q->count;
    ids[n][2] = q->heldBy;
    n++;
  }
  return n;
}
/* the robbery of 0x4d4d70 (the attacker's choice 2, the computer's k 2): a share of the defender's money (7 .. 12 %
   of it, at most 0x9c400) and of each good of the taken building's store (80 .. 99 %) go to the attacker's store obj */
static void cm_FightRob(CMFIGHTEND *e, const CMPARTY *a, AIBLD *ca, AIOBJ *obj) {
  int ids[CM_END_GOODS][3];
  AIPLAYERREC *rec;
  AIBLD *b;
  AIOBJ *ob;
  int v, cnt, i, n;

  ob = gm_Query(AI_BLD_OBJECTS(ca), 2, 6, 0, ob_LAGERFLAECHE);
  if (ob == 0)
    ob = gm_Query(AI_BLD_OBJECTS(ca), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
  v = gm_CharCash(cm_FightDefender);
  v = v < 0x9c400 ? v : 0x9c400;
  v = (int)((float)((double)cm_CutRandom(0x32) * 0.001 + 0.07) * (v < 0 ? 0 : v));
  e->money = v;
  cm_SendMoveGoods(cm_FightAttacker->netId, cm_FightDefender->netId, ai_TownSlot, v);
  if (ob != 0 && obj != 0) {
    n = cm_ListGoods(AI_OBJ_LINKS(ob)->list, ids);
    for (i = 0; i < n; i++) {
      cnt = (int)(((double)(cm_CutRandom(0x14) + 0x50) * 0.01) * ids[i][1]);
      if (cnt < 1)
        cnt = 1;
      e->goods[e->nGoods][0] = ids[i][0];
      e->goods[e->nGoods][1] = cnt;
      e->nGoods++;
      cm_SendExSellObject(obj->objId, ob->objId, ids[i][0], cnt, ai_TownSlot, 0);
      v = (int)(gm_GoodsPrice(ids[i][0], ai_TownSlot) * cnt + v);
    }
  }
  rec = gm_PlayerRecord(cm_FightAttacker);
  if (rec != 0)
    rec->lootTakings += v;
  if (a->fight.attackerBld != -1) {
    b = gm_BuildQuery(1, 1, a->fight.attackerBld);
    cm_SendRoundIncome(b, v);
  }
  cm_Outcome.endValue += v;
}
/* honour (the choice 0, the box's TXT_K_D4_EHRE): every guard's (title groups 10 .. 12) opinion of the attacker
   rises by 6 */
static void cm_FightHonour(void) {
  AICHAR *ch;
  int i, k;

  for (i = 0; i < 0x300; i++) {
    ch = &ai_Chars[i];
    if (ch->id != 0xffff && ch->lifeState != 0 &&
        ((k = gm_TitleGroup(ch->professionTitle)) == 10 || k == 11 || k == 12))
      cm_SendRelations(cm_FightAttacker->netId, ch->netId, 6, 1);
  }
}

/* the bounty of a defender of the guards' fight (flags 4): his skill's share of 40, in the town's money, if he died */
static int cm_FightBounty(const AICHAR *c) {
  int h = 0;

  if (c->lifeState == 0) {
    h = (int)(c->skills[AI_SKILL_COMBAT] * 0.023809524f + 1.0f);
    h = gm_PlayerFactor(h * 40, ai_TownSlot);
  }
  return h;
}

/* weapon loss's draws: the run's generator at a fight's end (cm_FightFinish), else the region's stream */
static int cm_LossByRun;
static unsigned int cm_LossRandom(unsigned int n) {
  return cm_LossByRun ? cm_CutRandom(n) : util_Random((unsigned short)n);
}

/* 0x4d4d70's bookings: the weapons lost, then by the kind of the fight the carts' loot (flags 1), the attacker's
   capture (flags 2: answer, the box's value), the guards' bounty (flags 4) or the computer's capture (flags 2).
   The port's: in place on every machine at the fight run's end, the draws from the run's generator; the original's
   dialog booked them on each member's machine, the moves and the weapons by the fight's owner, the loot by the
   attacker's machine, the computer's choice by the defender's, each drawing on its own */
void cm_FightFinish(CMPARTY *p, int answer) {
  int ids[CM_END_GOODS][3];
  CMFIGHTEND *e;
  CMPARTY *a;
  AICHAR *side, *c;
  AIBLD *b, *ca;
  const AIBLDPROTO *bt;
  AIOBJ *obj = 0, *q, *cart;
  AIPLAYERREC *rec;
  int f = cm_FightOfParty(p->id), i, j, n, id, k, v, total;

  if (f == -1)
    return;
  cm_FightSwitch(f, 0);
  a = cm_FightRecord;
  e = &cm_Fights[f]->end;
  memset(e, 0, sizeof(*e));
  e->choice = -1;
  if (cm_Sim.phase != CM_FIGHT_OVER) {
    cm_FightRest();
    return;
  }
  cm_LossByRun = 1;
  for (i = 0; i < 16; i++) {
    id = a->fight.defenders[i];
    if (id != -1 && (c = gm_FindChar(id)) != 0)
      cm_FightWeaponLoss(c);
  }
  for (i = 0; i < 16; i++) {
    id = a->fight.attackers[i];
    if (id != -1 && (c = gm_FindChar(id)) != 0)
      cm_FightWeaponLoss(c);
  }
  cm_LossByRun = 0;
  if (a->fight.attackerBld != -1 && (b = gm_BuildQuery(1, 1, a->fight.attackerBld)) != 0) {
    obj = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    if (obj == 0)
      obj = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
  }
  side = cm_FightSide(a);
  ca = gm_BuildQuery(1, 1, a->targetId);
  b = gm_BuildQuery(1, 1, a->fight.attackerBld);
  bt = ca != 0 ? &ai_BldProtos[ca->type] : b != 0 ? &ai_BldProtos[b->type] : 0;
  if (a->fight.flags & CM_FIGHT_AMBUSH) {
    /* the carts: all their goods to the attacker's store when he won, else those his fighters hold */
    for (i = 0; i < 3; i++) {
      if (a->fight.carts[i] == -1)
        continue;
      cart = gm_Query(0, 2, 7, 1, a->fight.carts[i]);
      cart = gm_Query(AI_OBJ_LINKS(cart)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
      for (q = gm_Query(AI_OBJ_LINKS(cart)->list, 1, 5); q != 0 && e->nCart < CM_END_GOODS; q = gm_QueryNext()) {
        e->cart[e->nCart][0] = q->proto;
        e->cart[e->nCart][1] = q->count;
        e->cart[e->nCart][2] = cm_WareHolder(q);
        e->nCart++;
      }
    }
    if (ai_IsHuman(cm_FightAttacker)) {
      for (v = 0, i = 0; i < e->nCart; i++)
        if (side == cm_FightAttacker || e->cart[i][2] == cm_FightAttacker->id)
          v = (int)(gm_GoodsPrice(e->cart[i][0], ai_TownSlot) * e->cart[i][1] + v);
      rec = gm_PlayerRecord(cm_FightAttacker);
      if (rec != 0)
        rec->lootTakings += v;
      if (b != 0)
        cm_SendRoundIncome(b, v);
      cm_Outcome.endValue += v;
    }
    for (i = 0; i < 3; i++) {
      if (a->fight.carts[i] == -1 || obj == 0)
        continue;
      cart = gm_Query(0, 2, 7, 1, a->fight.carts[i]);
      cart = gm_Query(AI_OBJ_LINKS(cart)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
      n = 0;
      for (q = gm_Query(AI_OBJ_LINKS(cart)->list, 1, 5); q != 0 && n < CM_END_GOODS; q = gm_QueryNext()) {
        if (side == cm_FightAttacker || cm_WareHolder(q) == cm_FightAttacker->id) {
          gm_ObjectBuildingOwner(q);
          ids[n][0] = q->proto;
          ids[n][1] = q->count;
          ids[n][2] = q->heldBy;
          n++;
        }
      }
      for (j = 0; j < n; j++)
        cm_SendExSellObject(obj->objId, ids[j][2], ids[j][0], ids[j][1], ai_TownSlot, 0);
    }
  } else if (ca != 0 && (a->fight.flags & CM_FIGHT_ASSAULT) && side == cm_FightAttacker &&
             ai_IsHuman(cm_FightAttacker)) {
    /* the attacker's choice: 1 the building taken, 2 the robbery, 3 the riot, 0 honour, as the box gives it */
    n = answer >= 0 && answer <= 4 ? answer : 0;
    /* @original a wood, mine or quarry's box offers no possession, so its values were moved up by one; honour's 0 was
       too and took the building */
    if (cm_NoPossession(ca) && n != 0)
      n++;
    e->choice = n;
    if (n == 1) {
      if (bt->kind == gt_DIEBESGILDE || bt->kind == gt_RAEUBERLAGER)
        ai_CountMissionEvent(cm_FightAttacker, 0x1c);
      cm_SendOwnership(ca->id, cm_FightAttacker->netId, cm_FightAttacker->netId);
    } else if (n == 2)
      cm_FightRob(e, a, ca, obj);
    else if (n == 3)
      /* @original 0x4d4d70 added this 1 .. 20 to the condition: the riot repaired the building */
      gm_ChangeBuildingCondition(ca, -(0x14 - cm_CutRandom(0x14)));
    else if (n == 0)
      cm_FightHonour();
  } else if (a->fight.flags & CM_FIGHT_PATROL) {
    /* the defenders of the guards' fight: those standing leave their building, the dead are paid for */
    if (b != 0 && ai_BldProtos[b->type].kind == gt_STADTWACHE && side == cm_FightAttacker) {
      total = 0;
      for (i = 0; i < 16; i++) {
        id = a->fight.defenders[i];
        if (id == -1)
          continue;
        c = cm_FindFighter(id);
        if (c->lifeState > 0) {
          int z = 0;

          cm_BeginFieldBlock(c, c->netId);
          cm_AddFieldValue(4, 1, (char *)&c->workplace - cm_FieldObject, &z);
          cm_SendFieldDeltas();
        }
        total += cm_FightBounty(c);
      }
      if (total != 0) {
        cm_SendMoveGoods(cm_FightAttacker->netId, -1, ai_TownSlot, total);
        cm_SendRoundIncome(b, total);
      }
      cm_Outcome.endValue = total;
    }
  } else if (ca != 0 && (a->fight.flags & CM_FIGHT_ASSAULT) && side == cm_FightAttacker) {
    /* the computer's choice: its own job's building taken (0), else by chance honour (1), the robbery (2) or the
       riot (3) */
    k = 0;
    if (!gm_TitleJob(cm_FightAttacker->id, gm_BuildingJob(bt->kind)) || bt->kind == gt_MINE ||
        bt->kind == gt_STEINBRUCH || bt->kind == gt_WALDSTUECK)
      k = cm_CutRandom(3) + 1;
    e->choice = k;
    /* @original 0 only showed the news that the computer takes the building into possession; its owner stayed */
    if (k == 0)
      cm_SendOwnership(ca->id, cm_FightAttacker->netId, cm_FightAttacker->netId);
    else if (k == 2)
      cm_FightRob(e, a, ca, obj);
    else if (k == 3)
      /* @original 0x4d4d70 added this 1 .. 20 to the condition, as the human's riot */
      gm_ChangeBuildingCondition(ca, -(0x14 - cm_CutRandom(0x14)));
    else if (k == 1)
      cm_FightHonour();
  }
  cm_Outcome.end = e->choice;
  e->booked = 1;
  netsum_Trace("fight: party %d's end booked: choice %d, value %d", p->id, e->choice, cm_Outcome.endValue);
  cm_FightRest();
}

/* 0x4d4090's cells for the end's carts (CMFIGHTEND.cart, mode as cm_LootList's) */
static void cm_EndLootList(const CMFIGHTEND *e, int x, int y, int mode) {
  char buf[0x100];
  int i, j = 0, px, py, t, t2;

  for (i = 0; i < e->nCart; i++) {
    if (mode != 0 && !(mode == 1 && e->cart[i][2] == ai_PlayerId) && !(mode == 2 && e->cart[i][2] != ai_PlayerId))
      continue;
    px = x + (j % 5) * 120;
    py = y + (j / 5) * 96;
    d2_WinOpenPic(px, py, 0x525, d2_LastWindow);
    d2_WinOpenPic(px, py, e->cart[i][0] + 0xdf, d2_LastWindow);
    t = d2_CreateWinText(px - 0x10, py - 0xf, "", d2_LastWindow);
    d2_Objs_ptr[t].font = 0x56;
    d2_Objs_ptr[t].w = 0x50;
    d2_Objs_ptr[t].centred = 1;
    sprintf(buf, "%i ", e->cart[i][1]);
    strcat(buf, txt_Ptrs[TXT_MISC_STUFF_PIECES]);
    d2_SetObjText(t, buf);
    t2 = d2_CreateWinText(px - 0x10, py + 0x34, "", d2_LastWindow);
    d2_Objs_ptr[t2].font = 0x56;
    d2_Objs_ptr[t2].w = 0x50;
    d2_Objs_ptr[t2].centred = 1;
    txt_Format(buf, (intptr_t)"%T", (int)gm_GoodsPrice(e->cart[i][0], ai_TownSlot) * e->cart[i][1]);
    d2_SetObjText(t2, buf);
    j++;
  }
}
/* the robbery's text: the money and each good's count */
static void cm_EndRobText(const CMFIGHTEND *e, char *tc) {
  char tmp[0x100];
  int i;

  txt_Format(tc, (intptr_t)"$Z%T$A", e->money);
  for (i = 0; i < e->nGoods; i++) {
    sprintf(tmp, "%i %s$A", e->goods[i][1], txt_Ptrs[TXT_OBJ_KEIN_OBJEKT_NAME + 2 * e->goods[i][0]]);
    strcat(tc, tmp);
  }
}
/* the capture's feedback: fb the text after 0x11a4 (0 the building taken, 1 the robbery, 2 the riot, 3 the honour) */
static void cm_EndFeedback(int fb, AIBLD *ca, int win, const CMFIGHTEND *e) {
  char tc[0x400];

  if (fb < 0)
    return;
  memset(tc, 0, sizeof(tc));
  if (fb == 3)
    txt_Format(tc, TXT_K_D4_FEEDBACK + 3, cm_FightAttacker->id, cm_FightAttacker->id);
  else
    txt_Format(tc, TXT_K_D4_FEEDBACK + fb, cm_FightAttacker->id, ca);
  if (main_AutoPlay == 0 && !tp_ClicksCutscene()) /* the port's AUTOPLAY and test player: no click needed */
    cm_MessageBox((intptr_t)tc, 0);
  if (fb == 1) {
    cm_EndRobText(e, tc);
    d2_SetForm(win, 1);
    io_PrintText((intptr_t)tc);
  }
}

/* 0x4d4d70, the end of a fight (a: the fight record, its flags say how it was fought): the side picked
   (cm_FightSide), the dialog "cutscenes\combat_end" with that side's text (0x1189 .. 0x118f), the portrait rows of
   both sides with their roles (0x1191, 0x1193, cm_FightPortraits), then by the kind of the fight: the loot of the
   carts (flags 1, cm_LootList), the capture of the target building (flags 2, the player attacking: texts 0x119f ..
   0x11a3 offer the building taken, the robbery, the riot or the honour, their feedback 0x11a4 .. 0x11a7), the bars of
   the defenders of a building of kind 0x13 (flags 4: their health, the money for the wounded) or the computer's
   capture (flags 2, the computer attacking). The port's: its display; the player's capture is the answer of the
   run's capture phase while it is open, and the bookings (cm_FightFinish) are shown once every machine has made them */
void cm_FightEndDialog(CMPARTY *a) {
  char ba[0x800];
  char bb[0x400];
  char tc[0x400];
  CMFIGHTEND *e = &cm_Fights[cm_FightCur]->end;
  AICHAR *side, *c;
  AIBLD *b, *ca;
  int win, n, role, v, total, id, h, row, col, px, py, party = cm_Sim.partyId;
  int wait = 0;

  role = 0;
  d2_CopyCaption("");
  sv_SetStatusText("");
  side = cm_FightSide(a);
  win = d2_OpenForm(0, 0, "cutscenes\\combat_end");
  d2_PlaceMainWindow(win, 3);
  d2_SetForm(win, 2);
  io_PrintText(TXT_BUTTON_WEITER);
  d2_SetForm(win, 1);
  if (ai_Chars[ai_PlayerId].netId == side->netId) {
    if (side == cm_FightDefender) {
      if (a->fight.flags & CM_FIGHT_AMBUSH) {
        io_PrintText(TXT_K_D1_VERTEIDIGER_SIEG, cm_FightDefender->id, cm_FightAttacker->id);
        io_PrintText(TXT_K_D1_VERTEIDIGER_SIEG_TRANSPORT);
      } else
        io_PrintText(TXT_K_D1_VERTEIDIGER_SIEG, cm_FightDefender->id, cm_FightAttacker->id);
    } else
      io_PrintText(TXT_K_D1_ANGREIFER_SIEG, cm_FightAttacker->id, cm_FightDefender->id);
  } else if (side == cm_FightAttacker) {
    io_PrintText(TXT_K_D1_VERTEIDIGER_NIEDERLAGE, cm_FightDefender->id, cm_FightAttacker->id);
    if (a->fight.flags & CM_FIGHT_AMBUSH) {
      AIOBJ *p = gm_Query(0, 2, 7, 1, a->fight.carts[0]);

      if (p != 0 && he_EventOf(p->cart.job) != 0 &&
          gm_FindBuildingById(he_EventOf(p->cart.job)->transport.goal) != 0)
        io_PrintText(TXT_K_D1_VERTEIDIGER_NIEDERLAGE_TRANSPORT);
    }
  } else
    io_PrintText(TXT_K_D1_ANGREIFER_NIEDERLAGE, cm_FightAttacker->id, cm_FightDefender->id);
  while (sv_RunFrame(cm_FightEndDialog, 0x7d6c6)) {
    if (dm_L.rup != 0 || d2_ClickId == D2CLICK_TEXT || main_AutoPlay != 0) /* the port's AUTOPLAY */
      sv_PopRequest = 1;
  }
  d2_SetForm(win, 1);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_K_D2);
  b = gm_BuildQuery(1, 1, a->fight.attackerBld);
  role = b != 0 ? cm_FightRole(b) : 0;
  io_PrintText(TXT_K_D2 + 2, cm_FightAttacker->id, role + TXT_K_ALLGEMEIN_ORGAS);
  cm_FightPortraits(a->fight.attackers, 0, 100);
  ca = gm_BuildQuery(1, 1, a->targetId);
  role = ca != 0 ? cm_FightRole(ca) : 0;
  io_PrintText((intptr_t)"$7A");
  io_PrintText(TXT_K_D2 + 2, cm_FightDefender->id, role + TXT_K_ALLGEMEIN_ORGAS);
  cm_FightPortraits(a->fight.defenders, 0, 0x12c);
  while (sv_RunFrame(cm_FightEndDialog, 0x7d6c6)) {
    if (dm_L.rup != 0 || d2_ClickId == D2CLICK_TEXT || main_AutoPlay != 0) /* the port's AUTOPLAY */
      sv_PopRequest = 1;
  }
  d2_SetForm(win, 1);
  io_PrintText((intptr_t)"$C");
  io_PrintText(TXT_K_D3);
  if (ca != 0 && (a->fight.flags & CM_FIGHT_ASSAULT) && side == cm_FightAttacker && side->id == ai_PlayerId &&
      cm_FightAsking(party, CM_FIGHT_PHASE_CAPTURE) && cm_QuestionBegin(party)) {
    /* the player took the building: his choice */
    txt_Format(ba, TXT_K_D4, ca, cm_FightAttacker->id, ca);
    if (!cm_NoPossession(ca)) {
      txt_Format(bb, TXT_K_D4_BESITZ, ca->type * 14 + TXT_GEB_KEIN_GEBAEUDE_NAME);
      strcat(ba, bb);
    }
    txt_Format(bb, TXT_K_D4_RAUBEN);
    strcat(ba, bb);
    txt_Format(bb, TXT_K_D4_RANDALE);
    strcat(ba, bb);
    txt_Format(bb, TXT_K_D4_EHRE);
    strcat(ba, bb);
    n = tp_ClicksCutscene() ? tp_CaptureChoice(ca->id) : cm_MessageBox((intptr_t)ba, 0x11);
    if (cm_QuestionOpen()) {
      cm_AnswerParty(party, 0, n, -1);
      cm_AnswerDone(party);
      cm_QuestionEnd();
    }
  }
  while (!e->booked && cm_FightIsShared(party) && sv_RunFrame(0, CM_FIGHT_FRAME))
    ;
  if (a->fight.flags & CM_FIGHT_AMBUSH) {
    /* the carts: the loot list */
    if (ai_PlayerId == cm_FightDefender->id)
      cm_EndLootList(e, 0x24, 0x32, 2);
    else if (ai_PlayerId == cm_FightAttacker->id)
      cm_EndLootList(e, 0x24, 0x32, side == cm_FightAttacker ? 0 : 1);
    wait = 1;
  } else if (ca != 0 && (a->fight.flags & CM_FIGHT_ASSAULT) && side == cm_FightAttacker && side->id == ai_PlayerId) {
    n = e->choice;
    cm_EndFeedback(n == 1 ? 0 : n == 2 ? 1 : n == 3 ? 2 : n == 0 ? 3 : -1, ca, win, e);
    wait = n == 2;
  } else if (a->fight.flags & CM_FIGHT_PATROL) {
    /* the defenders of a building of kind 0x13: their bars, the wounded paid for */
    if (b != 0 && ai_BldProtos[b->type].kind == gt_STADTWACHE) {
      total = 0;
      for (v = 0; v < 16; v++) {
        id = a->fight.defenders[v];
        if (id == -1)
          continue;
        c = cm_FindFighter(id);
        col = v % 4;
        row = v / 4 + 1;
        px = col * 80 + 0x30;
        py = row * 100;
        d2_WinOpenPic(px, py, 0x5db, d2_LastWindow);
        d2_WinOpenPic(px + 2, py, gm_Portrait(c), d2_LastWindow);
        sv_ValueBar(px, py + 0x3c, c->skills[AI_SKILL_COMBAT], 0x4eb);
        h = cm_FightBounty(c);
        if (c->lifeState == 0)
          d2_WinOpenPic(px + 6, py + 6, 0x3b, d2_LastWindow);
        if (side == cm_FightAttacker) {
          txt_Format(tc, (intptr_t)"%T", h);
          if (h != 0)
            d2_CreateWinText(px, py + 0x50, tc, d2_LastWindow);
          total += h;
        }
      }
      if (total == 0 && ai_PlayerId == cm_FightAttacker->id)
        io_PrintText(TXT_K_WEITERE_MELDUNGEN_KEIN_KOPFGELD);
      wait = 1;
    }
  } else if (ca != 0 && (a->fight.flags & CM_FIGHT_ASSAULT) && side == cm_FightAttacker) {
    /* the computer took the building: its choice */
    n = e->choice;
    cm_EndFeedback(n == 0 ? 0 : n == 1 ? 3 : n == 2 ? 1 : n == 3 ? 2 : -1, ca, win, e);
    wait = n == 2;
  }
  while (wait && sv_RunFrame(cm_FightEndDialog, 0x7d6c6)) {
    if (dm_L.rup != 0 || d2_ClickId == D2CLICK_TEXT || main_AutoPlay != 0) /* the port's AUTOPLAY */
      sv_PopRequest = 1;
  }
  di_ClearEvents(0x10);
  d2_CloseView(win);
}
/* 0x4d60b0, the check of the fight scene (cm_InitScenes registers it for kind 3) and its opening lines (a: the fight
   record): 0 when a leader is missing or both are the same, a cart is gone or its goods are worth nothing
   (gm_CartGoodsList's value) or the attacker's building is gone; else for both leaders one party note each by the
   kind of the fight (flags 1: texts 0x11e0 / 0x11e1, 2: 0x11e3 / 0x11e4 with the role of the attacker's building and
   the target building, 4: 0x11e6 / 0x11e7), the kind's closing text (0x11e2 / 0x11e5 / 0x11e8) appended; 1 */
int cm_CheckFight(CMPARTY *a) {
  char buf[0x400];
  AIGOODSLIST rc;
  int i, role;
  AIOBJ *cart;
  AICHAR *ca, *cb;
  char *place;

  ca = gm_FindChar(a->members[0]);
  cb = gm_FindChar(a->members[1]);
  if (ca == 0 || cb == 0 || ca == cb) {
    /* @original the failing guard tests ca == cb once more and returns 0 either way (no code left of it):
       only with that second test, one more reference of ca and cb, VC6 serves cb before the cart loop's
       pointer (cb esi, the pointer and place edi); the plain guard gives the two swapped */
    if (ca == cb)
      return 0;
    return 0;
  }
  if (a->fight.flags & CM_FIGHT_AMBUSH) {
    for (i = 0; i < 3; i++) {
      if (a->fight.carts[i] != -1) {
        cart = gm_FindObjectInst(a->fight.carts[i]);
        if (cart == 0)
          return 0;
        gm_CartGoodsList(cart, &rc);
        if (rc.value <= 0)
          return 0;
      }
    }
  }
  place = (char *)gm_FindBuildingById(a->targetId);
  if (gm_BuildQuery(1, 1, a->fight.attackerBld) == 0)
    return 0;
  if (a->fight.flags & CM_FIGHT_AMBUSH) {
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_TRANSPORT_TAETER, cb->id);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_TRANSPORT_DORTHIN]);
    cm_SendPartyNote(ca, a, buf, "");
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_TRANSPORT_OPFER, ca->id);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_TRANSPORT_DORTHIN]);
    cm_SendPartyNote(cb, a, buf, "");
  } else if (a->fight.flags & CM_FIGHT_ASSAULT) {
    role = cm_FightRole(gm_FindBuildingById(a->fight.attackerBld));
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_GEBAEUDE_TAETER,
               role + TXT_K_ALLGEMEIN_ORGAS, cb->id, place);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_GEBAEUDE_DORTHIN]);
    cm_SendPartyNote(ca, a, buf, "");
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_GEBAEUDE_OPFER, ca->id,
               role + TXT_K_ALLGEMEIN_ORGAS, place);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_GEBAEUDE_DORTHIN]);
    cm_SendPartyNote(cb, a, buf, "");
  } else if (a->fight.flags & CM_FIGHT_PATROL) {
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_PATROL_TAETER, cb->id);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_PATROL_DORTHIN]);
    cm_SendPartyNote(ca, a, buf, "");
    txt_Format(buf, TXT_CUTSCENES_MB_KAMPF_PATROL_OPFER, ca->id);
    strcat(buf, txt_Ptrs[TXT_CUTSCENES_MB_KAMPF_PATROL_DORTHIN]);
    cm_SendPartyNote(cb, a, buf, "");
  }
  return 1;
}
/* 0x4d63e0's start: a fight's characters that are gone are dropped from both id lists; 0 when a cart has no goods
   left, no attacker is left or the attacker's building is gone, as the original's fight then ended at once */
static int cm_FightAdmit(CMPARTY *a) {
  AIGOODSLIST rc;
  AIOBJ *p;
  int bad = 0, nb = 0, i, id;

  for (i = 0; i < 16; i++) {
    id = a->fight.defenders[i];
    if (id != -1 && gm_FindChar(id) == 0)
      a->fight.defenders[i] = -1;
  }
  for (i = 0; i < 16; i++) {
    id = a->fight.attackers[i];
    if (id != -1) {
      if (gm_FindChar(id) == 0)
        a->fight.attackers[i] = -1;
      else
        nb++;
    }
  }
  if (a->fight.flags & CM_FIGHT_AMBUSH) {
    for (i = 0; i < 3; i++) {
      id = a->fight.carts[i];
      if (id != -1) {
        p = gm_FindObjectInst(id);
        if (p != 0) {
          gm_CartGoodsList(p, &rc);
          if (rc.value > 0)
            continue;
        }
        bad = 2;
      }
    }
  }
  return gm_BuildQuery(1, 1, a->fight.attackerBld) != 0 && bad != 2 && nb != 0;
}
/* 0x4d63e0's remote end: the fight decided at once by strength (the sum of cm_FightStrength and up to 29 per side),
   every fighter losing up to 180 health, the loser's weapons taken and the loot through cm_LootStock / cm_LootCarts.
   The port's: a fight without a human member playing, in place on every machine (the fight's run, in the events'
   region, its draws the region's); the original's ran on its host's machine, a computer host's on none */
static void cm_FightQuick(CMPARTY *a) {
  AICHAR *win, *ch;
  AIBLD *c, *e1, *e2;
  AICHAR *attacker = cm_FightAttacker, *defender = cm_FightDefender;
  CMOUTCOME outcome = cm_Outcome;
  int sa = 0, sb = 0, i, id, r;

  cm_OutcomeBegin(a);
  cm_FightAttacker = gm_FindChar(a->members[0]);
  cm_FightDefender = gm_FindChar(a->members[1]);
  for (i = 0; i < 16; i++) {
    id = a->fight.defenders[i];
    if (id != -1 && (ch = gm_FindChar(id)) != 0 && ch->lifeState != 0 && ch->lifeState != 4) {
      sa = (int)(cm_FightStrength(ch) + sa);
      r = util_Random(10);
      gm_AddHealth(ch->id, -r * 20);
      cm_OutcomeHealth(ch, -r * 20);
    }
  }
  for (i = 0; i < 16; i++) {
    id = a->fight.attackers[i];
    if (id != -1 && (ch = gm_FindChar(id)) != 0 && ch->lifeState != 0 && ch->lifeState != 4) {
      sb = (int)(cm_FightStrength(ch) + sb);
      r = util_Random(10);
      gm_AddHealth(ch->id, -r * 20);
      cm_OutcomeHealth(ch, -r * 20);
    }
  }
  if (util_Random(30) + sb > util_Random(30) + sa)
    win = cm_FightAttacker;
  else
    win = cm_FightDefender;
  cm_Outcome.winner = win != 0 ? win->netId : -1;
  for (i = 0; i < 16; i++) {
    id = a->fight.defenders[i];
    if (id != -1 && (ch = gm_FindChar(id)) != 0)
      cm_FightWeaponLoss(ch);
  }
  /* @original the attackers' loop looked up gm_FindChar(a->fight.defenders[i]): the defender of the same index was
     rolled for again and no attacker at all */
  for (i = 0; i < 16; i++) {
    id = a->fight.attackers[i];
    if (id != -1 && (ch = gm_FindChar(id)) != 0)
      cm_FightWeaponLoss(ch);
  }
  if (a->fight.flags & CM_FIGHT_ASSAULT) {
    if (win == cm_FightAttacker) {
      e1 = gm_BuildQuery(1, 1, a->fight.attackerBld);
      e2 = gm_BuildQuery(1, 1, a->targetId);
      cm_LootStock(e2, e1, cm_FightAttacker, cm_FightDefender);
    }
  } else if (!(a->fight.flags & CM_FIGHT_PATROL) && (a->fight.flags & CM_FIGHT_AMBUSH) && win == cm_FightAttacker) {
    c = gm_BuildQuery(1, 1, a->fight.attackerBld);
    cm_LootCarts(a, c, cm_FightAttacker, 100.0f);
  }
  cm_OutcomeDone();
  /* the globals hold a fight's state (cm_FightSwitch), which this one has none of */
  cm_FightAttacker = attacker;
  cm_FightDefender = defender;
  cm_Outcome = outcome;
}
/* 1 when one of the fight's members is a human playing: the fight is fought, else decided at once (cm_FightQuick) */
static int cm_FightHasHuman(const CMPARTY *a) {
  int i;

  for (i = 0; i < a->used; i++)
    if (a->members[i] != -1 && cm_HumanPlaying(gm_FindChar(a->members[i])))
      return 1;
  return 0;
}
/* the slot a new fight takes, -1 none free: a slot whose fight ended is free on every machine, also on one that still
   shows it (cm_FightKeep) */
static int cm_FightFreeSlot(void) {
  int i, k;

  for (i = 0; i < CM_FIGHTS; i++) {
    k = (cm_FightNext + i) % CM_FIGHTS;
    if ((k == cm_FightCur ? cm_Sim.phase : cm_Fights[k]->sim.phase) == CM_FIGHT_NONE)
      return k;
  }
  return -1;
}
/* the fight built that has the character id among its fighters, -1 none */
static int cm_FightOfFighter(int id) {
  const CMPARTY *r;
  int k, i;

  for (k = 0; k < CM_FIGHTS; k++) {
    if ((k == cm_FightCur ? cm_Sim.phase : cm_Fights[k]->sim.phase) == CM_FIGHT_NONE)
      continue;
    r = &cm_Fights[k]->rec;
    for (i = 0; i < 16; i++)
      if (r->fight.attackers[i] == id || r->fight.defenders[i] == id)
        return k;
  }
  return -1;
}
/* the original ran one fight at a time, so no character fought in two at once: a fight whose fighter is in one
   built waits for its end, as the original's waited for the one running. Two copies of one character would share
   his body's name (cm_AddFighter) and walk contacts */
int cm_FightCanOpen(const CMPARTY *a) {
  static int traced[CM_PARTY_RECORDS]; /* the party id + 1 whose wait its record traced */
  int i, id, k, r = (int)(a - cm_Parties_arr);

  if (cm_FightFreeSlot() == -1)
    return 0;
  for (i = 0; i < 32; i++) {
    id = i < 16 ? a->fight.attackers[i] : a->fight.defenders[i - 16];
    if (id != -1 && (k = cm_FightOfFighter(id)) != -1) {
      if (r >= 0 && r < CM_PARTY_RECORDS && traced[r] != a->id + 1) {
        traced[r] = a->id + 1;
        netsum_Trace("fight: party %d waits: its fighter %d is in party %d's", a->id, id, cm_Fights[k]->rec.id);
      }
      return 0;
    }
  }
  return 1;
}

int cm_FightsRunning(void) {
  int k;

  for (k = 0; k < CM_FIGHTS; k++)
    if ((k == cm_FightCur ? cm_Sim.phase : cm_Fights[k]->sim.phase) != CM_FIGHT_NONE)
      return 1;
  return 0;
}

/* the fight this machine shows: its slot, or CM_FIGHT_KEPT after its end; else CM_FIGHT_IDLE */
static int cm_FightShown(void) {
  int k;

  for (k = 0; k <= CM_FIGHT_KEPT; k++)
    if ((k == cm_FightCur ? cm_Sim.shown : cm_Fights[k]->sim.shown) != 0)
      return k;
  return CM_FIGHT_IDLE;
}
/* the globals at rest hold the fight this machine shows, else none */
static void cm_FightRest(void) { cm_FightSwitch(cm_FightShown(), 0); }
/* the ground types of a fight's walk map as built, which its path searches restore (ch.c ch_RestoreGround), 0 for a
   map that is no fight's: each fight keeps its own, apart from the shown scene's (ch_arGround1) */
int *cm_FightGround(const struct D3SM *hmap) {
  int k, idx;

  for (k = 0; k <= CM_FIGHT_KEPT; k++) {
    idx = k == cm_FightCur ? cm_Sim.scene : cm_Fights[k]->sim.scene;
    if (idx >= 0 && cm_Fights[k]->ground != 0 && d3_Scenes_afa5[idx].hmap == hmap)
      return cm_Fights[k]->ground;
  }
  return 0;
}
/* the fight's bodies and scene go, on this machine (the fight selected) */
static void cm_FightDropScene(CMFIGHT *f) {
  int i;

  for (i = 0; i < 32; i++) {
    if (cm_FightersTbl[i].id != 0xffff && AI_SCENE(&cm_FightersTbl[i]) != 0) {
      ch_Delete(AI_SCENE(&cm_FightersTbl[i]));
      AI_SCENE(&cm_FightersTbl[i]) = 0;
    }
  }
  if (cm_BootsObject != 0) {
    d3io_ReleaseObject(cm_BootsObject);
    cm_BootsObject = 0;
  }
  if (f->ground != 0) {
    mem_Free(f->ground);
    f->ground = 0;
  }
  if (cm_Sim.scene >= 0) {
    if (ch_Saved1 == &d3_Scenes_afa5[cm_Sim.scene])
      ch_Saved1 = 0;
    /* its slot free again, as the original's cutscene left it (d3if_Reset): each fight took one for good, and once
       d3t_FindFreeScene found none the next fight's scene was record -1 */
    d3if_FreeScene(cm_Sim.scene);
    cm_Sim.scene = -1;
  }
  cm_FlagObjectCount = 0;
  memset(ai_SceneCharsEntries, 0, sizeof(ai_SceneCharsEntries));
}
/* builds the fight of the party record a (the fight selected) in its scene, which is selected meanwhile */
static void cm_FightBuild(CMFIGHT *f, const CMPARTY *a) {
  int cur = d3_CurrentScene, i, q;

  memset(&cm_Sim, 0, sizeof(cm_Sim));
  cm_Sim.phase = CM_FIGHT_SETUP;
  cm_Sim.partyId = a->id;
  cm_Sim.scene = -1;
  f->rec = *a;
  cm_FightRecord = &f->rec;
  cm_FightWinner = 0;
  cm_FightPaused = 0;
  memset(cm_AutoFightAt, 0, sizeof(cm_AutoFightAt));
  memset(&f->end, 0, sizeof(f->end));
  /* the slot's store may be another than the last fight's in this slot on another machine (cm_FightKeep) */
  cm_OrderTicksVal = 0;
  cm_OutcomeBegin(a);
  cm_SetupFightScene(&f->rec);
  cm_CollectSceneChars();
  cm_PlaceFighters(f->rec.fight.attackers, "OFF");
  cm_PlaceFighters(f->rec.fight.defenders, "DEF");
  cm_CollectSceneChars();
  for (i = 0; i < CM_FIGHT_MEMBERS; i++) {
    memset(&cm_FightCuts[i], 0, sizeof(CMMEMBERSTATE));
    cm_FightCuts[i].memberId = i < f->rec.used ? f->rec.members[i] : -1;
    for (q = 0; q < 16; q++)
      cm_FightCuts[i].entries[q].charId = -1;
  }
  d3if_SelectScene(cur, 1);
}
int cm_FightOpen(CMPARTY *a) {
  int k, was;

  if (!cm_FightAdmit(a))
    return 0;
  if (!cm_FightHasHuman(a)) {
    cm_FightQuick(a);
    return 0;
  }
  k = cm_FightFreeSlot();
  if (k == -1)
    return 0;
  cm_FightNext = (k + 1) % CM_FIGHTS;
  cm_Fights[k]->rng = a->seed;
  was = cm_FightEnter(k);
  cm_FightBuild(cm_Fights[k], a);
  netsum_Trace("fight: party %d built in slot %d, scene %d", a->id, k, cm_Sim.scene);
  cm_FightLeave(was);
  cm_FightRest();
  return 1;
}
/* 0x4d4540's draws (cm_FightStartDialog), with the answers of its human members (by member slot: the attacker's 1
   settles, the raided defender's 10 / 50 / 90 offers that share of the carts' goods, anything else fights). The
   port's: on every machine at the start dialog's end, cm_CutRandom on the party's run's generator; the original drew on
   each member's machine (rand()) and that machine settled */
int cm_FightSettle(CMPARTY *a, const int *answers) {
  AIBLD *home;
  int k, n, i, r, st, settled = 0, loot = 0;

  k = cm_FightOfParty(a->id);
  if (k == -1)
    return 1;
  cm_FightSwitch(k, 0);
  if (cm_HumanPlaying(cm_FightAttacker) && answers[0] == 1)
    settled = 1;
  else if (cm_FightRecord->fight.flags & CM_FIGHT_AMBUSH) {
    home = gm_BuildQuery(1, 1, cm_FightRecord->fight.attackerBld);
    if (cm_HumanPlaying(cm_FightDefender)) {
      st = answers[1];
      if ((st == 10 || st == 50 || st == 90) && (int)cm_CutRandom(0x5a) + 10 <= st) {
        settled = 1;
        loot = cm_LootCarts(cm_FightRecord, home, cm_FightAttacker, (float)(st * 0.01));
      }
    } else {
      for (n = 0, i = 0; i < 16; i++)
        if (cm_FightRecord->fight.defenders[i] != -1)
          n++;
      if (n == 0 || (int)cm_CutRandom(5) > cm_FightRecord->fight.escort) {
        r = cm_CutRandom(4);
        st = r == 0 ? 10 : r == 1 ? 90 : 50;
        if ((int)cm_CutRandom(0x5a) + 10 <= st) {
          settled = 1;
          loot = cm_LootCarts(cm_FightRecord, home, cm_FightAttacker, (float)(st * 0.01));
        } else
          loot = -1;
      }
    }
  }
  cm_Sim.settled = settled;
  cm_Sim.loot = loot;
  cm_Outcome.loot = loot;
  netsum_Trace("fight: party %d's start dialog: %s, loot %d", a->id, settled ? "settled" : "fought", loot);
  cm_FightRest();
  return settled;
}
/* the original's fight loop gave the computers their first orders 0x1a4 - 0x15e timer calls after its start, then
   every 0x1a4 */
#define CM_FIGHT_FIRST_ORDERS (0x1a4 - 0x15e)
#define CM_FIGHT_ORDERS_TICKS 0x1a4

void cm_FightBegin(CMPARTY *a) {
  int k = cm_FightOfParty(a->id);

  if (k == -1)
    return;
  cm_FightSwitch(k, 0);
  cm_Sim.phase = CM_FIGHT_RUNNING;
  cm_Sim.clock = 0;
  cm_Sim.ordersAt = CM_FIGHT_FIRST_ORDERS;
  cm_Fights[k]->rng = a->seed;
  netsum_Trace("fight: party %d runs", a->id);
  cm_FightRest();
}
int cm_FightBusy(const CMPARTY *a) {
  int k = cm_FightOfParty(a->id);

  return k != -1 && (k == cm_FightCur ? cm_Sim.phase : cm_Fights[k]->sim.phase) == CM_FIGHT_RUNNING;
}
/* a shown fight's end: its store, with the scene and the copies its end dialog and outro show, leaves its slot, which
   every machine then takes alike for a new fight, and stays this machine's until its presentation ends
   (cm_FightHideScene). One shown fight at a time, so the kept store is free */
static void cm_FightKeep(int k) {
  CMFIGHT *f = cm_Fights[k];

  cm_FightSwitch(CM_FIGHT_IDLE, 0);
  cm_Fights[k] = cm_Fights[CM_FIGHT_KEPT];
  cm_Fights[CM_FIGHT_KEPT] = f;
}
/* 0x4d1a10's bookings: every fighter's health lost in the fight goes back to its character (not a town guard's).
   The port's: in place on every machine at the fight's end; the original's host sent it */
void cm_FightClose(CMPARTY *a) {
  AICHAR *k;
  int f = cm_FightOfParty(a->id), i;

  if (f == -1)
    return;
  cm_FightSwitch(f, 0);
  if (cm_Sim.phase == CM_FIGHT_RUNNING || cm_Sim.phase == CM_FIGHT_OVER) {
    for (i = 0; i < 32; i++) {
      if (cm_FightersTbl[i].id == 0xffff || AI_SCENE(&cm_FightersTbl[i]) == 0)
        continue;
      k = gm_FindChar(cm_FightersTbl[i].netId);
      if (k != 0 && k->kind != AICHAR_GUARD) {
        cm_OutcomeHealth(k, cm_FightersTbl[i].healthOffset - k->healthOffset);
        gm_AddHealth(k->id, cm_FightersTbl[i].healthOffset - k->healthOffset);
      }
      ch_StopActions(AI_SCENE(&cm_FightersTbl[i]));
    }
  }
  cm_Outcome.winner = cm_FightWinner != 0 ? cm_FightWinner->netId : -1;
  cm_OutcomeDone();
  netsum_Trace("fight: party %d ends%s", a->id, cm_Sim.shown ? ", shown here" : "");
  if (!cm_Sim.shown)
    cm_FightDropScene(cm_Fights[f]);
  else {
    /* the copies kept for the outro are this machine's alone: the shared bodies made meanwhile take the same slots
       and actions on every machine, and the shared code finds a later fight's copies of the same names */
    for (i = 0; i < 32; i++)
      if (cm_FightersTbl[i].id != 0xffff && AI_SCENE(&cm_FightersTbl[i]) != 0)
        ch_MakeLocal(&AI_SCENE(&cm_FightersTbl[i]));
  }
  cm_Sim.phase = CM_FIGHT_NONE;
  if (cm_Sim.shown)
    cm_FightKeep(f);
  cm_FightRest();
}
/* a new or loaded game: no fight, an old game's scenes emptied */
void cm_FightResetAll(void) {
  int k;

  cm_FightSwitch(CM_FIGHT_IDLE, 0);
  for (k = 0; k <= CM_FIGHT_KEPT; k++) {
    if (cm_Fights[k]->sim.scene > 0)
      d3if_FreeScene(cm_Fights[k]->sim.scene);
    if (cm_Fights[k]->ground != 0)
      mem_Free(cm_Fights[k]->ground);
    cm_Fights[k]->ground = 0;
    cm_Fights[k]->sim.phase = CM_FIGHT_NONE;
    cm_Fights[k]->sim.partyId = -1;
    cm_Fights[k]->sim.scene = -1;
    cm_Fights[k]->sim.shown = 0;
  }
  cm_Sim.phase = CM_FIGHT_NONE;
  cm_Sim.partyId = -1;
  cm_Sim.scene = -1;
  cm_Sim.shown = 0;
  for (k = 0; k <= CM_FIGHT_IDLE; k++)
    memset(&cm_Fights[k]->end, 0, sizeof(cm_Fights[k]->end));
  cm_FightNext = 0;
  cm_FightDepth = 0;
  /* the outcomes are a game's: one the last game left in a party record still free would be in this game's state */
  memset(cm_Outcomes, 0, sizeof(cm_Outcomes));
  cm_Outcome.set = 0;
  cm_Outcome.party = -1;
}

/* the fight's scene as this machine shows it (cm_LoadEventScene's display and 0x4d0fa0's sounds): the scene selected
   for the cutscene, its sky, its scripts, the weapons' sounds and both sides' voices by their roles */
static void cm_FightShowScene(CMPARTY *rec) {
  AIBLD *b;
  int i;

  d3if_SelectScene(cm_Sim.scene, 0);
  if (d3_Terrain != 0) {
    d3_Scenes_afa5[d3_CurrentScene].sky = d3_Scenes_afa5[0].sky;
    d3_Sky = d3_Scenes_afa5[0].sky;
    sv_UpdateWeather();
    d3sky_Init(d3_Sky, 1);
  }
  if (gm_ClockSeason(&ai_Clock) == 3)
    sv_UpdateSkyColors();
  cm_SceneDepth++;
  evt_NoGroup = -2;
  if (d3_DefaultScene->events != 0 && d3_DefaultScene->events[4].fn != 0)
    d3_DefaultScene->events[4].fn(d3_DefaultScene, 4, d3_DefaultScene->events[4].name, 0);
  cm_SceneEnterScript = evt_LastId;
  d3if_Prerender(1);
  if (cm_SceneFade != 0) {
    d2_ReleaseFade(cm_SceneFade);
    cm_SceneFade = 0;
  }
  d2_StartFade(0, 0, d2_ScreenWidth, d2_ScreenHVar, "BLACK", 0x5a, 0xa);
  memset(cm_CharInfoWindows, -1, 32 * sizeof(int));
  cm_InitDamagePops();
  for (i = 0; i < 6; i++)
    cm_arPortraits[i].win = -1;
  cm_FightSounds = sb_LoadSampleBank("kampf.sbf", 1);
  cm_CrossbowSounds = sb_LoadSampleBank("kampf\\armbrust.sbf", 1);
  cm_BombSounds = sb_LoadSampleBank("kampf\\bombeundtopf.sbf", 1);
  cm_DaggerSounds = sb_LoadSampleBank("kampf\\dolche.sbf", 1);
  cm_PistolSounds = sb_LoadSampleBank("kampf\\pistole.sbf", 1);
  cm_SwordSounds = sb_LoadSampleBank("kampf\\schwerter.sbf", 1);
  b = gm_BuildQuery(1, 1, rec->fight.attackerBld);
  if (b != 0)
    cm_AttackerRole = cm_FightRole(b);
  if (cm_AttackerRole == 2) {
    CM_LOAD_VOICES(Attacker, "DIEBE");
  } else if (cm_AttackerRole == 1) {
    CM_LOAD_VOICES(Attacker, "RAEUBER");
  } else if (cm_AttackerRole == 0) {
    CM_LOAD_VOICES(Attacker, "SOELDNER");
  }
  b = gm_BuildQuery(1, 1, rec->targetId);
  if (b != 0)
    cm_DefenderRole = cm_FightRole(b);
  if (cm_DefenderRole != cm_AttackerRole) {
    if (cm_DefenderRole == 2) {
      CM_LOAD_VOICES(Defender, "DIEBE");
    } else if (cm_DefenderRole == 1) {
      CM_LOAD_VOICES(Defender, "RAEUBER");
    } else if (cm_DefenderRole == 0) {
      CM_LOAD_VOICES(Defender, "SOELDNER");
    }
  } else {
    cm_DefenderClickVoices = cm_AttackerClickVoices;
    cm_DefenderAttackVoices = cm_AttackerAttackVoices;
    cm_DefenderOrderVoices = cm_AttackerOrderVoices;
    cm_DefenderTauntVoices = cm_AttackerTauntVoices;
    cm_DefenderPainVoices = cm_AttackerPainVoices;
  }
  sv_ScrollSpeed = 0.15f;
  sv_CameraEaseOn = 0;
}
/* 0x4d1a10's display: the fade to black, the sound banks and voices unloaded, the scene left; the bodies and the
   scene go with it where the fight has ended meanwhile, else at its end */
static void cm_FightHideScene(void) {
  EVTSCRIPT *e;
  int k;

  cm_FadeToBlack();
  if (cm_SceneEnterScript != -1 && (e = evt_FindById(cm_SceneEnterScript)) != 0)
    evt_Stop(e);
  if (d3_DefaultScene->events != 0 && d3_DefaultScene->events[5].fn != 0)
    d3_DefaultScene->events[5].fn(d3_DefaultScene, 5, d3_DefaultScene->events[5].name, 0);
  cm_StopGroupScripts();
  cm_WaitGroupScripts();
  if (cm_PickMarker != 0) {
    d3if_Delete(cm_PickMarker);
    cm_PickMarker = 0;
  }
  sb_UnloadSampleBank(cm_FightSounds);
  sb_UnloadSampleBank(cm_CrossbowSounds);
  sb_UnloadSampleBank(cm_BombSounds);
  sb_UnloadSampleBank(cm_DaggerSounds);
  sb_UnloadSampleBank(cm_PistolSounds);
  sb_UnloadSampleBank(cm_SwordSounds);
  sb_UnloadSampleBank(cm_AttackerClickVoices);
  sb_UnloadSampleBank(cm_AttackerAttackVoices);
  sb_UnloadSampleBank(cm_AttackerOrderVoices);
  sb_UnloadSampleBank(cm_AttackerTauntVoices);
  sb_UnloadSampleBank(cm_AttackerPainVoices);
  if (cm_AttackerRole != cm_DefenderRole) {
    sb_UnloadSampleBank(cm_DefenderClickVoices);
    sb_UnloadSampleBank(cm_DefenderAttackVoices);
    sb_UnloadSampleBank(cm_DefenderOrderVoices);
    sb_UnloadSampleBank(cm_DefenderTauntVoices);
    sb_UnloadSampleBank(cm_DefenderPainVoices);
  }
  sv_ScrollSpeed = 1.0f;
  if (d3_Terrain != 0) {
    d3_Sky = 0;
    d3_Scenes_afa5[d3_CurrentScene].sky = 0;
  }
  cm_SceneDepth--;
  d3anim_FreePath(d3_pCamera);
  d3t_CamMove = 0;
  d3t_CamMoving = 0;
  d3if_SelectScene(cm_StoredScene, 1);
  k = cm_FightShown();
  cm_FightSwitch(k, 0);
  cm_Sim.shown = 0;
  if (cm_Sim.phase == CM_FIGHT_NONE)
    cm_FightDropScene(cm_Fights[k]);
  snd_EndSpecialTrack();
  sv_CameraEaseOn = 1;
  d2_CopyCaption("");
}
/* the member slot of this machine's player in the fight's record, -1 none */
static int cm_FightMySlot(const CMPARTY *a) {
  int i;

  for (i = 0; i < a->used; i++)
    if (a->members[i] != -1 && a->members[i] == (int)ai_Chars[ai_PlayerId].netId)
      return i;
  return -1;
}
/* 0x4d63e0, a fight (a: the fight record) shown on a member's machine: the scene, the intro, the start dialog, the
   fight, the end dialog and the outro. The port's: every machine runs the fight (cm_FightOpen .. cm_FightClose, the
   party's shared run); this is its presentation, which catches up with it: the start dialog's answer goes out as an
   input while its phase is open, the fight loop shows the simulation while it runs, and what is past is skipped */
void cm_RunFight(CMPARTY *a) {
  char buf[0x800];
  AIOBJ *box;
  AIBLD *bld;
  int k = cm_FightOfParty(a->id), me = cm_FightMySlot(a), id = a->id, answer = 0;

  if (k == -1 || me == -1)
    return;
  cm_FightSwitch(k, 0);
  cm_Sim.shown = 1;
  cm_SceneDuration = CM_FIGHT_TIME;
  cm_FightOwner = a->host;
  cm_FightShowScene(cm_FightRecord);
  cm_FightIntro();
  if (cm_FightFixedLight != 0)
    d3_SetLightSet(2, 0, 1.0f, 1);
  else
    sv_UpdateSkyPhase(&ai_Clock);
  if (cm_FightAsking(id, CM_FIGHT_PHASE_START)) {
    answer = cm_FightStartDialog(cm_FightRecord);
    cm_AnswerParty(id, me, answer, -1);
  }
  cm_AnswerDone(id);
  while (cm_FightIsShared(id) && cm_Sim.phase == CM_FIGHT_SETUP && sv_RunFrame(0, CM_FIGHT_FRAME))
    ;
  if (cm_Sim.settled && me == 1 && answer >= 10) {
    txt_Format(buf, TXT_K_B2A_EVENT_VERTEIDIGER_FLUCHT_GELINGT);
    cm_MessageBox((intptr_t)buf, 0);
  } else if (!cm_Sim.settled && me == 1 && answer >= 10) {
    txt_Format(buf, TXT_K_B2A_EVENT_VERTEIDIGER_FLUCHT_MISSLINGT);
    cm_MessageBox((intptr_t)buf, 0);
  }
  if (cm_Sim.settled) {
    if (cm_Sim.loot != 0 && me == 0 && ai_IsLocalPlayer(cm_FightAttacker)) {
      box = 0;
      bld = gm_BuildQuery(1, 1, cm_FightRecord->fight.attackerBld);
      if (bld != 0)
        box = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN);
      if (cm_Sim.loot > 0)
        txt_Format(buf, TXT_K_B2A_EVENT_ANGREIFER_FLUCHT_GELINGT + (box != 0), cm_Sim.loot);
      else
        txt_Format(buf, TXT_K_B2A_EVENT_ANGREIFER_FLUCHT_MISSLINGT);
      cm_MessageBox((intptr_t)buf, 0x10);
    }
  } else if (cm_Sim.phase == CM_FIGHT_RUNNING || cm_Sim.phase == CM_FIGHT_OVER) {
    /* 0x4e3830's member turn, which the fight's loop ran in */
    cm_CutChar = gm_FindChar(a->members[me]);
    cm_PartyTurn = me;
    cm_CollectSceneChars();
    cm_FightLoop(&cm_FightCuts[me], 0);
    cm_FightRest();
    cm_ClearDamagePops();
    cm_FightEndDialog(cm_FightRecord);
    cm_FightOutro();
  }
  cm_FightHideScene();
  cm_FightRest();
}
/* the original's fight loop frame (cm_FightLoop) without its display: the computers' orders when due, the winner,
   the members' orders, then the poison, the fighters' turn and the bombs */
static void cm_FightStep(void) {
  AICHAR *o;
  int i;

  if (cm_Sim.clock >= cm_Sim.ordersAt) {
    for (i = 0; i < cm_FightRecord->used; i++) {
      if (cm_FightRecord->members[i] == -1)
        continue;
      o = gm_FindChar(cm_FightRecord->members[i]);
      /* the port's: a human who left the game leaves his side to the computer's orders, as a computer's */
      if (o != 0 && !cm_HumanPlaying(o))
        cm_GiveFightOrders(o);
    }
    cm_Sim.ordersAt = cm_Sim.clock + CM_FIGHT_ORDERS_TICKS;
  }
  cm_CheckFightWinner(cm_FightRecord);
  for (i = 0; i < cm_FightRecord->used; i++) {
    if (cm_FightRecord->members[i] != -1)
      cm_RunCutOrders(&cm_FightCuts[i]);
  }
  cm_PoisonStep();
  cm_TurnFighters();
  cm_UpdateBombs();
  cm_UpdateGrenades();
}
/* the port's (the fight between machines, docs/simulation.md): each running fight's simulation in the tick's step
   (sv_SimTick), in its scene with its own generator. The original ran it in the fight loop's frames on the fight's
   machines, the orders and the winner on the fight owner's, which sent their effects, and the blows' damage on each
   machine by its own draws. It ends with a winner or at the countdown's end (CM_FIGHT_TIME of cm_SceneTick's
   periods); the effects of its orders are applied at the step's end (cm_FightFlush) */
void cm_FightTick(void) {
  int k, was, cur;

  for (k = 0; k < CM_FIGHTS; k++) {
    if ((k == cm_FightCur ? cm_Sim.phase : cm_Fights[k]->sim.phase) != CM_FIGHT_RUNNING)
      continue;
    was = cm_FightEnter(k);
    if (!cm_FightPaused) {
      cur = d3_CurrentScene;
      d3if_SelectScene(cm_Sim.scene, 1);
      cm_FightLocal = 1;
      if (cm_FightWinner == 0)
        cm_FightStep();
      cm_FightFlush();
      cm_FightLocal = 0;
      d3if_SelectScene(cur, 1);
      cm_Sim.clock++;
      if (cm_FightWinner != 0 || cm_Sim.clock >= (unsigned int)CM_FIGHT_TIME * CM_SCENE_TICK_TICKS) {
        cm_Sim.phase = CM_FIGHT_OVER;
        netsum_Trace("fight: party %d over at %u ticks, winner %d", cm_Sim.partyId, cm_Sim.clock,
                     cm_FightWinner != 0 ? cm_FightWinner->netId : -1);
      }
    }
    cm_FightLeave(was);
  }
  cm_FightRest();
}
/* a fight body's action callback (ch.c), with its fight's state, generator and scene */
void cm_FightActionCB(CHACTION *a) {
  int k, idx = d3t_SceneIndex(ch_ActBody(a)->scene), was, cur;

  for (k = 0; k <= CM_FIGHT_KEPT; k++)
    if (idx >= 0 && (k == cm_FightCur ? cm_Sim.scene : cm_Fights[k]->sim.scene) == idx)
      break;
  if (k > CM_FIGHT_KEPT) {
    ch_ActionCallbacks[a->callback](a);
    return;
  }
  cur = d3_CurrentScene;
  was = cm_FightEnter(k);
  d3if_SelectScene(idx, 1);
  ch_ActionCallbacks[a->callback](a);
  d3if_SelectScene(cur, 1);
  cm_FightLeave(was);
}
/* the fight of a party's message (a cut entry, a fight command, the pause) selected: 0 for none */
int cm_FightSelectParty(int id) {
  int k = cm_FightOfParty(id);

  if (k == -1)
    return 0;
  cm_FightSwitch(k, 0);
  return 1;
}
void cm_FightSelectRest(void) { cm_FightRest(); }

int cm_FightEnterParty(int id, int *scene) {
  int k = cm_FightOfParty(id), was;

  if (k == -1)
    return -1;
  *scene = d3_CurrentScene;
  was = cm_FightEnter(k);
  d3if_SelectScene(cm_Sim.scene, 1);
  return was;
}
void cm_FightLeaveParty(int was, int scene) {
  d3if_SelectScene(scene, 1);
  cm_FightLeave(was);
  if (cm_FightDepth == 0)
    cm_FightRest();
}

int cm_FightSelectSlot(int k, unsigned int *rng) {
  cm_FightSwitch(k, 0);
  *rng = cm_Fights[k]->rng;
  return cm_Sim.phase != CM_FIGHT_NONE;
}
int cm_FightGrenade(int i, D3OBJECT **obj, int *x, int *y) {
  if (cm_GrenadesArr[i].obj == 0)
    return 0;
  *obj = cm_GrenadesArr[i].obj;
  *x = cm_GrenadesArr[i].x;
  *y = cm_GrenadesArr[i].y;
  return 1;
}

int cm_FightPauseArrived(const int *arg) {
  AICHAR *o;
  int i;

  if (cm_FightSelectParty(arg[CMSYS_PARTY_ID]) == 0)
    return 0;
  if (cm_Sim.phase == CM_FIGHT_RUNNING) {
    cm_FightPaused = cm_FightPaused == 0;
    for (i = 0; i < 32; i++) {
      o = ai_SceneCharsEntries[i];
      if (o != 0)
        ch_PauseAnim(AI_SCENE(o), cm_FightPaused);
    }
  }
  cm_FightRest();
  return 1;
}
CMFIGHTSIM cm_Sim = {.phase = CM_FIGHT_NONE, .partyId = -1};

/* the ticks of the fight's simulation between two orders of one fighter by the autoplay (cm_AutoFight): its orders
   take a turn to arrive */
#define CM_AUTOFIGHT_TICKS 0x46
/* the port's AUTOPLAY in the fight (main_AutoPlay): each living fighter of the player's side without an order in the
   record (cm_FightCuts: the network player's r is the copy his answer started with) is ordered to attack its nearest
   enemy (cm_NearestEnemy), as a click on it would (cm_OrderClick) */
static void cm_AutoFight(CMMEMBERSTATE *r) {
  CMMEMBERSTATE *live = 0;
  AICHAR *c, *t;
  int i, j;

  if (main_AutoPlay == 0 || cm_Sim.phase != CM_FIGHT_RUNNING || cm_FightWinner != 0)
    return;
  for (i = 0; i < CM_FIGHT_MEMBERS && live == 0; i++) {
    if (cm_FightCuts[i].memberId == r->memberId)
      live = &cm_FightCuts[i];
  }
  if (live == 0)
    return;
  for (i = 0; i < 32; i++) {
    c = ai_SceneCharsEntries[i];
    if (c == 0 || AI_SCENE(c) == 0 || c->lifeState == 0 || !(ai_LedSelectBits(cm_CutChar->id, c) & 0x800))
      continue;
    if (cm_Sim.clock < cm_AutoFightAt[i])
      continue;
    for (j = 0; j < 16 && live->entries[j].charId != (int)c->netId; j++)
      ;
    if (j < 16 && live->entries[j].state != 0)
      continue;
    t = cm_NearestEnemy(c);
    if (t == 0 || t->lifeState == 0)
      continue;
    cm_OrderAttack(r, c, t, 0, 0);
    cm_AutoFightAt[i] = cm_Sim.clock + CM_AUTOFIGHT_TICKS;
  }
}
/* 0x4d6970, one frame of the fight UI (r: the fight record): the countdown bar cm_FightTimeBar sized to the fight area,
   the redraws 0x525ff0 .. 0x4ce830, and the click on the button cm_FightButton (while 0x6f0d88 / 0x6f0cf4 are clear) sends
   message 0x50 with the cut entry of the player's character (0x4cdf00) in state 5, else the dialog is closed
   (0x6f22a0). The port's: the countdown is the fight's simulation's (cm_Sim.clock), which also ends the fight (its
   loop closes then, cm_FightLoop), not this machine's scene timer; the bombs run in the simulation (cm_FightTick) */

void cm_FightFrame(CMMEMBERSTATE *r) {
  CMFIGHTORDER sl;
  CMFIGHTORDER *q;

  d2_SetObjValue(cm_FightTimeBar, 0, cm_SceneDuration,
                 cm_SceneDuration - (int)(cm_Sim.clock / CM_SCENE_TICK_TICKS));
  sv_BorderCameraView();
  cm_UpdatePortraits();
  cm_UpdatePointer();
  cm_ClickSceneChar();
  cm_FightMouse(r);
  cm_UpdateSceneChars();
  cm_UpdateCharInfoWins(r);
  cm_AutoFight(r);
  if (cm_Sim.phase != CM_FIGHT_OVER && cm_FightWinner == 0 && d2_ClickId != -1 && d2_PointerObj == cm_FightButton) {
    q = cm_FightOrderSlot(r, cm_CutChar);
    memcpy(&sl, q, sizeof(CMFIGHTORDER));
    sl.charId = cm_CutChar->netId;
    sl.state = 5;
    cm_SendFightOrder(r->memberId, &sl);
  }
}
/* 0x4d6a50, builds the fight UI: the form "cutscenes\combat" (cm_FightForm), the button cm_FightButton (text
   TXT_K_WEITERE_MELDUNGEN_AUFGEBEN) and the bar cm_FightTimeBar at the bottom, then the portrait boxes (0x4cfe70 / 0x4cfc10) */

void cm_BuildFightUI(void) {
  int v, t;

  v = d2_OpenForm(0, 0, "cutscenes\\combat");
  cm_FightForm = v;
  d2_PlaceMainWindow(v, 3);
  d2_SetForm(v, 0);
  t = d2_WinCreateSlider(0x10, 0xc, 0xbf,
                         txt_Ptrs[TXT_K_WEITERE_MELDUNGEN_AUFGEBEN],
                         d2_LastWindow);
  cm_FightButton = t;
  d2_Objs_ptr[t].centred = 1;
  d2_CenterObj(cm_FightButton);
  t = d2_WinOpenSlider((d2_LastWindowPtr->w - 0x190) / 2, 0x37, 0x190, 0,
                       cm_SceneDuration, 0x83, 0x42, d2_LastWindow);
  cm_FightTimeBar = t;
  d2_Objs_ptr[t].font = 0x54;
  d2_Objs_ptr[d2_WinsTbl[d2_LastWindow].parent].interactive = 1;
  d2_SetForm(cm_TextBox, 0);
  io_PrintText((intptr_t)"$C");
  cm_ClosePortraits();
  cm_BuildPortraits();
}
/* 0x4d6b70, closes the fight UI: the form cm_FightForm, the marks (0x4d08c0), the portrait boxes */

void cm_CloseFightUI(void) {
  d2_CloseView(cm_FightForm);
  cm_FightForm = 0;
  cm_ClearMarks();
  cm_ClosePortraits();
}
/* 0x4d6ba0, the action of one fighter (f): the target's health is set; a blow (not with the pot 0x174 or the bomb
   0x176) by a fighter that is idle or walking / standing (action 0x2d / 0x3a) shouts the attack (1 in 10), takes the
   damage off the target when it lands and queues the strike: "kampf/schlagen1" without a weapon, else cm_HitAction
   with the weapon's animation (speed 1.4; a landing blow of the weapons 0x16e / 0x172 ends the action), then a pause.
   The pot queues cm_LayBombAction (the thrower's own fight places it at the free cell near him, cm_SendObjCell), the
   bomb cm_ThrowBombAction with the throw sound; both end the action.
   The port's: every machine runs it in the fight's simulation (cm_RunFightCommand), so the pot's thrower
   steps away on each (the original's on the fight owner's, by message); the shout is drawn from the presentation
   generator (the original's rand()), the sound being each machine's own */

void cm_FighterAct(CMFIGHTORDER *f) {
  struct D3SM *h = d3_DefaultScene->hmap;
  AICHAR *c, *tgt, *side;
  AIWEAPON *k;
  CHACTION *x, *ev;
  char *s, *d;
  int dmg, lands, ox, oy;
  float py;

  if (f->state == 0 || f->charId == -1)
    return;
  c = cm_FindFighter(f->charId);
  k = cm_CharWeapon(c);
  side = cm_SideOf(c); /* in a fight: the leader of the fighter's side */
  tgt = cm_FindFighter(f->stateArg);
  if (tgt != 0)
    tgt->healthOffset = f->targetHealth;
  if (!(k != 0 && (k->id == ob_BOMBE || k->id == ob_TOPFGRANATE))) {
    if (f->turn != 0 &&
        ((x = AI_SCENE(c)->actions) == 0 || x->type == 0x2d || x->type == 0x3a)) {
      if (rng_PresRandom(10) > 8) {
        if (side->netId == cm_FightAttacker->netId)
          cm_FightVoice(c->id, cm_AttackerAttackVoices, "_K_C2C_ANGRIFF", -1,
                         500);
        else
          cm_FightVoice(c->id, cm_DefenderAttackVoices, "_K_C2C_ANGRIFF", -1,
                         500);
      }
      lands = f->hit;
      dmg = f->damage;
      if (lands != 0)
        tgt->healthOffset -= dmg;
      if (k == 0)
        ch_QueueAnim(AI_SCENE(c), "kampf/schlagen1", 1);
      else {
        if (k->id == 0) {
          if (lands != 0)
            ev = ch_AddActionCB(AI_SCENE(c), CH_CB_HIT, 8, 0x2e, 1);
          else
            ev = ch_AddActionCB(AI_SCENE(c), CH_CB_HIT, 2, 0x2e, 1);
        } else if (lands != 0)
          ev = ch_AddActionCB(AI_SCENE(c), CH_CB_HIT, 6, 0x2e, 1);
        else
          ev = ch_AddActionCB(AI_SCENE(c), CH_CB_HIT, 2, 0x2e, 1);
        ev->play.speed = 1.4f;
        ev->hit.victim = tgt != 0 ? (int)tgt->netId : -1;
        ev->hit.hitter = c->netId;
        ev->hit.damage = dmg;
        ev->hit.sideId = side->netId;
        for (s = k->anim, d = ev->animName; (*d++ = *s++) != 0;)
          ;
        if ((k->id == ob_GIFTDOLCH || k->id == ob_SCHATTENDOLCH) && lands != 0) {
          f->charId = -1;
          f->state = 0;
        }
      }
      ch_AddAction(AI_SCENE(c), 0x3b, cm_CutRandom(0x1e) + 0x8c);
    }
  }
  if (k->id == ob_BOMBE && f->hit != 0) {
    ev = ch_AddActionCB(AI_SCENE(c), CH_CB_LAY_BOMB, 6, 0x2e, 1);
    ev->pot.thrower = c->netId;
    ev->pot.x = f->x;
    ev->pot.y = f->z;
    strcpy(ev->animName, "spezial/einhaendig_vom_boden_nehmen");
    if (!d3_GetHeightAt(h, &AI_SCENE(c)->obj->pos, &d2_HelpX, &d2_HelpY, &py))
      return;
    cm_BestCellNear(c, d2_HelpX, d2_HelpY, 8, &ox, &oy);
    cm_SendObjCell(AI_SCENE(c)->obj->name, ox, oy, 0);
    f->charId = -1;
    f->state = 0;
  }
  if (k->id == ob_TOPFGRANATE && f->turn != 0) {
    ev = ch_AddActionCB(AI_SCENE(c), CH_CB_THROW_BOMB, 5, 0x2e, 1);
    ev->bomb.thrower = c->netId;
    ev->bomb.x = f->x;
    ev->bomb.y = f->z;
    for (s = k->anim, d = ev->animName; (*d++ = *s++) != 0;)
      ;
    ch_AddAction(AI_SCENE(c), 0x3b, cm_CutRandom(0x1e) + 0x8c);
    cm_FightSample(cm_BombSounds, "topfwerfen_s", 1, 0x3f, 0x7f, 0, 0);
    f->charId = -1;
    f->state = 0;
  }
}
/* 0x4d6f60, stops the actions of the fighter in the fight slot f (id, active): 0x405610 on its scene character */

void cm_FightSlotStop(CMFIGHTORDER *f) {
  AICHAR *c;

  if (f->state != 0 && f->charId != -1) {
    c = cm_FindFighter(f->charId);
    if (c != 0)
      ch_StopActions(AI_SCENE(c));
  }
}
/* 0x4d6f90, the cheer of the winner in the fight slot f: event 0x4d3ac0 with the animation "gestik/jubeln" */

void cm_FightSlotCheer(CMFIGHTORDER *f) {
  AICHAR *c;
  CHACTION *ev;

  if (f->state != 0 && f->charId != -1) {
    c = cm_FindFighter(f->charId);
    ev = ch_AddActionCB(AI_SCENE(c), CH_CB_CHEER, 5, 0x2e, 1);
    ev->cheer.fighter = c->netId;
    strcpy(ev->animName, "gestik/jubeln");
  }
}
/* 0x4d7000, the fighter slot f picks up the object lying at its place (dummy): the object (0x449690) is marked as
   held by the character's side (cm_SetWareHolder, the original's AIOBJ.belongsTo), event 0x4d3ae0 */

void cm_FightSlotPickUp(CMFIGHTORDER *f) {
  AICHAR *c, *side;
  D3OBJECT *o;
  CHACTION *ev;

  if (f->state != 0 && f->charId != -1) {
    c = cm_FindFighter(f->charId);
    side = cm_SideOf(c);
    ch_StopActions(AI_SCENE(c));
    o = d3_FindObject(0, 0x40, 0, f->dummy);
    if (o != 0) {
      cm_SetWareHolder(o->owner, side->id);
      ev = ch_AddActionCB(AI_SCENE(c), CH_CB_PICK_UP, 5, 0x2e, 1);
      ev->pickUp.fighter = c->netId;
      CH_ACTION_OBJECT(ev) = o;
      strcpy(ev->animName, "spezial/einhaendig_vom_boden_nehmen");
    }
  }
}
/* 0x4d70a0, the fighter slot f puts down the object it carries (cm_FightWares) at its place */

void cm_FightSlotPutDown(CMFIGHTORDER *f) {
  AICHAR *c;
  D3OBJECT *o, *body;
  CHACTION *a;

  if (f->state != 0 && f->charId != -1) {
    c = cm_FindFighter(f->charId);
    ch_StopActions(AI_SCENE(c));
    d3_FindObject(0, 0x40, 0, f->dummy);
    o = *cm_FightWare(c);
    if (o != 0) {
      body = AI_SCENE(c)->obj;
      d3_SetWorldPosRot(o, &body->pos, &body->matrix);
      d3if_Show(o, 1);
      *cm_FightWare(c) = 0;
    }
    a = ch_AddAction(AI_SCENE(c), 0x2e, 1);
    strcpy(a->animName, "spezial/einhaendig_vom_boden_nehmen");
  }
}
/* 0x4d7150, the character in the fight slot f is the winner so far (cm_FightWinner): text 0x11b7 */

void cm_FightSlotWinner(CMFIGHTORDER *f) {
  char buf[0x100];
  AICHAR *c;

  c = gm_FindChar(f->charId);
  cm_FightWinner = c;
  txt_Format(buf, TXT_K_WEITERE_MELDUNGEN_GIBT_AUF, c->id);
  cm_FightStatus(buf);
}
/* 0x4d7190, the escape flag of a fighter action f: the escape dummy named by f gets the fighter as its owner (the
   fighter marked fled, text 0x11b8); when the owner changes the old flag is deleted and a new "ub_FLUCHTFLAGGE" object
   (animated, the texture set 'g' + crestPicture of the side leader of the kinds 5 .. 7, named "CONQUER_FLAG") is put at
   the dummy's place (the name of the fled bit is a reasoned guess from the flag). */

void cm_PlantEscapeFlag(CMFIGHTORDER *f) {
  AICHAR *c = 0;
  D3OBJECT *o, *r;
  AICHAR *side;
  char buf[0x100];
  D3VECTOR4 pos;
  D3VECTOR rot;
  char k;

  if (f->state != 0) {
    o = d3_FindObject(0, 0x40, 0, f->dummy);
    if (f->charId != -1) {
      c = cm_FindFighter(f->charId);
      ch_SetFlag(AI_SCENE(c), CH_FLED, 1);
      txt_Format(buf, TXT_K_WEITERE_MELDUNGEN_EROBERT_FELD, c->id);
      cm_FightStatus(buf);
    }
    if (o->owner != c) {
      if (o->flagObj != 0) {
        d3if_Delete(o->flagObj);
        o->flagObj = 0;
      }
      if (c != 0) {
        rot.x = 0;
        rot.y = 0;
        rot.z = 0;
        d3_PointToWorld(o, &o->pos, &pos.v);
        r = d3_CreateObject(0, &pos.v, &rot, "ub_FLUCHTFLAGGE");
        cm_FlagObjects[cm_FlagObjectCount] =
            d3_CreateObject(0, &pos.v, &rot, "");
        d3t_PlayAnim(r, "sonstiges/anim_FLUCHTFLAGGE.baf", 1);
        side = cm_SideOf(c); /* in a fight: the leader of the fighter's side */
        if (side != 0 && side->crestPicture != 0 &&
            (side->kind == AICHAR_COMPUTER || ai_IsHuman(side)))
          k = side->crestPicture + 'g';
        else
          k = 0;
        if (k != 0)
          d3if_SelectTextureSet(r, r->info, k, 1);
        sprintf(r->name, "CONQUER_FLAG");
        r->owner = 0;
        r->kind = 4;
        r->mask = 1;
        r->stateFlags = (r->stateFlags & ~D3OF_TRANSIENT2) | D3OF_S6 | D3OF_TRANSIENT1;
        o->flagObj = r;
      } else
        o->flagObj = 0;
    }
    o->owner = c;
  }
}
/* 0x4d7360, the attack of the fighter c on the fighter g (rec: c's member state): -1 when c cannot attack (a used-up
   weapon of the kinds 1 / 2, c's actions busy). In range (or with a weapon that is not one of the melee kinds) the hit
   is rolled (random 255 against the weapon's accuracy percent of c's skills[3]) with the damage (dmgMin .. dmgMax
   percent of g's life value, * 1.25 when c's side leader has the item 0x2b9); in the player's own fight a melee attack
   also orders the other side's AI to strike back (cm_OrderAttack, unless an order is pending); the fight command 2 goes
   out (cm_SendFightCommand). Out of range c walks to the free cell near g (cm_SendObjCell), unless c holds its place.
   Returns the send slot, -1 when nothing was sent.
   The port's: it runs in the fight's simulation on every machine (cm_RunCutOrders): the hit is rolled
   from the fight's generator (cm_CutRandom, the original's rand()), the strike-back is ordered on every machine (the
   original's on the fight owner's, while that order's slot was not pending in its send ring) and the real
   character's AI_STANDING_FOUGHT is set in place (cm_FightMarkFought) */

int cm_Attack(CMMEMBERSTATE *rec, AICHAR *c, AICHAR *g) {
  struct D3SM *h = d3_DefaultScene->hmap;
  CMFIGHTORDER s;
  AIWEAPON *k;
  AIOBJ *item;
  AICHAR *side;
  CMMEMBERSTATE *other;
  CMFIGHTORDER *e;
  int i, n, hit, state;
  int r;

  memset(&s, 0, sizeof(s));
  s.charId = c->netId;
  s.state = 2;
  s.stateArg = g->netId;
  if (c->formation == 1 || c->formation == 2 || c->formation == 3)
    s.held = 1;
  k = cm_CharWeapon(c);
  if (k->kind == AI_WEAPON_KIND_SHOTS || k->kind == AI_WEAPON_KIND_THROWS) {
    item = cm_CharWeaponItem(c);
    if (item != 0 && item->weapon.usesLeft <= 0)
      return -1;
  }
  if (!(k->id == ob_DOLCH || k->id == ob_RAPIER || k->id == ob_GROSSSCHWERT || k->id == ob_GIFTDOLCH ||
        k->id == ob_SCHATTENDOLCH || k->id == 0 || k->id == ob_TOPFGRANATE) ||
      !(cm_CharObjDistXZ(c, AI_SCENE(g)->obj) > k->range)) {
    if (AI_SCENE(c)->actions != 0)
      return -1;
    r = cm_CutRandom(0xff);
    side = cm_SideOf(c); /* in a fight: the leader of the fighter's side */
    if (r > 0xff - (int)((k->accuracy * 0.01) * c->skills[AI_SKILL_COMBAT]))
      hit = 1;
    else
      hit = 0;
    if (hit != 0)
      s.damage = (int)((double)(unsigned int)(cm_CutRandom(k->dmgMax - k->dmgMin) +
                                              k->dmgMin) *
                       g->vitality * 0.01);
    else
      s.damage = 0;
    if (side != 0 && ai_InventoryHas(side, ob_WAFFENGIFT) != 0)
      s.damage = (int)(s.damage * 1.25f);
    s.turn = 1;
    s.hit = hit;
    if (k->kind == 0) {
      other = 0;
      n = cm_FightRecord->used;
      for (i = 0; i < n; i++) {
        if (cm_FightRecord->members[i] != -1 && rec != &cm_FightCuts[i]) {
          other = &cm_FightCuts[i];
          break;
        }
      }
      e = cm_FightOrderSlot(other, g);
      state = e->state;
      e->orderSlot = -1;
      if (state == 0) {
        item = cm_CharWeaponItem(g);
        if (item != 0 && item->weapon.usesLeft > 0)
          e->orderSlot = cm_OrderAttack(other, g, c, 0, 0);
      }
    }
    cm_FightMarkFought(c);
    return cm_SendFightCommand(c, 2, &s);
  }
  {
    int ix, iz;
    float py;

    if (AI_SCENE(c)->actions != 0 || s.held != 0)
      return -1;
    if (!d3_GetHeightAt(h, &AI_SCENE(g)->obj->pos, &ix, &iz, &py))
      return -1;
    if (cm_FindNearCell(ix, iz, &ix, &iz) == 0)
      return -1;
    return cm_SendObjCell(AI_SCENE(c)->obj->name, ix, iz, 0);
  }
}
