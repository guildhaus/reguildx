/* ls.c -- Save games: writing, reading and sending over the network. */
struct D3SM;
#include "sdl3_time.h"
#include "sdl3_string.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <ctype.h>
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

/* the World's globals the save walks (docs/saves.md), by the place of their blocks in the save */
#define LS_CRIMES "ai_Crimes ai_Evidence"
#define LS_RELATIONS "ai_Opinions ai_OpinionMemory"
#define LS_STATISTICS                                                          \
  "ord_StatisticsInfo ord_RatingRate ord_StatisticsClockRec ai_RatingBase "    \
  "ai_Rating ord_MessageRecord ord_StatisticsHistory_arr gm_IncomeHistory "    \
  "ai_Grid ord_RatingBytes_arr"
#define LS_WEATHER "sv_WinterWx_idx sv_Weather ai_EffectState"
#define LS_MISSIONS "ai_MissionMode ai_Missions"
#define LS_SETTINGS "ai_Settings"
#define LS_PLAYERS "gm_PlayerRecords"
#define LS_TOWNS "gm_Markets ai_Towns"
#define LS_OFFICES "amt_Offices"
#define LS_OBJECTS "ai_Objects"
#define LS_CHARS "ai_Chars"
#define LS_EVENTS "he_Evts"
#define LS_BUILDINGS                                                           \
  "ai_Buildings gm_PlantMaps gv_Yards gv_Entries gv_Graves ahm_Alchemists "  \
  "ai_Ids"
#define LS_ROUTES "rt_Routes"
#define LS_BODIES "ch_Bodies ch_Queue"
#define LS_PARTIES "cm_Parties_arr"
#define LS_HISTORY "hst_TextsOn hst_Lists"
#define LS_EFFECTS "gv_LastTime gv_Effects"
#define LS_WALK "ahm_CandidateWalk"
#define LS_STATE_TABLES                                                        \
  "simrng_Generators cm_PartyRuns cm_FightStores cm_FightOutcomes "            \
  "cm_FightNext lc_ReserveCursor"
#define LS_HMT                                                                 \
  "hmt_CurrentPerson hmt_Person hmt_CurrentEvent hmt_Event "                   \
  "hmt_PendingElection"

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
#include "evt.h" /* the shared scripts in the save */

static int ls_WriteCrimes(VFSFILE *f);
static int ls_ReadCrimes(VFSFILE *f);
static int ls_WriteGameTicks(VFSFILE *f);
static int ls_ReadGameTicks(VFSFILE *h);
static int ls_WriteGameState(VFSFILE *f);
static int ls_ReadGameState(VFSFILE *h);
static int ls_WriteLocal(VFSFILE *f);
static int ls_WriteObjects(VFSFILE *f);
static int ls_ReadCityTowns(VFSFILE *f);
static int ls_ReadCityPlayerRecords(VFSFILE *f);
static int ls_WriteTownGround(VFSFILE *f);
static int ls_WriteBodies(VFSFILE *f);
static int ls_ReadBodies(VFSFILE *f);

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

/* the netsum snapshot of the state a save writes (netsum.h netsum_Snapshot), named "save-<title>" with the title's
   letters and digits */
static void ls_SnapshotSave(const char *title) {
  char name[40];
  int n = 0;

  strcpy(name, "save-");
  n = 5;
  for (; *title != 0 && n < (int)sizeof(name) - 1; title++)
    if (isalnum((unsigned char)*title))
      name[n++] = *title;
  name[n] = 0;
  netsum_Snapshot(name);
}

