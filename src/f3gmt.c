/* f3gmt.c -- The game clock and the game data tables: buildings, objects, jobs and titles, prices, the tech tree and
   family helpers. */
struct CHARACTER;
struct CHTRANSPORT;
struct AICHAR;
#include "sdl3_string.h"
#include "d2_types.h"
#include "d3.h"
#include "f3gm_types.h"
#include "txt_views.h"
#include "d2.h"
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gv.h"
#include "di_input.h"
#include "data_views.h"
#include "amt.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
#define GM_INHABITANTS_TABLE(p) (gm_TownInhabitants[p])
#define GM_OBJ_PROTO_MASK                                                      \
  0xffffff /* the prototype reference's index bits of a scene object's pickId (D3OBJECT +0x48) */

#include "am_types.h"
#include "d3_types.h"
#include "amt_types.h"

#include "ai_types.h"
extern int gm_CntNodeTree;
void gm_FreeObjectExtra(struct AIOBJ *o);
unsigned short gm_ObjectOwnerNo(struct AIOBJ *o);
void gm_UpdateMarket(unsigned p, void *t);

struct AITIME; /* f3gm.h typedef; file-scope tag for the gm_AddTime prototype */
struct
    D3SURF; /* d3_engine.h typedef; file-scope tag for the d3if_SelectTextureSet prototype */

extern int gm_NetMsgCount;
extern int gm_RichestYear;
extern int gm_RichestWorth;
extern struct AICHAR *gm_RichestChar;
/* The five income sums are the last int of the five 17-int rows of gm_IncomeHistory (0x91b580, 0x154
   bytes): the rows start 0x44 apart, so these aliases sit at the end of each row. They are views, not
   separate globals - a separate definition would reserve its own memory here and the 0x154-byte
   ord_ResetStatistics memset would zero whatever the COMMON linker put inside it (it hit ai_BldProtos). */
#include "f3gm_carry.h" /* GMCARRYSPEC, GMCARRYREC, GMCARRY, gm_CarryRecs */

#define REC_RATE(rec) ((rec)[6])

#include "io_text.h"
#include "ls.h"
#include "ahm.h"
#include "d3_io_a.h"
#include "err.h"
#include "f3init.h"
#include "he.h"
#include "aishared.h" /* the port's: ai_InShared */
#include "main.h"
#include "mem.h"
#include "sv.h"
#include "tr.h"
#include "txt.h"
#include "sv_t.h"
#include "lc.h"
#include "d3_engine.h"
#include "ch.h"
#include "cm_types.h"
#include "net.h"
#include "rd.h"
#include "ai.h"
#include "anm.h"
#include "d3_interface.h"
#include "d3_tools.h"
#include "hmt.h"
#include "hst.h"
#include "d3_pose.h"
#include "mission.h"
#include "f3gm.h"
#include "f3gmt.h"
#include "simrng.h" /* the port's: the simulation's generator */
#include "rt.h"
#include "cm.h"
#include "worldguard.h"
void *ai_ProdSetting(AIBLD *bld); /* 0x5a8560 */
extern struct D2COLKEY
    d2_TransparentCol; /* 0x6f0454, shp.c (the type in shp.h) */

/* unit split: the declarations of f3gm before the moved functions */
struct AMTKIND;
int cm_AddFieldValue(unsigned char size, unsigned char n, unsigned short field,
                     const void *v);                 /* 0x4c3d90 */
int cm_SendFieldValues(void);                  /* 0x4c49e0 */
extern float gm_BirthChance[6];
void *cm_GetSlotValue(int h);                /* 0x4c3b10 */
extern char d2_szGfxDir[256];
int gm_SexForTitle(int x);                 /* 0x503f50 */
#define GM_MIN(a, b) ((a) < (b) ? (a) : (b))
#define GM_MAX(a, b) ((a) > (b) ? (a) : (b))
extern int gm_ClassBuildingTbl[32];
extern int gm_GoodBld[732];
extern GMSTOCK gm_DefaultStock[0x55];

/* unit split: the definitions of f3gm the functions of f3gmt use */
void gm_ShiftLoyalty(void);

/* 0x4fe140, adds hours / minutes / seconds (any sign for the hours) to the clock c, carrying into the days (the minutes and seconds only upward) */
void gm_AddTime(AITIME *c, int hours, int mins, int secs) {
  int h;

  c->sec += secs;
  c->min += c->sec / 60;
  c->sec %= 60;
  c->min += mins;
  c->hour += c->min / 60;
  c->min %= 60;
  h = c->hour + hours;
  while (h >= 24) {
    h -= 24;
    c->year++;
  }
  while (h < 0) {
    h += 24;
    c->year--;
  }
  c->hour = h;
}
/* 0x4fe1e0, sets the time of day of the clock c (hour, minute, second) */

void gm_SetTime(AITIME *c, unsigned char hour, unsigned char min,
                unsigned char sec) {
  c->sec = sec;
  c->hour = hour;
  c->min = min;
}
/* 0x4fe210, compares two clocks: -1 when a is earlier, 1 when later, 0 when equal */

int gm_CompareTime(const AITIME *a, const AITIME *b) {
  int x, y;

  if (a->year < b->year)
    return -1;
  if (a->year > b->year)
    return 1;
  x = a->sec + (a->min + a->hour * 60) * 60;
  y = b->sec + (b->min + b->hour * 60) * 60;
  if (x < y)
    return -1;
  return x > y;
}
/* 0x4fe280, the minutes from clock a to clock b (days, hours and minutes; the seconds are not used) */

int gm_MinutesBetween(const AITIME *a, const AITIME *b) {
  return ((((b->year - a->year) * 0x18 - a->hour) + b->hour) * 0x3c - a->min) +
         b->min;
}
/* 0x4fe2c0, converts the clock c into the calendar record d: the season's first month (the day % 4 * 3 + 1),
   the year (day + 0x578), the hour, the minute and the seconds */

void gm_ClockToDate(AITIME *c, GMDATE *d) {
  int r;

  d->year = (short)c->year + 0x578;
  r = c->year % 4;
  d->day = 1;
  d->month = (char)r * 3 + 1;
  d->hour = (char)c->hour;
  d->min = (char)c->min;
  d->sec = c->sec;
}
/* 0x4fe310, a forward to 0x4fe140 with the first two arguments left out (the second is unused) */

void gm_AddTime2(AITIME *c, int unused, int hours, int mins, int secs) {
  (void)unused;
  gm_AddTime(c, hours, mins, secs);
}
/* 0x4fe330, the season (word at +2 modulo 4) of a calendar record */

int gm_Season(GMDATE *d) { return d->year % 4; }
/* 0x4fe350, the season of the clock c (day % 4) */

int gm_ClockSeason(const AITIME *c) { return c->year % 4; }
/* 0x4fe370, builds the building lookup tables: gm_ClassBuildingTbl (the first building type of the goods classes 6 .. 16, fixed numbers) and gm_GoodBld (for every good in a building type's slot list: the first building type of its class plus the class run length * the position of this building type in its run of equal kinds / that run's length, the smallest such); goods in no slot list get the first building type of their class */

void gm_InitBuildingTables(void) {
  int run, len, i, k, u, base, cnt;
  int cur, kind, kind2;
  const AIBLDPROTO *bt;
  const unsigned short *slot;

  memset(gm_ClassBuildingTbl, 0, 0x64);
  for (i = 0; i < 0x2dc; i++)
    gm_GoodBld[i] = AI_BUILDING_TYPES;
  run = 0;
  len = 0;
  gm_ClassBuildingTbl[8] = 0x2f;
  gm_ClassBuildingTbl[7] = 0x32;
  gm_ClassBuildingTbl[6] = 0x29;
  gm_ClassBuildingTbl[10] = 0x21;
  gm_ClassBuildingTbl[14] = 0x1e;
  gm_ClassBuildingTbl[15] = 0x1f;
  gm_ClassBuildingTbl[16] = 0x20;
  gm_ClassBuildingTbl[11] = 0x17;
  gm_ClassBuildingTbl[12] = 0x35;
  gm_ClassBuildingTbl[9] = 0x14;
  cur = AI_BUILDING_TYPES;
  for (i = 0; i < AI_BUILDING_TYPES; i++) {
    bt = &ai_BldProtos[i];
    kind = bt->kind;
    if (kind != cur) {
      run = 0;
      cur = kind;
      for (len = 0; i + len < AI_BUILDING_TYPES && ai_BldProtos[i + len].kind == kind; len++)
        ;
    } else {
      run++;
    }
    k = 0;
    if (bt->objCount > 0) {
      for (slot = bt->treeObjects; k < bt->objCount; k++, slot++) {
        if (*slot != 0xffff) {
          u = *slot & 0x7fff;
          base = gm_ClassBuildingTbl[ai_ObjProtos[u].cls];
          kind2 = ai_BldProtos[base].kind;
          for (cnt = 0; base + cnt < AI_BUILDING_TYPES && ai_BldProtos[base + cnt].kind == kind2; cnt++)
            ;
          base += cnt * run / len;
          if (base < gm_GoodBld[u])
            gm_GoodBld[u] = base;
        }
      }
    }
  }
  for (i = 0; i < 0x2dc; i++) {
    if (gm_GoodBld[i] == AI_BUILDING_TYPES)
      gm_GoodBld[i] = gm_ClassBuildingTbl[ai_ObjProtos[i].cls];
  }
}
/* the port's: the markets as gm_LoadTables made them, before any game */
static GMMARKET gm_MarketsLoaded[5];

/* the port's: a game's start gives every market back the state of a fresh process. A save and the city file leave
   the other towns' offer counters (offer) out, so a game loaded or begun after another
   in the same process would start from that game's, and a machine that played before would differ from one that
   did not */
void gm_ResetMarkets(void) { memcpy(gm_Markets, gm_MarketsLoaded, sizeof(gm_MarketsLoaded)); }

/* 0x4fe570, loads the building and object tables of the data path root: resets the player records at 0x7d6a64 (stride 0xaa4 ints, each gets the 0xaa0 ints 0x6178c8), allocates the building prototypes (0xca78 = 0x58 * 0x24d, "f3_gm:lpGebaeudePROT") and instances (0xa900, "..INST"), reads "<root>A_Geb.dat" (0x58 records of 0x24d bytes), the object prototypes (0xb9dc = 0x2dc * 0x41, "..PROT"), instances (0x14f218) and "<root>A_Obj.dat"; builds the lookup tables (0x4fe370, 0x503e80) and adds the count of the flagged (bit 15) objects of the kinds 2 / 6 (except 0xfd) to each building type's maxRooms. Returns 0, or -1 .. -6 for the failed step. */

int gm_LoadTables(char *root) {
  /* the port's: the files' records are read here and made into the prototypes (src/zig/world/proto.zig), which
     add the tree's rooms present from the start to each building type's maxRooms */
  static unsigned char bld[AI_BUILDING_TYPES * 0x24d], obj[AI_OBJECT_TYPES * 0x41];
  char path[512];
  FILE *f;
  int i;

  /* every market: its inhabitants from the town slot (+0x68) and the factor 1000, its records
     from the template
     @original 0x4fe570: the fifth market's town is past the four, the first character's record, still zero here */
  for (i = 0; i < 5; i++) {
    gm_Markets[i].inhabitants = i < GM_TOWNS ? GM_INHABITANTS_TABLE(i)[0].value : 0;
    gm_Markets[i].inhabitantsFactor = 1000;
    memcpy(gm_Markets[i].goods, gm_DefaultStock,
           sizeof(gm_Markets[i].goods));
  }
  memcpy(gm_MarketsLoaded, gm_Markets, sizeof(gm_MarketsLoaded));
  memset(ai_Buildings, 0, sizeof(ai_Buildings));
  memset(ai_BuildingObjects, 0, sizeof(ai_BuildingObjects));
  memset(ai_BuildingViews, 0, sizeof(ai_BuildingViews));
  sprintf(path, "%s%s", root, "A_Geb.dat");
  f = fopen(path, "rb");
  if (f == 0)
    return -3;
  fread(bld, sizeof(bld), 1, f);
  fclose(f);
  memset(ai_Objects, 0, sizeof(ai_Objects));
  memset(ai_ObjectViews, 0, sizeof(ai_ObjectViews));
  memset(ai_ObjectLinks, 0, sizeof(ai_ObjectLinks));
  memset(ai_CharObjects, 0, sizeof(ai_CharObjects));
  sprintf(path, "%s%s", root, "A_Obj.dat");
  f = fopen(path, "rb");
  if (f == 0)
    return -6;
  fread(obj, sizeof(obj), 1, f);
  fclose(f);
  proto_Load(obj, bld);
  gm_InitBuildingTables();
  gm_ComputePrices();
  gm_ResetCharacters();
  util_Randomize();
  return 0;
}

extern int f3gm_ObjectCount; /* 0x6f1bdc */
int gm_GoodsStock(int p, int i);               /* 0x4ff950 */
int gm_GoodsDemand(int p, int i);              /* 0x4ff8c0 */

/* 0x4fe7f0, frees every building of the instance table (0x5012e0) and clears the table (0x100 records of 0xa9 bytes) */
void gm_ClearBuildings(void) {
  int i;

  for (i = 0; i < AI_MAX_BUILDINGS; i++)
    if (ai_Buildings[i].type != 0)
      gm_FreeBuilding(&ai_Buildings[i]);
  memset(ai_Buildings, 0, AI_MAX_BUILDINGS * sizeof(AIBLD));
  memset(ai_BuildingObjects, 0, sizeof(ai_BuildingObjects));
  memset(ai_BuildingViews, 0, sizeof(ai_BuildingViews));
  ai_ResetPanelRooms();
}
/* 0x4fe830, runs through the object instances (0x5008 records of 0x43 bytes: word +0 the prototype, int +6 the owner id): the owner (found by 0x4fea50 as a building / object / character) gets the instance back (0x4ffff0 on its list at +0x5d / +0x14 / +0x178), an instance without a live owner is freed (0x500080); then the table is cleared */

void gm_ClearObjects(void) {
  int i;

  init_ClearUpgradeMarks(); /* the port's: the screen's marks go with the objects (the original's were in them) */
  AIOBJ **list;
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;

  for (i = 0; i < 0x5008; i++) {
    if (ai_Objects[i].proto != 0) {
      gm_FindById(&b, &o, &c, ai_Objects[i].heldBy);
      if (b != 0)
        list = &AI_BLD_OBJECTS(b);
      else if (o != 0)
        list = &AI_OBJ_LINKS(o)->list;
      else if (c != 0)
        list = &AI_CHAR_OBJECTS(c);
      else
        list = 0;
      if (list != 0) {
        gm_RemoveObject(list, ai_Objects[i].proto);
      } else {
        gm_FreeObjectExtra(&ai_Objects[i]);
        ai_Objects[i].proto = 0;
        ai_ObjectRetire(&ai_Objects[i]);
        f3gm_ObjectCount--;
      }
    }
  }
  /* the port's: the routes are a pool of the World, which the cleared table's carts no longer name; the original's
     lists of the carts that gm_RemoveObject missed stayed on the heap */
  rt_ClearRoutes();
  memset(ai_Objects, 0, sizeof(ai_Objects));
  memset(ai_ObjectViews, 0, sizeof(ai_ObjectViews));
  memset(ai_ObjectLinks, 0, sizeof(ai_ObjectLinks));
  memset(ai_CharObjects, 0, sizeof(ai_CharObjects));
  /* the port's: a building's list may still name an object the loop left there (it removes the first of the
     prototype, which may be another of the same prototype the loop reaches later and then skips as free); a load
     over a running game frees the buildings after it has read the objects into the same slots (ls.c
     ls_ReadBuildings), so a stale head freed that slot's loaded object: a cart on its way and its goods */
  memset(ai_BuildingObjects, 0, sizeof(ai_BuildingObjects));
}
/* 0x4fe900, the number of the object prototype with the given name (case-insensitive; the name is at +1 of each 0x41-byte record), 0 when none */

int gm_FindObjectProto(char *name) {
  int n;

  for (n = 0; n < 0x2dc; n++) {
    if (stricmp(name, (&ai_ObjProtos[n])->name) == 0)
      return n;
  }
  return 0;
}
/* 0x4fe940, 1 when the object prototype n is a building part of the kinds 1, 3, 4, 0xb, 0x1a, 0x1b, 0x1c */

int gm_IsBuildingKind(int n) {
  const AIOBJPROTO *g;

  g = &ai_ObjProtos[n];
  if (g->type == 1 || g->type == 0x1a || g->type == 0x0b || g->type == 0x1c || g->type == 0x1b ||
      g->type == 3 || g->type == 4)
    return 1;
  return 0;
}
/* 0x4fe980, the object instance with the id (int at +2) in the instance table, 0 when none */

AIOBJ *gm_FindObjectInst(int id) {
  int i;
  AIOBJ *o;

  i = 0;
  o = ai_Objects;
  while (o->proto == 0 || o->objId != id) {
    i++;
    o++;
    if (i >= 0x5008)
      return 0;
  }
  return &ai_Objects[i];
}
/* 0x4fe9c0, frees the buildings of the group (1, 6) and the four tables (building prototypes, building instances, object prototypes, object instances) */

void gm_Free(void) {
  AIBLD *o;

  /* at the exit ch_Close deletes every body after this */
  gm_ForgetBodies();
  o = gm_BuildQuery(1, 6);
  while (o != 0) {
    gm_FreeBuilding(o);
    o = gm_BuildNext();
  }
  memset(ai_Buildings, 0, sizeof(ai_Buildings));
  memset(ai_BuildingObjects, 0, sizeof(ai_BuildingObjects));
  memset(ai_BuildingViews, 0, sizeof(ai_BuildingViews));
  memset(ai_Objects, 0, sizeof(ai_Objects));
  memset(ai_ObjectViews, 0, sizeof(ai_ObjectViews));
  memset(ai_ObjectLinks, 0, sizeof(ai_ObjectLinks));
  memset(ai_CharObjects, 0, sizeof(ai_CharObjects));
}
/* 0x4fea50, finds what has the id: a character (0x300 records, int +4; stored in *chr, returns 3), a building (*bld, returns 1) or an object instance (*obj, returns 2); each result pointer is cleared first; 0 when nothing */

int gm_FindById(AIBLD **bld, AIOBJ **obj, AICHAR **chr, int id) {
  AICHAR *c;
  AIBLD *b;
  AIOBJ *o;
  int i;

  if (bld != 0)
    *bld = 0;
  if (obj != 0)
    *obj = 0;
  if (chr != 0) {
    *chr = 0;
    c = ai_Chars;
    i = 0;
    do {
      if (c->id != 0xffff && (int)c->netId == id) {
        *chr = c;
        return 3;
      }
      c++;
      i++;
    } while (i < 0x300);
  }
  if (bld != 0) {
    i = 0;
    b = ai_Buildings;
    do {
      if (b->type != 0 && b->id == id) {
        *bld = b;
        return 1;
      }
      i++;
      b++;
    } while (i < 0x100);
  }
  if (obj != 0 && (i = 0, o = ai_Objects, 0 < f3gm_ObjectCount)) {
    do {
      if (o->proto != 0) {
        if (o->objId == id) {
          *obj = o;
          return 2;
        }
        i++;
      }
      o++;
    } while (i < f3gm_ObjectCount);
  }
  return 0;
}
/* 0x4feb30, runs 0x4ff550 (town i, the clock 0x770ae0) for every used town slot (0x2f4 bytes each, from 0x7e3f40) */

void gm_UpdateMarkets(void) {
  GMTOWN *p;
  int i;

  i = 0;
  p = ai_Towns;
  do {
    if (p->name[0] == 0)
      return;
    gm_UpdateMarket(i, &ai_Clock);
    p++;
    i++;
  } while ((intptr_t)p < (intptr_t)&ai_Towns[4]);
}
/* 0x4feb60, resets the 0x55 goods records of the town p from the template gm_DefaultStock: copies the base stock, sets
   the stock (gm_GoodsStock) of the goods of the kinds 0x17 / 0x25 or else the demand (gm_GoodsDemand), the price
   (gm_ItemPrice of the item, 100), and the mean to the demand */

void gm_InitMarket(int p) {
  int i;
  GMSTOCK *g;
  GMSTOCK *t;
  const AIOBJPROTO *pc;

  for (i = 0; i < 0x55; i++) {
    g = &gm_Markets[p].goods[i];
    t = &gm_DefaultStock[i];
    pc = &ai_ObjProtos[g->item];
    g->baseStock = t->baseStock;
    if (pc->type == 0x17 || pc->type == 0x25)
      g->stock = gm_GoodsStock(p, i);
    else
      g->demand = (float)gm_GoodsDemand(p, i);
    g->price = gm_ItemPrice(g->item, 100);
    g->currentDemand = g->demand;
  }
}

int gm_FreeList(struct AIOBJ **list);                       /* 0x500140 */
void cm_SendGoodsDelta(struct GMSTOCK *p, unsigned char town); /* 0x4c5710 */

void cm_SendGoodsRecord(void *p, unsigned char k);         /* 0x4c56d0 */
void cm_BeginSendGroup(void);                              /* 0x4c3b30 */
void cm_EndSendGroup(void);                                /* 0x4c3b40 */
int cm_AwaitSlot(int h, unsigned mask);                    /* the port's (cm.h) */
int cm_AwaitGroup(unsigned mask);

/* the goods record n (0x80 bytes) of the town p */

void gm_SyncMarket(unsigned p);

/* the port's: inside the turns (single player's day start on its session, main_BeginPlayerRound) the wait draws the
   day end's frames, outside them (the start) it polls as the original did */
#define GM_WAIT(h) cm_AwaitSlot(h, SV_FRAME_ROUND_WAIT)

/* 0x4fec10, the market sync of the town p (group 1, 5, 10 is the market building ai_MarketBuilding): for the home town the traded flag of every goods record is set when a building other than kind 10 holds the good in its store (0xff object) or needs it for one it holds (the four needs at +0x2e of its ai_ObjProtos record); then every record is synced with the market object of its marketKind (its store created first with cm_SendExSellObject when missing): a flagged good the store lacks is requested (one), an unflagged one it has is sold with its count; each record goes to the server (cm_SendGoodsRecord), and the goods count of the market objects 0x92 .. 0x97, 0x2db raises the level byte +0x1c of their kind 0x11 object. For another town: the goods its two market objects (0x1db / 0x1dc) hold get the offer counter (random, then + 0x18 .. 0x1f per call; offered up to 0x80) and are sent in one group */
void gm_SyncMarket(unsigned p) {
  int list[8];
  GMSTOCK rec;
  GMSTOCK *stock, *g, *g2;
  AIBLD *b;
  AIOBJ *o, *o2, *m, *a1;
  const AIOBJPROTO *gp;
  int i, j, k, h;

  list[0] = 0x92;
  list[1] = 0x93;
  list[2] = 0x94;
  list[3] = 0x95;
  list[4] = 0x96;
  list[5] = 0x97;
  list[6] = 0x2db;
  list[7] = 0;
  ai_MarketRef = ai_BuildingRef(gm_BuildQuery(1, 5, gt_MARKTPLATZ));
  if (ai_MarketBuilding() == 0)
    return;
  stock = gm_Markets[p].goods;
  if (p == ai_TownSlot) {
    for (i = 0; i < 0x55; i++)
      stock[i].traded = 0;
    b = gm_BuildQuery(1, 6);
    while (b != 0) {
      if (ai_BldProtos[b->type].kind != gt_MARKTPLATZ) {
        o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_POTENTIAL);
        for (i = 0; o != 0 && i < 0x55; i++) {
          {
            g = &stock[i];
            if (g->item != 0 && gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, g->item) != 0) {
              g->traded = 1;
              gp = &ai_ObjProtos[g->item];
              for (j = 0; j < 0x55; j++) {
                g2 = &stock[j];
                for (k = 0; k < 4; k++)
                  if (g2->item == gp->in[k])
                    g2->traded = 1;
              }
            }
          }
        }
      }
      b = gm_BuildNext();
    }
    for (i = 0; i < 0x55; i++) {
      rec = stock[i];
      g = &gm_Markets[p].goods[i];
      o = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, g->marketKind);
      if (o != 0) {
        o2 = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_POTENTIAL);
        if (o2 == 0) {
          h = cm_SendExSellObject(o->objId, -1, ob_POTENTIAL, 1, ai_TownSlot, 0);
          GM_WAIT(h);
          o2 = (AIOBJ *)cm_GetSlotValue(h);
        }
        if (g->traded != 0) {
          m = gm_Query(AI_OBJ_LINKS(o2)->list, 1, 0, g->item);
          if (m == 0) {
            h = cm_SendExSellObject(o2->objId, -1, g->item, 1, ai_TownSlot, 0);
            GM_WAIT(h);
          }
        } else {
          m = gm_Query(AI_OBJ_LINKS(o2)->list, 1, 0, g->item);
          if (m != 0) {
            h = cm_SendExSellObject(-1, o2->objId, g->item, m->count,
                                    ai_TownSlot, 0);
            GM_WAIT(h);
          }
        }
        cm_SendGoodsRecord(&rec, p);
      }
    }
    for (i = 0; list[i] != 0; i++) {
      int cnt = 0;

      o = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, list[i]);
      if (o != 0 && (o2 = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_POTENTIAL)) != 0) {
        o2 = gm_Query(AI_OBJ_LINKS(o2)->list, 1, 5);
        while (o2 != 0) {
          cnt++;
          o2 = gm_QueryNext();
        }
        o = gm_Query(AI_OBJ_LINKS(o)->list, 1, 4, 0x11);
        if (o != 0 && (int)o->slots.first < cnt) {
          cnt -= o->slots.first;
          cm_BeginFieldBlock(o, o->objId);
          cm_AddFieldValues(1, 1, (char *)&o->slots.first - cm_FieldObject, &cnt);
          cm_SendFieldDeltas();
        }
      }
    }
    return;
  }
  b = gm_FindTownKontor(p);
  if (b != 0 && (a1 = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_IMPORTLAGER, 6)) != 0 &&
      (o2 = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_EXPORTLAGER, 6)) != 0) {
    cm_BeginSendGroup();
    for (i = 0; i < 0x55; i++) {
      rec = stock[i];
      if (rec.item != 0) {
        m = gm_Query(AI_OBJ_LINKS(a1)->list, 1, 0, rec.item);
        if (m == 0)
          m = gm_Query(AI_OBJ_LINKS(o2)->list, 1, 0, rec.item);
        if (m != 0) {
          if (rec.offer == 0)
            rec.offer = (unsigned char)util_Random(0xff);
          else
            rec.offer += util_Random(8) + 0x18;
          rec.traded = rec.offer <= 0x80;
        } else
          rec.traded = 0;
        cm_SendGoodsRecord(&rec, p);
      }
    }
    cm_EndSendGroup();
    cm_AwaitGroup(SV_FRAME_ROUND_WAIT); /* the port's: as GM_WAIT */
  }
}
/* 0x4ff190, refreshes the goods lists of the home town p (as the first part of gm_SyncMarket): clears the traded flag of the 0x55 goods records, flags the goods a building of the town (group (1, 6), not kind 10) holds in its store (its 0xff object) and the goods those need (the four words at +0x2e of the ai_ObjProtos record), creates the flagged goods missing in the store of their market object (marketKind) there (gm_CreateObject), and sets the level byte +0x1c of the kind 0x11 object of the market objects 0x92 .. 0x97 / 0x2db to their goods count */
void gm_RefreshGoodsLists(unsigned p) {
  int list[8];
  GMSTOCK *stock, *g, *g2;
  AIBLD *b;
  AIOBJ *o, *o2;
  const AIOBJPROTO *gp;
  int i, j, k, cnt;

  list[0] = 0x92;
  list[1] = 0x93;
  list[2] = 0x94;
  list[3] = 0x95;
  list[4] = 0x96;
  list[5] = 0x97;
  list[6] = 0x2db;
  list[7] = 0;
  ai_MarketRef = ai_BuildingRef(gm_BuildQuery(1, 5, gt_MARKTPLATZ));
  if (ai_MarketBuilding() == 0)
    return;
  stock = gm_Markets[p].goods;
  if (p != ai_TownSlot)
    return;
  for (i = 0; i < 0x55; i++)
    stock[i].traded = 0;
  b = gm_BuildQuery(1, 6);
  while (b != 0) {
    if (ai_BldProtos[b->type].kind != gt_MARKTPLATZ) {
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_POTENTIAL);
      for (i = 0; o != 0 && i < 0x55; i++) {
        g = &stock[i];
        if (g->item != 0 && gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, g->item) != 0) {
          g->traded = 1;
          gp = &ai_ObjProtos[g->item];
          for (j = 0; j < 0x55; j++) {
            g2 = &stock[j];
            for (k = 0; k < 4; k++)
              if (g2->item == gp->in[k])
                g2->traded = 1;
          }
        }
      }
    }
    b = gm_BuildNext();
  }
  for (i = 0; i < 0x55; i++) {
    g = &stock[i];
    o = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, g->marketKind);
    if (o != 0) {
      o = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_POTENTIAL);
      if (g->traded != 0 && gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, g->item) == 0)
        gm_CreateObject(o->objId, g->item, 1);
    }
  }
  for (i = 0; list[i] != 0; i++) {
    cnt = 0;
    o = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, list[i]);
    if (o != 0 && (o2 = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_POTENTIAL)) != 0) {
      o2 = gm_Query(AI_OBJ_LINKS(o2)->list, 1, 5);
      while (o2 != 0) {
        cnt++;
        o2 = gm_QueryNext();
      }
      o = gm_Query(AI_OBJ_LINKS(o)->list, 1, 4, 0x11);
      if (o != 0 && o->slots.first != cnt)
        o->slots.first = (unsigned char)cnt;
    }
  }
}
/* 0x4ff450, a random market shake: with chance 1 / 2, 0 .. 1 times (0x2 draws) a random goods record of the home town (of the first 0x54) that is in use and held gets a copy whose mean is the demand raised by 1.5 or halved, and whose price is the item's price (gm_ItemPrice, 100) scaled the same; the copy goes to cm_SendGoodsDelta for the home town */

void gm_RandomMarketShake(int unused) {
  GMSTOCK rec;
  int n;
  unsigned k;
  GMSTOCK *g;

  (void)unused;
  if (util_Random(2) != 0) {
    for (n = util_Random(2); n > 0; n--) {
      k = util_Random(0x54);
      g = &gm_Markets[ai_TownSlot].goods[k];
      if (g->item != 0 && g->traded != 0) {
        rec = *g;
        if (util_Random(1) != 0) {
          rec.currentDemand = rec.demand * 1.5;
          rec.price = gm_ItemPrice(g->item, 100) * 1.5;
        } else {
          rec.currentDemand = rec.demand * 0.5;
          rec.price = gm_ItemPrice(g->item, 100) * 0.5;
        }
        cm_SendGoodsDelta(&rec, ai_TownSlot);
      }
    }
  }
}
/* 0x4ff550, the daily price update of the town p at the clock t: the date's year and month are interpolated in the town
   slot's yearly inhabitants (GMPOINT, at +0x64) into the market's inhabitants, scaled by its factor / 1000; then for
   the 0x55 goods records the demand moves halfway to gm_GoodsDemand (not for the kinds 0x17 / 0x25), the stock is
   gm_GoodsStock for the home town and the base stock for the others, the price is gm_StockPrice, a record with the byte
   +0x40 set takes its stock as demand; without a network game the market syncs (gm_SyncMarket) and shakes
   (gm_RandomMarketShake) */
void gm_UpdateMarket(unsigned p, void *t) {
  GMDATE d;
  int year, n, k, a;
  int i;
  const AIOBJPROTO *g;

  gm_ClockToDate(t, &d);
  year = d.year;
  for (n = 0; n < 9; n++)
    if (GM_INHABITANTS_TABLE(p)[n].year >= GM_INHABITANTS_TABLE(p)[n + 1].year)
      break;
  if (n >= 9)
    n = 9;
  for (k = 0; k < n; k++)
    if (GM_INHABITANTS_TABLE(p)[k].year >= year)
      break;
  if (k >= n - 1)
    gm_Markets[p].inhabitants = GM_INHABITANTS_TABLE(p)[n - 1].value;
  else if (year == GM_INHABITANTS_TABLE(p)[k].year) {
    gm_Markets[p].inhabitants = GM_INHABITANTS_TABLE(p)[k].value;
    gm_Markets[p].inhabitants +=
        (d.month + (year - GM_INHABITANTS_TABLE(p)[k].year) * 12) *
        (GM_INHABITANTS_TABLE(p)[k + 1].value - GM_INHABITANTS_TABLE(p)[k].value) /
        ((GM_INHABITANTS_TABLE(p)[k + 1].year - GM_INHABITANTS_TABLE(p)[k].year) * 12);
  } else if (k > 0) {
    gm_Markets[p].inhabitants = GM_INHABITANTS_TABLE(p)[k - 1].value;
    gm_Markets[p].inhabitants +=
        (d.month + (year - GM_INHABITANTS_TABLE(p)[k - 1].year) * 12) *
        (GM_INHABITANTS_TABLE(p)[k].value - GM_INHABITANTS_TABLE(p)[k - 1].value) /
        ((GM_INHABITANTS_TABLE(p)[k].year - GM_INHABITANTS_TABLE(p)[k - 1].year) * 12);
  } else
    gm_Markets[p].inhabitants = GM_INHABITANTS_TABLE(p)[0].value;
  gm_Markets[p].inhabitants =
      gm_Markets[p].inhabitantsFactor * gm_Markets[p].inhabitants / 1000;
  for (i = 0; i < 0x55; i++) {
    g = (&ai_ObjProtos[gm_Markets[p].goods[i].item]);
    if (g->type != 0x17 && g->type != 0x25) {
      a = gm_GoodsDemand(p, i);
      gm_Markets[p].goods[i].demand =
          (float)(((float)a - gm_Markets[p].goods[i].demand) * 0.5 +
                  gm_Markets[p].goods[i].demand);
    }
    if (p == ai_TownSlot)
      gm_Markets[p].goods[i].stock = gm_GoodsStock(p, i);
    else
      gm_Markets[p].goods[i].stock = gm_Markets[p].goods[i].baseStock;
    gm_Markets[p].goods[i].price = gm_StockPrice(p, i);
    if (gm_Markets[p].goods[i].groups[0].group != 0)
      gm_Markets[p].goods[i].demand =
          (float)gm_Markets[p].goods[i].stock;
  }
  /* single player's market syncs and shakes every day, a network game's not: the port's GAME_SOLO keeps it so on
     single player's in-process session */
  if (GAME_SOLO()) {
    gm_SyncMarket(p);
    gm_RandomMarketShake(p);
  }
}
/* 0x4ff8c0, the market demand of the goods record i of the town p: 0 for the goods kinds 0x17 / 0x25; for town 0 the rating (ai_RatingBase) times the record's rate * 0.0025, rounded; for the others the market's inhabitants times the rate * 0.0005 */

int gm_GoodsDemand(int p, int i) {
  const AIOBJPROTO *good;

  good = &ai_ObjProtos[gm_Markets[p].goods[i].item];
  if (good->type != 0x17 && good->type != 0x25) {
    if (p == 0)
      return (int)(ai_RatingBase * gm_Markets[0].goods[i].rate * 0.0025 +
                   0.5);
    return (int)(gm_Markets[p].inhabitants *
                 gm_Markets[p].goods[i].rate * 0.0005);
  }
  return 0;
}
/* 0x4ff950, the stock of the goods record i of the town p: 0.5 times the sum over its four production groups
   of the group's factor taken once per building of the group (gm_BuildQuery(1, 5, group) / gm_BuildNext), scaled
   by currentDemand / demand when currentDemand is not 0; 0 when the record's first group is unset */

int gm_GoodsStock(int p, int i) {
  int sum;
  GMSTOCK *g;
  GMSTOCKGROUP *s;
  int k;
  AIBLD *o;

  sum = 0;
  g = &gm_Markets[p].goods[i];
  s = g->groups;
  if (s->group == 0)
    return 0;
  for (k = 4; k != 0; k--, s++) {
    if (s->group != 0 && (o = gm_BuildQuery(1, 5, s->group)) != 0) {
      do {
        sum = (int)((float)sum + s->factor);
        o = gm_BuildNext();
      } while (o != 0);
    }
  }
  sum = (int)(sum * 0.5);
  if (g->currentDemand != 0.0f)
    sum = (int)(g->currentDemand / g->demand * sum);
  return sum;
}
/* 0x4ffa10, the price of the goods record n of the town p: the base price (gm_ItemPrice, 100) when no market object holds the good (gm_FindMarketObject, for another town the kind 0x1db object of its building, gm_FindTownKontor); else a factor currentDemand / demand, times demand / the market's count of the good (at least 1) when that count is above the demand and the good is not of the kind 0x17, clamped to 0.25 .. 5.0, and the price moves 0.4 of the way from the stored price to the base price times the factor; a record without a stored price (<= 0) gets the base price, at least 512 */
float gm_StockPrice(int p, int n) {
  unsigned id;
  const AIOBJPROTO *good;
  AIOBJ *mk;
  AIBLD *b;
  AIOBJ *o;
  float count, cur, ratio, r;
  double f;
  float t;

  id = gm_Markets[p].goods[n].item;
  good = &ai_ObjProtos[id];
  mk = gm_FindMarketObject(id);
  if (mk == 0 && p != ai_TownSlot && (b = gm_FindTownKontor(p)) != 0)
    mk = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_IMPORTLAGER, 6);
  count = 0.0f;
  if (mk != 0) {
    o = gm_Query(AI_OBJ_LINKS(mk)->list, 1, 0, id);
    if (o != 0)
      count = (float)o->count;
    ratio = gm_Markets[p].goods[n].currentDemand / gm_Markets[p].goods[n].demand;
    cur = gm_Markets[p].goods[n].price;
    t = ratio * (count > gm_Markets[p].goods[n].demand && good->type != 0x17
                     ? (float)(gm_Markets[p].goods[n].demand /
                               (count < 1.0 ? 1.0 : count))
                     : 1.0f);
    t = max(t, 0.25);
    f = min(t, 5.0);
    r = ((float)f * gm_ItemPrice(id, 100) - cur) * 0.4f +
        gm_Markets[p].goods[n].price;
    if (gm_Markets[p].goods[n].price <= 0.0f)
      return max(512.0f, gm_ItemPrice(id, 100));
    return r;
  }
  return gm_ItemPrice(id, 100);
}
/* 0x4ffbf0, the 0x4ffa10 value of the goods record of the town p with the word at +0 equal to id (0x55 records of 0x80 bytes), -1 when there is none */
float gm_GoodsValue(int p, unsigned id) {
  int i;
  GMSTOCK *q;

  i = 0;
  q = gm_Markets[p].goods;
  do {
    if (q->item == id)
      return gm_StockPrice(p, i);
    i++;
    q++;
  } while (i < 0x55);
  return -1.0f;
}
/* 0x4ffc40, the goods record of the town p with the word at +0 equal to id, 0 when none */

GMSTOCK *gm_FindGoods(int p, unsigned id) {
  int i;
  GMSTOCK *q;

  i = 0;
  q = gm_Markets[p].goods;
  do {
    if (q->item == id)
      return &gm_Markets[p].goods[i];
    i++;
    q++;
  } while (i < 0x55);
  return 0;
}
/* 0x4ffc90, the distance of the points (a, b) and (c, d) times 2.90816330909729 (the map scale) */

float gm_MapDistance(int a, int b, int c, int d) {
  return (
      float)(sqrt(fabs((double)a - (double)c) * fabs((double)a - (double)c) +
                  fabs((double)b - (double)d) * fabs((double)b - (double)d)) *
             2.90816330909729);
}

extern int gm_QueryType;
extern int gm_QueryOwner;
extern unsigned short gm_QueryOwnerNo;
extern unsigned char gm_QueryKind;
extern char gm_QueryFirst, gm_QueryScanAll, gm_QueryChildren,
    gm_QueryStopFirst; /* 0x6f1be0, 0x6f1be8, 0x6f1be9, 0x6f1bea, first-step flag, scan all, descend into children, stop at the first */
extern int gm_QueryScanned;
extern AIOBJ *gm_QueryCursor;
extern int gm_QueryDepth_gxu7;
extern AIOBJ *f3gmt_QueryChildStack[20488];

/* 0x4ffcc0, the next match of the object query gm_Query set up: from the cursor record it walks the whole instance table (gm_QueryScanAll, skipping empty records, counting them in gm_QueryScanned) or the next pointers of the list (with gm_QueryChildren the child lists go on f3gmt_QueryChildStack and are walked when a list ends), tests each record against the set criteria (prototype, owner id, the owner's character number gm_ObjectOwnerNo, the prototype kind) and returns the last record that matched before the first match ends the walk (or, with gm_QueryStopFirst, the first record looked at); 0 when none */

struct AIOBJ *gm_QueryNext(void) {
  AIOBJ *res;
  char m;

  res = 0;
  m = 0;
  if (gm_QueryCursor == 0)
    return 0;
  if (gm_QueryFirst != 0) {
    gm_QueryFirst = 0;
    if (gm_QueryChildren != 0 && AI_OBJ_LINKS(gm_QueryCursor)->list != 0)
      f3gmt_QueryChildStack[gm_QueryDepth_gxu7++] = AI_OBJ_LINKS(gm_QueryCursor)->list;
  }
  while (gm_QueryScanned < f3gm_ObjectCount) {
    if (gm_QueryCursor == 0 || m)
      break;
    while (gm_QueryCursor->proto == 0)
      gm_QueryCursor++;
    if (gm_QueryStopFirst != 0)
      m = 1;
    if (gm_QueryType != 0x7fff) {
      if (gm_QueryCursor->proto == gm_QueryType)
        m = 1;
      else {
        m = 0;
        goto next;
      }
    }
    if (gm_QueryOwner != -1) {
      if (gm_QueryCursor->objId == gm_QueryOwner)
        m = 1;
      else {
        m = 0;
        goto next;
      }
    }
    if (gm_QueryOwnerNo != 0xffff) {
      if (gm_ObjectOwnerNo(gm_QueryCursor) == gm_QueryOwnerNo)
        m = 1;
      else {
        m = 0;
        goto next;
      }
    }
    if (gm_QueryKind != 0xff)
      m = ai_ObjProtos[gm_QueryCursor->proto].type == (signed char)gm_QueryKind;
  next:
    if (gm_QueryScanAll != 0) {
      if (m)
        res = gm_QueryCursor;
      gm_QueryCursor++;
      gm_QueryScanned++;
    } else {
      if (m)
        res = gm_QueryCursor;
      gm_QueryCursor = AI_OBJ_LINKS(gm_QueryCursor)->next;
      if (gm_QueryCursor != 0) {
        if (AI_OBJ_LINKS(gm_QueryCursor)->list != 0 && gm_QueryChildren != 0)
          f3gmt_QueryChildStack[gm_QueryDepth_gxu7++] = AI_OBJ_LINKS(gm_QueryCursor)->list;
      } else if (gm_QueryChildren != 0 && gm_QueryDepth_gxu7 != 0) {
        gm_QueryCursor = f3gmt_QueryChildStack[--gm_QueryDepth_gxu7];
        if (AI_OBJ_LINKS(gm_QueryCursor)->list != 0)
          f3gmt_QueryChildStack[gm_QueryDepth_gxu7++] = AI_OBJ_LINKS(gm_QueryCursor)->list;
      }
    }
  }
  return res;
}
/* 0x4ffe90, starts an object query over the list (or, with the flag 7, over the whole instance table) and returns the first match (gm_QueryNext): n criteria follow as (kind, value) pairs: kind 0 = prototype, 1 = owner id, 3 = the owner's character number (gm_ObjectOwnerNo), 4 = the prototype kind (each with a value), 5 = stop at the first match, 6 = descend into the children, 7 = scan the whole table (without value). Not set criteria match everything; 0 without the goods table or a list, and for 6 together with 7. Used as gm_Query (list, 2, 6, 0, 0x115) .. all over the exe */
struct AIOBJ *gm_Query(void *list, int n, ...) {
  va_list ap;
  char scan, kids;
  int i;

  gm_QueryType = 0x7fff;
  gm_QueryOwner = -1;
  gm_QueryOwnerNo = 0xffff;
  gm_QueryKind = 0xff;
  gm_QueryStopFirst = 0;
  scan = 0;
  gm_QueryScanAll = scan;
  kids = 0;
  gm_QueryChildren = kids;
  gm_QueryFirst = 1;
  gm_QueryScanned = 0;
  gm_QueryDepth_gxu7 = 0;
  if (n > 0) {
    va_start(ap, n);
    for (i = n; i > 0; i--) {
      switch ((unsigned char)va_arg(ap, int)) {
      case 0:
        gm_QueryType = (unsigned short)va_arg(ap, int);
        break;
      case 1:
        gm_QueryOwner = va_arg(ap, int);
        break;
      case 3:
        gm_QueryOwnerNo = (unsigned short)va_arg(ap, int);
        break;
      case 4:
        gm_QueryKind = (unsigned char)va_arg(ap, int);
        break;
      case 5:
        gm_QueryStopFirst = 1;
        break;
      case 6:
        kids = 1;
        break;
      case 7:
        scan = 1;
        break;
      }
    }
    va_end(ap);
    gm_QueryScanAll = scan;
    gm_QueryChildren = kids;
  }
  if (scan != 0) {
    if (kids != 0)
      return 0;
    list = ai_Objects;
  } else if (list == 0)
    return 0;
  gm_QueryCursor = list;
  return gm_QueryNext();
}

extern float gm_DayStartHours[];
extern float gm_DayEndHours[];
extern GMDISEASE gm_Diseases[10];
extern G7GRP gm_BuildingItemGroups[37];
extern unsigned char gm_BQType;
extern int gm_BQId;
extern unsigned short gm_BQMaster;
extern unsigned short gm_BQOwner;
extern unsigned char gm_BQClass;
/* ---- layout 2026-10-23: the value / price helpers 0x5085b0 .. 0x509ee0 (ROUGH drafts) ---- */
extern char *gm_BQName;
extern char gm_BQStopFirst;
extern char gm_BQFirstCall;
extern int gm_BQTested;
extern char gm_QueryFirst;
extern char gm_QueryScanAll;
extern char gm_QueryChildren;
extern char gm_QueryStopFirst;
/* 0x500190 */

extern unsigned short gm_BQMaster, gm_BQOwner; /* 0x61a674 / 0x61a676 */
extern char gm_BQStopFirst,
    gm_BQFirstCall; /* 0x6f1bd4, 0x6f1bd5, stop at the first, first call */
extern AIBLD *gm_BQCursor;
/* 0x500190 */

/* 0x4fffc0, the first free record (prototype 0) of the object instance table ai_Objects (0x5008 records of 0x43 bytes), 0 when it is full */

AIOBJ *gm_FindFreeObject(void) {
  int i;
  AIOBJ *p, *res;

  res = 0;
  i = 0;
  p = ai_Objects;
  while (res == 0 && i < 0x5008) {
    if (p->proto != 0) {
      i++;
      p++;
    } else
      res = p;
  }
  return res;
}
/* 0x4ffff0, removes the object instance with the prototype id from the singly linked list whose head pointer is *list (the next pointer sits at +0x3f of each node): frees its extra part (0x500140 of the pointer at +0x14), the node itself (0x500080), relinks, marks the record free and decrements the count 0x6f1bdc. Returns 0, -1 for an empty list, -2 when not found */

int gm_RemoveObject(AIOBJ **list, unsigned id) {
  AIOBJ *prev, *cur;
  int n;

  prev = 0;
  if (list == 0)
    return -1;
  if (*list == 0)
    return -1;
  n = 0;
  cur = *list;
  do {
    if (cur->proto == id) {
      if (AI_OBJ_LINKS(cur)->list != 0)
        gm_FreeList(&AI_OBJ_LINKS(cur)->list);
      gm_FreeObjectExtra(cur);
      if (n == 0)
        *list = AI_OBJ_LINKS(cur)->next;
      else
        AI_OBJ_LINKS(prev)->next = AI_OBJ_LINKS(cur)->next;
      cur->proto = 0;
      ai_ObjectRetire(cur);
      f3gm_ObjectCount--;
      return 0;
    }
    n++;
    prev = cur;
    cur = AI_OBJ_LINKS(cur)->next;
  } while (cur != 0);
  return -2;
}
/* the cart's body deleted in its own scene */
static void gm_DeleteCartBody(AIOBJ *obj) {
  struct CHARACTER *model = AI_OBJ_VIEW(obj)->sceneObj;
  int saved = d3_CurrentScene;

  if (model == 0)
    return;
  d3if_SelectScene(d3t_SceneIndex(ch_Scene(model)), 1);
  ch_Delete(model);
  /* the port's: the original left the view naming the deleted body */
  AI_OBJ_VIEW(obj)->sceneObj = 0;
  d3if_SelectScene(saved, 1);
}

/* 0x500080, an object instance of the prototype kind 0x1d frees the route it holds (+0x29).
   The port's: and its body, which the original deleted only in gm_FreeObject, so a cart freed with its holder's list
   (a demolished building's) left its body standing, held by no record */

void gm_FreeObjectExtra(AIOBJ *obj) {

  if (ai_ObjProtos[obj->proto].type == 0x1d) {
    rt_FreeRoute(obj);
    gm_DeleteCartBody(obj);
  }
}

/* every object's body forgotten, as ch_DeleteAll deleted them all */
void gm_ForgetBodies(void) {
  int i;

  for (i = 0; i < AI_MAX_OBJECTS; i++)
    ai_ObjectViews[i].sceneObj = 0;
}
/* 0x5000c0, removes the object instance whose own id (objId, +2) is id from the singly linked list *list (the next pointer sits at +0x3f of each node): like 0x4ffff0 but compared by objId instead of the prototype id; frees the node's extra list and part, relinks, marks the record free and decrements the count 0x6f1bdc. Returns 0, -1 for an empty list, -2 when not found */

int gm_RemoveOwned(AIOBJ **list, int id) {
  AIOBJ *prev, *cur;
  int n;

  prev = 0;
  if (*list == 0)
    return -1;
  n = 0;
  cur = *list;
  do {
    if (cur->objId == id) {
      if (AI_OBJ_LINKS(cur)->list != 0)
        gm_FreeList(&AI_OBJ_LINKS(cur)->list);
      gm_FreeObjectExtra(cur);
      if (n == 0)
        *list = AI_OBJ_LINKS(cur)->next;
      else
        AI_OBJ_LINKS(prev)->next = AI_OBJ_LINKS(cur)->next;
      cur->proto = 0;
      ai_ObjectRetire(cur);
      f3gm_ObjectCount--;
      return 0;
    }
    n++;
    prev = cur;
    cur = AI_OBJ_LINKS(cur)->next;
  } while (cur != 0);
  return -2;
}
/* 0x500140, frees a whole list of object instances (and, recursively, the lists they hold at +0x14): walks the next pointers from *list.
   The port's: each record is marked free and counted off as gm_RemoveOwned does; the original only unlinked them, so
   a freed building's objects and a taken-over character's goods stayed in use, held by no list, until a load linked
   them back to their holder */

int gm_FreeList(AIOBJ **list) {
  AIOBJ *o;

  if (list != 0) {
    o = *list;
    if (o == 0)
      return -1;
    do {
      *list = AI_OBJ_LINKS(o)->next;
      if (AI_OBJ_LINKS(o)->list != 0)
        gm_FreeList(&AI_OBJ_LINKS(o)->list);
      gm_FreeObjectExtra(o);
      o->proto = 0;
      ai_ObjectRetire(o);
      f3gm_ObjectCount--;
      o = *list;
    } while (o != 0);
  }
  return 0;
}
/* 0x500190, creates an object instance of the prototype proto with the amount n in the list of the holder id (a building, an object or a character, gm_FindById): takes a free record (gm_FindFreeObject) and appends it to the holder's list (AIBLD.objList, AIOBJ.list or the character's list at +0x178), fills it (the prototype, a new object id ai_Ids.nextObjectId, the holder id, the holder's own id, the amount, fill 100) and counts it (f3gm_ObjectCount); a few prototypes get their own start values (0xb8, 300, 0x12d, 0x15e / 0x160, 0x174 / 0x176, 0x24b / 0x256 / 0x266), the goods kinds 0x17 / 0x20 / 0x25 clear +0x1c, and the three carts 0x134 / 0x135 / 0x136 get the id of their building, a load object (prototype 0x1dd), a model (a cart man or the horse, ch_Create at the building's "dummy_TRANSPORTER") pulling the cart object ob_KARREN_klein / _mittel / _GROSS (textured by the owner character's crestPicture). Returns the instance, 0 on failure */
AIOBJ *gm_CreateObject(int id, int proto, int n) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ *last;
  AIOBJ *r;
  AIOBJ **list;
  char *pr;
  char buf[1024];
  D3VECTOR4 pos;
  D3VECTOR rot;
  AIOBJ *it;
  AIOBJ *load;
  AIBLD *home;
  int scene, saved, holder;
  D3OBJECT *dummy;
  D3OBJECT *cart;
  CHARACTER *model;
  AICHAR *owner;
  unsigned char set;
  int found;

  int pick;

  o = 0;
  b = 0;
  c = 0;
  last = 0;
  r = 0;
  pos.x = 0;
  pos.y = 0;
  pos.z = 0;
  pos.w = 0;
  rot.x = 0;
  rot.y = 0;
  rot.z = 0;
  if (id == -1 || gm_FindById(&b, &o, &c, id) == 0)
    return 0;
  if (b != 0)
    list = &AI_BLD_OBJECTS(b);
  else if (o != 0)
    list = &AI_OBJ_LINKS(o)->list;
  else if (c != 0)
    list = &AI_CHAR_OBJECTS(c);
  else
    return 0;
  if (list != 0) {
    if (*list != 0) {
      for (it = *list; it != 0; it = AI_OBJ_LINKS(it)->next)
        last = it;
      r = gm_FindFreeObject();
      if (r == 0)
        return 0;
      AI_OBJ_LINKS(last)->next = r;
    } else {
      r = gm_FindFreeObject();
      if (r == 0)
        return 0;
      *list = r;
    }
  }
  pr = (char *)(&ai_ObjProtos[proto]);
  r->proto = (unsigned short)proto;
  sprintf(buf, "----->ObjID= %i ObjProt= %i", ai_Ids.nextObjectId, proto & 0xffff);
  r->objId = ai_Ids.nextObjectId;
  ai_Ids.nextObjectId++;
  if (b != 0)
    r->belongsTo = b->id;
  else if (o != 0)
    r->belongsTo = o->belongsTo;
  else if (c != 0)
    r->belongsTo = c->netId;
  r->heldBy = id;
  r->count = n;
  r->fill = AI_OBJ_FULL;
  r->flags = 0;
  AI_OBJ_LINKS(r)->list = 0;
  AI_OBJ_LINKS(r)->next = 0;
  f3gm_ObjectCount++;
  memset(r->kindData, 0, sizeof(r->kindData));
  switch (proto) {
  case ob_DUNKLE_ECKE:
    r->corner.evidence[0] = -1;
    r->corner.evidence[1] = -1;
    r->corner.evidence[2] = -1;
    r->corner.orderYear = ai_Clock.year - 1;
    break;
  case ob_STAMMTISCH:
    r->seats[0] = -1;
    r->seats[1] = -1;
    r->seats[2] = -1;
    r->seats[3] = -1;
    break;
  case ob_GEFANGENENLITERATUR:
    r->slots.first = 6;
    break;
  case ob_KARREN:
  case ob_KARREN_MITTEL:
  case ob_KARREN_GROSS:
    if (b != 0)
      r->belongsTo = ai_Chars[b->owner].netId;
    else if (o != 0)
      r->belongsTo = gm_ObjectBuildingOwner(o)->netId;
    else if (c != 0)
      r->belongsTo = c->netId;
    holder = id;
    found = gm_FindById(&b, &o, &c, holder);
    while (found != 0 && b == 0) {
      if (o != 0)
        holder = o->heldBy;
      found = gm_FindById(&b, &o, &c, holder);
    }
    r->cart.escort = 0;
    r->cart.patrolLevel = 2;
    if (b != 0)
      r->cart.buildingId = b->id;
    else
      r->cart.buildingId = -1;
    load = gm_CreateObject(r->objId, ob_LAGERFLAECHE_TRANSPORT, 1);
    load->count = r->proto - 0x133;
    scene = 0;
    load->slots.first = (unsigned char)r->proto - 0x33;
    home = gm_BuildQuery(1, 1, id);
    if (home != 0 && gm_IsCountrySite(home) != 0)
      scene = init_BuildingSceneUniverse(home);
    saved = d3_CurrentScene;
    d3if_SelectScene(scene, 1);
    if (gm_IsCountrySite(home) != 0)
      dummy = d3_FindObject(0, 0x100, 0, "dummy_TRANSPORTER");
    else
      dummy = d3_FindObject(AI_BLD_VIEW(home)->object, 0x100, 0, "dummy_TRANSPORTER");
    if (dummy != 0)
      d3_PointToWorld(dummy, &dummy->pos, &pos.v);
    else if (AI_BLD_VIEW(home)->object != 0) {
      pos.x = AI_BLD_VIEW(home)->object->pos.x;
      pos.y = AI_BLD_VIEW(home)->object->pos.y;
      pos.z = AI_BLD_VIEW(home)->object->pos.z;
    } else {
      pos.x = 0;
      pos.y = 0;
      pos.z = 0;
    }
    if (proto != ob_KARREN_GROSS) {
      /* the port's: by the object id, the same on every machine (the save's shared part holds the model); the
         original drew it from rand(), which a message's handler on arrival draws each machine's own */
      pick = r->objId % 3;
      if (pick == 0)
        model = ch_Create("arbeiter_KARREN", &pos.v);
      else if (pick == 1)
        model = ch_Create("holzfaeller_KARREN", &pos.v);
      else
        model = ch_Create("handwerker_KARREN", &pos.v);
    } else
      model = ch_Create("pferd_PFERD", &pos.v);
    AI_OBJ_VIEW(r)->sceneObj = model;
    ch_PreloadAnims(model, 1, "bewegung/karren_ziehen");
    init_HookObject(CH_OBJ(model), r, 1);
    sprintf(CH_OBJ(model)->name, "sp_%i", r->objId);
    if (proto == ob_KARREN)
      cart = d3_CreateObject(0, &pos.v, &rot, "ob_KARREN_klein");
    else if (proto == ob_KARREN_MITTEL)
      cart = d3_CreateObject(0, &pos.v, &rot, "ob_KARREN_mittel");
    else if (proto == ob_KARREN_GROSS)
      cart = d3_CreateObject(0, &pos.v, &rot, "ob_KARREN_GROSS");
    else
      cart = 0;
    if (cart != 0) {
      cart->stateFlags = (cart->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
      cart->D3OF_SCENESAVED_B = cart->D3OF_SCENESAVED_B & ~D3OF_SCENESAVED;
      ch_AttachTransport(model, cart);
      owner = c;
      if (owner == 0 && b != 0 && b->owner != 0xffff)
        owner = &ai_Chars[b->owner];
      if (owner != 0 && owner->crestPicture != 0 &&
          (owner->kind == AICHAR_COMPUTER || ai_IsHuman(owner)))
        set = (unsigned char)owner->crestPicture + 0x67;
      else
        set = 0;
      if (set != 0)
        d3if_SelectTextureSet(cart, cart->info, set, 1);
      cart->mask = 1;
      init_HookObject(cart, r, 1);
    }
    if (home == 0) {
      model->scriptGroup = -1;
      model->group = -1;
    } else if (gm_IsCountrySite(home) == 0) {
      ch_SetVisible(model, 0);
      model->scriptGroup = -1;
      model->group = -1;
    } else if (gm_IsCountrySite(home) != 0) {
      model->group = home->id;
      model->scriptGroup = -1;
    } else {
      model->scriptGroup = -1;
      model->group = -1;
    }
    r->cart.job = 0;
    d3if_SelectScene(saved, 1);
    break;
  case ob_PISTOLE:
  case ob_ARMBRUST:
    r->weapon.usesLeft = AI_WEAPON_SHOTS;
    break;
  case ob_BOMBE:
  case ob_TOPFGRANATE:
    r->weapon.usesLeft = AI_WEAPON_THROWS;
    break;
  case ob_ALCHIMISTENKAMMER:
  case ob_KANONENTURM:
  case ob_GEHEIMKABINETT:
    r->lab.broken = 0;
    break;
  }
  if (*pr == 0x17 || *pr == ' ' || *pr == '%')
    r->reserve = 0;
  return r;
}
/* 0x500970, adds the amount n of the object prototype proto to the owner id (a building / object / character found by 0x4fea50): an existing instance gets +n (+0xe), else 0x500190 creates one; an unknown owner writes the message "gm_AddObjekt(): Parent not found. ObjProt:%i Menge:%i" (the buffer is not shown). Returns the instance or 0 */

int gm_AddObjekt(int id, int proto, int n) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ **list;
  AIOBJ *r;
  char buf[512];

  if (proto == 0)
    return 0;
  if (gm_FindById(&b, &o, &c, id) == 0) {
    sprintf(buf, "gm_AddObjekt(): Parent not found. ObjProt:%i Menge:%i", proto,
            n);
    return 0;
  }
  if (b != 0)
    list = &AI_BLD_OBJECTS(b);
  else if (o != 0)
    list = &AI_OBJ_LINKS(o)->list;
  else if (c != 0)
    list = &AI_CHAR_OBJECTS(c);
  else
    return 0;
  r = gm_Query(*list, 1, 0, proto);
  if (r == 0)
    return (int)gm_CreateObject(id, proto, n);
  r->count += n;
  return (int)r;
}
/* 0x500a40, takes the amount n of the prototype proto from the owner id: 1 when it had enough (the instance is removed when it drops to 0 or below), else 0 */

int gm_TakeObjekt(int id, int proto, int n) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ **list;
  AIOBJ *r;

  if (gm_FindById(&b, &o, &c, id) == 0)
    return 0;
  if (b != 0)
    list = &AI_BLD_OBJECTS(b);
  else if (o != 0)
    list = &AI_OBJ_LINKS(o)->list;
  else if (c != 0)
    list = &AI_CHAR_OBJECTS(c);
  else
    return 0;
  r = gm_Query(*list, 1, 0, proto);
  if (r == 0 || r->count < n)
    return 0;
  r->count -= n;
  if (r->count <= 0)
    gm_RemoveObject(list, proto);
  return 1;
}
/* 0x500ae0, like 0x500a40 but creates a missing instance with 0 first and removes it when the amount is exactly 0 (a negative stock is possible) */

int gm_AddNegative(int id, int proto, int n) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ **list;
  AIOBJ *r;

  if (gm_FindById(&b, &o, &c, id) == 0)
    return 0;
  if (b != 0)
    list = &AI_BLD_OBJECTS(b);
  else if (o != 0)
    list = &AI_OBJ_LINKS(o)->list;
  else if (c != 0)
    list = &AI_CHAR_OBJECTS(c);
  else
    return 0;
  r = gm_Query(*list, 1, 0, proto);
  if (r == 0) {
    r = gm_CreateObject(id, proto, 1);
    r->count = 0;
  }
  r->count -= n;
  if (r->count == 0)
    gm_RemoveObject(list, proto);
  return 1;
}
/* 0x500b90, looks the kind of the building b up in gm_BuildingItemGroups (37 records: a kind byte and ten object prototypes) and collects its non-zero prototypes into the list gm_KindObjs (count gm_KindObjNum); 1 when the kind is not there (or no tables), else 0 */

int gm_BuildKindObjects(AIBLD *b) {
  G7GRP *g;
  int i, k;

  g = 0;
  for (i = 0; i < 37; i++) {
    if (gm_BuildingItemGroups[i].key == b->type) {
      g = &gm_BuildingItemGroups[i];
      break;
    }
  }
  if (g == 0)
    return 1;
  gm_KindObjNum = 0;
  for (k = 0; k < 10; k++) {
    if (g->items[k] != 0)
      gm_KindObjs[gm_KindObjNum++] = g->items[k];
  }
  return 0;
}
/* 0x500c20, collects the offers of the goods id from the 0x58 buildings into gm_Offers_xx7 (count f3gmt_NOffers_cnt): the market building offers what its market object (gm_FindMarketObject) holds, any other building flags the goods in its store object (0xff) and offers what its stall (0x2a) holds; the supply is the stall's amount (gm_ListAmount) less a quarter of its stock (gm_ListStock) times the goods' +0x1c, not below 0; each offer's price is gm_GoodsPrice(goods, ai_TownSlot) times the building's price factor, and the offers are sorted by price, highest first. Returns 0, 1 without the tables */

int gm_CollectOffers(int goods) {
  AIBLD *b;
  AIOBJ *s, *mk, *o;
  AISTORE tmp;
  int k, i, j, f;

  f3gmt_NOffers_cnt = 0;
  b = ai_Buildings;
  for (k = 0; k < 0x58; k++, b++) {
    if (b->type == 0)
      continue;
    f = 0;
    gm_Offers_xx7[f3gmt_NOffers_cnt].bld = 0;
    gm_Offers_xx7[f3gmt_NOffers_cnt].goodsObj = 0;
    gm_Offers_xx7[f3gmt_NOffers_cnt].stored = 0;
    if (b == ai_MarketBuilding()) {
      mk = gm_FindMarketObject(goods);
      if (mk != 0 && (o = gm_Query(AI_OBJ_LINKS(mk)->list, 1, 0, goods)) != 0) {
        gm_Offers_xx7[f3gmt_NOffers_cnt].bld = b;
        gm_Offers_xx7[f3gmt_NOffers_cnt].market = (int)mk;
        gm_Offers_xx7[f3gmt_NOffers_cnt].goodsObj = (int)o;
        gm_Offers_xx7[f3gmt_NOffers_cnt].count =
            gm_ListAmount(mk, o) -
            ((unsigned)(gm_ListStock(mk, o->proto) * o->reserve) / AI_GOODS_RESERVE_QUARTERS);
        gm_Offers_xx7[f3gmt_NOffers_cnt].count =
            gm_Offers_xx7[f3gmt_NOffers_cnt].count < 0 ? 0 : gm_Offers_xx7[f3gmt_NOffers_cnt].count;
        f3gmt_NOffers_cnt++;
      }
    } else {
      s = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_POTENTIAL);
      if (s != 0 && gm_Query(AI_OBJ_LINKS(s)->list, 1, 0, goods) != 0) {
        gm_Offers_xx7[f3gmt_NOffers_cnt].bld = b;
        gm_Offers_xx7[f3gmt_NOffers_cnt].stored = 1;
        f = 1;
      }
      mk = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
      if (mk != 0 && (o = gm_Query(AI_OBJ_LINKS(mk)->list, 1, 0, goods)) != 0) {
        gm_Offers_xx7[f3gmt_NOffers_cnt].bld = b;
        gm_Offers_xx7[f3gmt_NOffers_cnt].market = (int)mk;
        gm_Offers_xx7[f3gmt_NOffers_cnt].goodsObj = (int)o;
        gm_Offers_xx7[f3gmt_NOffers_cnt].count =
            gm_ListAmount(mk, o) -
            ((unsigned)(gm_ListStock(mk, o->proto) * o->reserve) / AI_GOODS_RESERVE_QUARTERS);
        gm_Offers_xx7[f3gmt_NOffers_cnt].count =
            gm_Offers_xx7[f3gmt_NOffers_cnt].count < 0 ? 0 : gm_Offers_xx7[f3gmt_NOffers_cnt].count;
        f3gmt_NOffers_cnt++;
      } else if (f)
        f3gmt_NOffers_cnt++;
    }
    /* @original: an empty statement block (a compiled-out statement macro) ends the body: the original
       re-zeroes esi in a block of its own there, which the type == 0 skip jumps past; without it VC6
       puts the xor at the loop head and cross-jumps the two supply tails the other way */
    do {
    } while (0);
  }
  for (i = 0; i < f3gmt_NOffers_cnt; i++)
    gm_Offers_xx7[i].price =
        gm_GoodsPrice(goods, ai_TownSlot) * gm_Offers_xx7[i].bld->storePriceFactor;
  for (i = 0; i < f3gmt_NOffers_cnt; i++) {
    for (j = i + 1; j < f3gmt_NOffers_cnt; j++) {
      if (gm_Offers_xx7[j].price > gm_Offers_xx7[i].price) {
        tmp = gm_Offers_xx7[i];
        gm_Offers_xx7[i] = gm_Offers_xx7[j];
        gm_Offers_xx7[j] = tmp;
      }
    }
  }
  return 0;
}
/* 0x500ec0, the market object of the town market building (0x6f1bc5's market 0x6f1bc8) that holds the goods id: looks through its objects 0x92 .. 0x97 / 0x2db for one with the goods id (query (2, 6, 0, id)) and returns its 0x116 object, 0 when none */

AIOBJ *gm_FindMarketObject(int id) {
  AIOBJ *l[8];
  int i;

  if (ai_MarketBuilding() != 0) {
    l[0] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_TISCHLER_SCHMIEDE);
    l[1] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_STEINMETZ_WIRT);
    l[2] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_PARFUM_KRAEUTER);
    l[3] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_ROHSTOFFE);
    l[4] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_IMPORTEUR);
    l[5] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_KIRCHE);
    l[6] = gm_Query(AI_BLD_OBJECTS(ai_MarketBuilding()), 1, 0, ob_MARKTSTAND_OKKULT);
    l[7] = 0;
    for (i = 0; l[i] != 0; i++) {
      if (gm_Query(AI_OBJ_LINKS(l[i])->list, 2, 6, 0, id) != 0)
        return gm_Query(AI_OBJ_LINKS(l[i])->list, 1, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    }
  }
  return 0;
}
/* 0x501000, the building of the type 0x47 (group (1, 0, 0x47)) whose int at +0x65 is the player p, 0 when none */

AIBLD *gm_FindTownKontor(int p) {
  AIBLD *b;

  b = gm_BuildQuery(1, 0, gb_KONTOR);
  while (b != 0) {
    if (b->townSlot == p)
      return b;
    b = gm_BuildNext();
  }
  return 0;
}
/* 0x501030, the next building of the query gm_BuildQuery (0x501190) started: walks the cursor gm_BQCursor over the used records of ai_Buildings and returns the first that matches every set criterion (type, id, master, owner, the class of its type; gm_BQStopFirst takes any); 0 when the table ends (the cursor is cleared) or more than 0x100 records were tested */

struct AIBLD *gm_BuildNext(void) {
  char m;
  AIBLD *end;

  m = 0;
  end = ai_Buildings + 0x100;
  if (gm_BQTested > 0x100)
    return 0;
  if (gm_BQFirstCall) {
    gm_BQFirstCall = 0;
    while (gm_BQCursor < end && gm_BQCursor->type == 0)
      gm_BQCursor++;
  } else {
    do
      gm_BQCursor++;
    while (gm_BQCursor < end && gm_BQCursor->type == 0);
  }
  /* @original end computed again after the walks (no code: VC6 reuses the value); the statement keeps the
     first-call walk's exit jumping to the shared end check instead of threading it into a return-0 copy */
  end = ai_Buildings + 0x100;
  if (gm_BQCursor >= end)
    return 0;
  for (;;) {
    if (gm_BQStopFirst)
      m = 1;
    /* @original: each criterion's mismatch jumps to one m = 0 block that VC6 lays out after the
       returns; the original reached it from every test as the else of the match (goto no) */
    if (gm_BQType == 0xff || gm_BQCursor->type == gm_BQType) {
      if (gm_BQType != 0xff)
        m = 1;
      if (gm_BQId != -1) {
        if (gm_BQCursor->id == gm_BQId)
          m = 1;
        else
          goto no;
      }
      if (gm_BQMaster != 0x7fff) {
        if (gm_BQCursor->masterId == gm_BQMaster)
          m = 1;
        else
          goto no;
      }
      if (gm_BQOwner != 0x7fff) {
        if (gm_BQCursor->owner == gm_BQOwner)
          m = 1;
        else
          goto no;
      }
      if (gm_BQClass != 0xff)
        m = ai_BldProtos[gm_BQCursor->type].kind == gm_BQClass;
    } else {
    no:
      m = 0;
    }
    gm_BQTested++;
    if (!m) {
      do
        gm_BQCursor++;
      while (gm_BQCursor < end && gm_BQCursor->type == 0);
    }
    if (gm_BQCursor >= end) {
      if (!m)
        gm_BQCursor = 0;
      break;
    }
    if (m)
      break;
  }
  return gm_BQCursor;
}
/* 0x501190, starts a building query and returns its first match (gm_BuildNext): resets the criteria, then reads n (kind, value) pairs: 0 the type, 1 the id, 2 a name (copied to gm_BQName, never tested), 3 the master id, 4 the owner, 5 the class of the type, 6 stop at the first (no value); the cursor starts at ai_Buildings. Used all over the exe (gm_BuildQuery(1, 5, 10) ..) */

struct AIBLD *gm_BuildQuery(int n, ...) {
  va_list ap;
  int i;

  gm_BQType = 0xff;
  gm_BQId = -1;
  gm_BQName = 0;
  gm_BQMaster = 0x7fff;
  gm_BQClass = 0xff;
  gm_BQOwner = 0x7fff;
  gm_BQFirstCall = 1;
  gm_BQTested = 0;
  gm_BQStopFirst = 0;
  if (n > 0) {
    va_start(ap, n);
    for (i = n; i != 0; i--) {
      switch ((unsigned char)va_arg(ap, int)) {
      case 0:
        gm_BQType = (unsigned char)va_arg(ap, int);
        break;
      case 1:
        gm_BQId = va_arg(ap, int);
        break;
      case 2:
        strcpy(gm_BQName, va_arg(ap, char *));
        break;
      case 3:
        gm_BQMaster = (unsigned short)va_arg(ap, int);
        break;
      case 4:
        gm_BQOwner = (unsigned short)va_arg(ap, int);
        break;
      case 5:
        gm_BQClass = (unsigned char)va_arg(ap, int);
        break;
      case 6:
        gm_BQStopFirst = 1;
        break;
      }
    }
    va_end(ap);
  }
  gm_BQCursor = ai_Buildings;
  return gm_BuildNext();
}
/* 0x5012b0, the first free record of the building table (0x100 records of 0xa9 bytes), 0 when it is full */

AIBLD *gm_FindFreeBuilding(void) {
  AIBLD *end, *b;

  end = ai_Buildings + 0x100;
  for (b = ai_Buildings; b < end; b++) {
    if (b->type == 0)
      break;
  }
  if (b >= end)
    return 0;
  return b;
}
/* 0x5012e0, frees the building b: a player's building (its owner a character of kind 6) frees its production setting (ai_FreeProdSetting); by type, 0x1e frees its plant records, 0x48 .. 0x4a its graveyard record, 0x4b .. 0x4d its heap block; every character living or working in it loses it, its object list is freed and the type set to 0 (free). Returns 0, -1 for no building, -2 for one already free */

int gm_FreeBuilding(AIBLD *b) {
  int i;

  if (b == 0)
    return -1;
  if (b->type == 0)
    return -2;
  /* the port's: every human's, as gm_CreateBuilding makes it */
  if (b->owner != 0xffff && ai_IsHuman(&ai_Chars[b->owner]))
    ai_FreeProdSetting(b->id);
  switch (b->type) {
  case gb_WALDSTUECK:
    veg_FreeMap(b);
    break;
  case gb_TOTENFELD:
  case gb_GOTTESACKER:
  case gb_FRIEDHOF:
    gv_FreeGraveyard(gv_Yard(b));
    b->yard = WORLD_REF_NONE;
    break;
  case gb_DOMIZIL:
  case gb_BURG:
  case gb_SCHLOSS:
    ahm_FreeRecord(b);
    break;
  }
  for (i = 0; i < 0x300; i++) {
    if (ai_BuildingOf(ai_Chars[i].residence) == b)
      ai_Chars[i].residence = WORLD_REF_NONE;
    if (ai_BuildingOf(ai_Chars[i].workplace) == b)
      ai_Chars[i].workplace = WORLD_REF_NONE;
  }
  if (AI_BLD_OBJECTS(b) != 0)
    gm_FreeList(&AI_BLD_OBJECTS(b));
  b->type = 0;
  ai_BuildingRetire(b);
  return 0;
}

/* 0x501400, stocks a new building b with the objects its building kind needs (gm_BuildingItemGroups: the kind byte and ten object prototypes): the container object 0xff (query (2, 6, 0, 0xff), created by gm_CreateObject when missing) gets each listed object with the amount 2 when it has none */
void gm_StockBuildingObjects(AIBLD *b) {
  AIOBJ *o;
  int i, k;

  for (i = 0; i < 37; i++) {
    if (b->type == gm_BuildingItemGroups[i].key) {
      o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_POTENTIAL);
      if (o != 0 || (o = gm_CreateObject(b->id, ob_POTENTIAL, 1)) != 0) {
        for (k = 0; k < 10; k++) {
          if (gm_BuildingItemGroups[i].items[k] != 0 &&
              gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, gm_BuildingItemGroups[i].items[k]) == 0)
            gm_CreateObject(o->objId, gm_BuildingItemGroups[i].items[k], 2);
        }
      }
    }
  }
}
/* 0x5014b0, sets the capacities of the objects of building b from its kind record (storeCap[0] / storeCap[1] / generalStoreCap): the object 0x2a gets cap[0] = the first, cap[1] = the second (each at least 2), or cap[0] = the third when the first two are 0; the object 0x116 gets the third in cap[0] in that case */

void gm_SetCapacities(AIBLD *b) {
  const AIBLDPROTO *k;
  AIOBJ *o;

  k = &ai_BldProtos[b->type];
  o = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_LAGERFLAECHE, 6);
  if (o != 0) {
    if (k->storeCap[0] == 0 && k->storeCap[1] == 0 && k->generalStoreCap != 0) {
      o->capacity[0] = k->generalStoreCap;
    } else {
      o->capacity[0] = k->storeCap[0] < 2 ? 2 : k->storeCap[0];
      o->capacity[1] = k->storeCap[1] < 2 ? 2 : k->storeCap[1];
    }
  }
  o = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_LAGERFLAECHE_ALLGEMEIN, 6);
  if (o != 0 && k->storeCap[0] == 0 && k->storeCap[1] == 0 && k->generalStoreCap != 0)
    o->capacity[0] = k->generalStoreCap;
}

/* 0x501580, creates a building of the kind k for the owner own (a character slot, 0xffff none) in the next free instance (gm_FindFreeBuilding): a new id (ai_Ids.nextObjectId), the owner and master words, the start values (budget 0x7d00, wage rate 100, level 100, price factor 1.0, no smoke effect), a player's production setting (ai_ProdSetting), a name picked at random from the up to 12 names of its kind that no building has yet (the kind's own name when none is free; "Building name too long: %s" is the unused error text), the objects of its prototype (the rooms of the kinds 2 / 6 by gm_AllocRaum, the others while no room came before), its main room and the per-kind extras: the creation time and the owner's netId for the kinds 4 .. 7, -1 for 0xb .. 0xd, 10 / 3 / 5 for 0xe .. 0x10, the object 0x1b5 for 0x14 .. 0x16, the "f3_gm:PlantMap" of 0x1e, the price factor 0.8 of 0x1e .. 0x20, the graveyard of 0x48 .. 0x4a, the "AHM_INFO" block of 0x4b .. 0x4d; then the capacities and the kind's stock (gm_SetCapacities, gm_StockBuildingObjects). Returns the building, 0 when there are no tables or no free instance */
AIBLD *gm_CreateBuilding(unsigned char k, unsigned short own) {
  AIBLD *b;
  const AIBLDPROTO *base;
  const AIBLDPROTO *bt;
  char *name;
  AHMREC *info;
  /* @original: the four buffers as two records (err + dbg, names + cand). The frame
     holds them in that order (cand, names, dbg, err from ebp), which no set of four
     separate arrays gives: the density sort puts names below dbg, and a block-local
     dbg shares err's slot. names must start its record (an offset lea of the loop
     preheader stops VC6 copying it into both arms of the name if / else). */
  struct {
    char err[0x200];
    char dbg[0x100];
  } m;
  struct {
    char names[12][0x40];
    char cand[0x100];
  } t;
  int i, j, n, any, id;
  const AIOBJPROTO *g;
  unsigned short u;
  AIOBJ *s;
  AIOBJ *o;

  base = ai_BldProtos;
  if (base == 0)
    return 0;
  any = 0;
  b = gm_FindFreeBuilding();
  if (b == 0)
    return 0;
  bt = base + k;
  b->type = k;
  sprintf(m.dbg, "----->GebID= %i GebProt= %i", ai_Ids.nextObjectId, k);
  b->id = ai_Ids.nextObjectId;
  ai_Ids.nextObjectId++;
  b->masterId = own;
  b->owner = own;
  b->mainRoom = 0;
  AI_BLD_OBJECTS(b) = 0;
  AI_BLD_VIEW(b)->object = 0;
  b->travelWeight = 0;
  b->budget = 0x7d00;
  b->wageRate = 100;
  b->treatment = 2;
  b->storePriceRate = 100;
  b->storePriceFactor = 1.0f;
  b->condition = 100;
  AI_BLD_VIEW(b)->smokeEffect = -1;
  /* the port's: every human's (kind 6 on his machine, 7 on the others), so that every machine has the setting */
  if (own != 0xffff && ai_IsHuman(&ai_Chars[own]))
    ai_ProdSetting(b);
  memset(&b->workSet, 0, sizeof(b->workSet));
  b->workSet.flags |= AI_WORK_ORDER_ACTIVE;
  b->workSet.target = -1;
  AI_ZERO(b->kindData, 0x30);
  n = 0;
  name = txt_Ptrs[TXT_GEB_KEIN_GEBAEUDE_POOL + k * 0xe];
  if (*name != 0)
    strcpy(b->name, txt_Ptrs[TXT_GEB_KEIN_GEBAEUDE_POOL + (k * 0xe - 2)]);
  else
    strcpy(b->name, "");
  for (i = 0; i < 0xc; i++) {
    name = txt_Ptrs[TXT_GEB_KEIN_GEBAEUDE_POOL + (k * 0xe + i)];
    if (*name != 0) {
      strcpy(t.cand, txt_Ptrs[TXT_GEB_KEIN_GEBAEUDE_POOL + (k * 0xe + i)]);
      for (j = 0; j < 0x100; j++) {
        if (ai_Buildings[j].type != 0 && strcmp(ai_Buildings[j].name, t.cand) == 0)
          break;
      }
      if (j < 0x100)
        continue;
      if (strlen(t.cand) < 0x20)
        strcpy(t.names[n++], t.cand);
      else
        sprintf(m.err, "Building name too long: %s", t.cand);
    }
  }
  if (n != 0)
    strcpy(b->name, t.names[simrng_Random(n)]); /* the port's: simrng.h */
  for (i = 0; i < 0x40; i++) {
    u = bt->treeObjects[i];
    if (u == 0)
      break;
    if (u != 0xffff) {
      id = u & 0x7fff;
      g = (&ai_ObjProtos[id]);
      /* @original: two arms (cross-jumped later): with the 0x1e case's own stores
         below they give 100 basic blocks, so VC6 runs the bulk split in regions
         (any in edi, the zero in ebx and the objs pointer in n's slot) */
      if (g->type == 2)
        any = 1;
      else if (g->type == 6)
        any = 1;
      if (u & 0x8000) {
        if (g->type == 2 || g->type == 6) {
          any = 1;
          gm_AllocRaum(b, id);
        } else if (any == 0)
          gm_CreateObject(b->id, id, 1);
      }
    }
  }
  s = gm_Query(AI_BLD_OBJECTS(b), 1, 4, 2);
  while (s != 0) {
    if (s->proto != ob_AUSSEN_RAUM) {
      b->mainRoom = s->proto;
      break;
    }
    s = gm_QueryNext();
  }
  s = gm_GetGebaeudeHauptraum(b);
  if (s != 0)
    b->mainRoom = s->proto;
  if (gm_IsCountrySite(b) != 0)
    b->travelWeight = 0x1388;
  switch (k) {
  case gb_HAUS:
  case gb_BUERGERHAUS:
  case gb_VILLA:
  case gb_PALAZZO:
    b->created = ai_Clock;
    if (own != 0xffff)
      b->ownerNetId = ai_Chars[own].netId;
    else
      b->ownerNetId = -1;
    break;
  case gb_KIRCHE:
  case gb_DOM:
  case gb_KATHEDRALE:
    o = gm_CreateObject(b->id, ob_THEMA_PREDIGT, 1);
    if (o != 0) {
      o->sermon.enabled = 0;
      o->sermon.text1 = -1;
      o->sermon.text2 = -1;
      o->sermon.target = -1;
    }
    break;
  case gb_KONTOR:
    b->travelWeight = 0x13880;
    break;
  case gb_WALDSTUECK:
    b->plantMap = gm_PlantMapRef(veg_AllocMap());
    b->travelWeight = 100;
    b->storePriceFactor = 0.8f;
    break;
  case gb_STEINBRUCH:
  case gb_MINE:
    b->travelWeight = 100;
    b->storePriceFactor = 0.8f;
    break;
  case gb_SCHAENKE:
  case gb_WIRTSHAUS:
  case gb_GASTHAUS:
    b->takings = 0;
    b->guests = 0;
    b->served = 0;
    b->lastTakings = 0;
    break;
  case gb_SCHMUGGLERLOCH:
  case gb_UNTERSCHLUPF:
  case gb_DIEBESGILDE:
    b->hostage = -1;
    break;
  case gb_WECHSELSTUBE:
  case gb_GELDLEIHE:
  case gb_BANKHAUS:
    b->interest = 10;
    b->messengerFee = 3;
    b->exchangeFee = 5;
    break;
  case gb_TOTENFELD:
  case gb_GOTTESACKER:
  case gb_FRIEDHOF:
    gv_AllocGraveyard(b);
    gv_BuryNewDead(b, 3);
    break;
  case gb_DOMIZIL:
  case gb_BURG:
  case gb_SCHLOSS:
    info = ahm_AllocRecord();
    b->alchemist = ahm_AlchemistRef(info);
    info->alchemist = -1;
  }
  if (b->type == gb_RATHAUS)
    b->mainRoom = ob_RATHAUS_HALLE;
  gm_SetCapacities(b);
  gm_BuildingClass(b->type);
  gm_StockBuildingObjects(b);
  return b;
}
/* 0x501b50, the main object of the building b, chosen by its building class (gm_BuildingClass): the classes 1 / 7 / 8 look by kind for the object 0x205 (kind 0x1d), 0x12e (0x16), 0x54 (4) or 0xfd (0x1f); class 4 takes the object 0xf7, a country site (gm_IsCountrySite) the 0xfd; otherwise (or when that object is missing) the first room of the kind's prototype list (an object of goods class 2 other than 0xfd). Returns the object, 0 when there is none */
AIOBJ *gm_BuildingMainObject(const AIBLD *b) {
  const AIBLDPROTO *bt;
  const AIOBJPROTO *g;
  AIOBJ *o;
  int cls, i;
  unsigned id;

  o = 0;
  cls = gm_BuildingClass(b->type);
  bt = &ai_BldProtos[b->type];
  if (cls != 1 && cls != 7 && cls != 8) {
    if (cls == 4)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_KIRCHE_SCRIPTORIUM);
    else if (gm_IsCountrySite(b) != 0)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
    else {
      for (i = 0; i < 0x40; i++) {
        if (bt->treeObjects[i] != 0xffff) {
          id = bt->treeObjects[i] & 0x7fff;
          g = (&ai_ObjProtos[id]);
          if (g->type == 2 && id != 0xfd)
            return gm_Query(AI_BLD_OBJECTS(b), 1, 0, id);
        }
      }
    }
  } else {
    if (bt->kind == gt_FRIEDHOF)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_FRIEDHOFSKAPELLE);
    else if (bt->kind == gt_WIRTSHAUS)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_WIRTSHAUS_KELLER);
    else if (bt->kind == gt_DIEBESGILDE)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_DIEBESGILDE_AUFENTHALTSRAUM);
    else if (bt->kind == gt_ZIGEUNERLAGER)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
    if (o == 0) {
      for (i = 0; i < 0x40; i++) {
        if (bt->treeObjects[i] != 0xffff) {
          id = bt->treeObjects[i] & 0x7fff;
          g = (&ai_ObjProtos[id]);
          if (g->type == 2 && id != 0xfd)
            return gm_Query(AI_BLD_OBJECTS(b), 1, 0, id);
        }
      }
    }
  }
  return o;
}
/* 0x501ce0, the main room of the building b ("gm_GetGebaeudeHauptraum", ai.c's error texts): the object 0xfd of a country site (gm_IsCountrySite), the 0x54 of a kind-type 4 building, else the first object of the goods class 2 in its list that is not the 0xfd; 0 when there is none */

AIOBJ *gm_GetGebaeudeHauptraum(const AIBLD *b) {
  const AIBLDPROTO *k;
  AIOBJ *o;

  gm_BuildingClass(b->type);
  k = &ai_BldProtos[b->type];
  if (gm_IsCountrySite(b) != 0)
    return gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
  if (k->kind == 4)
    return gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_DIEBESGILDE_AUFENTHALTSRAUM);
  o = gm_Query(AI_BLD_OBJECTS(b), 1, 4, 2);
  while (o != 0 && o->proto == ob_AUSSEN_RAUM)
    o = gm_QueryNext();
  return o;
}
/* 0x501d80, the class of a building kind (the type byte of the kind record): 3 for 1 / 3 / 6 / 0xf, 6 for 2 / 0x1e, 8 for 4 / 5 / 9, 4 for 7, 1 for 8 / 0xe / 0x12 / 0x14 .. 0x16 / 0x1d / 0x1f / 0x20, 2 for 0xb .. 0xd, 7 for 0x13, 5 for 0x17 .. 0x1a, 9 for 0x21, else 0 */

int gm_BuildingClass(int kind) {
  switch (ai_BldProtos[kind].kind) {
  case gt_WALDSTUECK:
  case gt_STEINBRUCH:
  case gt_MINE:
    return 2;
  case gt_STADTWACHE:
    return 7;
  case gt_DIEBESGILDE:
  case gt_GELDLEIHE:
  case gt_LAGERHAUS:
    return 8;
  case gt_KRAEUTERLADEN:
  case gt_PARFUMERIE:
  case gt_SCHMIEDE:
  case gt_STEINMETZ:
  case gt_TISCHLER:
  case gt_WIRTSHAUS:
  case gt_FRIEDHOF:
  case gt_ZIGEUNERLAGER:
  case gt_SCHNEIDEREI:
    return 1;
  case gt_PERSONALWOHNUNG:
  case gt_BRUNNEN:
  case gt_GEFAENGNIS:
  case gt_RATHAUS:
    return 3;
  case gt_KIRCHE:
    return 4;
  case gt_ZUNFTHAUS_PARFUMEURE:
  case gt_ZUNFTHAUS_SCHMIEDE:
  case gt_ZUNFTHAUS_STEINMETZ:
  case gt_ZUNFTHAUS_TISCHLER:
    return 5;
  case gt_WOHNUNG:
  case gt_DOMIZIL:
    return 6;
  case gt_STATUE:
    return 9;
  }
  return 0;
}
/* 0x501e40, the nearest other building of the type kind to the building b (both need an object at +0x61; not a home (0x502520), not a type-10 (0x5024f0) one): by the squared-root distance of the positions 0x458a20 gives, 0 when none */

AIBLD *gm_NearestBuilding(AIBLD *b, unsigned kind) {
  float best, d, dx, dy, dz;
  AIBLD *r, *p;
  const AIBLDPROTO *k;
  D3OBJECT *o;
  D3VECTOR4 v1, v2;

  r = 0;
  best = 1e+08f;
  if (b != 0 && AI_BLD_VIEW(b)->object != 0) {
    p = gm_BuildQuery(1, 6);
    while (p != 0) {
      k = &ai_BldProtos[p->type];
      if (gm_IsCountrySite(p) == 0 && gm_IsMarketplace(p) == 0 &&
          (o = AI_BLD_VIEW(p)->object) != 0 && p != b && k->kind == kind) {
        d3_PointToWorld(o, &o->pos, &v1.v);
        d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &v2.v);
        dx = v1.x - v2.x;
        dy = v1.y - v2.y;
        dz = v1.z - v2.z;
        d = (float)sqrt(dx * dx + dy * dy + dz * dz);
        if (d < best) {
          r = p;
          best = d;
        }
      }
      p = gm_BuildNext();
    }
    return r;
  }
  return 0;
}
/* 0x501f60, the building of the kind kind nearest to the building b (by the scene positions of their objects) among those without an owner, as gm_NearestBuilding (0x501e40) but owner 0xffff only: of the query (1, 6), not a country site (gm_IsCountrySite), not of type 10 (gm_IsMarketplace), with a scene object, not b itself. Returns it, 0 when there is none */

AIBLD *gm_NearestFreeBuilding(AIBLD *p, unsigned kind) {
  AIBLD *b = p;
  float best, d, dx, dy, dz;
  AIBLD *r, *q;
  struct D3OBJECT *o;

  best = 1e+08f;
  r = 0;
  q = gm_BuildQuery(1, 6);
  while (q != 0) {
    if (gm_IsCountrySite(q) == 0 && gm_IsMarketplace(q) == 0 && (o = AI_BLD_VIEW(q)->object) != 0 &&
        q != b && q->type == kind && q->owner == 0xffff) {
      dx = o->pos.x - AI_BLD_VIEW(b)->object->pos.x;
      dy = o->pos.y - AI_BLD_VIEW(b)->object->pos.y;
      dz = o->pos.z - AI_BLD_VIEW(b)->object->pos.z;
      d = (float)sqrt(dx * dx + dy * dy + dz * dz);
      if (d < best) {
        r = q;
        best = d;
      }
    }
    q = gm_BuildNext();
  }
  return r;
}
/* 0x502020, the building with the id (+1) in the building table, 0 when none */

struct AIBLD *gm_FindBuildingById(int id) {
  int i;
  AIBLD *p;

  i = 0;
  p = ai_Buildings;
  while (p->type == 0 || p->id != id) {
    i++;
    p++;
    if (i >= 0x100)
      return 0;
  }
  return &ai_Buildings[i];
}
/* 0x502060, the number of the building kind with the name (case-insensitive; the name is at +1 of each 0x24d-byte record), 0 when none */

int gm_FindBuildingKind(char *name) {
  int n;

  for (n = 0; n < 0x58; n++) {
    if (stricmp(name, ai_BldProtos[n].name) == 0)
      return n;
  }
  return 0;
}
/* 0x5020a0, writes the numbers of all building kinds with the type byte t into out and returns their count */

int gm_ListBuildingsOfType(unsigned t, int *out) {
  int k, n;

  n = 0;
  for (k = 0; k < 0x58; k++) {
    if (ai_BldProtos[k].kind == t) {
      out[n] = k;
      n++;
    }
  }
  return n;
}

/* the job list of a building kind record (the six job numbers at +0x223, 0-terminated): returns code from the
   caller when the job number v is in it */
#define JOB_FIND(rec, v, code)                                                 \
  for (j = 0; j < 6; j++) {                                                    \
    if ((rec)->jobs[j] == 0)                                                   \
      break;                                                                   \
    if ((v) == (rec)->jobs[j])                                                 \
      return code;                                                             \
  }

/* 0x5020e0, whether the character c may take a job in the building kind k: 0 no, 1 yes, 2 yes in another building of the same type (gm_ListBuildingsOfType); by the kind's class (gm_BuildingClass): 1 / 7 (type 0x13 only) / 8 the job number of c for the kind (gm_TitleJob) is in the kind's job list, 2 never, 3 by the character's profession (0xf: types 1 / 0xf / 6, 0xa: type 3), 4 the kind's own list only, 6 by the character's level against a limit per kind (1 / 3 / 4 / 5), giving 1 or 2; with gm_AllowAll every person (kind 6 / 7) may */
int gm_MayTakeJob(int k, int c) {
  int cls, i, j, n;
  const AIBLDPROTO *p;
  AICHAR *ch;
  int v;
  int list[8];
  int lim, job;

  cls = gm_BuildingClass(k);
  p = &ai_BldProtos[k];
  job = gm_BuildingJob(p->kind);
  v = gm_TitleJob(c, job);
  if (c == 0xffff)
    return 0;
  ch = &ai_Chars[c];
  if (gm_AllowAll != 0 && ai_IsHuman(ch))
    return 1;
  if (cls == 1) {
    JOB_FIND(p, v, 1);
    n = gm_ListBuildingsOfType(p->kind, list);
    for (i = 0; i < n; i++) {
      p = &ai_BldProtos[list[i]];
      JOB_FIND(p, v, 2);
    }
    return 0;
  }
  if (cls == 2)
    return 0;
  if (cls == 3) {
    if (ch->officeKind == AI_OFFICE_MAYOR && (p->kind == 1 || p->kind == 0xf || p->kind == 6))
      return 1;
    if (ch->officeKind == AI_OFFICE_BUILDER && p->kind == 3)
      return 1;
    return 0;
  }
  if (cls == 7) {
    if (p->kind == 0x13) {
      JOB_FIND(p, v, 1);
      n = gm_ListBuildingsOfType(gt_STADTWACHE, list);
      for (i = 0; i < n; i++) {
        p = &ai_BldProtos[list[i]];
        JOB_FIND(p, v, 2);
      }
    }
    return 0;
  }
  if (cls == 4) {
    JOB_FIND(p, v, 1);
    return 0;
  }
  if (cls == 6) {
    lim = 0;
    switch (k) {
    case gb_HAUS:
      lim = 1;
      break;
    case gb_BUERGERHAUS:
      lim = 3;
      break;
    case gb_VILLA:
    case gb_DOMIZIL:
    case gb_BURG:
    case gb_SCHLOSS:
      lim = 4;
      break;
    case gb_PALAZZO:
      lim = 5;
      break;
    }
    return (ch->titleLevel < lim) + 1;
  }
  if (cls == 8) {
    JOB_FIND(p, v, 1);
    n = gm_ListBuildingsOfType(p->kind, list);
    for (i = 0; i < n; i++) {
      p = &ai_BldProtos[list[i]];
      JOB_FIND(p, v, 2);
    }
    return 0;
  }
  return 1;
}
/* 0x5024f0, 1 when the building b is of the type 10 (the town market) */

int gm_IsMarketplace(const AIBLD *b) { return ai_BldProtos[b->type].kind == gt_MARKTPLATZ; }
/* 0x502520, 1 when the building b is a site outside the town with a scene of its own and the outside room
   ob_AUSSEN_RAUM (cm.c picks that scene by it): the forest, quarry, mine, robbers' camp, Kontor, graveyard and gypsy
   camp */

int gm_IsCountrySite(const AIBLD *b) {
  unsigned char k;

  if (b == 0)
    return 0;
  k = ai_BldProtos[b->type].kind;
  if (k == gt_WALDSTUECK || k == gt_MINE || k == gt_STEINBRUCH || k == gt_RAEUBERLAGER || k == gt_KONTOR ||
      k == gt_FRIEDHOF || k == gt_ZIGEUNERLAGER)
    return 1;
  return 0;
}

extern int ai_CharCount; /* 0x6f1bc0 */
int cm_SendOwnership(int a, int b, int c);                  /* 0x4c54a0 */
void cm_SendBoss(int charId, int bldId);                             /* 0x4c5540 */
void he_MessageBoxQuickjump(int a1, int a2, char *text, int fl, int a5, int a6,
                            int a7, char *jump, char *text2); /* 0x53dee0 */
void he_EndPersonEvents(struct AICHAR *p);  /* 0x5538b0 */
void he_EndLoansWith(struct AICHAR *ev); /* 0x568aa0 */

/* 0x502570, the string-table number (0x60e + n) of the picture of the good o (an object of the kinds 2 / 6): the pairs (prototype number, n) of a local table (0x13 -> 1, 0x54 -> 2, 0x15 -> 4 ..), searched for the object's prototype number up to the 0 entry; -1 when it is not in it or the object is of another kind */
int gm_GoodPicture(AIOBJ *o) {
  int t[55][2] = {
      {0x13, 0x1},   {0x54, 0x2},   {0x15, 0x4},   {0x18, 0xd},   {0x14, 0x9},
      {0x16, 0x18},  {0x17, 0xf},   {0x37, 0x0},   {0x12, 0x19},  {0x9, 0x1},
      {0xcf, 0x20},  {0xd6, 0x1b},  {0xdd, 0x1f},  {0x120, 0xa},  {0x12e, 0x1c},
      {0x10e, 0x1d}, {0x110, 0x1},  {0x114, 0x1e}, {0x139, 0x1e}, {0x138, 0x1},
      {0x137, 0x1d}, {0xf2, 0xe},   {0xe6, 0x21},  {0xe5, 0x21},  {0xf0, 0xb},
      {0xf7, 0x1c},  {0xb7, 0x15},  {0xba, 0x1a},  {0xbb, 0x5},   {0x4d, 0x7},
      {0x5c, 0x14},  {0x60, 0x12},  {0x65, 0x1a},  {0x145, 0x2},  {0x146, 0x15},
      {0x14c, 0x16}, {0x74, 0x20},  {0x85, 0x20},  {0x118, 0x20}, {0x9b, 0x20},
      {0xa5, 0x1c},  {0xf3, 0x22},  {0x205, 0x23}, {0x21b, 0x24}, {0x211, 0x25},
      {0x276, 0x26}, {0x28a, 0x27}, {0x27f, 0x28}, {0x24b, 0x29}, {0x256, 0x2a},
      {0x266, 0x9},  {0x2c, 0x20},  {0x2d, 0x20},  {0x33, 0x20},  {0x0, -1}};
  const AIOBJPROTO *g;
  int i;

  g = &ai_ObjProtos[o->proto];
  if (g->type == 2 || g->type == 6) {
    i = 0;
    do {
      if (t[i][0] == o->proto)
        return t[i][1] + 0x60e;
      i++;
    } while (t[i][0] != 0);
  }
  return -1;
}
typedef struct
    GMSLOTOBJS {       /* the context of gm_CollectSlotObject (0x204 bytes) */
  D3OBJECT *obj[0x40]; /* 0x000, the objects */
  int key[0x40];       /* 0x100, their prototype keys */
  int n;               /* 0x200, the count */
} GMSLOTOBJS;

/* 0x5029f0, callback of 0x438d40 for 0x502a60: collects the objects whose prototype (low 24 bits of +0x48) is of the kind 0x21 and has
   its top byte 1 into list (0x40 objects, then their keys, then the count); true while there is room */

char gm_CollectSlotObject(D3OBJECT *o, void *ctx) {
  GMSLOTOBJS *list = ctx;
  int key;

  key = o->pickId & GM_OBJ_PROTO_MASK;
  if (o->pickBytes[3] == 1 && ai_ObjProtos[key].type == 0x21) {
    list->key[list->n] = key;
    list->obj[list->n] = o;
    list->n++;
  }
  return list->n < 0x40;
}
/* 0x502a60, when the panel shown (sv_PanelShown) is the scene: the five slot bytes of the character c (+0x80 of its record) give the wanted keys 0x17f + 6 k + (int)(slot / 42 - 0.5), 0 for an empty slot; the default scene's objects of goods kind 0x21 (gm_CollectSlotObject) are switched off (d3if_ShowTree (obj, 0)) and those whose key is wanted on again */
void gm_ShowSlotObjects(AIBLD *unused, AIOBJ *scene, int c) {
  int want[5];
  GMSLOTOBJS list;
  int i, k, v;
  unsigned char *s;

  (void)unused;
  if (sv_PanelShown == scene) {
    s = ai_Chars[c].skills;
    for (k = 0, i = 0; k < 0x1e; k += 6, s++, i++) {
      v = (int)((float)(*s / 42.0f) - 0.5f) + 0x17f + k;
      if (*s == 0)
        v = 0;
      want[i] = v;
    }
    memset(&list, 0, sizeof(list));
    d3_ForEachObject(d3_DefaultScene, 0, 0xc0, gm_CollectSlotObject, &list);
    for (i = 0; i < list.n; i++) {
      d3if_ShowTree(list.obj[i], 0);
      for (k = 0; k < 5; k++)
        if (list.key[i] == want[k])
          d3if_ShowTree(list.obj[i], 1);
    }
  }
}

/* ---- the character and building life cycle 0x502b60 .. 0x504510 (ROUGH drafts, written out of address order at the end of the file) ---- */

/* 0x502b60, hands the building b to the owner own (a character slot, 0xffff: only the master is set) with the master character master: a player owner (kind 6) loses the building's production setting (ai_FreeProdSetting), a player new owner gets one (ai_ProdSetting); the old owner's home (residence) link is cleared; a home (type 2) shows its objects (gm_ShowBuildingObjects) and becomes the new owner's home unless it has one of a higher type; for a person owner (kind 6 / 7) the character working there under the master (gm_FindCharacterByMaster) loses title and flag, and its building for the types 5 / 9; every cart (goods kind 0x1d) of the building gets the owner's netId and its model the owner's texture set (crestPicture - 0x599 for the kinds 5 / 6 / 7); last the banners are removed in scene 0 (sv_RemoveBanners) and, for another character of kind 5 / 6 / 7 than the player's with a model, made again (sv_CreateBanners) */
void gm_AssignBuilding(AIBLD *b, unsigned master, unsigned own) {
  AIBLD *bd;
  const AIBLDPROTO *p;
  unsigned short o;
  AIBLD *home;
  AICHAR *per;
  AICHAR *ch;
  AIOBJ *w;
  CHARACTER *ob;
  int cnt, scn, owid;
  char t;

  bd = b;
  p = &ai_BldProtos[bd->type];
  bd->masterId = master;
  if (own != 0xffff) {
    o = bd->owner;
    if (o != own) {
      /* the port's: every human's, as gm_CreateBuilding makes it */
      if (o != 0xffff && ai_IsHuman(&ai_Chars[o]))
        ai_FreeProdSetting(bd->id);
      if (ai_IsHuman(&ai_Chars[own]))
        ai_ProdSetting(b);
    }
    o = bd->owner;
    if (o != 0xffff && ai_BuildingOf(ai_Chars[o].residence) == bd)
      ai_Chars[o].residence = WORLD_REF_NONE;
    bd->owner = own;
    if (p->kind == 2) {
      gm_ShowBuildingObjects(b);
      if (p->kind == 2) {
        home = ai_BuildingOf(ai_Chars[bd->owner].residence);
        if (home == 0 || home->type <= bd->type)
          ai_Chars[bd->owner].residence = ai_BuildingRef(bd);
      }
    }
    t = ai_Chars[own].kind;
    if (t == AICHAR_HUMAN) {
      per = gm_FindCharacterByMaster(b);
      if (per != 0) {
        per->staffKind = 0;
        per->workSet.flags &= ~AI_WORK_ORDER_ACTIVE;
        if (p->kind == 5 || p->kind == 9)
          per->workplace = WORLD_REF_NONE;
      }
    }
    cnt = 0x5008;
    w = ai_Objects;
    do {
      if (w->proto != 0 && ai_ObjProtos[w->proto].type == 0x1d &&
          w->cart.buildingId == bd->id) {
        w->belongsTo = ai_Chars[own].netId;
        if (AI_OBJ_LINKS(w)->list != 0)
          AI_OBJ_LINKS(w)->list->belongsTo = ai_Chars[own].netId;
        scn = d3_CurrentScene;
        ob = AI_OBJ_VIEW(w)->sceneObj;
        if (ai_Chars[own].crestPicture == 0 ||
            ((t = ai_Chars[own].kind) != 5 && t != AICHAR_HUMAN))
          owid = 0;
        else
          owid = ai_Chars[own].crestPicture - 0x599;
        d3if_SelectScene(d3t_SceneIndex(ch_Scene(ob)), 1);
        if (CH_OBJ(ob)->info == 0)
          ch_InflateModel(ob);
        d3if_SelectTextureSet(ch_Puppet(ob)->transport->obj, ch_Puppet(ob)->transport->obj->info,
                              owid, 1);
        d3if_SelectScene(scn, 1);
      }
      w++;
      cnt--;
    } while (cnt != 0);
    ch = &ai_Chars[own];
    if ((char *)ch != (char *)ai_TownChar && AI_BLD_VIEW(bd)->object != 0 &&
        ((t = ch->kind) == AICHAR_HUMAN || t == 5)) {
      scn = d3_CurrentScene;
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      sv_RemoveBanners(b);
      sv_CreateBanners(b);
      d3if_SelectScene(scn, 1);
      return;
    }
    scn = d3_CurrentScene;
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    sv_RemoveBanners(b);
    d3if_SelectScene(scn, 1);
  }
}
/* 0x502e30, for a building of the type 2: runs 0x502a60 for every object of the kind 2 in its list (up to 32), with the building's owner (+0x27) */

void gm_ShowBuildingObjects(AIBLD *b) {
  AIOBJ *l[32];
  AIOBJ *o;
  int n, i;

  n = 0;
  if (ai_BldProtos[b->type].kind == gt_WOHNUNG) {
    o = gm_Query(AI_BLD_OBJECTS(b), 1, 4, 2);
    while (o != 0) {
      l[n] = o;
      n++;
      o = gm_QueryNext();
    }
    for (i = 0; i < n; i++)
      gm_ShowSlotObjects(b, l[i], b->owner);
  }
}
/* 0x502eb0, lists the characters working in the building b (their building, bld, is b) into out and returns their number (also out[0]): out[1 ..] (0xc) those with the title of the kind's first job rank (+0x22f), out[0xd ..] (0xc) of the second (+0x230), out[0x19 ..] (0xc) the others, out[0x25] the one whose job is one of the kind's two jobs (+0x223 / +0x224, both set); the lists are filled with 0xffff */
int gm_ListWorkers(AIBLD *b, int *out) {
  int i, n, j;
  int n1, n2, n3;
  const AIBLDPROTO *k;

  k = &ai_BldProtos[b->type];
  out[0] = 0;
  for (j = 0; j < 0x18; j++)
    out[1 + j] = 0xffff;
  for (j = 0; j < 0xc; j++)
    out[0x19 + j] = 0xffff;
  out[0x25] = 0xffff;
  n = 0;
  n1 = 0;
  n2 = 0;
  n3 = 0;
  for (i = 0; i < 0x300; i++) {
    if (ai_BuildingOf(ai_Chars[i].workplace) == b) {
      if (k->journeymanKind == (unsigned char)ai_Chars[i].staffKind)
        out[1 + n1++] = ai_Chars[i].id;
      else if (k->apprenticeKind == (unsigned char)ai_Chars[i].staffKind)
        out[0xd + n2++] = ai_Chars[i].id;
      else if (k->jobs[0] != 0 && k->jobs[1] != 0 &&
               (k->jobs[0] == ai_Chars[i].professionTitle || k->jobs[1] == ai_Chars[i].professionTitle))
        out[0x25] = i;
      else
        out[0x19 + n3++] = ai_Chars[i].id;
      n++;
    }
  }
  out[0] = n;
  return n;
}
/* 0x502fd0, the sale of the building with the id id to the character with the netId buyer for price (the job record
   job, the building offer, may be 0; boss: also make the buyer the boss of a home): in the message group
   "buy_building" the buyer pays the master of the building (a message 0x17e6 "_NACHRICHTEN_HS_30" to the master,
   cm_SendMoveGoodsUnchecked) or, without a master, the bank (cm_SendMoveGoods), the ownership goes to the buyer
   (cm_SendOwnership) and for a home (type 2) with boss set the boss too (cm_SendBoss); the job's HE message sent
   with its end now + 1 second (cm_SendExSetHE; the original stamped the job and kept the slot in it), and the
   building's field 0x5a set (cm_SendSetField (id, 0x5a, 2, 0, 2)) */
void gm_SellBuilding(int id, int buyer, int price, HEEVENT *job, int boss) {
  AIBLD *bl;
  AICHAR *ch;
  const AIBLDPROTO *k;
  char buf[256];

  bl = gm_BuildQuery(1, 1, id);
  ch = gm_FindChar(buyer);
  k = &ai_BldProtos[bl->type];
  cm_BeginGroup("buy_building");
  if (bl->masterId != 0xffff) {
    txt_Format(buf, TXT_MN_GEBAEUDE_EVENT_VERKAUFT, bl, ch->id, price);
    /* the port's: a computer's purchase runs in the character pass's region on every machine (amr_b.c), where
       the news is a notice (seam A); a player's is his window's */
    if (ai_InShared())
      he_NoticeQuickjump(ai_Chars[bl->masterId].netId, -1, buf, 0, 0x5ff, bl->id, -1, 0, "_NACHRICHTEN_HS_30");
    else
      he_MessageBoxQuickjump(ai_Chars[bl->masterId].netId, -1, buf, 0, 0x5ff, bl->id, -1, 0, "_NACHRICHTEN_HS_30");
    cm_SendMoveGoodsUnchecked(ai_Chars[bl->masterId].netId, buyer, ai_TownSlot,
                              price);
    cm_SendOwnership(bl->id, ch->netId, ch->netId);
    if (boss != 0 && k->kind == 2)
      cm_SendBoss(ch->netId, bl->id);
  } else {
    cm_SendMoveGoods(-1, buyer, ai_TownSlot, price);
    cm_SendOwnership(bl->id, ch->netId, ch->netId);
    if (boss != 0 && k->kind == 2)
      cm_SendBoss(ch->netId, bl->id);
  }
  /* the port's: the end goes in the message only. The original stamped it into the buyer's copy of the offer and
     kept the slot there, so the buyer's minute step ran a round of the offer (he_RunBuildingSale: a draw of the
     simulation's generator) that the other machines did not, until the message reached them */
  if (job != 0) {
    HEEVENT ended = *job;

    ended.end = ai_Clock;
    gm_AddTime(&ended.end, 0, 0, 1);
    cm_SendExSetHE(-1, &ended);
  }
  cm_SendSetField(bl->id, AI_FIELD(AIBLD, marks), 2, 0, AIBLD_FL_FOR_SALE);
  cm_EndGroup("buy_building");
}
/* 0x5031b0, "gm_AllocRaum": creates the room object n of the building b with its sub-objects: the object list of the building kind (the words at +0x23, 0x40 of them) after n, up to the next room (goods kind 2 / 6) or the 0 end, the words with the top bit set; the room's first object 0x2a gets the count 2, the building as owner and the capacities +0x23d / +0x23e of the kind (at least 2; the kind's +0x23f alone when only it is set), its object 0x116 (kind 6) the same with the room as owner and at least 6; a market stall (0x92 .. 0x97, 0x2db) also makes its store room ob_LAGERFLAECHE_ALLGEMEIN (capacity 0xc, count 3) and an object 0xff holding up to 0x10 goods of the template gm_DefaultStock that the own player's stock records give to this stall kind. Returns the room, 0 without tables or room for 0x40 more objects */
AIOBJ *gm_AllocRaum(AIBLD *b, unsigned n) {
  AIOBJ *o, *g;
  AIOBJ *bi;
  const AIBLDPROTO *bp;
  const unsigned short *q;
  const AIOBJPROTO *k;
  unsigned short w;
  GMSTOCK *s, *t;
  int i, j, cnt;

  if (f3gm_ObjectCount + 0x40 >= 0x5008)
    return 0;
  o = gm_CreateObject(b->id, n, 1);
  bp = &ai_BldProtos[b->type];
  i = 0;
  for (q = bp->treeObjects; (*q & 0x7fff) != n; q++)
    i++;
  for (i++; i < 0x40; i++) {
    w = bp->treeObjects[i];
    if (w == 0)
      break;
    if (w != 0xffff) {
      k = &ai_ObjProtos[(w & 0x7fff)];
      if (k->type == 2 || k->type == 6)
        i = 0x40;
      else if (w & 0x8000)
        gm_CreateObject(o->objId, w & 0x7fff, 1);
    }
  }
  g = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_LAGERFLAECHE);
  if (g != 0) {
    g->heldBy = b->id;
    g->count = 2;
    if (bp->storeCap[0] == 0 && bp->storeCap[1] == 0 && bp->generalStoreCap != 0)
      g->capacity[0] = bp->generalStoreCap;
    else {
      g->capacity[0] = bp->storeCap[0] < 2 ? 2 : bp->storeCap[0];
      g->capacity[1] = bp->storeCap[1] < 2 ? 2 : bp->storeCap[1];
    }
  }
  g = gm_Query(AI_OBJ_LINKS(o)->list, 2, 0, ob_LAGERFLAECHE_ALLGEMEIN, 6);
  if (g != 0) {
    g->heldBy = o->objId;
    g->count = 2;
    if (bp->storeCap[0] == 0 && bp->storeCap[1] == 0 && bp->generalStoreCap != 0)
      g->capacity[0] = bp->generalStoreCap < 6 ? 6 : bp->generalStoreCap;
    else {
      g->capacity[0] = bp->storeCap[0] < 6 ? 6 : bp->storeCap[0];
      g->capacity[1] = bp->storeCap[1] < 6 ? 6 : bp->storeCap[1];
    }
  }
  if ((o->proto >= 0x92 && o->proto <= 0x97) || o->proto == ob_MARKTSTAND_OKKULT) {
    s = gm_Markets[ai_TownSlot].goods;
    g = gm_Query(AI_OBJ_LINKS(o)->list, 1, 0, ob_LAGERFLAECHE_ALLGEMEIN);
    if (g != 0) {
      g->capacity[0] = 0xc;
      g->capacity[1] = 0;
      g->count = 3;
    } else
      err_Message("gm_AllocRaum(): ob_LAGERFLAECHE_ALLGEMEIN is missing in "
                  "ob_MARKTSTAND!");
    bi = gm_CreateObject(o->objId, ob_POTENTIAL, 1);
    cnt = 0;
    t = gm_DefaultStock;
    for (j = 0; j < 0x55; j++) {
      if (s[j].marketKind == o->proto && s[j].traded != 0 && cnt < 0x10) {
        gm_CreateObject(bi->objId, t[j].item, 1);
        cnt++;
      }
    }
  }
  return o;
}
/* 0x503480, removes the object instance with the id from the list of the building b (0x4ffff0): 0 when it was there, -3 otherwise */

int gm_RemoveObjectFromBuilding(AIBLD *b, int id) {
  int r;

  r = gm_RemoveObject(&AI_BLD_OBJECTS(b), id);
  return (r != -2) ? 0 : -3;
}
/* 0x5034b0, frees the object o: its job is posted again and the new slot kept when the job's option 2 is set
   (0x4c4c60), its model character is deleted in its own scene (0x4028a0), and its record is removed from the
   list of the building that holds it (0x50a0f0 finds the building, 0x5000c0 frees the record by its objId) */

void gm_FreeObject(AIOBJ *obj) {
  HEEVENT *job;
  AIBLD *bld;

  job = he_EventOf(obj->cart.job);
  if (job != 0 && (job->opts & HE_OPT_POST) != 0)
    he_View(job)->exSlot = cm_SendExSetHE(-1, job);
  gm_DeleteCartBody(obj);
  bld = gm_ObjectBuilding(obj);
  if (bld != 0)
    gm_RemoveOwned(&AI_BLD_OBJECTS(bld), obj->objId);
}

/* 0x503530, the permission bits of the character p in the building b (or, without a building, for the object obj or the character c): what he may do there, by the class byte of the building's type record (a case per class: the master (+0x25) and the owner (+0x27) compared with p, the six job bytes at +0x223 of the type record searched for the job of p in the type (gm_TitleJob); class 0x1d is ai_PermissionBits1d). Bits seen: 0x1 enter, 0x800 led by p (c's building is owned by p), 0x4000 / 0x5000 / 0x2200 granted per object and job; GM_PERM_WORK lets p work the building (the port's sim follows that bit for the reserve of a store's goods: src/zig/sim/world.zig World.worksBuilding); the exact meaning of the other bits is open. With gm_AllowAll everything is allowed (-1, -2 for the classes 3 / 0x21); a building without owner (0xffff) allows nothing */
unsigned gm_PermissionBits(unsigned p, AIBLD *bld, AIOBJ *obj, const AICHAR *c) {
  const AIBLDPROTO *btype;
  int i;
  unsigned v;
  unsigned short ot;
  int job;
  unsigned char prof;
  AICHAR *ch;

  v = 0;
  btype = 0;
  if (bld != 0) {
    btype = &ai_BldProtos[bld->type];
    job = gm_TitleJob(p, gm_BuildingJob(btype->kind));
    if (btype->kind == 0x1d)
      return ai_PermissionBits1d(&ai_Chars[p], bld, obj);
    switch (btype->kind) {
    case 0x21:
      if (bld->masterId == p)
        v = 0x3c;
      if (bld->owner == p)
        v |= 0x620;
      break;
    case 2:
    case 0x1e:
      if (bld->masterId == p)
        v = 0x3c;
      if (bld->owner == p)
        v |= 0x5661;
      break;
    case 9:
      v = 1;
      if (bld->masterId == p)
        v = 0x403d;
      if (bld->owner == p) {
        v |= 0x54e1;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v |= 0x2200;
            break;
          }
        }
      }
      break;
    case 4:
      if (bld->masterId == p)
        v = 0x50bd;
      if (bld->owner == p) {
        v |= 0x44e1;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v |= 0x2200;
            break;
          }
        }
      }
      break;
    case 5:
    case 8:
    case 0xe:
    case 0x12:
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x20:
      v = 0x81;
      if (bld->masterId == p)
        v = 0x10bd;
      if (bld->owner == p) {
        v |= 0x460;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v |= 0x2200;
            break;
          }
        }
        v |= 0x4000;
      }
      break;
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1a:
      v = 0x5081;
      if ((btype->kind == 0x17 && ai_Chars[p].secondOffice == 0x1e) ||
          (btype->kind == 0x18 && ai_Chars[p].secondOffice == 0x1f) ||
          (btype->kind == 0x19 && ai_Chars[p].secondOffice == 0x20) ||
          (btype->kind == 0x1a && ai_Chars[p].secondOffice == 0x21))
        v = 0x52f1;
      goto out; /* @original: 0x17's, 1/3/f's ends jump to the label behind case 10 (see `out`) */
    case 0xb:
    case 0xc:
    case 0xd:
    case 0x11:
    case 0x1f:
      if (obj == 0 || bld->owner == p)
        v = 0x81;
      if (bld->masterId == p)
        v |= 0x403c;
      if (bld->owner == p)
        v |= 0x5670;
      if (obj != 0 && obj->proto == ob_AUSSEN_RAUM)
        v |= 0x4001;
      break;
    case 0x10:
      if (bld->owner == p) {
        v = 0x54e1;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v = 0x76e1;
            break;
          }
        }
      }
      if (bld->masterId == p)
        v |= 0x3c;
      break;
    case 1:
    case 3:
    case 0xf:
      ch = &ai_Chars[p];
      if (btype->kind != 3)
        v = 0x5081;
      prof = ch->officeKind;
      if (prof == 0xf || prof == 0xe || prof == 0xd)
        v |= 0x502;
      if (prof == 0xf || prof == 0xe || prof == 0xd)
        v |= 0x200;
      if (btype->kind == 3) {
        if (prof == 10)
          v |= 0x30;
      } else if (prof == 0xf)
        v |= 0x30;
      if (obj == 0) /* @original: the obj == 0 exit is a plain break, the rest goes to `out` */
        break;
      if (obj->proto == ob_RATHAUS_SITZUNGSSAAL && prof == 0)
        v &= 0xffffbffe;
      goto out;
    case 0x13:
      if (bld->masterId == p)
        v = 0x50bd;
      if (bld->owner == p) {
        v |= 0x44e1;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v |= 0x2200;
            break;
          }
        }
      }
      break;
    case 6:
      ch = &ai_Chars[p];
      v = 0x5001;
      if (bld->masterId == p)
        v = 0x503d;
      if (bld->owner == p)
        v |= 0x5660;
      if (ch->officeKind == AI_OFFICE_MAYOR)
        v |= 0x30;
      break;
    case 0x1c:
      ch = &ai_Chars[p];
      if (gm_TitleGroup(ch->professionTitle) != 8 &&
          gm_BuildQuery(2, 5, gt_LAGERHAUS, 4, ch->id) == 0)
        break;
    case 10:
      v = 1;
    out:
      break;
    case 0x1b:
    case 0x1d:
      break;
    case 7:
      v = 1;
      if (obj != 0 && (obj->proto == ob_KATHEDRALE_ARBEITSRAUM || obj->proto == ob_KIRCHE_ARBEITSRAUM))
        v = 0x1001;
      if (bld->masterId == p)
        v |= 0x103c;
      if (bld->owner == p) {
        v |= 0x4460;
        for (i = 0; i < 6; i++) {
          if (btype->jobs[i] == 0)
            break;
          if (job == btype->jobs[i]) {
            v |= 0x2200;
            break;
          }
        }
      } else if (obj != 0 && obj->proto != ob_KIRCHE_GLOCKENTURMRAUM)
        v |= 0x5000;
      break;
    }
  } else if (c != 0) {
    if (ai_BuildingOf(c->workplace) != 0 && ai_BuildingOf(c->workplace)->owner == p)
      v = 0x800;
  } else if (obj != 0) {
    ot = obj->proto;
    if (ai_ObjProtos[ot].type == 6) {
      if (ot >= 0x91 && ot <= 0x97)
        v = 1;
      else
        v = 0xffffffff;
      v |= 0x4000;
    } else if (ot >= 0x91 && ot <= 0x97)
      v = 1;
    else if (ot == ob_AUSSEN_RAUM)
      v = 0x4001;
    else
      v = 0xffffffff;
  }
  if (obj != 0) {
    ot = obj->proto;
    if (ot == ob_ZIRKUSZELT || ot == ob_KRYPTA || ot == ob_WAHRSAGERWAGEN || ot == ob_WIRTSHAUS_ARBEITSRAUM)
      v |= 0x5000;
    if (ot == ob_WIRTSHAUS_KELLER)
      v |= 0x4000;
  }
  if (gm_AllowAll != 0) {
    v = 0xffffffff;
    if (bld != 0 && (btype->kind == 3 || btype->kind == 0x21))
      v = 0xfffffffe;
  }
  if (bld != 0 && bld->owner == 0xffff)
    v = 0;
  return v;
}
/* 0x503c20, releases what hangs on the character c before it dies or its slot is freed (nothing for a free slot, id 0xffff): moves it out of its group (sv_MoveToGroup), ends the events it takes part in (he_EndPersonEvents, he_EndLoansWith), the empty callback 0x44ee40 and gives up its offices (amt_ClearOffices) */

void gm_ReleaseCharacter(AICHAR *c) {
  if (c != 0 && c->id != 0xffff) {
    sv_MoveToGroup(0, 0, c->id, 0);
    he_EndPersonEvents(c);
    he_EndLoansWith(c);
    d3io_NoopCallback(c);
    amt_ClearOffices(c);
  }
}
/* 0x503c60, "gm_KillSpieler": kills the character c. Unless it is dead already (kind 0xf): its health is cleared,
   the day stamped at +0x28, what hangs on it released (gm_ReleaseCharacter), its kind set to 0xf, and every crime
   record it is the culprit of is freed together with the evidence pairs of that crime (when the player's character
   held some, ai_ShowEvidenceVoidNews tells him; the port's: every machine runs it, and every human player who held
   some is told by he_Notice, ai_NoticeEvidenceVoid). Then always: its inventory is freed, its model deleted, a home of
   the class 1 loses an inhabitant, the two building links are cleared. mode 0 keeps the record ("holding data");
   otherwise the record is removed for good: the count of the living (ai_CharCount) drops, its netId is cleared in
   every relative list, the record zeroed and freed (id 0xffff, netId -1, no relatives); mode 1 logs "permanently" */
void gm_KillSpieler(int c, int mode) {
  char buf[0x200];
  AICHAR *ch;
  AICHAR *peer;
  int netId;
  int crime;
  unsigned char told[AI_MAX_CHARS];
  int i;
  int j;

  ch = &ai_Chars[c];
  netId = ch->netId;
  if (ch->kind != AICHAR_DEAD) {
    ch->lifeState = 0;
    ch->deathYear = (short)ai_Clock.year;
    gm_ReleaseCharacter(ch);
    ch->kind = AICHAR_DEAD;
    memset(told, 0, sizeof(told));
    /* a free record (netId -1) is no one's culprit: matching it to the free crime records (culprit -1) only cleared
       free evidence again, but gm_ResetCharacters does so for all 0x300 free records, and the lookup of each free
       pair's holder (gm_FindChar) made a load take minutes */
    for (i = 0; i < 0x200 && (int)ch->netId != -1; i++) {
      if (ai_Crimes[i].culprit == (int)ch->netId) {
        crime = ai_Crimes[i].id;
        for (j = 0; j < 0x800; j++) {
          if (ai_Evidence[j].crime == crime) {
            peer = gm_FindChar(ai_Evidence[j].holder);
            if (peer != 0)
              told[peer - ai_Chars] = 1;
            ai_Evidence[j].crime = -1;
            ai_Evidence[j].holder = -1;
          }
        }
        ai_Crimes[i].victim = -1;
        ai_Crimes[i].culprit = -1;
        ai_Crimes[i].id = -1;
      }
    }
    for (i = 0; i < AI_MAX_CHARS; i++)
      if (told[i] != 0 && ai_IsHuman(&ai_Chars[i]))
        ai_NoticeEvidenceVoid(&ai_Chars[i], ch);
  }
  gm_FreeList(&AI_CHAR_OBJECTS(ch));
  if (AI_SCENE(ch) != 0) {
    ch_Delete(AI_SCENE(ch));
    AI_SCENE(ch) = 0;
  }
  if (ai_BuildingOf(ch->residence) != 0) {
    if (ai_BldProtos[ai_BuildingOf(ch->residence)->type].kind == gt_PERSONALWOHNUNG &&
        ai_BuildingOf(ch->residence)->residents > 0)
      ai_BuildingOf(ch->residence)->residents--;
    ch->residence = WORLD_REF_NONE;
  }
  ch->workplace = WORLD_REF_NONE;
  if (mode != 0) {
    if (ch->id != 0xffff)
      ai_CharCount--;
    for (j = 0; j < 0x300; j++) {
      for (i = 0; i < 8; i++) {
        if (ai_Chars[j].relatives[i] == (int)ch->netId)
          ai_Chars[j].relatives[i] = -1;
      }
    }
    memset(ch, 0, sizeof(AICHAR));
    AI_SCENE(ch) = 0;
    AI_SELECTED(ch) = 0;
    ai_CharObjects[c] = 0;
    ai_Chars[c].id = 0xffff;
    ai_Chars[c].netId = -1;
    for (i = 0; i < 8; i++)
      ai_Chars[c].relatives[i] = -1;
    if (mode == 1)
      sprintf(buf, "gm_KillSpieler: Killing Player <id = %i> permanently",
              netId);
  } else {
    sprintf(buf, "gm_KillSpieler: Killing Player <id = %i>, holding data",
            netId);
  }
}
/* 0x503e80, resets the character state: kills every one of the 0x300 characters for good (gm_KillSpieler mode 2),
   clears the 16 player records gm_PlayerRecords (familyId 0xffff: free) and their views, and the three counters
   ai_CharCount / ai_Ids.nextFamilyId / ai_Ids.nextPlayerRecord */
void gm_ResetCharacters(void) {
  int i;
  AIPLAYERREC *rec;

  for (i = 0; i < 0x300; i++)
    gm_KillSpieler(i, 2);
  for (i = 0; i < 0x10; i++) {
    rec = &gm_PlayerRecords[i];
    memset(rec, 0, sizeof(AIPLAYERREC));
    rec->familyId = 0xffff;
    memset(&gm_PlayerViews[i], 0, sizeof(GMPLAYERVIEW));
  }
  ai_CharCount = 0;
  ai_Ids.nextFamilyId = 0;
  ai_Ids.nextPlayerRecord = 0;
}
extern JOBTALENTS gm_JobTalents[0x60]; /* 0x61a688 */

/* 0x503ee0, the talents record of the job, by value (the hidden result pointer; jobs 0x5f and above: the first record) */

JOBTALENTS gm_GetJobTalents(int job) {
  if (job >= 0x5f)
    return gm_JobTalents[0];
  return gm_JobTalents[job];
}
/* 0x503f30, the sex the job x needs: 0 when its group (gm_TitleGroup) is 10 .. 14, else 2 = either (reasoned
   guess: 0 men only; gm_FindApplicant compares it with the sex byte) */

int gm_SexForJob(int x) {
  int k;

  k = gm_TitleGroup(x);
  if (k >= 10 && k <= 14)
    return 0;
  return 2;
}
/* 0x503f50, the sex the title x needs: 0 for the titles 1 .. 4, 7 .. 0xc and 0xf .. 0x18, 2 = either for the
   titles 5, 6, 0xd, 0xe, 0x19, 0x1a (named in the switch: its table runs to 0x1a) and any other (reasoned guess:
   0 men only, as gm_SexForJob) */

int gm_SexForTitle(int x) {
  switch (x) {
  case 1:
  case 2:
  case 3:
  case 4:
  case 7:
  case 8:
  case 9:
  case 10:
  case 0xb:
  case 0xc:
  case 0xf:
  case 0x10:
  case 0x11:
  case 0x12:
  case 0x13:
  case 0x14:
  case 0x15:
  case 0x16:
  case 0x17:
  case 0x18:
    return 0;
  case 5:
  case 6:
  case 0xd:
  case 0xe:
  case 0x19:
  case 0x1a:
    return 2;
  }
  return 2;
}
/* 0x503fa0, the building type of the job of the title x (gm_TitleGroup maps x to its job group first): the same
   table as gm_JobBuildingType, written out here (1 -> 0x12, 2 -> 0x14, 3 -> 0x15, 4 -> 0x16, 5 -> 0xe, 6 -> 8,
   7 -> 7, 8 -> 9, 9 -> 5, 10 -> 0x13, 0xb -> 4, 0xc -> 0x10, 0xd -> 0x1d; the groups 0xe .. 0x10 and none: 0) */
int gm_BuildingTypeOfJob(int x) {
  int k;

  k = gm_TitleGroup(x);
  if (k != 0) {
    switch (k) {
    case 0xb:
      return 4;
    case 9:
      return 5;
    case 7:
      return 7;
    case 6:
      return 8;
    case 8:
      return 9;
    case 5:
      return 0xe;
    case 0xc:
      return 0x10;
    case 1:
      return 0x12;
    case 10:
      return 0x13;
    case 2:
      return 0x14;
    case 3:
      return 0x15;
    case 4:
      return 0x16;
    case 0xd:
      return 0x1d;
    case 0xe:
    case 0xf:
    case 0x10:
      return 0;
    }
  }
  return 0;
}
/* 0x504050, the building type of the job group x (1 -> 0x12, 2 -> 0x14, 3 -> 0x15, 4 -> 0x16, 5 -> 0xe, 6 -> 8,
   7 -> 7, 8 -> 9, 9 -> 5, 10 -> 0x13, 0xb -> 4, 0xc -> 0x10, 0xd -> 0x1d; the groups 0xe .. 0x10 and any other: 0);
   the cases are listed by building type */
int gm_JobBuildingType(int x) {
  switch (x) {
  case 0xb:
    return 4;
  case 9:
    return 5;
  case 7:
    return 7;
  case 6:
    return 8;
  case 8:
    return 9;
  case 5:
    return 0xe;
  case 0xc:
    return 0x10;
  case 1:
    return 0x12;
  case 10:
    return 0x13;
  case 2:
    return 0x14;
  case 3:
    return 0x15;
  case 4:
    return 0x16;
  case 0xd:
    return 0x1d;
  case 0xe:
  case 0xf:
  case 0x10:
    return 0;
  }
  return 0;
}

extern int ai_PermsDirty;

/* 0x504100, the two small numbers a / b of the job group job (the job tables of the characters; reasoned guess: two
   staff counts of its building, the cases are listed by the building type as in gm_JobBuildingType): 2 -> 1, 0;
   4 -> 1, 2; 5 -> 1, 0; 6 -> 0, 1; 7 -> 4, 1; 8 -> 0, 3; 9 -> 0, 4; 10 -> 3, 2; 11 -> 2, 3; 12 -> 3, 2; 13 -> 2, 0;
   1, 3, 0xe .. 0x10 and any other 1, 0. Returns 1. Every listed group has a case body of its own, in
   building-type order with 0xe .. 0x10 after 8; VC6 cross-jumps the equal 1, 0 bodies into the default */
int gm_JobSlots(int job, int *a, int *b) {
  switch (job) {
  case 0xb:
    *a = 2;
    *b = 3;
    break;
  case 9:
    *a = 0;
    *b = 4;
    break;
  case 7:
    *a = 4;
    *b = 1;
    break;
  case 6:
    *a = 0;
    *b = 1;
    break;
  case 8:
    *a = 0;
    *b = 3;
    break;
  case 0xe:
  case 0xf:
  case 0x10:
    *a = 1;
    *b = 0;
    break;
  case 5:
    *a = 1;
    *b = 0;
    break;
  case 0xc:
    *a = 3;
    *b = 2;
    break;
  case 1:
    *a = 1;
    *b = 0;
    break;
  case 0xa:
    *a = 3;
    *b = 2;
    break;
  case 2:
    *a = 1;
    *b = 0;
    break;
  case 3:
    *a = 1;
    *b = 0;
    break;
  case 4:
    *a = 1;
    *b = 2;
    break;
  case 0xd:
    *a = 2;
    *b = 0;
    break;
  default:
    *a = 1;
    *b = 0;
    break;
  }
  return 1;
}
/* 0x504290, the first title number of the job group that 0x504ad0 gives for x (1 -> 0x29, 2 -> 0x2f, 3 -> 0x32 .. 0xf -> 0x51), 0 for none */

int gm_FirstTitleNumber(int x) {
  int k;

  k = gm_TitleGroup(x);
  if (k != 0) {
    switch (k) {
    case 0xb:
      return 0xb;
    case 9:
      return 0xe;
    case 7:
      return 0x14;
    case 6:
      return 0x17;
    case 8:
      return 0x1a;
    case 5:
      return 0x21;
    case 0xc:
      return 0x27;
    case 1:
      return 0x29;
    case 0xa:
      return 0x2c;
    case 2:
      return 0x2f;
    case 3:
      return 0x32;
    case 4:
      return 0x35;
    case 0xd:
      return 0x48;
    case 0xf:
      return 0x51;
    case 0xe:
      return 0x4e;
    }
  }
  return 0;
}
/* 0x504350, the group of the title number n (1 .. 6 and 0x28 .. 0x2d: 7; 0x23 .. 0x27: 2; 0x2e .. 0x33: 3; 0x3a ..
   0x3f: 4; 0x40 .. 0x45: 5; 0xd .. 0x12: 6), 0 else */

int gm_TitleNumberGroup(int n) {
  if (n >= 1 && n <= 6)
    return 7;
  if (n >= 0x28 && n <= 0x2d)
    return 7;
  if (n >= 0x23 && n <= 0x27)
    return 2;
  if (n >= 0x2e && n <= 0x33)
    return 3;
  if (n >= 0x3a && n <= 0x3f)
    return 4;
  if (n >= 0x40 && n <= 0x45)
    return 5;
  /* the port's: the original tests n >= 0xd && n <= 6, an empty range. The other ranges are whole job groups'
     titles (gm_TitleNumber), and 0xd is the first title of the group 7 (0xd .. 0x12, gm_TitleGroups); the 6
     repeats the first range's end */
  if (n >= 0xd && n <= 0x12)
    return 6;
  return 0;
}
/* 0x5043d0, the title number of the rank r in the job group a: the last title number of the group (1 -> 0x33, 2 -> 0x3f, 3 -> 0x45 .. 0xf -> 0x5e) minus (r - 1); 0 for group 0 or an unknown one */

int gm_TitleNumber(int a, int r) {
  /* the cases are in the order of their title numbers (the original's case bodies lie so) */
  if (a != 0) {
    r = r - 1;
    switch (a) {
    case 0xb:
      return 6 - r;
    case 9:
      return 0xc - r;
    case 7:
      return 0x12 - r;
    case 6:
      return 0x18 - r;
    case 8:
      return 0x1e - r;
    case 5:
      return 0x27 - r;
    case 0xc:
      return 0x2d - r;
    case 1:
      return 0x33 - r;
    case 0xa:
      return 0x39 - r;
    case 2:
      return 0x3f - r;
    case 3:
      return 0x45 - r;
    case 4:
      return 0x4b - r;
    case 0xd:
      return 0x51 - r;
    case 0xf:
      return 0x5e - r;
    case 0xe:
      return 0x58 - r;
    case 0x10:
      return 0;
    }
  }
  return 0;
}
/* 0x5044b0, the job byte (+0x164) of the character i when its group (0x504ad0) is p, else the byte of the job record of the character (0x506430, +0x74 + p) or 0 */

int gm_TitleJob(int i, int p) {
  AIPLAYERREC *rec; /* the job record: a job byte per group (jobByGroup) */

  if (gm_TitleGroup((unsigned char)ai_Chars[i].professionTitle) == p)
    return (unsigned char)ai_Chars[i].professionTitle;
  rec = gm_PlayerRecord(&ai_Chars[i]);
  if (rec == 0)
    return 0;
  return rec->jobByGroup[p];
}
/* 0x504510, the share of its title period the character n has served in its job: the period is (16 * the rank
   (gm_TitleRank, 1 .. 5) + 72) hours over (1 + the skill of its job group, at least 0.25: group 11 -> skill 2,
   12 / 10 -> 3, 8 -> 0, 9 -> 4, else 1), its hour of day moved into 7 .. 21; the time served is the job's days
   (+0x174, cleared by a job change) at the clock's hour. Served less than the period: returns served / period in
   minutes and writes to *out the date the period completes (now + period -
   served); else returns 1.0; 0.0 when the character's rank is not in 1 .. 5 */

float gm_TitlePeriodServed(int n, AITIME *out) {
  AITIME period, served, zero;
  int rank, group, hours, days;
  unsigned short hour;
  float f, share;

  rank = gm_TitleRank(ai_Chars[n].professionTitle);
  if (rank == 0 || rank >= 6)
    return 0.0f;
  group = gm_TitleGroup(ai_Chars[n].professionTitle);
  if (group == 0xb)
    f = gm_GetSkill(&ai_Chars[n], 2);
  else if (group == 0xc)
    f = gm_GetSkill(&ai_Chars[n], 3);
  else if (group == 0xa)
    f = gm_GetSkill(&ai_Chars[n], 3);
  else if (group == 8)
    f = gm_GetSkill(&ai_Chars[n], 0);
  else if (group == 9)
    f = gm_GetSkill(&ai_Chars[n], 4);
  else
    f = gm_GetSkill(&ai_Chars[n], 1);
  f = f > 0.25f ? f : 0.25f;
  hours = (int)((rank * 16.0f + 72.0f) / (f + 1.0f));
  memset(&period, 0, sizeof(period));
  memset(&served, 0, sizeof(served));
  memset(&zero, 0, sizeof(zero));
  period.year = (int)(hours / 24.0);
  period.hour = (unsigned short)(int)fmod(hours, 24.0);
  if (period.hour > 21.0f) {
    period.year++;
    period.hour = (unsigned short)(int)(period.hour - 21.0f + 7.0f);
  } else if (period.hour < 7.0f)
    period.hour += 6;
  days = ai_Chars[n].jobDays;
  hour = ai_Clock.hour;
  served.year = days;
  served.hour = hour;
  if (gm_CompareTime(&served, &period) < 0) {
    share = (double)gm_MinutesBetween(&zero, &served) /
            (double)gm_MinutesBetween(&zero, &period);
    gm_AddTime(&period, hour + ai_Clock.year * 24, 0, 0);
    gm_AddTime(&period, -hour - days * 24, 0, 0);
    *out = period;
    return share;
  }
  return 1.0f;
}
/* 0x504790, sets the job byte (+0x164) of the character i to n: a changed job clears the int +0x174; for a player or priest (kinds 5 / 6 / 7) the old job is stored in the job record (0x506430, +0x74 + the group of the old job) and the new one when it is lower or the slot empty (flag 0x6f2318) */

void gm_SetJob(int i, unsigned n) {
  AIPLAYERREC *rec; /* the job record: a job byte per group (jobByGroup) */
  int k;

  if (n != ai_Chars[i].professionTitle)
    ai_Chars[i].jobDays = 0;
  rec = gm_PlayerRecord(&ai_Chars[i]);
  if (rec != 0 && (ai_IsHuman(&ai_Chars[i]) ||
                   ai_Chars[i].kind == AICHAR_COMPUTER)) {
    rec->jobByGroup[gm_TitleGroup(ai_Chars[i].professionTitle)] = ai_Chars[i].professionTitle;
    k = gm_TitleGroup(n);
    if ((int)n < rec->jobByGroup[k] || rec->jobByGroup[k] == 0)
      rec->jobByGroup[k] = (unsigned char)n;
    ai_PermsDirty = 1;
  }
  ai_Chars[i].professionTitle = (unsigned char)n;
}
/* 0x504840, drops the character c one title rank (title - 1; 0xc when its building is of type 0x20, 0xb for type 0x1f) and clears its jobDays, both sent as field values (cm_AddFieldValue). Returns -1 */

int gm_DropRank(AICHAR *c) {
  int v;

  v = 0;
  if (ai_BuildingOf(c->workplace) != 0 && ai_BuildingOf(c->workplace)->type == gb_MINE)
    v = 0xc;
  else if (ai_BuildingOf(c->workplace) != 0 && ai_BuildingOf(c->workplace)->type == gb_STEINBRUCH)
    v = 0xb;
  else
    v = (unsigned char)c->staffKind - 1;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldValue(1, 1, AI_FIELD(AICHAR, staffKind), &v);
  cm_SendFieldValues();
  v = 0;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldValue(4, 1, AI_FIELD(AICHAR, jobDays), &v);
  cm_SendFieldValues();
  return -1;
}
/* 0x5048e0, the job group of a building class t (AIBLDPROTO.kind; the inverse of 0x504050), 0 for the classes without
   one. The port's: the original's switch as the table gm_BuildingJobs (gm_jobs.c) */

int gm_BuildingJob(int t) { return t >= 0 && t < GM_BUILDING_CLASSES ? gm_BuildingJobs[t] : 0; }
/* 0x5049c0, 1 when the player p has a building (0x50b010 (p) is not 0) */

int gm_HasBuilding(int p) { return gm_FirstBuilding(p) != 0; }
/* 0x5049e0, the treasury object of the building b's class: class 5 the object 0x142 (the treasury) of the building 2 .. 5 chosen by the player's job2 (0x1e .. 0x21), class 3 the object 0x115 of the building 1; 0 else */

AIOBJ *gm_ClassTreasury(AIBLD *b) {
  int cls;
  AIOBJ *r;
  AIBLD *h;

  r = 0;
  cls = gm_BuildingClass(b->type);
  if (cls == 5) {
    if (ai_Chars[ai_PlayerId].secondOffice == 0x1e)
      h = gm_FirstBuilding(2);
    else if (ai_Chars[ai_PlayerId].secondOffice == 0x1f)
      h = gm_FirstBuilding(3);
    else if (ai_Chars[ai_PlayerId].secondOffice == 0x20)
      h = gm_FirstBuilding(4);
    else if (ai_Chars[ai_PlayerId].secondOffice == 0x21)
      h = gm_FirstBuilding(5);
    else
      h = 0;
    if (h != 0)
      r = gm_Query(AI_BLD_OBJECTS(h), 2, 6, 0, ob_ZUNFTKASSE);
  } else if (cls == 3) {
    h = gm_FirstBuilding(1);
    r = gm_Query(AI_BLD_OBJECTS(h), 2, 6, 0, ob_STADTKASSE);
  }
  return r;
}
/* 0x504a80, the object 0x115 (player 1) or 0x142 (the others) of the building of the player p */

struct AIOBJ *gm_PlayerSeat(int p) {
  AIBLD *b = gm_FirstBuilding(p);

  if (p == 1)
    return gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STADTKASSE);
  return gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_ZUNFTKASSE);
}
/* 0x504ad0, the job group (0 .. GM_TITLE_GROUPS - 1) of a title number n, 0 for others. The port's: the original's
   switch as the table gm_TitleGroups (gm_jobs.c) */

int gm_TitleGroup(int n) { return n >= 0 && n < GM_TITLES ? gm_TitleGroups[n] : 0; }
/* 0x504c00, the job group of a job-pair number n (two numbers per group: 1 .. 2 -> 0xb, 3 .. 4 -> 7, ..) */

int gm_TitleJobGroup(int n) {
  switch (n) {
  case 0:
    return 0;
  case 1:
  case 2:
    return 0xb;
  case 3:
  case 4:
    return 7;
  case 5:
  case 6:
    return 6;
  case 7:
  case 8:
    return 8;
  case 0xd:
  case 0xe:
    return 5;
  case 0xf:
  case 0x10:
    return 0xc;
  case 0x11:
  case 0x12:
    return 1;
  case 0x13:
  case 0x14:
    return 10;
  case 0x15:
  case 0x16:
    return 2;
  case 0x17:
  case 0x18:
    return 3;
  case 0x19:
  case 0x1a:
    return 4;
  case 0x1b:
  case 0x1c:
    return 0xd;
  case 0x1f:
  case 0x20:
    return 0xe;
  case 0x21:
  case 0x22:
    return 0xf;
  }
  return 0;
}
/* 0x504ce0, the rank of the title number n in its group of six, gm_TitleNumber's inverse: 1 for the group's last
   number .. 6 for its first (n in 1 .. 6: 7 - n, 7 .. 12: 13 - n, ..), 0 for others. 6 is the top title: no master
   exam leads further */

int gm_TitleRank(int n) {
  int r;

  r = 0;
  if (n >= 1 && n <= 6)
    return 7 - n;
  if (n >= 7 && n <= 0xc)
    return 0xd - n;
  if (n >= 0x22 && n <= 0x27)
    return 0x28 - n;
  if (n >= 0x28 && n <= 0x2d)
    return 0x2e - n;
  if (n >= 0x2e && n <= 0x33)
    return 0x34 - n;
  if (n >= 0x3a && n <= 0x3f)
    return 0x40 - n;
  if (n >= 0x40 && n <= 0x45)
    return 0x46 - n;
  if (n >= 0x46 && n <= 0x4b)
    return 0x4c - n;
  if (n >= 0xd && n <= 0x12)
    return 0x13 - n;
  if (n >= 0x34 && n <= 0x39)
    return 0x3a - n;
  if (n >= 0x19 && n <= 0x1e)
    return 0x1f - n;
  if (n >= 0x13 && n <= 0x18)
    return 0x19 - n;
  if (n >= 0x4c && n <= 0x51)
    return 0x52 - n;
  if (n >= 0x59 && n <= 0x5e)
    return 0x5f - n;
  if (n >= 0x53 && n <= 0x58)
    r = 0x59 - n;
  return r;
}
/* 0x504e00, the 0x504ec0 value of (a, b) times 252, truncated (a tail through __ftol) */

int gm_SkillPoints(const AICHAR *c, int skill) {
  return (int)(gm_GetSkill(c, skill) * 252.0f);
}
/* 0x504e20, mixes the two 0x504ec0 values u = f (a, c) and v = f (b, c): ((u * u - v) * 0.4 + 0.6 + (u - v * v) * 0.6 + 0.4) * 0.5 */

float gm_Mix(const AICHAR *a, const AICHAR *b, int c) {
  float u, v, x, y;

  u = gm_GetSkill(a, c);
  v = gm_GetSkill(b, c);
  x = (u * u - v) * 0.4f + 0.6f;
  y = (u - v * v) * 0.6f + 0.4f;
  return (x + y) * 0.5f;
}
/* 0x504e80, the same mix for two floats */

float gm_Mix2(float u, float v) {
  float a, b;

  a = (u * u - v) * 0.4f + 0.6f;
  b = (u - v * v) * 0.6f + 0.4f;
  return (a + b) * 0.5f;
}

/* 0x504ec0, the skill value (0 .. 1) of the character c for the skill number 0 .. 4 (-1 when there is none): the
   base skill byte (+0x80 + skill) / 252, plus the bonuses of the character's skill events ((2, 2, id, 0, 0x82):
   float +0xb0 when the byte +0xac is the skill, +0xb4 for the second byte +0xad; halved when 0x5ba6b0 (c, 0x2c4)
   is 1), plus 0x5ba6b0 (c, 0x15a) / 6 for the skill 3, minus a penalty from the six counters of the word +0x2c
   (a jump table over the skills: fields at bits 4 / 8 / 12 / 17 / 20 / 25 times 0.0333 / 0.0555 / 0.1667), plus
   0.5 when the skill's side office (AI_ELECT_OFFICE25 / 23 / 24 for the skills 2 / 3 / 4) is set;
   clamped to 0 .. 1 and scaled by 0.5 (0.75) when 0x56f3b0 (c) is 0 and 0x5ba6b0 (c, 0x2c4) is 0 (else).
   The port's: the bonuses are added by the records' ids, which every machine shares, where the original's order of
   their slots, outside a shared region each machine's own, could round a sum of three or more otherwise */
float gm_GetSkill(const AICHAR *c, int skill) {
  const AICHAR *ch;
  HEEVENT *it;
  float s, acc, r;
  int v;

  r = 0.0f;
  if (c == 0 || skill >= 5)
    return -1.0f;
  ch = c;
  s = ch->skills[skill] * 0.003968254f;
  if (skill != 1) {
    acc = 0.0f;
    it = he_FindCharKindById(ch->id, HE_TALENT_BONUS);
    while (it != 0) {
      if (it->skillBonus.skill1 == skill)
        acc = acc + it->skillBonus.add1;
      else if (it->skillBonus.skill2 == skill)
        acc = acc + it->skillBonus.add2;
      it = he_NextEvent();
    }
    v = ai_InventoryHas(c, ob_ANTIDOT);
    if (v == 1)
      acc = acc * 0.5f;
    s = acc + s;
  }
  if (skill == 3) {
    v = ai_InventoryHas(c, ob_GUERTEL_DER_METAPHYSIK);
    s = v * 0.16666667f + s;
  }
  switch (skill) {
  case 0:
    r = ((ch->ailments >> 20) & 7) * 0.0555f +
        ((ch->ailments >> 4) & 0xf) * 0.03333333432674408;
    break;
  case 1:
    r = ((ch->ailments >> 8) & 0xf) * 0.03333333432674408;
    r = r + ((ch->ailments >> 20) & 7) * 0.0555f;
    break;
  case 2:
    r = ((ch->ailments >> 17) & 7) * 0.055500001654028894;
    r = r + ((ch->ailments >> 25) & 0xf) * 0.03333333432674408;
    break;
  case 3:
    r = ((ch->ailments >> 8) & 0xf) * 0.03333333432674408;
    r = r + ((ch->ailments >> 25) & 0xf) * 0.03333333432674408;
    break;
  case 4:
    r = ((ch->ailments >> 12) & 3) * 0.16666667f +
        ((ch->ailments >> 4) & 0xf) * 0.03333333432674408;
    break;
  }
  s = s - r;
  if (skill == 4) {
    if (ch->elections & AI_ELECT_OFFICE24)
      s = s + 0.5f;
  } else if (skill == 3) {
    if (ch->elections & AI_ELECT_OFFICE23)
      s = s + 0.5f;
  } else if (skill == 2) {
    if (ch->elections & AI_ELECT_OFFICE25)
      s = s + 0.5f;
  }
  s = (1.0f < s ? 1.0f : s) > 0.0f ? (1.0f < s ? 1.0f : s)
                                   : 0.0f; /* max(min(s, 1), 0), written out */
  if (he_NoEvent9bFor(c) == 0) {
    v = ai_InventoryHas(c, ob_ANTIDOT);
    if (v == 0)
      return s * 0.5f;
    return s * 0.75f;
  }
  return s;
}
/* 0x5051d0, the record n (3 ints; kinds above 9: the first one) of the table 0x617850 into out; 1 for n <= 9, else 0 */

int gm_GetDisease(int n, GMDISEASE *out) {
  if (n >= 10) {
    *out = gm_Diseases[0];
    return 0;
  }
  *out = gm_Diseases[n];
  return 1;
}
/* 0x505230, the character c catches a disease: its word +0x2c holds the diseases 2 .. 9 as bit fields (4 / 4 / 2 / 3 /
   3 / 3 / 2 / 4 bits at 4, 8, 12, 14, 17, 20, 23, 25); from a random start the first free one is taken, its severity
   is util_Random(the record's range) of gm_GetDisease, written into the field and sent, and the health drops by
   severity * the record's cost (gm_AddHealth). *kind = the disease kind (0 for severity 0), *health = the new
   health; 1 when the character caught one, else 0 */

int gm_CatchDisease(AICHAR *c, int *kind, float *health) {
  int empty[8];
  unsigned w, old, sent;
  int f, found, n, v, disease, cost;
  GMDISEASE rec;
  float h;

  w = c->ailments;
  empty[0] = 0;
  empty[1] = 0;
  empty[2] = 0;
  empty[3] = 0;
  empty[4] = 0;
  empty[5] = 0;
  empty[6] = 0;
  empty[7] = 0;
  if ((w & (0xf << 4)) == 0)
    empty[0] = 1;
  if ((w & (0xf << 8)) == 0)
    empty[1] = 1;
  if ((w & (3 << 12)) == 0)
    empty[2] = 1;
  if ((w & (7 << 14)) == 0)
    empty[3] = 1;
  if ((w & (7 << 17)) == 0)
    empty[4] = 1;
  if ((w & (7 << 20)) == 0)
    empty[5] = 1;
  if ((w & (3 << 23)) == 0)
    empty[6] = 1;
  if ((w & (0xf << 25)) == 0)
    empty[7] = 1;
  found = -1;
  f = util_Random(8);
  n = 8;
  do {
    if (empty[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 8;
  } while (n != 0);
  if (found == -1 || found >= 8)
    return 0;
  old = c->ailments;
  disease = found + 2;
  if (gm_GetDisease(disease, &rec) == 0)
    return 0;
  v = util_Random(rec.range);
  cost = (int)(v * rec.cost);
  if (kind != 0)
    *kind = v != 0 ? disease : 0;
  if (v == 0)
    return 0;
  if (disease == 2)
    old ^= ((v << 4) ^ old) & (0xf << 4);
  else if (disease == 3)
    old ^= ((v << 8) ^ old) & (0xf << 8);
  else if (disease == 4)
    old ^= ((v << 12) ^ old) & (3 << 12);
  else if (disease == 5)
    old ^= ((v << 14) ^ old) & (7 << 14);
  else if (disease == 6)
    old ^= ((v << 17) ^ old) & (7 << 17);
  else if (disease == 7)
    old ^= ((v << 20) ^ old) & (7 << 20);
  else if (disease == 8)
    old ^= ((v << 23) ^ old) & (3 << 23);
  else if (disease == 9)
    old ^= ((v << 25) ^ old) & (0xf << 25);
  sent = old;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  h = gm_AddHealth(c->id, -cost);
  if (health != 0)
    *health = h;
  return 1;
}
/* 0x505440, the character c catches the disease 1 (the low 4 bits of its word +0x2c; he.c's plague event ("Pest", 0x54a020)
   calls it for the figures of the struck building: the plague) unless it has it already: the
   severity is util_Random(the record's range) of gm_GetDisease (1), written into the field and sent, and the health
   drops by severity * the record's cost (gm_AddHealth). Returns the new health, 0 when nothing was caught */

float gm_CatchPlague(AICHAR *c) {
  unsigned w, nw;
  int v;
  GMDISEASE rec;

  w = c->ailments;
  if ((w & 0xf) != 0)
    return 0.0f;
  if (gm_GetDisease(1, &rec) == 0)
    return 0.0f;
  v = util_Random(rec.range);
  if (v == 0)
    return 0.0f;
  nw = ((v ^ w) & 0xf) ^ w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &nw); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  return gm_AddHealth(c->id, -(int)(v * rec.cost));
}
/* 0x5054f0, the character c catches one of the minor diseases 2 .. 5 (the fields of its word +0x2c at bits 4, 8, 12
   and 14) it does not have yet, from a random start: the severity is util_Random(half the record's range) of
   gm_GetDisease, written into the field and sent, and the health drops by severity * the record's cost
   (gm_AddHealth). Returns the disease kind, 0 when nothing was caught (all four held, severity 0) */

int gm_CatchMinorDisease(AICHAR *c) {
  int kinds[4];
  int empty[4];
  GMDISEASE rec;
  unsigned w, sent;
  int f, found, n, v, disease, cost;

  w = c->ailments;
  empty[0] = 0;
  empty[1] = 0;
  empty[2] = 0;
  empty[3] = 0;
  kinds[0] = 2;
  kinds[1] = 3;
  kinds[2] = 4;
  kinds[3] = 5;
  if ((w & (0xf << 4)) == 0)
    empty[0] = 1;
  if ((w & (0xf << 8)) == 0)
    empty[1] = 1;
  if ((w & (3 << 12)) == 0)
    empty[2] = 1;
  if ((w & (7 << 14)) == 0)
    empty[3] = 1;
  found = -1;
  f = util_Random(4);
  n = 4;
  do {
    if (empty[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 4;
  } while (n != 0);
  if (found == -1)
    return 0;
  disease = kinds[found];
  if (gm_GetDisease(disease, &rec) == 0)
    return 0;
  v = util_Random((int)((unsigned)rec.range * 0.5));
  if (v == 0)
    return 0;
  cost = (int)(v * rec.cost);
  w = c->ailments;
  if (disease == 2)
    w ^= ((v << 4) ^ w) & (0xf << 4);
  else if (disease == 3)
    w ^= ((v << 8) ^ w) & (0xf << 8);
  else if (disease == 4)
    w ^= ((v << 12) ^ w) & (3 << 12);
  else if (disease == 5)
    w ^= ((v << 14) ^ w) & (7 << 14);
  sent = w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  gm_AddHealth(c->id, -cost);
  return disease;
}
/* 0x5056a0, gm_CatchMinorDisease for the upper four diseases 5 .. 8 (the fields of the word +0x2c at bits 14, 17, 20
   and 23): the character c catches one it does not have yet, from a random start, at util_Random(half the record's
   range) of gm_GetDisease, and pays severity * the record's cost (gm_AddHealth). The disease 5 is written into the
   field of 8 (the original's code: its branch shares the 8's shift and mask). Returns the disease kind or 0 */

int gm_CatchUpperDisease(AICHAR *c) {
  int kinds[4];
  int empty[4];
  GMDISEASE rec;
  unsigned w, sent;
  int f, found, n, v, disease, cost;

  w = c->ailments;
  empty[0] = 0;
  empty[1] = 0;
  empty[2] = 0;
  empty[3] = 0;
  kinds[0] = 5;
  kinds[1] = 6;
  kinds[2] = 7;
  kinds[3] = 8;
  if ((w & (7 << 14)) == 0)
    empty[0] = 1;
  if ((w & (7 << 17)) == 0)
    empty[1] = 1;
  if ((w & (7 << 20)) == 0)
    empty[2] = 1;
  if ((w & (3 << 23)) == 0)
    empty[3] = 1;
  found = -1;
  f = util_Random(4);
  n = 4;
  do {
    if (empty[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 4;
  } while (n != 0);
  if (found == -1)
    return 0;
  disease = kinds[found];
  if (gm_GetDisease(disease, &rec) == 0)
    return 0;
  v = util_Random((int)((unsigned)rec.range * 0.5));
  if (v == 0)
    return 0;
  cost = (int)(v * rec.cost);
  w = c->ailments;
  if (disease == 5)
    w ^= ((v << 23) ^ w) & (3 << 23);
  else if (disease == 6)
    w ^= ((v << 17) ^ w) & (7 << 17);
  else if (disease == 7)
    w ^= ((v << 20) ^ w) & (7 << 20);
  else if (disease == 8)
    w ^= ((v << 23) ^ w) & (3 << 23);
  sent = w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  gm_AddHealth(c->id, -cost);
  return disease;
}
/* 0x505840, cures one disease of the character c: from a random start the first of the eight disease fields 2 .. 9 of
   its word +0x2c that is set is cleared and the word sent. Returns the disease kind, 0 when it had none */

int gm_CureDisease(const AICHAR *c) {
  int held[8];
  unsigned w, sent;
  int f, found, n, disease;

  disease = 0;
  w = c->ailments;
  held[0] = 0;
  held[1] = 0;
  held[2] = 0;
  held[3] = 0;
  held[4] = 0;
  held[5] = 0;
  held[6] = 0;
  held[7] = 0;
  if ((w & (0xf << 4)) > 0)
    held[0] = 1;
  if ((w & (0xf << 8)) > 0)
    held[1] = 1;
  if ((w & (3 << 12)) > 0)
    held[2] = 1;
  if ((w & (7 << 14)) > 0)
    held[3] = 1;
  if ((w & (7 << 17)) > 0)
    held[4] = 1;
  if ((w & (7 << 20)) > 0)
    held[5] = 1;
  if ((w & (3 << 23)) > 0)
    held[6] = 1;
  if ((w & (0xf << 25)) > 0)
    held[7] = 1;
  found = -1;
  f = util_Random(8);
  n = 8;
  do {
    if (held[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 8;
  } while (n != 0);
  if (found == -1)
    return 0;
  w = c->ailments;
  if (found == 0) {
    w &= ~(0xf << 4);
    disease = 2;
  } else if (found == 1) {
    w &= ~(0xf << 8);
    disease = 3;
  } else if (found == 2) {
    w &= ~(3 << 12);
    disease = 4;
  } else if (found == 3) {
    w &= ~(7 << 14);
    disease = 5;
  } else if (found == 4) {
    w &= ~(7 << 17);
    disease = 6;
  } else if (found == 5) {
    w &= ~(7 << 20);
    disease = 7;
  } else if (found == 6) {
    w &= ~(3 << 23);
    disease = 8;
  } else if (found == 7) {
    w &= ~(0xf << 25);
    disease = 9;
  }
  sent = w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  return disease;
}
/* 0x5059d0, gm_CureDisease for the minor diseases 2 .. 5 (gm_CatchMinorDisease's fields): from a random start the
   first one the character c has is cleared and the word +0x2c sent. Returns the disease kind, 0 when it had none */

int gm_CureMinorDisease(AICHAR *c) {
  int held[4];
  unsigned w, sent;
  int f, found, n, disease;

  disease = 0;
  w = c->ailments;
  held[0] = 0;
  held[1] = 0;
  held[2] = 0;
  held[3] = 0;
  if ((w & (0xf << 4)) > 0)
    held[0] = 1;
  if ((w & (0xf << 8)) > 0)
    held[1] = 1;
  if ((w & (3 << 12)) > 0)
    held[2] = 1;
  if ((w & (7 << 14)) > 0)
    held[3] = 1;
  found = -1;
  f = util_Random(4);
  n = 4;
  do {
    if (held[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 4;
  } while (n != 0);
  if (found == -1)
    return 0;
  w = c->ailments;
  if (found == 0) {
    w &= ~(0xf << 4);
    disease = 2;
  } else if (found == 1) {
    w &= ~(0xf << 8);
    disease = 3;
  } else if (found == 2) {
    w &= ~(3 << 12);
    disease = 4;
  } else if (found == 3) {
    w &= ~(7 << 14);
    disease = 5;
  }
  sent = w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  return disease;
}
/* 0x505ad0, gm_CureDisease for the diseases 6, 7, 8 and 3 (the fields of the word +0x2c at bits 17, 20, 23 and 8):
   from a random start the first one the character c has is cleared and the word sent. Returns the disease kind, 0
   when it had none */

int gm_CureUpperDisease(AICHAR *c) {
  int held[4];
  unsigned w, sent;
  int f, found, n, disease;

  disease = 0;
  w = c->ailments;
  held[0] = 0;
  held[1] = 0;
  held[2] = 0;
  held[3] = 0;
  if ((w & (7 << 17)) > 0)
    held[0] = 1;
  if ((w & (7 << 20)) > 0)
    held[1] = 1;
  if ((w & (3 << 23)) > 0)
    held[2] = 1;
  if ((w & (0xf << 8)) > 0)
    held[3] = 1;
  found = -1;
  f = util_Random(4);
  n = 4;
  do {
    if (held[f] == 1) {
      found = f;
      break;
    }
    n--;
    f = (f + 1) % 4;
  } while (n != 0);
  if (found == -1)
    return 0;
  w = c->ailments;
  if (found == 0) {
    w &= ~(7 << 17);
    disease = 6;
  } else if (found == 1) {
    w &= ~(7 << 20);
    disease = 7;
  } else if (found == 2) {
    w &= ~(3 << 23);
    disease = 8;
  } else if (found == 3) {
    w &= ~(0xf << 8);
    disease = 3;
  }
  sent = w;
  cm_BeginFieldBlock(c, c->netId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AICHAR, ailments), &sent); /* 0x2c: v02c */
  cm_SendFieldDeltas();
  return disease;
}
/* 0x505be0, fills the bytes out[0 .. n-1] with 0 .. n-1 and shuffles them (as 0x505ca0 for bytes) */

void gm_ShuffledBytes(unsigned char n, unsigned char *out) {
  unsigned char i, swaps, cnt, a, b, t;
  int m;

  for (i = 0; i < n; i++)
    out[i] = i;
  if (n >= 2) {
    if ((n & 0xfc) > 4)
      m = n >> 2;
    else
      m = 1;
    swaps = 0;
    cnt = (n >> 1) + m;
    while (swaps < cnt) {
      a = (unsigned char)util_Random(n);
      b = (unsigned char)util_Random(n);
      if (a != b) {
        t = out[a];
        out[a] = out[b];
        swaps++;
        out[b] = t;
      }
    }
  }
}
/* 0x505ca0, fills out[0 .. n-1] with 0 .. n-1 and shuffles it with (n / 2 + max (1, n / 4)) random swaps of different places (n > 1) */

void gm_Shuffled(unsigned char n, int *out) {
  int i, cnt, swaps;
  int a, b;
  int t;

  for (i = 0; i < n; i++)
    out[i] = i;
  if (n >= 2) {
    cnt = n / 2 + (n / 4 > 1 ? n / 4 : 1);
    for (swaps = 0; swaps < cnt;) {
      a = util_Random(n);
      b = util_Random(n);
      if (a != b) {
        t = out[a];
        out[a] = out[b];
        out[b] = t;
        swaps++;
      }
    }
  }
}
/* 0x505d30, shuffles the n ints at out in place (n / 2 + max (1, n / 4) swaps of different places) */

void gm_Shuffle(unsigned n, int *out) {
  unsigned m, a, b;
  int cnt, swaps, t;

  if (n >= 2) {
    m = n >> 2;
    if (m <= 1)
      m = 1;
    swaps = 0;
    cnt = (n >> 1) + m;
    if (0 < cnt) {
      do {
        a = util_Random(n);
        b = util_Random(n);
        if (a != b) {
          t = out[a];
          out[a] = out[b];
          out[b] = t;
          swaps++;
        }
      } while (swaps < cnt);
    }
  }
}
/* 0x505da0, a random age for the value n: for 0 a value of 0x15 .. 0x3e, below 42 n + (0 .. 5), else n + (0 .. 10) */

char gm_RandomAge(unsigned char n) {
  char r;
  /* @original: the float compare reads the parameter's slot (mov eax,[n]; and eax,0xff)
     while n itself is held as a byte in bl; read through a pointer it does the same.
     Plain forms tried (all compile to mov eax,ebx): K&R `unsigned char n;` / `char n;`,
     an int parameter, a float local, `n >= 42.0f`, a byte copy of n in a local
     (copy-propagated), if/else and a lim local (worse) */
  unsigned char *p = &n;

  if (n == 0) {
    r = (char)util_Random(0x2a);
    r += 0x15;
    return r;
  }
  r = (char)util_Random((float)*p >= 42.0f ? 0xb : 6);
  n += r;
  return n;
}
/* 0x505df0, the character in use whose netId is id, 0 when none */

struct AICHAR *gm_FindChar(int id) {
  int i;

  for (i = 0; i < 768; i++)
    if (ai_Chars[i].id != 0xffff && (int)ai_Chars[i].netId == id)
      return &ai_Chars[i];
  return 0;
}
/* 0x505e30, the age (its w00a word) of the character with the number id as a float */

float gm_CharAge(unsigned short id) { return (float)ai_Chars[id].age; }
/* 0x505e60, the level of the character id: 0 for a free slot or a dead one, 1 when its job has no kind record
   (amt_GetKind), else the kind's level + 1; below the top level 10 and unless again is set, the level of its
   parent (relatives[1]) when that is not lower */

int gm_CharLevel(unsigned short id, int again) {
  AMTKIND kind;
  AICHAR *parent;
  int level;

  if ((int)ai_Chars[id].netId == -1 || ai_Chars[id].lifeState <= 0)
    return 0;
  if (amt_GetKind(ai_Chars[id].officeKind, &kind) == 0)
    return 1;
  level = kind.level + 1;
  if (kind.level == 10)
    return level;
  if (again != 0)
    return level;
  parent = gm_FindChar(ai_Chars[id].relatives[1]);
  if (parent != 0) {
    if (level > gm_CharLevel(parent->id, 1))
      return level;
    return gm_CharLevel(parent->id, 1);
  }
  return level;
}
/* 0x505f30, gm_CharLevel for the character's previous office (prevOffice +0x167): 0 for a free slot or a dead one,
   1 when the office has no kind record, else its level + 1, raised to the parent's (relatives[1]) when that is not
   lower (below the top level 10, unless again is set) */

int gm_CharPrevLevel(unsigned short id, int again) {
  AMTKIND kind;
  AICHAR *parent;
  int level;

  if ((int)ai_Chars[id].netId == -1 || ai_Chars[id].lifeState <= 0)
    return 0;
  if (amt_GetKind(ai_Chars[id].prevOffice, &kind) == 0)
    return 1;
  level = kind.level + 1;
  if (kind.level == 10)
    return level;
  if (again != 0)
    return level;
  parent = gm_FindChar(ai_Chars[id].relatives[1]);
  if (parent != 0) {
    if (level > gm_CharPrevLevel(parent->id, 1))
      return level;
    return gm_CharPrevLevel(parent->id, 1);
  }
  return level;
}
/* 0x506000, the birthday of the character c as a calendar record in out: the birth year is the clock's year (a dead
   character's: deathYear) minus the age w00a, the month ((x >> 3) % 13 + year % 11) % 12 + 1 and the day (x >> 5) % 28
   + 1 with x = the first name's first four bytes xor the calendar year, so it stays the same from year to year */

void gm_BirthDate(AICHAR *c, GMDATE *out) {
  AITIME clk;
  GMDATE d;
  unsigned x;

  clk = ai_Clock;
  if (c->lifeState == 0)
    clk.year = c->deathYear;
  clk.year -= c->age;
  gm_ClockToDate(&clk, &d);
  x = *(unsigned int *)c->firstName ^ d.year;
  d.month = (char)(((x >> 3) % 13 + clk.year % 11) % 12) + 1;
  d.day = (unsigned char)((x >> 5) % 28) + 1;
  *out = d;
}
/* 0x5060d0, the day of death of the character c as a calendar record in out: 0 for a living one, else 1 with the
   year deathYear and a month ((x >> 3) % 7 + year % 19) % 12 + 1 and day (x >> 5) % 28 + 1 from x = the first name's
   first four bytes xor the calendar year (gm_BirthDate's scheme) */

int gm_DeathDate(AICHAR *c, GMDATE *out) {
  AITIME clk;
  GMDATE d;
  int year;
  unsigned x;

  if (c->lifeState != 0)
    return 0;
  clk.year = c->deathYear;
  year = clk.year;
  gm_ClockToDate(&clk, &d);
  x = *(unsigned int *)c->firstName ^ d.year;
  d.month = (char)(((x >> 3) % 7 + year % 19) % 12) + 1;
  d.day = (unsigned char)((x >> 5) % 28) + 1;
  *out = d;
  return 1;
}

/* the bit fields of the word +0x2c of a character (the skill levels): field k starts at the bit FIELD_SHIFT[k] with the mask FIELD_MASK[k] (4, 4, 2, 3, 3, 3, 2, 4 bits) */

/* 0x506180, the ranking of the players: the up to 8 characters of the kinds 5 / 6 / 7 into out (*count of them),
   each with its talents, title, office, reputation and worth (see GMRANK), the weighted sum 0.15 * (title + office +
   reputation) + 0.3 * worthShare + 0.25 * talents and the points; every line is formatted into a log buffer */

void gm_RankPlayers(int *count, GMRANK *out) {
  char buf[256];
  AMTKIND kind;
  GMRANK *r;
  AICHAR *c;
  unsigned char *sk;
  int n, i, j, skills, best, liked;
  float office1, acc, scale;

  best = 0;
  i = 0;
  n = 0;
  r = out;
  for (; i < 0x300 && n < 8; i++) {
    if (ai_IsHuman(&ai_Chars[i]) ||
        ai_Chars[i].kind == AICHAR_COMPUTER) {
      r->id = i;
      n++;
      r++;
    }
  }
  *count = n;
  if (n == 0)
    return;
  r = out;
  for (i = 0; i < *count; i++, r++) {
    skills = 0;
    sk = ai_Chars[r->id].skills;
    for (j = 0; j < 5; j++)
      skills += *sk++;
    r->talents = (float)skills * 0.0007936508f;            /* / 1260 */
    r->title = (float)ai_Chars[r->id].titleLevel * 0.11111111f; /* / 9 */
    amt_GetKind(ai_Chars[r->id].officeKind, &kind);
    office1 = (float)kind.level;
    amt_GetKind(ai_Chars[r->id].secondOffice, &kind);
    r->office = ((float)kind.level + office1) * 0.07692308f; /* / 13 */
    acc = 0.0f;
    for (j = 0, liked = 0; j < 0x300; j++) {
      c = &ai_Chars[j];
      if (j != r->id && c->id != 0xffff &&
          (ai_IsHuman(c) || c->kind == AICHAR_COMPUTER || c->kind == AICHAR_FOUNDER)) {
        acc = gm_Liking(r->id, j, 1) + acc;
        liked++;
      }
    }
    r->reputation = acc * 0.01f / liked;
    r->worth = gm_GetWorth(r->id) > 1 ? gm_GetWorth(r->id) : 1;
    if (r->worth > best)
      best = r->worth;
  }
  scale = (float)best * 0.0001f;
  for (i = 0, r = out; i < *count; i++, r++) {
    r->worthShare = (float)r->worth / (float)best;
    r->sum = (r->reputation + (r->title + r->office)) * 0.15f +
             r->worthShare * 0.3f + r->talents * 0.25f;
    r->points = (int)(scale * r->sum);
    sprintf(buf,
            "player %i: sum:%f points:%i verm\366gen:%i vermoegen_trend:%f "
            "ansehen:%f talente:%f amt:%f",
            i, (double)r->sum, r->points, r->worth, (double)r->worthShare,
            (double)r->reputation, (double)r->talents, (double)r->office);
  }
}
/* 0x506430, the player record (gm_PlayerRecords, AIPLAYERREC) of the character c: for the kinds 5 / 6 / 7 whose
   familyId has AI_PLAYER_RECORD set its bits AI_PLAYER_RECORD_SLOT are the slot; 0 for any other character */

AIPLAYERREC *gm_PlayerRecord(const AICHAR *c) {
  const AICHAR *ch = c;
  int slot;

  if ((ai_IsHuman(ch) || ch->kind == AICHAR_COMPUTER) &&
      (ch->familyId & AI_PLAYER_RECORD))
    slot = ch->familyId & AI_PLAYER_RECORD_SLOT;
  else
    slot = -1;
  if (slot >= 0 && slot < AI_PLAYER_RECORDS)
    return &gm_PlayerRecords[slot];
  return 0;
}
GMPLAYERVIEW *gm_PlayerView(const AICHAR *c) {
  AIPLAYERREC *rec = gm_PlayerRecord(c);

  return rec != 0 ? &gm_PlayerViews[rec - gm_PlayerRecords] : 0;
}
/* 0x506480, counts the character c's five active relatives (relatives[3] .. relatives[7] at +0x68: gm_FindChar
   finds each id, its health at +8 set) into *n and returns 1 when one of them is older than 0xb (its age at +0xa) */

int gm_HasAdultRelative(AICHAR *c, int *n) {
  const AICHAR *ch = c;
  AICHAR *rel;
  int r, cnt, k;
  const int *q;

  r = 0;
  cnt = 0;
  q = &ch->relatives[3];
  for (k = 5; k != 0; k--, q++) {
    rel = gm_FindChar(*q);
    if (rel != 0 && rel->lifeState > 0 && (cnt++, 0xb < rel->age))
      r = 1;
  }
  if (n != 0)
    *n = cnt;
  return r;
}
/* 0x5064d0, the character a (netId) takes over the character b: a's buildings of class 2 go to the player's
   character, a's events are rechecked and ended (he_RecheckPersonEvents, he_EndPersonEvents for both) and its offices are given up; a's slot gets
   b's record under a's id, netId, kind, level and home (the title kept when b's title group has room, else a's; the
   head name and picture copied from a when the sex is the same, else looked up for b's sex and title), b's slot
   gets a's old record under b's id and netId as a kind 9 character. The inventories are re-pointed at the new
   netIds, a and b are swapped in every character's relatives, the kind 9 goods of a's old inventory are added to
   a, a's worth is put into its inheritance and b's slot is removed (gm_KillSpieler). Returns a's slot, -1 / -2 when a /
   b is unknown */

unsigned gm_TakeOverCharacter(int a, int b) {
  AICHAR *ca, *cb;
  AICHAR newA, oldA;
  unsigned short sa, sb;
  int worth, group, job, rank;
  unsigned i, k;
  short j;
  AIPLAYERREC *rec;
  GMHEAD *head;
  AIBLD *bl;
  AIOBJ *o, *held;
  CHARACTER *body;
  unsigned char selected;

  ca = (AICHAR *)(gm_FindChar(a));
  if (ca == 0)
    return -1;
  ai_RestartMission(ca);
  for (j = 0; j < 0x100; j++) {
    bl = &ai_Buildings[j];
    if (bl->type != 0 && gm_BuildingClass(bl->type) == 2 && bl->owner == ca->id)
      gm_AssignBuilding(bl, ai_TownChar->id, ai_TownChar->id);
  }
  sa = ca->id;
  worth = gm_GetWorth(sa);
  cb = (AICHAR *)(gm_FindChar(b));
  if (cb == 0)
    return -2;
  he_RecheckPersonEvents(&ca->id);
  he_EndPersonEvents(ca);
  he_EndPersonEvents(cb);
  sb = cb->id;
  if (ca->familyId != cb->familyId)
    cb->familyId = ca->familyId;
  amt_ClearOffices(ca);
  newA = *cb;
  newA.id = ca->id;
  newA.netId = ca->netId;
  newA.kind = ca->kind;
  newA.titleLevel = ca->titleLevel;
  newA.residence = ca->residence;
  group = gm_TitleGroup(cb->professionTitle);
  if (group != 0) {
    rec = gm_PlayerRecord(ca);
    if (rec != 0) {
      job = gm_TitleJob(ca->id, group);
      if (job != 0) {
        rank = gm_TitleRank(cb->professionTitle);
        if (gm_TitleRank(job) < rank)
          rec->jobByGroup[group] =
              cb->professionTitle; /* the player record's title byte of the group */
        else
          newA.professionTitle = ca->professionTitle;
      }
    }
  } else {
    newA.professionTitle = ca->professionTitle;
  }
  if (ca->sex == newA.sex) {
    strcpy(newA.ownName, ca->ownName);
    newA.portrait = ca->portrait;
  } else {
    newA.ownName[0] = 0;
    head = gm_NameRecord(newA.sex, newA.professionTitle);
    if (head != 0) {
      strcpy(newA.ownName, head->name);
      newA.portrait = head->heads[0] + 0x639;
    }
  }
  oldA = *ca;
  oldA.netId = cb->netId;
  oldA.id = cb->id;
  oldA.kind = 9;
  ai_Chars[sa] = newA;
  ai_Chars[sb] = oldA;
  body = ai_CharScenes[sa];
  ai_CharScenes[sa] = ai_CharScenes[sb];
  ai_CharScenes[sb] = body;
  selected = ai_CharSelected[sa];
  ai_CharSelected[sa] = ai_CharSelected[sb];
  ai_CharSelected[sb] = selected;
  held = ai_CharObjects[sa];
  ai_CharObjects[sa] = ai_CharObjects[sb];
  ai_CharObjects[sb] = held;
  for (o = ai_CharObjects[sa]; o != 0; o = AI_OBJ_LINKS(o)->next)
    o->heldBy = ai_Chars[sa].netId;
  for (o = ai_CharObjects[sb]; o != 0; o = AI_OBJ_LINKS(o)->next)
    o->heldBy = ai_Chars[sb].netId;
  for (k = 0; k < 0x300; k++) {
    for (i = 0; i < 8; i++) {
      if (ai_Chars[k].relatives[i] == a)
        ai_Chars[k].relatives[i] = b;
      else if (ai_Chars[k].relatives[i] == b)
        ai_Chars[k].relatives[i] = a;
    }
  }
  for (o = ai_CharObjects[sb]; o != 0; o = AI_OBJ_LINKS(o)->next) {
    if (o->proto != 0 && ai_ObjProtos[o->proto].type == 9)
      gm_AddObjekt(newA.netId, o->proto, o->count);
  }
  ai_Chars[sa].inheritance = worth;
  ai_Chars[sa].actionPoints = 4;
  /* @original clears the word flags1c8, which held these */
  ai_Chars[sa].roundDeeds &= ~(AI_DEED_STAFF_CHECKED | AI_DEED_MASTER_DONE | AI_DEED_DEPOSITS_ORDERED | AI_DEED_HIRED |
                               AI_DEED_SENT_HOME | AI_DEED_SENT_TO_WORK | AI_DEED_GIFT_GIVEN | AI_DEED_MEDICUS |
                               AI_DEED_BUILT | AI_DEED_STAMMTISCH | AI_DEED_EXPEL_USED | AI_DEED_HEARING_USED |
                               AI_DEED_LAW1_USED | AI_DEED_LAW2_USED | AI_DEED_DISMISS_USED | AI_DEED_EMBEZZLE_USED |
                               AI_DEED_MAYOR_PRICE | AI_DEED_MAYOR_SHARE | AI_DEED_MAYOR_POWER);
  ai_Chars[sa].standing &= ~(AI_STANDING_BLACKMAILER | AI_STANDING_BLACKMAILED | AI_STANDING_QUARREL |
                             AI_STANDING_CITIZENSHIP_DUE | AI_STANDING_STUDY_OFFERED | AI_STANDING_BARD_SONG |
                             AI_STANDING_COURTING | AI_STANDING_KEPT | AI_STANDING_FOUGHT | AI_STANDING_WALKING |
                             AI_STANDING_TITLE_TOLD);
  gm_KillSpieler(oldA.id, 0);
  return sa;
}

int gm_CharSumAmounts(const struct AICHAR *c);           /* 0x509eb0 */
int cm_SendMoveObject(int a, int b, int c);        /* 0x4c5010 */

/* the port's: a death's inheritance runs in a shared region on every machine (he_c.c he_RunKillPlayer, lcamt.c
   ai_ExpelWorkerWindow's computer branch), where its news are notices (seam A); a player's expulsion is his window's */
static void gm_EstateNews(int pid, char *text, int tflags, int news, char *text2) {
  if (ai_InShared())
    he_Notice(pid, -1, text, tflags, news, text2);
  else
    he_ShowNews(pid, -1, text, tflags, news, text2);
}

/* 0x506890, the inheritance of the character dead by the heir heir (he.c's succession: the successor, or the player's
   character when there is none): dead is buried in the grave entry it holds (gv_OrderBury) and a heir that is not the
   player takes the entry over when it is dead's own (gv_OrderSetGraveHolder); every building of dead (gm_BuildQuery
   (1, 4, id)) goes to the heir (cm_SendOwnership; class 2 to the player), and when the player inherits a building
   (class not 2, not AIBLD_FL_UNBUILT) the message 0x1b (its value gm_EquipmentValue) and to every character living
   in it a message 0x31 are sent; a heir other than the player gets dead's money (gm_CharSumAmounts,
   cm_SendMoveGoods), dead's worth added to its inheritance and, for a building taken over and a heir of kind 3 / 8 / 9,
   the kind 4 (5 when dead was of kind 5). The news: a heir that is not a player (kind 6 / 7) leads to news 0x1c4d
   to every other player when dead was a player (or kind 5) and the player inherits, else news 0x1c4e to the first
   player who has dead among its relatives; a player heir gets 0x1c4a with the list of the buildings (0x1c4b, at
   most 6 named, "and n more" 0xb6) and the money (0x1c4c). Names: the caller (he.c) and the news (a reasoned
   guess for "inheritance") */
void gm_InheritEstate(const AICHAR *dead, const AICHAR *heir) {
  AIBLD *blds[0x80];
  char t1[0x800];
  char t2[0x1000];
  AIMSG m;
  GVENTRY *e;
  AIBLD *s; /* the graves building, then the buildings of dead */
  AICHAR *c;
  int n, taken, k, i,
      j; /* k: the building's class, then the money and the worth handed on */

  n = 0;
  taken = 0;
  if (gv_FindHeldEntry(dead, &s, &e) != 0) {
    gv_OrderBury(dead, s, e->size, gv_EntryIndex(gv_Yard(s), e));
    if (heir != 0 && heir != ai_TownChar && e->id == (int)dead->netId)
      gv_OrderSetGraveHolder(heir, s, e->size, gv_EntryIndex(gv_Yard(s), e));
  }
  s = gm_BuildQuery(1, 4, dead->id);
  while (s != 0) {
    k = gm_BuildingClass(s->type);
    if (k == 2)
      cm_SendOwnership(s->id, ai_TownChar->netId, ai_TownChar->netId);
    else {
      cm_SendOwnership(s->id, heir->netId, heir->netId);
      taken = 1;
    }
    if (heir == ai_TownChar && k != 2 && (s->marks & AIBLD_FL_UNBUILT) == 0) {
      /* the port's: cleared, where the original sent the stack's leftovers; every machine makes the sale's record
         from its own message */
      memset(&m, 0, sizeof(m));
      m.type = HE_GEB_VERKAUFEN;
      m.to = ai_TownChar->netId;
      m.fromId = -1;
      m.flags = 2;
      m.arg[0] = s->id;
      m.arg[1] = gm_EquipmentValue(s, s->condition);
      cm_SendLongMessage(&m);
      for (i = 0; i < 0x300; i++) {
        c = &ai_Chars[i];
        if (ai_BuildingOf(c->workplace) == s && c->netId != dead->netId) {
          memset(&m, 0, sizeof(m));
          m.type = HE_ENTLASSEN;
          m.to = ai_TownChar->netId;
          m.fromId = s->id;
          m.flags = 1;
          m.time = ai_Clock;
          m.arg[0] = c->netId;
          cm_SendLongMessage(&m);
        }
      }
    }
    blds[n++] = s;
    s = gm_BuildNext();
  }
  if (heir != ai_TownChar) {
    int kind; /* the kind a heir with a building gets */

    k = gm_CharSumAmounts(dead);
    kind = dead->kind == AICHAR_COMPUTER ? AICHAR_COMPUTER : AICHAR_FOUNDER;
    cm_SendMoveGoods(heir->netId, -1, ai_TownSlot, k);
    k = gm_GetWorth(dead->id);
    cm_BeginFieldBlock(heir, heir->netId);
    cm_AddFieldValues(4, 1, (char *)&heir->inheritance - cm_FieldObject, &k);
    if (taken && (heir->kind == AICHAR_CITIZEN || heir->kind == AICHAR_CHILD || heir->kind == 9))
      cm_AddFieldDelta(1, 1, (char *)&heir->kind - cm_FieldObject, &kind);
    cm_SendFieldDeltas();
  }
  if (!ai_IsHuman(heir)) {
    if ((ai_IsHuman(dead) || dead->kind == AICHAR_COMPUTER) &&
        heir == ai_TownChar) {
      for (i = 0; i < 0x300; i++) {
        c = &ai_Chars[i];
        if (ai_IsHuman(c) && c->netId != dead->netId) {
          txt_Format(t1, TXT_NEV_DYNASTIE_TOD, dead->id);
          gm_EstateNews(c->netId, t1, 0, 0x5fe, "_NACHRICHTEN_HS_70");
        }
      }
      return;
    }
    for (i = 0; i < 0x300; i++) {
      for (j = 0; j < 8; j++) {
        if (ai_IsHuman(&ai_Chars[i]) &&
            ai_Chars[i].relatives[j] == (int)dead->netId) {
          txt_Format(t1, TXT_NEV_DYNASTIE_MITGLIED_TOD, dead->id);
          gm_EstateNews(ai_Chars[i].netId, t1, 0, 0x5f4,
                      "_NACHRICHTEN_HS_63");
          i = 0x300;
        }
      }
    }
    return;
  }
  txt_Format(t2, TXT_NEV_ERBE, dead->id);
  if (n != 0) {
    txt_Format(t1, TXT_NEV_ERBE + 1);
    strcat(t2, t1);
    for (i = 0; i < n; i++) {
      if (i >= 6) {
        if (i < n) {
          txt_Format(t1, TXT_M_VERSCHIEDENE_WEITERE_GEBAEUDE, n - i);
          strcat(t2, t1);
        }
        break;
      }
      if ((blds[i]->marks & AIBLD_FL_UNBUILT) == 0)
        txt_Format(t1, (intptr_t)"%1G$A", blds[i]);
      strcat(t2, t1);
    }
  }
  txt_Format(t1, TXT_NEV_ERBE + 2, gm_CharSumAmounts(dead));
  strcat(t2, t1);
  gm_EstateNews(heir->netId, t2, 1, 0x5ff, "_NACHRICHTEN_HS_63");
}
/* 0x506e70, the character c forfeits its estate after a lost fight (cm.c 0x4e1250 / 0x4e1700; the name is a reasoned
   guess): of the buildings c is master of (gm_BuildQuery (1, 3, id)) it keeps its home (residence) and the most
   valuable one (gm_EquipmentValue) of the house-owner kinds (ai_BuildingTypeMasks[2..3]); every other building of those
   kinds and every other home (kind 2) goes to the player (cm_SendOwnership, the message 0x1b with its value, a message
   0x31 to every other character living in it). c's money (gm_CharSumAmounts) goes to the player, the objects of its
   inventory are dropped (cm_SendMoveObject) and it gets the start money (gm_PlayerFactor (0x5dc)). With flag set c
   starts anew: lifeState 100, age 16, v194 3, the sums and counters 0, no relatives, its pregnancy, life values and
   skills reset. The announcement goes into out: 0x1c4f (name, start money), the kept buildings, 0x1c50 and at most
   6 of the buildings lost ("and n more" 0xb6) */
void gm_ForfeitEstate(AICHAR *c, char *out, int flag) {
  AIBLD *heirs[0x80];
  AICHAR *pl;
  AIBLD *own, *best, *b, *h;
  AIOBJ *o;
  AICHAR *t;
  const AIBLDPROTO *kind;
  unsigned lo, hi;
  int n, bestv, v, i, house;

  best = 0;
  own = ai_BuildingOf(c->residence);
  n = 0;
  bestv = 0;
  pl = ai_TownChar;
  b = gm_BuildQuery(1, 3, c->id);
  while (b != 0) {
    h = 0;
    kind = &ai_BldProtos[b->type];
    lo = 0;
    hi = 0;
    if (kind->kind > 0x1f)
      hi = 1 << (kind->kind - 0x20);
    else
      lo = 1 << kind->kind;
    house = (lo & ai_BuildingTypeMasks[2]) || (hi & ai_BuildingTypeMasks[3]); /* a house-owner kind */
    if (house) {
      v = gm_EquipmentValue(b, b->condition);
      if (v > bestv) {
        /* the most valuable so far: c keeps it, the player takes the one it kept before */
        if (best != 0) {
          heirs[n++] = best;
          h = best;
        }
        best = b;
        bestv = v;
      } else {
        heirs[n++] = b;
        h = b;
      }
    } else if (b != own && lo == 4) {
      heirs[n++] = b; /* a home other than its own */
      h = b;
    }
    if (h != 0) {
      AIMSG m;

      cm_SendOwnership(h->id, pl->netId, pl->netId);
      m.type = HE_GEB_VERKAUFEN;
      m.to = ai_TownChar->netId;
      m.fromId = -1;
      m.flags = 2;
      m.arg[0] = h->id;
      m.arg[1] = gm_EquipmentValue(h, h->condition);
      cm_SendLongMessage(&m);
      for (i = 0; i < 0x300; i++) {
        t = &ai_Chars[i];
        if (ai_BuildingOf(t->workplace) == h && t->netId != c->netId) {
          memset(&m, 0, sizeof(m));
          m.type = HE_ENTLASSEN;
          m.to = ai_TownChar->netId;
          m.fromId = h->id;
          m.flags = 1;
          m.time = ai_Clock;
          m.arg[0] = t->netId;
          cm_SendLongMessage(&m);
        }
      }
    }
    b = gm_BuildNext();
  }
  cm_SendMoveGoods(pl->netId, -1, ai_TownSlot, gm_CharSumAmounts(c));
  o = gm_Query(AI_CHAR_OBJECTS(c), 1, 5);
  while (o != 0) {
    cm_SendMoveObject(c->netId, -1, o->objId);
    o = gm_QueryNext();
  }
  cm_SendMoveGoods(c->netId, -1, ai_TownSlot,
                   gm_PlayerFactor(0x5dc, ai_TownSlot));
  if (flag != 0) {
    char health, skill, collectionChance, heldRounds;
    int none, age, actionPoints, goodsBought, earnings, kontorOwnDirection, kontorOtherDirection, inheritance;
    int healthOffset, deathYear;

    health = 100;
    age = 0x10;
    actionPoints = 3;
    goodsBought = 0;
    earnings = 0;
    kontorOwnDirection = 0;
    kontorOtherDirection = 0;
    inheritance = 0;
    collectionChance = 0;
    heldRounds = 0;
    none = -1;
    healthOffset = 0;
    deathYear = 0;
    cm_BeginFieldBlock(c, c->netId);
    cm_AddFieldDelta(1, 1, (char *)&c->lifeState - cm_FieldObject, &health);
    cm_AddFieldDelta(2, 1, (char *)&c->age - cm_FieldObject, &age);
    cm_AddFieldDelta(4, 1, (char *)&c->actionPoints - cm_FieldObject, &actionPoints);
    cm_AddFieldDelta(4, 1, (char *)&c->goodsBought - cm_FieldObject, &goodsBought);
    cm_AddFieldDelta(4, 1, (char *)&c->earnings - cm_FieldObject, &earnings);
    cm_AddFieldDelta(4, 1, (char *)&c->kontorOwnDirection - cm_FieldObject, &kontorOwnDirection);
    cm_AddFieldDelta(4, 1, (char *)&c->kontorOtherDirection - cm_FieldObject, &kontorOtherDirection);
    cm_AddFieldDelta(4, 1, (char *)&c->inheritance - cm_FieldObject, &inheritance);
    cm_AddFieldDelta(1, 1, (char *)&c->collectionChance - cm_FieldObject, &collectionChance);
    cm_AddFieldDelta(1, 1, (char *)&c->heldRounds - cm_FieldObject, &heldRounds);
    cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_KEPT, 0);
    cm_SendFieldDeltas();
    cm_BeginFieldBlock(c, c->netId);
    for (i = 0; i < 8; i++)
      cm_AddFieldDelta(4, 1, (char *)&c->relatives[i] - cm_FieldObject, &none);
    cm_AddFieldDelta(4, 1, (char *)&c->healthOffset - cm_FieldObject, &healthOffset);
    none = 0;
    cm_AddFieldDelta(4, 1, (char *)&c->ailments - cm_FieldObject, &none);
    cm_AddFieldDelta(2, 1, (char *)&c->deathYear - cm_FieldObject, &deathYear);
    cm_SendFieldDeltas();
    cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, pregnancy), -c->pregnancy);
    cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, vitalityLoss), util_RandomSq() * 7.0f + 30.0f - c->vitalityLoss);
    cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, vitality), 1000.0f - c->vitality);
    cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, adultVitality), 1000.0f - c->adultVitality);
    cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, adultAge), 12.0f - c->adultAge);
    cm_BeginFieldBlock(c, c->netId);
    for (i = 0; i < 5; i++) {
      skill = 0;
      cm_AddFieldValue(1, 1, (char *)&c->skills[i] - cm_FieldObject, &skill);
    }
    cm_SendFieldValues();
  }
  txt_Format(out, TXT_NEV_TOD_NET, c->id, gm_PlayerFactor(0x5dc, ai_TownSlot));
  if (best != 0) {
    char buf[0x800];

    txt_Format(buf, (intptr_t)"%1G$A",
               best); /* 0x61ac98: the pooled format literal */
    strcat(out, buf);
  }
  if (own != 0) {
    char buf[0x800];

    txt_Format(buf, (intptr_t)"%1G$A", own);
    strcat(out, buf);
  }
  if (n != 0) {
    char buf[0x800];

    txt_Format(buf, TXT_NEV_TOD_NET + 1);
    strcat(out, buf);
    for (i = 0; i < n; i++) {
      if (i >= 6)
        break;
      txt_Format(buf, (intptr_t)"%1G$A", heirs[i]);
      strcat(out, buf);
    }
    if (i < n) {
      txt_Format(buf, TXT_M_VERSCHIEDENE_WEITERE_GEBAEUDE, n - i);
      strcat(out, buf);
    }
  }
}
/* 0x5075c0, 1 when the character c (not a player of kind 6 / 7) may be given up: no player (kind 6 / 7) has it as its
   partner or parent (relatives[0..2]) or among its children (relatives[3..7]) unless all five child places are used;
   then, when fewer than 0x20 character slots are free (0x300 - ai_CharCount), no open crime record (state != 0) may
   name it as the victim; 0 otherwise */

int gm_MayRemoveChar(AICHAR *c) {
  int id, n, found, k, i;
  AICHAR *p;
  int *q;

  if (!ai_IsHuman(c)) {
    id = c->netId;
    for (i = 0; i < 0x300; i++) {
      p = &ai_Chars[i];
      found = 0;
      n = 0;
      if ((int)p->netId != id && ai_IsHuman(p)) {
        if (p->relatives[0] == id)
          return 0;
        if (p->relatives[1] == id)
          return 0;
        if (p->relatives[2] == id)
          return 0;
        q = &p->relatives[3];
        for (k = 5; k != 0; k--, q++) {
          if (*q == id) {
            found |= 1;
            n++;
          } else if (*q != -1)
            n++;
        }
        if (found && n < 5)
          return 0;
      }
    }
    if (0x300 - ai_CharCount < 0x20)
      return 1;
    for (i = 0; i < 0x200; i++) {
      if (ai_Crimes[i].victim == id && ai_Crimes[i].state != 0)
        return 0;
    }
    return 1;
  }
  return 0;
}

extern float gm_DayStartHours[], gm_DayEndHours[]; /* 0x617830 / 0x617840 */
struct AIDEC;
int gv_GetTableRecord(int i, struct AIDEC *out); /* 0x4f2720 */

#define PLW54(k)                                                               \
  (ai_Towns[(unsigned char)(k)]                                          \
       .moneyGood) /* the city id of the town slot k */

extern int gm_AllowAll; /* 0x6f2448 */

extern const float gm_DesireRanges[476];
int sprintf(char *buf, const char *fmt, ...); /* 0x5de652 */

extern JOBTALENTS gm_TitleTalents[0x24]; /* 0x61a8c8 */

/* 0x507690, creates a character of the kind type in the first free slot (id 0xffff; with none, the first of kind 0xf
   is reused) and returns its slot, 0xffff when there is none (or no player number is left for a player kind 5 / 6 /
   7). The record is cleared and gets its id, netId (ai_Ids.nextObjectId), kind, job a6, title a7, age a4, lifeState
   100, level 1 (2 for the kinds 3 / 0x10 / 0x13). Kind 0x10 takes a free avatar record (gv_AllocAvatar: names, skills,
   desires, head) and becomes kind 3; the kinds 0x15 / 0x16 are made by hmt_Create. Else the building a5 becomes its
   home (kind 1) or its workplace, the sex is a8 (2: random) or what the job / title needs, and with both
   parents a2 / a3 (netIds) found it inherits from them (b00c, loyalty, warActionMask from a player parent or the one of
   the higher level, the desires mixed at random, the skills: half the parents' best, else half a random mix), is
   entered as their child, takes the number, generation and crestPicture of a player mother a3 (else of a2) and that
   one's family name; else the desires come from the title group's ranges (gm_DesireRanges), the skills from the title's
   (gm_TitleTalents, a7 without a6) or the job's talents (gm_JobTalents), it gets a player number (kinds 5 / 6 / 7:
   also its player record and, for 5 / 7, the first free crestPicture 0x59a .. 0x5a1) or a character number and a random
   family name. Then a random first name by sex, the life values (vitalityLoss by chance or from the parents, vitality
   1000 aged down to its age), the head (gm_ChooseHeadIcon), the job reset (ai_ResetJob) and, for the kinds 2 / 3 / 4 /
   0x13, 0x2a more of a random one of the skills 2 .. 4 */
unsigned short gm_CreateCharacter(int type, int a2, int a3, unsigned short a4,
                                  struct AIBLD *a5, unsigned a6, int a7,
                                  int a8) {
  int idx, i, k, w, r, n, mx1, mx2, v;
  AICHAR *c;
  AICHAR *p1;
  AICHAR *p2;
  GVAVATAR *av;
  AIPLAYERREC *rec;
  float f, a, l, life, rr;
  const AIBLDPROTO *t;
  char buf[0x400];

  for (idx = 0; idx < 0x300; idx++)
    if (ai_Chars[idx].id == 0xffff)
      break;
  if (idx == 0x300)
    for (idx = 0; idx < 0x300; idx++)
      if (ai_Chars[idx].kind == AICHAR_DEAD)
        break;
  if (ai_Chars[idx].kind == AICHAR_DEAD)
    ai_CharCount--;
  if (idx == 0x300)
    return 0xffff;
  c = &ai_Chars[idx];
  memset(&ai_Chars[idx], 0, sizeof(AICHAR));
  ai_CharScenes[idx] = 0;
  ai_CharSelected[idx] = 0;
  ai_CharObjects[idx] = 0;
  ai_Chars[idx].netId = -1;
  ai_Chars[idx].id = 0xffff;
  ai_CharCount++;
  for (i = 0; i < 8; i++)
    ai_Chars[idx].relatives[i] = -1;
  c->id = (unsigned short)idx;
  c->kind = (unsigned char)type;
  c->residence = WORLD_REF_NONE;
  c->workplace = WORLD_REF_NONE;
  c->avatarId = 0;
  c->feudRival = -1;
  c->feudStep = 0;
  c->feudLength = 0;
  c->warActionMask = 0;
  c->actionMask = 1;
  sprintf(buf, "----->SpID= %i playermode= %i", ai_Ids.nextObjectId, type);
  c->netId = ai_Ids.nextObjectId;
  ai_Ids.nextObjectId++;
  c->moneyDesireRate = 1.0f;
  c->lifeState = 100;
  c->age = (unsigned short)a4;
  c->professionTitle = (unsigned char)a6;
  c->officeKind = 0;
  c->staffKind = (char)a7;
  c->ownName[0] = 0;
  c->portrait = -1;
  c->partyId = -1;
  c->apPerRoundShown = 4;
  c->actionPoints = 0;
  c->titleLevel = 1;
  if (c->kind == AICHAR_CITIZEN || c->kind == AICHAR_NEW_AVATAR || c->kind == AICHAR_NEW_APPLICANT) {
    c->titleLevel = 2;
  }
  if (c->kind == AICHAR_NEW_AVATAR) {
    av = gv_AllocAvatar();
    c->kind = AICHAR_CITIZEN;
    if (av != 0) {
      r = util_Random(8);
      c->crestPicture = AI_CREST_PICTURE;
      c->avatarId = av->id;
      c->professionTitle = av->professionTitle;
      c->sex = av->sex;
      c->faith = av->faith;
      strcpy(c->firstName, av->name);
      strcpy(c->familyName, av->title);
      strcpy(c->ownName, av->ownName);
      memcpy(c->skills, av->skills, sizeof(c->skills));
      memcpy(c->desires, av->desires, sizeof(c->desires));
      c->loyalty = util_RandomF() * 0.5f + 0.25f;
      c->portrait = gm_HeadIconNumber(av->ownName) + 0x639;
      c->vitality = 1000.0f;
      c->familyId = (unsigned short)ai_Ids.nextFamilyId++;
      c->vitalityLoss = util_RandomSq() * 7.0f + 30.0f;
      c->adultAge = 12.0f;
      c->birthVitality =
          util_Random((int)(c->vitality * 0.2)) + c->vitality * 0.33f - c->vitality * 0.1f;
      c->adultVitality = c->vitality;
      if (r < 2)
        c->warActionMask = 0x58;
      else if (r < 4)
        c->warActionMask = 0x5c;
      c->warActionMask =
          r < 6 ? 0xc2 : 0x3c; /* as the original: overrides the two above */
      {
        float life;
        a = (float)c->age;
        if (a > c->adultAge) {
          l = c->vitality;
          life = c->vitalityLoss;
          for (n = (int)(a - c->adultAge); n > 0; n--) {
            float d = life / l;
            l = l - life + d;
          }
          if (!(l > 1.0f))
            l = 1.0f;
          c->vitality = l;
        }
      }
      return c->id;
    }
  }
  if (c->kind == AICHAR_NEW_HISTEVENT || c->kind == AICHAR_NEW_HISTPERSON) {
    hmt_Create(c->kind, a2, (unsigned short)a4, c);
    return c->id;
  }
  if (a5 != 0) {
    t = &ai_BldProtos[a5->type];
    if (t->kind != 1) {
      if (t->kind > 3 && t->kind < 0x17 && t->kind != 10 && t->kind != 0xf && t->kind != 0x11)
        c->workplace = ai_BuildingRef(a5);
    } else
      c->residence = ai_BuildingRef(a5);
  }
  c->titleLevel = (c->officeKind != 0) + 1;
  if (type != AICHAR_HUMAN && type < 10)
    c->collectionChance = (unsigned char)util_Random(8);
  if (a8 == 2)
    c->sex = (unsigned char)util_Random(2);
  else
    c->sex = (unsigned char)a8;
  if (type < 4 || type == 0xb) {
    w = 2;
    if (a7 != 0)
      w = gm_SexForTitle(a7);
    else if (a6 != 0)
      w = gm_SexForJob(a6);
    if (w != 2)
      c->sex = (unsigned char)w;
  }
  c->crestPicture = AI_CREST_PICTURE;
  if (gm_AllowAll != 0) {
    c->actionPoints = 10;
    c->apPerRoundShown = 10;
  }
  p1 = gm_FindChar(a2);
  p2 = gm_FindChar(a3);
  if (p1 != 0 && p2 != 0) {
    c->titleLevel = 1;
    if (ai_IsHuman(p1) || p1->kind == AICHAR_COMPUTER) {
      c->faith = p1->faith;
      c->loyalty = p1->loyalty;
      c->warActionMask = p1->warActionMask;
    } else if (ai_IsHuman(p2) || p2->kind == AICHAR_COMPUTER) {
      c->faith = p2->faith;
      c->loyalty = p2->loyalty;
      c->warActionMask = p2->warActionMask;
    } else if (p1->titleLevel >= p2->titleLevel) {
      c->faith = p1->faith;
      c->loyalty = p1->loyalty;
      c->warActionMask = p1->warActionMask;
    } else {
      c->faith = p2->faith;
      c->loyalty = p2->loyalty;
      c->warActionMask = p2->warActionMask;
    }
    for (i = 0; i < 14; i++) {
      f = util_RandomF();
      c->desires[i].growth = (float)(1.0 - f) * p2->desires[i].growth + f * p1->desires[i].growth;
      rr = util_Random(10);
      c->desires[i].value = rr + 900.0;
      c->desires[i].decay = c->desires[i].growth * 0.001;
    }
    c->desires[AI_DESIRE_TRAEGHEIT].growth = (util_RandomF() + 2.0) * 8.0;
    c->desires[AI_DESIRE_TRAEGHEIT].decay = c->desires[AI_DESIRE_TRAEGHEIT].growth * 0.001;
    /* the best skill of either parent */
    mx1 = 0;
    mx2 = 0;
    for (k = 1; k < 5; k++) {
      if (p1->skills[k] > p1->skills[mx1])
        mx1 = k;
      if (p2->skills[k] > p2->skills[mx2])
        mx2 = k;
    }
    for (i = 0; i < 5; i++) {
      f = util_RandomF();
      if (i == mx2)
        c->skills[i] = (unsigned char)(p2->skills[i] * 0.5f);
      else if (i == mx1)
        c->skills[i] = (unsigned char)(p1->skills[i] * 0.5f);
      else
        c->skills[i] = (unsigned char)(((float)(1.0 - f) * p2->skills[i] +
                                        p1->skills[i] * f) *
                                       0.5f);
    }
    c->relatives[1] = a2;
    c->relatives[2] = a3;
    for (k = 3; k < 8; k++)
      c->relatives[k] = -1;
    /* entered as a child of both parents: the first free child place or one of a dead child (kind 0xf) */
    for (k = 3; k < 8; k++) {
      if (p1->relatives[k] == -1) {
        p1->relatives[k] = c->netId;
        break;
      }
      if (gm_FindChar(p1->relatives[k])->kind == 0xf) {
        p1->relatives[k] = c->netId;
        break;
      }
    }
    for (k = 3; k < 8; k++) {
      if (p2->relatives[k] == -1) {
        p2->relatives[k] = c->netId;
        break;
      }
      if (gm_FindChar(p2->relatives[k])->kind == 0xf) {
        p2->relatives[k] = c->netId;
        break;
      }
    }
    c->pregnancy = 0;
    if (ai_IsHuman(p2) || p2->kind == AICHAR_COMPUTER) {
      c->familyId = p2->familyId;
      c->familyGeneration = p2->familyGeneration + 1;
      c->crestPicture = p2->crestPicture;
    } else {
      c->familyId = p1->familyId;
      c->familyGeneration = p1->familyGeneration + 1;
      c->crestPicture = p1->crestPicture;
    }
    c->vitality = 1000.0f;
    c->vitalityLoss =
        (util_RandomSq() * 7.0f + 30.0f) * 0.6f + (p2->vitalityLoss + p1->vitalityLoss) * 0.2;
    c->adultAge = 12.0f;
    c->birthVitality =
        util_Random((int)(c->vitality * 0.2)) + c->vitality * 0.33f - c->vitality * 0.1f;
    c->adultVitality = c->vitality;
    for (i = 0; i < 0x300; i++) {
      ai_Opinions[i][c->id] = (char)(util_Random(0x40) - 0x20);
      ai_OpinionMemory[i][c->id] = 0;
      ai_Opinions[c->id][i] = (char)(util_Random(0x40) - 0x20);
      ai_OpinionMemory[c->id][i] = 0;
    }
    ai_Opinions[c->id][p1->id] = 0x7f - util_Random(0x20);
    ai_Opinions[p1->id][c->id] = 0x7f - util_Random(0x20);
    ai_Opinions[c->id][p2->id] = 0x7f - util_Random(0x20);
    ai_Opinions[p2->id][c->id] = 0x7f - util_Random(0x20);
    if (ai_IsHuman(p2) || p2->kind == AICHAR_COMPUTER)
      strcpy(c->familyName, p2->familyName);
    else
      strcpy(c->familyName, p1->familyName);
  } else {
    c->professionTitle = (unsigned char)a6;
    c->officeKind = 0;
    c->staffKind = (char)a7;
    w = gm_TitleGroup((unsigned char)a6);
    r = util_Random(8);
    if (c->kind != AICHAR_CITIZEN) {
      if (w == 0xb || w == 0xc)
        c->warActionMask = r >= 4 ? 0x56 : 0x4e;
      else if (r < 3)
        c->warActionMask = 0x3e;
      else
        c->warActionMask = r < 6 ? 0x56 : 0x4e;
    } else if (w == 0xb || w == 0xc) {
      if (r < 3)
        c->warActionMask = 0x58;
      else
        c->warActionMask = r < 6 ? 0x5c : 0xc2;
    } else if (r < 3)
      c->warActionMask = 0x3c;
    else
      c->warActionMask = r < 6 ? 0x5c : 0x58;
    for (i = 0; i < 14; i++) {
      c->desires[i].growth = util_RandomF() * (gm_DesireRanges[w * 0x1c + i * 2 + 1] -
                                        gm_DesireRanges[w * 0x1c + i * 2]) +
                      gm_DesireRanges[w * 0x1c + i * 2];
      rr = util_Random(10);
      c->desires[i].value = rr + 900.0;
      c->desires[i].decay = c->desires[i].growth * 0.001;
    }
    c->desires[AI_DESIRE_TRAEGHEIT].growth = (util_RandomF() + 2.0) * 8.0;
    c->desires[AI_DESIRE_TRAEGHEIT].decay = c->desires[AI_DESIRE_TRAEGHEIT].growth * 0.001;
    for (i = 0; i < 0x300; i++) {
      ai_Opinions[i][c->id] = (char)(util_Random(0x40) - 0x20);
      ai_OpinionMemory[i][c->id] = 0;
      ai_Opinions[c->id][i] = (char)(util_Random(0x40) - 0x20);
      ai_OpinionMemory[c->id][i] = 0;
    }
    c->faith = (unsigned char)util_Random(2);
    c->loyalty = util_RandomF() * 0.5f + 0.25f;
    if (a7 != 0 && a6 == 0) {
      for (i = 0; i < 5; i++)
        c->skills[i] =
            gm_RandomAge(gm_TitleTalents[(unsigned char)c->staffKind].skills[i]);
    } else {
      for (i = 0; i < 5; i++)
        c->skills[i] = gm_RandomAge(gm_JobTalents[c->professionTitle].skills[i]);
    }
    if (type != AICHAR_HUMAN)
      c->titleLevel = gm_JobTalents[c->professionTitle].rank;
    for (i = 0; i < 8; i++)
      c->relatives[i] = -1;
    c->relatives[2] = a3;
    c->familyGeneration = 1;
    if (p2 != 0) {
      c->familyGeneration = p2->familyGeneration + 1;
      for (k = 3; k < 8; k++) {
        if (p2->relatives[k] == -1) {
          p2->relatives[k] = c->netId;
          break;
        }
      }
    }
    if (type != AICHAR_HUMAN && type != 5) {
      if (type >= 10)
        c->familyId = 0x7fff;
      else
        c->familyId = (unsigned short)ai_Ids.nextFamilyId++;
    } else {
      if (ai_Ids.nextPlayerRecord >= AI_PLAYER_RECORDS)
        return 0xffff;
      c->familyId = (unsigned short)ai_Ids.nextPlayerRecord | AI_PLAYER_RECORD;
      rec = gm_PlayerRecord(c);
      if (rec != 0) {
        gm_PlayerViews[rec - gm_PlayerRecords].camAngle = -1.0f;
        rec->familyId = c->familyId;
      }
      if (type == AICHAR_COMPUTER) {
        /* the first cart texture set AI_CREST_PICTURE .. + AI_CRESTS - 1 no character uses */
        for (v = AI_CREST_PICTURE; v < AI_CREST_PICTURE + AI_CRESTS; v++) {
          n = 0;
          for (i = 0; i < AI_MAX_CHARS; i++) {
            if (ai_Chars[i].crestPicture == v) {
              n = 1;
              break;
            }
          }
          if (n == 0) {
            c->crestPicture = v;
            break;
          }
        }
      }
      ai_Ids.nextPlayerRecord++;
    }
    c->vitality = 1000.0f;
    c->vitalityLoss = util_RandomSq() * 7.0f + 30.0f;
    c->adultAge = 12.0f;
    c->birthVitality =
        util_Random((int)(c->vitality * 0.2)) + c->vitality * 0.33f - c->vitality * 0.1f;
    c->adultVitality = c->vitality;
    strncpy(c->familyName, txt_Ptrs[TXT_NACHNAMEN_DEUTSCH + util_Random(0x95)],
            0xf);
  }
  if (c->sex == 0)
    strncpy(c->firstName, txt_Ptrs[TXT_MAENNERNAMEN_DEUTSCH + util_Random(0xbf)],
            0xf);
  else
    strncpy(c->firstName, txt_Ptrs[TXT_FRAUENNAMEN_DEUTSCH + util_Random(0x70)],
            0xf);
  a = (float)c->age;
  if (a > c->adultAge) {
    l = c->vitality;
    life = c->vitalityLoss;
    for (n = (int)(a - c->adultAge); n > 0; n--) {
      float d = life / l;
      l = l - life + d;
    }
    if (!(l > 1.0f))
      l = 1.0f;
    c->vitality = l;
  }
  gm_ChooseHeadIcon(c);
  memset(&c->workSet, 0, sizeof(c->workSet));
  ai_ResetJob(c);
  if (c->kind == AICHAR_CITIZEN || c->kind == AICHAR_FOUNDER || c->kind == AICHAR_MASTER || c->kind == AICHAR_NEW_APPLICANT)
    c->skills[2 + util_Random(3)] += 0x2a;
  sprintf(buf, "----->PlayerID= %i PlayerName= %s", ai_Ids.nextObjectId, c->firstName);
  return (unsigned short)idx;
}
/* 0x5085b0, a / the divisor of the town slot k, rounded */

int gm_ConvertMoney(int a, unsigned char k) {
  return (int)((double)a / gm_CurrencyRates[PLW54(k) - GM_CURRENCY_FIRST] + 0.5);
}
/* 0x5085f0, a * the factor of the town slot k */

int gm_PlayerFactor(int a, unsigned char k) {
  return gm_CurrencyRates[PLW54(k) - GM_CURRENCY_FIRST] * a;
}
/* 0x508620, the amount a scaled by the rate of the currency object i (gm_CurrencyRates; a
   town slot's currency is the Waehrung object's prototype id at its +0x54) */

int gm_CurrencyFactor(int a, int i) { return gm_CurrencyRates[i - GM_CURRENCY_FIRST] * a; }
/* 0x508640, the amount a divided by the rate of the currency object i (the inverse of gm_CurrencyFactor) */

int gm_CurrencyDivide(int a, int i) { return a / gm_CurrencyRates[i - GM_CURRENCY_FIRST]; }
/* 0x508660, the sum of the amounts of the objects of the list (prototype kind 9, group 1) whose prototype word is
   the currency object the town slot p carries at +0x54 */

int gm_SumSlotAmounts(void *list, unsigned char p) {
  int s;
  AIOBJ *o;

  s = 0;
  o = gm_Query(list, 1, 4, 9);
  if (o) {
    do {
      if (PLW54(p) == o->proto)
        s += o->count;
      o = gm_QueryNext();
    } while (o);
  }
  return s;
}
/* 0x5086b0, the value of the goods n: the two base values of the building type that makes it (gm_GoodBld; its
   staffWage) times 896 / 720, times its production time per unit of a run
   (workTime / batch) */

float gm_ObjectValue(int n) {
  float f;
  int i;
  const unsigned char *t;

  f = 0.0f;
  i = 0;
  t = ai_BldProtos[gm_GoodBld[n]].staffWage;
  for (; i < 2; i++)
    f += t[i] * 896.0f * 0.0013888888888888887;
  return f * (&ai_ObjProtos[n])->workTime / (&ai_ObjProtos[n])->batch;
}
/* 0x508740, the wage of a job (a) or title (b) of the building kind k for the character c, reduced for the kinds 6 / 7 */

float gm_JobWage(AICHAR *c, int k, int a, int b) {
  float f;
  const AIBLDPROTO *p;

  f = 0.0f;
  p = &ai_BldProtos[k];
  if (a != -1)
    f = p->jobWage[a] * 0x380;
  else if (b != -1)
    f = p->staffWage[b] * 0x380;
  if (ai_IsHuman(c))
    f = (1.0 - (2 - ai_Difficulty) * 0.25) * f;
  return f;
}
/* 0x5087f0, the price of n pieces of the goods item. The original cached it in the prototype on the first call (the
   file's price, else computed); the port's: every price is computed at load (gm_ComputePrices), so none depends on
   which machine asked for which first */

float gm_ItemPrice(int item, unsigned char n) {
  const AIOBJPRICE *p = &ai_ObjPrices[item];
  float f;

  if (p->form == AI_PRICE_PER_32) {
    f = (float)(p->per32 << 5) * n * 0.01f;
    if (ai_ObjProtos[item].cls == 3)
      f *= 1.5f;
    return f;
  }
  if (p->form == AI_PRICE_FLAT)
    return p->value * 2.2f;
  f = n * p->value * 0.01f;
  return f * 2.2f;
}

/* the price of 100 pieces of item as gm_ItemPrice gives it, its record made first: the file's price of 100 pieces /
   32, else the base value (4.0 without a building type that makes it, else the two staff wages of its type, as
   gm_ObjectValue) times half its production time per unit (workTime / batch), plus the prices of the goods it is made
   of (in[], up to 4, each need[] / batch of them); the kind 0x17's is the base value's alone. A price below 1 / 32 of
   100 pieces stays the value's */
static float gm_PriceAtLoad(int item, unsigned char *done) {
  const AIOBJPROTO *g = &ai_ObjProtos[item];
  AIOBJPRICE *p = &ai_ObjPrices[item];
  float s, f, rate;
  int i;
  const unsigned char *t;

  if (!done[item]) {
    done[item] = 1;
    p->form = AI_PRICE_PER_32;
    p->per32 = g->basePrice;
    if (p->per32 == 0) {
      rate = (float)g->workTime / ((g->batch == 0) + g->batch);
      t = ai_BldProtos[gm_GoodBld[item]].staffWage;
      if (gm_GoodBld[item] != 0) {
        f = 0.0f;
        for (i = 0; i < 2; i++)
          f += t[i] * 896.0f * 0.0013888888888888887;
      } else
        f = 4.0f;
      s = rate * (f * 0.5);
      if (g->type == 0x17) {
        p->form = AI_PRICE_FLAT;
        p->value = s;
      } else {
        /* @original took the parts' price for the caller's n, so that the cached price followed the n of the first
           call: the port's parts are priced per 100 pieces, as the cache held them */
        for (i = 0; i < 4 && g->in[i] != 0; i++)
          if (g->in[i] != 0xffff)
            s = gm_PriceAtLoad(g->in[i], done) * g->need[i] / g->batch + s;
        p->per32 = (int)(s * 0.06875f);
        if (p->per32 == 0) {
          p->form = AI_PRICE_SMALL;
          p->value = s;
        }
      }
    }
  }
  return gm_ItemPrice(item, 100);
}

const char *gm_UpperName(const char *name) {
  static char up[0x20];

  strncpy(up, name, sizeof(up) - 1);
  return strupr(up);
}

void gm_ComputePrices(void) {
  unsigned char done[AI_OBJECT_TYPES];
  int i;

  memset(done, 0, sizeof(done));
  for (i = 0; i < AI_OBJECT_TYPES; i++)
    gm_PriceAtLoad(i, done);
}
/* 0x5089c0, the price of the goods id for the town slot p: the stored price of its stock record (GMSTOCK.price)
   or the base price (gm_ItemPrice at 100) when the block has no record for it */

float gm_GoodsPrice(unsigned id, unsigned char p) {
  int i;
  GMSTOCK *r;

  i = 0;
  r = gm_Markets[p].goods;
  do {
    if (r->item == id)
      return gm_Markets[p].goods[i].price;
    i++;
    r++;
  } while (i < 0x55);
  return gm_ItemPrice(id, 100);
}
/* 0x508a20, the price factor of the character c's negotiating skill: 1.0 up to the first grade (42, "Grausig"),
   above it 1 + skill / 1008, 1.25 at the top (252). ai_TransportWindow sells for the price times it and buys for the
   price over it, both 1 in 4 times ("Verhandlungsgeschick", TXT_M_HANDEL_TRANSPORT_MB_BONUS) */

float gm_NegotiationFactor(int c) {
  float f;
  AICHAR *ch;

  ch = &ai_Chars[c];
  if (ch == 0)
    return 1.0f;
  f = ch->skills[AI_SKILL_NEGOTIATION];
  if (f <= 42.0f)
    return 1.0f;
  return f * 0.000992063492063492 + 1.0;
}
/* 0x508a80, formats the amount v (converted for the town slot k, gm_ConvertMoney) into out with the unit char 0x11:
   "%i" below 1000, else with a '.' between every three digits, "0" for zero, a '-' in front of a negative one */

void gm_FormatAmount(int v, unsigned char k, char *out) {
  int n, i, j, e;
  char a[0x40], b[0x80];
  char *q;

  n = gm_ConvertMoney(abs(v), k);
  if (v < 0) {
    if (n != 0) {
      if (n >= 1000) {
        itoa(n, a, 10);
        j = -1;
        /* the digits and their dots; @original the parenthesized quotient: VC6 then loads it (fild)
           after the second strlen, as the original does (without the parentheses before it) */
        e = ((strlen(a) - 1) / 3.0f) + strlen(a);
        i = strlen(a); /* from the terminator on */
        if (i >= 0) {
          q = b + e;
          do {
            *q-- = a[i];
            if (i != 0 && j > 0 && (j + 1) % 3 == 0)
              *q-- = '.';
            j++;
          } while (--i >= 0);
        }
        b[e] = 0;
        sprintf(out, "-%s%c", b, 0x11);
        return;
      }
      sprintf(out, "-%i%c", n, 0x11);
      return;
    }
  } else {
    if (n >= 1000) {
      itoa(n, a, 10);
      j = -1;
      e = ((strlen(a) - 1) / 3.0f) + strlen(a);
      i = strlen(a); /* from the terminator on */
      if (i >= 0) {
        q = b + e;
        do {
          *q-- = a[i];
          if (i != 0 && j > 0 && (j + 1) % 3 == 0)
            *q-- = '.';
          j++;
        } while (--i >= 0);
      }
      b[e] = 0;
      sprintf(out, "%s%c", b, 0x11);
      return;
    }
    if (n != 0) {
      sprintf(out, "%i%c", n, 0x11);
      return;
    }
  }
  sprintf(out, "0%c", 0x11);
}
/* 0x508cc0, the goods a building b (of the type b[0]) lists after the goods *proto in the goods words of its type
   record (+0x23, the low 15 bits; +0x22 of them searched, 0x40 at most): counts the following ones up to a 0 word or
   one of type 2 / 6 (type 0x21 not counted) and stores their ids at out[1 ..] (out may be 0); 0 when *proto is not
   listed */
int gm_ListObjectsAfter(AIBLD *b, AIOBJ *proto, int *out) {
  const AIBLDPROTO *bt;
  const AIOBJPROTO *g;
  int n, i;
  unsigned id;

  n = 0;
  bt = &ai_BldProtos[b->type];
  for (i = 0; i < bt->objCount; i++)
    if ((unsigned short)(bt->treeObjects[i] & 0x7fff) == proto->proto)
      break;
  if (i >= bt->objCount)
    return 0;
  for (i++; i < 0x40; i++) {
    if (bt->treeObjects[i] == 0)
      break;
    id = bt->treeObjects[i] & 0x7fff;
    g = (&ai_ObjProtos[id]);
    if (g->type == 2 || g->type == 6)
      break;
    if (g->type != 0x21)
      n++;
    if (out != 0)
      out[n] = id;
  }
  return n;
}
/* 0x508d70, the building's condition (AIBLD.condition) */

int gm_BuildingCondition(const AIBLD *b) { return b->condition; }
/* 0x508d80, the income / cost summary of the building b for the owner id into out (0x15 ints, cleared first):
   the wages of the characters working there per job (out[6 + j]) and title (out[4 + t], a worker of neither
   takes the title 0 wage), each scaled by the building's wage rate in percent, or for a kind 0x1e building with
   an owner its object value (out[6]); out[3] and out[0x10] the costs, out[0x12] the round sum, the income parts
   of the kinds 5 (out[10]), 7 (the goods of the queries 0xe8 / 0xf0 for the own player, out[0xc] / out[0xf], and
   out[0xd] / out[0xe]) and 0x16 (out[0x13]), out[0x11] the income, out[0x14] income - costs; nothing but zeros
   when id is not the owner. Returns 0 when costs and income are both zero, else 1 */

int gm_BuildingBalance(const AIBLD *b, unsigned id, int *out) {
  const AIBLD *bld;
  const AIBLDPROTO *kind;
  AICHAR *own;
  AICHAR *c;
  int i, j, cost, income, wage, found, sum;
  unsigned char staff;
  AIOBJ *o;

  bld = b;
  sum = 0;
  cost = 0;
  income = 0;
  for (i = 0; i < 0x15; i++)
    out[i] = 0;
  kind = &ai_BldProtos[bld->type];
  if (id == bld->owner) {
    own = &ai_Chars[id];
    if (kind->kind == 0x1e) {
      if (ahm_OwnerChar(b) != 0) {
        out[6] = ahm_ObjectValue(b);
        sum = out[6];
      }
    } else {
      for (i = 0; i < 0x300; i++) {
        c = &ai_Chars[i];
        if (ai_BuildingOf(c->workplace) != bld)
          continue;
        found = 0;
        for (j = 0; j < 6; j++) {
          if (kind->jobs[j] != 0 && kind->jobs[j] == c->professionTitle &&
              c->kind != AICHAR_UNDEAD) {
            wage = (int)(gm_JobWage(own, bld->type, j, -1) *
                         (bld->wageRate * 0.01));
            found = 1;
            out[6 + j] += wage;
            sum += wage;
          }
        }
        for (j = 0; j < 2; j++) {
          staff = j == 0 ? kind->journeymanKind : kind->apprenticeKind;
          if (staff != 0 && staff == (unsigned char)c->staffKind && c->kind != AICHAR_UNDEAD) {
            wage = (int)(gm_JobWage(own, bld->type, -1, j) *
                         (bld->wageRate * 0.01));
            found = 1;
            out[4 + j] += wage;
            sum += wage;
          }
        }
        if (!found && c->kind != AICHAR_UNDEAD) {
          wage =
              (int)(gm_JobWage(own, bld->type, -1, 0) * (bld->wageRate * 0.01));
          out[4] += wage;
          sum += wage;
        }
      }
    }
    out[3] = sum;
    out[0x12] = bld->roundIncome;
    cost = sum;
    if (kind->kind == 5) {
      out[10] = bld->roundInterest;
      income = bld->roundInterest;
    }
    if (kind->kind == 7) {
      o = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SPENDENKAESTCHEN);
      if (o) {
        out[0xc] += gm_SumListAmounts(AI_OBJ_LINKS(o)->list, ai_TownSlot);
        income += out[0xc];
      }
      o = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_KIRCHE_ALTARRAUM);
      if (o) {
        out[0xf] += gm_SumListAmounts(AI_OBJ_LINKS(o)->list, ai_TownSlot);
        income += out[0xf];
      }
      out[0xd] += bld->earnings;
      out[0xe] += bld->daySum;
      income += out[0xd] + out[0xe];
    } else if (kind->kind == 0x16) {
      income += bld->lastTakings;
      out[0x13] = bld->lastTakings;
    }
  }
  out[0x10] = cost;
  out[0x11] = income;
  out[0x14] = income - cost;
  if (cost == 0 && income == 0)
    return 0;
  return 1;
}
/* 0x509060, up to three carts of the building b: the instance table's objects of the goods kind 0x1d whose cartBld (+0x1c) is the building's id; returns the count and stores the objects in out */

int gm_BuildingCarts(AIBLD *b, AIOBJ **out) {
  int n;
  AIOBJ *o;

  n = 0;
  o = gm_Query(0, 2, 7, 4, 0x1d);
  while (o && n < 3) {
    if (o->cart.buildingId == b->id) {
      if (out)
        out[n] = o;
      n++;
    }
    o = gm_QueryNext();
  }
  return n;
}
/* 0x5090b0, the rank byte (+0x247) of the building b's kind record. The original switches on the kind's class
   (the record's first byte) into case bodies listed by their first class, 2, 4 / 0xb .. 0xd / 0x10 / 0x13, 5 / 7
   and the default, that all return the same byte (VC6 cross-jumps the equal bodies into two: 2 / 5 / 7 and the
   rest) */

int gm_BuildingRank(AIBLD *b) {
  const AIBLDPROTO *bt;

  bt = &ai_BldProtos[b->type];
  switch (bt->kind) {
  case gt_WOHNUNG:
    return bt->level;
  case gt_DIEBESGILDE:
  case gt_WALDSTUECK:
  case gt_STEINBRUCH:
  case gt_MINE:
  case gt_RAEUBERLAGER:
  case gt_STADTWACHE:
    return bt->level;
  case gt_GELDLEIHE:
  case gt_KIRCHE:
    return bt->level;
  default:
    return bt->level;
  }
}
/* 0x509120, 1 when the rank of the building c (gm_BuildingRank) fits the limit that the kind rank of the
   building b (+0x247) sets: 1 allows c's rank below 2, 2 below 3, 3 up to 7, anything else only 0; the
   gate of the burglary window (ai_BurglaryWindow on the player's building) */

int gm_BuildingRankGate(AIBLD *b, AIBLD *c) {
  const AIBLDPROTO *p;
  int r, lim;

  lim = 0;
  p = &ai_BldProtos[b->type];
  r = gm_BuildingRank(c);
  if (p->level == 1)
    lim = 1;
  else if (p->level == 2)
    lim = 2;
  else if (p->level == 3)
    lim = 7;
  return lim >= r;
}
/* 0x5091a0, two values of the building b: out[0] a share of its owner's worth (gm_GetWorth, capped at 2048000:
   7 % for a kind of class 2, else 3 %, not below 0), out[1] the price of the goods its stall object (prototype 0x2a)
   holds, each goods counted at 30 % of its amount (at least 1) times gm_ItemPrice of 100 pieces. Returns 0 */

int gm_BuildingValues(AIBLD *b, int *out) {
  AIBLD *bld;
  const AIBLDPROTO *kind;
  AIOBJ *stall, *o;
  float f, tot;
  int n;

  bld = b;
  f = 0.0f;
  kind = &ai_BldProtos[bld->type];
  if (bld->owner != 0xffff) {
    f = gm_GetWorth(bld->owner);
    if (2048000.0f < f)
      f = 2048000.0f;
  }
  if (kind->kind == 2)
    f *= 0.07f;
  else
    f *= 0.03f;
  if (0.0f > f)
    f = 0.0f;
  out[0] = (int)f;
  tot = 0.0f;
  stall = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE);
  if (stall) {
    o = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5);
    while (o) {
      n = (int)(gm_ListAmount(stall, o) * 0.3);
      if (n < 1)
        n = 1;
      tot = gm_ItemPrice(o->proto, 100) * n + tot;
      o = gm_QueryNext();
    }
  }
  out[1] = (int)tot;
  return 0;
}

/* 0x509300, in the building's object words (+0x23) the objects with the class byte (+0x1a3) k that exist in the building's list: the sum of their bytes at +0x1e3; with flag the sum is scaled by the factor of 0x508d70 (0.01) */
/* 0x5092e0, the skill k of the building b: of the kind record's 0x40 object slots (+0x23, prototype ids, bit 15
   a flag) those whose skill byte (+0x1a3) is k and whose object the building holds add their value (+0x1e3);
   with flag the sum is scaled by the building's condition in percent (rounded) */
int gm_BuildingSkill(const AIBLD *b, unsigned k, int flag) {
  const AIBLDPROTO *kind;
  int i, s, proto;
  const unsigned short *slot;

  s = 0;
  kind = &ai_BldProtos[b->type];
  i = 0;
  slot = kind->treeObjects;
  do {
    proto = *slot & 0x7fff;
    if (proto != 0 && kind->treeSkill[i] == k) {
      if (gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, proto))
        s += kind->treeSkillValue[i];
    }
    i++;
    slot++;
  } while (i < 0x40);
  if (flag)
    return (int)(s * (gm_BuildingCondition(b) * 0.01) + 0.5);
  return s;
}
/* 0x5093a0, the sum over the building kind `kind` alone (the same as gm_BuildingSkill's, without the query for
   the instance): of the kind record's 0x40 object slots (+0x23) those whose skill byte (+0x1a3) is k add
   their value (+0x1e3) */

int gm_BuildingKindSkill(int kind, unsigned k) {
  const AIBLDPROTO *p;
  int i, s;
  const unsigned short *slot;

  i = 0;
  p = &ai_BldProtos[kind];
  s = 0;
  slot = p->treeObjects;
  do {
    if ((*slot & 0x7fff) != 0 && p->treeSkill[s] == k)
      i += p->treeSkillValue[s];
    s++;
    slot++;
  } while (s < 0x40);
  return i;
}

/* 0x509400, the working minutes from the clock a to the clock b for the building bld (0: none): the working day
   runs from the season's start to its end hour (gm_DayStartHours / gm_DayEndHours), so a day's clock is clamped
   into it; the rest of a's day, the whole working days between, and b's day up to its clock. The full minutes
   (gm_MinutesBetween) with the game flag bit 7 set or for a building of class 0x1d; 0 when b is before a. x and y
   hold a clock's minutes first and are then clamped into the working day in place */
int gm_WorkMinutesBetween(AITIME *a, AITIME *b, AIBLD *bld) {
  float lo, hi;
  int season, acc, x, y, day, end;
  AITIME t;

  season = gm_ClockSeason(a);
  lo = gm_DayStartHours[season];
  hi = gm_DayEndHours[season];
  if (ai_GameFlags & GAME_TUTORIAL)
    return gm_MinutesBetween(a, b);
  if (bld != 0 && ai_BldProtos[bld->type].kind == gt_FRIEDHOF)
    return gm_MinutesBetween(a, b);
  if (gm_CompareTime(a, b) > 0)
    return 0;
  t = *a;
  day = t.year;
  end = b->year;
  if (day < end) {
    x = t.hour * 60 + t.min;
    x = (int)GM_MIN(GM_MAX(lo * 60.0f, x), hi * 60.0f);
    acc = (int)(hi * 60.0f - x);
    t.year = day + 1;
    gm_SetTime(&t, (int)lo, 0, 0);
    day = t.year;
  } else
    acc = 0;
  for (; day < end; day++)
    acc += hi * 60.0f - lo * 60.0f;
  x = b->hour * 60 + b->min;
  x = (int)GM_MIN(GM_MAX(lo * 60.0f, x), hi * 60.0f);
  y = t.hour * 60 + t.min;
  y = (int)GM_MIN(GM_MAX(lo * 60.0f, y), hi * 60.0f);
  return (acc - y) + x;
}
/* 0x5096a0, the working minutes from the clock a to the clock b as gm_WorkMinutesBetween, with the fixed working
   day 6:00 .. 23:00 (360 .. 1380 minutes, 1020 a day); 0 when b is before a. x and y hold a clock's minutes
   first and are then clamped into the working day in place */

int gm_FixedWorkMinutesBetween(AITIME *a, AITIME *b) {
  int acc, x, y, day, end;
  AITIME t;

  if (gm_CompareTime(a, b) > 0)
    return 0;
  t = *a;
  day = t.year;
  end = b->year;
  if (day < end) {
    x = t.hour * 60 + t.min;
    x = (int)GM_MIN(GM_MAX(360.0f, x), 1380.0f);
    acc = (int)(1380.0f - x);
    t.year = day + 1;
    gm_SetTime(&t, 6, 0, 0);
    day = t.year;
  } else
    acc = 0;
  for (; day < end; day++)
    acc += 1020.0f;
  x = b->hour * 60 + b->min;
  x = (int)GM_MIN(GM_MAX(360.0f, x), 1380.0f);
  y = t.hour * 60 + t.min;
  y = (int)GM_MIN(GM_MAX(360.0f, y), 1380.0f);
  return (acc - y) + x;
}
/* 0x5098a0, the goods list of the building b (ai.h AIGOODSLIST): out (0x2e ints) is cleared, then gets the capacity
   (out[0]), the number of entries (out[1]), per entry its stock (out[2 + n], gm_ListStock), the goods id (the words
   from out[0x12]) and its amount (out[0x1a + n], gm_ListAmount); out[0x2d] the store object. The store is the
   building's object 0x2a, else 0x116 (the market). kind 0: the goods that are not of the types 0x17 / 0x25, the
   capacity its cap[1] (of a market the larger of both caps); else those goods, the capacity its cap[0], and nothing
   for a market. Every goods of a market counts. 0 when the building has no object 0xfd or no store */

int gm_BuildingGoodsList(const AIBLD *bld, AIGOODSLIST *out, int kind) {
  AIOBJ *store, *o;
  const AIOBJPROTO *g;
  int cap;

  memset(out, 0, sizeof(*out));
  if (gm_Query(AI_BLD_OBJECTS(bld), 1, 0, ob_AUSSEN_RAUM) == 0)
    return 0;
  store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE);
  if (store == 0 && (store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN)) == 0)
    return 0;
  if (kind != 0) {
    if (store->proto == ob_LAGERFLAECHE_ALLGEMEIN)
      return 0;
    out->capacity = store->capacity[0];
  } else {
    cap = store->capacity[1];
    out->capacity = cap;
    if (store->proto == ob_LAGERFLAECHE_ALLGEMEIN)
      out->capacity = GM_MAX(cap, (int)store->capacity[0]);
  }
  o = gm_Query(AI_OBJ_LINKS(store)->list, 1, 5);
  while (o) {
    g = (&ai_ObjProtos[o->proto]);
    if (((g->type == 0x17 || g->type == 0x25) && kind != 0) ||
        ((g->type != 0x17 && g->type != 0x25) && kind == 0) ||
        store->proto == ob_LAGERFLAECHE_ALLGEMEIN) {
      out->amount[out->count] = gm_ListAmount(store, o);
      out->limit[out->count] = gm_ListStock(store, o->proto);
      out->item[out->count] = o->proto;
      out->count++;
    }
    o = gm_QueryNext();
  }
  out->store = store;
  return 1;
}
/* 0x5099e0, the goods list of the building b as gm_BuildingGoodsList (the same out record, store, capacity and
   market rules), with another goods filter: kind != 0 lists only the goods of type 0x17, kind 0 all others, and a
   market gets no exception (f3snd.c uses it for the building classes 0x1e .. 0x20) */

int gm_BuildingGoodsList17(const AIBLD *b, AIGOODSLIST *out, int kind) {
  const AIBLD *bld;
  AIOBJ *store, *o;
  const AIOBJPROTO *g;
  int cap;

  bld = b;
  memset(out, 0, sizeof(*out));
  if (gm_Query(AI_BLD_OBJECTS(bld), 1, 0, ob_AUSSEN_RAUM) == 0)
    return 0;
  store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE);
  if (store == 0 && (store = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE_ALLGEMEIN)) == 0)
    return 0;
  if (kind != 0) {
    if (store->proto == ob_LAGERFLAECHE_ALLGEMEIN)
      return 0;
    out->capacity = store->capacity[0];
  } else {
    cap = store->capacity[1];
    out->capacity = cap;
    if (store->proto == ob_LAGERFLAECHE_ALLGEMEIN)
      out->capacity = GM_MAX(cap, (int)store->capacity[0]);
  }
  o = gm_Query(AI_OBJ_LINKS(store)->list, 1, 5);
  while (o) {
    g = (&ai_ObjProtos[o->proto]);
    if ((g->type == 0x17 && kind != 0) || (g->type != 0x17 && kind == 0)) {
      out->amount[out->count] = gm_ListAmount(store, o);
      out->limit[out->count] = gm_ListStock(store, o->proto);
      out->item[out->count] = o->proto;
      out->count++;
    }
    o = gm_QueryNext();
  }
  out->store = store;
  return 1;
}
/* 0x509b10, the value of the building b at the condition (percent): its type's base value x 0xf00 plus the price (gm_ItemPrice) of its equipment: each object of the type's list of the kinds 2 / 6 that the building holds, and the objects listed after it (up to the next kind 2 / 6) held inside that one; the sum times condition / 100 */

int gm_EquipmentValue(const AIBLD *b, int condition) {
  char k, found;
  int i;
  unsigned id;
  AIOBJ *holder, *o;
  const unsigned short *w;
  const AIBLDPROTO *t;
  const AIOBJPROTO *g;
  int value;

  holder = 0;
  found = 0;
  t = &ai_BldProtos[b->type];
  value = t->baseValue * 0xf00;
  i = 0;
  w = &t->treeObjects[1];
  do {
    if (w[-1] == 0)
      break;
    id = w[-1] & 0x7fff;
    g = (&ai_ObjProtos[id]);
    if (!found) {
      if (g->type == 2 || g->type == 6) {
        holder = gm_Query(AI_BLD_OBJECTS(b), 1, 0, id);
        if (holder != 0) {
          value += gm_ItemPrice(holder->proto, holder->fill);
          if (i < 0x3f && (k = (&ai_ObjProtos[*w & 0x7fff])->type) != 2 && k != 6)
            found = 1;
        }
      }
    } else if (holder != 0) {
      o = gm_Query(AI_OBJ_LINKS(holder)->list, 1, 0, id);
      if (o != 0)
        value += gm_ItemPrice(o->proto, o->fill);
      if (i < 0x3f && ((k = (&ai_ObjProtos[*w & 0x7fff])->type) == 2 || k == 6))
        found = 0;
    }
    i++;
    w++;
  } while (i < 0x40);
  return (int)(value * (condition * 0.01f));
}
/* 0x509c80, the worth of the building b's owner: the owning character's cash (gm_CharCash) when it is a person (kind below 10), plus with flag the prices (gm_GoodsPrice for the own player) of the goods in the building's stall (its first object 0x2a) */

int gm_OwnerWorth(AIBLD *b, int flag) {
  AIBLD *bld = b;
  unsigned short id;
  int v;
  AIOBJ *stall, *o;

  v = 0;
  id = bld->owner;
  if (id != 0xffff && ai_Chars[id].kind < AICHAR_FIRST_SPECIAL)
    v = gm_CharCash(&ai_Chars[id]);
  if (flag != 0 && (stall = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LAGERFLAECHE)) != 0) {
    o = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5);
    while (o != 0) {
      v += gm_GoodsPrice(o->proto, ai_TownSlot);
      o = gm_QueryNext();
    }
  }
  return v;
}
/* 0x509d30, the value of a new building of the kind: its type's base value x 0xf00 plus the price (gm_ItemPrice, 100) of each object of the type's list that is flagged (bit 15); the first argument is the goods' type byte, as the original passes it */

int gm_BuildingKindValue(int kind) {
  unsigned short w;
  const unsigned short *p;
  int i;
  const AIBLDPROTO *t;
  const AIOBJPROTO *g;
  int value;

  t = &ai_BldProtos[kind];
  value = t->baseValue * 0xf00;
  p = t->treeObjects;
  i = 0;
  do {
    w = *p;
    if (w == 0)
      break;
    g = (&ai_ObjProtos[w & 0x7fff]);
    if (w & 0x8000)
      value += gm_ItemPrice((unsigned char)g->type, 100);
    i++;
    p++;
  } while (i < 0x40);
  return value;
}
/* 0x509dc0, the cost of a new building of the kind for the character c (a record pointer as int): its value (gm_BuildingKindValue) times 0.8 + 0.1 per step the decision 6 (gv_GetTableRecord) lies below 4, and times 0.85 for a character whose +0x166 kind is 0xe */

int gm_BuildingKindCost(const AICHAR *c, int kind) {
  AIDEC rec;
  int v;
  float f;

  v = gm_BuildingKindValue(kind);
  f = 0.85f;
  if (c->officeKind != 0xe)
    f = 1.0f;
  gv_GetTableRecord(6, &rec);
  return (int)(((4 - rec.cur) * 0.1f + 0.8f) * v * f);
}
/* 0x509e30, the sum of the amounts of the objects in the list (prototype kind 9, group 1) */

int gm_SumListAmounts(void *list, unsigned char p) {
  int s;
  AIOBJ *o;

  (void)p;
  s = 0;
  o = gm_Query(list, 1, 4, 9);
  while (o) {
    s += o->count;
    o = gm_QueryNext();
  }
  return s;
}

/* unlinked: gm_SumListAmounts without the player it does not read; LINK folds it (/OPT:ICF) into gm_SumListAmounts,
   0x509e30 (the same code), where the original's one-push calls of he_AllocBuildingSale, ai_WineCellarWindow and
   ai_MoneyExchangeWindow point (add esp, 4) */
int gm_SumListMoney(void *list) {
  int s;
  AIOBJ *o;

  s = 0;
  o = gm_Query(list, 1, 4, 9);
  while (o) {
    s += o->count;
    o = gm_QueryNext();
  }
  return s;
}
/* 0x509e60, the character c's cash: the count of its objects of the home town's currency (moneyGood) */

int gm_CharCash(const AICHAR *c) {
  int s;
  AIOBJ *o;

  s = 0;
  o = gm_Query(AI_CHAR_OBJECTS(c), 1, 0, PLW54(ai_TownSlot));
  while (o) {
    s += o->count;
    o = gm_QueryNext();
  }
  return s;
}
/* 0x509eb0, the character c's money: the sum of the amounts (count +0x0e) of its inventory's objects of the prototype kind 9 */

int gm_CharSumAmounts(const AICHAR *c) {
  int s;
  AIOBJ *o;

  s = 0;
  o = gm_Query(AI_CHAR_OBJECTS(c), 1, 4, 9);
  while (o) {
    s += o->count;
    o = gm_QueryNext();
  }
  return s;
}
/* 0x509ee0, the amount (count) of the character c's currency: the object of its inventory whose prototype is the city id of the player p (each city has its own money) */

int gm_CharCurrency(const AICHAR *c, signed char p) {
  AIOBJ *o;
  int v;

  v = 0;
  o = gm_Query(AI_CHAR_OBJECTS(c), 1, 0, ai_Towns[p].moneyGood);
  if (o)
    v = o->count;
  return v;
}

/* ---- layout 2026-10-23: the character / building worth helpers 0x509f20 .. 0x50af00 (ROUGH drafts) ---- */

/* 0x509f20, the money of the character record at slot c: the sum of the amounts (count +0x0e) of the inventory's
   objects of the prototype kind 9, the record found by its netId (+0x4) through gm_FindChar; -1 when there is none */

int gm_CharMoney(int c) {
  AICHAR *p;
  int s;
  AIOBJ *o;

  p = gm_FindChar(ai_Chars[c].netId);
  if (p == 0)
    return -1;
  s = 0;
  o = gm_Query(AI_CHAR_OBJECTS(p), 1, 4, 9);
  while (o) {
    s += o->count;
    o = gm_QueryNext();
  }
  return s;
}
/* 0x509f80, the value of the goods in the building b's stall (its first object 0x2a): the sum of their prices (gm_ItemPrice of the prototype and fill) */

int gm_StallValue(AIBLD *b) {
  int v;
  AIOBJ *stall, *o;

  v = 0;
  stall = gm_Query(AI_BLD_OBJECTS((b)), 2, 6, 0, ob_LAGERFLAECHE);
  if (stall) {
    o = gm_Query(AI_OBJ_LINKS(stall)->list, 1, 5);
    while (o) {
      v += gm_ItemPrice(o->proto, o->fill);
      o = gm_QueryNext();
    }
  }
  return v;
}
/* 0x509ff0, the character that owns the object o: the character of its holderId (+0x0a), else the master
   (+0x25) of the building holding it, else 0 (VC6 packs the found character c into o's dead argument slot) */

AICHAR *gm_ObjectOwnerChar(AIOBJ *o) {
  AIBLD *b;
  AICHAR *c;

  gm_FindById(&b, 0, &c, o->belongsTo);
  if (c == 0) {
    if (b != 0 && b->masterId != 0xffff)
      return &ai_Chars[b->masterId];
    c = 0;
  }
  return c;
}
/* 0x50a050, the same with the owner word (+0x27) */

AICHAR *gm_ObjectBuildingOwner(AIOBJ *o) {
  AIBLD *b;
  AICHAR *c;

  gm_FindById(&b, 0, &c, o->belongsTo);
  if (c == 0) {
    if (b != 0 && b->owner != 0xffff)
      return &ai_Chars[b->owner];
    c = 0;
  }
  return c;
}
/* 0x50a0b0, the character number of the owner of the object o: the id (+0x00) of the character holding
   it (holderId +0x0a), else the owner word (+0x27) of the building holding it, else 0xffff */

unsigned short gm_ObjectOwnerNo(AIOBJ *o) {
  AIBLD *b;

  gm_FindById(&b, 0, (AICHAR **)&o, o->belongsTo);
  if (o != 0)
    return o->proto;
  if (b != 0)
    return b->owner;
  return 0xffff;
}
/* 0x50a0f0, the building that holds the object o, through any objects holding it in turn: its holder's id (ownerId) is looked up (gm_FindById) until a building is found; 0 when a character holds it or an id is unknown */

AIBLD *gm_ObjectBuilding(AIOBJ *o) {
  int id;
  AIBLD *bld;
  AIOBJ *holder;
  AICHAR *chr;

  id = o->heldBy;
  while (id != -1) {
    if (gm_FindById(&bld, &holder, &chr, id) == 0)
      break;
    if (bld != 0)
      return bld;
    if (chr != 0)
      break;
    if (holder != 0)
      id = holder->heldBy;
  }
  return 0;
}
/* 0x50a150, collects into out (up to 9) the running credit events (kind 0x23) of the character slot c (their
   charId +0xb0 is its netId), only of the building bld when it is not 0 (their bldId +0xac is its id);
   returns their number. The port's: not an ended one, which the next minute frees (he_c.c he_RunKredit), so that a
   loan paid back leaves the lists when its post arrives, as the original's local free took it from its own list */

int gm_CreditEvents(int c, const AIBLD *bld, HEEVENT **out) {
  int n;
  HEEVENT *ev;

  n = 0;
  ev = he_FindEvent(1, 0, HE_KREDIT);
  while (ev != 0 && n < 9) {
    if (ev->loan.partner == (int)ai_Chars[c].netId && ev->stage >= 0 &&
        (bld == 0 || ev->loan.building == bld->id)) {
      out[n] = ev;
      n++;
    }
    ev = he_NextEvent();
  }
  return n;
}
/* 0x50a1c0, collects into out (up to 9) the events of the kind 0x23 whose building belongs to the owner
   (AIBLD.owner), only of the building b when b is not 0 and of the character slot c when c is not 0xffff; returns
   their number. The port's: not an ended one (gm_CreditEvents) */

int gm_BuildingEvents(unsigned owner, AIBLD *b, int c, HEEVENT **out) {
  int n;
  HEEVENT *ev;
  AIBLD *bl;

  n = 0;
  ev = he_FindEvent(1, n, 0x23);
  while (ev != 0 && n < 9) {
    bl = gm_BuildQuery(1, 1, ev->loan.building);
    if (bl != 0 && bl->owner == owner && ev->stage >= 0 && (b == 0 || b == bl) &&
        (c == 0xffff || (int)ai_Chars[c].netId == ev->loan.partner)) {
      out[n++] = ev;
    }
    ev = he_NextEvent();
  }
  return n;
}
/* 0x50a250, the credit offers of the bank b to the person p: up to cnt offers (amount, term 2 .. 7, interest) written to out; returns 3, or 0 when b has no owner, p or cnt is 0 or the bank already has 9 credits running (gm_BuildingEvents). A player (kind 6) gets the bank's kept offers (AIBLD.credits) while one of them is taken (-1) or within the bank's money (gm_SumSlotAmounts); before day 6 a bank of a computer owner tops its money up to 0.2 of the player's worth (at most 64000, cm_SendMoveGoods). New offers: at most worth (gm_GetWorth) x 0.3 (0.6 / 0.45 for the orders 0xf / 0xb of ord_DispatchOrder) and half the bank's money, each 70 .. 100 % of it (the first 1/4, the second 1/2); the interest lies between 0.7 and 1.5 of the bank's AIBLD.interest by the term, less (liking - 50) / 20 (gm_Liking) for a player or a computer player at a computer bank; a player's offers are kept */

int gm_GetCreditOffers(AIBLD *b, AICHAR *p, unsigned cnt, ORDCREDIT *out) {
  const AIBLD *bank = b;
  const AICHAR *ch = p;
  ORDCREDIT *offers = out;
  int budget, worth, maxAmount, i, all, amount, term, interest;
  unsigned k;
  float f, add, rate, lim;
  HEEVENT *events[9];
  ORDMSG orders;

  all = 0;
  if (p == 0 || b == 0 || bank->owner == 0xffff || cnt == 0)
    return 0;
  budget = gm_SumSlotAmounts(AI_BLD_OBJECTS(bank), ai_TownSlot);
  if (ai_IsLocalPlayer(ch)) {
    if (ai_Clock.year < 6 && !ai_IsHuman(&ai_Chars[bank->owner])) {
      worth = gm_GetWorth(p->id);
      add = worth * 0.2;
      if ((f = (float)budget) < add) {
        add = GM_MIN(add, 64000.0f);
        budget = (int)(f + add);
        cm_SendMoveGoods(bank->id, -1, ai_TownSlot, (int)add);
      }
    }
    for (i = 0; i < 3; i++) {
      if (AI_BLD_VIEW(bank)->credits[i].amount > 0) {
        if (AI_BLD_VIEW(bank)->credits[i].amount < budget) {
          offers[i] = AI_BLD_VIEW(bank)->credits[i];
          all = -1;
        } else {
          all = -1;
          offers[i].amount = -1;
        }
      } else if (AI_BLD_VIEW(bank)->credits[i].amount == -1) {
        all = -1;
        offers[i].amount = -1;
      } else {
        offers[i].amount = -1;
      }
    }
    if (all == -1)
      return 3;
  }
  if (gm_BuildingEvents(bank->owner, 0, 0xffff, events) >= 9)
    return 0;
  memset(out, 0, cnt * sizeof(ORDCREDIT));
  worth = gm_GetWorth(p->id);
  memset(&orders, 0, sizeof(orders));
  rate = 0.3f;
  orders.kind = 1;
  if (ord_DispatchOrder(0xf, p, &orders) & 2)
    rate *= 2.0f;
  else if (ord_DispatchOrder(0xb, p, &orders) & 2)
    rate *= 1.5f;
  lim = worth * rate;
  maxAmount = (int)GM_MIN(lim, budget * 0.5);
  for (k = 0; k < cnt; k++) {
    amount = (int)(((float)(-util_Random(0x1e) * 0.01) + 1.0) *
                   (float)maxAmount); /* 70 .. 100 % */
    if (k == 0)
      amount = (int)(amount * 0.25);
    else if (k == 1)
      amount = (int)(amount * 0.5);
    term = util_Random(6) + 2;
    interest =
        (int)(bank->interest * 0.7 +
              (bank->interest * 1.5 - bank->interest * 0.7) * (term / 6.0f));
    if (!ai_IsHuman(&ai_Chars[bank->owner]) &&
        ai_IsHuman(ch)) {
      interest =
          (int)((float)interest -
                (float)((gm_Liking(p->id, bank->owner, 1) - 50.0f) * 0.01) *
                    5.0f);
    }
    offers[k].interest = interest;
    offers[k].amount = amount;
    offers[k].term = term;
  }
  if (ai_IsLocalPlayer(ch)) {
    for (i = 0; i < 3; i++)
      AI_BLD_VIEW(bank)->credits[i] = offers[i];
  }
  return 3;
}
/* 0x50a640, the worth of the character id: its objects (0x509e60) plus the buildings it owns (query kind 3 of the owner): 0x509b10 and 0x509f80 per building; -1 for a free slot */

int gm_GetWorth(unsigned short id) {
  int v;
  AIBLD *bl;
  AICHAR *c;

  if (id >= 0x300)
    return -1;
  c = &ai_Chars[id];
  if (c->id == 0xffff)
    return -1;
  v = gm_CharCash(c);
  for (bl = gm_BuildQuery(1, 3, id); bl != 0; bl = gm_BuildNext()) {
    v += gm_EquipmentValue(bl, bl->condition);
    v += gm_StallValue(bl);
  }
  return v;
}
/* 0x50a6c0, true when the character p is bankrupt after spending n more: when its money plus n is not above 0,
   the debt is weighed against its worth (0x50a640) less that sum; a player (kinds 6 / 7) whose debt is above 0.07
   of it has its assets liquidated for 0.07 of it (0x5b92e0, news text 0x42c3) and is bankrupt when that raised at
   most half; another character is bankrupt when the debt is above 0.2 of it */

int gm_IsBankrupt(AICHAR *p, int n) {
  AICHAR *c = p;
  char msg[2048];
  float money;
  float rest;
  int share, got;

  money = (float)(gm_CharCash(c) + n);
  if (money > 0.0f)
    return 0;
  rest = (float)gm_GetWorth(c->id) + (-money);
  if (!ai_IsHuman(c)) {
    if (abs((int)money) / rest > 0.2)
      return 1;
    return 0;
  }
  share = (int)(0.07f * rest);
  if (!(abs((int)money) / rest > 0.07))
    return 0;
  txt_Format(msg, TXT_UEBERSCHULDET);
  got = ai_LiquidateAssets(c->netId, c, share, msg);
  he_ShowNews(c->netId, c->netId, msg, 1, 0x5ff, "_NACHRICHTEN_HS_69");
  return got <= share / 2;
}
/* 0x50a810, the first character of the kinds 6 / 7 / 1 / 2 with a job (professionTitle) whose workplace is m; 0
   when none or m is 0 */

struct AICHAR *gm_FindCharacterByMaster(const AIBLD *m) {
  AICHAR *found = 0;
  int i;

  if (m == 0)
    return found;
  for (i = 0; i < 0x300; i++) {
    if (ai_Chars[i].professionTitle != 0 && ai_BuildingOf(ai_Chars[i].workplace) == m &&
        (ai_IsHuman(&ai_Chars[i]) ||
         ai_Chars[i].kind == AICHAR_FOREMAN || ai_Chars[i].kind == AICHAR_MASTER)) {
      found = &ai_Chars[i];
      break;
    }
  }
  return found;
}
/* 0x50a880, sorts the n character ids by their names (0x5143d0, selection by swapping); flag set: leaves them as
   they are */

void gm_SortCharsByName(int n, int *ids, int flag) {
  int i, j, t;
  char a[0x80], b[0x80];

  if (flag != 0)
    return;
  for (i = 0; i < n - 1; i++) {
    for (j = i + 1; j < n; j++) {
      io_CharacterName(ids[i], 1, 1, a);
      io_CharacterName(ids[j], 1, 1, b);
      if (strcmp(a, b) == 1) {
        t = ids[i];
        ids[i] = ids[j];
        ids[j] = t;
      }
    }
  }
}
/* 0x50a970, the payout of level 1 / 2 / 3 on the value v: 5 / 10 / 15 % of v (a positive v clamped to
   32000 .. 256000 first), rounded; 0 for another level. The level is a stall object's byte 0x28; the caller at
   0x5ae6b0 pays the result to the character (reasoned guess: an insurance payout) */

int gm_LevelPayout(int v, int level) {
  int fee = 0;

  if (v > 0.0f) {
    if (v < 32000)
      v = 32000;
    else if (v > 256000)
      v = 256000;
  }
  if (level == 1)
    fee = (int)(v * 0.05f);
  else if (level == 2)
    fee = (int)(v * 0.1f);
  else if (level == 3)
    fee = (int)(v * 0.15f);
  return (int)(fee + 0.5);
}
/* 0x50aa00, the goods list of the cart c: its transport store (the object 0x1dd), in gm_BuildingGoodsList's out record:
   out[0] the store's capacity (slots.first), out[1] the number of entries, per entry its stock (gm_ListStock) at
   out[2 + n], its item at the shorts from out[0x12], its count at out[0x1a + n]; out[0x2a] / [0x2b] the stock and
   count sums, out[0x2c] the goods' value (gm_ItemPrice at 100 times the count), out[0x2d] the store; 0 when c
   holds no store */

int gm_CartGoodsList(AIOBJ *c, AIGOODSLIST *out) {
  AIOBJ *store, *o;

  memset(out, 0, sizeof(*out));
  store = gm_Query(AI_OBJ_LINKS(c)->list, 1, 0, ob_LAGERFLAECHE_TRANSPORT);
  if (store == 0)
    return 0;
  o = gm_Query(AI_OBJ_LINKS(store)->list, 1, 5);
  out->capacity = store->slots.first;
  while (o) {
    out->amount[out->count] = o->count;
    out->limit[out->count] = gm_ListStock(store, o->proto);
    out->stockSum += out->limit[out->count];
    out->amountSum += o->count;
    out->item[out->count] = o->proto;
    out->count++;
    out->value = (int)(gm_ItemPrice(o->proto, 100) * o->count + out->value);
    o = gm_QueryNext();
  }
  out->store = store;
  return 1;
}
/* 0x50aaf0, the amount of the object o in the list object l: minus one for the stall objects 0x2a / 0x116 / 0x1db / 0x1dc (the stall itself) */

int gm_ListAmount(AIOBJ *l, AIOBJ *o) {
  short k;

  k = l->proto;
  if (k != ob_LAGERFLAECHE && k != ob_LAGERFLAECHE_ALLGEMEIN && k != ob_IMPORTLAGER && k != ob_EXPORTLAGER)
    return o->count;
  return o->count - 1;
}
/* 0x50ab20, the amount (0x50aaf0) of the object id in the list of l */

int gm_ListAmountById(AIOBJ *l, int id) {
  AIOBJ *o;

  o = gm_Query(AI_OBJ_LINKS(l)->list, 1, 0, id);
  if (o == 0)
    return 0;
  return gm_ListAmount(l, o);
}
/* 0x50ab50, the stock a list object l holds: (amount + 2) * 5 for the stall 0x1dd, 0x50 for 3, else 0x14 per amount */

int gm_ListStock(AIOBJ *l, int id) {
  (void)id;
  if (l->proto == ob_LAGERFLAECHE_TRANSPORT)
    return (l->count + 2) * 5;
  if (l->count == 3)
    return 0x50;
  return l->count * 0x14;
}
/* 0x50ab80, how many of the goods id the stall object l can still take, at most n: the room left on its stock
   (gm_ListStock less the amount it holds) when it holds the goods already; else none when its places are full,
   counting in a stall 0x2a only the goods of the same group (the goods of the type 0x17 / 0x25 against cap[0], the
   others against cap[1]; in a building of the class 2 only the type 0x17 is that group), in another stall all
   goods against cap[0]; else the stock, at most n */

int gm_FreeCapacity(AIOBJ *s, int id, int n) {
  AIBLD *b;
  AIOBJ *o;
  const AIOBJPROTO *g;
  int cls2, stock, held, cnt, grp;

  b = gm_ObjectBuilding(s);
  if (b == 0)
    return 0;
  cls2 = gm_BuildingClass(b->type) == 2;
  stock = gm_ListStock(s, id);
  o = gm_Query(AI_OBJ_LINKS(s)->list, 1, 0, id);
  if (o != 0) {
    held = gm_ListAmount(s, o);
    if (stock - held > n)
      return n;
    return stock - held;
  }
  g = (&ai_ObjProtos[id]);
  if (cls2)
    grp = g->type == 0x17;
  else
    grp = g->type == 0x17 || g->type == 0x25;
  if (s->proto == ob_LAGERFLAECHE) {
    cnt = 0;
    for (o = gm_Query(AI_OBJ_LINKS(s)->list, 1, 5); o != 0; o = gm_QueryNext()) {
      g = (&ai_ObjProtos[o->proto]);
      if (cls2) {
        if (grp) {
          if (g->type == 0x17)
            cnt++;
        } else if (g->type != 0x17)
          cnt++;
      } else {
        if (grp) {
          if (g->type == 0x17 || g->type == 0x25)
            cnt++;
        } else if (g->type != 0x17 && g->type != 0x25)
          cnt++;
      }
    }
    if (grp) {
      if (cnt >= s->capacity[0])
        return 0;
    } else if (cnt >= s->capacity[1])
      return 0;
  } else {
    cnt = 0;
    for (o = gm_Query(AI_OBJ_LINKS(s)->list, 1, 5); o != 0; o = gm_QueryNext())
      cnt++;
    if (cnt >= s->capacity[0])
      return 0;
  }
  if (stock < n)
    return stock;
  return n;
}
/* 0x50acf0, how many of the goods id the stall object l can still take, at most n, as gm_FreeCapacity without the
   goods groups: the room left on its stock (gm_ListStock less the held object's count) when it holds the goods
   already; else none when its goods fill cap[0], else the stock */

int gm_FreeStallCapacity(AIOBJ *s, int id, int n) {
  AIOBJ *o;
  int stock, cnt;

  stock = gm_ListStock(s, id);
  o = gm_Query(AI_OBJ_LINKS(s)->list, 1, 0, id);
  if (o != 0) {
    if (stock - o->count > n)
      return n;
    return stock - o->count;
  }
  cnt = 0;
  for (o = gm_Query(AI_OBJ_LINKS(s)->list, 1, 5); o != 0; o = gm_QueryNext())
    cnt++;
  if (cnt >= s->capacity[0])
    return 0;
  if (stock < n)
    return stock;
  return n;
}
/* 0x50ad70, how many of the object id the character c may take (n wanted, at most 3 of one kind, at most 5 kinds); only the kinds 8 0xc 0x12 0x19 0x22 0x20 0x27 count (kind 9: n), none of the 0x179 / 0x17a and none that the town forbids (0x4cd9d0) for the kinds 6 / 7 */

int gm_TakeableCount(AICHAR *c, int proto, int n) {
  const AICHAR *ch;
  int found, kinds, v;
  int counted[8] = {8, 0xc, 0x12, 0x19, 0x22, 0x20, 0x27, 0};
  int i;
  const AIOBJPROTO *g;
  AIOBJ *o;
  AIOBJ *w;

  found = 0;
  g = (&ai_ObjProtos[proto]);
  v = 0;
  if (g->type == 9)
    return n;
  for (i = 0; counted[i] != 0; i++)
    if (counted[i] == (unsigned char)g->type) {
      found = 1;
      break;
    }
  ch = c;
  if ((ai_IsHuman(ch) && ai_FindWeaponRecord(proto) != 0) ||
      proto == ob_KOERNERMAHZEIT || proto == ob_DUENNBIER || !found)
    return 0;
  o = gm_Query(AI_CHAR_OBJECTS(ch), 1, 0, proto);
  if (o != 0) {
    ai_FindWeaponRecord(proto);
    if (o->count + n > 3)
      v = 3 - o->count;
    else
      v = n;
  } else {
    kinds = 0;
    w = gm_Query(AI_CHAR_OBJECTS(ch), 1, 5);
    if (w != 0) {
      do {
        if ((&ai_ObjProtos[w->proto])->type != 9)
          kinds++;
        w = gm_QueryNext();
      } while (w != 0);
    }
    if (kinds < 6) {
      v = n > 3 ? 3 : n;
    }
  }
  return v < 0 ? 0 : v;
}
extern int gm_TechTreeTimeVar;
/* ---- layout 2026-10-23: the standing / family helpers 0x50b010 .. 0x50d0b0 (ROUGH drafts) ---- */
extern RTNODE gm_TreeNodes[64];
extern int gm_TechTreeView;
void cm_SendBuildingDestroyed(int a);               /* 0x4c5510 */

/* 0x50af00, collects what the person id carries into cr (cleared first): 0xe units and capacity when the person is the special worker (gm_ListWorkers' last slot) of a building of key 4 = id, then an entry for each used carried-goods record of gm_CarryRecords it owns (count, valueSum minus the values). Returns 0 */
int gm_CollectCarried(int id, GMCARRY *cr) {
  GMCARRYREC *r;
  AIBLD *b;
  int workers[0x26];
  int w, i, j;

  memset(cr, 0, sizeof(GMCARRY));
  b = gm_BuildQuery(1, 4, id);
  while (b != 0) {
    gm_ListWorkers(b, workers);
    w = workers[0x25];
    if (w != 0xffff && w == id) {
      cr->units += 0xe;
      cr->capacity += 0xe;
      break;
    }
    b = gm_BuildNext();
  }
  j = 0;
  for (i = 0; i < 0x100; i++) {
    r = &gm_CarryRecords[i];
    if (r->ref != 0 && r->owner == id) {
      cr->entries[j].ref = r->ref;
      if (r->hasValue != 0)
        cr->entries[j].value = r->value;
      cr->entries[j].spec = r->spec;
      cr->entries[j].data = r->data;
      if (r->hasValue != 0)
        cr->valueSum -= r->value;
      cr->entries[j].rec = r;
      cr->count++;
      j++;
    }
  }
  return 0;
}
/* 0x50b010, the first building of the class n (1 .. 5: the types 0xf, 0x17 .. 0x1a); 0 for 6 / 7 */

AIBLD *gm_FirstBuilding(int n) {
  AIBLD *r;

  r = 0;
  switch (n) {
  case 1:
    r = gm_BuildQuery(1, 5, gt_RATHAUS);
    break;
  case 6:
  case 7:
    return 0;
  case 2:
    r = gm_BuildQuery(1, 5, gt_ZUNFTHAUS_PARFUMEURE);
    break;
  case 3:
    r = gm_BuildQuery(1, 5, gt_ZUNFTHAUS_SCHMIEDE);
    break;
  case 4:
    r = gm_BuildQuery(1, 5, gt_ZUNFTHAUS_STEINMETZ);
    break;
  case 5:
    r = gm_BuildQuery(1, 5, gt_ZUNFTHAUS_TISCHLER);
    break;
  }
  return r;
}
/* 0x50b090, the class number (out) of the building kind k: 1 for 0xf, 2 .. 5 for 0x17 .. 0x1a (returns 1), 6 / 7 / 7 for 7 / 4 / 0x10 (returns 0) */

int gm_ResearchClass(int k, int *out) {
  int r;

  r = 1;
  switch ((unsigned char)ai_BldProtos[k].kind) {
  case gt_RATHAUS:
    *out = 1;
    break;
  case gt_ZUNFTHAUS_PARFUMEURE:
    *out = 2;
    break;
  case gt_ZUNFTHAUS_SCHMIEDE:
    *out = 3;
    break;
  case gt_ZUNFTHAUS_STEINMETZ:
    *out = 4;
    break;
  case gt_ZUNFTHAUS_TISCHLER:
    *out = 5;
    break;
  case gt_KIRCHE:
    *out = 6;
    r = 0;
    break;
  case gt_DIEBESGILDE:
    *out = 7;
    r = 0;
    break;
  case gt_RAEUBERLAGER:
    *out = 7;
    r = 0;
    break;
  default:
    r = 0;
  }
  return r;
}
/* 0x50b170, the rank (1 = best) of the character c by the sum given to the church (plus d) among the living persons (kind below 10); 0 for a c out of range */

int gm_DonationRank(int c, int d) {
  int r, i, s;

  r = 1;
  if (c >= 0 && c < 0x300) {
    s = ai_Chars[c].donated + d;
    for (i = 0; i < 0x300; i++) {
      if (s <= ai_Chars[i].donated && ai_Chars[i].id != 0xffff &&
          ai_Chars[i].kind < AICHAR_FIRST_SPECIAL && i != c)
        r++;
    }
    return r;
  }
  return 0;
}
/* 0x50b1e0, the five characters (in use, kind below 10) who gave the church the most: ids[0 .. 4] (0xffff = none) and their sums sc[0 .. 4], best first */

void gm_DonationTop5(unsigned *ids, int *sc) {
  int i, j;

  for (i = 0; i < 5; i++) {
    ids[i] = 0xffff;
    sc[i] = 0;
  }
  for (i = 0; i < 0x300; i++) {
    if (ai_Chars[i].netId != 0xffffffff && ai_Chars[i].kind < AICHAR_FIRST_SPECIAL &&
        ai_Chars[i].donated > sc[4]) {
      sc[4] = ai_Chars[i].donated;
      ids[4] = ai_Chars[i].id;
      for (j = 3; j > -1; j--) {
        if (ai_Chars[i].donated <= sc[j] || ai_Chars[i].kind >= AICHAR_FIRST_SPECIAL)
          break;
        sc[j + 1] = sc[j];
        ids[j + 1] = ids[j];
        sc[j] = ai_Chars[i].donated;
        ids[j] = ai_Chars[i].id;
      }
    }
  }
}
/* 0x50b290, a chance by liking: 1 when a random number plus 0.15 is below c percent of the viewer's liking of the
   subject (gm_Liking) divided by d */

int gm_LikingChance(int subject, int viewer, int c, int d) {
  float share;

  share = gm_Liking(subject, viewer, 1) * 0.01f;
  if (c * share / d > util_RandomF() + 0.15)
    return 1;
  return 0;
}

/* 0x50b2f0, the generation of the family record p: 0 without parents, else one more than the older parent's (cached in the word at +0xc) */

unsigned gm_TreeNodeRank(int p) {
  int a, b, i, n;

  a = 0;
  b = 0;
  if (gm_TreeNodes[p].rank != 0xffff)
    return gm_TreeNodes[p].rank;
  if (gm_TreeNodes[p].p1 == 0)
    return 0;
  n = gm_CntNodeTree;
  for (i = 0; i < n; i++) {
    if (gm_TreeNodes[p].p1 == gm_TreeNodes[i].id) {
      a = gm_TreeNodeRank(i) + 1;
      break;
    }
  }
  if (gm_TreeNodes[p].p2 == 0)
    return a;
  for (i = 0; i < n; i++) {
    if (gm_TreeNodes[p].p2 == gm_TreeNodes[i].id) {
      b = gm_TreeNodeRank(i) + 1;
      break;
    }
  }
  return a > b ? a : b;
}

extern int f3gmt_TreeRanks;
extern unsigned short gm_aStartRankTree[64];

/* 0x50b3a0, lays out the goods tree of the building bld's type from the item *item on (the entries of its objs list that follow it, up to one of goods type 2 / 6) in the w x h area: the nodes go into gm_TreeNodes (id, the two parents, rank = gm_TreeNodeRank) sorted by rank, the first node of each rank into gm_aStartRankTree; the first rank is spread evenly, each further one under the mean x of its parents (equal x spread apart, neighbours 0x50 apart), the whole scaled back into the width when it leaves it, and the ranks spread over the height (0x60 apart at most). 1 when there is nothing to lay out, else 0 */
int gm_LayoutTree(AIBLD *bld, AIOBJ *item, int w, int h) {
  const AIBLDPROTO *bt;
  int n, cnt, i, j, u, lv, rmax, again;
  int first, step, sum, num, lo, hi, d, m, off;
  float scale;
  const AIOBJPROTO *g;
  RTNODE tmp;

  bt = &ai_BldProtos[bld->type];
  for (n = 0; n < bt->objCount; n++)
    if ((bt->treeObjects[n] & 0x7fff) == item->proto)
      break;
  if (n >= bt->objCount)
    return 1;
  gm_CntNodeTree = 0;
  for (n++; n < bt->objCount; n++) {
    g = (&ai_ObjProtos[bt->treeObjects[n] & 0x7fff]);
    if (g->type == 2 || g->type == 6)
      break;
    gm_TreeNodes[gm_CntNodeTree].id = bt->treeObjects[n] & 0x7fff;
    gm_TreeNodes[gm_CntNodeTree].p1 = bt->treeNeeds[n][0];
    gm_TreeNodes[gm_CntNodeTree].p2 = bt->treeNeeds[n][1];
    gm_TreeNodes[gm_CntNodeTree].rank = 0xffff;
    gm_TreeNodes[gm_CntNodeTree].x = 0;
    gm_TreeNodes[gm_CntNodeTree].y = 0;
    gm_TreeNodes[gm_CntNodeTree].l[0] = -1;
    gm_TreeNodes[gm_CntNodeTree].l[1] = -1;
    gm_TreeNodes[gm_CntNodeTree].l[2] = -1;
    gm_TreeNodes[gm_CntNodeTree].l[3] = -1;
    gm_TreeNodes[gm_CntNodeTree].l[4] = -1;
    gm_TreeNodes[gm_CntNodeTree].flag = 0xff;
    gm_CntNodeTree++;
  }
  cnt = gm_CntNodeTree;
  if (cnt == 0)
    return 1;

  /* the ranks, and the nodes sorted by them */
  rmax = 0;
  for (i = 0; i < cnt; i++) {
    gm_TreeNodes[i].rank = gm_TreeNodeRank(i);
    if (rmax <= gm_TreeNodes[i].rank)
      rmax = gm_TreeNodes[i].rank;
  }
  f3gmt_TreeRanks = rmax + 1;
  do {
    again = 0;
    for (i = 0; i < cnt; i++)
      for (j = i + 1; j < cnt; j++)
        if (gm_TreeNodes[j].rank < gm_TreeNodes[i].rank) {
          tmp = gm_TreeNodes[i];
          gm_TreeNodes[i] = gm_TreeNodes[j];
          gm_TreeNodes[j] = tmp;
          again = 1;
        }
  } while (again);
  lv = 0;
  gm_aStartRankTree[0] = 0;
  for (i = 0; i < cnt; i++) {
    if (gm_TreeNodes[i].rank > lv) {
      lv++;
      gm_aStartRankTree[lv] = i;
    }
  }
  gm_aStartRankTree[f3gmt_TreeRanks] = cnt;

  /* the first rank spread evenly over the width */
  first = gm_aStartRankTree[1];
  step = w / (first * 2);
  for (i = 0; i < first; i++)
    gm_TreeNodes[i].x = (i * 2 + 1) * step - 0x18;

  /* each further rank under the mean of its parents */
  for (lv = 1; lv < f3gmt_TreeRanks; lv++) {
    for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++) {
      sum = 0;
      num = 0;
      for (j = 0; j < gm_aStartRankTree[lv]; j++) {
        if (gm_TreeNodes[j].id == gm_TreeNodes[i].p1) {
          sum += gm_TreeNodes[j].x;
          num++;
        } else if (gm_TreeNodes[j].id == gm_TreeNodes[i].p2) {
          sum += gm_TreeNodes[j].x;
          num++;
        }
      }
      if (num != 0)
        sum /= num;
      gm_TreeNodes[i].x = sum;
    }
    do {
      again = 0;
      for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++)
        for (j = i + 1; j < gm_aStartRankTree[lv + 1]; j++)
          if (gm_TreeNodes[j].x < gm_TreeNodes[i].x) {
            tmp = gm_TreeNodes[i];
            gm_TreeNodes[i] = gm_TreeNodes[j];
            gm_TreeNodes[j] = tmp;
            again = 1;
          }
    } while (again);
    /* nodes on one x are spread around it */
    for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++) {
      for (j = i; j < gm_aStartRankTree[lv + 1]; j++)
        if (gm_TreeNodes[i].x != gm_TreeNodes[j].x)
          break;
      if (j > i + 1) {
        j -= i;
        d = (w / first >> (lv - 1)) - (j * 3 + 3) * 8;
        for (u = 0; u < j; u++)
          gm_TreeNodes[i + u].x += u * d / (j - 1) - (d >> 1);
      }
    }
    /* neighbours at least 0x50 apart */
    for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++)
      for (j = i + 1; j < gm_aStartRankTree[lv + 1]; j++) {
        lo = gm_TreeNodes[i].x;
        hi = gm_TreeNodes[j].x;
        if (hi - lo < 0x50) {
          d = (lo - hi + 0x50) >> 1;
          gm_TreeNodes[i].x = lo - d;
          gm_TreeNodes[j].x += d;
        }
      }
  }

  /* scaled into the width when the tree leaves it */
  lo = w + 1;
  hi = -1;
  for (lv = 0; lv < f3gmt_TreeRanks; lv++)
    for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++) {
      if (lo >= gm_TreeNodes[i].x)
        lo = gm_TreeNodes[i].x;
      if (hi <= gm_TreeNodes[i].x)
        hi = gm_TreeNodes[i].x;
    }
  m = lo - 0x18;
  if (m < 0 || hi + 0x60 >= w) {
    scale = (float)w / (hi - lo + 0x78);
    off = (int)-(m * scale);
    for (lv = 0; lv < f3gmt_TreeRanks; lv++)
      for (i = gm_aStartRankTree[lv]; i < gm_aStartRankTree[lv + 1]; i++)
        gm_TreeNodes[i].x = (int)(gm_TreeNodes[i].x * scale) + off;
  }

  /* the ranks spread over the height, 0x60 apart at most */
  step = f3gmt_TreeRanks * 0x60;
  if (step >= h - 0x10)
    step = h - 0x10;
  for (i = 0; i < gm_CntNodeTree; i++)
    gm_TreeNodes[i].y = gm_TreeNodes[i].rank * step / f3gmt_TreeRanks + 0x10;
  return 0;
}

/* 0x50b9f0, (re)builds the widgets of the tech tree nodes gm_LayoutTree laid out for the building bld and the
   workshop object item. A node's state: 0 locked, 2 open (its parents are there), 1 done, 3 in progress; a
   research (goods type 6) is done when the building holds it and in progress while its research job (event kind
   0xc) runs, its parents count only while their widgets are not greyed; other goods are done when the workshop
   (or, for a 0xfd workshop, the building) holds them and in progress while an order of the workshop (event kind
   2) makes them. When the state changed the node's widgets are rebuilt: the frame 0x36 x 0x36, its picture
   (0x52b locked, 0x529 / 0x52a), the goods icon (0xdf + id), the lock 0x4fb or the hourglass 0x4fc and the name
   label (text 0x9a8 + 2 * id); a node in progress shows the elapsed part of its job as the icon's fill */
void gm_UpdateTechTree(AIBLD *bld, AIOBJ *item) {
  AIBLD *bl;
  AIOBJ *ob;
  RTNODE *q;
  HEEVENT *o;
  int i, k, cnt, state, saved, parent;

  bl = bld;
  ob = item;
  parent = d2_Views_jzo5[gm_TechTreeView].wins[3];
  for (i = 0; i < gm_CntNodeTree; i++) {
    state = 0;
    if ((&ai_ObjProtos[gm_TreeNodes[i].id])->type == 6) {
      if (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, gm_TreeNodes[i].id) != 0) {
        state = 1;
        for (o = he_FindEvent(2, 0, HE_OBJEKT_BAUEN, 3, bl->id); o != 0; o = he_NextEvent())
          if (o->buildObject.good == gm_TreeNodes[i].id) {
            state = 3;
            break;
          }
      } else {
        cnt = 0;
        for (k = 0; k < i; k++) {
          q = &gm_TreeNodes[k];
          if ((q->id == gm_TreeNodes[i].p1 &&
               (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, q->id) != 0 ||
                gm_Query(AI_OBJ_LINKS(ob)->list, 1, 0, q->id) != 0) &&
               d2_Objs_ptr[q->l[2]].greyed == 0) ||
              (q->id == gm_TreeNodes[i].p2 &&
               (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, q->id) != 0 ||
                gm_Query(AI_OBJ_LINKS(ob)->list, 1, 0, q->id) != 0) &&
               d2_Objs_ptr[q->l[2]].greyed == 0))
            cnt++;
        }
        if (cnt == 0) {
          if (gm_TreeNodes[i].p1 == 0)
            state = 2;
        } else if (cnt == 1) {
          if (gm_TreeNodes[i].p2 == 0)
            state = 2;
        } else if (cnt == 2)
          state = 2;
      }
    } else if (gm_Query(AI_OBJ_LINKS(ob)->list, 1, 0, gm_TreeNodes[i].id) != 0)
      state = 1;
    else if (ob->proto == ob_AUSSEN_RAUM &&
             gm_Query(AI_BLD_OBJECTS(bl), 1, 0, gm_TreeNodes[i].id) != 0)
      state = 1;
    else {
      cnt = 0;
      for (k = 0; k < i; k++) {
        q = &gm_TreeNodes[k];
        if ((q->id == gm_TreeNodes[i].p1 &&
             (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, q->id) != 0 ||
              gm_Query(AI_OBJ_LINKS(ob)->list, 1, 0, q->id) != 0)) ||
            (q->id == gm_TreeNodes[i].p2 &&
             (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, q->id) != 0 ||
              gm_Query(AI_OBJ_LINKS(ob)->list, 1, 0, q->id) != 0)))
          cnt++;
      }
      if (cnt == 0) {
        if (gm_TreeNodes[i].p1 == 0)
          state = 2;
      } else if (cnt == 1) {
        if (gm_TreeNodes[i].p2 == 0)
          state = 2;
      } else if (cnt == 2)
        state = 2;
      if (state == 2) {
        for (o = he_FindEvent(2, 0, HE_UPGRADE_DUMMY, 3, bl->id); o != 0; o = he_NextEvent())
          if (o->objectUpgrade.from == ob->objId && o->objectUpgrade.good == gm_TreeNodes[i].id) {
            state = 3;
            break;
          }
      }
    }

    if (state != gm_TreeNodes[i].flag) {
      if (gm_TreeNodes[i].l[0] != -1) {
        d2_RemoveWindow(gm_TreeNodes[i].l[0]);
        gm_TreeNodes[i].l[0] = -1;
        gm_TreeNodes[i].l[1] = -1;
        gm_TreeNodes[i].l[2] = -1;
        gm_TreeNodes[i].l[3] = -1;
      }
      if (gm_TreeNodes[i].l[4] != -1) {
        d2_RemoveWindow(gm_TreeNodes[i].l[4]);
        gm_TreeNodes[i].l[4] = -1;
      }
      saved = d2_LastWindow;
      if (state == 0) {
        gm_TreeNodes[i].l[0] =
            d2_CreateChildWindow(gm_TreeNodes[i].x - 4, gm_TreeNodes[i].y - 4,
                                 0x36, 0x36, 0x400, parent);
        gm_TreeNodes[i].l[1] = d2_WinOpenPic(0, 0, 0x52b, gm_TreeNodes[i].l[0]);
        gm_TreeNodes[i].l[2] = d2_WinOpenPic(3, 3, 0x4fb, gm_TreeNodes[i].l[0]);
      } else if (state == 1) {
        gm_TreeNodes[i].l[0] =
            d2_CreateChildWindow(gm_TreeNodes[i].x - 4, gm_TreeNodes[i].y - 4,
                                 0x36, 0x36, 0x400, parent);
        gm_TreeNodes[i].l[1] = d2_WinOpenPic(0, 0, 0x529, gm_TreeNodes[i].l[0]);
        if (gm_TreeNodes[i].id < 0x2dc)
          gm_TreeNodes[i].l[2] = d2_WinOpenPic(3, 3, gm_TreeNodes[i].id + 0xdf,
                                               gm_TreeNodes[i].l[0]);
        else
          gm_TreeNodes[i].l[2] =
              d2_WinOpenPic(3, 3, 0xdf, gm_TreeNodes[i].l[0]);
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].hitTestable = 1;
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].interactive = 1;
        d2_LastWindow = saved;
        gm_TreeNodes[i].l[4] = d2_CreateChildWindow(gm_TreeNodes[i].x - 0x18,
                                                    gm_TreeNodes[i].y + 0x32,
                                                    0x60, 0x11, 0x4510, parent);
        d2_WinsTbl[gm_TreeNodes[i].l[4]].font = 0x54;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mt = 1;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mb = 1;
        if (gm_TreeNodes[i].id < 0x2dc)
          io_PrintText(gm_TreeNodes[i].id * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      } else if (state == 2) {
        gm_TreeNodes[i].l[0] =
            d2_CreateChildWindow(gm_TreeNodes[i].x - 4, gm_TreeNodes[i].y - 4,
                                 0x36, 0x36, 0x400, parent);
        gm_TreeNodes[i].l[1] = d2_WinOpenPic(0, 0, 0x52a, gm_TreeNodes[i].l[0]);
        if (gm_TreeNodes[i].id < 0x2dc)
          gm_TreeNodes[i].l[2] = d2_WinOpenPic(3, 3, gm_TreeNodes[i].id + 0xdf,
                                               gm_TreeNodes[i].l[0]);
        else
          gm_TreeNodes[i].l[2] =
              d2_WinOpenPic(3, 3, 0xdf, gm_TreeNodes[i].l[0]);
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].interactive = 1;
        d2_LastWindow = saved;
        gm_TreeNodes[i].l[4] = d2_CreateChildWindow(gm_TreeNodes[i].x - 0x18,
                                                    gm_TreeNodes[i].y + 0x32,
                                                    0x60, 0x11, 0x4510, parent);
        d2_WinsTbl[gm_TreeNodes[i].l[4]].font = 0x54;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mt = 1;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mb = 1;
        if (gm_TreeNodes[i].id < 0x2dc)
          io_PrintText(gm_TreeNodes[i].id * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
      } else {
        gm_TreeNodes[i].l[0] =
            d2_CreateChildWindow(gm_TreeNodes[i].x - 4, gm_TreeNodes[i].y - 4,
                                 0x36, 0x36, 0x400, parent);
        gm_TreeNodes[i].l[1] = d2_WinOpenPic(0, 0, 0x529, gm_TreeNodes[i].l[0]);
        if (gm_TreeNodes[i].id < 0x2dc)
          gm_TreeNodes[i].l[2] = d2_WinOpenPic(3, 3, gm_TreeNodes[i].id + 0xdf,
                                               gm_TreeNodes[i].l[0]);
        else
          gm_TreeNodes[i].l[2] =
              d2_WinOpenPic(3, 3, 0xdf, gm_TreeNodes[i].l[0]);
        gm_TreeNodes[i].l[3] = d2_WinOpenPic(3, 3, 0x4fc, gm_TreeNodes[i].l[0]);
        d2_LastWindow = saved;
        gm_TreeNodes[i].l[4] = d2_CreateChildWindow(gm_TreeNodes[i].x - 0x18,
                                                    gm_TreeNodes[i].y + 0x32,
                                                    0x60, 0x11, 0x4510, parent);
        d2_WinsTbl[gm_TreeNodes[i].l[4]].font = 0x54;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mt = 1;
        d2_WinsTbl[gm_TreeNodes[i].l[4]].mb = 1;
        if (gm_TreeNodes[i].id < 0x2dc)
          io_PrintText(gm_TreeNodes[i].id * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].hitTestable = 1;
      }
      d2_LastWindow = saved;
      gm_TreeNodes[i].flag = (unsigned char)state;
    }

    if (gm_TreeNodes[i].flag == 3) {
      o = 0;
      if ((&ai_ObjProtos[gm_TreeNodes[i].id])->type == 6) {
        if (gm_Query(AI_BLD_OBJECTS(bl), 1, 0, gm_TreeNodes[i].id) != 0)
          for (o = he_FindEvent(2, 0, HE_OBJEKT_BAUEN, 3, bl->id); o != 0;
               o = he_NextEvent())
            if (o->buildObject.good == gm_TreeNodes[i].id)
              break;
      } else {
        for (o = he_FindEvent(2, 0, HE_UPGRADE_DUMMY, 3, bl->id); o != 0; o = he_NextEvent())
          if (o->objectUpgrade.from == ob->objId && o->objectUpgrade.good == gm_TreeNodes[i].id)
            break;
      }
      if (o != 0)
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].fillFraction =
            (double)gm_MinutesBetween(&o->start, &ai_Clock) /
            (double)gm_MinutesBetween(&o->start, &o->end);
      else
        d2_Objs_ptr[gm_TreeNodes[i].l[2]].fillFraction = 0;
    }
  }
}
/* 0x50c310, a line of the family tree (the colour 0x58, the widths 0x1f / 0x14) */

void gm_TreeLine(int a, int b, int c, int d) {
  d2_PlotLine(a, b, c, d, 0x58, 0x1f, 0x14);
}
/* 0x50c340, opens the tech tree form (the name passed, the caller's is "techtree\\TechTree") for the building
   type bld and its item: the view goes into gm_TreeView, the opening time into gm_TechTreeTimeVar; the title
   ("$[%s$]", text 0x19) is the building kind's name (0x48e + 0xe * bld) or, for the 0xfd workshop, the item's
   goods name (0x9a8 + 2 * id); gm_LayoutTree lays the nodes out in the form's window size (d2_Views_jzo5.wins[3] is
   that window, d2_WinsTbl its width / height), gm_UpdateTechTree builds their widgets, then a line (gm_TreeLine)
   joins every node to each of its two parents; returns the view, or -1 when the layout failed */

int gm_TechTreeWindow(char *form, AIBLD *bld, AIOBJ *item) {
  int i, j;
  D2WIN *win;

  gm_TechTreeView = d2_OpenForm(0, 0, form);
  d2_CentreViewWindows(gm_TechTreeView);
  gm_TechTreeTimeVar = d3_Time;
  win = &d2_WinsTbl[d2_Views_jzo5[gm_TechTreeView].wins[3]];
  d2_SetForm(0, 1);
  if (item->proto == ob_AUSSEN_RAUM)
    io_PrintText((intptr_t)"$[%s$]", TXT_TECHTREE_UEBERSCHRIFT,
                 bld->type * 0xe + TXT_GEB_KEIN_GEBAEUDE_NAME);
  else
    io_PrintText((intptr_t)"$[%s$]", TXT_TECHTREE_UEBERSCHRIFT,
                 item->proto * 2 + TXT_OBJ_KEIN_OBJEKT_NAME);
  d2_SetForm(0, 3);
  if (gm_LayoutTree(bld, item, win->w, win->h) != 0) {
    d2_CloseView(gm_TechTreeView);
    return -1;
  }
  gm_UpdateTechTree(bld, item);
  for (i = 0; i < gm_CntNodeTree; i++) {
    for (j = 0; j < i; j++) {
      if (gm_TreeNodes[j].id == gm_TreeNodes[i].p1)
        gm_TreeLine(gm_TreeNodes[j].x + 0x18, gm_TreeNodes[j].y + 0x30,
                    gm_TreeNodes[i].x + 0x18, gm_TreeNodes[i].y + 0x18);
      else if (gm_TreeNodes[j].id == gm_TreeNodes[i].p2)
        gm_TreeLine(gm_TreeNodes[j].x + 0x18, gm_TreeNodes[j].y + 0x30,
                    gm_TreeNodes[i].x + 0x18, gm_TreeNodes[i].y + 0x18);
    }
  }
  return gm_TechTreeView;
}
/* 0x50c4d0, closes the tech tree window: the view gm_TechTreeWindow opened */

void gm_CloseTechTree(void) { d2_CloseView(gm_TechTreeView); }
/* 0x50c4e0, gives the amount a to the town treasury: the object 0x115 of the town hall (the first building of
   class 1), from none, for the player (the construction event's payment) */

int gm_AddToTreasury(int a) {
  AIBLD *b;
  AIOBJ *o;

  b = gm_FirstBuilding(1);
  o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STADTKASSE);
  return cm_SendMoveGoodsUnchecked(-1, o->objId, ai_TownSlot, a);
}
/* 0x50c520, the viewer's opinion of the subject, -127 .. 127 (0x7f for oneself) */

int gm_Opinion(int subject, int viewer) {
  if (subject == viewer)
    return 0x7f;
  return ai_Opinions[subject][viewer];
}

extern AISTORE gm_Offers_xx7[88];
/* 0x50c550, how much the viewer likes the subject (character ids), 0 .. 100 (100 for the same character, 50 when one
   of them is none (0xffff)): the sum of the skill (gm_BuildingSkill) of the subject's own building, of the first kind
   1 building when the subject's office has the rate column 4, of the guild building 0x17 .. 0x1a of the subject's
   second office 0x1e .. 0x21 (unless it is flagged), the viewer's opinion of the subject (ai_Opinions, -127 ..
   128 scaled to 0 .. 100), amt_Rating with the highest level of the kind '!' types among the subject's buildings (up
   to 3), the goods the subject holds that suit the viewer's office level (1 .. 3: 0x155 / 0x15d x 10, 4 .. 7: 0x157 x
   10, 0x15f x 8, 8 .. 9: 0x159 / 0x165 x 7, 0x166 x 15), with the good 0x2b6 +5 when the viewer holds an office and
   +5 for the viewer's privileges 0x3e00, the good 0x16b x 7 when the viewer works in a building of the subject, minus
   3 per step of the subject's ailments bits 14 .. 16 (when the sexes differ) and 23 .. 24 */
float gm_Liking(unsigned subject, unsigned viewer, int c) {
  float sum = 0.0f;
  int g;
  unsigned best;
  unsigned i;
  unsigned flags, n;
  float rel;
  AIBLD *bp;
  const AIBLDPROTO *t;
  AMTKIND kind;

  if (subject == viewer)
    return 100.0f;
  if (subject == 0xffff || viewer == 0xffff)
    return 50.0f;
  if (ai_BuildingOf(ai_Chars[subject].residence) != 0)
    sum = (float)gm_BuildingSkill(ai_BuildingOf(ai_Chars[subject].residence), 4, 1);
  if (ai_Chars[subject].officeKind != 0) {
    amt_GetKind(ai_Chars[subject].officeKind, &kind);
    if (kind.col == 4) {
      bp = gm_FirstBuilding(1);
      if (bp != 0)
        sum += (float)gm_BuildingSkill(bp, 4, 1);
    }
  }
  if (ai_Chars[subject].secondOffice >= 0x1e && ai_Chars[subject].secondOffice <= 0x21) {
    g = 0;
    switch (ai_Chars[subject].secondOffice) {
    case 0x1f:
      g = 0x18;
      break;
    case 0x20:
      g = 0x19;
      break;
    case 0x21:
      g = 0x1a;
      break;
    case 0x1e:
      g = 0x17;
      break;
    }
    bp = gm_BuildQuery(1, 5, g);
    if (bp != 0 && (bp->marks & AIBLD_FL_UNBUILT) == 0)
      sum += (float)gm_BuildingSkill(bp, 4, 1);
  }
  rel = (ai_Opinions[subject][viewer] + 0x7f) *
        0.003921569f; /* the relation -127 .. 128 as 0 .. 1 */
  sum += rel * 100.0f;
  bp = ai_Buildings;
  i = 0;
  best = 0;
  for (; i < 0x100; i++, bp++) {
    if (bp->type != 0 && bp->owner == ai_Chars[subject].id) {
      t = &ai_BldProtos[bp->type];
      if (t->kind == gt_STATUE && t->level > best)
        best = t->level;
      if (best >= 3)
        break;
    }
  }
  sum += amt_Rating(&ai_Chars[subject], &ai_Chars[viewer], best, c);
  if (ai_Chars[viewer].officeKind != 0) {
    amt_GetKind(ai_Chars[viewer].officeKind, &kind);
    if (kind.level > 0 && kind.level < 4) {
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_SILBERRING) * 10.0f;
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_KAMM) * 10.0f;
    } else if (kind.level > 3 && kind.level < 8) {
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_SILBERKETTE) * 10.0f;
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_STAB_DES_EDELMANNS) * 8.0f;
    } else if (kind.level > 7 && kind.level < 10) {
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_GOLDKETTE) * 7.0f;
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_DIAMANT) * 7.0f;
      sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_GLUECKSSTEIN) * 15.0f;
    }
  }
  if (ai_InventoryHas(&ai_Chars[subject], ob_GOLDGEWIRKTE_SCHAERPE) != 0) {
    if (ai_Chars[viewer].officeKind != 0)
      sum += 5.0f;
    if ((ai_Chars[viewer].elections & AI_ELECT_SIDE_OFFICES) != 0)
      sum += 5.0f;
  }
  if (ai_BuildingOf(ai_Chars[viewer].workplace) != 0 && ai_BuildingOf(ai_Chars[viewer].workplace)->owner == subject)
    sum += (float)ai_InventoryHas(&ai_Chars[subject], ob_LAGERPLAN) * 7.0f;
  flags = ai_Chars[subject].ailments;
  n = flags >> 14 & 7;
  if (n != 0 && ai_Chars[subject].sex != ai_Chars[viewer].sex)
    sum -= n * 3;
  n = flags >> 23 & 3;
  if (n != 0)
    sum -= n * 3;
  if (sum < 100.0f) {
    if (sum > 0.0f)
      return sum;
    return 0.0f;
  }
  return 100.0f;
}
/* 0x50c980, the mean opinion (0x50c550 for the persons of the list ids[0 .. n - 1] about the character c) * 0.01; 0.5 without any */

float gm_MeanLiking(int c, int n, int *ids) {
  int cnt, i, id;
  float s;
  unsigned short *p;

  cnt = 0;
  s = 0.0f;
  i = 0;
  if (0 < n) {
    do {
      id = ids[i];
      if (id != -1 && (p = (unsigned short *)gm_FindChar(id)) != 0) {
        s = (float)(gm_Liking(c, *p, 0) + s);
        cnt++;
      }
      i++;
    } while (i < n);
    if (cnt != 0)
      return s * 0.01 / cnt;
  }
  return 0.5f;
}
/* 0x50ca10, changes the opinion every office holder (officeKind) has of the character subject by delta (the
   donation: 8 given, -6 refused). The original sent the two indexes as the message's netIds */

void gm_ChangeOfficeHoldersOpinion(unsigned short subject, int delta) {
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].officeKind != 0)
      cm_SendRelations(ai_Chars[subject].netId, ai_Chars[i].netId, delta, 1);
}
/* 0x50ca50, changes the state byte of the object id (fill at +0x12, how full a cart is) by d, not below 0, and
   sends the field delta (its debug text names it gm_ChangeObjektZustand) */

void gm_ChangeObjektZustand(int id, int d) {
  char buf[0x80];
  char v;
  AIOBJ *o;

  v = d;
  o = gm_Query(0, 2, 7, 1, id);
  if (o == 0) {
    sprintf(buf, "gm_ChangeObjektZustand():Could not find Object-ID: %i", id);
    return;
  }
  if (o->fill + d < 0)
    v = 0;
  cm_BeginFieldBlock(o, id);
  cm_AddFieldValues(1, 1, AI_FIELD(AIOBJ, fill), &v);
  cm_SendFieldDeltas();
}
/* the port's: the day's wear, a fire and a fight's riot run in a shared region on every machine, where the ruin's
   news are notices (seam A) */
static void gm_RuinNews(int pid, char *text, char *text2) {
  if (ai_InShared())
    he_Notice(pid, -1, text, 0, 0x5fe, text2);
  else
    he_ShowNews(pid, -1, text, 0, 0x5fe, text2);
}
/* 0x50cad0, changes the condition (AIBLD.condition, kept in 0 .. 100) of the building b by d and sends it; when the
   building drops to 0 and its type is not of the kinds 6, 10, 0xf, 0x10, 0x1b, 0x1c or 0x17 and up, every player
   character (kind 6 / 7) gets the news: HS_66 for the owner, HS_67 with the owner's name for the others, and the
   building is reported gone (cm_SendBuildingDestroyed) */

void gm_ChangeBuildingCondition(AIBLD *bld, int d) {
  signed char k;
  signed char v;
  const AIBLDPROTO *bt;
  int i;
  AICHAR *c;
  char other[0x400], own[0x400];

  v = d;
  k = bld->condition;
  if (d + k < 0)
    v = -k;
  if (d + k > 100)
    v = 100 - k;
  cm_BeginFieldBlock(bld, bld->id);
  cm_AddFieldValues(1, 1, AI_FIELD(AIBLD, condition), &v);
  cm_SendFieldDeltas();
  /* the port's: from the condition before the send, which a shared region has already applied in place; the
     original's send came back later, so its v + bld->condition was this */
  if (bld->type != 0 && v + k <= 0 &&
      (bt = &ai_BldProtos[bld->type])->kind != gt_RATHAUS && bt->kind != gt_KONTOR &&
      bt->kind != gt_TRANSPORT && bt->kind != gt_MARKTPLATZ && bt->kind != gt_GEFAENGNIS && bt->kind < 0x17 &&
      bt->kind != gt_RAEUBERLAGER) {
    for (i = 0; i < 768; i++) {
      c = &ai_Chars[i];
      if (ai_IsHuman(c)) {
        if (c->id != bld->owner) {
          txt_Format(other, TXT_NEV_GEBAEUDE_ZERSTOERT, bld->owner, bld);
          gm_RuinNews(c->netId, other, "_NACHRICHTEN_HS_67");
        } else {
          txt_Format(own, TXT_NEV_GEBAEUDE_ZERSTOERT + 1, bld);
          gm_RuinNews(c->netId, own, "_NACHRICHTEN_HS_66");
        }
      }
    }
    cm_SendBuildingDestroyed(bld->id);
  }
}
/* 0x50cc50, forwards to 0x4c5f60 */

void gm_SendApDelta(int a, int b) { cm_SendApDelta(a, b); }
/* 0x50cc60, sets the amount of every object in the first object (0xff) of the buildings of the type 0x1e to 2 */

void gm_ResetStock(void) {
  AIBLD *b;
  AIOBJ *l, *o;

  b = gm_BuildQuery(1, 0, gb_WALDSTUECK);
  while (b != 0) {
    l = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_POTENTIAL);
    if (l != 0) {
      o = gm_Query(AI_OBJ_LINKS(l)->list, 1, 5);
      while (o != 0) {
        if (o->count != 2)
          o->count = 2;
        o = gm_QueryNext();
      }
    }
    b = gm_BuildNext();
  }
}
/* 0x50ccd0, 1 when the character c (flag b1b1 set) owns no home: none of the 0x100 buildings has a type of
   the class 4 and the owner's netId (+0x65) equal to c's netId */

int gm_Homeless(const AICHAR *c) {
  int i;
  AIBLD *b;

  if (c->heldRounds == 0)
    return 0;
  b = ai_Buildings;
  for (i = 0; i < 0x100; i++) {
    if (b->type != 0 && ai_BldProtos[b->type].kind == gt_DIEBESGILDE &&
        b->hostage == (int)c->netId)
      return 0;
    b++;
  }
  return 1;
}
/* 0x50cd40, the wage of 0x508740 times 3 (9 for the jobs 10 .. 12 of the building kind k) */

float gm_JobCost(AICHAR *c, int k, int a, int b) {
  int j;

  j = gm_BuildingJob(ai_BldProtos[k].kind);
  if (j != 10 && j != 0xb && j != 0xc)
    return gm_JobWage(c, k, a, b) * 3.0f;
  return gm_JobWage(c, k, a, b) * 9.0f;
}
/* 0x50cdc0, the staff factor of the building b with the workers ids[0 .. n - 1]: the mean gm_HealthRatio of the
   workers plus the mean of 0.3 for each whose title suits the building's type, times the sum of 1 + 1% of the
   building's skill (gm_BuildingSkill kind 1), the owner's (or master's) skill 1 / 1008 for a player character,
   0.1 for AIBLD_FL_STAFF_BONUS, (the workers' mean liking of the owner - 0.5) / 4 and (treatment - 2) / 10 */

float gm_StaffFactor(const AIBLD *b, int n, int *ids) {
  const AIBLD *bld = b;
  const AIBLDPROTO *t;
  AICHAR *c;
  int i, cnt, id;
  float sum, health, fit, f, inv;
  float skill, opinion;

  health = 0.0f;
  i = 0;
  cnt = 0;
  sum = 0.0f;
  fit = 0.0f;
  t = &ai_BldProtos[bld->type];
  skill = gm_BuildingSkill(b, 1, 1) * 0.01 + 1.0;
  c = gm_FindCharacterByMaster(b);
  if (c == 0)
    c = &ai_Chars[bld->owner];
  if (ai_IsHuman(c))
    f = c->skills[AI_SKILL_CRAFT] * 0.000992063492063492;
  else
    f = 0.0f;
  f = f + skill;
  if (n > 0) {
    do {
      id = ids[i];
      if (id != -1 && (c = gm_FindChar(id)) != 0) {
        sum += gm_HealthRatio(c);
        if (t->journeymanKind == c->staffKind)
          fit = fit + 0.3;
        cnt++;
      }
      i++;
    } while (i < n);
    if (cnt != 0) {
      inv = 1.0f / (float)cnt;
      health = sum * inv;
      fit = inv * fit;
    }
  }
  opinion = (gm_MeanLiking(bld->owner, n, ids) - 0.5) * 0.25;
  if ((bld->marks & AIBLD_FL_STAFF_BONUS) != 0)
    f = f + 0.1f;
  f = opinion + f + (bld->treatment - 2) * 0.1;
  return (fit + health) * f;
}
/* 0x50cf60, the number of the kitchen / bath objects (0x27a, 0x27b, 0x292) the building b has: 1 plus one
   per prototype found in its object list */

int gm_BathObjectCount(AIBLD *b) {
  int n;
  AIBLD *bld;

  bld = b;
  n = 1;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SIPPENBILDNIS) != 0)
    n = 2;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SIPPENCHRONIK) != 0)
    n = n + 1;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_GIFTDOLCHSAMMLUNG) != 0)
    n = n + 1;
  return n;
}
/* 0x50cfd0, the number of the curse objects (0x274, 0x27e, 0x28e, 0x291) the building b has: 2 plus one per
   prototype found in its object list (the count gm_BathObjectCount keeps for the kitchen / bath) */

int gm_CurseObjectCount(AIBLD *b) {
  int n;
  AIBLD *bld;

  bld = b;
  n = 2;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_STEIN_DER_STRAFE) != 0)
    n = 3;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SPUCKNAPF) != 0)
    n = n + 1;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_FAULIGES_GEBISS) != 0)
    n = n + 1;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_KNOCHENFEUER) != 0)
    n = n + 1;
  return n;
}
/* 0x50d060, the circus tent's level for the theatre play's takings (he_TheaterTakings): 1, plus one for each of the
   seats it holds (the stool ob_ZIGEUNER_SCHEMEL gives 2, the cushion ob_LIEGEKISSEN one more, so 3 with both) */

int gm_TheaterLevel(AIBLD *b) {
  AIBLD *bld;
  int n;

  bld = b;
  n = 1;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_ZIGEUNER_SCHEMEL) != 0)
    n = 2;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_LIEGEKISSEN) != 0)
    n = n + 1;
  return n;
}
/* 0x50d0b0, the number of plays the circus tent b offers (the range of the theatre window's play slider,
   ai_TheaterWindow): 4, 7 with the manuscript collection ob_MANUSKRIPTSAMMLUNG, plus 3 with the book pile
   ob_BUECHERSTAPEL */

int gm_TheaterPlayCount(AIBLD *bld) {
  int n;

  n = 4;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_MANUSKRIPTSAMMLUNG) != 0)
    n = 7;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_BUECHERSTAPEL) != 0)
    n = n + 3;
  return n;
}

/* the unit's data in the original's order: .rdata gm_DesireRanges 0x5ee160 (the first named constant after f3gm.c's
   literals); .data the plain block gm_DayStartHours 0x617830 .. gm_CurrencyRates, then the strings (the allocation tags
   "f3_gm:lp.." and the rank log format are literals of the run);
   .bss 0x6f1bc0 .. gm_QueryCursor (after f3gm.c's gm_HomeSearchStart 0x6f1bb4); the common rows only this unit
   reads */
float gm_DayStartHours[] = {8.0f, 7.0f, 8.0f, 9.0f};   /* 0x617830 / */
float gm_DayEndHours[] = {20.0f, 21.0f, 20.0f, 19.0f}; /* 0x617840 */
GMDISEASE gm_Diseases[10] = {{0, 0.0f, 1},   {1, 40.0f, 16}, {2, 15.0f, 16},
                             {3, 20.0f, 16}, {4, 10.0f, 4},  {5, 0.0f, 8},
                             {6, 8.0f, 8},   {7, 5.0f, 8},   {8, 3.0f, 4},
                             {9, 12.0f, 16}}; /* 0x617850, the disease kinds */
/* clang-format off */
GMSTOCK gm_DefaultStock[0x55] = {  /* 0x6178c8, the template of the 0x55 goods records (gm_InitMarket, gm_AllocRaum) */
    { .item = ob_BESCHLAG, .rate = 5.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE,
      .groups = { { 18, 12.0f }, { 21, 12.0f }, { 7, 6.0f } } },
    { .item = ob_SILBERRING, .rate = 6.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_RAPIER, .rate = 3.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_SILBERKETTE, .rate = 2.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_GROSSSCHWERT, .rate = 1.5f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_GOLDKETTE, .rate = 1.2f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_GUERTEL_DER_METAPHYSIK, .rate = 1.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_ZAPFEN, .rate = 20.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE,
      .groups = { { 21, 0.0f }, { 14, 6.0f }, { 8, 12.0f }, { 22, 6.0f } } },
    { .item = ob_GEHSTOCK, .rate = 6.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_SCHUTZKREUZ, .rate = 3.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_KAMM, .rate = 2.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_PISTOLE, .rate = 1.5f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_STAB_DES_EDELMANNS, .rate = 1.2f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_ARMBRUST, .rate = 1.0f, .marketKind = ob_MARKTSTAND_TISCHLER_SCHMIEDE },
    { .item = ob_SCHLEIFPAPIER, .rate = 10.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT,
      .groups = { { 18, 6.0f }, { 21, 6.0f }, { 20, 6.0f }, { 7, 6.0f } } },
    { .item = ob_SCHLEIFSTEIN, .rate = 6.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_STEINKREISEL, .rate = 3.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_STEINSOLDAT, .rate = 2.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_SCHIEFERTAFEL, .rate = 1.5f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_DIAMANT, .rate = 1.2f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_GLUECKSSTEIN, .rate = 1.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_POLITUR, .rate = 20.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER,
      .groups = { { 18, 6.0f }, { 21, 6.0f }, { 20, 6.0f }, { 7, 6.0f } } },
    { .item = ob_BLUME_DER_ZWIETRACHT, .rate = 6.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_GIFTDOLCH, .rate = 3.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_DARTAGNANS_DUFT, .rate = 2.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_MOSCHUSDUFT, .rate = 1.5f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_HEILGENDUFT, .rate = 1.2f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_SCHATTENDOLCH, .rate = 1.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_FARBE, .rate = 10.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER,
      .groups = { { 18, 7.0f }, { 20, 6.0f }, { 7, 5.0f }, { 14, 6.0f } } },
    { .item = ob_AUSDAUERTRANK, .rate = 6.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_BOMBE, .rate = 3.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_LEBENSELEXIR, .rate = 2.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_TOPFGRANATE, .rate = 1.5f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_KROETENSCHLEIM, .rate = 1.2f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_UNKENDUNK, .rate = 1.0f, .marketKind = ob_MARKTSTAND_PARFUM_KRAEUTER },
    { .item = ob_WEINGEIST, .rate = 10.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT,
      .groups = { { 14, 7.0f }, { 8, 7.0f }, { 22, 7.0f } } },
    { .item = ob_KOERNERMAHZEIT, .rate = 12.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_DUENNBIER, .rate = 6.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_STARKBIER, .rate = 2.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_FAHNENBRAEU_PILSENER, .rate = 1.5f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_SCHAEDELBRAND, .rate = 1.2f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_KRAEUTERSCHNAPPS, .rate = 1.0f, .marketKind = ob_MARKTSTAND_STEINMETZ_WIRT },
    { .item = ob_EISEN, .rate = 50.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 18, 26.0f }, { 21, 8.0f }, { 14, 4.0f }, { 8, 6.0f } } },
    { .item = ob_SILBER, .rate = 30.0f, .baseStock = 10, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 18, 10.0f }, { 21, 10.0f } } },
    { .item = ob_GOLD, .rate = 20.0f, .baseStock = 10, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 18, 2.0f }, { 21, 2.0f }, { 20, 8.0f }, { 7, 4.0f } } },
    { .item = ob_EDELSTEIN, .rate = 20.0f, .baseStock = 10, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 18, 2.0f }, { 20, 2.0f } } },
    { .item = ob_KIEFERNBRETT, .rate = 20.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 21, 26.0f }, { 7, 38.0f } } },
    { .item = ob_BUCHENBRETT, .rate = 15.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 21, 28.0f }, { 7, 26.0f } } },
    { .item = ob_EICHENBRETT, .rate = 20.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 18, 8.0f }, { 21, 20.0f }, { 20, 4.0f } } },
    { .item = ob_ZIEGEL, .rate = 50.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 20, 18.0f } } },
    { .item = ob_GRANIT, .rate = 40.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 20, 28.0f }, { 8, 2.0f } } },
    { .item = ob_SCHIEFER, .rate = 25.0f, .baseStock = 20, .marketKind = ob_MARKTSTAND_ROHSTOFFE,
      .groups = { { 20, 8.0f } } },
    { .item = ob_PAPIER, .rate = 50.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_KIRCHE,
      .groups = { { 7, 12.0f } } },
    { .item = ob_GEDICHT, .rate = 6.0f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_UEBER_TALENTE_I, .rate = 3.0f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_HASSTIRADE, .rate = 2.0f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_BRIEF_AUS_ROM, .rate = 1.5f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_LAGERPLAN, .rate = 1.2f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_UEBER_TALENTE_II, .rate = 1.0f, .marketKind = ob_MARKTSTAND_KIRCHE },
    { .item = ob_MOSCHUS, .rate = 50.0f, .baseStock = 40, .marketKind = ob_MARKTSTAND_IMPORTEUR,
      .groups = { { 14, 13.0f }, { 8, 13.0f } } },
    { .item = ob_GERSTE, .rate = 10.0f, .baseStock = 30, .marketKind = ob_MARKTSTAND_IMPORTEUR,
      .groups = { { 22, 46.0f } } },
    { .item = ob_ROGGEN, .rate = 10.0f, .baseStock = 30, .marketKind = ob_MARKTSTAND_IMPORTEUR,
      .groups = { { 22, 50.0f } } },
    { .item = ob_WOLLE, .rate = 10.0f, .baseStock = 30, .marketKind = ob_MARKTSTAND_IMPORTEUR,
      .groups = { { 32, 60.0f } } },
    { .item = 0, .rate = 25.0f, .baseStock = 20,
      .groups = { { 0, 8.0f } } },
    { .item = ob_ECTOPLASMA, .rate = 50.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_OKKULT,
      .groups = { { 29, 12.0f } } },
    { .item = ob_KNOCHENARMREIF, .rate = 6.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_SCHAEDELKERZE, .rate = 3.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_HEXERDOKUMENT_I, .rate = 2.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_DUNKLER_VERFALL, .rate = 1.5f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_HEXERDOKUMENT_II, .rate = 1.2f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_NEKROMANTENROBE, .rate = 1.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_TUCH, .rate = 50.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_IMPORTEUR,
      .groups = { { 32, 12.0f } } },
    { .item = ob_WARME_SOCKEN, .rate = 6.0f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_WOLLUMHANG, .rate = 3.0f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_LEDERWAMS, .rate = 2.0f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_WAFFENROCK, .rate = 1.5f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_GOLDGEWIRKTE_SCHAERPE, .rate = 1.2f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_ZAUBERHUT, .rate = 1.0f, .marketKind = ob_MARKTSTAND_IMPORTEUR },
    { .item = ob_LEDER, .rate = 50.0f, .baseStock = 15, .marketKind = ob_MARKTSTAND_OKKULT,
      .groups = { { 32, 12.0f }, { 31, 12.0f } } },
    { .item = ob_FLOETE, .rate = 6.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_WEIDENRUTE, .rate = 3.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_HYPNOSEPENDEL, .rate = 2.0f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_DORNROESCHENSPINDEL, .rate = 1.5f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_KRISTALLKUGEL_OBJEKT, .rate = 1.2f, .marketKind = ob_MARKTSTAND_OKKULT },
    { .item = ob_VOODOOPUPPE, .rate = 1.0f, .marketKind = ob_MARKTSTAND_OKKULT }
};
/* clang-format on */
/* clang-format off */
G7GRP gm_BuildingItemGroups[37] = {
    {gb_GIESSEREI, {0, 0, ob_BESCHLAG, ob_SILBERRING, ob_RAPIER, 0, 0, 0, 0, 0}},
    {gb_SCHMIEDE, {0, 0, ob_BESCHLAG, ob_SILBERRING, ob_RAPIER, ob_GROSSSCHWERT, ob_SILBERKETTE, 0, 0, 0}},
    {gb_GOLDSCHMIEDE, {0, 0, ob_BESCHLAG, 0, ob_SILBERRING, ob_RAPIER, ob_GROSSSCHWERT, ob_SILBERKETTE, ob_GOLDKETTE, ob_GUERTEL_DER_METAPHYSIK}},
    {gb_TISCHLEREI, {ob_ZAPFEN, 0, 0, ob_GEHSTOCK, ob_SCHUTZKREUZ, 0, 0, 0, 0, 0}},
    {gb_DRECHSLEREI, {ob_ZAPFEN, 0, ob_GEHSTOCK, ob_SCHUTZKREUZ, ob_KAMM, ob_PISTOLE, 0, 0, 0, 0}},
    {gb_SAEGEWERK, {ob_ZAPFEN, 0, ob_GEHSTOCK, ob_SCHUTZKREUZ, ob_KAMM, ob_PISTOLE, ob_ARMBRUST, ob_STAB_DES_EDELMANNS, 0, 0}},
    {gb_SIEDEREI, {ob_POLITUR, 0, 0, 0, ob_BLUME_DER_ZWIETRACHT, ob_GIFTDOLCH, 0, 0, 0, 0}},
    {gb_DUFTWERKSTATT, {ob_POLITUR, 0, 0, 0, ob_BLUME_DER_ZWIETRACHT, ob_GIFTDOLCH, ob_DARTAGNANS_DUFT, ob_MOSCHUSDUFT, 0, 0}},
    {gb_PARFUMERIE, {ob_POLITUR, 0, 0, 0, ob_BLUME_DER_ZWIETRACHT, ob_GIFTDOLCH, ob_DARTAGNANS_DUFT, ob_MOSCHUSDUFT, ob_HEILGENDUFT, ob_SCHATTENDOLCH}},
    {gb_TINKTUREI, {ob_FARBE, 0, 0, ob_AUSDAUERTRANK, ob_BOMBE, 0, 0, 0, 0, 0}},
    {gb_KRAEUTERLADEN, {ob_FARBE, 0, 0, ob_AUSDAUERTRANK, ob_BOMBE, ob_LEBENSELEXIR, ob_KROETENSCHLEIM, 0, 0, 0}},
    {gb_ALCHIMISTENSTUBE, {ob_FARBE, 0, 0, ob_AUSDAUERTRANK, ob_BOMBE, ob_LEBENSELEXIR, ob_KROETENSCHLEIM, ob_UNKENDUNK, ob_TOPFGRANATE, 0}},
    {gb_MAUREREI, {ob_SCHLEIFPAPIER, 0, 0, ob_SCHLEIFSTEIN, ob_STEINKREISEL, 0, 0, 0, 0, 0}},
    {gb_STEINSCHNEIDEREI, {ob_SCHLEIFPAPIER, 0, 0, ob_SCHLEIFSTEIN, ob_STEINKREISEL, ob_STEINSOLDAT, ob_SCHIEFERTAFEL, 0, 0, 0}},
    {gb_STEINMETZHUETTE, {ob_SCHLEIFPAPIER, 0, 0, ob_SCHLEIFSTEIN, ob_STEINKREISEL, ob_STEINSOLDAT, ob_SCHIEFERTAFEL, ob_DIAMANT, ob_GLUECKSSTEIN, 0}},
    {gb_SCHAENKE, {0, 0, 0, 0, ob_WEINGEIST, ob_KOERNERMAHZEIT, ob_DUENNBIER, 0, 0, 0}},
    {gb_WIRTSHAUS, {0, 0, 0, ob_WEINGEIST, ob_KOERNERMAHZEIT, ob_DUENNBIER, ob_STARKBIER, ob_FAHNENBRAEU_PILSENER, 0, 0}},
    {gb_GASTHAUS, {0, 0, 0, ob_WEINGEIST, ob_KOERNERMAHZEIT, ob_DUENNBIER, ob_STARKBIER, ob_FAHNENBRAEU_PILSENER, ob_SCHAEDELBRAND, ob_KRAEUTERSCHNAPPS}},
    {gb_KIRCHE, {ob_PAPIER, 0, 0, 0, ob_GEDICHT, ob_UEBER_TALENTE_I, 0, 0, 0, 0}},
    {gb_DOM, {ob_PAPIER, 0, 0, 0, ob_GEDICHT, ob_UEBER_TALENTE_I, ob_HASSTIRADE, ob_BRIEF_AUS_ROM, 0, 0}},
    {gb_KATHEDRALE, {ob_PAPIER, 0, 0, 0, ob_GEDICHT, ob_UEBER_TALENTE_I, ob_HASSTIRADE, ob_BRIEF_AUS_ROM, ob_LAGERPLAN, ob_UEBER_TALENTE_II}},
    {gb_TOTENFELD, {ob_ECTOPLASMA, 0, 0, 0, ob_KNOCHENARMREIF, ob_SCHAEDELKERZE, 0, 0, 0, 0}},
    {gb_GOTTESACKER, {ob_ECTOPLASMA, 0, 0, 0, ob_KNOCHENARMREIF, ob_SCHAEDELKERZE, ob_HEXERDOKUMENT_I, ob_DUNKLER_VERFALL, 0, 0}},
    {gb_FRIEDHOF, {ob_ECTOPLASMA, 0, 0, 0, ob_KNOCHENARMREIF, ob_SCHAEDELKERZE, ob_HEXERDOKUMENT_I, ob_DUNKLER_VERFALL, ob_HEXERDOKUMENT_II, ob_NEKROMANTENROBE}},
    {gb_STEINBRUCH, {ob_SCHIEFER, ob_ZIEGEL, ob_GRANIT, 0, 0, 0, 0, 0, 0, 0}},
    {gb_DOMIZIL, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {gb_BURG, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {gb_SCHLOSS, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {gb_NAEHSTUBE, {ob_TUCH, 0, 0, 0, ob_WARME_SOCKEN, ob_WOLLUMHANG, 0, 0, 0, 0}},
    {gb_SCHNEIDEREI, {ob_TUCH, 0, 0, 0, ob_WARME_SOCKEN, ob_WOLLUMHANG, ob_LEDERWAMS, ob_WAFFENROCK, 0, 0}},
    {gb_GEWANDSCHNEIDEREI, {ob_TUCH, 0, 0, 0, ob_WARME_SOCKEN, ob_WOLLUMHANG, ob_LEDERWAMS, ob_WAFFENROCK, ob_GOLDGEWIRKTE_SCHAERPE, ob_ZAUBERHUT}},
    {gb_VAGABUNDENLAGER, {ob_LEDER, ob_FLOETE, ob_WEIDENRUTE, 0, 0, 0, 0, 0, 0, 0}},
    {gb_ZIGEUNERLAGER, {ob_LEDER, ob_FLOETE, ob_WEIDENRUTE, ob_HYPNOSEPENDEL, ob_DORNROESCHENSPINDEL, 0, 0, 0, 0, 0}},
    {gb_LAGER_DER_FAHRENSLEUTE, {ob_LEDER, ob_FLOETE, ob_WEIDENRUTE, ob_HYPNOSEPENDEL, ob_DORNROESCHENSPINDEL, ob_KRISTALLKUGEL_OBJEKT, ob_VOODOOPUPPE, 0, 0, 0}},
    {gb_MINE, {ob_EISEN, ob_SILBER, ob_GOLD, ob_EDELSTEIN, 0, 0, 0, 0, 0, 0}},
    {gb_WALDSTUECK, {ob_KIEFERNBRETT, ob_BUCHENBRETT, ob_EICHENBRETT, 0, 0, 0, 0, 0, 0, 0}},
    {0, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}
}; /* 0x61a348, 37 item groups: a building kind and up to ten object prototypes */
/* clang-format on */
unsigned char gm_BQType =
    0xff; /* 0x61a66c, the building query: the building type (AIBLD.type, 0xff = any) */
int gm_BQId = -1; /* 0x61a670, the query: id (-1 = any) */
unsigned short gm_BQMaster =
    32767; /* 0x61a674, the query: the master id (AIBLD.masterId, 0x7fff = any) */
unsigned short gm_BQOwner =
    32767; /* 0x61a676, the query: the owner (AIBLD.owner, 0x7fff = any) */
unsigned char gm_BQClass =
    0xff; /* 0x61a678, the query: the class of the type (the first byte of its ai_BldProtos record, 0xff = any) */
int gm_QueryType = 32767; /* 0x61a67c, the query: object prototype ( */
int gm_QueryOwner = -1;   /* 0x61a680, the query: owner id (-1 = any) */
unsigned short gm_QueryOwnerNo =
    0xffff; /* 0x61a684, the query: the owner character number gm_ObjectOwnerNo must give (0xffff = any) */
unsigned char gm_QueryKind =
    0xff; /* 0x61a686, the query: prototype kind (AIOBJPROTO.type, 0xff = any) */
JOBTALENTS gm_JobTalents[0x60] = {
    {{0, 0, 0, 0, 0}, 0},
    {{105, 105, 231, 231, 105}, 4},
    {{63, 63, 189, 189, 63}, 3},
    {{63, 63, 126, 126, 42}, 2},
    {{63, 42, 84, 84, 21}, 2},
    {{63, 21, 84, 84, 21}, 1},
    {{42, 21, 84, 84, 21}, 1},
    {{147, 105, 147, 105, 189}, 4},
    {{105, 63, 105, 63, 147}, 3},
    {{105, 42, 84, 63, 105}, 2},
    {{105, 21, 63, 42, 63}, 2},
    {{105, 21, 63, 21, 63}, 1},
    {{84, 21, 63, 21, 63}, 1},
    {{105, 126, 147, 105, 210}, 4},
    {{63, 84, 105, 63, 168}, 3},
    {{63, 63, 84, 63, 126}, 2},
    {{63, 63, 63, 21, 84}, 2},
    {{42, 63, 63, 21, 84}, 1},
    {{21, 63, 63, 21, 84}, 1},
    {{210, 168, 105, 105, 105}, 4},
    {{168, 126, 63, 63, 63}, 3},
    {{126, 105, 63, 42, 63}, 2},
    {{84, 84, 63, 21, 42}, 2},
    {{84, 84, 63, 21, 21}, 1},
    {{84, 84, 42, 21, 21}, 1},
    {{231, 105, 105, 105, 147}, 4},
    {{189, 63, 63, 63, 105}, 3},
    {{147, 63, 63, 42, 84}, 2},
    {{126, 21, 42, 42, 63}, 2},
    {{126, 21, 42, 42, 42}, 1},
    {{105, 21, 42, 42, 42}, 1},
    {{84, 105, 63, 84, 42}, 2},
    {{84, 105, 63, 84, 42}, 2},
    {{84, 105, 63, 84, 42}, 2},
    {{168, 189, 105, 105, 126}, 4},
    {{126, 147, 63, 63, 84}, 3},
    {{105, 105, 63, 63, 63}, 2},
    {{84, 105, 42, 21, 42}, 2},
    {{84, 105, 21, 21, 42}, 1},
    {{84, 84, 21, 21, 42}, 1},
    {{105, 105, 168, 210, 105}, 4},
    {{63, 63, 126, 168, 63}, 3},
    {{63, 63, 105, 126, 42}, 2},
    {{42, 21, 84, 126, 21}, 2},
    {{42, 21, 84, 105, 21}, 1},
    {{42, 21, 84, 84, 21}, 1},
    {{168, 210, 105, 105, 105}, 4},
    {{126, 168, 63, 63, 63}, 3},
    {{105, 126, 63, 63, 42}, 2},
    {{84, 126, 42, 21, 21}, 2},
    {{84, 126, 21, 21, 21}, 1},
    {{84, 105, 21, 21, 21}, 1},
    {{105, 105, 168, 210, 105}, 4},
    {{63, 63, 126, 168, 63}, 3},
    {{63, 63, 105, 126, 42}, 2},
    {{63, 21, 105, 84, 21}, 2},
    {{42, 21, 105, 84, 21}, 1},
    {{42, 21, 84, 84, 21}, 1},
    {{168, 210, 105, 105, 105}, 4},
    {{126, 168, 63, 63, 63}, 3},
    {{105, 126, 63, 63, 42}, 2},
    {{84, 126, 42, 21, 21}, 2},
    {{84, 126, 21, 21, 21}, 1},
    {{84, 105, 21, 21, 21}, 1},
    {{168, 210, 105, 105, 105}, 4},
    {{126, 168, 63, 63, 63}, 3},
    {{105, 126, 63, 63, 42}, 2},
    {{84, 126, 42, 21, 21}, 2},
    {{84, 126, 21, 21, 21}, 1},
    {{84, 105, 21, 21, 21}, 1},
    {{189, 168, 105, 105, 126}, 4},
    {{147, 126, 63, 63, 84}, 3},
    {{105, 105, 63, 42, 84}, 2},
    {{84, 105, 42, 21, 42}, 2},
    {{84, 84, 42, 21, 42}, 1},
    {{84, 84, 21, 21, 42}, 1},
    {{147, 147, 189, 105, 105}, 4},
    {{105, 105, 147, 63, 63}, 3},
    {{84, 84, 105, 42, 63}, 2},
    {{63, 84, 84, 21, 21}, 2},
    {{63, 63, 84, 21, 21}, 1},
    {{63, 63, 84, 21, 21}, 1},
    {{0, 0, 0, 0, 0}, 1},
    {{189, 147, 147, 105, 105}, 4},
    {{147, 105, 105, 63, 63}, 3},
    {{105, 84, 84, 42, 63}, 2},
    {{84, 63, 63, 21, 21}, 2},
    {{84, 63, 63, 21, 21}, 1},
    {{84, 63, 63, 21, 21}, 1},
    {{168, 189, 105, 105, 126}, 4},
    {{126, 147, 63, 63, 84}, 3},
    {{105, 105, 63, 42, 84}, 2},
    {{105, 84, 42, 21, 42}, 2},
    {{84, 84, 42, 21, 42}, 1},
    {{84, 84, 21, 21, 42}, 1},
    {{0, 0, 0, 0, 0},
     0}}; /* 0x61a688, the talents record per job (gm_GetJobTalents: jobs 0 .. 0x5e; the last record is zero) */
JOBTALENTS gm_TitleTalents[0x24] = {
    {{0, 0, 0, 0, 0}, 0},
    {{42, 0, 126, 126, 21}, 0},
    {{21, 0, 84, 84, 0}, 0},
    {{84, 84, 0, 0, 84}, 0},
    {{21, 42, 0, 0, 42}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{42, 0, 126, 126, 21}, 0},
    {{21, 0, 84, 84, 0}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{42, 0, 126, 126, 21}, 0},
    {{21, 0, 84, 84, 0}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{42, 42, 0, 0, 21}, 0},
    {{84, 84, 21, 21, 42}, 0},
    {{0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0}, 0},
    {{0, 0, 0, 0, 0},
     0}}; /* 0x61a8c8, the talents record per title (AICHAR.staffKind, gm_CreateCharacter); the records from 0x21 on are zero (the count is a reasoned guess: the table tiles the bytes up to gm_CurrencyRates) */
int gm_CurrencyRates[GM_CURRENCIES] = {
    32, 32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32}; /* 0x61a9a0, the rate per currency object, indexed by its prototype id - 0x3d (the code indexes from 0x61a8ac: VC6 folds the base; gm_PlayerFactor ..) */
const float gm_DesireRanges[476] = {
    2.0f,        3.0f,        2.0f,        3.0f,        2.0f,
    3.0f,        2.0f,        3.0f,        2.0f,        3.0f,
    2.0f,        3.0f,        2.0f,        3.0f,        2.0f,
    3.0f,        2.0f,        3.0f,        2.0f,        3.0f,
    2.0f,        3.0f,        2.0f,        3.0f,        2.0f,
    3.0f,        16.0f,       24.0f,       2.20000005f, 2.79999995f,
    2.4000001f,  3.0f,        2.0f,        3.0f,        2.29999995f,
    2.9000001f,  2.4000001f,  3.0f,        2.0f,        2.70000005f,
    2.29999995f, 2.9000001f,  2.5f,        3.0f,        2.0999999f,
    2.70000005f, 2.5f,        3.0f,        2.0f,        2.5999999f,
    2.4000001f,  3.0f,        2.4000001f,  3.0f,        16.0f,
    24.0f,       2.20000005f, 2.79999995f, 2.4000001f,  3.0f,
    2.0f,        3.0f,        2.29999995f, 2.9000001f,  2.4000001f,
    3.0f,        2.0f,        2.70000005f, 2.29999995f, 2.9000001f,
    2.5f,        3.0f,        2.0999999f,  2.70000005f, 2.5f,
    3.0f,        2.0f,        2.5999999f,  2.4000001f,  3.0f,
    2.4000001f,  3.0f,        16.0f,       24.0f,       2.20000005f,
    2.79999995f, 2.4000001f,  3.0f,        2.0f,        3.0f,
    2.29999995f, 2.9000001f,  2.4000001f,  3.0f,        2.0f,
    2.70000005f, 2.29999995f, 2.9000001f,  2.5f,        3.0f,
    2.0999999f,  2.70000005f, 2.5f,        3.0f,        2.0f,
    2.5999999f,  2.4000001f,  3.0f,        2.4000001f,  3.0f,
    16.0f,       24.0f,       2.29999995f, 2.79999995f, 2.29999995f,
    2.79999995f, 2.0f,        3.0f,        2.29999995f, 2.79999995f,
    2.4000001f,  3.0f,        2.20000005f, 2.9000001f,  2.29999995f,
    2.9000001f,  2.5f,        3.0f,        2.0f,        2.5999999f,
    2.4000001f,  2.79999995f, 2.20000005f, 2.79999995f, 2.4000001f,
    3.0f,        2.20000005f, 3.0f,        16.0f,       24.0f,
    2.29999995f, 2.79999995f, 2.29999995f, 2.79999995f, 2.0f,
    3.0f,        2.29999995f, 2.79999995f, 2.4000001f,  3.0f,
    2.20000005f, 2.9000001f,  2.29999995f, 2.9000001f,  2.5f,
    3.0f,        2.29999995f, 2.79999995f, 2.4000001f,  2.79999995f,
    2.20000005f, 2.79999995f, 2.29999995f, 2.79999995f, 2.4000001f,
    3.0f,        16.0f,       24.0f,       2.29999995f, 2.79999995f,
    2.29999995f, 2.79999995f, 2.0f,        3.0f,        2.29999995f,
    2.79999995f, 2.4000001f,  3.0f,        2.20000005f, 2.9000001f,
    2.20000005f, 2.70000005f, 2.5f,        3.0f,        2.5f,
    3.0f,        2.4000001f,  2.70000005f, 2.29999995f, 2.9000001f,
    2.20000005f, 2.79999995f, 2.0f,        3.0f,        16.0f,
    24.0f,       2.4000001f,  3.0f,        2.5f,        3.0f,
    2.0f,        3.0f,        2.0999999f,  2.9000001f,  2.5f,
    3.0f,        2.0f,        2.5f,        2.5f,        3.0f,
    2.5f,        3.0f,        2.5f,        3.0f,        2.20000005f,
    3.0f,        2.0f,        2.5999999f,  2.4000001f,  3.0f,
    2.20000005f, 3.0f,        16.0f,       24.0f,       2.29999995f,
    2.79999995f, 2.29999995f, 2.9000001f,  2.0f,        3.0f,
    2.0999999f,  2.9000001f,  2.20000005f, 2.70000005f, 2.0f,
    2.79999995f, 2.0999999f,  2.5999999f,  2.20000005f, 2.70000005f,
    2.20000005f, 2.70000005f, 2.20000005f, 2.70000005f, 2.29999995f,
    2.79999995f, 2.5f,        3.0f,        2.29999995f, 2.79999995f,
    16.0f,       24.0f,       2.5f,        2.9000001f,  2.4000001f,
    2.9000001f,  2.0f,        3.0f,        2.0999999f,  2.9000001f,
    2.0f,        2.9000001f,  2.0f,        2.5999999f,  2.5999999f,
    2.9000001f,  2.29999995f, 2.79999995f, 2.4000001f,  2.79999995f,
    2.20000005f, 2.79999995f, 2.29999995f, 2.79999995f, 2.5f,
    3.0f,        2.29999995f, 2.79999995f, 16.0f,       24.0f,
    2.5f,        2.9000001f,  2.29999995f, 2.79999995f, 2.0f,
    3.0f,        2.4000001f,  2.9000001f,  2.5f,        2.9000001f,
    2.0999999f,  2.9000001f,  2.0999999f,  2.79999995f, 2.0999999f,
    2.9000001f,  2.5f,        2.79999995f, 2.5999999f,  2.9000001f,
    2.5f,        3.0f,        2.29999995f, 2.79999995f, 2.29999995f,
    2.70000005f, 16.0f,       24.0f,       2.29999995f, 2.9000001f,
    2.29999995f, 3.0f,        2.0f,        3.0f,        2.4000001f,
    2.9000001f,  2.5f,        3.0f,        2.0999999f,  3.0f,
    2.0f,        2.70000005f, 2.0f,        2.9000001f,  2.29999995f,
    2.79999995f, 2.0f,        2.29999995f, 2.5999999f,  3.0f,
    2.0f,        2.4000001f,  2.29999995f, 2.70000005f, 16.0f,
    24.0f,       2.29999995f, 2.9000001f,  2.0999999f,  2.70000005f,
    2.0f,        3.0f,        2.4000001f,  2.9000001f,  2.5f,
    3.0f,        2.0999999f,  3.0f,        2.0f,        2.70000005f,
    2.29999995f, 2.9000001f,  2.0f,        2.79999995f, 2.0999999f,
    2.29999995f, 2.5999999f,  3.0f,        2.0f,        2.4000001f,
    2.29999995f, 2.70000005f, 16.0f,       24.0f,       2.29999995f,
    2.9000001f,  2.0999999f,  2.70000005f, 2.0f,        3.0f,
    2.4000001f,  2.9000001f,  2.5f,        3.0f,        2.0999999f,
    3.0f,        2.0f,        2.70000005f, 2.29999995f, 2.9000001f,
    2.0f,        2.79999995f, 2.0999999f,  2.29999995f, 2.5999999f,
    3.0f,        2.0f,        2.4000001f,  2.29999995f, 2.70000005f,
    16.0f,       24.0f,       2.0f,        3.0f,        2.0f,
    3.0f,        2.0f,        3.0f,        2.0f,        3.0f,
    2.0f,        3.0f,        2.0f,        3.0f,        2.0f,
    3.0f,        2.0f,        3.0f,        2.0f,        3.0f,
    2.0f,        3.0f,        2.0f,        3.0f,        2.0f,
    3.0f,        2.0f,        3.0f,        16.0f,       24.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f,        0.0f,        0.0f,        0.0f,        0.0f,
    0.0f}; /* 0x5ee160, per title group (gm_TitleGroup) the (low, high) range of each of the 14 desires' growth of a
              new character */
WORLD_BEGIN
int ai_CharCount;        /* 0x6f1bc0 */
/* 0x6f1bc5 (reguild: ai_OwnPlayer), the home town's slot of ai_Towns (the town records of init_LoadCityINI: its
   currency, laws and goods): not a player; never set but by a load, 0 in every game and the same on every machine
   (f3gmt's by place: its .bss block runs 0x6f1bb8 .. 0x6f1bf8) */
unsigned char ai_TownSlot;
WORLD_END
WORLD_RO_ALIAS(ai_TownSlot);
AIBLD_REF ai_MarketRef = WORLD_REF_NONE; /* 0x6f1bc8, the market building (gm_BuildQuery(1, 5, 10)) */
int ls_SpareInt = 0;       /* 0x6f1bcc */
char *gm_BQName = 0;       /* 0x6f1bd0 */
char gm_BQStopFirst = 0;   /* 0x6f1bd4 */
char gm_BQFirstCall = 0;   /* 0x6f1bd5, stop at the first, first call */
int gm_BQTested = 0;       /* 0x6f1bd8, the number of records tested */
int f3gm_ObjectCount = 0;  /* 0x6f1bdc, the number of object instances in use */
char gm_QueryFirst = 0;    /* 0x6f1be0 */
int gm_QueryScanned = 0;   /* 0x6f1be4, the number of records scanned */
char gm_QueryScanAll = 0;  /* 0x6f1be8 */
char gm_QueryChildren = 0; /* 0x6f1be9 */
char gm_QueryStopFirst =
    0; /* 0x6f1bea, first-step flag, scan all, descend into children, stop at the first */
AIBLD *gm_BQCursor = 0;    /* 0x6f1bf0, the current building of the query */
AIOBJ *gm_QueryCursor = 0; /* 0x6f1bf4, the current record */
WORLD_BEGIN
/* 0x6f1bf8 (reguild: ai_PlayerChar), the town's character "STADT" (init_InitTown), owner of the town's buildings and
   heir of the heirless: not a player, the same on every machine (the city file and the saves carry it) */
AICHAR *ai_TownChar;
WORLD_END
WORLD_RO_ALIAS(ai_TownChar);
unsigned short
    gm_KindObjNum; /* 0x76fdc4, common: tentative as in the original (the common block past LIBC's
                        .bss; gm_BuildKindObjects keeps it in a word register only when VC6 does not
                        know its place) */
int gm_TechTreeTimeVar;     /* 0x76fdc8 */
RTNODE gm_TreeNodes[64]; /* 0x76fde0, the family records ( */
int gm_TechTreeView; /* 0x770af0, the view of the tech tree form (gm_TechTreeWindow) */
unsigned short gm_aStartRankTree[64]; /* 0x770b00 */
int gm_CntNodeTree; /* 0x7d6a40, the number of family records */
AIOBJVIEW ai_ObjectViews[AI_MAX_OBJECTS];
AIOBJLINKS ai_ObjectLinks[AI_MAX_OBJECTS];
AIOBJ *ai_CharObjects[AI_MAX_CHARS];

/* a copy of a record outside ai_Chars (a fighter's, a window's) reads its original's list, found by the netId: the
   original's copy carried the head; one without an original reads an empty list */
AIOBJ **ai_CharObjectList(const AICHAR *c) {
  static AIOBJ *none;
  AICHAR *orig;

  if ((uintptr_t)c >= (uintptr_t)ai_Chars && (uintptr_t)c < (uintptr_t)(ai_Chars + AI_MAX_CHARS))
    return &ai_CharObjects[c - ai_Chars];
  orig = gm_FindChar((int)c->netId);
  none = 0;
  return orig != 0 ? &ai_CharObjects[orig - ai_Chars] : &none;
}
CHARACTER *ai_CharScenes[AI_MAX_CHARS];
/* the copies that have a body of their own outside the fights (cm_RunDuel's duellists, ai_KidnapContact's hostage) */
#define AI_SCENE_COPIES 4
static struct {
  const AICHAR *copy;
  CHARACTER *scene;
} ai_SceneCopies[AI_SCENE_COPIES];

void ai_SceneCopy(const AICHAR *copy, const AICHAR *from) {
  int i, free = -1;

  for (i = 0; i < AI_SCENE_COPIES; i++) {
    if (ai_SceneCopies[i].copy == copy)
      break;
    if (ai_SceneCopies[i].copy == 0 && free == -1)
      free = i;
  }
  if (i == AI_SCENE_COPIES)
    i = free;
  if (i == -1)
    abort();
  ai_SceneCopies[i].copy = from != 0 ? copy : 0;
  ai_SceneCopies[i].scene = from != 0 ? AI_SCENE(from) : 0;
}
CHARACTER **ai_SceneRef(const AICHAR *c) {
  static CHARACTER *none;
  CHARACTER **f;
  AICHAR *orig;
  int i;

  if ((uintptr_t)c >= (uintptr_t)ai_Chars && (uintptr_t)c < (uintptr_t)(ai_Chars + AI_MAX_CHARS))
    return &ai_CharScenes[c - ai_Chars];
  f = cm_FighterScene(c);
  if (f != 0)
    return f;
  for (i = 0; i < AI_SCENE_COPIES; i++)
    if (c != 0 && ai_SceneCopies[i].copy == c)
      return &ai_SceneCopies[i].scene;
  /* a copy without a body of its own had its character's, as AI_CHAR_OBJECTS; a made-up one (the duel's and the
     poker's opponents) none */
  orig = gm_FindChar((int)c->netId);
  none = 0;
  return orig != 0 ? &ai_CharScenes[orig - ai_Chars] : &none;
}
unsigned char ai_CharSelected[AI_MAX_CHARS];
unsigned char *ai_SelectedRef(const AICHAR *c) {
  static unsigned char none;
  unsigned char *f;

  if ((uintptr_t)c >= (uintptr_t)ai_Chars && (uintptr_t)c < (uintptr_t)(ai_Chars + AI_MAX_CHARS))
    return &ai_CharSelected[c - ai_Chars];
  f = cm_FighterSelected(c);
  if (f != 0)
    return f;
  none = 0;
  return &none;
}
int gm_QueryDepth_gxu7;        /* 0x7e3f38, the depth of the child stack */
int f3gmt_NOffers_cnt;           /* 0x7e3f3c, the number of offers */
AISTORE gm_Offers_xx7
    [88]; /* 0x7e4b20, the offers (ai.h's AISTORE rows of 6 ints: building, market, goods object, supply, price float, flag) */
AIOBJ *f3gmt_QueryChildStack
    [20488]; /* 0x8753e0, the child stack of gm_QueryNext (the child lists still to walk) */
unsigned gm_KindObjs[732];          /* 0x889400 */
int f3gmt_TreeRanks;                   /* 0x889f70 */
GMPLAYERVIEW gm_PlayerViews[AI_PLAYER_RECORDS];
int gm_ClassBuildingTbl[32];           /* 0x875360 */
GMPOINT gm_TownInhabitants[GM_TOWNS][GM_YEAR_POINTS]; /* where ai_Towns kept them at +0x64 */

void gm_SaveQueries(GMQUERIES *q) {
  int i;

  q->bqCursor = gm_BQCursor;
  q->bqName = gm_BQName;
  q->bqId = gm_BQId;
  q->bqTested = gm_BQTested;
  q->bqMaster = gm_BQMaster;
  q->bqOwner = gm_BQOwner;
  q->bqType = gm_BQType;
  q->bqClass = gm_BQClass;
  q->bqStopFirst = gm_BQStopFirst;
  q->bqFirstCall = gm_BQFirstCall;
  q->qCursor = gm_QueryCursor;
  q->qType = gm_QueryType;
  q->qOwner = gm_QueryOwner;
  q->qScanned = gm_QueryScanned;
  q->qDepth = gm_QueryDepth_gxu7;
  q->qOwnerNo = gm_QueryOwnerNo;
  q->qKind = gm_QueryKind;
  q->qFirst = gm_QueryFirst;
  q->qScanAll = gm_QueryScanAll;
  q->qChildren = gm_QueryChildren;
  q->qStopFirst = gm_QueryStopFirst;
  if (q->qDepth > GM_SAVED_QUERY_DEPTH)
    err_Message("gm_SaveQueries(): the object query is nested too deep");
  for (i = 0; i < q->qDepth && i < GM_SAVED_QUERY_DEPTH; i++)
    q->qStack[i] = f3gmt_QueryChildStack[i];
  q->evCursor = main_CursorPtr;
  q->evId = he_FindId;
  q->evFrom = he_FindFrom;
  q->evUnused = he_FindUnused;
  q->evChr = he_FindChr;
  q->evKind = he_FindKind;
  q->evFirst = he_FindFirst;
  q->evOrdered = he_FindOrdered;
  q->evAfter = he_FindAfter;
}

void gm_RestoreQueries(const GMQUERIES *q) {
  int i;

  gm_BQCursor = q->bqCursor;
  gm_BQName = q->bqName;
  gm_BQId = q->bqId;
  gm_BQTested = q->bqTested;
  gm_BQMaster = q->bqMaster;
  gm_BQOwner = q->bqOwner;
  gm_BQType = q->bqType;
  gm_BQClass = q->bqClass;
  gm_BQStopFirst = q->bqStopFirst;
  gm_BQFirstCall = q->bqFirstCall;
  gm_QueryCursor = q->qCursor;
  gm_QueryType = q->qType;
  gm_QueryOwner = q->qOwner;
  gm_QueryScanned = q->qScanned;
  gm_QueryDepth_gxu7 = q->qDepth;
  gm_QueryOwnerNo = q->qOwnerNo;
  gm_QueryKind = q->qKind;
  gm_QueryFirst = q->qFirst;
  gm_QueryScanAll = q->qScanAll;
  gm_QueryChildren = q->qChildren;
  gm_QueryStopFirst = q->qStopFirst;
  for (i = 0; i < q->qDepth && i < GM_SAVED_QUERY_DEPTH; i++)
    f3gmt_QueryChildStack[i] = q->qStack[i];
  main_CursorPtr = q->evCursor;
  he_FindId = q->evId;
  he_FindFrom = q->evFrom;
  he_FindUnused = q->evUnused;
  he_FindChr = q->evChr;
  he_FindKind = q->evKind;
  he_FindFirst = q->evFirst;
  he_FindOrdered = q->evOrdered;
  he_FindAfter = q->evAfter;
}
