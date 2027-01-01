/* ls.c -- Save games: writing, reading and sending over the network. */
struct D3SM;
#include "sdl3_time.h"
#include "sdl3_string.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <windows.h>
#include "f3gm.h"
#include "d3.h"
#include "gv.h"
#include "ai.h"
#include "vfs.h"
#include "he.h"
#include "f3gm_carry.h"
#include "txt.h"
#include "data_views.h"
#include "ls.h"
#include "preview.h"
#include "d3_types.h"
extern int gm_CntNodeTree;
#include "cm_types.h"
extern void main_LoadProgressCallback(int kind, int cur, int total);
extern int gm_QueryDepth_gxu7;

#include "cm.h"
int ls_Language = 65535; /* 0x62364c, the language number ( */
int ls_Version = LS_VERSION; /* 0x623650 */
const char ls_LanguageNames[][0x40] = {
    "GERMAN", "ENGLISH", "FRENCH", "ITALIAN",
    "SPANISH"};                /* 0x5ee978, the language names (5 of */
unsigned char ls_SaveSlot = 0; /* 0x6f1c38, the slot the save header records */

#define LS_W(p, sz)                                                            \
  if (vfs_fwrite((p), (sz), 1, f) <= 0)                                        \
    return 0;
#include "rd_types.h" /* G15BK */

#define LS_R(p, sz)                                                            \
  if (ls_Read((p), (sz), 1, f) == 0)                                           \
    return 0;

extern int f3gm_ObjectCount;     /* 0x6f1bdc */
char d3if_ClearScene(int index); /* 0x447e60 */

extern int hst_TextCurrent, hst_TextFirst; /* 0x601060, 0x601058 */
#include "f3init.h"
#include "sv.h"
#include "ahm.h"
#include "am.h"
#include "amt.h"
#include "anm.h"
#include "hst.h"
#include "main.h"
#include "mem.h"
#include "rt.h"
#include "poker.h"
#include "mission.h"
#include "sv_t.h"
#include "lc.h"
#include "ch.h"
#include "d2.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_int_io.h"
#include "d3_interface.h"
#include "d3_sm.h"
#include "menu.h"
#include "dd_vesa.h"
#include "hmt.h"
#include "d3_anim.h"
#include "netsum.h" /* the port's network trace */
#include "tb.h"
#include "simrng.h" /* the port's: the generators in the save (ls_WriteGameState) */
#include "rng.h"
#include "netrec.h" /* netrec_MinuteUnits */
#include "aishared.h" /* the port's: the homes in the save */
#include "d3_wr_io.h" /* the port's: the scene's shared part */

static int ls_WriteGameTicks(VFSFILE *f);
static void ls_ReadGameTicks(VFSFILE *h);
static int ls_WriteGameState(VFSFILE *f);
static void ls_ReadGameState(VFSFILE *h);
static int ls_WriteLocal(VFSFILE *f);
static int ls_WriteNoBookmarks(VFSFILE *f);
static void ls_NumberBodies(void);

/* the port's (docs/saves.md, the shared part and the local trailer): a save's shared part is the same on every
   machine of a network game, written as the machine of the first human still playing (ai_FirstHomePlayer) has it:
   his character is the header's player and ai_PlayerId, the humans' kinds his machine's. This machine's own view of
   the game (its player, the camera, the message boxes, the quick list) follows in the local trailer */
static int ls_View = AI_NO_CHAR;

static int ls_ViewOf(void) {
  AICHAR *c = ai_FirstHomePlayer();

  return c != 0 ? (int)(c - ai_Chars) : ai_PlayerId;
}

/* he_EventTop: view of ai_Ids.nextEventId (tools/data_views.py) */

void he_FreeEvents(void); /* 0x53d590 */

/* 0x519010, the language number of the name s (case-insensitive, one of the five of the table 0x5ee978), 0xffff when
   unknown; kept in 0x62364c */

int ls_LanguageOf(char *s) {
  char buf[0x40];
  int i;

  strcpy(buf, s);
  strupr(buf);
  ls_Language = 0xffff;
  for (i = 0; i < 5; i++) {
    if (strcmp(ls_LanguageNames[i], buf) == 0) {
      ls_Language = i;
      return i;
    }
  }
  return 0xffff;
}
/* 0x5190a0, the language number found by 0x519010 */

int ls_GetLanguage(void) { return ls_Language; }
/* 0x5190b0, writes the save game name (vfs_Tfopen "wb"): remembers the path in ls_stPathSave, turns the references
   into ids (ls_RefsToIds), writes the header (ls_WriteSaveHeader, flags) and the fixed globals (the id counters, the
   clock, the own player and its character's netId, the character counters, the update block), then the writers of
   the subsystems in this order: objects, buildings, player records, characters, town slots, offices, the scene
   relink and, when (flags & 2) == 0, the graveyard, relations, statistics, avatars, the player table, parties,
   history, message queues, environment, scene records, missions, slot table, settings, walk, hmt and routes. The
   first writer that fails closes the file, turns the ids back into references (ls_IdsToRefs) and returns 0; returns
   1 after the last. */

int ls_SaveGame(char *name, char *path, unsigned flags) {
  VFSFILE *f;
  int ok;

  f = vfs_Tfopen(name, "wb", vfs_Root);
  if (f == 0)
    return 0;
  ok = ls_SaveGameTo(f, path, flags);
  vfs_fclose(f);
  return ok;
}

int ls_SaveGameTo(VFSFILE *f, char *path, unsigned flags) {
  strcpy(ls_stPathSave.path, path);
  ls_RefsToIds();
  ls_NumberBodies();
  if (ls_WriteSaveHeader(f, flags) == 0) {
    ls_IdsToRefs();
    return 0;
  }
  vfs_fwrite(&ai_Ids.nextObjectId, sizeof(ai_Ids.nextObjectId), 1, f);
  vfs_fwrite(&ai_Ids.nextEventId, sizeof(ai_Ids.nextEventId), 1, f);
  vfs_fwrite(&ai_Clock, sizeof(ai_Clock), 1, f);
  vfs_fwrite(&ai_TownSlot, 1, 1, f);
  vfs_fwrite(&ai_TownChar->netId, sizeof(ai_TownChar->netId), 1, f);
  vfs_fwrite(&ai_Ids.nextFamilyId, sizeof(ai_Ids.nextFamilyId), 1, f);
  vfs_fwrite(&ai_Ids.nextPlayerRecord, sizeof(ai_Ids.nextPlayerRecord), 1, f);
  vfs_fwrite(&ai_CharCount, sizeof(ai_CharCount), 1, f);
  vfs_fwrite(&ls_SpareInt, sizeof(ls_SpareInt), 1, f);
  vfs_fwrite(&ai_UpdateInfo, sizeof(AIUPDATE), 1, f); /* 0xf89580 */
  vfs_fwrite(&ai_Ids.nextPartyId, sizeof(ai_Ids.nextPartyId), 1, f);
  vfs_fwrite(&ai_Ids.nextCrimeId, sizeof(ai_Ids.nextCrimeId), 1, f);
#define LS_STEP(fn)                                                            \
  if (fn(f) == 0) {                                                            \
    ls_IdsToRefs();                                                            \
    return 0;                                                                  \
  }
  LS_STEP(ls_WriteObjects)
  LS_STEP(ls_WriteBuildings)
  LS_STEP(ls_WritePlayerRecords)
  LS_STEP(ls_WriteCharacters)
  LS_STEP(ls_WritePlayerSlots)
  LS_STEP(amt_SaveAemter)
  LS_STEP(ls_RelinkScene)
  if ((flags & 2) == 0) {
    LS_STEP(gv_WriteCrimes)
    LS_STEP(ls_WriteRelations)
    LS_STEP(ls_WriteStatistics)
    LS_STEP(ls_WriteAvatars)
    LS_STEP(ls_WriteEventTables)
    LS_STEP(ls_WriteParties)
    LS_STEP(ls_WriteHistory)
    LS_STEP(ls_WriteMessageQueues)
    LS_STEP(ls_WriteEnvironment)
    LS_STEP(ls_WriteSceneRecords)
    LS_STEP(ai_SaveMissions)
    LS_STEP(ls_WriteNoBookmarks)
    LS_STEP(ai_SaveSettings)
    LS_STEP(ahm_SaveWalk)
    LS_STEP(hmt_Save)
    LS_STEP(rt_SaveRoutes)
    LS_STEP(ls_WriteGameTicks)
    LS_STEP(ls_WriteGameState)
    LS_STEP(ls_WriteLocal)
    /* @original the full save ends with its own copy of the closing return: with one shared return VC6
       cross-jumps all the failure blocks into one tail, the original keeps one per step */
    ls_IdsToRefs();
    return 1;
  }
  LS_STEP(ls_WriteLocal)
  ls_IdsToRefs();
  return 1;
}
/* 0x5194c0, writes the save game header (LSHDR) field by field to f: the version LS_VERSION (kept in ls_Version), the
   flags (the argument), the home town's slot (its name, the two words +0x40 / +0x44, the byte +0x48), ai_NumPlayers,
   the clock, then the player's character (its texts +0x30 / +0x40, the bytes +0xc, the word +0x54, the bytes +0x164 /
   +0x166 / +0xd, its worth through gm_GetWorth / gm_ConvertMoney and the byte +9) or, without one (ai_PlayerId
   0xffff), "SCENARIO" and zero bytes (the worth 0; the original wrote its uninitialised stack word), then
   ls_SaveSlot, the id of the player's building (or the fallback one, -1 none), the id of the object the info panel
   shows (-1 none), the second word of the 8 cm_SaveAcks slots, the screen shot (0xa0 x 0x78 pixels of
   ai_ScrImage_arr split into 3 bytes each by preview_ToRGB, 0xe100 bytes), ai_Difficulty and the first 0x60 bytes of
   ls_stPathSave. Returns 1, 0 when one of the checked writes fails (the shot buffer is then not freed). */

int ls_WriteSaveHeader(VFSFILE *f, unsigned flags) {
  unsigned char noJob, noByteD, noOffice, noByte9;
  int ref;
  int worth;
  unsigned char *shot;
  int version;
  char noText[0x10] = "SCENARIO";
  LSHDR hdr;
  int i;
  GMTOWN *slot;

  noByte9 = noByteD = noOffice = noJob = 0;
  worth = 0;
  ref = -1;
  ls_View = ls_ViewOf();
  shot = (unsigned char *)mem_Alloc(0xe100, "ls:tmp");
  memset(&hdr, 0, sizeof(hdr)); /* the port's: the player name is written as 0x20 bytes, the stack's after its end;
                                    the network save's acknowledgement hashes them (ai_SaveNetworkGame), so a replay's
                                    differed from the recording's */
  version = LS_VERSION;
  ls_Version = LS_VERSION;
  if (vfs_fwrite(&version, sizeof(version), 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&flags, 1, 1, f) <= 0)
    return 0;
  slot = &ai_Towns[ai_TownSlot];
  strcpy(hdr.player, slot->name);
  hdr.playerWords[0] = slot->mapX;
  hdr.playerWords[1] = slot->mapY;
  hdr.playerByte = slot->maxPlayers;
  hdr.players = ai_NumPlayers;
  if (vfs_fwrite(hdr.player, sizeof(hdr.player), 1, f) <= 0)
    return 0;
  if (vfs_fwrite(hdr.playerWords, sizeof(hdr.playerWords), 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&hdr.playerByte, 1, 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&hdr.players, 1, 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&ai_Clock, sizeof(ai_Clock), 1, f) <= 0)
    return 0;
  /* the port's: the view's character (ls_View), the player's in the local trailer */
  if (ls_View != AI_NO_CHAR) {
    if (vfs_fwrite(ai_Chars[ls_View].firstName, sizeof(ai_Chars[ls_View].firstName), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(ai_Chars[ls_View].familyName, sizeof(ai_Chars[ls_View].familyName), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].faith, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].crestPicture, 4, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].professionTitle, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].officeKind, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].titleLevel, 1, 1, f) <= 0)
      return 0;
    worth = gm_ConvertMoney(gm_GetWorth(ls_View), ai_TownSlot);
    if (vfs_fwrite(&worth, sizeof(worth), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&ai_Chars[ls_View].sex, 1, 1, f) <= 0)
      return 0;
  } else {
    if (vfs_fwrite(noText, sizeof(noText), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&noJob, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&noOffice, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&noByteD, 1, 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&worth, sizeof(worth), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&noByte9, 1, 1, f) <= 0)
      return 0;
  }
  if (vfs_fwrite(&ls_SaveSlot, 1, 1, f) <= 0)
    return 0;
  /* the port's: where this machine's view is, the building and the room, goes into the local trailer */
  ref = -1;
  vfs_fwrite(&ref, sizeof(ref), 1, f);
  vfs_fwrite(&ref, sizeof(ref), 1, f);
  for (i = 0; i < 8; i++)
    vfs_fwrite(&cm_SaveAcks[i][1], sizeof(cm_SaveAcks[i][1]), 1, f);
  /* fixes the original's bug: its dd_SplitRGB (tl:0x507c1e) reads the display's format, the shot is R5G6B5 */
  preview_ToRGB(ai_ScrImage_arr, shot);
  if (vfs_fwrite(shot, 0xe100, 1, f) <= 0)
    return 0;
  if (shot != 0)
    mem_Free(shot);
  vfs_fwrite(&ai_Difficulty, sizeof(ai_Difficulty), 1, f);
  vfs_fwrite(ls_stPathSave.path, 0x60, 1, f);
  return 1;
}
/* 0x519a00, before a save: the objects of the buildings get their building back (the owner word of the
   building's scene object, AIBLD.object), and the references of cm_TxStates_tbl (its value word: 1 a character,
   2 a building, 3 an object, 9 a scene party) are turned into plain ids (the referenced record's id) */

void ls_RefsToIds(void) {
  int saved = d3_CurrentScene;
  int k;
  AIBLD *b;
  G17STAT *p;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  for (k = 0; k < 0x100; k++) {
    b = &ai_Buildings[k];
    if (b->type != 0 && AI_BLD_VIEW(b)->object != 0)
      AI_BLD_VIEW(b)->object->owner = (void *)b->id;
  }
  d3if_SelectScene(saved, 1);
  for (p = cm_TxStates_tbl;
       (intptr_t)&p->value < (intptr_t)&cm_TxStates_tbl[0x8000].value; p++) {
    if (p->ref != 0) {
      if (p->kind == 1)
        p->value = ((AICHAR *)p->ref)->netId;
      if (p->kind == CM_SLOT_OBJECT)
        p->value = ai_ObjectOf(p->world) != 0 ? ai_ObjectOf(p->world)->objId : 0;
      if (p->kind == CM_SLOT_BUILDING)
        p->value = ai_BuildingOf(p->world) != 0 ? ai_BuildingOf(p->world)->id : 0;
      if (p->kind == CM_SLOT_PARTY)
        p->value = cm_PartyOf(p->world) != 0 ? cm_PartyOf(p->world)->id : 0;
    }
  }
}
/* 0x519aa0, after a save: the buildings' objects point back to their buildings (the owner word of the
   building's scene object, AIBLD.object), and the ids in cm_TxStates_tbl (its value word: 1 a character, 2 a
   building, 3 an object, 9 a scene party) are turned into pointers again; the mirror of ls_RefsToIds */

void ls_IdsToRefs(void) {
  int saved = d3_CurrentScene;
  int k;
  AIBLD *b;
  G17STAT *p;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  for (k = 0; k < AI_MAX_BUILDINGS; k++) {
    b = &ai_Buildings[k];
    if (b->type != 0 && AI_BLD_VIEW(b)->object != 0)
      AI_BLD_VIEW(b)->object->owner = b;
  }
  d3if_SelectScene(saved, 1);
  for (p = cm_TxStates_tbl;
       (intptr_t)&p->value < (intptr_t)&cm_TxStates_tbl[0x8000].value; p++) {
    if (p->value != 0) {
      if (p->kind == 1)
        p->ref = gm_FindChar(p->value);
      if (p->kind == CM_SLOT_OBJECT)
        p->world = ai_ObjectRef(gm_FindObjectInst(p->value));
      if (p->kind == CM_SLOT_BUILDING)
        p->world = ai_BuildingRef(gm_FindBuildingById(p->value));
      if (p->kind == CM_SLOT_PARTY)
        p->world = cm_PartyRef(cm_PartyById(p->value));
    }
  }
}
/* 0x519b50, after a load: the buildings' objects point back to their buildings, the scene is restored (0x44aa10) and
   the pointers are set again */

int ls_RelinkScene(VFSFILE *f) {
  int saved = d3_CurrentScene;
  int k;
  AIBLD *b;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  for (k = 0; k < 0x100; k++) {
    b = &ai_Buildings[k];
    if (b->type != 0 && AI_BLD_VIEW(b)->object != 0)
      AI_BLD_VIEW(b)->object->owner = (void *)b->id;
  }
  d3_SaveShared = 1;
  d3_SaveScene(0, f);
  d3_SaveShared = 0;
  for (k = 0; k < 0x100; k++) {
    b = &ai_Buildings[k];
    if (b->type != 0 && AI_BLD_VIEW(b)->object != 0)
      AI_BLD_VIEW(b)->object->owner = b;
  }
  d3if_SelectScene(saved, 1);
  return 1;
}
/* 0x519bf0, the object list ai_Objects (0x5008 records of 0x43 bytes; the used ones have a nonzero first word): the
   count, then each used record in pieces (2, 4, 4, 4, 4, 1, 1 bytes and 0x1f bytes at +0x1c) */

/* the port's: an object's upgrade mark (the screen's, f3init.h init_MarkUpgrade) is saved in flags as the original
   kept it there, so the saves of either read alike */
static int ls_UpgradeMarkable(const AIOBJ *o) {
  return ai_ObjProtos[o->proto].type != AI_GOODS_CART;
}

int ls_WriteObjects(VFSFILE *f) {
  int n = 0;
  int i;
  AIOBJ *o, kind;
  signed char flags;

  for (i = 0; i < 0x5008; i++) {
    if (ai_Objects[i].proto != 0)
      n++;
  }
  LS_W(&n, 4)
  for (i = 0; i < 0x5008; i++) {
    o = &ai_Objects[i];
    if (o->proto != 0) {
      LS_W(&o->proto, 2)
      LS_W(&o->objId, 4)
      LS_W(&o->heldBy, 4)
      LS_W(&o->belongsTo, 4)
      LS_W(&o->count, 4)
      LS_W(&o->fill, 1)
      flags = o->flags;
      if (ls_UpgradeMarkable(o) && init_UpgradeMarked(o->objId))
        flags |= AI_OBJ_UPGRADE_MARK;
      LS_W(&flags, 1)
      kind = *o;
      /* the port's: a cart's job is a pointer into he_Evts, whose slots are each machine's; the reader drops it. Its
         route goes with the routes (rt_SaveRoutes) */
      if (ai_ObjProtos[o->proto].type == 0x1d) {
        kind.cart.job = 0;
        kind.cart.route = WORLD_REF_NONE;
      }
      LS_W(&kind.cart.buildingId, 0x1f) /* 0x1c .. 0x3a, the kind-specific fields */
    }
  }
  return 1;
}
/* 0x519d20, the buildings: the count of the used ones (0x100 AIBLD records of 0xa9 bytes, ai_Buildings), then each
   field by field (+0 .. +0x5c, then by type: 0x1e the 64 plant places of its map (veg_Plants), 0x48 .. 0x4a
   gv_WriteGraveyard, 0x4b .. 0x4d ahm_WriteRecord, the others the 0x30 bytes at +0x65), the work settings at +0x99;
   at the end the building sites (ai_NSites, then ai_Bauplaetze's name, minimum and maximum corner). Returns 1, 0
   when a write fails */

static int ls_IsBank(const AIBLD *b) { return ai_BldProtos[b->type].kind == gt_GELDLEIHE; }