int ls_SaveGameTo(VFSFILE *f, char *path, unsigned flags) {
  strcpy(ls_stPathSave.path, path);
  ls_SnapshotSave(path);
  ls_RefsToIds();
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
#define LS_TABLES(names)                                                       \
  if (world_SaveTables(f, names) == 0) {                                       \
    ls_IdsToRefs();                                                            \
    return 0;                                                                  \
  }
  LS_STEP(ls_WriteObjects)
  LS_STEP(ls_WriteBuildings)
  LS_TABLES(LS_PLAYERS)
  LS_STEP(ls_WriteCharacters)
  LS_STEP(ls_WritePlayerSlots)
  LS_TABLES(LS_OFFICES)
  LS_STEP(ls_RelinkScene)
  if ((flags & 2) == 0) {
    LS_STEP(ls_WriteCrimes)
    LS_TABLES(LS_RELATIONS)
    LS_TABLES(LS_STATISTICS)
    LS_STEP(ls_WriteAvatars)
    LS_STEP(ls_WriteEventTables)
    LS_TABLES(LS_PARTIES)
    LS_STEP(ls_WriteHistory)
    LS_STEP(ls_WriteMessageQueues)
    LS_STEP(ls_WriteEnvironment)
    LS_STEP(ls_WriteBodies)
    LS_TABLES(LS_MISSIONS)
    LS_TABLES(LS_SETTINGS)
    LS_TABLES(LS_WALK)
    LS_TABLES(LS_HMT)
    LS_TABLES(LS_ROUTES)
    LS_STEP(ls_WriteTownGround)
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
      if (p->kind == CM_SLOT_EVENT)
        p->value = he_EventOf(p->world) != 0 ? he_EventOf(p->world)->id : 0;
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
      if (p->kind == CM_SLOT_EVENT)
        p->world = he_EventRef(he_FindEvent(1, 1, p->value));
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
/* the port's: an object's upgrade mark (the screen's, f3init.h init_MarkUpgrade) is saved in flags as the original
   kept it there, so the saves of either read alike */
static int ls_UpgradeMarkable(const AIOBJ *o) {
  return ai_ObjProtos[o->proto].type != AI_GOODS_CART;
}

/* an object as the save holds it: a cart's job is a slot of he_Evts, which each machine takes in its own order, so
   it is none (the load takes it from the transport, ls_FixupAfterLoad); an upgrade mark in flags */
static void ls_FixSavedObject(void *rec, int i) {
  AIOBJ *o = (AIOBJ *)rec;

  (void)i;
  if (o->proto == 0)
    return;
  if (ai_ObjProtos[o->proto].type == AI_GOODS_CART)
    o->cart.job = WORLD_REF_NONE;
  if (ls_UpgradeMarkable(o) && init_UpgradeMarked(o->objId))
    o->flags |= AI_OBJ_UPGRADE_MARK;
}

/* the objects' lists' order (ai_BuildingObjects, ai_ObjectLinks, ai_CharObjects): the objects' slots as the lists
   of the buildings, the objects and the characters hold them, in that order, which a load appends them in */
static unsigned short ls_ObjectOrder[AI_MAX_OBJECTS];
static int ls_ObjectOrderCount = -1; /* -1: none, the slots' order */

static void ls_OrderList(AIOBJ *first) {
  AIOBJ *o;

  for (o = first; o != 0 && ls_ObjectOrderCount < AI_MAX_OBJECTS; o = AI_OBJ_LINKS(o)->next)
    ls_ObjectOrder[ls_ObjectOrderCount++] = (unsigned short)(o - ai_Objects);
}

/* 0x519bf0, the objects (LS_OBJECTS, each as ls_FixSavedObject has it), then the order of the lists that hold
   them: its count and the objects' slots (ls_ObjectOrder). Returns 1, 0 when a write fails */

static int ls_WriteObjects(VFSFILE *f) {
  int i;

  if (world_SaveTableFixed(f, LS_OBJECTS, ls_FixSavedObject) == 0)
    return 0;
  ls_ObjectOrderCount = 0;
  for (i = 0; i < AI_MAX_BUILDINGS; i++)
    if (ai_Buildings[i].type != 0)
      ls_OrderList(AI_BLD_OBJECTS(&ai_Buildings[i]));
  for (i = 0; i < AI_MAX_OBJECTS; i++)
    if (ai_Objects[i].proto != 0)
      ls_OrderList(AI_OBJ_LINKS(&ai_Objects[i])->list);
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != 0xffff)
      ls_OrderList(AI_CHAR_OBJECTS(&ai_Chars[i]));
  LS_W(&ls_ObjectOrderCount, 4)
  if (ls_ObjectOrderCount > 0)
    LS_W(ls_ObjectOrder, ls_ObjectOrderCount * (int)sizeof(ls_ObjectOrder[0]))
  ls_ObjectOrderCount = -1;
  return 1;
}
/* 0x519d20, the buildings and what their types keep in tables of their own, the forests' plant maps, the
   graveyards and the alchemists' records, and the id counters, the plants' with them (LS_BUILDINGS); then the
   building sites (ai_NSites, then ai_Bauplaetze's name, minimum and maximum corner). Returns 1, 0 when a write
   fails */

static int ls_IsBank(const AIBLD *b) { return ai_BldProtos[b->type].kind == gt_GELDLEIHE; }

int ls_WriteBuildings(VFSFILE *f) {
  int i;

  if (world_SaveTables(f, LS_BUILDINGS) == 0)
    return 0;
  LS_W(&ai_NSites, 4)
  /* the original resized the sites' block here to the size it has: a save leaves the World as it is */
  for (i = 0; i < ai_NSites; i++) {
    LS_W(ai_Bauplaetze[i].name, 0x40)
    LS_W(&ai_Bauplaetze[i].x0, 0x10)
    LS_W(&ai_Bauplaetze[i].x1, 0x10)
  }
  return 1;
}
/* the port's: the odds of the dice and poker games (GMPLAYERVIEW.duelBias, tavernChance, pokerChance) are the player's
   own machine's, which only sets them (main.c, the day's start, to these); a load without the local trailer takes
   these, with it the machine's */
static const float ls_DayOdds[3] = {0.5f, 1.0f, 1.0f};

/* 0x51a4b0, writes the characters: the view's word (ls_View), the count of the used AICHAR records of ai_Chars (a
   record is used when its id is not 0xffff), the two judges and the eight characters of ai_KindBChars as netIds (-1
   for none), then the walked table (LS_CHARS, each record as ls_FixSavedChar has it). Returns 1, 0 when a write
   fails. */

/* a character as the save holds it: his job as its record's id (-1 none; a job freed under him as the cleared slot's
   id 0, he.c he_DetachFreedJob), which may be of a kind each machine keeps in its own slots; the load finds the
   record by it (ls_FixupAfterLoad) */
static void ls_FixSavedChar(void *rec, int i) {
  AICHAR *c = (AICHAR *)rec;

  (void)i;
  if (c->id == 0xffff)
    return;
  c->job = (HEEVENT_REF)(he_EventOf(c->job) != 0 ? he_EventOf(c->job)->id : c->job != WORLD_REF_NONE ? 0 : -1);
}

int ls_WriteCharacters(VFSFILE *f) {
  int none;
  int cnt;
  int i;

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
  return world_SaveTableFixed(f, LS_CHARS, ls_FixSavedChar);
}
/* the bodies the save holds, by their slot: a character's (1 + its place in ai_Chars), a cart's (-1 - its place
   in ai_Objects), an animal's (LS_OWNER_ANIMAL + its record) or a shared script's figure (LS_OWNER_FIGURE), 0 none:
   their records name no owner. Another body (a duel's or a kidnapping's copy) is made again by what made it */
#define LS_OWNER_ANIMAL (AI_MAX_CHARS + 1)
#define LS_OWNER_FIGURE (LS_OWNER_ANIMAL + ANM_MAX)
static int ls_BodyOwners[CH_SHARED_MAX];
/* the actions the save holds: the shared queues of the bodies it holds; a parked walk and a presentation's action
   are each machine's to show */
static unsigned char ls_SavedActions[CH_QUEUE];

static void ls_SaveActions(const CHARACTER *c) {
  CHACTION *a;
  int k;

  for (a = CH_ACTIONS(c), k = 0; a != 0 && k < CH_QUEUE && ch_ActionSlot(a) < CH_QUEUE; a = ch_ActNext(a), k++)
    ls_SavedActions[ch_ActionSlot(a)] = 1;
}

/* ---- the shared scripts (evt.h evt_Share) ---------------------------------------------------------------------- */

/* what a word of a shared script's state names, as the save writes it: a body by its slot, a shared kind's event by
   its slot, a place on the script's stack by its offset, an object of the town's scene by its path (LSOBJSTEP), a
   callback by its place in ls_ScriptCallbacks */
enum { LS_NAME_BODY = 1, LS_NAME_EVENT, LS_NAME_STACK, LS_NAME_OBJECT, LS_NAME_CALLBACK };
/* where such a word is: LS_AT_VAR's var and its byte, a byte of the stack, an argument of the waiting command, the
   body the script was started for */
enum { LS_AT_VAR, LS_AT_STACK, LS_AT_ARG, LS_AT_CHARACTER };
#define LS_AT(region, var, off) ((region) << 24 | (var) << 16 | (off))
#define LS_SCRIPT_NAMES 0x1000
#define LS_PATH_MAX 16
#define LS_PATH_BUILDING "\001building"

typedef struct LSSCRIPTNAME {
  int at, kind, value;
} LSSCRIPTNAME;

/* an object's place in the town's scene, from its top: its name and the count of its siblings of that name before it;
   a building's model, which need not hang in the scene's lists, stands first as LS_PATH_BUILDING and its slot */
typedef struct LSOBJSTEP {
  char name[0x4c];
  int k;
} LSOBJSTEP;

typedef struct LSSCRIPTLOOP {
  int start, cond, type, braced;
} LSSCRIPTLOOP;

/* a frame with its pointers as offsets: into the source (ret, a loop's start), onto the stack (sp, locals), its
   function by its place in the script's; -1 none */
typedef struct LSSCRIPTFRAME {
  int func, ret, level, sp;
  int locals[8];
  LSSCRIPTLOOP loops[8];
} LSSCRIPTFRAME;

/* a running shared script as the save holds it, before its source, lines, variables, stack, string arguments, named
   words and the objects' paths. The offsets as LSSCRIPTFRAME's; the commands by their place in evt_Builtins */
typedef struct LSSCRIPT {
  char name[0x100];
  int id, group, flags, mode, waitStart, ownScene, scene;
  unsigned int rng;
  int sourceLen, nLines, nVars, stackUsed;
  int pc, frame, sp, call, waitFn;
  int args[8];
  LSSCRIPTFRAME frames[16];
} LSSCRIPT;

static void *const ls_ScriptCallbacks[] = {(void *)he_PlaceGebaeudeObject};

/* the town scene's objects, sorted by address, while a save names a script's words */
static D3OBJECT **ls_SceneObjs;
static int ls_NSceneObjs, ls_MaxSceneObjs;

static char ls_CollectSceneObject(D3OBJECT *o, void *ctx) {
  D3OBJECT **grown;

  (void)ctx;
  if (ls_NSceneObjs == ls_MaxSceneObjs) {
    grown = (D3OBJECT **)realloc(ls_SceneObjs, (ls_MaxSceneObjs + 0x1000) * sizeof(*grown));
    if (grown == 0)
      return 0;
    ls_SceneObjs = grown;
    ls_MaxSceneObjs += 0x1000;
  }
  ls_SceneObjs[ls_NSceneObjs++] = o;
  return 1;
}

static int ls_AddressCmp(const void *a, const void *b) {
  const char *x = *(const char *const *)a, *y = *(const char *const *)b;

  return x < y ? -1 : x > y;
}

/* the town's scene objects and its top list (d3_TopFirst, which the paths start from) are the selected scene's: a
   save or snapshot made while an interior is shown named none of the town's objects and wrote their addresses */
static int ls_SelectTown(void) {
  int scene = d3_CurrentScene;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  return scene;
}

/* an object's name without the mark a hidden object's takes in a saved scene ('!', as d3_FindObject reads it): a
   load hides again what was hidden when the scene was saved, so a path names the object the same either way */
static const char *ls_BareName(const char *name) { return name[0] == '!' ? name + 1 : name; }

static D3OBJECT *ls_BuildingModel(int k) {
  return k >= 0 && k < AI_MAX_BUILDINGS && ai_Buildings[k].type != 0 ? AI_BLD_VIEW(&ai_Buildings[k])->object : 0;
}

static void ls_CollectSceneObjects(void) {
  int scene = ls_SelectTown(), k;

  ls_NSceneObjs = 0;
  d3_ForEachObject(d3_DefaultScene, 0, 0x1ff, ls_CollectSceneObject, 0);
  for (k = 0; k < AI_MAX_BUILDINGS; k++)
    if (ls_BuildingModel(k) != 0)
      d3_ForEachObject(d3_DefaultScene, ls_BuildingModel(k), 0x3ff, ls_CollectSceneObject, 0);
  qsort(ls_SceneObjs, ls_NSceneObjs, sizeof(ls_SceneObjs[0]), ls_AddressCmp);
  d3if_SelectScene(scene, 1);
}

static int ls_IsSceneObject(const void *p) {
  return ls_SceneObjs != 0 && bsearch(&p, ls_SceneObjs, ls_NSceneObjs, sizeof(ls_SceneObjs[0]), ls_AddressCmp) != 0;
}

/* the next of o's siblings, 0 after the last: a top object's list ends at the engine's end mark, a child's at a top
   object (d3_ForEachObject) */
static D3OBJECT *ls_NextSibling(const D3OBJECT *o) {
  D3OBJECT *n = o->next;

  if (n == 0 || n == &d3engine_ObjEnd || (o->parent != 0 && (n->state & 1)))
    return 0;
  return n;
}

static int ls_ObjectPath(const D3OBJECT *o, LSOBJSTEP *path) {
  const D3OBJECT *chain[LS_PATH_MAX];
  const D3OBJECT *s;
  int n = 0, i, k, building = -1;

  for (; o != 0 && building < 0; o = o->parent) {
    if (n == LS_PATH_MAX)
      return 0;
    chain[n++] = o;
    for (k = 0; k < AI_MAX_BUILDINGS && building < 0; k++)
      if (ls_BuildingModel(k) == o)
        building = k;
  }
  if (building >= 0) {
    if (n == LS_PATH_MAX)
      return 0;
    chain[n++] = 0;
  }
  for (i = 0; i < n; i++) {
    o = chain[n - 1 - i];
    if (o == 0) {
      memset(path[i].name, 0, sizeof(path[i].name));
      strcpy(path[i].name, LS_PATH_BUILDING);
      path[i].k = building;
      continue;
    }
    if (i == 1 && building >= 0) {
      memset(path[i].name, 0, sizeof(path[i].name));
      strncpy(path[i].name, ls_BareName(o->name), sizeof(path[i].name) - 1);
      path[i].k = 0;
      continue;
    }
    k = 0;
    for (s = o->parent != 0 ? o->parent->child : d3_TopFirst; s != 0 && s != o; s = ls_NextSibling(s))
      if (strcmp(ls_BareName(s->name), ls_BareName(o->name)) == 0)
        k++;
    if (s == 0)
      return 0;
    memset(path[i].name, 0, sizeof(path[i].name));
    strncpy(path[i].name, ls_BareName(o->name), sizeof(path[i].name) - 1);
    path[i].k = k;
  }
  return n;
}

static D3OBJECT *ls_FindObjectPath(const LSOBJSTEP *path, int n) {
  D3OBJECT *o = 0, *s;
  int i, k;

  for (i = 0; i < n; i++) {
    k = path[i].k;
    if (i == 0 && strcmp(path[i].name, LS_PATH_BUILDING) == 0) {
      if ((o = ls_BuildingModel(k)) == 0 || n < 2 || strcmp(ls_BareName(o->name), path[1].name) != 0)
        return 0;
      i++;
      continue;
    }
    for (s = i == 0 ? d3_TopFirst : o->child; s != 0; s = ls_NextSibling(s))
      if (strcmp(ls_BareName(s->name), path[i].name) == 0 && k-- == 0)
        break;
    if (s == 0)
      return 0;
    o = s;
  }
  return o;
}

/* what the word v of sc names (LS_NAME_*, its value in *value), 0 nothing: a plain number */
static int ls_NameWord(const EVTSCRIPT *sc, int v, int *value) {
  const char *p = (const char *)v;
  int k;

  if (v == 0)
    return 0;
  if (p >= (const char *)ch_Bodies && p < (const char *)(ch_Bodies + CH_SHARED_MAX) &&
      (p - (const char *)ch_Bodies) % sizeof(CHARACTER) == 0 && ch_List[(const CHARACTER *)p - ch_Bodies] != 0) {
    *value = (int)((const CHARACTER *)p - ch_Bodies);
    return LS_NAME_BODY;
  }
  if (p >= (const char *)he_Evts && p < (const char *)(he_Evts + HE_EVENTS) &&
      (p - (const char *)he_Evts) % sizeof(HEEVENT) == 0) {
    *value = (int)((const HEEVENT *)p - he_Evts);
    return LS_NAME_EVENT;
  }
  if (sc->stack != 0 && p >= sc->stack && p <= sc->stack + 0x400) {
    *value = (int)(p - sc->stack);
    return LS_NAME_STACK;
  }
  for (k = 0; k < (int)(sizeof(ls_ScriptCallbacks) / sizeof(ls_ScriptCallbacks[0])); k++)
    if (p == (const char *)ls_ScriptCallbacks[k]) {
      *value = k;
      return LS_NAME_CALLBACK;
    }
  if (ls_IsSceneObject(p))
    return LS_NAME_OBJECT;
  return 0;
}

typedef void (*LSWORDCB)(EVTSCRIPT *sc, int at, void *word, void *ctx);

/* every word of sc that may name something: the body it was started for, the waiting command's arguments but its
   strings, its int variables' elements, and of its running frames' locals on the stack each header's data and an int
   local's elements */
static void ls_ScriptWords(EVTSCRIPT *sc, LSWORDCB cb, void *ctx) {
  EVTVAR *v;
  int i, j, k;

  cb(sc, LS_AT(LS_AT_CHARACTER, 0, 0), &sc->character, ctx);
  for (k = 0; sc->call != 0 && k < sc->call->nargs; k++)
    if (sc->call->argtype[k] != 6)
      cb(sc, LS_AT(LS_AT_ARG, 0, k * 4), &sc->args[k], ctx);
  for (i = 0; i < sc->nvars; i++) {
    v = &sc->vars[i];
    if (v->type == 1 && v->data.i != 0)
      for (k = 0; k < v->count; k++)
        cb(sc, LS_AT(LS_AT_VAR, i, k * 4), &v->data.i[k], ctx);
  }
  for (i = 0; i < 16; i++) {
    if (sc->frames[i].func == 0)
      continue;
    for (j = 0; j < 8; j++) {
      v = sc->frames[i].locals[j];
      if (v == 0 || (char *)v < sc->stack || (char *)(v + 1) > sc->stack + 0x400)
        continue;
      cb(sc, LS_AT(LS_AT_STACK, 0, (char *)&v->data - sc->stack), &v->data, ctx);
      if (v->type == 1 && (char *)v->data.p >= sc->stack)
        for (k = 0; k < v->count && (char *)v->data.i + (k + 1) * 4 <= sc->stack + 0x400; k++)
          cb(sc, LS_AT(LS_AT_STACK, 0, (char *)&v->data.i[k] - sc->stack), &v->data.i[k], ctx);
    }
  }
}

static int ls_IsSavedScript(const EVTSCRIPT *sc) { return evt_IsShared(sc) && (sc->flags & 1) && sc->id > 0; }

static void ls_MarkFigure(EVTSCRIPT *sc, int at, void *word, void *ctx) {
  int v, slot;

  (void)at;
  (void)ctx;
  memcpy(&v, word, 4);
  if (ls_NameWord(sc, v, &slot) == LS_NAME_BODY && ls_BodyOwners[slot] == 0)
    ls_BodyOwners[slot] = LS_OWNER_FIGURE;
}

/* the bodies the shared scripts name, which no character, cart or animal owns: their figures */
static void ls_FindFigures(void) {
  int i;

  for (i = 0; evt_Scripts != 0 && i < 128; i++)
    if (ls_IsSavedScript(&evt_Scripts[i]))
      ls_ScriptWords(&evt_Scripts[i], ls_MarkFigure, 0);
  for (i = 0; i < CH_SHARED_MAX; i++)
    if (ls_BodyOwners[i] == LS_OWNER_FIGURE)
      ls_SaveActions(ch_List[i]);
}

#define LS_SCRIPT_PATHS 0x80

static LSSCRIPTNAME ls_ScriptNames[LS_SCRIPT_NAMES];
static LSOBJSTEP ls_ScriptPaths[LS_SCRIPT_PATHS][LS_PATH_MAX];
static int ls_ScriptPathLen[LS_SCRIPT_PATHS];
static int ls_NScriptNames, ls_NScriptPaths, ls_ScriptNamed;

static void ls_NameScriptWord(EVTSCRIPT *sc, int at, void *word, void *ctx) {
  int v, kind, value = 0;

  (void)ctx;
  memcpy(&v, word, 4);
  kind = ls_NameWord(sc, v, &value);
  if (kind == 0)
    return;
  if (ls_NScriptNames == LS_SCRIPT_NAMES) {
    ls_ScriptNamed = 0;
    return;
  }
  if (kind == LS_NAME_OBJECT) {
    if (ls_NScriptPaths == LS_SCRIPT_PATHS ||
        (ls_ScriptPathLen[ls_NScriptPaths] = ls_ObjectPath((D3OBJECT *)v, ls_ScriptPaths[ls_NScriptPaths])) == 0) {
      ls_ScriptNamed = 0;
      return;
    }
    value = ls_NScriptPaths++;
  }
  ls_ScriptNames[ls_NScriptNames].at = at;
  ls_ScriptNames[ls_NScriptNames].kind = kind;
  ls_ScriptNames[ls_NScriptNames].value = value;
  ls_NScriptNames++;
}

static int ls_VarSize(const EVTVAR *v) {
  int size = v->type == 2 ? 1 : v->type == 6 ? 0x60 : 4;

  return size * v->count;
}

static int ls_SourceOffset(const EVTSCRIPT *sc, const char *p, int *ok) {
  if (p == 0)
    return -1;
  if (p < sc->source || p >= sc->source + sc->sourcelen)
    *ok = 0;
  return (int)(p - sc->source);
}

static int ls_StackOffset(const EVTSCRIPT *sc, const char *p, int *ok) {
  if (p == 0)
    return -1;
  if (p < sc->stack || p > sc->stack + 0x400)
    *ok = 0;
  return (int)(p - sc->stack);
}

static int ls_BuiltinIndex(const void *fn) {
  int k;

  for (k = 0; fn != 0 && k < 256; k++)
    if (evt_Builtins[k].fn == fn)
      return k;
  return -1;
}

/* the words named zeroed in the copy data of the region at, whose var is var (LS_AT_VAR) */
static void ls_ZeroNamed(unsigned char *data, int size, int region, int var) {
  int i, off;

  for (i = 0; i < ls_NScriptNames; i++) {
    off = ls_ScriptNames[i].at & 0xffff;
    if (ls_ScriptNames[i].at >> 24 == region && (region != LS_AT_VAR || (ls_ScriptNames[i].at >> 16 & 0xff) == var) &&
        off + 4 <= size)
      memset(data + off, 0, 4);
  }
}

/* sc as LSSCRIPT and what follows it, after a 1; nothing when sc holds what a save cannot name (an include, a place
   outside its own source or stack, a command not imported), traced */
static int ls_WriteScript(VFSFILE *f, EVTSCRIPT *sc) {
  static LSSCRIPT s;
  static unsigned char data[0x10000];
  char text[0x60];
  const EVTFRAME *fr;
  int one = 1, ok = 1, i, j, size;

  memset(&s, 0, sizeof(s));
  memcpy(s.name, sc->name, sizeof(s.name));
  s.id = sc->id;
  s.group = sc->group;
  s.flags = (int)sc->flags;
  s.mode = sc->mode;
  s.waitStart = sc->waitStart;
  s.ownScene = sc->ownScene;
  s.scene = sc->scene;
  s.rng = evt_SharedRngOf(sc);
  s.sourceLen = sc->sourcelen;
  s.nLines = sc->nlines;
  s.nVars = sc->nvars;
  s.stackUsed = sc->sp != 0 && sc->sp >= sc->stack && sc->sp <= sc->stack + 0x400 ? (int)(sc->sp - sc->stack) : 0;
  s.pc = ls_SourceOffset(sc, sc->pc, &ok);
  s.frame = sc->frame != 0 ? (int)(sc->frame - sc->frames) : -1;
  s.sp = ls_StackOffset(sc, sc->sp, &ok);
  s.call = sc->call != 0 ? (int)(sc->call - evt_Builtins) : -1;
  s.waitFn = ls_BuiltinIndex(sc->waitfn);
  for (i = 0; i < 8; i++)
    if (sc->includes[i] != 0)
      ok = 0;
  if (sc->source == 0 || sc->stack == 0 || (sc->waitfn != 0 && s.waitFn < 0) || s.frame < -1 || s.frame >= 16)
    ok = 0;
  for (i = 0; ok && i < 16; i++) {
    fr = &sc->frames[i];
    s.frames[i].func = fr->func != 0 ? (int)(fr->func - sc->funcs) : -1;
    if (fr->func != 0 && (s.frames[i].func < 0 || s.frames[i].func >= sc->nfuncs))
      ok = 0;
    s.frames[i].ret = ls_SourceOffset(sc, fr->ret, &ok);
    s.frames[i].level = fr->level;
    s.frames[i].sp = ls_StackOffset(sc, fr->sp, &ok);
    for (j = 0; j < 8; j++) {
      s.frames[i].locals[j] = ls_StackOffset(sc, (const char *)fr->locals[j], &ok);
      s.frames[i].loops[j].start = ls_SourceOffset(sc, fr->loops[j].start, &ok);
      s.frames[i].loops[j].cond = fr->loops[j].cond;
      s.frames[i].loops[j].type = fr->loops[j].type;
      s.frames[i].loops[j].braced = fr->loops[j].braced;
    }
  }
  ls_NScriptNames = ls_NScriptPaths = 0;
  ls_ScriptNamed = 1;
  if (ok)
    ls_ScriptWords(sc, ls_NameScriptWord, 0);
  if (!ok || !ls_ScriptNamed) {
    netsum_Trace("save: the shared script %d (%.60s) is not written: it holds what the save cannot name", sc->id,
                 sc->name + 4);
    return 1;
  }
  memcpy(s.args, sc->args, sizeof(s.args));
  for (i = 0; sc->call != 0 && i < sc->call->nargs; i++)
    if (sc->call->argtype[i] == 6)
      s.args[i] = 0;
  ls_ZeroNamed((unsigned char *)s.args, sizeof(s.args), LS_AT_ARG, 0);
  LS_W(&one, 4)
  LS_W(&s, sizeof(s))
  LS_W(sc->source, sc->sourcelen)
  LS_W(sc->lines, sc->nlines * 4)
  for (i = 0; i < sc->nvars; i++) {
    size = ls_VarSize(&sc->vars[i]);
    if (size > (int)sizeof(data))
      return 0;
    memcpy(data, sc->vars[i].data.p, size);
    ls_ZeroNamed(data, size, LS_AT_VAR, i);
    j = sc->vars[i].type;
    LS_W(&j, 4)
    LS_W(&sc->vars[i].count, 4)
    LS_W(data, size)
  }
  memcpy(data, sc->stack, s.stackUsed);
  ls_ZeroNamed(data, s.stackUsed, LS_AT_STACK, 0);
  LS_W(data, s.stackUsed)
  for (i = 0; sc->call != 0 && i < sc->call->nargs; i++)
    if (sc->call->argtype[i] == 6) {
      memset(text, 0, sizeof(text));
      strncpy(text, (const char *)sc->args[i], sizeof(text) - 1);
      LS_W(text, sizeof(text))
    }
  LS_W(&ls_NScriptNames, 4)
  LS_W(ls_ScriptNames, ls_NScriptNames * (int)sizeof(ls_ScriptNames[0]))
  LS_W(&ls_NScriptPaths, 4)
  for (i = 0; i < ls_NScriptPaths; i++) {
    LS_W(&ls_ScriptPathLen[i], 4)
    LS_W(ls_ScriptPaths[i], ls_ScriptPathLen[i] * (int)sizeof(LSOBJSTEP))
  }
  return 1;
}

/* the running shared scripts in the order of their ids (evt.c evt_StepRunning's), each after a 1, then a 0; before
   them evt_Share's count */
static int ls_WriteScriptsInTown(VFSFILE *f) {
  EVTSCRIPT *order[128];
  unsigned int starts = evt_SharedStartsValue();
  int zero = 0, n = 0, i, k;

  ls_CollectSceneObjects();
  for (i = 0; evt_Scripts != 0 && i < 128; i++) {
    if (!ls_IsSavedScript(&evt_Scripts[i]))
      continue;
    for (k = n; k > 0 && order[k - 1]->id > evt_Scripts[i].id; k--)
      order[k] = order[k - 1];
    order[k] = &evt_Scripts[i];
    n++;
  }
  LS_W(&starts, 4)
  for (i = 0; i < n; i++)
    if (ls_WriteScript(f, order[i]) == 0)
      return 0;
  LS_W(&zero, 4)
  return 1;
}

static int ls_WriteScripts(VFSFILE *f) {
  int scene = ls_SelectTown(), ok = ls_WriteScriptsInTown(f);

  d3if_SelectScene(scene, 1);
  return ok;
}

/* the word a name of sc's stands for, 0 for one the load does not find (traced) */
static int ls_NamedWord(EVTSCRIPT *sc, const LSSCRIPTNAME *n) {
  D3OBJECT *o;

  switch (n->kind) {
  case LS_NAME_BODY:
    if (n->value >= 0 && n->value < CH_SHARED_MAX && ch_List[n->value] != 0)
      return (int)ch_List[n->value];
    break;
  case LS_NAME_EVENT:
    if (n->value >= 0 && n->value < HE_EVENTS)
      return (int)he_EventAt((unsigned int)n->value);
    break;
  case LS_NAME_STACK:
    if (n->value >= 0 && n->value <= 0x400)
      return (int)(sc->stack + n->value);
    break;
  case LS_NAME_CALLBACK:
    if (n->value >= 0 && n->value < (int)(sizeof(ls_ScriptCallbacks) / sizeof(ls_ScriptCallbacks[0])))
      return (int)ls_ScriptCallbacks[n->value];
    break;
  case LS_NAME_OBJECT:
    if (n->value >= 0 && n->value < ls_NScriptPaths &&
        (o = ls_FindObjectPath(ls_ScriptPaths[n->value], ls_ScriptPathLen[n->value])) != 0)
      return (int)o;
    break;
  }
  netsum_Trace("load: the shared script %.60s names what the load has not: kind %d, %d", sc->name, n->kind, n->value);
  return 0;
}

static void *ls_NamedPlace(EVTSCRIPT *sc, int at) {
  int region = at >> 24, var = at >> 16 & 0xff, off = at & 0xffff;

  switch (region) {
  case LS_AT_VAR:
    return var < sc->nvars && off + 4 <= ls_VarSize(&sc->vars[var]) ? (char *)sc->vars[var].data.p + off : 0;
  case LS_AT_STACK:
    return off + 4 <= 0x400 ? sc->stack + off : 0;
  case LS_AT_ARG:
    return off % 4 == 0 && off < (int)sizeof(sc->args) ? &sc->args[off / 4] : 0;
  case LS_AT_CHARACTER:
    return &sc->character;
  }
  return 0;
}

/* sc, compiled from the saved source, as s has it */
static void ls_PutScript(EVTSCRIPT *sc, const LSSCRIPT *s) {
  EVTFRAME *fr;
  int i, j;

  sc->pc = s->pc < 0 ? 0 : sc->source + s->pc;
  sc->frame = s->frame < 0 ? 0 : &sc->frames[s->frame];
  sc->sp = s->sp < 0 ? 0 : sc->stack + s->sp;
  for (i = 0; i < 16; i++) {
    fr = &sc->frames[i];
    fr->func = s->frames[i].func < 0 ? 0 : &sc->funcs[s->frames[i].func];
    fr->ret = s->frames[i].ret < 0 ? 0 : sc->source + s->frames[i].ret;
    fr->level = s->frames[i].level;
    fr->sp = s->frames[i].sp < 0 ? 0 : sc->stack + s->frames[i].sp;
    for (j = 0; j < 8; j++) {
      fr->locals[j] = s->frames[i].locals[j] < 0 ? 0 : (EVTVAR *)(sc->stack + s->frames[i].locals[j]);
      fr->loops[j].start = s->frames[i].loops[j].start < 0 ? 0 : sc->source + s->frames[i].loops[j].start;
      fr->loops[j].cond = s->frames[i].loops[j].cond;
      fr->loops[j].type = s->frames[i].loops[j].type;
      fr->loops[j].braced = (signed char)s->frames[i].loops[j].braced;
    }
  }
  sc->call = s->call < 0 ? 0 : &evt_Builtins[s->call];
  sc->waitfn = s->waitFn < 0 ? 0 : evt_Builtins[s->waitFn].fn;
  memcpy(sc->args, s->args, sizeof(sc->args));
  sc->group = s->group;
  sc->flags = (unsigned int)s->flags;
  sc->mode = s->mode;
  sc->waitStart = s->waitStart;
  sc->ownScene = s->ownScene;
  sc->scene = s->scene;
}

/* reads what ls_WriteScripts writes and runs each script on from where it was, in a free slot; one that does not
   compile to the saved variables and frames is traced and dropped */
static int ls_ReadScriptsInTown(VFSFILE *f) {
  static LSSCRIPT s;
  static unsigned char data[0x10000];
  static char texts[8][0x60];
  EVTSCRIPT *sc;
  unsigned int starts;
  int more, i, k, type, count, size, fits, value;
  void *place;

  LS_R(&starts, 4)
  evt_SetSharedStarts(starts);
  for (;;) {
    LS_R(&more, 4)
    if (more == 0)
      return 1;
    LS_R(&s, sizeof(s))
    if (s.sourceLen <= 0 || s.sourceLen > 64001 || s.nLines < 0 || s.nLines > 0x800 || s.nVars < 0 ||
        s.nVars > 0x80 || s.stackUsed < 0 || s.stackUsed > 0x400 || s.call >= 256 || s.waitFn >= 256 ||
        s.frame >= 16)
      return 0;
    for (i = 0; i < 128 && evt_Scripts[i].name[0] != 0; i++)
      ;
    if (i == 128)
      return 0;
    sc = &evt_Scripts[i];
    memcpy(sc->name, s.name, sizeof(sc->name));
    sc->name[0] = sc->name[0] != 0 ? sc->name[0] : '?';
    sc->source = mem_Alloc(s.sourceLen, "evt_LoadScript:sc->SourceCode");
    sc->sourcelen = s.sourceLen;
    LS_R(sc->source, s.sourceLen)
    sc->source[s.sourceLen - 1] = 0;
    sc->lines = mem_Alloc(s.nLines * 4 + 4, "evt:debuginfo");
    sc->nlines = s.nLines;
    LS_R(sc->lines, s.nLines * 4)
    sc->sp = sc->stack = mem_Alloc(0x400, "evt:stack");
    memset(sc->stack, 0, 0x400);
    sc->scene = s.scene;
    sc->group = s.group;
    fits = evt_Compile(sc) && sc->nvars == s.nVars;
    for (k = 0; k < s.nVars; k++) {
      LS_R(&type, 4)
      LS_R(&count, 4)
      size = (type == 2 ? 1 : type == 6 ? 0x60 : 4) * count;
      if (size < 0 || size > (int)sizeof(data))
        return 0;
      LS_R(data, size)
      if (fits && sc->vars[k].type == type && sc->vars[k].count == count)
        memcpy(sc->vars[k].data.p, data, size);
      else
        fits = 0;
    }
    LS_R(sc->stack, s.stackUsed)
    for (k = 0; s.call >= 0 && k < evt_Builtins[s.call].nargs && k < 8; k++)
      if (evt_Builtins[s.call].argtype[k] == 6)
        LS_R(texts[k], sizeof(texts[k]))
    LS_R(&ls_NScriptNames, 4)
    if (ls_NScriptNames < 0 || ls_NScriptNames > LS_SCRIPT_NAMES)
      return 0;
    LS_R(ls_ScriptNames, ls_NScriptNames * (int)sizeof(ls_ScriptNames[0]))
    LS_R(&ls_NScriptPaths, 4)
    if (ls_NScriptPaths < 0 || ls_NScriptPaths > LS_SCRIPT_PATHS)
      return 0;
    for (k = 0; k < ls_NScriptPaths; k++) {
      LS_R(&ls_ScriptPathLen[k], 4)
      if (ls_ScriptPathLen[k] <= 0 || ls_ScriptPathLen[k] > LS_PATH_MAX)
        return 0;
      LS_R(ls_ScriptPaths[k], ls_ScriptPathLen[k] * (int)sizeof(LSOBJSTEP))
    }
    for (k = 0; k < 16; k++)
      if (s.frames[k].func >= sc->nfuncs)
        fits = 0;
    if (!fits) {
      netsum_Trace("load: the shared script %d (%.60s) does not compile as it was saved", s.id, s.name + 4);
      evt_Unload(sc);
      continue;
    }
    ls_PutScript(sc, &s);
    for (k = 0; sc->call != 0 && k < sc->call->nargs && k < 8; k++)
      if (sc->call->argtype[k] == 6) {
        sc->args[k] = (int)malloc(0x60);
        memcpy((char *)sc->args[k], texts[k], 0x60);
      }
    for (k = 0; k < ls_NScriptNames; k++) {
      value = ls_NamedWord(sc, &ls_ScriptNames[k]);
      if ((place = ls_NamedPlace(sc, ls_ScriptNames[k].at)) != 0)
        memcpy(place, &value, 4);
    }
    evt_ShareLoaded(sc, s.id, s.rng);
  }
}

static int ls_ReadScripts(VFSFILE *f) {
  int scene = ls_SelectTown(), ok = ls_ReadScriptsInTown(f);

  d3if_SelectScene(scene, 1);
  return ok;
}

static void ls_FindBodies(void) {
  CHARACTER *c;
  AIOBJ *o;
  int i;

  memset(ls_BodyOwners, 0, sizeof(ls_BodyOwners));
  memset(ls_SavedActions, 0, sizeof(ls_SavedActions));
  for (i = 0; i < AI_MAX_CHARS + AI_MAX_OBJECTS; i++) {
    o = i < AI_MAX_CHARS ? 0 : &ai_Objects[i - AI_MAX_CHARS];
    c = o == 0 ? AI_SCENE(&ai_Chars[i]) : ai_ObjProtos[o->proto].type == 0x1d ? AI_OBJ_VIEW(o)->sceneObj : 0;
    if (c == 0 || CH_LOCAL(c) || ls_BodyOwners[c->id] != 0)
      continue;
    ls_BodyOwners[c->id] = o == 0 ? i + 1 : AI_MAX_CHARS - 1 - i;
    if (CH_OBJ(c) == 0 || CH_OBJ(c)->owner == 0)
      continue;
    ls_SaveActions(c);
  }
  for (i = 0; anm_Live && i < ANM_MAX; i++) {
    c = anm_Body(i);
    if (c == 0 || CH_LOCAL(c) || ls_BodyOwners[c->id] != 0)
      continue;
    ls_BodyOwners[c->id] = LS_OWNER_ANIMAL + i;
    ls_SaveActions(c);
  }
  ls_CollectSceneObjects();
  ls_FindFigures();
}

/* a body as the save holds it: one it does not hold as a free slot, whose references a listed body's retire; one of
   a building hidden, as on the machines that do not show the building (chwalk.c ch_ActFade) */
static void ls_FixSavedBody(void *rec, int i) {
  CHARACTER *c = (CHARACTER *)rec;
  unsigned short g = c->generation;

  if (ls_BodyOwners[i] == 0) {
    memset(c, 0, sizeof(*c));
    c->id = -1;
    c->generation = g;
    if (ch_List[i] != 0)
      ch_BodyRetire(c);
    return;
  }
  if (!ch_InTown(c) && c->group != -1)
    c->flags |= CH_HIDDEN;
}

static void ls_FixSavedAction(void *rec, int i) {
  if (!ls_SavedActions[i])
    memset(rec, 0, sizeof(CHACTION));
}

static int ls_BirthCmp(const void *a, const void *b) {
  unsigned int x = ch_Birth(ch_List[*(const int *)a]), y = ch_Birth(ch_List[*(const int *)b]);

  return x < y ? -1 : x > y;
}

/* the bodies in their slots with their generations and the actions in theirs (LS_BODIES), then the bodies' owners
   (the slot and ls_BodyOwners' word; the figures last, in the order they were made, which orders the figures of one
   name in the step, ch.c ch_Order) and the walks' paths (the action's slot, its cells' count and the cells), each
   list ended by -1: a path is searched at its walk's start alone */
static int ls_WriteBodies(VFSFILE *f) {
  static int figures[CH_SHARED_MAX];
  const CHACTION *a;
  int end = -1;
  int i, n = 0;

  ls_FindBodies();
  if (world_SaveTableFixed(f, "ch_Bodies", ls_FixSavedBody) == 0 ||
      world_SaveTableFixed(f, "ch_Queue", ls_FixSavedAction) == 0)
    return 0;
  for (i = 0; i < CH_SHARED_MAX; i++) {
    if (ls_BodyOwners[i] == LS_OWNER_FIGURE)
      figures[n++] = i;
    if (ls_BodyOwners[i] == 0 || ls_BodyOwners[i] == LS_OWNER_FIGURE)
      continue;
    LS_W(&i, 4)
    LS_W(&ls_BodyOwners[i], 4)
  }
  qsort(figures, n, sizeof(figures[0]), ls_BirthCmp);
  for (i = 0; i < n; i++) {
    LS_W(&figures[i], 4)
    LS_W(&ls_BodyOwners[figures[i]], 4)
  }
  LS_W(&end, 4)
  for (i = 0; i < CH_QUEUE; i++) {
    a = &ch_Queue[i];
    if (!ls_SavedActions[i] || (a->type != 0x2d && a->type != 0x3a) || CH_WALK_PATH(a) == 0 || a->walk.pathLen <= 0)
      continue;
    LS_W(&i, 4)
    LS_W(&a->walk.pathLen, 4)
    LS_W(CH_WALK_PATH(a), a->walk.pathLen * (int)sizeof(CHPATHPT))
  }
  LS_W(&end, 4)
  return 1;
}
/* the bytes of a town's record in a city file that nothing reads: the history's years; 8 kept bytes, "Land",
   "Sprache"; the ten splendour pairs and 2 kept bytes; the freezing chance, the privileges, 12 kept bytes, the
   Umland entries, 8 kept bytes and the laws */
#define LS_TOWN_GAP_HISTORY 8
#define LS_TOWN_GAP_LAND 10
#define LS_TOWN_GAP_SPLENDOUR 82
#define LS_TOWN_GAP_REST 387
#define LS_CITY_JOB_GROUPS 0x11 /* a city's player record's jobByGroup bytes */

/* 0x51b340, writes the town markets and the town slots (LS_TOWNS), then the towns' yearly inhabitants
   (gm_TownInhabitants, the city's Assets). Returns 1, 0 when a write fails. */

int ls_WritePlayerSlots(VFSFILE *f) {
  if (world_SaveTables(f, LS_TOWNS) == 0)
    return 0;
  LS_W(gm_TownInhabitants, sizeof(gm_TownInhabitants))
  return 1;
}
/* the laws' current values (gv_Decisions, C's), then the crimes and the evidence */
static int ls_WriteCrimes(VFSFILE *f) {
  int i;

  for (i = 0; i < GV_DECISIONS; i++)
    LS_W(&gv_Decisions[i].cur, sizeof(gv_Decisions[i].cur))
  return world_SaveTables(f, LS_CRIMES);
}

static int ls_ReadCrimes(VFSFILE *f) {
  int i;

  for (i = 0; i < GV_DECISIONS; i++)
    LS_R(&gv_Decisions[i].cur, sizeof(gv_Decisions[i].cur))
  return world_LoadTables(f, LS_CRIMES);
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
/* the used records of the events' slots from `from` on that are shared (local 0) or this machine's (local 1), by
   their ids: their count */
static int ls_EventsById(HEEVENT **out, int local, int from) {
  int i, n = 0;

  for (i = from; i < HE_ALL_EVENTS; i++)
    if (he_EventAt((unsigned)i)->kind != 0 && ls_IsLocalEvent(he_EventAt((unsigned)i)) == local)
      out[n++] = he_EventAt((unsigned)i);
  qsort(out, n, sizeof(out[0]), ls_EventIdCmp);
  return n;
}


int ls_WriteEventTables(VFSFILE *f) {
  static HEEVENT *jobs[HE_ALL_EVENTS];
  int i;
  int n;

  /* the port's: the shared kinds' records in their slots (LS_EVENTS), the others, which each machine keeps in its own
     slots (he.c he_FreeRecord), in the order of their ids */
  if (world_SaveTables(f, LS_EVENTS) == 0)
    return 0;
  n = ls_EventsById(jobs, 0, HE_EVENTS);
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
/* 0x51c450, saves the history (hst.c) part of a save game: whether the texts show and the lists their commands
   picked (LS_HISTORY), then the offset of the next text (hst_TextCurrent - hst_TextFirst). Returns 1, or 0 when a
   write fails. */

int ls_WriteHistory(VFSFILE *f) {
  int n;

  if (world_SaveTables(f, LS_HISTORY) == 0)
    return 0;
  n = hst_TextCurrent - hst_TextFirst;
  LS_W(&n, 4)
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
/* 0x51c870, writes the environment: the weather and the wind (LS_WEATHER), then the cannons' effects and the clock
   of their last step (LS_EFFECTS); 0 on a failed write */

int ls_WriteEnvironment(VFSFILE *f) {
  return world_SaveTables(f, LS_WEATHER " " LS_EFFECTS);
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
   voice, he_c.c) */
static const char ls_TicksTag[8] = {'R', 'G', 'X', 'T', 'I', 'C', 'K', '1'};

static int ls_WriteGameTicks(VFSFILE *f) {
  LS_W(ls_TicksTag, sizeof(ls_TicksTag))
  LS_W(&tb_GameTicks, sizeof(tb_GameTicks))
  return 1;
}
/* the reader of ls_WriteGameTicks: a block of another tag fails the load */
static int ls_ReadGameTicks(VFSFILE *h) {
  char tag[sizeof(ls_TicksTag)];

  return LS_RD(tag, sizeof(tag)) && memcmp(tag, ls_TicksTag, sizeof(tag)) == 0 &&
         LS_RD(&tb_GameTicks, sizeof(tb_GameTicks));
}
/* the port's block after the tick (docs/saves.md, saves): the state of the C's globals that a loaded game needs to
   go on as the saved one did, then the walked generators and the parties' runs (LS_STATE_TABLES). Not in it: the
   presentation's generator (rng_PresRand, this machine's view), the shared scripts' generators (evt.c: the scripts
   are not saved, they start again after a load), the fight's (a fight runs inside its scene and is never saved) */
static const char ls_StateTag[8] = {'R', 'G', 'X', 'S', 'T', 'A', 'T', '3'};

typedef struct LSSTATE {
  unsigned int mission; /* ai_nSeedMission, the missions' generator (mission.c) */
  ANMSTATE anm;
  unsigned int minuteUnits; /* the place in the minute (netrec_MinuteUnits) */
  int homeChars[AI_HOME_SLOTS];
  int townDayDue;    /* whether the day's town routines are still to be made (he.h he_TownDayBegins) */
  int applicantFlip; /* the sex of the applicants' event's next new applicant (amt.c amt_CreateApplicant) */
} LSSTATE;

static int ls_WriteGameState(VFSFILE *f) {
  LSSTATE s;
  unsigned int n = sizeof(s);

  memset(&s, 0, sizeof(s));
  s.mission = ai_nSeedMission;
  anm_GetState(&s.anm);
  s.minuteUnits = netrec_MinuteUnits();
  memcpy(s.homeChars, ai_HomeChars, sizeof(s.homeChars));
  s.townDayDue = he_TownDayIsDue();
  s.applicantFlip = amt_Flip;
  netsum_Trace("save: the game's tick %u, %u units into its minute", tb_GameTicks, s.minuteUnits);
  LS_W(ls_StateTag, sizeof(ls_StateTag))
  LS_W(&n, sizeof(n))
  LS_W(&s, sizeof(s))
  return world_SaveTables(f, LS_STATE_TABLES) && ls_WriteScripts(f);
}
/* the port's local trailer (docs/saves.md): this machine's view of the game, behind the shared part. Its length and
   its tag end the file, so that a reader finds it from there (ls_FindLocal) and a comparison of the machines' saves
   leaves it out */
static const char ls_LocalTag[8] = {'R', 'G', 'X', 'L', 'O', 'C', 'L', '3'};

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
  unsigned int rand; /* rand()'s state, which presentation and other local draws move on one machine alone */
  GVCANNON cannon;   /* the cannon window's sliders, aim and selection, which the shared part holds fixed */
} LSLOCAL;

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

/* the quick list in the save's place: none, its keys in the local trailer */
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
  n = ls_EventsById(boxes, 1, 0);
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
/* the save's bytes data end in the trailer's tag */
static int ls_EndsInLocal(const unsigned char *data, unsigned int size) {
  return size >= sizeof(ls_LocalTag) + sizeof(unsigned int) &&
         memcmp(data + size - sizeof(ls_LocalTag), ls_LocalTag, sizeof(ls_LocalTag)) == 0;
}
unsigned int ls_SharedSize(const unsigned char *data, unsigned int size) {
  unsigned int len;

  if (!ls_EndsInLocal(data, size))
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
  unsigned int rec = sizeof(LSLOCAL);

  ls_HasLocal = 0;
  if (shared == size)
    return 0;
  if (len < rec)
    return 0;
  memcpy(&ls_Local, data + shared, rec);
  if (ls_Local.blds < 0 || ls_Local.blds > 0x100 || len < rec + ls_Local.blds * sizeof(LSLOCALBLD))
    return 0;
  ls_LocalBlds = (const LSLOCALBLD *)(data + shared + rec);
  ls_LocalBoxes = (const unsigned char *)(ls_LocalBlds + ls_Local.blds);
  ls_LocalBoxesSize = len - rec - ls_Local.blds * sizeof(LSLOCALBLD);
  ls_HasLocal = 1;
  return 1;
}
/* the reader of ls_WriteGameState: a block of another tag or length fails the load */
static int ls_ReadGameState(VFSFILE *h) {
  char tag[sizeof(ls_StateTag)];
  unsigned int n;
  LSSTATE s;
  int k;

  if (!LS_RD(tag, sizeof(tag)) || memcmp(tag, ls_StateTag, sizeof(tag)) != 0 || !LS_RD(&n, sizeof(n)) ||
      n != sizeof(s) || !LS_RD(&s, sizeof(s)) || world_LoadTables(h, LS_STATE_TABLES) == 0 || ls_ReadScripts(h) == 0)
    return 0;
  for (k = 0; k < AI_HOME_SLOTS; k++)
    ai_SetHomeChar(k, s.homeChars[k]);
  srand(ls_HasLocal ? ls_Local.rand : 0);
  ai_nSeedMission = s.mission;
  anm_SetState(&s.anm);
  netrec_SetMinuteUnits(s.minuteUnits);
  he_SetTownDayDue(s.townDayDue);
  amt_Flip = s.applicantFlip;
  cm_TakeLoadedRuns();
  netsum_Trace("load: the game's tick %u, %u units into its minute, %u draws of the simulation's generator",
               tb_GameTicks, s.minuteUnits, simrng_Draws());
  return 1;
}
/* 0x51c950, loads a save game: resets the game, reads the header into ls_LoadedHeader (LS_VERSION, or a city file of
   the original's, ls_LoadCity and ls_IsCity) and the fixed globals, then the readers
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

/* the header hd is a map-only save of the original's city files' versions, whose records are read field by field */
static int ls_IsCity(const LSHDR *hd) {
  return (hd->flags & 2) != 0 && hd->version >= LS_CITY_OLDEST && hd->version <= LS_CITY_NEWEST;
}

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
  if (!ok)
    netsum_Trace("load: the save of %u bytes cannot be loaded (its version 0x%x, this build's 0x%x)", size,
                 h != 0 ? ls_LoadedHeader.version : 0, LS_VERSION);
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

#define LS_SNAPSHOT_MAX 0x4000000

/* the save's path and header stay the game's: the menus' and the next save's */
unsigned char *ls_SnapshotWrite(unsigned int *size) {
  LSSAVE path = ls_stPathSave;
  unsigned char *buf, *fit;
  VFSFILE *f;
  int ok, n;

  *size = 0;
  buf = (unsigned char *)malloc(LS_SNAPSHOT_MAX);
  f = buf != 0 ? vfs_MemOpen(buf, LS_SNAPSHOT_MAX, "wn") : 0;
  if (f == 0) {
    free(buf);
    return 0;
  }
  ok = ls_SaveGameTo(f, "snapshot", GAME_SOLO() ? 1 : 5);
  n = vfs_fclose(f);
  ls_stPathSave = path;
  if (!ok || n <= 0 || n >= LS_SNAPSHOT_MAX) {
    free(buf);
    return 0;
  }
  fit = (unsigned char *)realloc(buf, (size_t)n);
  *size = (unsigned int)n;
  return fit != 0 ? fit : buf;
}

/* loads as a game's start does, outside the running game (ai_GameState 0): a scene loaded then draws no frame, which
   would run the turns' ticks inside the load. Only over the town's game frame with no view open (sv_ViewsClosed), as a
   load from the menu: a view's frames would go on over the loaded game with what they held of the old one */
static int ls_LoadInPlace(unsigned char *data, unsigned int size) {
  LSSAVE path = ls_stPathSave;
  LSHDR hd = ls_LoadedHeader;
  unsigned char state = ai_GameState;
  int ok;

  sv_ClosePanel();
  sv_ResetSelection();
  sv_SelectedChrPtr = 0;
  main_FreeTownView();
  anm_Alloc(); /* the animals' records name bodies the load deletes; the save holds them */
  ls_InSession = 1;
  ai_GameState = 0;
  ok = ls_LoadGameMemory(data, size);
  if (ok)
    init_LoadTypeBScene(); /* as the game's start does (main.c): else the simulation's first need would load it */
  ai_GameState = state;
  ls_InSession = 0;
  sv_SetupWeather(&ai_Clock, 0);
  ls_stPathSave = path;
  ls_LoadedHeader = hd;
  return ok;
}

int ls_SnapshotLoad(unsigned char *data, unsigned int size) {
  if (!sv_ViewsClosed()) {
    netsum_Trace("snapshot: not loaded: a view is open above the town");
    return 0;
  }
  return ls_LoadInPlace(data, size);
}

int ls_ResyncLoad(unsigned char *data, unsigned int size) {
  unsigned char *own;
  unsigned int n;
  int ok = 0;

  if (!sv_ViewsClosed())
    return 0;
  own = ls_SnapshotWrite(&n);
  if (own != 0 && ls_FindLocal(own, n) != 0) {
    ls_OwnLocal = 1;
    ok = ls_LoadInPlace(data, size);
    ls_OwnLocal = 0;
  }
  ls_HasLocal = 0;
  free(own);
  return ok;
}

static int ls_SnapshotEvery, ls_SnapshotMinutes, ls_SnapshotDue;

void ls_SnapshotConfigure(const char *cmd) {
  const char *p = strstr(cmd, "SNAPSHOTTEST=");

  if (p != 0)
    ls_SnapshotEvery = atoi(p + strlen("SNAPSHOTTEST="));
}

/* the names of the parts (name=value) whose values differ between the summary lines a and b, which have the same
   parts in the same order, into out; a and b are cut up. The view's part (loc) is left aside: a load lets go of an
   event's send slot and display and makes them anew (docs/saves.md, snapshots) */
static void ls_PartsApart(char *a, char *b, char *out, int size) {
  char *x, *y, *ctxA, *ctxB, *eq;
  int used = 0;

  out[0] = 0;
  x = strtok_s(a, " \r\n", &ctxA);
  y = strtok_s(b, " \r\n", &ctxB);
  for (; x != 0 && y != 0; x = strtok_s(0, " \r\n", &ctxA), y = strtok_s(0, " \r\n", &ctxB)) {
    eq = strchr(x, '=');
    if (strcmp(x, y) == 0 || eq == 0 || used + (int)(eq - x) + 2 >= size || strncmp(x, "loc=", 4) == 0)
      continue;
    used += sprintf(out + used, "%s%.*s", used != 0 ? " " : "", (int)(eq - x), x);
  }
}

void ls_SnapshotMinute(void) {
  static char before[0x800], after[0x800], apart[0x200];
  LARGE_INTEGER t0, t1, t2, freq;
  unsigned char *data;
  unsigned int size;
  int ok;

  if (ls_SnapshotEvery <= 0)
    return;
  if (++ls_SnapshotMinutes % ls_SnapshotEvery == 0)
    ls_SnapshotDue = 1;
  if (!ls_SnapshotDue || cm_FightsRunning())
    return;
  /* a view open waits, as a fight does: closed, it would end a player's action early and change the game tested */
  if (!sv_ViewsClosed())
    return;
  ls_SnapshotDue = 0;
  netsum_State(before, sizeof(before));
  QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&t0);
  data = ls_SnapshotWrite(&size);
  QueryPerformanceCounter(&t1);
  ok = data != 0 && ls_SnapshotLoad(data, size);
  QueryPerformanceCounter(&t2);
  free(data);
  if (!ok) {
    netsum_Trace("snapshot: year %d %02u:%02d: %s", ai_Clock.year, ai_Clock.hour, ai_Clock.min,
                 data == 0 ? "cannot be written" : "cannot be loaded");
    return;
  }
  netsum_State(after, sizeof(after));
  ls_PartsApart(before, after, apart, sizeof(apart));
  netsum_Trace("snapshot: year %d %02u:%02d: %u bytes, written in %.1f ms, loaded in %.1f ms; the state after the "
               "load %s%s",
               ai_Clock.year, ai_Clock.hour, ai_Clock.min, size,
               (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)freq.QuadPart,
               (double)(t2.QuadPart - t1.QuadPart) * 1000.0 / (double)freq.QuadPart,
               apart[0] != 0 ? "differs from the state before in: " : "is the state before", apart);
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

/* the port's: the town's walk map as its last build made it (d3_sm.c d3sm_Build): its cells a side (0 none), origin,
   cell size, heights and ground types. A build stamps the scene's objects as they then stand, the carts among them,
   which have moved on since. So the load's own build differs, and the walks would step on another map until the
   next build; the load puts the saved map over it (ls_PutTownGround) */
static int ls_WriteTownGround(VFSFILE *f) {
  D3SM *m = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;
  int n = m != 0 && m->entries != 0 && m->data != 0 ? m->size : 0;
  unsigned char *types;
  int k;

  LS_W(&n, 4)
  if (n == 0)
    return 1;
  LS_W(&m->origin, 0xc)
  LS_W(&m->cell, 0xc)
  LS_W(m->data, n * n)
  types = malloc((size_t)n * n);
  if (types == 0)
    return 0;
  for (k = 0; k < n * n; k++)
    types[k] = (unsigned char)m->entries[k].type;
  k = vfs_fwrite(types, n * n, 1, f) > 0;
  free(types);
  return k;
}

static struct {
  int size;
  D3VECTOR origin, cell;
  unsigned char *data, *types;
} ls_Ground;

static int ls_ReadTownGround(VFSFILE *f) {
  int n;

  free(ls_Ground.data);
  free(ls_Ground.types);
  memset(&ls_Ground, 0, sizeof(ls_Ground));
  LS_R(&n, 4)
  if (n <= 0)
    return 1;
  if (n > 0x400)
    return 0;
  ls_Ground.data = malloc((size_t)n * n);
  ls_Ground.types = malloc((size_t)n * n);
  if (ls_Ground.data == 0 || ls_Ground.types == 0)
    return 0;
  ls_Ground.size = n;
  LS_R(&ls_Ground.origin, 0xc)
  LS_R(&ls_Ground.cell, 0xc)
  LS_R(ls_Ground.data, n * n)
  LS_R(ls_Ground.types, n * n)
  return 1;
}

/* the saved walk map over the load's build, the default scene selected, its ground saved as built (ch.c
   ch_TakeTownGround) */
static void ls_PutTownGround(void) {
  D3SM *m = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;
  int k;

  if (ls_Ground.size != 0 && m != 0 && m->entries != 0 && m->data != 0 && m->size == ls_Ground.size) {
    m->origin.x = ls_Ground.origin.x;
    m->origin.y = ls_Ground.origin.y;
    m->origin.z = ls_Ground.origin.z;
    m->cell.x = ls_Ground.cell.x;
    m->cell.y = ls_Ground.cell.y;
    m->cell.z = ls_Ground.cell.z;
    memcpy(m->data, ls_Ground.data, (size_t)m->size * m->size);
    for (k = 0; k < m->size * m->size; k++)
      m->entries[k].type = ls_Ground.types[k];
    ch_TakeTownGround();
  }
  free(ls_Ground.data);
  free(ls_Ground.types);
  memset(&ls_Ground, 0, sizeof(ls_Ground));
}

static int ls_LoadGameFrom(VFSFILE *h) {
  /* a character's release leaves its job by a message (sv_MoveToGroup), which a load in its session would apply to
     the loaded game */
  cm_Mute(1);
  gm_ResetCharacters();
  ch_DeleteAll();
  /* the records cleared next delete a cart's body with it (gm_FreeObjectExtra) */
  gm_ForgetBodies();
  cm_Mute(0);
  ai_TownChar = 0;
  ai_JudgeCatholic = 0;
  ai_JudgeProtestant = 0;
  init_FreeScenes();
  if (ls_ReadSaveHeader(h, &ls_LoadedHeader) == 0 ||
      (ls_LoadedHeader.version != LS_VERSION && !(ls_City && ls_IsCity(&ls_LoadedHeader))) ||
      !LS_RD(&ai_Ids.nextObjectId, 4) || !LS_RD(&ai_Ids.nextEventId, 4) ||
      !LS_RD(&ai_Clock, 0xe) || !LS_RD(&ai_TownSlot, 1) ||
      !LS_RD(&ai_TownChar, 4) || !LS_RD(&ai_Ids.nextFamilyId, 4) ||
      !LS_RD(&ai_Ids.nextPlayerRecord, 4) || !LS_RD(&ai_CharCount, 4))
    goto close;
  if (ls_HasLocal)
    ls_ApplyLocalHeader(&ls_LoadedHeader);
  LS_RD(&ls_SpareInt, 4);
  LS_RD(&ai_UpdateInfo, sizeof(AIUPDATE)); /* 0xf89580 */
  if ((ls_LoadedHeader.flags & 2) == 0)
    ai_Difficulty = ls_LoadedHeader.difficulty;
  LS_RD(&ai_Ids.nextPartyId, 4);
  LS_RD(&ai_Ids.nextCrimeId, 4);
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
      (ls_Version == LS_VERSION && world_LoadTables(h, LS_OFFICES) == 0) ||
      (ls_Version < LS_VERSION && amt_LoadAemter(h) == 0) ||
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
  if (ls_ReadCrimes(h) == 0 || world_LoadTables(h, LS_RELATIONS) == 0 || world_LoadTables(h, LS_STATISTICS) == 0 ||
      ls_ReadAvatars((void *)h) == 0)
    goto close;
  if (ls_ReadEventTables(h) == 0)
    LS_CLOSEFAIL
  he_ShareLoadedEvents();
  if (world_LoadTables(h, LS_PARTIES) == 0)
    LS_CLOSEFAIL
  if (ls_ReadHistory(h) == 0)
    LS_CLOSEFAIL
  if (ls_ReadMessageQueues(h) == 0) {
    vfs_fclose(h);
    ls_FixupAfterLoad();
    return 0;
  }
  if (ls_ReadEnvironment(h) == 0 ||
      ls_FixupAfterLoad() == 0)
    goto close;
  if (ls_HasLocal) {
    gv_Cannon = ls_Local.cannon;
  } else {
    memset(&gv_Cannon, 0, sizeof(gv_Cannon));
    gv_Cannon.bld = -1;
  }
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  init_PrepareTownScene(1);
  init_RecreateQuadTree();
  if (ls_ReadBodies(h) == 0)
    LS_LOADFAIL
  /* the judges hold the netIds ls_ReadCharacters read into them (4 bytes each; port-side: the low half of a
     64-bit pointer) until they are looked up here */
  ai_JudgeCatholic = gm_FindChar((int)(intptr_t)ai_JudgeCatholic);
  ai_JudgeProtestant = gm_FindChar((int)(intptr_t)ai_JudgeProtestant);
  if (world_LoadTables(h, LS_MISSIONS) == 0)
    LS_LOADFAIL
  if (ls_HasLocal)
    memcpy(ai_Bookmarks, ls_Local.books, sizeof(ls_Local.books));
  if (world_LoadTables(h, LS_SETTINGS) == 0)
    LS_LOADFAIL
  if (world_LoadTables(h, LS_WALK) == 0)
    LS_LOADFAIL
  if (world_LoadTables(h, LS_HMT) == 0)
    LS_LOADFAIL
  if (world_LoadTables(h, LS_ROUTES) == 0)
    LS_LOADFAIL
  if (ls_ReadTownGround(h) == 0)
    LS_LOADFAIL
  if (ls_ReadGameTicks(h) == 0 || ls_ReadGameState(h) == 0)
    LS_LOADFAIL
  /* after the streams: the records' alloc handlers run in the events' region */
  he_RemakeLoadedTownSims();
  he_RemakeLoadedTownDay();
  he_MakeLoadedHumanEvents();
  vfs_fclose(h);
  sv_RefreshBanners();
  init_PrepareTownScene(1);
  ls_PutTownGround();
  init_AfterTownLoad();
  init_SetDetailLevel(d3_Terrain, 1);
  strcpy(ls_stPathSave.path, ls_LoadedHeader.title);
  netsum_Snapshot("load");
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
/* 0x51d3d0, reads the objects (after gm_ClearObjects cleared them): a save's walked block and the order of their
   lists (ls_ObjectOrder, which ls_FixupAfterLoad appends them in), a city file's records field by field into the
   first slots (ls_ReadCityObjects); an upgrade mark in a record's flags goes to the screen's marks
   (init_MarkUpgrade). The objects in use are counted in f3gm_ObjectCount. Returns 1, 0 when a read fails. */

static int ls_ReadCityObjects(VFSFILE *f);

int ls_ReadObjects(VFSFILE *f) {
  int i, n = 0;
  AIOBJ *o;

  gm_ClearObjects();
  ls_ObjectOrderCount = -1;
  if (ls_Version < LS_VERSION)
    return ls_ReadCityObjects(f);
  if (world_LoadTables(f, LS_OBJECTS) == 0)
    return 0;
  LS_R(&ls_ObjectOrderCount, 4)
  if (ls_ObjectOrderCount < 0 || ls_ObjectOrderCount > AI_MAX_OBJECTS) {
    netsum_Trace("load: %d objects in the lists' order, there are %d", ls_ObjectOrderCount, AI_MAX_OBJECTS);
    ls_ObjectOrderCount = -1;
    return 0;
  }
  if (ls_ObjectOrderCount > 0)
    LS_R(ls_ObjectOrder, ls_ObjectOrderCount * (int)sizeof(ls_ObjectOrder[0]))
  for (i = 0; i < AI_MAX_OBJECTS; i++) {
    o = &ai_Objects[i];
    if (o->proto == 0)
      continue;
    n++;
    if (ls_UpgradeMarkable(o) && (o->flags & AI_OBJ_UPGRADE_MARK) != 0) {
      o->flags &= ~AI_OBJ_UPGRADE_MARK;
      init_MarkUpgrade(o->objId);
    }
  }
  f3gm_ObjectCount = n;
  return 1;
}

/* a city file's objects: the count, then each record in the pieces of the original's writer */
static int ls_ReadCityObjects(VFSFILE *f) {
  int n, i;
  AIOBJ *o;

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
      o->cart.route = WORLD_REF_NONE; /* a city file holds no routes */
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
/* 0x51d550, reads the buildings (after gm_ClearBuildings cleared them): a save's walked blocks (LS_BUILDINGS), a
   city file's records field by field (ls_ReadCityBuildings); a building shows no smoke until its effect starts
   again; then the building sites ai_Bauplaetze (ai_NSites records). Returns 1, 0 when a read fails. */

static int ls_ReadCityBuildings(VFSFILE *f);

int ls_ReadBuildings(VFSFILE *f) {
  int k, i;

  gm_ClearBuildings();
  if (ls_Version < LS_VERSION) {
    if (ls_ReadCityBuildings(f) == 0)
      return 0;
  } else {
    if (world_LoadTables(f, LS_BUILDINGS) == 0)
      return 0;
    veg_ForgetModels();
    for (k = 0; k < AI_MAX_BUILDINGS; k++)
      if (ai_Buildings[k].type != 0)
        AI_BLD_VIEW(&ai_Buildings[k])->smokeEffect = -1;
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
/* a city file's buildings: for each of n AIBLD records the fields (treatment above 4 is reset to 2; the round sums
   from 0x10057), for the type 0x1e a new plant map (veg_AllocMap, 64 places, their models 0), for the types
   0x48 .. 0x4a / 0x4b .. 0x4d their graveyard / alchemist record (gv_ReadGraveyard / ahm_ReadRecord), else the 0x30
   kind bytes; then the work settings, travelWeight = 5000 and no smoke effect */

static int ls_ReadCityBuildings(VFSFILE *f) {
  int n, k, j;
  AIBLD *b;
  char c;
  int dummy;

  /* the port's: a city file holds no plant id counter, so every machine that loads it counts on from its plants
     alike (the original kept the process's count; its clients took the server's, src/zig/sim/README.md) */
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
    LS_R(&b->storePriceFactor, 4)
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
      if (gv_ReadGraveyard((void *)f, b) == 0)
        return 0;
    } else if (c == gb_DOMIZIL || c == gb_BURG || c == gb_SCHLOSS) {
      if (ahm_ReadRecord((void *)f, b) == 0)
        return 0;
    } else {
      LS_R(b->kindData, 0x30)
    }
    LS_R(&b->workSet, 0x10)
    b->travelWeight = 5000;
    AI_BLD_VIEW(b)->smokeEffect = -1;
  }
  return 1;
}
/* 0x51db00, reads the 16 player records gm_PlayerRecords (LS_PLAYERS); their views gm_PlayerViews take no camera and
   the day's odds until the local trailer gives this machine's (ls_ApplyLocalPlayer). A city file's are read by
   ls_ReadCityPlayerRecords. Returns 1, 0 when a read fails. */

int ls_ReadPlayerRecords(VFSFILE *f) {
  int k;

  if (ls_Version < LS_VERSION)
    return ls_ReadCityPlayerRecords(f);
  if (world_LoadTables(f, LS_PLAYERS) == 0)
    return 0;
  for (k = 0; k < 0x10; k++) {
    memset(&gm_PlayerViews[k], 0, sizeof(gm_PlayerViews[k]));
    gm_PlayerViews[k].duelBias = ls_DayOdds[0];
    gm_PlayerViews[k].tavernChance = ls_DayOdds[1];
    gm_PlayerViews[k].pokerChance = ls_DayOdds[2];
  }
  return 1;
}
/* a city file's player records and their views, the fields one by one (pokerChance = 1.0 below 0x10056) */
static int ls_ReadCityPlayerRecords(VFSFILE *f) {
  int k, i;
  int unused; /* the save's three ints no reader took */

  for (k = 0; k < 0x10; k++) {
    LS_R(&gm_PlayerRecords[k].familyId, 2)
    LS_R(gm_PlayerRecords[k].familyName, 0x10)
    LS_R(&gm_PlayerRecords[k].burglaryTakings, 4)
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
    LS_R(&gm_PlayerRecords[k].buildPaid, 4)
    LS_R(&gm_PlayerViews[k].duelBias, 4)
    LS_R(&gm_PlayerViews[k].tavernChance, 4)
    LS_R(&gm_PlayerRecords[k].missionMoney[4], 4)
    LS_R(&gm_PlayerRecords[k].coursesFinished, 4)
    LS_R(&unused, 4)
    LS_R(&gm_PlayerRecords[k].officeSentences, 4)
    if (ls_Version >= 0x10056) {
      LS_R(&gm_PlayerViews[k].pokerChance, 4)
    } else {
      gm_PlayerViews[k].pokerChance = 1.0f;
    }
    for (i = 0; i < LS_CITY_JOB_GROUPS; i++)
      LS_R(&gm_PlayerRecords[k].jobByGroup[i], 1)
    LS_R(&gm_PlayerViews[k].camAngle, 4)
    LS_R(&gm_PlayerViews[k].camPos, 0x10)
    LS_R(&gm_PlayerViews[k].camRot, 0xc)
    LS_R(&unused, 4)
    LS_R(&unused, 4)
  }
  return 1;
}
/* 0x51de70, reads the characters (the counterpart of the header writer 0x5194c0 and the character writer 0x51a4b0):
   ai_PlayerId, ai_CharCount, the two judge pointers ai_JudgeCatholic / ai_JudgeProtestant and the eight slots of
   ai_KindBChars, then a save's walked table (LS_CHARS) or a city file's ai_CharCount records of the 0x21c bytes of
   ai_Chars (the id word first, it picks the record), field by field (the reference fields +0x54 / +0x18c get their
   base 0x59a / 0x639 added, the original's flag words skipped). A city file holds the buildings' and the job's ids,
   a save the job's (ls_FixSavedChar), which ls_FixupAfterLoad turns back. Returns 1, 0 when a read fails. */

int ls_ReadCharacters(VFSFILE *f) {
  int cnt;
  int i, k;
  unsigned short
      id;    /* the id word at the start of a record: it picks the record */
  int model; /* a city file's body's place in its order: not kept */
  AICHAR *c;

  LS_R(&ai_PlayerId, 2)
  LS_R(&cnt, 4)
  ai_CharCount = cnt;
  LS_R(&ai_JudgeCatholic, 4)
  LS_R(&ai_JudgeProtestant, 4)
  for (i = 0; i < 8; i++)
    LS_R(&ai_KindBChars[i], 4)
  if (ls_Version == LS_VERSION) {
    if (world_LoadTables(f, LS_CHARS) == 0)
      return 0;
    cnt = 0;
  }
  for (i = 0; i < cnt; i++) {
    LS_R(&id, 2)
    c = &ai_Chars[id];
    c->id = id;
    LS_R(&c->partyId, 4)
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
    LS_R(&c->deathYear, 2)
    LS_R(&c->ailments, 4)
    LS_R(c->firstName, 0x10)
    LS_R(c->familyName, 0x10)
    LS_R(&c->familyId, 2)
    LS_R(&c->crestPicture, 4)
    c->crestPicture += AI_CREST_PICTURE;
    LS_R(&c->familyGeneration, 1)
    LS_R(c->relatives, 0x20)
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
    LS_R(&c->jobDays, 4)
    c->job = 0; /* the job id, resolved after the load */
    LS_R(&c->job, 4)
    LS_R(&c->jobKind, 1)
    LS_R(&c->portrait, 4)
    c->portrait += 0x639;
    LS_R(&c->apPerRoundShown, 4)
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
    {
      /* the original's flag words: a city's characters start without flags */
      unsigned int words[2];

      LS_R(words, sizeof(words))
    }
    LS_R(&c->loyalty, 4)
    LS_R(c->worthHistory, 0x10)
    LS_R(&c->moneyDesireRate, 4)
    LS_R(&c->aiConduct, 4)
    LS_R(&c->goodsMask, 4)
    LS_R(&c->avatarId, 4)
    LS_R(&c->weaponWear, 1)
    LS_R(&model, 4)
    LS_R(c->ownName, 0x18)
    LS_R(&c->feudRival, 4)
    LS_R(&c->feudStartMemory, 1)
    LS_R(&c->feudStep, 1)
    LS_R(&c->feudLength, 1)
    LS_R(&c->warActionMask, 1)
    LS_R(&c->actionMask, 1)
  }
  ai_LocalHuman = ai_PlayerId < AI_MAX_CHARS ? (int)ai_Chars[ai_PlayerId].netId : -1;
  return 1;
}
/* the universe of the scene a body's key names, reserved as play reserved it: the key is the body's shared place,
   and its building and room may name another scene (a country site's workers stand in its outdoor scene, their room
   a hut). The building bld and room part are taken when they are of the key's kind, else the first of it; -1 for a
   key of no building or object kind, or none of its kind */
static int ls_BodyUniverse(int key, AIBLD *bld, AIOBJ *part) {
  int kind, k;

  if (key == 0)
    return D3_DEFAULT_SCENE;
  if (key >= INIT_SCENE_KEY_BUILDING && key < INIT_SCENE_KEY_BUILDING + (int)sizeof(init_BuildingUniverse)) {
    kind = key - INIT_SCENE_KEY_BUILDING;
    if (bld != 0 && ai_BldProtos[bld->type].kind == kind)
      return init_BuildingSceneUniverse(bld);
    for (k = 0; k < AI_MAX_BUILDINGS; k++)
      if (ai_Buildings[k].type != 0 && ai_BldProtos[ai_Buildings[k].type].kind == kind)
        return init_BuildingSceneUniverse(&ai_Buildings[k]);
    return -1;
  }
  if (key >= INIT_SCENE_KEY_OBJECT && key < INIT_SCENE_KEY_OBJECT + (int)sizeof(init_ObjectUniverse)) {
    kind = key - INIT_SCENE_KEY_OBJECT;
    if (part != 0 && part->proto == kind)
      return init_ObjectSceneUniverse(part);
    for (k = 0; k < AI_MAX_OBJECTS; k++)
      if (ai_Objects[k].proto == kind)
        return init_ObjectSceneUniverse(&ai_Objects[k]);
    return -1;
  }
  return -1;
}

/* the engine's objects of the body in slot i, whose record the load read, made again: its model in its scene (the
   universe of its building and room) at its place and angles, its owner's name and marks, the objects in its hands,
   its animations (ch.c ch_PutAnims) and a cart's cart. The record stays as the save holds it, unpaused */
static void ls_MakePuppet(int i) {
  static CHARACTER rec;
  CHARACTER *ch;
  AIBLD *bld;
  AIOBJ *part, *o = 0;
  AICHAR *c = 0, *keeper;
  D3OBJECT *cart;
  unsigned char colour;
  char buf[0x80], file[0x104], path[0x104];
  char *u;
  int uni, k, animal = -1;

  rec = ch_Bodies[i];
  if ((ch = ch_AllocAt(i)) == 0)
    return;
  if (ls_BodyOwners[i] >= LS_OWNER_ANIMAL && ls_BodyOwners[i] < LS_OWNER_FIGURE)
    animal = ls_BodyOwners[i] - LS_OWNER_ANIMAL;
  else if (ls_BodyOwners[i] > 0 && ls_BodyOwners[i] < LS_OWNER_ANIMAL)
    c = &ai_Chars[ls_BodyOwners[i] - 1];
  else if (ls_BodyOwners[i] < 0)
    o = &ai_Objects[-ls_BodyOwners[i] - 1];
  part = 0;
  bld = gm_BuildQuery(1, 1, rec.group);
  if (bld != 0)
    part = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 1, rec.scriptGroup);
  uni = ls_BodyUniverse(rec.sceneKey, bld, part);
  if (uni < 0 && bld != 0)
    uni = part != 0 && part->proto != ob_AUSSEN_RAUM ? init_ObjectSceneUniverse(part) : init_BuildingSceneUniverse(bld);
  else if (uni < 0)
    uni = D3_DEFAULT_SCENE;
  d3if_SelectScene(uni, 1);
  sprintf(buf, "%s_%s", rec.modelStem, rec.animSet);
  if (strstr(buf, "hozfaeller") != 0)
    sprintf(buf, "holzfaeller_%s", rec.animSet);
  sprintf(file, "*%s.bgf", buf);
  strupr(file);
  if (vfs_GetPath(file, vfs_Root, vfs_Root, path) == 0 && c != 0) {
    c->ownName[0] = 0;
    strcpy(rec.modelStem, gm_CharNameRecord(c->id)->name);
    u = strrchr(rec.modelStem, '_');
    if (u != 0) {
      strcpy(rec.animSet, u + 1);
      *u = 0;
    }
    sprintf(buf, "%s_%s", rec.modelStem, rec.animSet);
  }
  ch_CreateMesh(ch, buf, d3_WorldVec(&rec.pos));
  *ch = rec;
  /* single player's cutscene pauses the shared bodies and its end resumes them (cmscene.c cm_PauseSceneChars); a
     load runs no cutscene that would */
  ch->flags &= ~CH_PAUSED;
  if (CH_OBJ(ch) == 0)
    return;
  if (d3t_SceneIndex(ch_Scene(ch)) != uni)
    netsum_Trace("load: body %d of scene key %d is made in scene %d", i, ch->sceneKey, uni);
  ch_MoveBody(ch, d3_WorldVec(&ch->pos));
  ch_TurnBody(ch, d3_WorldVec(&ch->rot));
  if (c != 0) {
    sprintf(CH_OBJ(ch)->name, "sp_%i", c->netId);
    CH_OBJ(ch)->owner = c;
    CH_OBJ(ch)->pickId = c->id | 0x3000000;
    AI_SCENE(c) = ch;
  } else if (o != 0) {
    init_HookObject(CH_OBJ(ch), o, 1);
    sprintf(CH_OBJ(ch)->name, "sp_%i", o->objId);
    AI_OBJ_VIEW(o)->sceneObj = ch;
  } else if (animal >= 0) {
    CH_OBJ(ch)->mask = 0;
    anm_SetBody(animal, ch);
  } else if (ls_BodyOwners[i] == LS_OWNER_FIGURE) {
    memset(CH_OBJ(ch)->name, 0, sizeof(CH_OBJ(ch)->name));
    strncpy(CH_OBJ(ch)->name, ch->model, sizeof(ch->model));
  }
  for (k = 0; k < 3; k++)
    if (rec.hands[k][0] != 0)
      ch_SetHandObject(ch, k + 1, rec.hands[k]);
  memcpy(ch->hands, rec.hands, sizeof(ch->hands));
  ch_PutAnims(ch);
  if (o != 0) {
    if (o->proto == ob_KARREN)
      cart = d3_CreateObject(0, d3_WorldVec(&ch->pos), d3_WorldVec(&ch->rot), "ob_KARREN_klein");
    else if (o->proto == ob_KARREN_MITTEL)
      cart = d3_CreateObject(0, d3_WorldVec(&ch->pos), d3_WorldVec(&ch->rot), "ob_KARREN_mittel");
    else if (o->proto == ob_KARREN_GROSS)
      cart = d3_CreateObject(0, d3_WorldVec(&ch->pos), d3_WorldVec(&ch->rot), "ob_KARREN_GROSS");
    else
      cart = 0;
    if (cart != 0) {
      keeper = gm_ObjectOwnerChar(o);
      if (keeper != 0 && keeper->crestPicture != 0 && (keeper->kind == AICHAR_COMPUTER || ai_IsHuman(keeper)))
        colour = (unsigned char)keeper->crestPicture + 'g';
      else
        colour = 0;
      d3if_SelectTextureSet(cart, cart->info, colour, 1);
      ch_AttachTransport(ch, cart);
      cart->mask = 1;
      init_HookObject(cart, o, 1);
      if (ch->anim.carting) {
        /* the attach put the cart behind the body anew */
        ch->anim.cart = rec.anim.cart;
        d3_SetObjectPos(cart, d3_WorldVec(&ch->anim.cart.pos));
        d3_SetObjectRot(cart, d3_WorldVec(&ch->anim.cart.rot));
        ch_Puppet(ch)->transport->pos = *d3_WorldVec(&ch->anim.cart.bodyPos);
      }
    }
  }
  if (ch_Flag(ch, CH_HIDDEN))
    ch_SetVisible(ch, 0);
}

/* the scenes the saved actions go to, reserved as play reserved them when it queued the actions: a move to a scene
   whose key names no universe fails (ch.c ch_ActMove2Universe) */
static void ls_ReserveActionScenes(void) {
  const CHACTION *a;
  int i;

  for (i = 0; i < CH_QUEUE; i++) {
    a = &ch_Queue[i];
    if (a->type == 0x33)
      ls_BodyUniverse(a->move.scene, 0, 0);
    else if (a->type == 0x34)
      ls_BodyUniverse(a->gate.scene, 0, 0);
    else if (a->type == 0x39)
      ls_BodyUniverse(a->walkToDummy.scene, 0, 0);
  }
}

/* reads what ls_WriteBodies writes: the records are taken as they are, the walks' paths put beside their actions
   and every held body's engine objects made (ls_MakePuppet); the actions' scene objects and step frames, each
   machine's, start none */
static int ls_ReadBodies(VFSFILE *f) {
  static int figures[CH_SHARED_MAX];
  int i, n, owner, saved, nFigures = 0;

  for (i = 0; i < CH_SHARED_MAX; i++)
    if (ch_List[i] != 0) {
      netsum_Trace("load: body %d was made before the bodies were read", i);
      return 0;
    }
  for (i = 0; i < CH_QUEUE; i++) {
    ch_DropWalkPath(&ch_Queue[i]);
    ch_ActionObjects[i] = 0;
    ch_StepFrames[i] = 0;
    ch_SoundsMuted[i] = 0;
  }
  if (world_LoadTables(f, LS_BODIES) == 0)
    return 0;
  memset(ls_BodyOwners, 0, sizeof(ls_BodyOwners));
  for (;;) {
    LS_R(&i, 4)
    if (i == -1)
      break;
    LS_R(&owner, 4)
    if (i < 0 || i >= CH_SHARED_MAX || owner < -AI_MAX_OBJECTS || owner > LS_OWNER_FIGURE)
      return 0;
    ls_BodyOwners[i] = owner;
    if (owner == LS_OWNER_FIGURE)
      figures[nFigures++] = i;
  }
  for (;;) {
    LS_R(&i, 4)
    if (i == -1)
      break;
    LS_R(&n, 4)
    if (i < 0 || i >= CH_QUEUE || n <= 0 || n > 0x10000)
      return 0;
    CH_WALK_PATH(&ch_Queue[i]) = mem_Alloc(n * (int)sizeof(CHPATHPT), "ls:ls_ReadBodies");
    LS_R(CH_WALK_PATH(&ch_Queue[i]), n * (int)sizeof(CHPATHPT))
  }
  saved = d3_CurrentScene;
  ls_ReserveActionScenes();
  for (i = 0; i < CH_SHARED_MAX; i++)
    if (ch_Bodies[i].id == i && ls_BodyOwners[i] != LS_OWNER_FIGURE)
      ls_MakePuppet(i);
  for (i = 0; i < nFigures; i++)
    if (ch_Bodies[figures[i]].id == figures[i])
      ls_MakePuppet(figures[i]);
  d3if_SelectScene(saved, 1);
  return 1;
}
/* 0x51f080, reads what ls_WritePlayerSlots writes: the markets and the towns (LS_TOWNS), then the towns' yearly
   inhabitants; a city file's by ls_ReadCityTowns. Returns 1, 0 when a read fails. */

int ls_ReadPlayerSlots(VFSFILE *f) {
  if (ls_Version < LS_VERSION)
    return ls_ReadCityTowns(f);
  if (world_LoadTables(f, LS_TOWNS) == 0)
    return 0;
  LS_R(gm_TownInhabitants, sizeof(gm_TownInhabitants))
  return 1;
}
/* a city file's markets and towns: the record count of the town markets, the five
   markets of gm_Markets (four header words, then that many goods records with the fields +0 (2 bytes), +4, +8, +0xc,
   +0x20, +0x24, +0x30, +0x34, +0x38, +0x3c (2 bytes), +0x2c), then the four town slots of ai_Towns field by field; a
   market's splendour and its factor, a goods record's +0xc and a town's
   fields that nothing reads are skipped (LS_TOWN_GAP_*), the yearly inhabitants go to gm_TownInhabitants. Finally the
   town text of the first slot ("_STADTAUSWAHL_<name>_INFO+0", upper case, txt_FindKey) is copied to its townName, the
   slot's own name when there is none */
static int ls_ReadCityTowns(VFSFILE *f) {
  char skip[LS_TOWN_GAP_REST];
  int n;
  int b, j, k;
  GMMARKET *blk;
  GMTOWN *t;
  char buf[0x100];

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
    LS_R(&t->mapOffsetX, 4)
    LS_R(&t->mapOffsetY, 4)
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
/* 0x51fb80, the save game's reader of the avatar table: forwards to gv_ReadAvatars (0x4ed270) */

int ls_ReadAvatars(void *f) { return gv_ReadAvatars(f); }
/* 0x51fb90, the load game step that reads the event tables (the counterpart of ls_WriteEventTables): the count
   and then each of the n used HEEVENT records of he_Evts (kind, id, chr, netId, from, the 12 words, the three
   clocks, stage, opts, the eight ids, the text's size and buffer (mem_Alloc "messagebox")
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
  LS_R(rec->ids, sizeof(rec->ids))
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
  static HEEVENT *listed[HE_ALL_EVENTS];
  int n, size2, i, k;

  he_FreeEvents();
  he_EventTop = 0;
  he_QuickTop = 0;
  he_EventCnt = 0;
  if (world_LoadTables(f, LS_EVENTS) == 0)
    return 0;
  he_TakeLoadedRecords();
  LS_R(&n, 4)
  LS_R(&size2, 4)
  for (i = 0; i < n; i++)
    if (ls_ReadEvent(f, size2) == 0)
      return 0;
  if (ls_ReadLocalBoxes() == 0)
    return 0;
  /* the event bar's records in the order of their ids, the message boxes last, as they were read before */
  for (k = 0; k < 2; k++) {
    n = ls_EventsById(listed, k, 0);
    for (i = 0; i < n && he_QuickTop < 0x100; i++)
      if ((listed[i]->opts & 8) != 0)
        he_QuickList[he_QuickTop++] = listed[i];
  }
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
/* 0x520200, reads the history (hst.c) part of a save game, the counterpart of ls_WriteHistory 0x51c450: whether the
   texts show (then hst_LoadPlayerTexts opens the player's texts), the lists their commands picked and the offset of
   the next text (hst_TextCurrent from hst_TextFirst). Returns 1, 0 when a read fails. */

int ls_ReadHistory(VFSFILE *f) {
  int n;

  if (world_LoadTables(f, "hst_TextsOn") == 0)
    return 0;
  hst_LoadPlayerTexts();
  if (world_LoadTables(f, "hst_Lists") == 0)
    return 0;
  LS_R(&n, 4)
  hst_TextCurrent = hst_TextFirst + n;
  return 1;
}
#define LS_MSG_SET(dst, idx, table)                                            \
  if ((int)(idx) == -1)                                                        \
    (dst) = 0;                                                                 \
  else                                                                         \
    (dst) = &(table)[(                                                         \
        int)(idx)]; /* a saved record index back to its record (-1: none) */
/* 0x520310, reads cm's message queues, the counterpart of ls_WriteMessageQueues 0x51c560: the 0x2000 records of
   cm_RecvPool and the heads cm_RecvQueue / cm_RecvFree, then the 0x8000 records of cm_SendRing and its head
   cm_SendQueue, cm_LastSeq, as many states of cm_SendStates, the group bounds cm_GroupFirstSeq / cm_GroupEndSeq and
   the three ids cm_LastCharId / cm_LastBuildingId / cm_LastObjectId. The records' prev / next and the heads are saved
   as record indices (-1 for none) and turned back into pointers. Returns 1, 0 when a read fails. */

static int ls_SkipMessageQueues(VFSFILE *f) {
  G17MSG m;
  G17STAT st;
  int i, n;

  for (i = 0; i < 0x2000 + 2; i++)
    LS_R(&m, i < 0x2000 ? sizeof(G17MSG) : 4)
  for (i = 0; i < CM_SEND_SLOTS + 2; i++)
    LS_R(&m, i < CM_SEND_SLOTS ? sizeof(G17MSG) : 4)
  for (i = 0; i < CM_SEND_SLOTS; i++)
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
  for (i = 0; i < CM_SEND_SLOTS; i++) {
    LS_R(&cm_SendRing[i], sizeof(G17MSG))
    LS_MSG_SET(cm_SendRing[i].prev, cm_SendRing[i].prevIdx, cm_SendRing)
    LS_MSG_SET(cm_SendRing[i].next, cm_SendRing[i].nextIdx, cm_SendRing)
  }
  LS_R(&n, 4)
  LS_MSG_SET(cm_SendFifo_ptr, n, cm_SendRing)
  LS_R(&cm_TailSeqNo, 4)
  for (i = 0; i < CM_SEND_SLOTS; i++)
    LS_R(&cm_TxStates_tbl[i], sizeof(G17STAT))
  LS_R(&cm_FirstSeqGroup, 4)
  LS_R(&cm_GroupEndSeqNo, 4)
  cm_LastCharId = 0;
  LS_R(&cm_LastCharId, 4)
  LS_R(&cm_LastBuildingId, 4)
  LS_R(&cm_LastObjectId, 4)
  return 1;
}
/* the reader of ls_WriteEnvironment: the weather and the wind, then the effects, whose views then report to their
   owners (gv_TakeLoadedEffects); 1, 0 when a read fails */

int ls_ReadEnvironment(VFSFILE *f) {
  if (world_LoadTables(f, LS_WEATHER " " LS_EFFECTS) == 0)
    return 0;
  gv_TakeLoadedEffects();
  return 1;
}
/* 0x5206b0, the fix-up after a load, the counterpart of ls_RefsToIds 0x519a00 before a save: it turns the loaded ids
   back into pointers: the town's character (ai_TownChar = gm_FindChar, 0 = fail), the market building (ai_MarketRef, by
   gm_BuildQuery (1, 5, 10)), the eight kind 0xb characters (ai_KindBChars), the reference fields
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
  for (i = 0; i < 8; i++)
    ai_KindBChars[i] = gm_FindChar((int)ai_KindBChars[i]);
  for (i = 0; i < 768; i++) {
    c = &ai_Chars[i];
    if (c->id != 0xffff) {
      /* a city file holds the buildings' ids; a save their references, the buildings walked in their slots */
      if (ls_Version != LS_VERSION) {
        bld = 0;
        if ((int)c->workplace != -1)
          gm_FindById(&bld, 0, 0, (int)c->workplace);
        c->workplace = ai_BuildingRef(bld);
        bld = 0;
        if ((int)c->residence != -1)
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
  for (i = 0; i < (ls_ObjectOrderCount >= 0 ? ls_ObjectOrderCount : AI_MAX_OBJECTS); i++) {
    AIBLD *
        bld; /* what gm_FindById finds for an id: a building, an object or a character */
    AIOBJ *obj;
    AICHAR *chr;

    o = &ai_Objects[ls_ObjectOrderCount >= 0 ? ls_ObjectOrder[i] : i];
    if (o->proto == 0)
      continue;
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
  ls_ObjectOrderCount = -1;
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
    if (j->kind == HE_OBJEKT_BAUEN || j->kind == HE_GEBAEUDE_BAUEN) {
      /* nothing (the original tests the kind 0xc first and leaves it alone). The port's: a construction site stays
         as the saved scene holds it, the original showed its stage again (he_ShowConstruction). That pass skips a
         shown light, which its parent's later stage hides in one pass and its own name shows in the next, so one
         more pass turned such lights over */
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
      if (cm_TxStates_tbl[i].kind == CM_SLOT_EVENT)
        cm_TxStates_tbl[i].world = he_EventRef(he_FindEvent(1, 1, cm_TxStates_tbl[i].value));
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

int ls_ResyncSend(const unsigned char *data, unsigned int size) {
  unsigned int whole = (size + 0x7f) & ~0x7fu;
  char *buf = (char *)calloc(whole, 1);

  if (buf == 0)
    return 0;
  memcpy(buf, data, size);
  ls_SendBlocks(buf, (int)whole);
  free(buf);
  return 1;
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
   (header flag bit 1) of LS_VERSION or a city file of the original's (ls_IsCity), the globals as ls_LoadGame does
   (the id counters, the clock, the own player and its character, the counters, the update block, the party / crime
   ids), then the objects, buildings, player records and characters (the characters of kind 6 become kind 5), the
   town slots, the offices, the scene (unless header flag bit 2) and the fix-up. Closes the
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
  if ((hdr.flags & 2) == 0 || (hdr.version != LS_VERSION && !ls_IsCity(&hdr)))
    LS_LOADFAIL
  if (!LS_RD(&ai_Ids.nextObjectId, 4) || !LS_RD(&ai_Ids.nextEventId, 4) ||
      !LS_RD(&ai_Clock, 0xe) || !LS_RD(&ai_TownSlot, 1) ||
      !LS_RD(&ai_TownChar, 4) || !LS_RD(&ai_Ids.nextFamilyId, 4) ||
      !LS_RD(&ai_Ids.nextPlayerRecord, 4) || !LS_RD(&ai_CharCount, 4))
    LS_LOADFAIL
  LS_RD(&ls_SpareInt, 4);
  LS_RD(&ai_UpdateInfo, sizeof(AIUPDATE)); /* 0xf89580 */
  LS_RD(&ai_Ids.nextPartyId, 4);
  LS_RD(&ai_Ids.nextCrimeId, 4);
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
  if (ls_Version < LS_VERSION ? amt_LoadAemter(h) == 0 : world_LoadTables(h, LS_OFFICES) == 0)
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

