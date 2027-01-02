/* The port's check of the Derived caches (include/cachecheck.h, docs/world.md): each is recomputed from the World into
   scratch and compared with the live one. A cache whose source cannot be recomputed (a walk's path, searched against
   the bodies of its start) is checked for what must hold of it. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "ai.h"
#include "ai_bld.h"
#include "ch.h"
#include "d3.h"
#include "d3_fl.h"
#include "f3gm.h"
#include "he.h"
#include "menu.h" /* the wind */
#include "crash.h"
#include "netsum.h"
#include "cachecheck.h"

static int cc_On;
static unsigned cc_Minutes;
static LONGLONG cc_Ticks;

void cachecheck_Configure(const char *cmd) { cc_On = strstr(cmd, "CACHECHECK") != 0; }

/* the first difference ends the game: crash_Panic traces the message and writes the crash record */
static void cc_Fail(const char *fmt, ...) {
  char msg[400];
  int n;
  va_list ap;

  n = sprintf(msg, "cachecheck: year %d %02u:%02d: ", ai_Clock.year, ai_Clock.hour, ai_Clock.min);
  va_start(ap, fmt);
  n += vsnprintf(msg + n, sizeof(msg) - n, fmt, ap);
  va_end(ap);
  crash_Panic(msg, (unsigned)n);
}

/* an id's record, as gm_FindById finds it: a character first, then a building, then an object */
typedef struct CCID {
  int id, slot;
} CCID;

static CCID cc_CharIds[AI_MAX_CHARS], cc_BldIds[256], cc_ObjIds[AI_MAX_OBJECTS];
static int cc_NChars, cc_NBlds, cc_NObjs;

static int cc_IdOrder(const void *a, const void *b) {
  const CCID *x = a, *y = b;

  return x->id < y->id ? -1 : x->id > y->id ? 1 : x->slot - y->slot;
}

/* the lowest slot of the id, the one gm_FindById's walk meets first */
static int cc_Find(const CCID *t, int n, int id) {
  int lo = 0, hi = n;

  while (lo < hi) {
    int mid = (lo + hi) / 2;

    if (t[mid].id < id)
      lo = mid + 1;
    else
      hi = mid;
  }
  return lo < n && t[lo].id == id ? t[lo].slot : -1;
}

/* a holder as one number: a character's slot, 0x1000 + a building's, 0x2000 + an object's; -1 none */
#define CC_BLD 0x1000
#define CC_OBJ 0x2000
static int cc_Holder[AI_MAX_OBJECTS];
static unsigned short cc_Held[CC_OBJ + AI_MAX_OBJECTS];
static unsigned char cc_Seen[AI_MAX_OBJECTS];

static void cc_WalkList(AIOBJ *head, int holder, const char *list) {
  AIOBJ *o;
  int n = 0, k;

  for (o = head; o != 0; o = AI_OBJ_LINKS(o)->next) {
    k = (int)(o - ai_Objects);
    if (o->proto == 0)
      cc_Fail("%s of %#x holds the free object slot %d", list, holder, k);
    if (cc_Seen[k])
      cc_Fail("%s of %#x reaches object %d (id %d) again", list, holder, k, o->objId);
    cc_Seen[k] = 1;
    if (cc_Holder[k] != holder)
      cc_Fail("%s of %#x holds object %d (id %d), whose heldBy %d names %#x", list, holder, k, o->objId, o->heldBy,
              cc_Holder[k]);
    n++;
  }
  if (n != cc_Held[holder]) {
    for (k = 0; k < AI_MAX_OBJECTS; k++)
      if (cc_Holder[k] == holder && !cc_Seen[k])
        break;
    cc_Fail("%s of %#x holds %d objects, %d name it by heldBy (object %d, id %d, proto %d, not in it)", list, holder,
            n, cc_Held[holder], k, k < AI_MAX_OBJECTS ? ai_Objects[k].objId : -1,
            k < AI_MAX_OBJECTS ? ai_Objects[k].proto : -1);
  }
}

/* ai_BuildingObjects, ai_ObjectLinks, ai_CharObjects (ls.c ls_FixupAfterLoad builds them from heldBy) and
   f3gm_ObjectCount. Their order is not recomputed: a load's is the slots', play's the order of the appends */