int ls_WriteBuildings(VFSFILE *f) {
  int n = 0, k, i, j, none = 0;
  AIBLD *b;
  char c;

  for (k = 0; k < AI_MAX_BUILDINGS; k++)
    if (ai_Buildings[k].type != 0)
      n++;
  LS_W(&n, 4)
  for (k = 0; k < AI_MAX_BUILDINGS; k++) {
    b = &ai_Buildings[k];
    if (b->type != 0) {
      LS_W(&b->type, 1)
      LS_W(&b->id, 4)
      LS_W(b->name, 0x20)
      LS_W(&b->masterId, 2)
      LS_W(&b->owner, 2)
      LS_W(&b->mainRoom, 2)
      LS_W(&none, 4) /* the save's places of fields nothing read */
      LS_W(&none, 1)
      LS_W(&b->side, 1)
      LS_W(&none, 4)
      LS_W(&b->budget, 4)
      LS_W(&b->wageRate, 4)
      LS_W(&b->treatment, 4)
      LS_W(&b->storePriceRate, 4)
      LS_W(&b->storePriceFactor, 4)
      LS_W(&b->roundIncome, 4)
      LS_W(&none, 4)
      LS_W(&b->roundInterest, 4)
      LS_W(&b->marks, 2)
      LS_W(&b->condition, 1)
      c = b->type;
      if (c == gb_WALDSTUECK) {
        G15PLANT *p = veg_Plants(b);

        for (j = 0; j < VEG_PLACES; j++) {
          LS_W(&p[j].id, 4)
          LS_W(&none, 4) /* the save's place of a plant's building, which nothing read */
          LS_W(&p[j].x, 1)
          LS_W(&p[j].z, 1)
          LS_W(&p[j].tree, 2)
          LS_W(&p[j].fallId, 4)
          LS_W(&p[j].size, 1)
          LS_W(&p[j].growth, 1)
        }
      } else if (c == gb_TOTENFELD || c == gb_GOTTESACKER || c == gb_FRIEDHOF) {
        if (gv_WriteGraveyard(f, b) == 0)
          return 0;
      } else if (c == gb_DOMIZIL || c == gb_BURG || c == gb_SCHLOSS) {
        if (ahm_WriteRecord(f, b) == 0)
          return 0;
      } else if (ls_IsBank(b)) {
        char data[0x30] = {0};

        /* the rest is the place of the offers, which are this machine's player's (f3gmt.c gm_GetCreditOffers), in
           the local trailer */
        memcpy(data, b->kindData, offsetof(AIBLD, exchangeFee) + sizeof(b->exchangeFee) - offsetof(AIBLD, kindData));
        LS_W(data, 0x30)
      } else {
        LS_W(b->kindData, 0x30)
      }
      LS_W(&b->workSet, 0x10)
    }
  }
  LS_W(&ai_NSites, 4)
  /* the original resized the sites' block here to the size it has: a save leaves the World as it is */
  for (i = 0; i < ai_NSites; i++) {
    LS_W(ai_Bauplaetze[i].name, 0x40)
    LS_W(&ai_Bauplaetze[i].x0, 0x10)
    LS_W(&ai_Bauplaetze[i].x1, 0x10)
  }
  return 1;
}
/* 0x51a1a0, writes the 16 player records gm_PlayerRecords (the counterpart of the reader 0x51db00): each record's
   fields, buildPaid .. officeSentences only when ls_Version is 0x10014 or later, and 0 for the three ints no reader
   takes. Returns 1, 0 when a write fails. */

/* the port's: the odds of the dice and poker games (GMPLAYERVIEW.duelBias, tavernChance, pokerChance) are the player's
   own machine's, which only sets them (main.c, the day's start, to these); the shared part has these, the local
   trailer the machine's */
static const float ls_DayOdds[3] = {0.5f, 1.0f, 1.0f};

int ls_WritePlayerRecords(VFSFILE *f) {
  static const char noCam[0x10];
  int k;

  for (k = 0; k < 0x10; k++) {
    LS_W(&gm_PlayerRecords[k].familyId, 2)
    LS_W(gm_PlayerRecords[k].familyName, 0x10)
    LS_W(&gm_PlayerRecords[k].burglaryTakings, 4)
    LS_W(&gm_PlayerRecords[k].spyPaid, 4)
    LS_W(&gm_PlayerRecords[k].lootTakings, 4)
    LS_W(&gm_PlayerRecords[k].ransomTakings, 4)
    LS_W(&gm_PlayerRecords[k].missionMoney[0], 4)
    LS_W(&gm_PlayerRecords[k].missionMoney[1], 4)
    LS_W(&gm_PlayerRecords[k].missionMoney[2], 4)
    LS_W(&gm_PlayerRecords[k].missionMoney[3], 4)
    LS_W(&gm_PlayerRecords[k].upgradeSpent, 4)
    LS_W(&gm_PlayerRecords[k].renovationSpent, 4)
    LS_W(&gm_PlayerRecords[k].loansRepaid, 4)
    LS_W(&gm_PlayerRecords[k].hirePaid, 4)
    LS_W(&gm_PlayerRecords[k].cartSpent, 4)
    if (ls_Version >= 0x10014) {
      LS_W(&gm_PlayerRecords[k].buildPaid, 4)
      LS_W(&ls_DayOdds[0], 4)
      LS_W(&ls_DayOdds[1], 4)
      LS_W(&gm_PlayerRecords[k].missionMoney[4], 4)
      LS_W(&gm_PlayerRecords[k].coursesFinished, 4)
      LS_W(noCam, 4)
      LS_W(&gm_PlayerRecords[k].officeSentences, 4)
    }
    LS_W(&ls_DayOdds[2], 4)
    LS_W(gm_PlayerRecords[k].jobByGroup, 0x11)
    /* the port's: a player's camera is his machine's, in the local trailer */
    LS_W(noCam, 4)
    LS_W(noCam, 0x10)
    LS_W(noCam, 0xc)
    LS_W(noCam, 4)
    LS_W(noCam, 4)
  }
  return 1;
}
/* 0x51a4b0, writes the characters (the counterpart of ls_ReadCharacters 0x51de70): the player character, the count
   of the used AICHAR records of ai_Chars (a record is used when its id is not 0xffff), the two judges and the eight
   characters of ai_KindBChars as netIds (-1 for none), then each used record field by field (the building, job and
   scene pointers as their ids, crestPicture and picture less their bases 0x59a / 0x639). Returns 1, 0 when a write
   fails. */

/* the port's: the bodies saved (ls_WriteSceneRecords), in their order there, and their ids in the save: their places
   in it. The ids, ch_List's slots, are each machine's (ch.c ch_Alloc) */
static CHARACTER *ls_BodyList[CH_MAX];
static int ls_BodyIds[CH_MAX];
static int ls_Bodies;

static void ls_NumberBodies(void) {
  CHARACTER *c;
  int i;

  for (i = 0; i < CH_MAX; i++)
    ls_BodyIds[i] = -1;
  ls_Bodies = 0;
  for (i = 0; i < 768 + 0x5008; i++) {
    if (i < 768)
      c = AI_SCENE(&ai_Chars[i]);
    else
      c = ai_ObjProtos[ai_Objects[i - 768].proto].type == 0x1d ? AI_OBJ_VIEW(&ai_Objects[i - 768])->sceneObj : 0;
    if (c != 0 && ls_BodyIds[c->id] == -1 && ls_Bodies < CH_MAX) {
      ls_BodyIds[c->id] = ls_Bodies;
      ls_BodyList[ls_Bodies++] = c;
    }
  }
}

int ls_WriteCharacters(VFSFILE *f) {
  int none;
  int model;
  int cnt;
  int i, k;
  AICHAR *c;

  none = -1;
  LS_W(&ls_View, 2) /* the port's: the view's (ls_View) */
  cnt = 0;
  for (i = 0; i < 768; i++) {
    if (ai_Chars[i].id != 0xffff)
      cnt++;
  }
  LS_W(&cnt, 4)
  if (ai_JudgeCatholic != 0) {
    LS_W(&ai_JudgeCatholic->netId, 4)
  } else {
    LS_W(&none, 4)
  }
  if (ai_JudgeProtestant != 0) {
    LS_W(&ai_JudgeProtestant->netId, 4)
  } else {
    LS_W(&none, 4)
  }
  for (i = 0; i < 8; i++) {
    int tmp;

    tmp = -1;
    if (ai_KindBChars[i] != 0) {
      LS_W(&ai_KindBChars[i]->netId, 4)
    } else {
      LS_W(&tmp, 4)
    }
  }
  for (i = 0; i < 768; i++) {
    c = &ai_Chars[i];
    if (c->id != 0xffff) {
      LS_W(&c->id, 2)
      LS_W(&c->partyId, 4)
      LS_W(&c->kind, 1)
      LS_W(&c->netId, 4)
      LS_W(&c->lifeState, 1)
      LS_W(&c->sex, 1)
      LS_W(&c->age, 2)
      LS_W(&c->faith, 1)
      LS_W(&c->titleLevel, 1)
      LS_W(&c->birthVitality, 4)
      LS_W(&c->vitalityLoss, 4)
      LS_W(&c->adultVitality, 4)
      LS_W(&c->vitality, 4)
      LS_W(&c->adultAge, 4)
      LS_W(&c->healthOffset, 4)
      LS_W(&c->deathYear, 2)
      LS_W(&c->ailments, 4)
      LS_W(c->firstName, 0x10)
      LS_W(c->familyName, 0x10)
      LS_W(&c->familyId, 2)
      cnt = c->crestPicture - AI_CREST_PICTURE;
      LS_W(&cnt, 4)
      LS_W(&c->familyGeneration, 1)
      LS_W(c->relatives, 0x20)
      LS_W(&c->pregnancy, 4)
      LS_W(c->skills, 5)
      for (k = 0; k < AI_DESIRES; k++) {
        LS_W(&c->desires[k].growth, 4)
        LS_W(&c->desires[k].decay, 4)
        LS_W(&c->desires[k].value, 4)
      }
      LS_W(&c->professionTitle, 1)
      LS_W(&c->staffKind, 1)
      LS_W(&c->officeKind, 1)
      LS_W(&c->prevOffice, 1)
      LS_W(&c->appliedOffice, 1)
      LS_W(&c->secondOffice, 1)
      if (ai_BuildingOf(c->workplace) != 0) {
        LS_W(&ai_BuildingOf(c->workplace)->id, 4)
      } else {
        int tmp = -1;

        LS_W(&tmp, 4)
      }
      if (ai_BuildingOf(c->residence) != 0) {
        LS_W(&ai_BuildingOf(c->residence)->id, 4)
      } else {
        int tmp = -1;

        LS_W(&tmp, 4)
      }
      LS_W(&c->jobDays, 4)
      {
        /* a job freed under him as the cleared slot's id 0 (he.c he_DetachFreedJob) */
        int id = he_EventOf(c->job) != 0 ? he_EventOf(c->job)->id : c->job != WORLD_REF_NONE ? 0 : -1;

        LS_W(&id, 4)
      }
      LS_W(&c->jobKind, 1)
      cnt = c->portrait - 0x639;
      LS_W(&cnt, 4)
      LS_W(&c->apPerRoundShown, 4)
      LS_W(&c->actionPoints, 4)
      LS_W(&c->goodsBought, 4)
      LS_W(&c->earnings, 4)
      LS_W(&c->kontorOwnDirection, 4)
      LS_W(&c->kontorOtherDirection, 4)
      LS_W(&c->inheritance, 4)
      LS_W(&c->donated, 4)
      LS_W(&c->collectionChance, 1)
      LS_W(&c->heldRounds, 1)
      LS_W(&c->workSet.flags, 4)
      LS_W(&c->workSet.budget, 4)
      LS_W(&c->workSet.prod, 4)
      LS_W(&c->workSet.target, 4)
      LS_W(&c->roundDeeds, 4)
      LS_W(&c->standing, 4)
      LS_W(&c->elections, 2)
      LS_W(&c->loyalty, 4)
      LS_W(c->worthHistory, 0x10)
      LS_W(&c->moneyDesireRate, 4)
      LS_W(&c->aiConduct, 4)
      LS_W(&c->goodsMask, 4)
      LS_W(&c->avatarId, 4)
      LS_W(&c->weaponWear, 1)
      if (AI_SCENE(c) != 0)
        model = ls_BodyIds[AI_SCENE(c)->id];
      else
        model = -1;
      LS_W(&model, 4)
      LS_W(c->ownName, 0x18)
      LS_W(&c->feudRival, 4)
      LS_W(&c->feudStartMemory, 1)
      LS_W(&c->feudStep, 1)
      LS_W(&c->feudLength, 1)
      LS_W(&c->warActionMask, 1)
      LS_W(&c->actionMask, 1)
    }
  }
  return 1;
}
/* 0x51ad30, the index of the action queue entry p in ch_Queue, -1 for NULL (the unsigned byte distance divided by
   sizeof(CHACTION): the original's mul by the reciprocal) */

unsigned ls_ActionIndex(CHACTION *p) {
  return p ? ((unsigned)p - (unsigned)ch_Queue) / sizeof(CHACTION) : 0xffffffff;
}
/* 0x51ad60, the action queue entry n of ch_Queue, NULL for -1 */

CHACTION *ls_ActionAt(int n) {
  if (n == -1)
    return 0;
  return &ch_Queue[n];
}
/* 0x51ad80, writes one scene character (ls_WriteSceneRecords, for the characters and the carts): its id, mesh name,
   group, script group, flags, full and body name, the body's position and angles (zeros while its scene is not
   loaded), the body's type byte, the owner's id, the name of the right hand object and of the sit animation
   (empty for none); returns 1, 0 when a write fails */

int ls_WriteSceneCharacter(CHARACTER *c, int owner, VFSFILE *f) {
  float zero[7];
  char blank[0x40];
  CHPUPPET *p = ch_Puppet(c);
  /* the port's: without what this machine's presentation of a building did to the body (ch.c ch_PresQueue); with the
     drawing's bits, which the original kept in the same word */
  unsigned short flags = c->flags | p->flags;
  int id = ls_BodyIds[c->id];
  /* the port's: a body of a building is shown only where its building is (chwalk.c ch_ActFade): written hidden, as
     on the machines that do not show it */
  int away = !ch_InTown(c) && c->group != -1;
  unsigned char type = away ? 1 : CH_OBJ(c)->type;

  if (away)
    flags |= CH_HIDDEN;

  LS_W(&id, 4)
  LS_W(c->model, 0x20)
  LS_W(&c->group, 4)
  LS_W(&c->scriptGroup, 4)
  LS_W(&flags, 2)
  LS_W(c->modelStem, 0x30)
  LS_W(c->animSet, 0x40)
  /* the port's: a body in a building's or a room's scene as in one not loaded: which of them are loaded is each
     machine's (f3init.c init_ObjectUniverse) */
  if (ch_InTown(c) && ch_Scene(c)->dirty == 0) {
    D3VECTOR4 pos;

    /* the port's: the fourth float, D3OBJECT.flickerEnd, is not the character's and not alike on every machine */
    pos.v = *ch_Pos(c);
    pos.w = 0.0f;
    LS_W(&pos, 0x10)
    LS_W(ch_Rot(c), 0xc)
  } else {
    zero[0] = 0.0f;
    zero[1] = 0.0f;
    zero[2] = 0.0f;
    zero[3] = 0.0f;
    zero[4] = 0.0f;
    zero[5] = 0.0f;
    zero[6] = 0.0f;
    LS_W(zero, 0x10)
    LS_W(&zero[3], 0xc)
  }
  LS_W(&type, 1)
  LS_W(&owner, 4)
  /* the port's: without the object the presentation of a building put in the hand (ch.c ch_PresStop) */
  memset(blank, 0, sizeof(blank));
  strncpy(blank, ch_SharedRightHand(c), sizeof(blank) - 1);
  LS_W(blank, 0x40)
  if (p->sitSlot != 0 && p->sitSlot != p->slot && p->sitSlot->data != 0 && !p->presOn) {
    if (vfs_fwrite(p->sitSlot->data->name, 1, 0x40, f) != 0x40)
      return 0;
  } else {
    strcpy(blank, "");
    memset(blank + 1, 0, 0x3f);
    if (vfs_fwrite(blank, 1, 0x40, f) != 0x40)
      return 0;
  }
  return 1;
}

/* the byte of a walk's step sound frame, which a machine keeps beside the action (ch.c ch_StepFrames): written 0 */
static unsigned char ls_StepFrame;

/* the port's: the fields of an action's type that the save holds, each by itself (X: LS_W or LS_R); the frame
   callback is not written: the reader drops it, as the original did its pointer */
#define LS_ACTION_FIELDS(X, a)                                                                                         \
  switch ((a)->type) {                                                                                                 \
  case 0x00:                                                                                                           \
    X(&(a)->animOnce.type, 4)                                                                                          \
    break;                                                                                                             \
  case 0x07:                                                                                                           \
    X(&(a)->turn.degrees, 4)                                                                                           \
    X(&(a)->turn.absolute, 4)                                                                                          \
    X(&(a)->turn.rot, 0xc)                                                                                             \
    X(&(a)->turn.started, 1)                                                                                           \
    break;                                                                                                             \
  case 0x17:                                                                                                           \
  case 0x2e:                                                                                                           \
    X(&(a)->play.times, 4)                                                                                             \
    X(&(a)->play.speed, 4)                                                                                             \
    break;                                                                                                             \
  case 0x2d:                                                                                                           \
  case 0x3a:                                                                                                           \
    X(&(a)->walk.x, 4)                                                                                                 \
    X(&(a)->walk.z, 4)                                                                                                 \
    X(&(a)->walk.scene, 4)                                                                                             \
    X(&(a)->walk.pathLen, 4)                                                                                           \
    X(&(a)->walk.cur, 4)                                                                                               \
    X(&ls_StepFrame, 1)                                                                                                \
    X(&(a)->walk.retries, 1)                                                                                           \
    X(&(a)->walk.started, 4)                                                                                           \
    X(&(a)->walk.angle, 4)                                                                                             \
    X(&(a)->walk.dist, 4)                                                                                              \
    X(&(a)->walk.target, 4)                                                                                            \
    X((a)->walk.tname, 0x10)                                                                                           \
    X(&(a)->walk.rot, 0xc)                                                                                             \
    X(&(a)->walk.end, 0xc)                                                                                             \
    X(&(a)->walk.tpos, 0xc)                                                                                            \
    X(&(a)->walk.dest, 0xc)                                                                                            \
    X(&(a)->walk.retryAt, 4)                                                                                           \
    X(&(a)->walk.flags, 4)                                                                                             \
    break;                                                                                                             \
  case 0x2f:                                                                                                           \
    X(&(a)->sit.atOnce, 4)                                                                                             \
    break;                                                                                                             \
  case 0x31:                                                                                                           \
  case 0x32:                                                                                                           \
    X(&(a)->handObject.frame, 4)                                                                                       \
    X(&(a)->handObject.hand, 4)                                                                                        \
    X((a)->handObject.object, 0x40)                                                                                    \
    break;                                                                                                             \
  case 0x33:                                                                                                           \
    X(&(a)->move.scene, 4)                                                                                             \
    X(&(a)->move.group, 4)                                                                                             \
    X(&(a)->move.scriptGroup, 4)                                                                                       \
    X(&(a)->move.hasPos, 1)                                                                                            \
    X(&(a)->move.pos, 0xc)                                                                                             \
    X((a)->move.spot, 0x80)                                                                                            \
    break;                                                                                                             \
  case 0x34:                                                                                                           \
    X((a)->gate.name, 0x40)                                                                                            \
    X(&(a)->gate.scene, 4)                                                                                             \
    X(&(a)->gate.group, 4)                                                                                             \
    X(&(a)->gate.scriptGroup, 4)                                                                                       \
    X((a)->gate.spot, 0x80)                                                                                            \
    break;                                                                                                             \
  case 0x37:                                                                                                           \
    X(&(a)->visibility.shown, 4)                                                                                       \
    break;                                                                                                             \
  case 0x38:                                                                                                           \
    X(&(a)->fade.fadeIn, 4)                                                                                            \
    X(&(a)->fade.start, 4)                                                                                             \
    break;                                                                                                             \
  case 0x39:                                                                                                           \
    X(&(a)->walkToDummy.scene, 4)                                                                                      \
    break;                                                                                                             \
  case 0x3b:                                                                                                           \
    X(&(a)->wait.length, 4)                                                                                            \
    X(&(a)->wait.start, 4)                                                                                             \
    break;                                                                                                             \
  }

/* the port's: clears what a saved action holds that the reader or the action's next update sets again: a walk's path
   and target (its allocations), and the game tick stamps of a walk's retry (both walk kinds), a fade's start and a
   wait's start, which the original took of each machine's clock and a load starts afresh */
static void ls_ClearLocalAction(CHACTION *rec) {
  switch (rec->type) {
  case 0x2d:
  case 0x3a:
    rec->walk.target = WORLD_REF_FREED; /* the original's -1 */
    rec->walk.retryAt = -1;
    break;
  case 0x38:
    rec->fade.start = 0.0f;
    break;
  case 0x3b:
    rec->wait.start = 0;
    break;
  /* the reader takes the scene again from the move's building and room */
  case '3':
    rec->move.scene = 0;
    break;
  case 0x39:
    rec->walkToDummy.scene = 0;
    break;
  case 0x34:
    rec->gate.scene = 0;
    break;
  }
}
/* 0x51aff0, writes the scene records: the count and the scene characters of ai_Chars (ls_WriteSceneCharacter, owner
   its netId), the count and the scene characters of the carts in ai_Objects (goods type 0x1d, owner the object id),
   then the action queue ch_Queue: the used actions' character, prev and next pointers turned into indices (the free
   ones cleared), per action whose character index is valid its type (0 when the character's body has no owner) and
   the saved fields, and at the end the indices turned back into pointers. Returns 1, 0 when a write fails */
int ls_WriteSceneRecords(VFSFILE *f) {
  /* clang-format off */
    static CHACTION *ls_Actions[CH_QUEUE];
    static int ls_ActionOrder[CH_QUEUE];
    int cnt = 0, i;
    int n;
    CHACTION *a;
    CHARACTER *c;
    CHACTION rec;
    int bodyIdx, prevIdx, nextIdx;
    char flag;

    for (i = 0; i < 768; i++) {
        if (AI_SCENE(&ai_Chars[i]) != 0)
            cnt++;
    }
    LS_W(&cnt, 4)
    for (i = 0; i < 768; i++) {
        if (AI_SCENE(&ai_Chars[i]) != 0 && ls_WriteSceneCharacter(AI_SCENE(&ai_Chars[i]), ai_Chars[i].netId, f) == 0)
            return 0;
    }
    cnt = 0;
    {
        AIOBJ *o = ai_Objects;

        for (i = 0x5008; i != 0; i--) {
            if (ai_ObjProtos[o->proto].type == 0x1d)
                cnt++;
            o++;
        }
    }
    LS_W(&cnt, 4)
    for (i = 0; i < 0x5008; i++) {
        if (ai_ObjProtos[ai_Objects[i].proto].type == 0x1d) {
            c = AI_OBJ_VIEW(&ai_Objects[i])->sceneObj;
            if (ls_WriteSceneCharacter(c, ai_Objects[i].objId, f) == 0)
                return 0;
        }
    }
    /* the port's: the actions in the order of their bodies here and of each body's queue, their links and bodies as
       indices of that order, and the free records after them: the slots are each machine's (ch.c ch_Alloc) */
    n = 0;
    for (i = 0; i < CH_QUEUE; i++)
        ls_ActionOrder[i] = -1;
    for (i = 0; i < ls_Bodies; i++)
        for (a = CH_ACTIONS(ls_BodyList[i]); a != 0 && n < CH_QUEUE; a = ch_ActNext(a))
            if (a >= ch_Queue && a < &ch_Queue[CH_QUEUE] && ls_ActionOrder[a - ch_Queue] == -1) {
                ls_Actions[n] = a;
                ls_ActionOrder[a - ch_Queue] = n++;
            }
    for (i = 0; i < CH_QUEUE; i++) {
        flag = 0;
        memset(&rec, 0, sizeof(rec));
        bodyIdx = prevIdx = nextIdx = 0;
        if (i < n && CH_OBJ(ch_ActBody(ls_Actions[i]))->owner != 0) {
            a = ls_Actions[i];
            flag = a->type;
            rec = *a;
            bodyIdx = ls_BodyIds[ch_ActBody(a)->id];
            prevIdx = ch_ActPrev(a) != 0 ? ls_ActionOrder[ch_ActPrev(a) - ch_Queue] : -1;
            nextIdx = ch_ActNext(a) != 0 ? ls_ActionOrder[ch_ActNext(a) - ch_Queue] : -1;
            ls_ClearLocalAction(&rec);
        }
        LS_W(&flag, 1)
        LS_W(&rec.count, 4)
        LS_W(&bodyIdx, 4)
        /* a free record, and one of type 0 (which the reader takes for free, as the original did), holds no more */
        if (flag != 0) {
          LS_W(rec.animName, sizeof(rec.animName))
          ls_StepFrame = 0;
          LS_ACTION_FIELDS(LS_W, &rec)
        }
        LS_W(&rec.stop, 1)
        LS_W(&prevIdx, 4)
        LS_W(&nextIdx, 4)
    }
    return 1;
  /* clang-format on */
}
/* the bytes of a town's record in the save that nothing reads, zeros: the history's years; 8 kept bytes, "Land",
   "Sprache"; the ten splendour pairs and 2 kept bytes; the freezing chance, the privileges, 12 kept bytes, the
   Umland entries, 8 kept bytes and the laws */
#define LS_TOWN_GAP_HISTORY 8
#define LS_TOWN_GAP_LAND 10
#define LS_TOWN_GAP_SPLENDOUR 82
#define LS_TOWN_GAP_REST 387
static const char ls_TownGap[LS_TOWN_GAP_REST];

/* 0x51b340, writes the five town markets of gm_Markets and the four town slots of ai_Towns: first the
   record count 0x55, then per market its four header words and its 0x55 goods records of 0x80 bytes (each the fields
   +0 (2 bytes), +4, +8, +0xc, +0x20, +0x24, +0x30, +0x34, +0x38, +0x3c (2 bytes), +0x2c), then per town slot of
   0x2f4 bytes its fields in the order of the reader 0x51f080: the name (0x20), the map position +0x40 (8), +0x48,
   +0x4c, +0x50, the currency +0x54 (2), +0x58 (8), +0x60, +0x61, the ten pairs +0x64 and the ten pairs +0xb4 (8
   bytes each), +0x104, +0x105, the four words +0x108 and +0x118, +0x128, the eleven privilege bytes +0x12c, +0x137,
   the seven bytes +0x138, +0x13f .. +0x142, the eight 0x12-byte entries +0x144, +0x1d4, +0x1d8, the 0xd0 bytes
   +0x1dc and the map offset +0x2ec (8). Returns 1, 0 when a write fails. The port's: zeros where a market's
   splendour and its factor, a goods record's +0xc and a town's fields that nothing read were (LS_TOWN_GAP_*); the
   ten pairs +0x64 are the town's yearly inhabitants (gm_TownInhabitants) */

int ls_WritePlayerSlots(VFSFILE *f) {
  int zero = 0;
  int n;
  int j;
  GMTOWN *t;
  GMMARKET *b;

  n = 0x55;
  if (vfs_fwrite(&n, sizeof(n), 1, f) <= 0)
    return 0;
  for (n = 0; n < 5; n++) {
    b = &gm_Markets[n];
    LS_W(&b->inhabitants, 4)
    LS_W(&b->inhabitantsFactor, 4)
    LS_W(&zero, 4)
    LS_W(&zero, 4)
    for (j = 0; j < 0x55; j++) {
      GMSTOCK *s = &b->goods[j];

      LS_W(&s->item, 2)
      LS_W(&s->traded, 4)
      LS_W(&s->rate, 4)
      LS_W(&zero, 4)
      LS_W(&s->demand, 4)
      LS_W(&s->currentDemand, 4)
      LS_W(&s->baseStock, 4)
      LS_W(&s->stock, 4)
      LS_W(&s->price, 4)
      LS_W(&s->marketKind, 2)
      LS_W(&s->demandCarry, 4)
    }
  }
  for (n = 0; n < 4; n++) {
    t = &ai_Towns[n];
    LS_W(t->name, sizeof(t->name))
    LS_W(&t->mapX, 4)
    LS_W(&t->mapY, 4)
    LS_W(&t->maxPlayers, 1)
    LS_W(ls_TownGap, LS_TOWN_GAP_HISTORY)
    LS_W(&t->moneyGood, 2)
    LS_W(ls_TownGap, LS_TOWN_GAP_LAND)
    LS_W(gm_TownInhabitants[n], sizeof(gm_TownInhabitants[n]))
    LS_W(ls_TownGap, LS_TOWN_GAP_SPLENDOUR)
    for (j = 0; j < 4; j++)
      LS_W(&t->rainChance[j], 4)
    for (j = 0; j < 4; j++)
      LS_W(&t->snowChance[j], 4)
    LS_W(ls_TownGap, LS_TOWN_GAP_REST)
    LS_W(&t->mapOffsetX, 4)
    LS_W(&t->mapOffsetY, 4)
  }
  return 1;
}
/* 0x51b890, writes the two relation maps ai_Opinions / ai_OpinionMemory (0x300 x 0x300 bytes, row by row) */

int ls_WriteRelations(VFSFILE *f) {
  int i, j;

  for (i = 0; i < 0x300; i++)
    for (j = 0; j < 0x300; j++)
      LS_W(&ai_Opinions[i][j], 1)
  for (i = 0; i < 0x300; i++)
    for (j = 0; j < 0x300; j++)
      LS_W(&ai_OpinionMemory[i][j], 1)
  return 1;
}
/* 0x51b910, writes the statistics: ord_StatisticsInfo field by field, ord_RatingRate, the clock ord_StatisticsClockRec,
   ai_RatingBase, ai_Rating, the message record ord_MessageRecord, the 16 rounds of ord_StatisticsHistory_arr, the five
   0x44-byte rows of gm_IncomeHistory and the 8 x 8 cells of the grid ai_Grid (nearGuilt, guilt, objects and the 4
   bytes of the original's equipment average, 0). Returns 1, 0 when a write fails */

int ls_WriteStatistics(VFSFILE *f) {
  static const int noEquipment = 0;
  int i, j;

  LS_W(&ord_StatisticsInfo.col[0], 4)
  LS_W(&ord_StatisticsInfo.col[1], 4)
  LS_W(&ord_StatisticsInfo.col[2], 4)
  LS_W(&ord_StatisticsInfo.col[3], 4)
  LS_W(&ord_StatisticsInfo.chars, 4)
  LS_W(&ord_StatisticsInfo.rating, 4)
  LS_W(&ord_StatisticsInfo.base, 4)
  LS_W(&ord_StatisticsInfo.sumC, 4)
  LS_W(&ord_StatisticsInfo.sumA, 4)
  LS_W(&ord_StatisticsInfo.score, 4)
  LS_W(&ord_RatingRate, 4)
  LS_W(&ord_StatisticsClockRec.year, 4)
  LS_W(&ord_StatisticsClockRec.hour, 2)
  LS_W(&ord_StatisticsClockRec.min, 4)
  LS_W(&ord_StatisticsClockRec.sec, 4)
  LS_W(&ai_RatingBase, 4)
  LS_W(&ai_Rating, 4)
  LS_W(&ord_MessageRecord.enabled, 4)
  LS_W(&ord_MessageRecord.count, 4)
  LS_W(&ord_MessageRecord.time, 4)
  LS_W(&ord_MessageRecord.base, 4)
  LS_W(&ord_MessageRecord.scale, 4)
  LS_W(&ord_MessageRecord.value, 4)
  LS_W(&ord_MessageRecord.limit, 4)
  LS_W(&ord_MessageRecord.phase, 4)
  LS_W(&ord_MessageRecord.stage, 4)
  for (i = 0; i < 16; i++) {
    LS_W(&ord_StatisticsHistory_arr[i].noFirst, 4)
    LS_W(&ord_StatisticsHistory_arr[i].combined, 4)
    LS_W(&ord_StatisticsHistory_arr[i].noSecond, 4)
    LS_W(&ord_StatisticsHistory_arr[i].score, 4)
    LS_W(&ord_StatisticsHistory_arr[i].base, 4)
  }
  LS_W(gm_IncomeHistory[0], 0x44)
  LS_W(gm_IncomeHistory[1], 0x44)
  LS_W(gm_IncomeHistory[2], 0x44)
  LS_W(gm_IncomeHistory[3], 0x44)
  LS_W(gm_IncomeHistory[4], 0x44)
  for (i = 0; i < 8; i++) {
    for (j = 0; j < 8; j++) {
      LS_W(&ai_Grid[i][j].nearGuilt, 2)
      LS_W(&ai_Grid[i][j].guilt, 2)
      LS_W(&ai_Grid[i][j].objects, 1)
      LS_W(&noEquipment, 4)
    }
  }
  return 1;
}
/* 0x51bdb0, the save game step that writes the avatar table (gv_WriteAvatars) */

int ls_WriteAvatars(void *f) { return gv_WriteAvatars(f); }
/* 0x51bdc0, the save game step that writes the event tables: the number of used he_Evts records (kind != 0) and the
   size 0xa0 of their tail, then each used record in pieces (kind, id, chr, netId, from, the 12 words, the three
   clocks, stage, opts, the eight ids one by one, the text: its size and bytes, or a 0 when it has none, and the 0xa0
   bytes from +0xac); then the used carried-goods records (gm_CarryRecords, ref != 0: the id of the event ref points to,
   ttl, hasValue, owner, value, spec, data) and the used AP events (he_ApEvents with apIncome, cost or a name). The
   reader is 0x51fb90. Returns 1, 0 when a write fails */
static int ls_WriteEvent(VFSFILE *f, HEEVENT *job) {
  int k;
  int zero;

  LS_W(&job->kind, 1)
  LS_W(&job->id, 4)
  LS_W(&job->charId, 2)
  LS_W(&job->charNetId, 4)
  LS_W(&job->fromId, 4)
  LS_W(job->words, 0x30)
  LS_W(&job->start, 0xe)
  LS_W(&job->end, 0xe)
  LS_W(&job->workClock, 0xe)
  LS_W(&job->stage, 4)
  LS_W(&job->opts, 1)
  for (k = 0; k < 8; k++) {
    LS_W(&job->ids[k], 4)
  }
  if (he_Text(job)->text != 0 && he_Text(job)->size != 0) {
    LS_W(&he_Text(job)->size, 4)
    LS_W(he_Text(job)->text, he_Text(job)->size)
  } else {
    zero = 0;
    LS_W(&zero, 4)
  }
  LS_W(job->tail, 0xa0)
  return 1;
}
/* the port's: a message box (he.c he_Notice) is made only where its player plays, so it is this machine's: in the
   local trailer */
static int ls_IsLocalEvent(const HEEVENT *job) { return job->kind == HE_MESSAGEBOX; }

static int ls_EventIdCmp(const void *a, const void *b) {
  unsigned int i = (*(HEEVENT *const *)a)->id, j = (*(HEEVENT *const *)b)->id;

  return i < j ? -1 : i > j;
}
/* the used records of he_Evts that are shared (local 0) or this machine's (local 1), by their ids: their count */
static int ls_EventsById(HEEVENT **out, int local) {
  int i, n = 0;

  for (i = 0; i < HE_ALL_EVENTS; i++)
    if (he_EventAt((unsigned)i)->kind != 0 && ls_IsLocalEvent(he_EventAt((unsigned)i)) == local)
      out[n++] = he_EventAt((unsigned)i);
  qsort(out, n, sizeof(out[0]), ls_EventIdCmp);
  return n;
}

int ls_WriteEventTables(VFSFILE *f) {
  static HEEVENT *jobs[HE_ALL_EVENTS];
  int i;
  int n;

  /* the port's: the shared records in the order of their ids, not of their slots */
  n = ls_EventsById(jobs, 0);
  LS_W(&n, 4)
  i = 0xa0; /* the size of each record's tail from +0xac */
  LS_W(&i, 4)
  for (i = 0; i < n; i++)
    if (ls_WriteEvent(f, jobs[i]) == 0)
      return 0;

  n = 0;
  for (i = 0; i < 0x100; i++) {
    if (gm_CarryRecords[i].ref != 0)
      n++;
  }
  LS_W(&n, 4)
  for (i = 0; i < 0x100; i++) {
    if (gm_CarryRecords[i].ref == 0)
      continue;
    LS_W(&gm_CarryRecords[i].ref->id, 4)
    LS_W(&gm_CarryRecords[i].ttl, 1)
    LS_W(&gm_CarryRecords[i].hasValue, 4)
    LS_W(&gm_CarryRecords[i].owner, 4)
    LS_W(&gm_CarryRecords[i].value, 4)
    LS_W(&gm_CarryRecords[i].spec, 0xe)
    LS_W(gm_CarryRecords[i].data, 0x80)
  }

  n = 0;
  for (i = 0; i < 0x100; i++) {
    if (he_ApEvents[i].apIncome != 0 || he_ApEvents[i].cost != 0 ||
        he_ApEvents[i].name[0] != 0)
      n++;
  }
  LS_W(&n, 4)
  for (i = 0; i < 0x100; i++) {
    if (he_ApEvents[i].apIncome == 0 && he_ApEvents[i].cost == 0 &&
        he_ApEvents[i].name[0] == 0)
      continue;
    LS_W(&he_ApEvents[i].roundsLeft, 1)
    LS_W(&he_ApEvents[i].chr, 4)
    LS_W(&he_ApEvents[i].apIncome, 4)
    LS_W(&he_ApEvents[i].cost, 4)
    LS_W(he_ApEvents[i].name, 0x40)
  }
  return 1;
}
/* 0x51c2f0, writes the used scene party records (cm_Parties_arr) to the save file f: their count, then per record the
   id, kind, targetId, flags, used, the 16 member netIds, the offer kind, the 0x98-byte kind payload (+0x7c), the clock
   time and the host */

int ls_WriteParties(VFSFILE *f) {
  CMPARTY *p;
  int n;
  int i;

  n = 0;
  for (i = 0; i < 96; i++) {
    if (cm_Parties_arr[i].id != -1)
      n++;
  }
  LS_W(&n, 4)
  for (i = 0; i < 96; i++) {
    p = &cm_Parties_arr[i];
    if (p->id != -1) {
      LS_W(&p->id, 4)
      LS_W(&p->kind, 1)
      LS_W(&p->targetId, 4)
      LS_W(&p->flags, 1)
      LS_W(&p->used, 1)
      if (vfs_fwrite(p->members, sizeof(int), 0x10, f) <= 0)
        return 0;
      LS_W(&p->offerKind, 1)
      LS_W(&p->eventId, 0x98)
      LS_W(&p->time, 0xe)
      LS_W(&p->host, 4)
    }
  }
  return 1;
}
/* 0x51c450, saves the history (hst.c) part of a save game: the texts-on byte hst_TextsOn, the offset of the
   current text (hst_TextCurrent - hst_TextFirst), the place of a key list's entry and its key (0 and 0x10 zero
   bytes: no key list is ever filled, hst.c ai_CommandComments) and the four 0x44-byte lists hst_Lists (used flag
   and eight id/value pairs each). Returns 1, or 0 when a write fails. */

int ls_WriteHistory(VFSFILE *f) {
  static const char noKey[0x10];
  int n, i, j;

  LS_W(&hst_TextsOn, 1)
  n = hst_TextCurrent - hst_TextFirst;
  LS_W(&n, 4)
  n = 0;
  LS_W(&n, 4)
  LS_W(noKey, sizeof(noKey))
  for (i = 0; i < 4; i++) {
    LS_W(&hst_Lists[i].inUse, 4)
    for (j = 0; j < 8; j++) {
      LS_W(&hst_Lists[i].slots[j].id, 4)
      LS_W(&hst_Lists[i].slots[j].token, 4)
    }
  }
  return 1;
}
#define LS_MSG_INDEX(p, table)                                                 \
  ((p) != 0 ? ((char *)(p) - (char *)(table)) / sizeof(G17MSG) : -1)
/* 0x51c560, writes cm's message queues: the 0x2000 records of cm_RxPoolArr and then the 0x8000 of cm_SendRing (each
   a copy of the 0x99-byte G17MSG with its prev / next pointers turned into record indices of its own table, -1 for
   none), after the first the heads cm_FifoRecv and cm_FreeRecv, after the second cm_SendFifo_ptr (as indices too),
   then cm_TailSeqNo, the 0x8000 send states cm_TxStates_tbl (10 bytes each), the group bounds cm_FirstSeqGroup /
   cm_GroupEndSeqNo and the three ids cm_LastCharId / cm_LastBuildingId / cm_LastObjectId. Returns 1, 0 when a write
   fails. The reader is 0x520310. */

/* the port's: a network game's queues as a new connection has them (cm.c ai_ResetMessages): a machine's sends and
   receives are its own, and a loaded network game starts a new session */
static int ls_WriteResetQueues(VFSFILE *f) {
  G17MSG m;
  G17STAT st;
  int i, none = -1, zero = 0;

  memset(&m, 0, sizeof(m));
  for (i = 0; i < CM_RX_RECORDS; i++) {
    m.type = CMMSG_NONE;
    m.prevIdx = i - 1;
    m.nextIdx = i < CM_RX_RECORDS - 1 ? i + 1 : -1;
    LS_W(&m, sizeof(G17MSG))
  }
  LS_W(&none, 4)
  LS_W(&zero, 4)
  memset(&m, 0, sizeof(m));
  m.prevIdx = -1;
  m.nextIdx = -1;
  for (i = 0; i < CM_SEND_SLOTS; i++)
    LS_W(&m, sizeof(G17MSG))
  LS_W(&none, 4)
  LS_W(&zero, 4)
  memset(&st, 0, sizeof(st));
  st.idx = -1;
  st.state = CM_SLOT_DONE;
  for (i = 0; i < CM_SEND_SLOTS; i++)
    LS_W(&st, sizeof(G17STAT))
  LS_W(&zero, 4)
  LS_W(&zero, 4)
  LS_W(&cm_LastCharId, 4)
  LS_W(&cm_LastBuildingId, 4)
  LS_W(&cm_LastObjectId, 4)
  return 1;
}

int ls_WriteMessageQueues(VFSFILE *f) {
  int idx;
  G17MSG m;
  int i;

  if (ai_GameFlags & GAME_NETWORK)
    return ls_WriteResetQueues(f);
  for (i = 0; i < 0x2000; i++) {
    m = cm_RxPoolArr[i];
    idx = LS_MSG_INDEX(cm_RxPoolArr[i].prev, cm_RxPoolArr);
    m.prevIdx = idx;
    idx = LS_MSG_INDEX(cm_RxPoolArr[i].next, cm_RxPoolArr);
    m.nextIdx = idx;
    LS_W(&m, sizeof(G17MSG))
  }
  idx = LS_MSG_INDEX(cm_FifoRecv, cm_RxPoolArr);
  LS_W(&idx, 4)
  idx = LS_MSG_INDEX(cm_FreeRecv, cm_RxPoolArr);
  LS_W(&idx, 4)
  for (i = 0; i < 0x8000; i++) {
    m = cm_SendRing[i];
    idx = LS_MSG_INDEX(cm_SendRing[i].prev, cm_SendRing);
    m.prevIdx = idx;
    idx = LS_MSG_INDEX(cm_SendRing[i].next, cm_SendRing);
    m.nextIdx = idx;
    LS_W(&m, sizeof(G17MSG))
  }
  idx = LS_MSG_INDEX(cm_SendFifo_ptr, cm_SendRing);
  LS_W(&idx, 4)
  LS_W(&cm_TailSeqNo, 4)
  for (i = 0; i < 0x8000; i++)
    LS_W(&cm_TxStates_tbl[i], sizeof(G17STAT))
  LS_W(&cm_FirstSeqGroup, 4)
  LS_W(&cm_GroupEndSeqNo, 4)
  LS_W(&cm_LastCharId, 4)
  LS_W(&cm_LastBuildingId, 4)
  LS_W(&cm_LastObjectId, 4)
  return 1;
}
/* 0x51c870, writes the environment: sv_WinterWx_idx, then the weather of each hour (sv_Weather clouds, storm,
   windX, windY), then the wind option (ai_SaveWind) and the effects (gv_WriteEffects); 0 on a failed write */