static void cc_ObjectLists(void) {
  int i, k, used = 0;

  cc_NChars = cc_NBlds = cc_NObjs = 0;
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != 0xffff)
      cc_CharIds[cc_NChars++] = (CCID){(int)ai_Chars[i].netId, i};
  for (i = 0; i < 256; i++)
    if (ai_Buildings[i].type != 0)
      cc_BldIds[cc_NBlds++] = (CCID){ai_Buildings[i].id, i};
  for (i = 0; i < AI_MAX_OBJECTS; i++)
    if (ai_Objects[i].proto != 0) {
      cc_ObjIds[cc_NObjs++] = (CCID){ai_Objects[i].objId, i};
      used++;
    }
  if (used != f3gm_ObjectCount)
    cc_Fail("f3gm_ObjectCount %d, %d object records in use", f3gm_ObjectCount, used);
  qsort(cc_CharIds, cc_NChars, sizeof(CCID), cc_IdOrder);
  qsort(cc_BldIds, cc_NBlds, sizeof(CCID), cc_IdOrder);
  qsort(cc_ObjIds, cc_NObjs, sizeof(CCID), cc_IdOrder);
  memset(cc_Held, 0, sizeof(cc_Held));
  memset(cc_Seen, 0, sizeof(cc_Seen));
  for (i = 0; i < AI_MAX_OBJECTS; i++) {
    cc_Holder[i] = -1;
    if (ai_Objects[i].proto == 0 || ai_Objects[i].heldBy == -1)
      continue;
    if ((k = cc_Find(cc_CharIds, cc_NChars, ai_Objects[i].heldBy)) >= 0)
      cc_Holder[i] = k;
    else if ((k = cc_Find(cc_BldIds, cc_NBlds, ai_Objects[i].heldBy)) >= 0)
      cc_Holder[i] = CC_BLD + k;
    else if ((k = cc_Find(cc_ObjIds, cc_NObjs, ai_Objects[i].heldBy)) >= 0)
      cc_Holder[i] = CC_OBJ + k;
    if (cc_Holder[i] >= 0)
      cc_Held[cc_Holder[i]]++;
  }
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != 0xffff)
      cc_WalkList(ai_CharObjects[i], i, "ai_CharObjects");
  for (i = 0; i < 256; i++)
    if (ai_Buildings[i].type != 0)
      cc_WalkList(AI_BLD_OBJECTS(&ai_Buildings[i]), CC_BLD + i, "ai_BuildingObjects");
  for (i = 0; i < AI_MAX_OBJECTS; i++)
    if (ai_Objects[i].proto != 0)
      cc_WalkList(AI_OBJ_LINKS(&ai_Objects[i])->list, CC_OBJ + i, "ai_ObjectLinks.list");
  for (i = 0; i < AI_MAX_OBJECTS; i++)
    if (cc_Holder[i] >= 0 && !cc_Seen[i])
      cc_Fail("object %d (id %d) held by %#x is in no list", i, ai_Objects[i].objId, cc_Holder[i]);
}

/* AIOBJ cart.job: the transport event that names the cart by fromId (ls.c ls_FixupAfterLoad) */
static void cc_CartJobs(void) {
  const HEEVENT *e;
  const AIOBJ *o;
  int i, k;

  for (i = 0; i < AI_MAX_OBJECTS; i++) {
    o = &ai_Objects[i];
    if (o->proto == 0 || ai_ObjProtos[o->proto].type != 0x1d || o->cart.job == 0)
      continue;
    e = he_EventOf(o->cart.job);
    if (e == 0 || e->kind != HE_TRANSPORT || e->fromId != o->objId)
      cc_Fail("cart.job of object %d (id %d) names event %d of kind %d, from %d", i, o->objId,
              e != 0 ? e->id : -1, e != 0 ? e->kind : -1, e != 0 ? e->fromId : -1);
  }
  for (i = 0; i < HE_EVENTS; i++) {
    e = &he_Evts[i];
    if (e->kind != HE_TRANSPORT || (k = cc_Find(cc_ObjIds, cc_NObjs, e->fromId)) < 0)
      continue;
    o = &ai_Objects[k];
    if (ai_ObjProtos[o->proto].type == 0x1d && he_EventOf(o->cart.job) != e)
      cc_Fail("transport event %d names cart %d (id %d), whose cart.job names another", e->id, k, o->objId);
  }
}