int ls_WriteEnvironment(VFSFILE *f) {
  int i;

  LS_W(&sv_WinterWx_idx, 4)
  for (i = 0; i < 24; i++) {
    LS_W(&sv_Weather.clouds[i], 4)
    LS_W(&sv_Weather.storm[i], 4)
    LS_W(&sv_Weather.windX[i], 4)
    LS_W(&sv_Weather.windY[i], 4)
  }
  if (ai_SaveWind(f) == 0)
    return 0;
  if (gv_WriteEffects(f) == 0)
    return 0;
  return 1;
}
/* 0x51c920, reads count items of size bytes into buf (vfs_fread, 0x430bd0, the counterpart of vfs_fwrite):
   true when the read returned a positive count */

int ls_Read(void *buf, int size, int count, VFSFILE *f) {
  unsigned got = vfs_fread(buf, size, count, f);

  return got > 0;
}

unsigned short ai_ScrImage_arr[19200]; /* 0x766320, the */
/* 0x76f920, the 0x100-byte header of the loaded save game (id, flag byte, name, ..; ls_ReadSaveHeader fills it up to
   +0xfc) */
LSHDR ls_LoadedHeader;
int cm_SaveAcks[8][2];   /* 0x76fa20 */
#define LS_RD(p, sz) ls_Read((p), (sz), 1, h)
#define LS_CLOSEFAIL                                                           \
  {                                                                            \
    vfs_fclose(h);                                                             \
    return 0;                                                                  \
  } /* a reader failed: the file closed */
#define LS_LOADFAIL                                                            \
  {                                                                            \
    netsum_Trace("load: fails at line %d", __LINE__); /* the port's trace */  \
    vfs_fclose(h);                                                             \
    mem_Free(cm_LoadBuf);                                                      \
    cm_LoadBuf = 0;                                                            \
    return 0;                                                                  \
  } /* a late reader failed: the file closed, the load buffer freed */
/* the port's block at the end of a full save (docs/saves.md): a tag and the game's
   tick (tb_GameTicks), which the stamps in the saved records count (the reaper's flight, he_person.c; the fire's
   voice, he_c.c). The original and the port's earlier versions stop reading before it, and their saves end without
   it */
static const char ls_TicksTag[8] = {'R', 'G', 'X', 'T', 'I', 'C', 'K', '1'};

static int ls_WriteGameTicks(VFSFILE *f) {
  LS_W(ls_TicksTag, sizeof(ls_TicksTag))
  LS_W(&tb_GameTicks, sizeof(tb_GameTicks))
  return 1;
}
/* the game's tick from the save's end. A save without it (the original's, a city file, the port's before step 8)
   holds the saving process's clocks in those stamps: they restart at the loaded game's tick 0 (the reaper's next
   step covers the time since the load, the fire's voice waits its pause) */
static void ls_ReadGameTicks(VFSFILE *h) {
  char tag[sizeof(ls_TicksTag)];
  unsigned ticks;
  HEEVENT *j;
  int i;

  if (LS_RD(tag, sizeof(tag)) && memcmp(tag, ls_TicksTag, sizeof(tag)) == 0 && LS_RD(&ticks, sizeof(ticks))) {
    tb_GameTicks = ticks;
    return;
  }
  tb_GameTicks = 0;
  for (i = 0; i < HE_ALL_EVENTS; i++) {
    j = he_EventAt((unsigned)i);
    if (j->kind == HE_SENSENMANN)
      j->reaper.clock = 0;
    else if (j->kind == HE_EVT_BRAND)
      j->burning.voiceAt = 0;
  }
}
/* the port's block after the tick (docs/saves.md, saves): the generators and single player's place in the
   minute, so that a loaded game draws on as the saved one did, from the tick it was saved at. Its length comes first:
   a later version appends, an older reader skips what it does not know. Not in it: the presentation's generator
   (rng_PresRand, this machine's view), the shared scripts' generators (evt.c: the scripts are not saved, they start
   again after a load), the fight's (a fight runs inside its scene and is never saved) */
static const char ls_StateTag[8] = {'R', 'G', 'X', 'S', 'T', 'A', 'T', '1'};

/* an AI stream as the save holds it (simrng.h simrng_AiGet) */
typedef struct LSAISTREAM {
  unsigned long long state, inc;
  unsigned int draws, seeded;
} LSAISTREAM;
/* the AI's parts a save of the block's second version holds: AI_PART_ROUND .. AI_PART_MASTERS */
#define LS_STATE_V2_PARTS 3

typedef struct LSSTATE {
  unsigned long long simState, simInc; /* the simulation's generator (simrng.h) */
  unsigned int simDraws;
  /* rand(): the machine's own generator (netrec.h); 0 in a save with the trailer RGXLOCL2, which holds it */
  unsigned int rand;
  unsigned int mission; /* ai_nSeedMission, the missions' generator (mission.c) */
  ANMSTATE anm;
  unsigned int minuteUnits; /* single player's place in the minute (netrec_MinuteUnits), 0 in a network game */
  /* appended (aishared.h): the AI's streams of its first parts and each player index's human */
  LSAISTREAM ai[LS_STATE_V2_PARTS];
  int homeChars[AI_HOME_SLOTS];
  /* appended: the streams of the parts after them */
  LSAISTREAM aiMore[AI_PARTS - LS_STATE_V2_PARTS];
  /* appended: whether the day's town routines are still to be made (he.h he_TownDayBegins) */
  int townDayDue;
  /* appended: the sex of the applicants' event's next new applicant (amt.c amt_CreateApplicant), shared state */
  int applicantFlip;
  /* appended: the scene parties' shared runs (cmscene.c cm_SavePartyRuns) */
  int partyRuns[CM_PARTY_RECORDS][CM_PARTY_RUN_WORDS];
  /* appended: their tick deadlines and the answer slots they wait for */
  unsigned partyRunTicks[CM_PARTY_RECORDS][CM_RUN_TICK_WORDS];
  /* appended: their phases, generators and kinds' states */
  int partyRunPhases[CM_PARTY_RECORDS][CM_RUN_PHASE_WORDS];
  /* appended: the cannon balls' flight that the effects' record leaves out (gv.h gv_GetFlights) */
  int cannonFlags[8];
  float cannonPos[8][3][4];
  /* appended: the alchemist candidates' walk's order and generator (ahm.c), which its record in the original's
     format leaves out */
  unsigned char walkOrder[sizeof(ahm_CandidateWalk.order)];
  unsigned long long walkState, walkInc;
  unsigned int walkDraws;
} LSSTATE;
/* what a save of the block's first, second, third, fifth, sixth, seventh, eighth and ninth version holds */
#define LS_STATE_V1 offsetof(LSSTATE, ai)
#define LS_STATE_V2 offsetof(LSSTATE, aiMore)
#define LS_STATE_V3 offsetof(LSSTATE, townDayDue)
#define LS_STATE_V5 offsetof(LSSTATE, partyRuns)
#define LS_STATE_V6 offsetof(LSSTATE, partyRunTicks)
#define LS_STATE_V7 offsetof(LSSTATE, partyRunPhases)
#define LS_STATE_V8 offsetof(LSSTATE, cannonFlags)
#define LS_STATE_V9 offsetof(LSSTATE, walkOrder)

static int ls_WriteGameState(VFSFILE *f) {
  LSSTATE s;
  unsigned int n = sizeof(s);
  int k;

  memset(&s, 0, sizeof(s));
  simrng_Get(&s.simState, &s.simInc, &s.simDraws);
  s.mission = ai_nSeedMission;
  anm_GetState(&s.anm);
  s.minuteUnits = netrec_MinuteUnits();
  for (k = 0; k < AI_PARTS; k++) {
    LSAISTREAM *a = k < LS_STATE_V2_PARTS ? &s.ai[k] : &s.aiMore[k - LS_STATE_V2_PARTS];

    simrng_AiGet(k, &a->state, &a->inc, &a->draws, &a->seeded);
  }
  memcpy(s.homeChars, ai_HomeChars, sizeof(s.homeChars));
  s.townDayDue = he_TownDayIsDue();
  s.applicantFlip = amt_Flip;
  cm_SavePartyRuns(s.partyRuns, s.partyRunTicks, s.partyRunPhases);
  gv_GetFlights(s.cannonFlags, s.cannonPos);
  memcpy(s.walkOrder, ahm_CandidateWalk.order, sizeof(s.walkOrder));
  s.walkState = ahm_CandidateWalk.generator.pcg.state;
  s.walkInc = ahm_CandidateWalk.generator.pcg.increment;
  s.walkDraws = ahm_CandidateWalk.generator.draws;
  netsum_Trace("save: the game's tick %u, %u units into its minute", tb_GameTicks, s.minuteUnits);
  LS_W(ls_StateTag, sizeof(ls_StateTag))
  LS_W(&n, sizeof(n))
  LS_W(&s, sizeof(s))
  return 1;
}
/* the port's local trailer (docs/saves.md): this machine's view of the game, behind the shared part. Its length and
   its tag end the file, so that a reader finds it from there (ls_FindLocal) and a comparison of the machines' saves
   leaves it out. A save's trailer of the first version (RGXLOCL1) has no rand() state, which its shared part has;
   one before the third (RGXLOCL3) no cannon window state, which its shared part has */
static const char ls_LocalTag[8] = {'R', 'G', 'X', 'L', 'O', 'C', 'L', '3'};
static const char ls_LocalTag2[8] = {'R', 'G', 'X', 'L', 'O', 'C', 'L', '2'};
static const char ls_LocalTag1[8] = {'R', 'G', 'X', 'L', 'O', 'C', 'L', '1'};

typedef struct LSLOCALREC { /* a player's view (GMPLAYERVIEW): its camera and odds (ls_DayOdds) */
  float angle;
  D3VECTOR4 pos;
  D3VECTOR rot;
  float duelBias, tavernChance, pokerChance;
} LSLOCALREC;

typedef struct LSLOCAL {
  int playerId;                          /* ai_PlayerId */
  char first[0x10], family[0x10]; /* the header's fields of this machine's player (LSHDR) */
  unsigned char professionTitle, officeKind, titleLevel, faith, sex, pad[3];
  int crestPicture, worth;
  int startBuilding, startObject; /* the header's view: the building and the room shown */
  LSLOCALREC recs[0x10];
  D3VECTOR camPos; /* the shown camera (d3if_MegaCam) */
  D3VECTOR camRot;
  AIBOOKMARK books[11]; /* the quick list's function keys (svtip.c) */
  int blds;             /* the LSLOCALBLD records that follow */
  int boxes;            /* the message boxes after them, as the event table's records (ls_WriteEvent) */
  /* appended in RGXLOCL2: rand()'s state, which presentation and other local draws move on one machine alone */
  unsigned int rand;
  /* appended in RGXLOCL3: the cannon window's sliders, aim and selection, which the shared part holds fixed */
  GVCANNON cannon;
} LSLOCAL;
/* the sizes of a RGXLOCL1 and a RGXLOCL2 trailer's record */
#define LS_LOCAL_V1 offsetof(LSLOCAL, rand)
#define LS_LOCAL_V2 offsetof(LSLOCAL, cannon)

typedef struct LSLOCALBLD { /* a building's own view: its panel's room (lc.c ai_PanelRoom) and, a bank's, the offers
                               kept for this machine's player (AIBLDVIEW.credits) */
  int id;
  unsigned short panelRoom;
  unsigned short pad;
  ORDCREDIT credits[3];
} LSLOCALBLD;

/* the trailer of the save being loaded (ls_LoadGame), its boxes' records behind it */
static LSLOCAL ls_Local;
static const LSLOCALBLD *ls_LocalBlds;
static const unsigned char *ls_LocalBoxes;
static unsigned int ls_LocalBoxesSize;
static int ls_HasLocal;
static int ls_LocalRand;   /* the trailer holds rand()'s state (RGXLOCL2) */
static int ls_LocalCannon; /* the trailer holds the cannon window's state (RGXLOCL3) */

/* the quick list in the save's place: none, its keys in the local trailer */
static int ls_WriteNoBookmarks(VFSFILE *f) {
  int n = 0;

  LS_W(&n, 4)
  return 1;
}

static int ls_WriteLocal(VFSFILE *f) {
  static HEEVENT *boxes[HE_ALL_EVENTS];
  LSLOCAL l;
  AICHAR *c;
  long start = vfs_ftell(f);
  unsigned int len;
  int k, n;

  memset(&l, 0, sizeof(l));
  l.playerId = ai_PlayerId;
  if (ai_PlayerId != AI_NO_CHAR) {
    c = &ai_Chars[ai_PlayerId];
    memcpy(l.first, c->firstName, sizeof(l.first));
    memcpy(l.family, c->familyName, sizeof(l.family));
    l.professionTitle = c->professionTitle;
    l.officeKind = c->officeKind;
    l.titleLevel = c->titleLevel;
    l.faith = c->faith;
    l.sex = c->sex;
    l.crestPicture = c->crestPicture;
    l.worth = gm_ConvertMoney(gm_GetWorth(ai_PlayerId), ai_TownSlot);
  }
  if (ai_PlayerBuilding != 0)
    l.startBuilding = ai_PlayerBuilding->id;
  else
    l.startBuilding = ai_FallbackBuilding != 0 ? ai_FallbackBuilding->id : -1;
  l.startObject = sv_PanelShown != 0 ? sv_PanelShown->objId : -1;
  for (k = 0; k < 0x10; k++) {
    l.recs[k].angle = gm_PlayerViews[k].camAngle;
    l.recs[k].pos = gm_PlayerViews[k].camPos;
    l.recs[k].rot = gm_PlayerViews[k].camRot;
    l.recs[k].duelBias = gm_PlayerViews[k].duelBias;
    l.recs[k].tavernChance = gm_PlayerViews[k].tavernChance;
    l.recs[k].pokerChance = gm_PlayerViews[k].pokerChance;
  }
  if (d3if_MegaCam != 0) {
    l.camPos = d3if_MegaCam->pos;
    l.camRot = d3if_MegaCam->rotation;
  }
  memcpy(l.books, ai_Bookmarks, sizeof(l.books));
  l.rand = rng_State();
  l.cannon = gv_Cannon;
  for (k = 0; k < 0x100; k++)
    if (ai_Buildings[k].type != 0)
      l.blds++;
  n = ls_EventsById(boxes, 1);
  l.boxes = n;
  LS_W(&l, sizeof(l))
  for (k = 0; k < 0x100; k++)
    if (ai_Buildings[k].type != 0) {
      LSLOCALBLD bld;

      memset(&bld, 0, sizeof(bld));
      bld.id = ai_Buildings[k].id;
      bld.panelRoom = ai_PanelRoom(&ai_Buildings[k]);
      if (ls_IsBank(&ai_Buildings[k]))
        memcpy(bld.credits, AI_BLD_VIEW(&ai_Buildings[k])->credits, sizeof(bld.credits));
      LS_W(&bld, sizeof(bld))
    }
  for (k = 0; k < n; k++)
    if (ls_WriteEvent(f, boxes[k]) == 0)
      return 0;
  len = (unsigned int)(vfs_ftell(f) - start);
  LS_W(&len, sizeof(len))
  LS_W(ls_LocalTag, sizeof(ls_LocalTag))
  return 1;
}
/* the version of the trailer at the end of the save's bytes data: 3, 2, 1, 0 none */
static int ls_LocalVersion(const unsigned char *data, unsigned int size) {
  const unsigned char *tag = data + size - sizeof(ls_LocalTag);

  if (size < sizeof(ls_LocalTag) + sizeof(unsigned int))
    return 0;
  if (memcmp(tag, ls_LocalTag, sizeof(ls_LocalTag)) == 0)
    return 3;
  if (memcmp(tag, ls_LocalTag2, sizeof(ls_LocalTag2)) == 0)
    return 2;
  return memcmp(tag, ls_LocalTag1, sizeof(ls_LocalTag1)) == 0;
}
unsigned int ls_SharedSize(const unsigned char *data, unsigned int size) {
  unsigned int len;

  if (ls_LocalVersion(data, size) == 0)
    return size;
  memcpy(&len, data + size - sizeof(ls_LocalTag) - sizeof(len), sizeof(len));
  if (len > size - sizeof(ls_LocalTag) - sizeof(len))
    return size;
  return size - sizeof(ls_LocalTag) - sizeof(len) - len;
}
/* the local trailer of the save's bytes data (ls_LocalTag and the length at their end) into ls_Local; 0 without */
static int ls_FindLocal(const unsigned char *data, unsigned int size) {
  unsigned int shared = data != 0 ? ls_SharedSize(data, size) : size;
  unsigned int len = size - shared - sizeof(ls_LocalTag) - sizeof(unsigned int);
  unsigned int rec;
  int v;

  ls_HasLocal = 0;
  if (shared == size)
    return 0;
  v = ls_LocalVersion(data, size);
  ls_LocalRand = v >= 2;
  ls_LocalCannon = v >= 3;
  rec = v >= 3 ? sizeof(LSLOCAL) : v == 2 ? LS_LOCAL_V2 : LS_LOCAL_V1;
  if (len < rec)
    return 0;
  memset(&ls_Local, 0, sizeof(ls_Local));
  memcpy(&ls_Local, data + shared, rec);
  if (ls_Local.blds < 0 || ls_Local.blds > 0x100 || len < rec + ls_Local.blds * sizeof(LSLOCALBLD))
    return 0;
  ls_LocalBlds = (const LSLOCALBLD *)(data + shared + rec);
  ls_LocalBoxes = (const unsigned char *)(ls_LocalBlds + ls_Local.blds);
  ls_LocalBoxesSize = len - rec - ls_Local.blds * sizeof(LSLOCALBLD);
  ls_HasLocal = 1;
  return 1;
}
/* the generators from the save's end. A save without them (the original's, the port's before) starts the
   simulation's generator from seed 0, as a network load did, its clock at the minute's start, and leaves the others
   as they are. One of the block's first version has no AI streams (they start unseeded, simrng.h) nor homes (the
   netId shares stand in, aishared.c); one of its second version has the streams of the first parts only, the later
   parts' start unseeded; one before its fourth version has the day's town routines made; one before its fifth
   version draws the next applicant's sex (amt.h AMT_FLIP_DRAW); one before its sixth has no party's shared run
   begun (cmscene.c: a party past its time opens at the next minute); one before its seventh has its open runs' ticks
   and humans asked taken anew; one before its eighth has its cannon balls stand still (gv_SetFlights); one before
   its ninth keeps the candidates' walk as ahm_LoadWalk made it from the seed word */
static void ls_ReadGameState(VFSFILE *h) {
  char tag[sizeof(ls_StateTag)];
  unsigned int n;
  LSSTATE s;
  int k;

  memset(&s, 0, sizeof(s));
  if (!LS_RD(tag, sizeof(tag)) || memcmp(tag, ls_StateTag, sizeof(tag)) != 0 || !LS_RD(&n, sizeof(n)) ||
      n < LS_STATE_V1 || !LS_RD(&s, n < sizeof(s) ? n : sizeof(s))) {
    simrng_Seed(0);
    netrec_SetMinuteUnits(0);
    he_SetTownDayDue(0);
    amt_Flip = AMT_FLIP_DRAW;
    cm_LoadPartyRuns(s.partyRuns, 0, 0);
    gv_SetFlights(0, 0);
    return;
  }
  simrng_Set(s.simState, s.simInc, s.simDraws);
  if (n >= LS_STATE_V2) {
    simrng_AiReset();
    for (k = 0; k < LS_STATE_V2_PARTS; k++)
      simrng_AiSet(k, s.ai[k].state, s.ai[k].inc, s.ai[k].draws, s.ai[k].seeded);
    for (k = LS_STATE_V2_PARTS; k < AI_PARTS && n >= LS_STATE_V3; k++) {
      const LSAISTREAM *a = &s.aiMore[k - LS_STATE_V2_PARTS];

      simrng_AiSet(k, a->state, a->inc, a->draws, a->seeded);
    }
    for (k = 0; k < AI_HOME_SLOTS; k++)
      ai_SetHomeChar(k, s.homeChars[k]);
  } else {
    simrng_AiReset();
    ai_ResetHomes();
  }
  srand(ls_HasLocal && ls_LocalRand ? ls_Local.rand : s.rand);
  ai_nSeedMission = s.mission;
  anm_SetState(&s.anm);
  netrec_SetMinuteUnits(s.minuteUnits);
  he_SetTownDayDue(s.townDayDue);
  amt_Flip = n >= LS_STATE_V5 ? s.applicantFlip : AMT_FLIP_DRAW;
  cm_LoadPartyRuns(s.partyRuns, n > LS_STATE_V6 ? s.partyRunTicks : 0, n > LS_STATE_V7 ? s.partyRunPhases : 0);
  if (n > LS_STATE_V8)
    gv_SetFlights(s.cannonFlags, s.cannonPos);
  else
    gv_SetFlights(0, 0);
  if (n > LS_STATE_V9) {
    memcpy(ahm_CandidateWalk.order, s.walkOrder, sizeof(s.walkOrder));
    ahm_CandidateWalk.generator.pcg.state = s.walkState;
    ahm_CandidateWalk.generator.pcg.increment = s.walkInc;
    ahm_CandidateWalk.generator.draws = s.walkDraws;
  }
  netsum_Trace("load: the game's tick %u, %u units into its minute, %u draws of the simulation's generator",
               tb_GameTicks, s.minuteUnits, s.simDraws);
}
/* 0x51c950, loads a save game: resets the game, reads the header into ls_LoadedHeader (versions 0x10026 ..
   LS_VERSION; an earlier one than LS_VERSION only of a city, ls_LoadCity) and the fixed globals, then the readers
   of the subsystems in the writer's order (a map-only save, header flag 2, stops after the scene); a failed reader
   closes the file (the late ones also free cm_LoadBuf) and returns 0. At the end the town scene is prepared and the
   save path kept in ls_stPathSave. Returns 1 */
static int ls_LoadGameFrom(VFSFILE *h);

static int ls_LoadGameFile(VFSFILE *f);

int ls_LoadGame(char *name) {
  VFSFILE *h;

  h = vfs_Tfopen(name, "rb", vfs_Root);
  if (h == 0)
    return 0;
  return ls_LoadGameFile(h);
}

/* 1 while ls_LoadCity reads a city file, which may be of an earlier version than a save */
static int ls_City;

int ls_LoadCity(char *name) {
  int ok;

  ls_City = 1;
  ok = ls_LoadGame(name);
  ls_City = 0;
  return ok;
}

int ls_LoadGameMemory(unsigned char *data, unsigned int size) {
  VFSFILE *h = vfs_MemOpen(data, size, "rb");

  if (h == 0)
    return 0;
  return ls_LoadGameFile(h);
}
/* the save's bytes in the open file f, inflated, which it closes: a malloc'd buffer of *size bytes, 0 without */
static unsigned char *ls_ReadWhole(VFSFILE *f, unsigned int *size) {
  unsigned char *data = 0, *grown;
  unsigned int cap = 0, got;

  *size = 0;
  for (;;) {
    if (cap - *size < 0x10000) {
      cap = cap != 0 ? cap * 2 : 0x400000;
      grown = (unsigned char *)realloc(data, cap);
      if (grown == 0)
        break;
      data = grown;
    }
    got = vfs_fread(data + *size, 1, (int)(cap - *size), f);
    if (got == 0 || got > cap - *size)
      break;
    *size += got;
  }
  vfs_fclose(f);
  return data;
}

/* the port's: a network game loaded in its session (ls_LoadNetworkGame) keeps the session's queues: what the
   session sent before the load (the host's player count, ahead of the start flag) waits in them, and the save's are
   a new connection's (ls_WriteResetQueues) */
static int ls_InSession;

/* the port's: a network game loaded from the host's save takes the trailer of this machine's own (ls_LoadNetworkGame),
   which ls_FindLocal found there: the host's is the host's view */
static int ls_OwnLocal;

/* the port's: the save's bytes are read whole first, for the local trailer at their end (ls_FindLocal) */
static int ls_LoadGameFile(VFSFILE *f) {
  unsigned char *data;
  unsigned int size;
  VFSFILE *h;
  int ok = 0;

  data = ls_ReadWhole(f, &size);
  if (!ls_OwnLocal)
    ls_FindLocal(data, size);
  h = data != 0 && size != 0 ? vfs_MemOpen(data, size, "rn") : 0;
  if (h != 0)
    ok = ls_LoadGameFrom(h);
  ls_HasLocal = 0;
  free(data);
  return ok;
}
int ls_LoadNetworkGame(unsigned char *data, unsigned int size, char *own) {
  unsigned char *local;
  unsigned int n;
  VFSFILE *f;
  int ok = 0;

  f = vfs_Tfopen(own, "rb", vfs_Root);
  if (f == 0)
    return 0;
  local = ls_ReadWhole(f, &n);
  if (ls_FindLocal(local, n) != 0) {
    ls_OwnLocal = 1;
    ls_InSession = 1;
    ok = ls_LoadGameMemory(data, size);
    ls_InSession = 0;
    ls_OwnLocal = 0;
  }
  ls_HasLocal = 0;
  free(local);
  return ok;
}

/* the trailer's player and his view over the header hd's (the shared part's, ls_View) */
static void ls_ApplyLocalHeader(LSHDR *hd) {
  memcpy(hd->first, ls_Local.first, sizeof(hd->first));
  memcpy(hd->family, ls_Local.family, sizeof(hd->family));
  hd->professionTitle = ls_Local.professionTitle;
  hd->officeKind = ls_Local.officeKind;
  hd->titleLevel = ls_Local.titleLevel;
  hd->faith = ls_Local.faith;
  hd->sex = ls_Local.sex;
  hd->crestPicture = ls_Local.crestPicture;
  hd->worth = ls_Local.worth;
  hd->startBuilding = ls_Local.startBuilding;
  hd->startObject = ls_Local.startObject;
}

static void ls_ApplyLocalBuildings(void) {
  AIBLD *b;
  int k;

  for (k = 0; k < ls_Local.blds; k++) {
    LSLOCALBLD bld;

    memcpy(&bld, &ls_LocalBlds[k], sizeof(bld));
    b = gm_FindBuildingById(bld.id);
    if (b == 0)
      continue;
    if (bld.panelRoom != b->mainRoom)
      ai_SetPanelRoom(b, bld.panelRoom);
    if (ls_IsBank(b))
      memcpy(AI_BLD_VIEW(b)->credits, bld.credits, sizeof(bld.credits));
  }
}

static void ls_ApplyLocalPlayer(void) {
  int k;

  for (k = 0; k < 0x10; k++) {
    gm_PlayerViews[k].camAngle = ls_Local.recs[k].angle;
    gm_PlayerViews[k].camPos = ls_Local.recs[k].pos;
    gm_PlayerViews[k].camRot = ls_Local.recs[k].rot;
    gm_PlayerViews[k].duelBias = ls_Local.recs[k].duelBias;
    gm_PlayerViews[k].tavernChance = ls_Local.recs[k].tavernChance;
    gm_PlayerViews[k].pokerChance = ls_Local.recs[k].pokerChance;
  }
  ai_PlayerId = (unsigned short)ls_Local.playerId;
  ai_LocalHuman = ai_PlayerId < AI_MAX_CHARS ? (int)ai_Chars[ai_PlayerId].netId : -1;
}

int ls_ReadOwnSave(char *name, LSHDR *hd) {
  unsigned char *data;
  unsigned int size;
  VFSFILE *f, *h;
  int player = -1;

  memset(hd, 0, sizeof(*hd));
  f = vfs_Tfopen(name, "rb", vfs_Root);
  if (f == 0)
    return -1;
  data = ls_ReadWhole(f, &size);
  ls_FindLocal(data, size);
  h = data != 0 && size != 0 ? vfs_MemOpen(data, size, "rn") : 0;
  if (h != 0) {
    if (ls_ReadSaveHeader(h, hd) != 0 && ls_HasLocal) {
      ls_ApplyLocalHeader(hd);
      player = ls_Local.playerId;
    }
    vfs_fclose(h);
  }
  ls_HasLocal = 0;
  free(data);
  return player;
}

static int ls_LoadGameFrom(VFSFILE *h) {
  gm_ResetCharacters();
  ch_DeleteAll();
  ai_TownChar = 0;
  ai_JudgeCatholic = 0;
  ai_JudgeProtestant = 0;
  init_FreeScenes();
  if (ls_ReadSaveHeader(h, &ls_LoadedHeader) == 0 ||
      ls_LoadedHeader.version > LS_VERSION || ls_LoadedHeader.version < 0x10026 ||
      (ls_LoadedHeader.version < LS_VERSION && !ls_City) ||
      !LS_RD(&ai_Ids.nextObjectId, 4) || !LS_RD(&ai_Ids.nextEventId, 4) ||
      !LS_RD(&ai_Clock, 0xe) || !LS_RD(&ai_TownSlot, 1) ||
      !LS_RD(&ai_TownChar, 4) || !LS_RD(&ai_Ids.nextFamilyId, 4) ||
      !LS_RD(&ai_Ids.nextPlayerRecord, 4) || !LS_RD(&ai_CharCount, 4))
    goto close;
  if (ls_HasLocal)
    ls_ApplyLocalHeader(&ls_LoadedHeader);
  if (ls_Version >= 0x10022)
    LS_RD(&ls_SpareInt, 4);
  LS_RD(&ai_UpdateInfo, sizeof(AIUPDATE)); /* 0xf89580 */
  if ((ls_LoadedHeader.flags & 2) == 0)
    ai_Difficulty = ls_LoadedHeader.difficulty;
  if (ls_Version >= 0x10030)
    LS_RD(&ai_Ids.nextPartyId, 4);
  if (ls_Version >= 0x1003d)
    LS_RD(&ai_Ids.nextCrimeId, 4);
  else
    ai_Ids.nextCrimeId = 1000000;
  if (ls_ReadObjects(h) == 0)
    LS_CLOSEFAIL
  if (ls_ReadBuildings(h) == 0)
    LS_CLOSEFAIL
  if (ls_HasLocal)
    ls_ApplyLocalBuildings();
  if (ls_ReadPlayerRecords(h) == 0)
    LS_CLOSEFAIL
  if (ls_ReadCharacters(h) == 0)
    LS_CLOSEFAIL
  if (ls_HasLocal)
    ls_ApplyLocalPlayer();
  if (ls_ReadPlayerSlots(h) == 0 ||
      (ls_Version >= 0x10045 && amt_LoadAemter(h, ls_Version) == 0) ||
      ls_LoadScene(h) == 0)
    goto close;
  if (ls_HasLocal && d3if_MegaCam != 0) {
    d3_SetObjectPos(d3if_MegaCam, &ls_Local.camPos);
    d3_SetObjectRot(d3if_MegaCam, &ls_Local.camRot);
  }
  if ((ls_LoadedHeader.flags & 2) != 0) { /* a map-only save ends here */
    vfs_fclose(h);
    ai_JudgeCatholic = 0;
    ai_JudgeProtestant = 0;
    if (ls_FixupAfterLoad() == 0)
      goto close; /* the original closes the file a second time on this path */
    return 1;
  }
  if ((ls_Version < 0x10045 && amt_LoadAemter(h, ls_Version) == 0) ||
      gv_ReadCrimes(h) == 0 ||
      (ls_Version >= 0x10016 && ls_ReadRelations(h) == 0) ||
      ls_ReadStatistics(h) == 0 ||
      (ls_Version >= 0x1002a && ls_ReadAvatars((void *)h) == 0))
    goto close;
  if (ls_ReadEventTables(h) == 0)
    LS_CLOSEFAIL
  he_ShareLoadedEvents();
  if (ls_ReadParties(h) == 0)
    LS_CLOSEFAIL
  if (ls_ReadHistory(h) == 0)
    LS_CLOSEFAIL
  if (ls_ReadMessageQueues(h) == 0) {
    vfs_fclose(h);
    ls_FixupAfterLoad();
    return 0;
  }
  if ((ls_Version >= 0x1002e && ls_ReadEnvironment(h) == 0) ||
      ls_FixupAfterLoad() == 0)
    goto close;
  if (ls_HasLocal && ls_LocalCannon)
    gv_Cannon = ls_Local.cannon;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  init_PrepareTownScene();
  init_RecreateQuadTree();
  if (ls_ReadSceneRecords(h) == 0)
    LS_LOADFAIL
  /* the judges hold the netIds ls_ReadCharacters read into them (4 bytes each; port-side: the low half of a
     64-bit pointer) until they are looked up here */
  ai_JudgeCatholic = gm_FindChar((int)(intptr_t)ai_JudgeCatholic);
  ai_JudgeProtestant = gm_FindChar((int)(intptr_t)ai_JudgeProtestant);
  if (ai_LoadMissions(h) == 0)
    LS_LOADFAIL
  if (ls_Version >= 0x10029 && ai_LoadBookmarks(h) == 0)
    LS_LOADFAIL
  if (ls_HasLocal)
    memcpy(ai_Bookmarks, ls_Local.books, sizeof(ls_Local.books));
  if (ls_Version >= 0x10047 && ai_LoadSettings(h) == 0)
    LS_LOADFAIL
  if (ls_Version >= 0x10049 && ahm_LoadWalk(h) == 0)
    LS_LOADFAIL
  if (ls_Version < 0x10049)
    ahm_StartWalk();
  if (ls_Version >= 0x10052 && hmt_Load(h, ls_Version) == 0)
    LS_LOADFAIL
  if (ls_Version >= 0x10053 && rt_LoadRoutes(h) == 0)
    LS_LOADFAIL
  ls_ReadGameTicks(h);
  ls_ReadGameState(h);
  /* after the streams: the records' alloc handlers run in the events' region */
  he_RemakeLoadedTownSims();
  he_RemakeLoadedTownDay();
  he_MakeLoadedHumanEvents();
  vfs_fclose(h);
  sv_RefreshBanners();
  init_PrepareTownScene();
  init_AfterTownLoad();
  init_SetDetailLevel(d3_Terrain, 1);
  strcpy(ls_stPathSave.path, ls_LoadedHeader.title);
  return 1;
close:
  vfs_fclose(h);
  return 0;
}
/* 0x51cee0, reads the header of a save game into h (an LSHDR), each field from the version it came in
   with (the version itself goes to ls_Version); the 160 x 120 screen shot (24 bit, 0xe100 bytes) is converted
   into ai_ScrImage_arr by preview_FromRGB. Returns 1, 0 when a read fails or the version is below 0x10025 */

int ls_ReadSaveHeader(VFSFILE *f, LSHDR *hd) {
  char *shot;
  int i;

  shot = (char *)mem_Alloc(0xe100, "ls:tmp");
  LS_R(&hd->version, 4)
  ls_Version = hd->version;
  LS_R(&hd->flags, 1)
  LS_R(hd->player, 0x20)
  LS_R(hd->playerWords, 8)
  LS_R(&hd->playerByte, 1)
  if (ls_Version >= 0x10033)
    LS_R(&hd->players, 1)
  if (ls_Version >= 0x10028) {
    LS_R(&hd->time, 0xe)
    LS_R(hd->first, 0x10)
    if (ls_Version >= 0x10054) {
      LS_R(hd->family, 0x10)
      LS_R(&hd->faith, 1)
      LS_R(&hd->crestPicture, 4)
    }
    LS_R(&hd->professionTitle, 1)
    LS_R(&hd->officeKind, 1)
    LS_R(&hd->titleLevel, 1)
    LS_R(&hd->worth, 4)
    LS_R(&hd->sex, 1)
    LS_R(&hd->slot, 1)
    if (ls_Version >= 0x1002b) {
      LS_R(&hd->startBuilding, 4)
      LS_R(&hd->startObject, 4)
    } else {
      hd->startBuilding = -1;
      hd->startObject = -1;
    }
    if (ls_Version >= 0x10034) {
      for (i = 0; i < 8; i++)
        LS_R(&hd->party[i], 4)
    }
    LS_R(shot, 0xe100)
    /* fixes the original's bug: its dd_RGB (tl:0x50b48d) packs in the display's format, the image is R5G6B5 */
    preview_FromRGB((unsigned char *)shot, ai_ScrImage_arr);
  }
  if (shot != 0)
    mem_Free(shot);
  if (ls_Version < 0x10025)
    return 0;
  if (ls_Version >= 0x10038) {
    LS_R(&hd->difficulty, 4)
  } else
    hd->difficulty = 2;
  if (ls_Version >= 0x10039) {
    LS_R(hd->title, 0x60)
  } else
    strcpy(hd->title, "Savegame");
  return 1;
}
/* 0x51d2d0, after a load: builds the scene (0x44be60 with the loader 0x537b60) and its height map (d3sm_Create,
   size 0x100, or 0x80 when the terrain's side is 0x40), sets the terrain's detail bits (D3FLMAP.lod, from
   init_Detail) and registers the two scene callbacks 0x51d4f0 (0x1c0) / 0x51d530 (0xc0) with 0x438e60. Returns 1 */

int ls_LoadScene(VFSFILE *f) {
  int saved;

  d3if_SelectScene(1, 0);
  d3if_ClearScene(0);
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  d3_LoadScene(0, f, main_LoadProgressCallback);
  d3if_SelectScene(1, 0);
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  if (d3_Terrain->size == 0x80 || d3_Terrain->size != 0x40)
    d3_Scenes_afa5[0].hmap = d3sm_Create(d3_Terrain, 0x100, 2);
  else
    d3_Scenes_afa5[0].hmap = d3sm_Create(d3_Terrain, 0x80, 2);
  saved = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  if (d3_Terrain != 0) {
    d3_Terrain->lod = init_Detail;
  }
  d3_ForEachObject2(d3_DefaultScene, 0, 0x1c0, ls_HookBuildingCB);
  d3_ForEachObject2(d3_DefaultScene, 0, 0xc0, ls_ClearObjectFlag);
  d3if_SelectScene(saved, 0);
  return 1;
}
/* 0x51d3d0, reads the object list 0x7e3f34 (after 0x4fe830 cleared it): the count, then each record in the pieces
   of the writer 0x519bf0; the count is kept in 0x6f1bdc. Returns 1.
   The port's: an upgrade mark in a record's flags goes to the screen's marks (init_MarkUpgrade), out of flags */

int ls_ReadObjects(VFSFILE *f) {
  int n, i;
  AIOBJ *o;

  gm_ClearObjects();
  LS_R(&n, 4)
  for (i = 0; i < n; i++) {
    o = &ai_Objects[i];
    LS_R(&o->proto, 2)
    LS_R(&o->objId, 4)
    LS_R(&o->heldBy, 4)
    LS_R(&o->belongsTo, 4)
    LS_R(&o->count, 4)
    LS_R(&o->fill, 1)
    LS_R(&o->flags, 1)
    LS_R(o->kindData, sizeof(o->kindData))
    if (ai_ObjProtos[o->proto].type == 0x1d)
      o->cart.route = WORLD_REF_NONE; /* the routes come after (rt_LoadRoutes) */
    if (ls_UpgradeMarkable(o) && (o->flags & AI_OBJ_UPGRADE_MARK) != 0) {
      o->flags &= ~AI_OBJ_UPGRADE_MARK;
      init_MarkUpgrade(o->objId);
    }
  }
  f3gm_ObjectCount = n;
  return 1;
}
/* 0x51d4f0, scene callback after a load: runs init_HookObject (o, building, 2) for every used building of
   ai_Buildings whose id is the owner word of the scene object o (ls_RelinkScene saved the ids there) */

void ls_HookBuildingCB(D3OBJECT *o) {
  int i;
  AIBLD *b;

  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    b = &ai_Buildings[i];
    if (b->type != 0 && (int)o->owner == b->id)
      init_HookObject(o, b, 2);
  }
}
/* 0x51d530, scene callback: clears the flag 4 of the object's flags (D3OBJECT 0x213) */

void ls_ClearObjectFlag(D3OBJECT *o) {
  o->flags &= ~D3OF_INQUAD;
}
/* 0x51d550, reads the buildings ai_Buildings from the save file f (the counterpart of ls_WriteBuildings): for each
   of n AIBLD records the fields (treatment above 4 is reset to 2; storePriceFactor from 0x10028, the round sums from
   0x10057, a dropped int below 0x10032), for the type 0x1e a new plant map (veg_AllocMap, 64 places, their models
   0), for the types 0x48 .. 0x4a / 0x4b .. 0x4d their graveyard / alchemist record (gv_ReadGraveyard /
   ahm_ReadRecord; below 0x10047 / 0x10049 a new one is made after the old 0x30 bytes), else the 0x30 kind bytes;
   then the work settings (below 0x10043: cleared, target -1, flag bit 0 set), travelWeight = 5000 and no smoke
   effect; at the end the building sites ai_Bauplaetze (ai_NSites records). Returns 1, 0 when a read fails. */