/* ai_DefaultEffect by ai_Wind at its last update (shot.c ai_UpdateWind, which the minute ran before) */
static void cc_Wind(void) {
  const WIND *s = &ai_Wind;
  float scale;

  if (s->hour < 0 || s->hour >= 24)
    return;
  scale = ((float)sin(s->angle) + 1.0f) * s->gust[s->hour] * 0.5f + s->base[s->hour];
  if (ai_DefaultEffect.pos.x != s->dirX[s->hour] || ai_DefaultEffect.pos.y != 0 ||
      ai_DefaultEffect.pos.z != s->dirZ[s->hour] || ai_DefaultEffect.scale != scale)
    cc_Fail("ai_DefaultEffect (%g %g %g, scale %g), the wind of hour %d gives (%g 0 %g, scale %g)",
            ai_DefaultEffect.pos.x, ai_DefaultEffect.pos.y, ai_DefaultEffect.pos.z, ai_DefaultEffect.scale, s->hour,
            s->dirX[s->hour], s->dirZ[s->hour], scale);
}

/* ai_ObjPrices: computed again (f3gmt.c gm_ComputePrices writes nothing else) and put back */
static void cc_Prices(void) {
  static AIOBJPRICE live[AI_OBJECT_TYPES];
  int i;

  memcpy(live, ai_ObjPrices, sizeof(live));
  gm_ComputePrices();
  for (i = 0; i < AI_OBJECT_TYPES; i++)
    if (memcmp(&live[i], &ai_ObjPrices[i], sizeof(AIOBJPRICE)) != 0) {
      memcpy(ai_ObjPrices, live, sizeof(live));
      cc_Fail("ai_ObjPrices[%d] differs from gm_ComputePrices'", i);
    }
  memcpy(ai_ObjPrices, live, sizeof(live));
}

/* the town floor's divide maps (d3_fl.c d3fl_DivideInto), which map_Pick reads the ground from */
static void cc_Divide(void) {
  static unsigned char *scratch[3];
  static int size;
  D3FLMAP *map = d3_Scenes_afa5[D3_DEFAULT_SCENE].map;
  int l, n, k;

  if (map == 0)
    return;
  if (size != map->size) {
    for (l = 0; l < 3; l++) {
      free(scratch[l]);
      scratch[l] = malloc((size_t)(map->size >> l) * (size_t)(map->size >> l));
    }
    size = map->size;
  }
  d3fl_DivideInto(map, scratch);
  for (l = 0; l < 3; l++) {
    n = (size >> l) * (size >> l);
    for (k = 0; k < n; k++)
      if (scratch[l][k] != map->divide[l][k])
        cc_Fail("the town floor's divide map %d at %d is %#x, its heights and types give %#x", l, k,
                map->divide[l][k], scratch[l][k]);
  }
}

/* The town's walk map (d3_sm.c d3sm_Build): its ground types, heights, origin and cell size. A build stamps the town
   scene's objects where they then stand, and the carts among them move on, so a build at a later minute differs from
   the live map (by a few cells within the hour). Each build is checked against one into scratch at once; at each
   minute the map is still as built: the path searches write their marks back (ch.c ch_RestoreGround), and nothing
   else writes it */
static D3SM cc_Town;
static D3SM *cc_TownOf;

static void cc_TownCompare(const D3SM *live, const char *when) {
  int k, n = live->size * live->size;

  if (live->size != cc_Town.size)
    cc_Fail("the town's walk map has %d cells a side, %d %s", live->size, cc_Town.size, when);
  if (memcmp(&live->origin, &cc_Town.origin, sizeof(live->origin)) != 0 ||
      memcmp(&live->cell, &cc_Town.cell, sizeof(live->cell)) != 0)
    cc_Fail("the town's walk map has origin (%g %g %g) and cell (%g %g %g), (%g %g %g) and (%g %g %g) %s",
            live->origin.x, live->origin.y, live->origin.z, live->cell.x, live->cell.y, live->cell.z,
            cc_Town.origin.x, cc_Town.origin.y, cc_Town.origin.z, cc_Town.cell.x, cc_Town.cell.y, cc_Town.cell.z,
            when);
  for (k = 0; k < n; k++)
    if (live->entries[k].type != cc_Town.entries[k].type || live->data[k] != cc_Town.data[k])
      cc_Fail("the town's walk map at %d %d has type %d and height %d, %d and %d %s", k % live->size,
              k / live->size, live->entries[k].type, live->data[k], cc_Town.entries[k].type, cc_Town.data[k], when);
}