int ls_ReadBuildings(VFSFILE *f) {
  int n, k, i, j;
  AIBLD *b;
  char c;
  int dummy;

  gm_ClearBuildings();
  /* the port's: the save holds no plant id counter, so every machine that loads it counts on from its plants alike
     (the original kept the process's count; its clients took the server's, src/zig/sim/README.md) */
  ai_Ids.nextPlantId = 0;
  LS_R(&n, 4)
  for (k = 0; k < n; k++) {
    b = &ai_Buildings[k];
    LS_R(&b->type, 1)
    LS_R(&b->id, 4)
    LS_R(b->name, 0x20)
    LS_R(&b->masterId, 2)
    LS_R(&b->owner, 2)
    LS_R(&b->mainRoom, 2)
    LS_R(&dummy, 4)
    LS_R(&dummy, 1)
    LS_R(&b->side, 1)
    LS_R(&dummy, 4)
    LS_R(&b->budget, 4)
    LS_R(&b->wageRate, 4)
    LS_R(&b->treatment, 4)
    if (b->treatment > 4)
      b->treatment = 2;
    LS_R(&b->storePriceRate, 4)
    if (ls_Version >= 0x10028)
      LS_R(&b->storePriceFactor, 4)
    if (ls_Version < 0x10032)
      LS_R(&dummy, 4)
    if (ls_Version >= 0x10057) {
      LS_R(&b->roundIncome, 4)
      LS_R(&dummy, 4)
      LS_R(&b->roundInterest, 4)
    }
    LS_R(&b->marks, 2)
    LS_R(&b->condition, 1)
    c = b->type;
    if (c == gb_WALDSTUECK) {
      G15PLANTMAP *m = veg_AllocMap();

      if (m == 0)
        return 0;
      b->plantMap = gm_PlantMapRef(m);
      for (j = 0; j < VEG_PLACES; j++) {
        G15PLANT *p = &m->plants[j];

        LS_R(&p->id, 4)
        LS_R(&dummy, 4)
        LS_R(&p->x, 1)
        LS_R(&p->z, 1)
        LS_R(&p->tree, 2)
        LS_R(&p->fallId, 4)
        LS_R(&p->size, 1)
        LS_R(&p->growth, 1)
        if (p->id >= ai_Ids.nextPlantId)
          ai_Ids.nextPlantId = p->id + 1;
      }
    } else if (c == gb_TOTENFELD || c == gb_GOTTESACKER || c == gb_FRIEDHOF) {
      if (ls_Version >= 0x10047) {
        if (gv_ReadGraveyard((void *)f, b) == 0)
          return 0;
      } else {
        LS_R(b->kindData, 0x30)
        gv_AllocGraveyard(b);
      }
    } else if (c == gb_DOMIZIL || c == gb_BURG || c == gb_SCHLOSS) {
      if (ls_Version >= 0x10049) {
        if (ahm_ReadRecord((void *)f, b) == 0)
          return 0;
      } else {
        LS_R(b->kindData, 0x30)
        AHMREC *r = ahm_AllocRecord();

        if (r == 0)
          return 0;
        b->alchemist = ahm_AlchemistRef(r);
        r->alchemist = -1;
      }
    } else {
      LS_R(b->kindData, 0x30)
    }
    if (ls_Version >= 0x10043) {
      LS_R(&b->workSet, 0x10)
    } else {
      memset(&b->workSet, 0, sizeof(b->workSet));
      b->workSet.target = -1;
      b->workSet.flags |= AI_WORK_ORDER_ACTIVE;
    }
    b->travelWeight = 5000;
    AI_BLD_VIEW(b)->smokeEffect = -1;
  }
  LS_R(&ai_NSites, 4)
  if (ai_NSites < 0 || ai_NSites > AI_SITES) {
    netsum_Trace("load: %d building sites, a town has at most %d", ai_NSites, AI_SITES);
    return 0;
  }
  for (i = 0; i < ai_NSites; i++) {
    LS_R(ai_Bauplaetze[i].name, 0x40)
    LS_R(&ai_Bauplaetze[i].x0, 0x10)
    LS_R(&ai_Bauplaetze[i].x1, 0x10)
  }
  return 1;
}
/* 0x51db00, reads the 16 player records gm_PlayerRecords and their views gm_PlayerViews (the counterpart of the
   writer 0x51a1a0): the fields, each version gated (spyPaid from 0x1002c, buildPaid .. officeSentences from 0x10014,
   pokerChance = 1.0 below 0x10056, the 0x11 (0x0e below 0x10046) jobByGroup bytes from 0x10015, the last unused int
   from 0x10018). Returns 1, 0 when a read fails. */

int ls_ReadPlayerRecords(VFSFILE *f) {
  int k, i, n;
  int unused; /* the save's three ints no reader took */

  for (k = 0; k < 0x10; k++) {
    LS_R(&gm_PlayerRecords[k].familyId, 2)
    LS_R(gm_PlayerRecords[k].familyName, 0x10)
    LS_R(&gm_PlayerRecords[k].burglaryTakings, 4)
    if (ls_Version >= 0x1002c)
      LS_R(&gm_PlayerRecords[k].spyPaid, 4)
    LS_R(&gm_PlayerRecords[k].lootTakings, 4)
    LS_R(&gm_PlayerRecords[k].ransomTakings, 4)
    LS_R(&gm_PlayerRecords[k].missionMoney[0], 4)
    LS_R(&gm_PlayerRecords[k].missionMoney[1], 4)
    LS_R(&gm_PlayerRecords[k].missionMoney[2], 4)
    LS_R(&gm_PlayerRecords[k].missionMoney[3], 4)
    LS_R(&gm_PlayerRecords[k].upgradeSpent, 4)
    LS_R(&gm_PlayerRecords[k].renovationSpent, 4)
    LS_R(&gm_PlayerRecords[k].loansRepaid, 4)
    LS_R(&gm_PlayerRecords[k].hirePaid, 4)
    LS_R(&gm_PlayerRecords[k].cartSpent, 4)
    if (ls_Version >= 0x10014) {
      LS_R(&gm_PlayerRecords[k].buildPaid, 4)
      LS_R(&gm_PlayerViews[k].duelBias, 4)
      LS_R(&gm_PlayerViews[k].tavernChance, 4)
      LS_R(&gm_PlayerRecords[k].missionMoney[4], 4)
      LS_R(&gm_PlayerRecords[k].coursesFinished, 4)
      LS_R(&unused, 4)
      LS_R(&gm_PlayerRecords[k].officeSentences, 4)
    }
    if (ls_Version >= 0x10056) {
      LS_R(&gm_PlayerViews[k].pokerChance, 4)
    } else {
      gm_PlayerViews[k].pokerChance = 1.0f;
    }
    if (ls_Version >= 0x10015) {
      n = (((ls_Version >= 0x10046) - 1) & 0xfffffffd) + 0x11;
      for (i = 0; i < n; i++)
        LS_R(&gm_PlayerRecords[k].jobByGroup[i], 1)
    }
    LS_R(&gm_PlayerViews[k].camAngle, 4)
    LS_R(&gm_PlayerViews[k].camPos, 0x10)
    LS_R(&gm_PlayerViews[k].camRot, 0xc)
    LS_R(&unused, 4)
    if (ls_Version >= 0x10018)
      LS_R(&unused, 4)
  }
  return 1;
}
/* 0x51de70, reads the characters (the counterpart of the header writer 0x5194c0 and the character writer 0x51a4b0):
   ai_PlayerId, ai_CharCount, the two judge pointers ai_JudgeCatholic / ai_JudgeProtestant and the eight slots of
   ai_KindBChars (from 0x10016), then ai_CharCount records of the 0x21c bytes of ai_Chars (the id word first, it picks
   the record): each field from its version (the reference fields +0x54 / +0x18c get their base 0x59a / 0x639 added,
   +0x174 is 2 instead of 4 below 0x10020), some fields with their defaults for older versions (+0x20c = -1 and +0x190 =
   4 below 0x1003e, the earlier flag words skipped below 0x1005c); the last chunk +0x210 .. +0x218 from 0x10036.
   Returns 1, 0 when a read fails. */

int ls_ReadCharacters(VFSFILE *f) {
  int cnt;
  int i, k;
  unsigned short
      id;    /* the id word at the start of a record: it picks the record */
  int model; /* the body's place in the save's order: not kept, the bodies name their owners (ls_ReadSceneRecords) */
  AICHAR *c;

  LS_R(&ai_PlayerId, 2)
  LS_R(&cnt, 4)
  ai_CharCount = cnt;
  LS_R(&ai_JudgeCatholic, 4)
  LS_R(&ai_JudgeProtestant, 4)
  if (ls_Version >= 0x10017) {
    for (i = 0; i < 8; i++)
      LS_R(&ai_KindBChars[i], 4)
  }
  for (i = 0; i < cnt; i++) {
    LS_R(&id, 2)
    c = &ai_Chars[id];
    c->id = id;
    if (ls_Version >= 0x1003e) {
      LS_R(&c->partyId, 4)
    } else {
      c->partyId = -1;
    }
    LS_R(&c->kind, 1)
    if (c->kind == AICHAR_HUMAN + 1)
      c->kind = AICHAR_HUMAN;
    LS_R(&c->netId, 4)
    LS_R(&c->lifeState, 1)
    LS_R(&c->sex, 1)
    LS_R(&c->age, 2)
    LS_R(&c->faith, 1)
    LS_R(&c->titleLevel, 1)
    LS_R(&c->birthVitality, 4)
    LS_R(&c->vitalityLoss, 4)
    LS_R(&c->adultVitality, 4)
    LS_R(&c->vitality, 4)
    LS_R(&c->adultAge, 4)
    LS_R(&c->healthOffset, 4)
    if (ls_Version >= 0x1003b) {
      LS_R(&c->deathYear, 2)
      LS_R(&c->ailments, 4)
    }
    LS_R(c->firstName, 0x10)
    if (ls_Version >= 0x10031)
      LS_R(c->familyName, 0x10)
    LS_R(&c->familyId, 2)
    LS_R(&c->crestPicture, 4)
    c->crestPicture += AI_CREST_PICTURE;
    LS_R(&c->familyGeneration, 1)
    LS_R(c->relatives, 0x20)
    if (ls_Version >= 0x10024)
      LS_R(&c->pregnancy, 4)
    LS_R(c->skills, 5)
    for (k = 0; k < AI_DESIRES; k++) {
      LS_R(&c->desires[k].growth, 4)
      LS_R(&c->desires[k].decay, 4)
      LS_R(&c->desires[k].value, 4)
    }
    LS_R(&c->professionTitle, 1)
    LS_R(&c->staffKind, 1)
    LS_R(&c->officeKind, 1)
    LS_R(&c->prevOffice, 1)
    LS_R(&c->appliedOffice, 1)
    LS_R(&c->secondOffice, 1)
    c->workplace = WORLD_REF_NONE; /* the building ids, resolved after the load */
    LS_R(&c->workplace, 4)
    c->residence = WORLD_REF_NONE;
    LS_R(&c->residence, 4)
    if (ls_Version >= 0x10020) {
      LS_R(&c->jobDays, 4)
    } else {
      LS_R(&c->jobDays, 2)
    }
    c->job = 0; /* the job id, resolved after the load */
    LS_R(&c->job, 4)
    LS_R(&c->jobKind, 1)
    LS_R(&c->portrait, 4)
    c->portrait += 0x639;
    LS_R(&c->apPerRoundShown, 4)
    if (ls_Version < 0x1003e)
      c->apPerRoundShown = 4;
    LS_R(&c->actionPoints, 4)
    LS_R(&c->goodsBought, 4)
    LS_R(&c->earnings, 4)
    LS_R(&c->kontorOwnDirection, 4)
    LS_R(&c->kontorOtherDirection, 4)
    LS_R(&c->inheritance, 4)
    LS_R(&c->donated, 4)
    LS_R(&c->collectionChance, 1)
    LS_R(&c->heldRounds, 1)
    LS_R(&c->workSet.flags, 4)
    LS_R(&c->workSet.budget, 4)
    LS_R(&c->workSet.prod, 4)
    LS_R(&c->workSet.target, 4)
    if (ls_Version >= 0x1005c) {
      LS_R(&c->roundDeeds, 4)
      LS_R(&c->standing, 4)
      LS_R(&c->elections, 2)
    } else {
      /* a city's (ls_LoadCity, a network game's city sent): its characters start without flags */
      unsigned int words;

      LS_R(&words, 4)
      if (ls_Version >= 0x10049)
        LS_R(&words, 4)
    }
    LS_R(&c->loyalty, 4)
    LS_R(c->worthHistory, 0x10)
    LS_R(&c->moneyDesireRate, 4)
    LS_R(&c->aiConduct, 4)
    LS_R(&c->goodsMask, 4)
    if (ls_Version >= 0x1002a)
      LS_R(&c->avatarId, 4)
    if (ls_Version >= 0x10021)
      LS_R(&c->weaponWear, 1)
    LS_R(&model, 4)
    if (ls_Version >= 0x10021)
      LS_R(c->ownName, 0x18)
    if (ls_Version >= 0x10036) {
      LS_R(&c->feudRival, 4)
      LS_R(&c->feudStartMemory, 1)
      LS_R(&c->feudStep, 1)
      LS_R(&c->feudLength, 1)
      LS_R(&c->warActionMask, 1)
      LS_R(&c->actionMask, 1)
    }
  }
  ai_LocalHuman = ai_PlayerId < AI_MAX_CHARS ? (int)ai_Chars[ai_PlayerId].netId : -1;
  return 1;
}
/* 0x51e750, reads one ch.c CHARACTER record from the save (allocated by ch_AllocAt from the id read first): its name
   (+8, 0x20 bytes), the group / script group (+0x2c / +0x30), the flag word +0x8c (bit 5 set when the flag byte read is
   1), the full name +0x170 (0x30) and the body name +0x130 (0x40), +0x38 (0x10), +0x48 (0xc), the texts +0x1a8 (from
   0x10013) and +0x1e8 (from 0x1005a), the flags &= 0xdffb, then the reference index read last goes to +0x12c (0x51e900
   turns it into a pointer). Returns the record */

/* what a loaded body's record held for its load alone, by the body's slot: its angles, its sit animation's name and
   its owner's id, then the owner (an AICHAR or an AIOBJ) */
typedef struct LSBODYLOAD {
  D3VECTOR rot;
  char sitAnim[0x40];
  void *owner;
} LSBODYLOAD;

static LSBODYLOAD ls_BodyLoads[CH_MAX];

struct CHARACTER *ls_ReadCharacter(VFSFILE *f) {
  int id;
  CHARACTER *c;
  LSBODYLOAD *l;
  D3VECTOR4 pos;
  char b;

  LS_R(&id, 4)
  c = ch_AllocAt(id);
  l = &ls_BodyLoads[c->id];
  memset(l, 0, sizeof(*l));
  LS_R(c->model, 0x20)
  LS_R(&c->group, 4)
  LS_R(&c->scriptGroup, 4)
  LS_R(&c->flags, 2)
  LS_R(c->modelStem, 0x30)
  LS_R(c->animSet, 0x40)
  LS_R(&pos, 0x10)
  c->loadPos = d3_ToWorldVec(&pos.v);
  LS_R(&l->rot, 0xc)
  LS_R(&b, 1)
  if (b == 1)
    ch_SetFlag(c, CH_HIDDEN, 1);
  LS_R(&id, 4)
  if (ls_Version >= 0x10013)
    LS_R(c->handObject, 0x40)
  if (ls_Version >= 0x1005a)
    LS_R(l->sitAnim, 0x40)
  l->owner = (void *)id;
  ch_Puppet(c)->flags = c->flags & CHP_FLAGS;
  c->flags &= ~(CH_PAUSED | CH_IDLE_ATTACHED | CHP_FLAGS);
  return c;
}
/* a move's scene universe by its building and room: the room's, the building's for its main room (or none) */
static int ls_RoomUniverse(int bldId, int room) {
  AIBLD *bld = gm_BuildQuery(1, 1, bldId);
  AIOBJ *part;

  if (bld == 0)
    return 0;
  part = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 1, room);
  return part != 0 && part->proto != ob_AUSSEN_RAUM ? init_ObjectSceneUniverse(part) : init_BuildingSceneUniverse(bld);
}

/* 0x51e900, reads what ls_WriteSceneRecords writes: two lists of scene characters (ls_ReadCharacter; the owner id of
   the first turned back into its AICHAR with gm_FindChar, of the second into its AIOBJ with gm_Query), then for every
   scene character of ch_List: the universe of its building / object (group / scriptGroup) is selected, its mesh name
   "%s_%s" (fullname, body; "hozfaeller" is a misspelling in the data, made "holzfaeller_%s") is looked up as
   "*%s.bgf" and, when missing, taken from the owner's name record (gm_CharNameRecord, cut at its last '_'), the mesh
   is made (ch_CreateMesh), the ids go back into group / scriptGroup, the hand object and sit animation are set, and
   the body is hooked up with its owner: a character (ai_Chars) gets "sp_<netId>", the owner and pick id on the body
   and the hand object of its good (cm_UpdateHandObject); an object gets "sp_<objId>" and, for the carts 0x134 /
   0x135 / 0x136, a cart model "ob_KARREN_klein / mittel / GROSS" with the texture set of its keeper; hidden
   characters stay hidden. Then the action records of ch_Queue (0x300, from version 0x10044 0x500, from 0x10058 2000)
   and their links:
   the character, prev / next and the function of the action type; an action without prev becomes its character's
   queue head ("invalid stockptr" without one), '3' actions get their scene universe (0x39 the one of its '3'; the
   port's: a gate's 0x34 by its building and room too),
   walks are reset; an action with a broken link ("invalid next or prev-action pointer") is unlinked and cleared.
   Returns 1, 0 when a read fails. */

int ls_ReadSceneRecords(VFSFILE *f) {
  int n, i, j, saved, uni;
  CHARACTER *ch;
  AIBLD *bld;
  AIOBJ *part;
  char *u;
  AICHAR *c;
  AIOBJ *o;
  AICHAR *keeper;
  D3OBJECT *cart;
  unsigned char colour;
  unsigned char type;
  unsigned char old[0x140]; /* an action's data in the earlier layout, past its body */
  CHACTION *a, *w;
  static int bodyIdx[CH_QUEUE], prevIdx[CH_QUEUE], nextIdx[CH_QUEUE];
  int linked;
  char buf[0x80], file[0x104], path[0x104];

  n = 0;
  saved = d3_CurrentScene;
  LS_R(&n, 4)
  for (i = 0; i < n; i++) {
    ch = ls_ReadCharacter(f);
    ls_BodyLoads[ch->id].owner = gm_FindChar((int)ls_BodyLoads[ch->id].owner);
  }
  LS_R(&n, 4)
  for (i = 0; i < n; i++) {
    ch = ls_ReadCharacter(f);
    ls_BodyLoads[ch->id].owner = gm_Query(0, 2, 7, 1, (int)ls_BodyLoads[ch->id].owner);
  }
  for (i = 0; i < CH_MAX; i++) {
    ch = ch_List[i];
    if (ch != 0) {
      part = 0;
      bld = gm_BuildQuery(1, 1, ch->group);
      if (bld != 0) {
        part = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 1, ch->scriptGroup);
        if (part != 0 && part->proto != ob_AUSSEN_RAUM)
          uni = init_ObjectSceneUniverse(part);
        else
          uni = init_BuildingSceneUniverse(bld);
      } else {
        uni = 0;
      }
      d3if_SelectScene(uni, 1);
      sprintf(buf, "%s_%s", ch->modelStem, ch->animSet);
      if (strstr(buf, "hozfaeller") != 0)
        sprintf(buf, "holzfaeller_%s", ch->animSet);
      sprintf(file, "*%s.bgf", buf);
      strupr(file);
      if (vfs_GetPath(file, vfs_Root, vfs_Root, path) == 0) {
        c = ls_BodyLoads[i].owner;
        c->ownName[0] = 0;
        strcpy(ch->modelStem, gm_CharNameRecord(c->id)->name);
        u = strrchr(ch->modelStem, '_');
        if (u != 0) {
          strcpy(ch->animSet, u + 1);
          *u = 0;
        }
        sprintf(buf, "%s_%s", ch->modelStem, ch->animSet);
      }
      ch_CreateMesh(ch, buf, d3_WorldVec(&ch->loadPos));
      if (bld != 0)
        ch->group = bld->id;
      if (part != 0)
        ch->scriptGroup = part->objId;
      if (CH_OBJ(ch) == 0)
        continue;
      if (ch->handObject[0] != 0)
        ch_SetHandObject(ch, 2, ch->handObject);
      if (ls_BodyLoads[i].sitAnim[0] != 0) {
        u = strrchr(ls_BodyLoads[i].sitAnim, '_');
        if (u != 0)
          *u = 0;
        ch_SetSitAnim(ch, ls_BodyLoads[i].sitAnim);
      }
      c = ls_BodyLoads[i].owner;
      if (c != 0 && c >= &ai_Chars[0] && c < &ai_Chars[768]) {
        d3_SetObjectRot(CH_OBJ(ch), &ls_BodyLoads[i].rot);
        ch_TakePlace(ch);
        sprintf(CH_OBJ(ch)->name, "sp_%i", c->netId);
        CH_OBJ(ch)->owner = c;
        CH_OBJ(ch)->pickId = c->id | 0x3000000;
        AI_SCENE(c) = ch;
        if (c->job != 0)
          c->jobKind = he_JobKind(c->job);
        cm_UpdateHandObject(c);
      } else if (c != 0) {
        o = (AIOBJ *)c;
        init_HookObject(CH_OBJ(ch), o, 1);
        sprintf(CH_OBJ(ch)->name, "sp_%i", o->objId);
        AI_OBJ_VIEW(o)->sceneObj = ch;
        if (o->proto == ob_KARREN)
          cart = d3_CreateObject(0, d3_WorldVec(&ch->loadPos), &ls_BodyLoads[i].rot, "ob_KARREN_klein");
        else if (o->proto == ob_KARREN_MITTEL)
          cart = d3_CreateObject(0, d3_WorldVec(&ch->loadPos), &ls_BodyLoads[i].rot, "ob_KARREN_mittel");
        else if (o->proto == ob_KARREN_GROSS)
          cart = d3_CreateObject(0, d3_WorldVec(&ch->loadPos), &ls_BodyLoads[i].rot, "ob_KARREN_GROSS");
        else
          cart = 0;
        if (cart != 0) {
          keeper = gm_ObjectOwnerChar(o);
          if (keeper != 0 && keeper->crestPicture != 0 &&
              (keeper->kind == AICHAR_COMPUTER || ai_IsHuman(keeper)))
            colour = (unsigned char)keeper->crestPicture + 'g';
          else
            colour = 0;
          d3if_SelectTextureSet(cart, cart->info, colour, 1);
          ch_AttachTransport(ch, cart);
          cart->mask = 1;
          init_HookObject(cart, o, 1);
        }
      }
      if (ch_Flag(ch, CH_HIDDEN))
        ch_SetVisible(ch, 0);
    }
  }
  d3if_SelectScene(saved, 1);
  i = 0;
  ch_Queue[0].inUse = 0;
  if (ls_Version < 0x10044)
    n = 0x300;
  else
    n = ls_Version < 0x10058 ? 0x500 : CH_QUEUE;
  for (j = 0; j < CH_QUEUE; j++)
    ch_DropWalkPath(&ch_Queue[j]);
  memset(bodyIdx, 0, sizeof bodyIdx);
  memset(prevIdx, 0, sizeof prevIdx);
  memset(nextIdx, 0, sizeof nextIdx);
  do {
    a = &ch_Queue[i];
    memset(a, 0, sizeof(CHACTION));
    LS_R(&type, 1)
    a->type = type;
    LS_R(&a->count, 4)
    LS_R(&bodyIdx[i], 4)
    if (ls_Version < 0x1005b) {
      /* the earlier layout: a city's records, all free, load; a save's running actions are refused */
      if (type != 0) {
        netsum_Trace("load: a save of version 0x%x holds actions of the earlier layout", ls_Version);
        return 0;
      }
      LS_R(&old, sizeof(old))
    } else if (type != 0) {
      LS_R(a->animName, sizeof(a->animName))
      LS_ACTION_FIELDS(LS_R, a)
    }
    LS_R(&a->stop, 1)
    LS_R(&prevIdx[i], 4)
    LS_R(&nextIdx[i], 4)
    i++;
  } while (i < n);
  i = 0;
  do {
    a = &ch_Queue[i];
    linked = 0;
    if (a->type != 0) {
      ch_SetActBody(a, ch_List[bodyIdx[i]]);
      if (ch_ActBody(a) == 0) {
        memset(a, 0, sizeof(CHACTION));
        i++;
        continue;
      }
      ch_SetActPrev(a, ls_ActionAt(prevIdx[i]));
      ch_SetActNext(a, ls_ActionAt(nextIdx[i]));
      linked = 1;
      a->inUse = 1;
      a->count = 0;
      if (ch_ActPrev(a) == 0) {
        if (ch_ActBody(a) != 0) {
          if (CH_ACTIONS(ch_ActBody(a)) != 0)
            ch_ClearActions(ch_ActBody(a));
          ch_SetHead(ch_ActBody(a), a);
        } else {
          sprintf(path,
                  "ls_LoadCharacter(): invalid stockptr for action-type:%i "
                  "(character perhaps created by script!)",
                  a->type);
          a->type = 0;
        }
      }
      if (a->type == '3') {
        a->move.scene = ch_SceneKey(ls_RoomUniverse(a->move.group, a->move.scriptGroup));
      } else if (a->type == 0x34) {
        /* the port's: ch_UseGate's callers (cm.c) give it the scene of its building and room */
        a->gate.scene = ch_SceneKey(ls_RoomUniverse(a->gate.group, a->gate.scriptGroup));
      } else if (a->type == 0x39) {
        /* the port's: its scene is its '3''s before it (cm.c cm_ExChrGotoBuilding), else the one its body is in
           (cm_ExChrWalkToDummy), whose universe the writer cleared */
        for (w = ch_ActPrev(a); w != 0 && w->type != '3'; w = ch_ActPrev(w))
          ;
        a->walkToDummy.scene = w != 0 ? w->move.scene : ch_SceneKey(d3t_SceneIndex(ch_Scene(ch_ActBody(a))));
      } else if (a->type == '-' || a->type == 0x3a) {
        /* the port's: the walk on cells too, whose path the writer cleared as well */
        a->walk.retryAt = -1;
      }
    }
    /* the original tested the saved indices after the links took their place: only a record left unlinked still held
       them */
    if (!linked && (prevIdx[i] == -1 || nextIdx[i] == -1)) {
      sprintf(file,
              "ls_LoadCharacter(): invalid next or prev-action pointer for "
              "action-type:%i",
              a->type);
      ch_SetActPrev(a, 0);
      ch_SetActNext(a, 0);
      for (j = 0; j < CH_QUEUE; j++) {
        if (ch_ActNext(&ch_Queue[j]) == a)
          ch_SetActNext(&ch_Queue[j], 0);
        if (ch_ActPrev(&ch_Queue[j]) == a)
          ch_SetActPrev(&ch_Queue[j], 0);
      }
      memset(a, 0, sizeof(CHACTION));
    }
    i++;
  } while (i < CH_QUEUE);
  return 1;
}
/* 0x51f080, reads what ls_WritePlayerSlots writes: the record count of the town markets (from version 0x10048, else
   0x3e), the five markets of gm_Markets (four header words, then that many goods records with the fields +0 (2
   bytes), +4, +8, +0xc, +0x20, +0x24, +0x30, +0x34, +0x38, +0x3c (2 bytes), +0x2c), then the four town slots of
   ai_Towns field by field (the map offset +0x2ec from version 0x10037); a market's splendour and its factor, a
   goods record's +0xc and a town's fields that nothing reads are skipped (LS_TOWN_GAP_*), the yearly inhabitants go
   to gm_TownInhabitants. Finally the town text of the first
   slot ("_STADTAUSWAHL_<name>_INFO+0", upper case, txt_FindKey) is copied to its +0x20, the slot's own name when
   there is none. Returns 1, 0 when a read fails. */

int ls_ReadPlayerSlots(VFSFILE *f) {
  char skip[LS_TOWN_GAP_REST];
  int n;
  int b, j, k;
  GMMARKET *blk;
  GMTOWN *t;
  char buf[0x100];

  n = 0x3e;
  if (ls_Version >= 0x10048)
    LS_R(&n, 4)
  for (b = 0; b < 5; b++) {
    blk = &gm_Markets[b];
    LS_R(&blk->inhabitants, 4)
    LS_R(&blk->inhabitantsFactor, 4)
    LS_R(skip, 8)
    for (j = 0; j < n; j++) {
      GMSTOCK *s = &blk->goods[j];

      LS_R(&s->item, 2)
      LS_R(&s->traded, 4)
      LS_R(&s->rate, 4)
      LS_R(skip, 4)
      LS_R(&s->demand, 4)
      LS_R(&s->currentDemand, 4)
      LS_R(&s->baseStock, 4)
      LS_R(&s->stock, 4)
      LS_R(&s->price, 4)
      LS_R(&s->marketKind, 2)
      LS_R(&s->demandCarry, 4)
    }
  }
  for (b = 0; b < 4; b++) {
    t = &ai_Towns[b];
    LS_R(t->name, sizeof(t->name))
    LS_R(&t->mapX, 4)
    LS_R(&t->mapY, 4)
    LS_R(&t->maxPlayers, 1)
    LS_R(skip, LS_TOWN_GAP_HISTORY)
    LS_R(&t->moneyGood, 2)
    LS_R(skip, LS_TOWN_GAP_LAND)
    LS_R(gm_TownInhabitants[b], sizeof(gm_TownInhabitants[b]))
    LS_R(skip, LS_TOWN_GAP_SPLENDOUR)
    for (j = 0; j < 4; j++)
      LS_R(&t->rainChance[j], 4)
    for (j = 0; j < 4; j++)
      LS_R(&t->snowChance[j], 4)
    LS_R(skip, LS_TOWN_GAP_REST)
    if (ls_Version >= 0x10037) {
      LS_R(&t->mapOffsetX, 4)
      LS_R(&t->mapOffsetY, 4)
    }
  }
  sprintf(buf, "_STADTAUSWAHL_%s_INFO+0", ai_Towns[0].name);
  strupr(buf);
  k = txt_FindKey(buf);
  if (k != -1)
    strcpy(ai_Towns[0].townName, txt_Ptrs[k]);
  else
    strcpy(ai_Towns[0].townName, ai_Towns[0].name);
  return 1;
}
/* 0x51f650, reads the two relation maps ai_Opinions / ai_OpinionMemory (n x n bytes, a row of 0x300: n = 0x100
   below 0x1003a, 0x100 below 0x10042 else 0x300; the second map from 0x10036). Returns 1 */

int ls_ReadRelations(VFSFILE *f) {
  int n, i, j;

  if (ls_Version < 0x1003a)
    n = 0x100;
  else if (ls_Version < 0x10042)
    n = 0x200;
  else
    n = 0x300;
  for (i = 0; i < n; i++)
    for (j = 0; j < n; j++)
      LS_R(&ai_Opinions[i][j], 1)
  if (ls_Version >= 0x10036) {
    for (i = 0; i < n; i++)
      for (j = 0; j < n; j++)
        LS_R(&ai_OpinionMemory[i][j], 1)
  }
  return 1;
}
/* 0x51f720, reads what ls_WriteStatistics writes: the ten words of ord_StatisticsInfo, ord_RatingRate, the
   statistics clock (a word, a short and two words), ai_RatingBase, ai_Rating, the nine words of ord_MessageRecord,
   the 16 records of five words of ord_StatisticsHistory_arr, the five 0x44-byte rows of gm_IncomeHistory and the
   8 x 8 cells of ai_Grid (nearGuilt, guilt, objects; the original's equipment average skipped). Returns 1, 0 when a
   read fails. */

int ls_ReadStatistics(VFSFILE *f) {
  int equipment;
  int i, j;

  LS_R(&ord_StatisticsInfo.col[0], 4)
  LS_R(&ord_StatisticsInfo.col[1], 4)
  LS_R(&ord_StatisticsInfo.col[2], 4)
  LS_R(&ord_StatisticsInfo.col[3], 4)
  LS_R(&ord_StatisticsInfo.chars, 4)
  LS_R(&ord_StatisticsInfo.rating, 4)
  LS_R(&ord_StatisticsInfo.base, 4)
  LS_R(&ord_StatisticsInfo.sumC, 4)
  LS_R(&ord_StatisticsInfo.sumA, 4)
  LS_R(&ord_StatisticsInfo.score, 4)
  LS_R(&ord_RatingRate, 4)
  LS_R(&ord_StatisticsClockRec.year, 4)
  LS_R(&ord_StatisticsClockRec.hour, 2)
  LS_R(&ord_StatisticsClockRec.min, 4)
  LS_R(&ord_StatisticsClockRec.sec, 4)
  LS_R(&ai_RatingBase, 4)
  LS_R(&ai_Rating, 4)
  LS_R(&ord_MessageRecord.enabled, 4)
  LS_R(&ord_MessageRecord.count, 4)
  LS_R(&ord_MessageRecord.time, 4)
  LS_R(&ord_MessageRecord.base, 4)
  LS_R(&ord_MessageRecord.scale, 4)
  LS_R(&ord_MessageRecord.value, 4)
  LS_R(&ord_MessageRecord.limit, 4)
  LS_R(&ord_MessageRecord.phase, 4)
  LS_R(&ord_MessageRecord.stage, 4)
  for (i = 0; i < 16; i++) {
    LS_R(&ord_StatisticsHistory_arr[i].noFirst, 4)
    LS_R(&ord_StatisticsHistory_arr[i].combined, 4)
    LS_R(&ord_StatisticsHistory_arr[i].noSecond, 4)
    LS_R(&ord_StatisticsHistory_arr[i].score, 4)
    LS_R(&ord_StatisticsHistory_arr[i].base, 4)
  }
  LS_R(gm_IncomeHistory[0], 0x44)
  LS_R(gm_IncomeHistory[1], 0x44)
  LS_R(gm_IncomeHistory[2], 0x44)
  LS_R(gm_IncomeHistory[3], 0x44)
  LS_R(gm_IncomeHistory[4], 0x44)
  for (i = 0; i < 8; i++) {
    for (j = 0; j < 8; j++) {
      LS_R(&ai_Grid[i][j].nearGuilt, 2)
      LS_R(&ai_Grid[i][j].guilt, 2)
      LS_R(&ai_Grid[i][j].objects, 1)
      LS_R(&equipment, 4)
    }
  }
  return 1;
}
/* 0x51fb80, the save game's reader of the avatar table: forwards to gv_ReadAvatars (0x4ed270) */

int ls_ReadAvatars(void *f) { return gv_ReadAvatars(f); }
/* 0x51fb90, the load game step that reads the event tables (the counterpart of ls_WriteEventTables): the count
   and then each of the n used HEEVENT records of he_Evts (kind, id, chr, netId, from, the 12 words, the three
   clocks, stage, opts, the eight ids from version 0x1002f, the text's size and buffer (mem_Alloc "messagebox")
   or 0, and the kind-specific block +0xac: the kind 0xc gets a 0x58-byte "f3_alwin_t:d" record at +0xbc, the
   kind 0xd -1 in it and, for stage 6, the byte +0xd0 = 0); the records flagged 8 go to he_QuickList; then the
   used gm_CarryRecords records and the used he_ApEvents (roundsLeft, chr, apIncome, cost and name). Returns 1, 0 when a
   read fails. The port's: the kind 0xc gets no record, which nothing read */

/* one record of the event table into a free record of its kind's pool (he.c he_FreeRecord), dropped when that is
   full: listed in he_QuickList when flagged 8, counted */
static int ls_ReadEvent(VFSFILE *f, int size2) {
  static HEEVENT read;
  HEEVENT *rec = &read;
  HEEVENTTEXT text = {0, 0};
  char *tb;

  memset(&read, 0, sizeof(read));

  LS_R(&rec->kind, 1)
  LS_R(&rec->id, 4)
  LS_R(&rec->charId, 2)
  LS_R(&rec->charNetId, 4)
  LS_R(&rec->fromId, 4)
  LS_R(rec->words, 0x30)
  LS_R(&rec->start, 0xe)
  LS_R(&rec->end, 0xe)
  LS_R(&rec->workClock, 0xe)
  LS_R(&rec->stage, 4)
  LS_R(&rec->opts, 1)
  if (ls_Version >= 0x1002f) {
    int i;

    for (i = 0; i < 8; i++)
      LS_R(&rec->ids[i], 4)
  }
  LS_R(&text.size, 4)
  if (text.size != 0) {
    tb = (char *)mem_Alloc(0x400, "messagebox");
    text.text = tb;
    if (ls_Read(tb, text.size, 1, f) == 0)
      return 0;
  }
  if (rec->kind == HE_GEBAEUDE_BAUEN) {
    LS_R(&rec->cart, size2)
    if (rec->stage == 6)
      rec->construction.placing = 0;
    /* the port's: the scripts are not saved, and the shared ones' ids count anew in each game (evt.c
       evt_Share), so the saved id could name another script, which the construction's end then stopped; none
       playing, the next stage starts the builders' script again, which the original's stale id kept away */
    rec->construction.script = -1;
  } else if (rec->kind == HE_BARDE) {
    LS_R(&rec->cart, size2)
    rec->bard.script = -1; /* the port's: as the construction's */
  } else {
    LS_R(&rec->cart, size2)
  }
  rec = he_FreeRecord(read.kind);
  if (rec == 0) {
    if (text.text != 0)
      mem_Free(text.text);
    return 1;
  }
  read.generation = rec->generation;
  *rec = read;
  *he_Text(rec) = text;
  if ((rec->opts & 8) != 0) {
    he_QuickList[he_QuickTop] = rec;
    he_QuickTop++;
  }
  he_EventCnt++;
  return 1;
}
/* the message boxes of the local trailer (ls_WriteLocal) behind the records read */
static int ls_ReadLocalBoxes(void) {
  VFSFILE *f;
  int i, ok = 1;

  if (!ls_HasLocal || ls_Local.boxes <= 0)
    return 1;
  f = vfs_MemOpen((unsigned char *)ls_LocalBoxes, ls_LocalBoxesSize, "rn");
  if (f == 0)
    return 0;
  for (i = 0; i < ls_Local.boxes && ok; i++)
    ok = ls_ReadEvent(f, 0xa0);
  vfs_fclose(f);
  return ok;
}

int ls_ReadEventTables(VFSFILE *f) {
  int n, size2, i;

  he_FreeEvents();
  LS_R(&n, 4)
  LS_R(&size2, 4)
  he_EventTop = 0;
  he_QuickTop = 0;
  he_EventCnt = 0;
  for (i = 0; i < n; i++)
    if (ls_ReadEvent(f, size2) == 0)
      return 0;
  if (ls_ReadLocalBoxes() == 0)
    return 0;
  LS_R(&n, 4)
  for (i = 0; i < n; i++) {
    gm_CarryRecords[i].ref = 0;
    LS_R(&gm_CarryRecords[i].refId, 4)
    LS_R(&gm_CarryRecords[i].ttl, 1)
    LS_R(&gm_CarryRecords[i].hasValue, 4)
    LS_R(&gm_CarryRecords[i].owner, 4)
    LS_R(&gm_CarryRecords[i].value, 4)
    LS_R(&gm_CarryRecords[i].spec, 0xe)
    LS_R(gm_CarryRecords[i].data, 0x80)
  }
  LS_R(&n, 4)
  for (i = 0; i < n; i++) {
    LS_R(&he_ApEvents[i].roundsLeft, 1)
    LS_R(&he_ApEvents[i].chr, 4)
    LS_R(&he_ApEvents[i].apIncome, 4)
    LS_R(&he_ApEvents[i].cost, 4)
    LS_R(he_ApEvents[i].name, 0x40)
  }
  return 1;
}
/* 0x520000, reads the scene party records (cm_Parties_arr) from the save file f, the counterpart of ls_WriteParties:
   the count, then per record the id, kind, targetId, flags, used, the 16 member netIds (16 words of the old 0x40 bytes
   below version 0x10059), the offer kind, the 0x98-byte kind payload (+0x7c), the clock (the game clock plus i + 1
   hours below version 0x1003f) and the host (-1 below 0x10040). Returns 1 */

int ls_ReadParties(VFSFILE *f) {
  int tmp[0x400];
  int k;
  int n, i;
  CMPARTY *r;

  LS_R(&n, 4)
  r = cm_Parties_arr;
  for (i = 0; i < n; i++, r++) {
    LS_R(&r->id, 4)
    LS_R(&r->kind, 1)
    LS_R(&r->targetId, 4)
    LS_R(&r->flags, 1)
    LS_R(&r->used, 1)
    if (ls_Version >= 0x10059) {
      if (ls_Read(r->members, sizeof(int), 0x10, f) == 0)
        return 0;
    } else {
      if (ls_Read(tmp, 0x40, 0x10, f) == 0)
        return 0;
      for (k = 0; k < 16; k++)
        r->members[k] = tmp[k];
    }
    LS_R(&r->offerKind, 1)
    LS_R(&r->eventId, 0x98)
    if (ls_Version >= 0x1003f) {
      LS_R(&r->time, 0xe)
    } else {
      memcpy(&r->time, &ai_Clock, sizeof(r->time));
      gm_AddTime(&r->time, i + 1, 0, 0);
    }
    if (ls_Version >= 0x10040) {
      LS_R(&r->host, 4)
    } else {
      r->host = -1;
    }
  }
  return 1;
}
/* 0x520200, reads the history (hst.c) part of a save game, the counterpart of ls_WriteHistory 0x51c450: the texts-on
   byte hst_TextsOn (then hst_LoadPlayerTexts resets the lists and opens the player's texts), the offset of the current
   text (hst_TextCurrent from hst_TextFirst), the place of a key list's entry and the 0x10 bytes of its key (skipped: no
   key list is ever filled, hst.c ai_CommandComments) and the four lists hst_Lists (used flag and eight id/value pairs
   each). Returns 1, 0 when a read fails. */