void cachecheck_TownBuilt(void) {
  D3SM *live = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;
  LARGE_INTEGER t0, t1;
  int cur;

  if (!cc_On || live == 0 || live->entries == 0 || live->data == 0)
    return;
  QueryPerformanceCounter(&t0);
  if (cc_Town.size != live->size) {
    free(cc_Town.entries);
    free(cc_Town.data);
    cc_Town.size = live->size;
    cc_Town.entries = malloc((size_t)live->size * (size_t)live->size * sizeof(D3SMENTRY));
    cc_Town.data = malloc((size_t)live->size * (size_t)live->size);
  }
  cc_Town.mask = live->mask;
  /* as cm.c cm_RebuildTownGround builds it: d3sm_Build stamps the selected scene's objects */
  cur = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  d3sm_Build(&cc_Town, d3_Terrain);
  d3if_SelectScene(cur, 1);
  cc_TownCompare(live, "built into scratch");
  cc_TownOf = live;
  QueryPerformanceCounter(&t1);
  cc_Ticks += t1.QuadPart - t0.QuadPart;
}

void cachecheck_TownLoaded(void) {
  D3SM *live = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;
  size_t n;

  if (!cc_On || live == 0 || live->entries == 0 || live->data == 0)
    return;
  n = (size_t)live->size * (size_t)live->size;
  if (cc_Town.size != live->size) {
    free(cc_Town.entries);
    free(cc_Town.data);
    cc_Town.size = live->size;
    cc_Town.entries = malloc(n * sizeof(D3SMENTRY));
    cc_Town.data = malloc(n);
  }
  cc_Town.mask = live->mask;
  cc_Town.origin = live->origin;
  cc_Town.cell = live->cell;
  memcpy(cc_Town.entries, live->entries, n * sizeof(D3SMENTRY));
  memcpy(cc_Town.data, live->data, n);
  cc_TownOf = live;
}

static void cc_TownMap(void) {
  D3SM *live = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;

  /* ch_Reset forgets the town's ground until the next build saves it (ch.c ch_SaveTownGround) */
  if (live != 0 && live == cc_TownOf && ch_Saved0 != 0)
    cc_TownCompare(live, "at its build");
}

/* ch_WalkPaths: searched at the walk's start, not to be recomputed. A walk holds a path only while it follows it
   (it walks on without one to its dest, chwalk.c ch_ActWalk), and then is at one of its cells */
static void cc_WalkPaths(void) {
  const CHACTION *a;
  int i;

  for (i = 0; i < CH_QUEUE; i++) {
    a = &ch_Queue[i];
    if (!a->inUse || (a->type != 0x2d && a->type != 0x3a) || CH_WALK_PATH(a) == 0)
      continue;
    if (a->walk.pathLen <= 0 || a->walk.cur < 0 || a->walk.cur > a->walk.pathLen)
      cc_Fail("walk action %d of type %#x is at cell %d of its path's %d", i, a->type, a->walk.cur,
              a->walk.pathLen);
  }
}

/* a shared body's engine object in the town or a fight, which follows the body and which the walks read */
static void cc_Models(void) {
  const CHARACTER *ch = ch_ModelApart();

  if (ch != 0)
    cc_Fail("body %d's model %s stands at %a %a %a, angle %a, apart from the body at %a %a %a, angle %a", ch->id,
            CH_OBJ(ch)->name, CH_OBJ(ch)->pos.x, CH_OBJ(ch)->pos.y, CH_OBJ(ch)->pos.z, CH_OBJ(ch)->rotation.y,
            ch->pos.x, ch->pos.y, ch->pos.z, ch->rot.y);
}

/* the motion table's shapes of a shared body's animations against the engine's cache, where both hold one */
static void cc_Shapes(void) {
  const char *what;
  const CHARACTER *ch = ch_ShapeApart(&what);

  if (ch != 0)
    cc_Fail("body %d's animation (set %s): the engine's cache has %s", ch->id, ch->animSet, what);
}

void cachecheck_Minute(void) {
  LARGE_INTEGER t0, t1, f;

  if (!cc_On)
    return;
  QueryPerformanceCounter(&t0);
  cc_ObjectLists();
  cc_CartJobs();
  cc_Wind();
  /* from the prototypes alone, which play never changes: once a day */
  if (ai_Clock.hour == 6 && ai_Clock.min == 0)
    cc_Prices();
  cc_Divide();
  cc_WalkPaths();
  cc_TownMap();
  cc_Models();
  cc_Shapes();
  QueryPerformanceCounter(&t1);
  cc_Ticks += t1.QuadPart - t0.QuadPart;
  if (++cc_Minutes % 600 == 0) {
    QueryPerformanceFrequency(&f);
    netsum_Trace("cachecheck: %u minutes, %.3f ms a minute", cc_Minutes,
                 (double)cc_Ticks * 1000.0 / (double)f.QuadPart / cc_Minutes);
  }
}