int ls_ReadHistory(VFSFILE *f) {
  int n, i, j;
  char key;

  LS_R(&hst_TextsOn, 1)
  hst_LoadPlayerTexts();
  LS_R(&n, 4)
  hst_TextCurrent = hst_TextFirst + n;
  LS_R(&n, 4)
  for (i = 0; i < 0x10; i++)
    LS_R(&key, 1)
  for (i = 0; i < 4; i++) {
    LS_R(&hst_Lists[i].inUse, 4)
    for (j = 0; j < 8; j++) {
      LS_R(&hst_Lists[i].slots[j].id, 4)
      LS_R(&hst_Lists[i].slots[j].token, 4)
    }
  }
  return 1;
}
#define LS_MSG_SET(dst, idx, table)                                            \
  if ((int)(idx) == -1)                                                        \
    (dst) = 0;                                                                 \
  else                                                                         \
    (dst) = &(table)[(                                                         \
        int)(idx)]; /* a saved record index back to its record (-1: none) */
typedef char ls_ApNameFits[CMSYS_AP_NAME * sizeof(int) + sizeof(he_ApEvents[0].name) <= CMSYS_ARGS * sizeof(int) ? 1
                                                                                                         : -1];

/* the port's: an older save's queues may hold a CMSYS_AP_EVENT, received or still to send, whose arrival registered
   its AP event. That arrival does nothing now (every AP event is registered in place), so the load registers it, on
   the machine whose save holds it */
static void ls_TakeQueuedApEvents(void) {
  G17MSG *queue[2], *m;
  char name[sizeof(he_ApEvents[0].name)];
  int i;

  queue[0] = cm_FifoRecv;
  queue[1] = cm_SendFifo_ptr;
  for (i = 0; i < 2; i++)
    for (m = queue[i]; m != 0; m = m->next)
      if (m->type == CMMSG_SYS && m->sys.kind == CMSYS_AP_EVENT) {
        memcpy(name, &m->sys.arg[CMSYS_AP_NAME], sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;
        he_AddApEvent(m->sys.arg[CMSYS_AP_KEY], name, m->sys.arg[CMSYS_AP_INCOME], m->sys.arg[CMSYS_AP_COST]);
        netsum_Trace("ls: a queued AP event of %d registered", m->sys.arg[CMSYS_AP_KEY]);
      }
}
/* 0x520310, reads cm's message queues, the counterpart of ls_WriteMessageQueues 0x51c560: the 0x2000 records of
   cm_RecvPool and the heads cm_RecvQueue / cm_RecvFree, then (all 0x8000 cm_SendStates reset first: free, idx -1, value
   0) the records of cm_SendRing (0x2000 of them before version 0x1003c, 0x8000 from it) and its head cm_SendQueue,
   cm_LastSeq, as many states of cm_SendStates, the group bounds cm_GroupFirstSeq / cm_GroupEndSeq and the three ids
   cm_LastCharId / cm_LastBuildingId / cm_LastObjectId. The records' prev / next and the heads are saved as record
   indices (-1 for none) and turned back into pointers. Returns 1, 0 when a read fails. */

static int ls_SkipMessageQueues(VFSFILE *f) {
  G17MSG m;
  G17STAT st;
  int i, n;

  for (i = 0; i < 0x2000 + 2; i++)
    LS_R(&m, i < 0x2000 ? sizeof(G17MSG) : 4)
  n = ls_Version >= 0x1003c ? 0x8000 : 0x2000;
  for (i = 0; i < n + 2; i++)
    LS_R(&m, i < n ? sizeof(G17MSG) : 4)
  for (i = 0; i < n; i++)
    LS_R(&st, sizeof(G17STAT))
  LS_R(&n, 4)
  LS_R(&n, 4)
  LS_R(&cm_LastCharId, 4)
  LS_R(&cm_LastBuildingId, 4)
  LS_R(&cm_LastObjectId, 4)
  return 1;
}

int ls_ReadMessageQueues(VFSFILE *f) {
  int i, n;

  if (ls_InSession)
    return ls_SkipMessageQueues(f);
  for (i = 0; i < 0x2000; i++) {
    LS_R(&cm_RxPoolArr[i], sizeof(G17MSG))
    LS_MSG_SET(cm_RxPoolArr[i].prev, cm_RxPoolArr[i].prevIdx, cm_RxPoolArr)
    LS_MSG_SET(cm_RxPoolArr[i].next, cm_RxPoolArr[i].nextIdx, cm_RxPoolArr)
  }
  LS_R(&n, 4)
  LS_MSG_SET(cm_FifoRecv, n, cm_RxPoolArr)
  LS_R(&n, 4)
  LS_MSG_SET(cm_FreeRecv, n, cm_RxPoolArr)
  n = ls_Version >= 0x1003c ? 0x8000 : 0x2000;
  for (i = 0; i < 0x8000; i++) {
    cm_TxStates_tbl[i].value = 0;
    cm_TxStates_tbl[i].idx = -1;
    cm_TxStates_tbl[i].state = CM_SLOT_DONE;
  }
  for (i = 0; i < n; i++) {
    LS_R(&cm_SendRing[i], sizeof(G17MSG))
    LS_MSG_SET(cm_SendRing[i].prev, cm_SendRing[i].prevIdx, cm_SendRing)
    LS_MSG_SET(cm_SendRing[i].next, cm_SendRing[i].nextIdx, cm_SendRing)
  }
  LS_R(&n, 4)
  LS_MSG_SET(cm_SendFifo_ptr, n, cm_SendRing)
  LS_R(&cm_TailSeqNo, 4)
  n = ls_Version >= 0x1003c ? 0x8000 : 0x2000;
  for (i = 0; i < n; i++)
    LS_R(&cm_TxStates_tbl[i], sizeof(G17STAT))
  LS_R(&cm_FirstSeqGroup, 4)
  LS_R(&cm_GroupEndSeqNo, 4)
  cm_LastCharId = 0;
  LS_R(&cm_LastCharId, 4)
  LS_R(&cm_LastBuildingId, 4)
  LS_R(&cm_LastObjectId, 4)
  ls_TakeQueuedApEvents();
  return 1;
}
/* 0x5205f0, the reader of the weather environment ls_WriteEnvironment writes: the winter-weather flag
   sv_WinterWx_idx and the 24 hours' clouds, storm, windX and windY of sv_Weather; from version 0x10050 also the
   wind table (ai_LoadWind) and the effects (gv_ReadEffects). Returns 1, or 0 when a read fails */

int ls_ReadEnvironment(VFSFILE *f) {
  int i;

  if (ls_Read(&sv_WinterWx_idx, sizeof(sv_WinterWx_idx), 1, f) == 0)
    return 0;
  for (i = 0; i < 24; i++) {
    LS_R(&sv_Weather.clouds[i], 4)
    LS_R(&sv_Weather.storm[i], 4)
    LS_R((int *)&sv_Weather.windX[i], 4)
    LS_R((int *)&sv_Weather.windY[i], 4)
  }
  if (ls_Version >= 0x10050 && ai_LoadWind(f) != 0 &&
      gv_ReadEffects(f, ls_Version) != 0)
    return 1;
  return 0;
}
/* 0x5206b0, the fix-up after a load, the counterpart of ls_RefsToIds 0x519a00 before a save: it turns the loaded ids
   back into pointers: the town's character (ai_TownChar = gm_FindChar, 0 = fail), the market building (ai_MarketRef, by
   gm_BuildQuery (1, 5, 10)), the eight kind 0xb characters (ai_KindBChars, from version 0x10017), the reference fields
   of the used ai_Chars records (bld / residence by gm_FindById, job by he_FindEvent, model cleared), the objects of
   ai_Objects (an object with an owner is appended to the owner's list: AIBLD.objList, AIOBJ.list or AICHAR.inventory,
   linked by AIOBJ.next; a cart of goods type 0x1d loses its job), the events of he_Evts in scene 0 (the kinds 0x29 0x2d
   0x2f 0x11 0x25 5 10 0x26 or those in the event bar re-run their handler he_aRunHandlers[kind] with ai_GameState = 2
   and the stage cleared, the stage put back after; the kinds 0xd / 0xf / 0x78 / 0x76 / 0x14 get their own fixes), the
   events of the carried-goods records gm_CarryRecords and the values of cm_TxStates_tbl by kind (1 gm_FindChar, 3
   gm_FindObjectInst, 2 gm_FindBuildingById, 9 cm_PartyById); it closes with gm_ResetStock. Returns 1, 0 when the town's
   character is gone */

int ls_FixupAfterLoad(void) {
  int i, k, saved, v;
  AICHAR *c;
  AIBLD *bld;
  AIOBJ *o, *last;
  HEEVENT *j;

  ai_TownChar = gm_FindChar((int)ai_TownChar);
  if (ai_TownChar == 0)
    return 0;
  ai_MarketRef = ai_BuildingRef(gm_BuildQuery(1, 5, gt_MARKTPLATZ));
  if (ls_Version >= 0x10017) {
    for (i = 0; i < 8; i++)
      ai_KindBChars[i] = gm_FindChar((int)ai_KindBChars[i]);
  }
  for (i = 0; i < 768; i++) {
    c = &ai_Chars[i];
    if (c->id != 0xffff) {
      if ((int)c->workplace == -1) {
        c->workplace = WORLD_REF_NONE;
      } else {
        gm_FindById(&bld, 0, 0, (int)c->workplace);
        c->workplace = ai_BuildingRef(bld);
      }
      if ((int)c->residence == -1) {
        c->residence = WORLD_REF_NONE;
      } else {
        gm_FindById(&bld, 0, 0, (int)c->residence);
        c->residence = ai_BuildingRef(bld);
      }
      if ((int)c->job == -1)
        c->job = 0;
      else
        c->job = he_EventRef(he_FindEvent(1, 1, (int)c->job));
      AI_SCENE(c) = 0;
    }
  }
  for (i = 0; i < f3gm_ObjectCount; i++) {
    AIBLD *
        bld; /* what gm_FindById finds for an id: a building, an object or a character */
    AIOBJ *obj;
    AICHAR *chr;

    o = &ai_Objects[i];
    if (ai_ObjProtos[o->proto].type == 0x1d)
      o->cart.job = 0;
    if (o->heldBy != -1 && gm_FindById(&bld, &obj, &chr, o->heldBy) != 0) {
      if (bld != 0) {
        if (AI_BLD_OBJECTS(bld) == 0) {
          AI_BLD_OBJECTS(bld) = o;
        } else {
          for (last = AI_BLD_OBJECTS(bld); AI_OBJ_LINKS(last)->next != 0; last = AI_OBJ_LINKS(last)->next)
            ;
          AI_OBJ_LINKS(last)->next = o;
        }
      } else if (obj != 0) {
        if (AI_OBJ_LINKS(obj)->list == 0) {
          AI_OBJ_LINKS(obj)->list = o;
        } else {
          for (last = AI_OBJ_LINKS(obj)->list; AI_OBJ_LINKS(last)->next != 0; last = AI_OBJ_LINKS(last)->next)
            ;
          AI_OBJ_LINKS(last)->next = o;
        }
      } else {
        if (AI_CHAR_OBJECTS(chr) == 0) {
          AI_CHAR_OBJECTS(chr) = o;
        } else {
          for (last = AI_CHAR_OBJECTS(chr); AI_OBJ_LINKS(last)->next != 0; last = AI_OBJ_LINKS(last)->next)
            ;
          AI_OBJ_LINKS(last)->next = o;
        }
      }
    }
  }
  saved = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 0);
  for (k = 0; k < HE_ALL_EVENTS; k++) {
    j = he_EventAt((unsigned)k);
    if (j->kind == 0)
      continue;
    if (j->kind == HE_STAMMTISCH_MSG || j->kind == HE_DROHEN_MSG || j->kind == HE_ANSCHWAERZEN_MSG ||
        j->kind == HE_MESSAGEBOX || j->kind == HE_MEISTER_PRUEFUNG_MSG || j->kind == HE_PRODUKTION_FERTIG_MSG ||
        j->kind == HE_NEUE_VORKOMMEN_SUCHEN_MSG ||
        j->kind == HE_MEISTER_BESTANDEN || (j->opts & 8) != 0) {
      v = j->stage;
      /* the port's: a shared kind's record is no window's: its run is the events' region's, its question's window
         opens per frame (he.c he_RunQuestionWindow) */
      if (v != 0 && !he_KindShared(j->kind)) {
        j->stage = 0;
        ai_GameState = 2;
        if (j->kind == HE_MESSAGEBOX)
          j->messageBox.flags &= 0xef;
        he_aRunHandlers[(unsigned char)j->kind](j);
        ai_GameState = 0;
        j->stage = v;
      }
    }
    if (j->kind == HE_OBJEKT_BAUEN) {
      /* nothing (the original tests the kind 0xc first and leaves it alone) */
    } else if (j->kind == HE_GEBAEUDE_BAUEN) {
      AIBLD *bld; /* the building under construction */

      gm_FindById(&bld, 0, 0, j->construction.building);
      if (bld != 0)
        he_ShowConstruction(j);
    } else if (j->kind == HE_TRANSPORT) {
      o = gm_FindObjectInst(j->fromId);
      if (o != 0)
        o->cart.job = he_EventRef(j);
    } else if (j->kind == HE_SENSENMANN) {
      j->argc8 = 0;
      j->wordcc = 0;
    } else if (j->kind == HE_KRAEUTER_SAMMELN) {
      sv_CountGroupMembers(j);
      j->herbGathering.count = (unsigned char)(j->rank1Count + j->rank2Count);
    }
  }
  d3if_SelectScene(saved, 0);
  for (i = 0; i < 0x100; i++) {
    if (gm_CarryRecords[i].ref != 0)
      gm_CarryRecords[i].ref = he_FindEvent(1, 1, gm_CarryRecords[i].refId);
  }
  for (i = 0; i < 0x8000; i++) {
    if (cm_TxStates_tbl[i].value != 0) {
      if (cm_TxStates_tbl[i].kind == 1)
        cm_TxStates_tbl[i].ref = gm_FindChar(cm_TxStates_tbl[i].value);
      if (cm_TxStates_tbl[i].kind == CM_SLOT_OBJECT)
        cm_TxStates_tbl[i].world = ai_ObjectRef(gm_FindObjectInst(cm_TxStates_tbl[i].value));
      if (cm_TxStates_tbl[i].kind == CM_SLOT_BUILDING)
        cm_TxStates_tbl[i].world = ai_BuildingRef(gm_FindBuildingById(cm_TxStates_tbl[i].value));
      if (cm_TxStates_tbl[i].kind == CM_SLOT_PARTY)
        cm_TxStates_tbl[i].world = cm_PartyRef(cm_PartyById(cm_TxStates_tbl[i].value));
    }
  }
  gm_ResetStock();
  /* the port's: the wind's effect record (ai_DefaultEffect), which the save does not hold, by the loaded wind and
     clock; the original's next frame set it (sv_RunFrame), the minute step does now (cm.c cm_ExTime) */
  ai_UpdateWind();
  return 1;
}
/* the size, then the blocks of 0x80 bytes, then waits until nothing is queued. The port's: without the original's
   Sleep(15) after every 16th block, which held a new game's city upload at 136 KB/s: the link's window paces the
   stream (docs/network.md) */
static void ls_SendBlocks(char *buf, int size) {
  char *p;
  int sent;

  cm_SendLoadSize(size);
  p = buf;
  sent = 0;
  while (sent < size) {
    if (cm_SendLoadBlock(p) != -1) {
      p += 0x80;
      sent += 0x80;
    }
    sv_PumpMessages();
    sv_PumpNet();
  }
  while (cm_SendFifo_ptr != 0) {
    sv_PumpMessages();
    sv_PumpNet();
  }
}

/* 0x520a30, sends the save game file `name` to the other players: opens it "rbn" (vfs_Tfopen), takes its length
   (vfs_ftell, rounded up to a multiple of 0x80), reads it into a mem_Alloc'd "ls_SendGame" buffer (vfs_fread) and hands
   it out in blocks of 0x80 bytes (cm_SendLoadBlock, the size first in cm_SendLoadSize; a Sleep(15) after every 16th
   block; the network pumps sv_PumpMessages / sv_PumpNet between), then waits until nothing is queued in
   cm_SendFifo_ptr. Closes the file and frees the buffer. Returns 1, 0 when the file or the buffer fails */

int ls_SendGame(char *name) {
  VFSFILE *fh;
  int len, size;
  char *buf;

  fh = vfs_Tfopen(name, "rbn", vfs_Root);
  if (fh == 0)
    return 0;
  vfs_fseek(fh, 0, SEEK_END);
  len = (int)vfs_ftell(fh);
  size = (len / 0x80 + 1) * 0x80;
  vfs_fseek(fh, 0, SEEK_SET);
  buf = (char *)mem_Alloc(size, "ls_SendGame");
  if (buf == 0) {
    vfs_fclose(fh);
    return 0;
  }
  if (vfs_fread(buf, len, 1, fh) == (unsigned int)-1) {
    mem_Free(buf);
    vfs_fclose(fh);
    return 0;
  }
  ls_SendBlocks(buf, size);
  mem_Free(buf);
  vfs_fclose(fh);
  return 1;
}

/* 0x520b80, takes the save game that arrived over the network: waits (pumping messages and the network) until
   cm_LoadBuf holds all cm_dwLoadSize bytes, opens it as a memory file, reads its header and, only for a network start
   (header flag bit 1) of a version up to LS_VERSION, the globals as ls_LoadGame does (the id counters, the clock, the
   own player and its character, the counters, the update block, the party / crime ids
   by version), then the objects, buildings, player records and characters (the characters of kind 6 become kind
   5), the town slots, the Aemter (from 0x10045), the scene (unless header flag bit 2) and the fix-up. Closes the
   file and frees the buffer; returns 1, 0 when a step fails. */

void ls_AwaitGame(void) {
  /* the port's network trace (netsum.h): the arrival, every 2 s */
  unsigned long next = timeGetTime();

  while (cm_LoadBuf == 0 || cm_LoadReceived < cm_dwLoadSize) {
    if (timeGetTime() >= next) {
      netsum_Trace("load: %s, %u of %u bytes", cm_LoadBuf != 0 ? "receiving" : "no buffer yet",
                   (unsigned)cm_LoadReceived, (unsigned)cm_dwLoadSize);
      next = timeGetTime() + 2000;
    }
    sv_PumpMessages();
    sv_PumpNet();
  }
  netsum_Trace("load: %u bytes in", (unsigned)cm_dwLoadSize);
}

int ls_ReceiveGame(void) {
  VFSFILE *h;
  LSHDR hdr;
  int i;

  ls_AwaitGame();
  h = vfs_MemOpen((unsigned char *)cm_LoadBuf, cm_dwLoadSize, "rb");
  if (h == 0) {
    mem_Free(cm_LoadBuf);
    cm_LoadBuf = 0;
    return 0;
  }
  ai_TownChar = 0;
  ls_ReadSaveHeader(h, &hdr);
  if ((hdr.flags & 2) == 0 || hdr.version > LS_VERSION)
    LS_LOADFAIL
  if (!LS_RD(&ai_Ids.nextObjectId, 4) || !LS_RD(&ai_Ids.nextEventId, 4) ||
      !LS_RD(&ai_Clock, 0xe) || !LS_RD(&ai_TownSlot, 1) ||
      !LS_RD(&ai_TownChar, 4) || !LS_RD(&ai_Ids.nextFamilyId, 4) ||
      !LS_RD(&ai_Ids.nextPlayerRecord, 4) || !LS_RD(&ai_CharCount, 4))
    LS_LOADFAIL
  LS_RD(&ls_SpareInt, 4);
  LS_RD(&ai_UpdateInfo, sizeof(AIUPDATE)); /* 0xf89580 */
  if (ls_Version >= 0x10030)
    LS_RD(&ai_Ids.nextPartyId, 4);
  if (ls_Version >= 0x1003d)
    LS_RD(&ai_Ids.nextCrimeId, 4);
  else
    ai_Ids.nextCrimeId = 1000000;
  /* the port's: the game sent holds no message queues, so every machine starts the last created ids alike
     (cm_ResolveId, src/zig/sim/README.md); the original's each kept its process's, and its server resolved them */
  cm_LastCharId = -1;
  cm_LastBuildingId = -1;
  cm_LastObjectId = -1;
  if (ls_ReadObjects(h) == 0)
    LS_LOADFAIL
  if (ls_ReadBuildings(h) == 0)
    LS_LOADFAIL
  if (ls_ReadPlayerRecords(h) == 0)
    LS_LOADFAIL
  if (ls_ReadCharacters(h) == 0)
    LS_LOADFAIL
  for (i = 0; i < 768; i++) {
    if (ai_Chars[i].id != 0xffff && ai_IsLocalPlayer(&ai_Chars[i]))
      ai_Chars[i].kind = AICHAR_COMPUTER;
  }
  if (ls_ReadPlayerSlots(h) == 0)
    LS_LOADFAIL
  if (ls_Version >= 0x10045 && amt_LoadAemter(h, ls_Version) == 0)
    LS_LOADFAIL
  if ((hdr.flags & 4) == 0 && ls_LoadScene(h) == 0)
    LS_LOADFAIL
  if (ls_FixupAfterLoad() == 0)
    LS_LOADFAIL
  vfs_fclose(h);
  mem_Free(cm_LoadBuf);
  cm_LoadBuf = 0;
  return 1;
}

