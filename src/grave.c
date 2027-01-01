/* grave.c -- The graveyard: graves, the graveyard record and orders, grave moves and raisings, seances. */
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gv.h"
#include "grave.h"
#include "am.h" /* the decision callbacks ai_Decide* of gv_Decisions (AIDEC.fn) */
#include "d3_types.h" /* D3COLOR, for d3_tools.h */
#include "d3_tools.h"
#include "data_views.h"

#include "amt_types.h"
#include "ls.h"
#include "ahm.h"
#include "ai.h"
#include "amt.h"
#include "anm.h"
#include "cm.h"
#include "d3_snd.h"
#include "f3gm.h"
#include "he.h"
#include "hst.h"
#include "io_text.h"
#include "main.h"
#include "mem.h"
#include "sblib.h"
#include "sv.h"
#include "tr.h"
#include "mission.h"
#include "lc.h"
#include "vfs.h"
#include "d3_interface.h"
#include "d3_pose.h"
#include "d3_engine.h"
#include "menu.h"
#include "simrng.h" /* the port's: the simulation's generator */
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */

extern const float gv_SaleShares[];
extern const float gv_GraveWear[];

/* unit split: the declarations of gv before the moved functions */

/* the lists' entries by the size and the yard's level */
static const int *const gv_ListEntries[4] = {gv_ListEntries0, gv_ListEntries1, gv_ListEntries2, gv_ListEntries3};
#define GV_YARDS ((int)(sizeof(gv_Yards) / sizeof(gv_Yards[0])))

/* a grave's slot keeps its generation, which the entries' references to it name */
static void gv_ClearGrave(GVGRAVE *z) {
  unsigned short generation = z->generation;

  memset(z, 0, sizeof(*z));
  z->generation = generation;
  z->id = -1;
}

static void gv_CopyGrave(GVGRAVE *d, const GVGRAVE *s) {
  unsigned short generation = d->generation;

  *d = *s;
  d->generation = generation;
}

GVENTRY *gv_List(GVYARD *g, int size) {
  int i, first;

  if (g->level < 1 || g->level > 3 || gv_ListEntries[size][g->level] == 0)
    return 0;
  first = 0;
  for (i = 0; i < size; i++)
    first += gv_ListEntries[i][g->level];
  return &gv_YardEntries(g)[first];
}

/* 0x4ef3c0, the number of small (0x44-byte) graves of the graveyard building o by its type's level (AIBLDPROTO +0x247) and the
   sizes in use (GVYARD.open): level 1: 8, 16 with open[1]; level 2: 12 / 24 with open[1], + 8 with open[2]; else 16 / 32 with
   open[1], + 16 with open[2], + 8 with open[3] */

int gv_GraveCount(AIBLD *bld) {
  const AIBLDPROTO *bt;
  GVYARD *g;
  int n;

  bt = &ai_BldProtos[bld->type];
  g = gv_Yard(bld);
  if (bt->level == 1) {
    n = 8;
    if (g->open[1] == 1)
      return 0x10;
  } else if (bt->level == 2) {
    n = 0xc;
    if (g->open[1] == 1)
      n = 0x18;
    if (g->open[2] == 1)
      n = n + 8;
  } else {
    n = 0x10;
    if (g->open[1] == 1)
      n = 0x20;
    if (g->open[2] == 1)
      n = n + 0x10;
    if (g->open[3] == 1)
      n = n + 8;
  }
  return n;
}
/* 0x4ef440, how many of the graves of gv_GraveCount are in use (GVYARD.graves, GVGRAVE.id not -1) */

int gv_GravesInUse(AIBLD *bld) {
  GVGRAVE *g;
  int n, cnt;

  n = gv_GraveCount(bld);
  cnt = 0;
  if (n == 0)
    return 0;
  if (n > 0) {
    g = gv_YardGraves(gv_Yard(bld));
    do {
      if (g->id != -1)
        cnt++;
      g++;
      n--;
    } while (n != 0);
  }
  return cnt;
}
/* 0x4ef470, the number of grave entries (GVYARD.entries, 0x14 bytes each) the graveyard building o has in use, as gv_GraveCount
   by its type's level and GVYARD.open: level 1: 8, 12 with open[1]; level 2: 12 / 18 with open[1], + 2 with open[2]; else
   16 / 24 with open[1], + 4 with open[2], + 2 with open[3] (each open size adds its entries, gv_AllocGraveyard) */

int gv_EntryCount(AIBLD *bld) {
  const AIBLDPROTO *bt;
  GVYARD *g;
  int n;

  bt = &ai_BldProtos[bld->type];
  g = gv_Yard(bld);
  if (bt->level == 1) {
    n = 8;
    if (g->open[1] == 1)
      return 0xc;
  } else if (bt->level == 2) {
    n = 0xc;
    if (g->open[1] == 1)
      n = 0x12;
    if (g->open[2] == 1)
      n = n + 2;
  } else {
    n = 0x10;
    if (g->open[1] == 1)
      n = 0x18;
    if (g->open[2] == 1)
      n = n + 4;
    if (g->open[3] == 1)
      n = n + 2;
  }
  return n;
}
/* 0x4ef4f0, 1 unless the part i (0 .. 3) of the record r is missing (the pointer at +8 + 4 * i is 0 or the flag byte at +0x18 + i is 0) */

int gv_SizeOpen(GVYARD *g, int i) {

  if (i == 0) {
    if (gv_List(g, 0) == 0 || g->open[0] == 0)
      return 0;
  } else if (i == 1) {
    if (gv_List(g, 1) == 0 || g->open[1] == 0)
      return 0;
  } else if (i == 2) {
    if (gv_List(g, 2) == 0 || g->open[2] == 0)
      return 0;
  } else if (i == 3 && (gv_List(g, 3) == 0 || g->open[3] == 0))
    return 0;
  return 1;
}
/* 0x4ef570, the entry n (0x14 bytes) of the list i (0 .. 3, the grave size) of the graveyard record r, when that size is open
   (gv_SizeOpen) and n is below the size's entry count for the record's kind (list 0: 8 / 12 / 16, list 1: 4 / 6 / 8,
   list 2: - / 2 / 4, list 3: - / - / 2 for kind 1 / 2 / 3); 0 when r->kind is not 1 .. 3 or n is out of range */

GVENTRY *gv_ListEntry(GVYARD *r, int i, unsigned char n) {
  GVYARD *g =
      r; /* the original reads the yard through a local copy (r read directly: 20 bytes shorter, draft) */
  int kind;

  kind = g->level;
  if (kind < 1 || kind > 3)
    return 0;
  if (i == 0) {
    if (gv_SizeOpen(r, i) == 0)
      return 0;
    if (kind == 1 && n >= 8)
      return 0;
    if (kind == 2 && n >= 0xc)
      return 0;
    if (kind == 3 && n >= 0x10)
      return 0;
    return &gv_List(g, 0)[n];
  }
  if (i == 1) {
    if (gv_SizeOpen(r, i) == 0)
      return 0;
    if (kind == 1 && n >= 4)
      return 0;
    if (kind == 2 && n >= 6)
      return 0;
    if (kind == 3 && n >= 8)
      return 0;
    return &gv_List(g, 1)[n];
  }
  if (i == 2) {
    if (gv_SizeOpen(r, i) == 0)
      return 0;
    if (kind == 1)
      return 0;
    if (kind == 2 && n >= 2)
      return 0;
    if (kind == 3 && n >= 4)
      return 0;
    return &gv_List(g, 2)[n];
  }
  if (i == 3) {
    if (gv_SizeOpen(r, i) == 0)
      return 0;
    if (kind == 1)
      return 0;
    if (kind == 2)
      return 0;
    if (kind == 3 && n >= 2)
      return 0;
    return &gv_List(g, 3)[n];
  }
  return 0;
}
/* 0x4ef6b0, the index of the entry e (GVENTRY, its size the list 0 .. 3) within its list of the graveyard record r (GVYARD.lists); -1 for another list */

int gv_EntryIndex(GVYARD *g, GVENTRY *e) {
  if (e->size == 0)
    return e - gv_List(g, 0);
  if (e->size == 1)
    return e - gv_List(g, 1);
  if (e->size == 2)
    return e - gv_List(g, 2);
  if (e->size == 3)
    return e - gv_List(g, 3);
  return -1;
}
/* 0x4ef710, 1 when the entry b is held by the character a (GVENTRY.familyId == AICHAR.familyId) and the holder is not
   0x7fff */

int gv_EntryHeldBy(void *a, GVENTRY *e) {
  AICHAR *ch = a;
  unsigned short v;

  v = ch->familyId;
  if (e->familyId == v && v != 0x7fff)
    return 1;
  return 0;
}
/* 0x4ef740, 1 when the +4 word of a (the callers' character or entry) equals the entry's id */

int gv_EntrySameId(void *a, GVENTRY *e) { return e->id == ((int *)a)[1]; }
/* 0x4ef760 */

int gv_EntryIsFree(void *a, GVENTRY *e) {
  (void)a;
  return e->id == -1;
}
/* 0x4ef770 */

int gv_EntryIsUsed(void *a, GVENTRY *e) {
  (void)a;
  return e->id != -1;
}
/* 0x4ef780, 1 when the id a[0] is in the graves of the entry e (gv_EntryCounts[e->size] of them) */

int gv_EntryHasId(void *a, GVENTRY *e) {
  GVGRAVE *graves = gv_GraveOf(e->grave);
  int i;

  for (i = 0; i < gv_EntryCounts[e->size]; i++)
    if (graves[i].id == *(int *)a)
      return 1;
  return 0;
}
/* 0x4ef7c0, the first entry (GVENTRY) of the list l (the grave size 0 .. 3; 0xff: all entries, GVYARD.entries) of the
   graveyard building o after the entry `after` (0: from the start) for which cb (a, entry) is true (no cb: any); the list
   ends after gv_ListEntries<l>[level] entries (0xff: gv_EntryCount); 0 when none or the size is not open (gv_SizeOpen).
   after walks as the cursor (the original keeps the two in one register) */

GVENTRY *gv_FindEntry(void *a, AIBLD *bld, GVENTRY *after, GVENTRYTEST cb, int l) {
  const AIBLDPROTO *bt;
  GVYARD *g;
  GVENTRY *end;

  bt = &ai_BldProtos[bld->type];
  g = gv_Yard(bld);
  if (l != 0xff && gv_SizeOpen(g, l) == 0)
    return 0;
  if (l == 0)
    end = gv_List(g, 0) + gv_ListEntries0[bt->level];
  else if (l == 1)
    end = gv_List(g, 1) + gv_ListEntries1[bt->level];
  else if (l == 2)
    end = gv_List(g, 2) + gv_ListEntries2[bt->level];
  else if (l == 3)
    end = gv_List(g, 3) + gv_ListEntries3[bt->level];
  else if (l == 0xff)
    end = gv_YardEntries(g) + gv_EntryCount(bld);
  else
    return 0;
  if (after == 0) {
    if (l == 0)
      after = gv_List(g, 0);
    else if (l == 1)
      after = gv_List(g, 1);
    else if (l == 2)
      after = gv_List(g, 2);
    else if (l == 3)
      after = gv_List(g, 3);
    else
      after = gv_YardEntries(g);
  } else
    after++;
  for (; after < end; after++) {
    if (cb == 0 || cb(a, after) != 0)
      return after;
  }
  return 0;
}
/* 0x4ef900, the first entry of the list 0xff of the object o whose +4 word is the callback's (0x4ef780) match for the entry e; 0 when e is 0 or e[0] is -1 */

GVENTRY *gv_LoadGraveyard(AIBLD *o, int *e) {
  if (e != 0 && e[0] != -1)
    return gv_FindEntry(e, o, 0, gv_EntryHasId, 0xff);
  return 0;
}
/* 0x4ef930, a random used grave (GVYARD.graves, first word not -1) of the graveyard building o, searched cyclically from a
   random start among its gv_GraveCount small graves; 0 when none or o is no graveyard (kind 0x1d) of level 1 .. 3 */

GVGRAVE *gv_RandomGrave(AIBLD *bld) {
  const AIBLDPROTO *bt;
  GVYARD *g;
  int n, k, i;

  bt = &ai_BldProtos[bld->type];
  g = gv_Yard(bld);
  if (bt->kind == gt_FRIEDHOF && bt->level >= 1 && bt->level <= 3) {
    n = gv_GraveCount(bld);
    i = util_Random(n);
    k = n;
    if (n != 0) {
      do {
        if (gv_YardGraves(g)[i].id != -1)
          return &gv_YardGraves(g)[i];
        k--;
        i = (i + 1) % n;
      } while (k != 0);
    }
  }
  return 0;
}
/* 0x4ef9c0, buries up to n new dead persons in the free entries of the smallest graves (list 0, gv_EntryIsFree) of the
   graveyard building o (kind 0x1d, level 1 .. 3): each grave gets a new object id, random traits, values and year, a random
   family and first name by sex and an icon from its gm_NameRecord; returns how many were buried (0 for no graveyard) */

int gv_BuryNewDead(AIBLD *bld, int n) {
  const AIBLDPROTO *bt;
  GVENTRY *e;
  GVGRAVE *z;
  GMHEAD *rec;
  int i, k, r;

  bt = &ai_BldProtos[bld->type];
  if (bt->kind == gt_FRIEDHOF && bt->level >= 1 && bt->level <= 3) {
    /* the port's: the dead draw from the simulation's generator (simrng.h), not rand(): every machine buries them,
       in the handlers of the building's creation and of the grave order 6, and a raised dead takes its names, sex
       and skills from its grave (gv_RaiseDead) */
    for (i = 0; i < n; i++) {
      e = gv_FindEntry(0, bld, 0, gv_EntryIsFree, 0);
      if (e == 0)
        return i;
      z = gv_GraveOf(e->grave);
      z->id = ai_Ids.nextObjectId;
      ai_Ids.nextObjectId++;
      e->id = z->id;
      e->familyId = 0x7fff;
      e->leaseEnd = (unsigned short)(ai_Clock.year + 5);
      e->care = 0xff;
      for (k = 0; k < 5; k++)
        z->traits[k] =
            (unsigned char)(int)((float)simrng_Random(8) * 21.0f + 42.0f);
      z->office = simrng_Random(9) + 1;
      z->titleLevel = simrng_Random(2) + 1;
      z->nameId = simrng_Random(0x5e) + 1;
      z->burialYear = ai_Clock.year - simrng_Random(4) - 1;
      z->sex = simrng_Random(2);
      strncpy(z->familyName,
              txt_Ptrs[TXT_NACHNAMEN_DEUTSCH + simrng_Random(0x95)], 0xf);
      rec = gm_NameRecord(z->sex, z->nameId);
      z->icon = 0xff;
      r = simrng_Random(4);
      k = 4;
      do { /* one of the record's four words +0x34 that is set, from a random one */
        if (rec->heads[r] != 0xff) {
          z->icon = rec->heads[r] + 0x639;
          break;
        }
        k--;
        r = (r + 1) % 4;
      } while (k != 0);
      if (z->sex == 0)
        strncpy(z->firstName,
                txt_Ptrs[TXT_MAENNERNAMEN_DEUTSCH + simrng_Random(0xbf)], 0xf);
      else
        strncpy(z->firstName,
                txt_Ptrs[TXT_FRAUENNAMEN_DEUTSCH + simrng_Random(0x70)], 0xf);
    }
    return i;
  }
  return 0;
}
/* 0x4efc10, takes the first free graveyard record (gv_Yards) for the graveyard building o (kind 0x1d, level
   1 .. 3), with its slot's entries and graves (all free); only the smallest size is open. The entries are laid out size
   by size, each naming its first of 2^size graves: level 1: 8 / 4, level 2: 12 / 6 / 2, level 3: 16 / 8 / 4 / 2
   entries of the sizes 0 .. 3. Stores it as AIBLD.yard and returns it; 0 when no record is free or o is no graveyard */

GVYARD *gv_AllocGraveyard(AIBLD *bld) {
  const AIBLDPROTO *bt;
  GVYARD *g;
  GVENTRY *e;
  GVGRAVE *gr;
  int i, size;

  bt = &ai_BldProtos[bld->type];
  if (bt->kind != gt_FRIEDHOF || bt->level < 1 || bt->level > 3)
    return 0;
  for (g = gv_Yards; g < gv_Yards + GV_YARDS && g->level != 0; g++)
    ;
  if (g == gv_Yards + GV_YARDS)
    return 0;
  g->buildingId = bld->id;
  g->level = bt->level;
  g->open[0] = 1;
  g->open[1] = 0;
  g->open[2] = 0;
  g->open[3] = 0;
  gr = gv_YardGraves(g);
  for (i = 0; i < GV_YARD_GRAVES; i++)
    gv_ClearGrave(&gr[i]);
  e = gv_YardEntries(g);
  memset(e, 0, GV_YARD_ENTRIES * sizeof(GVENTRY));
  for (size = 0; size < 4; size++)
    for (i = 0; i < gv_ListEntries[size][g->level]; i++, e++, gr += gv_EntryCounts[size]) {
      e->size = size;
      e->grave = gv_GraveRef(gr);
      e->id = -1;
      e->familyId = 0xffff;
    }
  bld->yard = gv_YardRef(g);
  return g;
}
/* 0x4eff50, moves the graveyard building o to the record of its new level (the type's level one above
   GVYARD.level, which is below 3): takes a new record (gv_AllocGraveyard), copies the graves of the old sizes and the
   entries' state (all but their grave references) over, takes the open flags and frees the old record
   (gv_FreeGraveyard); returns the new record, or 0 (the old one stays) when o does not qualify or no record is free */

GVYARD *gv_GrowGraveyard(AIBLD *bld) {
  const AIBLDPROTO *bt;
  GVYARD *old, *nw;
  GVENTRY *from, *to;
  GVGRAVE *src, *dst;
  int size, i, n;

  old = gv_Yard(bld);
  bt = &ai_BldProtos[bld->type];
  if (bt->kind != gt_FRIEDHOF || old == 0 || old->level >= 3 || bt->level - old->level != 1)
    return 0;
  bld->yard = WORLD_REF_NONE;
  nw = gv_AllocGraveyard(bld);
  if (nw == 0) {
    bld->yard = gv_YardRef(old);
    return 0;
  }
  for (size = 0; size < 3; size++) {
    n = gv_ListEntries[size][old->level];
    if (n == 0)
      continue;
    from = gv_List(old, size);
    to = gv_List(nw, size);
    src = gv_GraveOf(from->grave);
    dst = gv_GraveOf(to->grave);
    for (i = 0; i < n * gv_EntryCounts[size]; i++)
      gv_CopyGrave(&dst[i], &src[i]);
    for (i = 0; i < n; i++) {
      to[i].size = from[i].size;
      to[i].id = from[i].id;
      to[i].familyId = from[i].familyId;
      to[i].leaseEnd = from[i].leaseEnd;
      to[i].care = from[i].care;
    }
  }
  nw->open[0] = old->open[0];
  nw->open[1] = old->open[1];
  nw->open[2] = old->open[2];
  nw->open[3] = old->open[3];
  gv_FreeGraveyard(old);
  return nw;
}
/* 0x4f0180, frees the graveyard record g and its slot's graves: the references to them stop resolving */

void gv_FreeGraveyard(GVYARD *g) {
  GVGRAVE *gr;
  int i;

  if (g == 0)
    return;
  gr = gv_YardGraves(g);
  for (i = 0; i < GV_YARD_GRAVES; i++)
    gv_GraveRetire(&gr[i]);
  g->buildingId = 0;
  g->level = 0;
  memset(g->open, 0, sizeof(g->open));
  gv_YardRetire(g);
}
/* 0x4f01d0, the message 0x4c60b0 type 0 (graveyard id +4 of g, object id +1 of o, value v, byte b); -1 when g or o is 0 or b is -1 */

static int gv_BuryOrder(GVORDER *m, AICHAR *ch, AIBLD *bld, int v, int b) {
  if (ch == 0 || bld == 0 || b == -1)
    return 0;
  m->chr = ch->netId;
  m->type = 0;
  m->bld = bld->id;
  m->entry = (unsigned char)b;
  m->size = v;
  m->years = 0;
  m->price = 0;
  return 1;
}

int gv_OrderBury(AICHAR *ch, AIBLD *bld, int v, int b) {
  GVORDER m;

  if (gv_BuryOrder(&m, ch, bld, v, b) == 0)
    return -1;
  return cm_SendGraveOrder(&m);
}
/* the port's: gv_OrderBury's burial applied in place by code that every machine runs alike, where the original sent
   it (docs/simulation.md, seam B); gv_BuryCharacter's result, -1 as gv_OrderBury's */

int gv_Bury(AICHAR *ch, AIBLD *bld, int v, int b) {
  GVORDER m;

  if (gv_BuryOrder(&m, ch, bld, v, b) == 0)
    return -1;
  return gv_BuryCharacter((int *)&m);
}
/* 0x4f0240, graveyard order (p: +4 the character, +8 the graveyard building, +0xc the grave size, +0x10 the entry): buries
   the dead character in the graves of that entry, in the first free grave or else the one buried longest ago (GVGRAVE.burialYear):
   its id, names, skills, offices, sex and portrait and the burial year (ai_Clock); returns 0, or a negative reason: -1 no
   building or one without owner or the town's (ai_TownChar), -2 no graveyard, -3 no graveyard record, -4 the size is not open,
   -6 no character, -7 no such entry or its familyId is not the character's AICHAR.familyId */

int gv_BuryCharacter(int *p) {
  AIBLD *bld;
  GVYARD *g;
  AICHAR *c;
  GVENTRY *e;
  GVGRAVE *lst, *best;
  int i, list;
  char *s, *d;
  char ch;

  gm_FindById(&bld, 0, 0, p[2]);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  g = gv_Yard(bld);
  if (g == 0)
    return -3;
  if (gv_SizeOpen(g, p[3]) == 0)
    return -4;
  gm_FindById(0, 0, &c, p[1]);
  if (c == 0)
    return -6;
  list = p[3];
  e = gv_ListEntry(g, list, (unsigned char)p[4]);
  if (e == 0 || e->familyId != c->familyId)
    return -7;
  lst = gv_GraveOf(e->grave);
  best = lst;
  for (i = 0; i < gv_EntryCounts[list]; i++) {
    if (best->id == -1)
      break;
    if (lst[i].id == -1) {
      best = &lst[i];
      break;
    }
    if (best->burialYear > lst[i].burialYear)
      best = &lst[i];
  }
  best->id = c->netId;
  s = c->firstName;
  d = best->firstName;
  do {
    ch = *s++;
    *d++ = ch;
  } while (ch != 0);
  s = c->familyName;
  d = best->familyName;
  do {
    ch = *s++;
    *d++ = ch;
  } while (ch != 0);
  memcpy(best->traits, c->skills, sizeof(best->traits));
  best->office = c->prevOffice;
  best->titleLevel = c->titleLevel;
  best->nameId = c->professionTitle;
  best->sex = c->sex;
  best->burialYear = ai_Clock.year;
  best->icon = c->portrait;
  return 0;
}
/* 0x4f0430, sends graveyard order type 1 (GVORDER, cm_SendGraveOrder): reserve a grave of the size `size` of the graveyard
   building o for the living character c (its AICHAR.netId; the entry is left to the handler, 0xff) for `years` years at
   the price `price`; returns the sender's result, -1 when c or o is 0 */

int gv_OrderReserveGrave(AICHAR *c, AIBLD *o, int size, short years,
                         int price) {
  GVORDER m;

  if (c != 0 && o != 0) {
    m.chr = c->netId;
    m.bld = o->id;
    m.size = size;
    m.type = 1;
    m.entry = 0xff;
    m.years = years;
    m.price = price;
    return cm_SendGraveOrder(&m);
  }
  return -1;
}
/* 0x4f0490, graveyard order type 1 (GVORDER m, sent by gv_OrderReserveGrave): reserves the first free entry of the size
   m->size of the graveyard building m->bld for the living character m->chr: the entry gets the character's netId and
   familyId, runs until ai_Clock.year + m->years, its graves are freed; with a price the buyer pays it
   (gm_AddNegative), the owner gets the size's share of it (gv_SaleShares, gm_AddObjekt) and an owner that is a player
   character (kind 6) other than the buyer is told (ai_NotifySale). Returns 0, or a negative reason as gv_BuryCharacter
   (-5 the size is out of range, -7 no free entry) */

int gv_ReserveGrave(GVORDER *m) {
  AIBLD *bld;
  AICHAR *c, *owner;
  GVENTRY *e;
  int i;

  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  if (gv_Yard(bld) == 0)
    return -3;
  if (gv_SizeOpen(gv_Yard(bld), m->size) == 0)
    return -4;
  gm_FindById(0, 0, &c, m->chr);
  if (c == 0)
    return -6;
  if (m->size >= 0 && m->size <= 3) {
    e = gv_FindEntry(c, bld, 0, gv_EntryIsFree, m->size);
    if (e == 0)
      return -7;
    e->id = c->netId;
    e->familyId = c->familyId;
    e->leaseEnd = m->years + (unsigned short)ai_Clock.year;
    e->care = 0xff;
    for (i = 0; i < gv_EntryCounts[m->size]; i++)
      gv_GraveOf(e->grave)[i].id = -1;
    if (m->price > 0) {
      gm_AddNegative(c->netId, ai_Towns[ai_TownSlot].moneyGood,
                     m->price);
      gm_AddObjekt(ai_Chars[bld->owner].netId,
                   ai_Towns[ai_TownSlot].moneyGood,
                   (int)(m->price * gv_SaleShares[m->size]));
      owner = &ai_Chars[bld->owner];
      /* the port's: a human owner on every machine (ai_NotifySale's he_Notice), where its own machine sent it */
      if (c != owner && ai_IsHuman(owner))
        ai_NotifySale(owner, c, (int)bld, m->size, m->price,
                      (int)(m->price * gv_SaleShares[m->size]));
    }
    return 0;
  }
  return -5;
}
/* 0x4f0700, the message 0x4c60b0 type 2 (graveyard id +4 of g, object id +1 of o, value v, byte b, short s, int x); -1 when g or o is 0 or b is -1 */

static int gv_ExtendOrder(GVORDER *m, AICHAR *ch, AIBLD *bld, int v, int b, short s, int x) {
  if (ch == 0 || bld == 0 || b == -1)
    return 0;
  m->chr = ch->netId;
  m->bld = bld->id;
  m->size = v;
  m->entry = (unsigned char)b;
  m->type = 2;
  m->years = s;
  m->price = x;
  return 1;
}

int gv_OrderExtendGrave(AICHAR *ch, AIBLD *bld, int v, int b, short s, int x) {
  GVORDER m;

  if (gv_ExtendOrder(&m, ch, bld, v, b, s, x) == 0)
    return -1;
  return cm_SendGraveOrder(&m);
}
/* 0x4f0770, graveyard order type 2 (GVORDER m): extends the lease of the entry m->entry of the size m->size of the
   graveyard building m->bld by m->years (GVENTRY.leaseEnd); with a price the character m->chr pays it (gm_AddNegative)
   and the owner gets the size's share of it (gv_SaleShares, gm_AddObjekt). Returns 0, or a negative reason as
   gv_BuryCharacter (-7 no such entry) */

int gv_ExtendGrave(GVORDER *m) {
  AIBLD *bld;
  AICHAR *c;
  GVYARD *g;
  GVENTRY *e;

  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  g = gv_Yard(bld);
  if (g == 0)
    return -3;
  if (gv_SizeOpen(g, m->size) == 0)
    return -4;
  gm_FindById(0, 0, &c, m->chr);
  if (c == 0)
    return -6;
  e = gv_ListEntry(g, m->size, m->entry);
  if (e == 0)
    return -7;
  e->leaseEnd += m->years;
  if (m->price > 0) {
    gm_AddNegative(c->netId, ai_Towns[ai_TownSlot].moneyGood, m->price);
    gm_AddObjekt(ai_Chars[bld->owner].netId,
                 ai_Towns[ai_TownSlot].moneyGood,
                 (int)(m->price * gv_SaleShares[m->size]));
  }
  return 0;
}
/* 0x4f0900, sends graveyard order type 3 (GVORDER, cm_SendGraveOrder): sets the holder of the entry `entry` of the size
   `size` of the graveyard building o to the character c (its AICHAR.netId), or frees the entry when c is 0 (netId
   -1); returns the sender's result, -1 when o is 0 or entry is -1 */

static int gv_HolderOrder(GVORDER *m, AICHAR *c, AIBLD *o, int size, int entry) {
  if (o == 0 || entry == -1)
    return 0;
  m->chr = c == 0 ? -1 : c->netId;
  m->bld = o->id;
  m->type = 3;
  m->size = size;
  m->entry = (unsigned char)entry;
  m->years = 0;
  m->price = 0;
  return 1;
}

int gv_OrderSetGraveHolder(AICHAR *c, AIBLD *o, int size, int entry) {
  GVORDER m;

  if (gv_HolderOrder(&m, c, o, size, entry) == 0)
    return -1;
  return cm_SendGraveOrder(&m);
}
/* 0x4f0970, graveyard order type 3 (GVORDER m, sent by gv_OrderSetGraveHolder): makes the character m->chr the holder of
   the entry m->entry of the size m->size of the graveyard building m->bld (GVENTRY.id its netId, GVENTRY.familyId its
   AICHAR.familyId), or frees the entry when m->chr is -1 (-1 / 0xffff). Returns 0, or a negative reason as
   gv_BuryCharacter (-6 no such character, -7 no such entry) */

int gv_SetGraveHolder(GVORDER *m) {
  AIBLD *bld;
  AICHAR *c;
  GVYARD *g;
  GVENTRY *e;
  int id;
  unsigned short key;

  id = -1;
  key = 0xffff;
  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  g = gv_Yard(bld);
  if (g == 0)
    return -3;
  if (gv_SizeOpen(g, m->size) == 0)
    return -4;
  if (m->chr != -1) {
    gm_FindById(0, 0, &c, m->chr);
    if (c == 0)
      return -6;
    id = m->chr;
    key = c->familyId;
  }
  e = gv_ListEntry(g, m->size, m->entry);
  if (e == 0)
    return -7;
  e->familyId = key;
  e->id = id;
  return 0;
}
/* 0x4f0a90, sends graveyard order type 4 (GVORDER, cm_SendGraveOrder): opens the grave sizes up to `size` of the graveyard
   building o for the character c (its AICHAR.netId, -1 when c is 0); returns the sender's result, -1 when o is 0 */

int gv_OrderOpenSize(AICHAR *c, AIBLD *o, int size) {
  GVORDER m;
  int chr;

  if (o == 0)
    return -1;
  chr = c == 0 ? -1 : c->netId;
  m.chr = chr;
  m.bld = o->id;
  m.type = 4;
  m.size = size;
  m.entry = 0;
  m.years = 0;
  m.price = 0;
  return cm_SendGraveOrder(&m);
}
/* 0x4f0af0, graveyard order type 4 (GVORDER m, sent by gv_OrderOpenSize): opens the grave sizes 1 .. m->size (GVYARD.open)
   of the graveyard building m->bld, when that size's list exists and the yard's level (GVYARD.kind) reaches it. Returns 0,
   -8 for a size other than 1 .. 3, -7 when the size cannot be opened, otherwise a negative reason as gv_BuryCharacter */

int gv_OpenSize(GVORDER *m) {
  AIBLD *bld;
  AICHAR *c;
  GVYARD *g;

  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  g = gv_Yard(bld);
  if (g == 0)
    return -3;
  gm_FindById(0, 0, &c, m->chr);
  if (c == 0)
    return -6;
  if (m->size == 3) {
    if (gv_List(g, 3) != 0 && g->level >= 3) {
      g->open[3] = 1;
      g->open[2] = 1;
      g->open[1] = 1;
      return 0;
    }
  } else if (m->size == 2) {
    if (gv_List(g, 2) != 0 && g->level >= 2) {
      g->open[2] = 1;
      g->open[1] = 1;
      return 0;
    }
  } else if (m->size == 1) {
    if (gv_List(g, 1) == 0)
      return -7;
    g->open[1] = 1;
    return 0;
  } else {
    return -8;
  }
  return -7;
}
/* 0x4f0c20, the message 0x4c60b0 type 5 (graveyard id -1, object id +1 of o, value v, byte b, int x); -1 when o is 0 or b is -1 */

static int gv_AdjustOrder(GVORDER *m, AIBLD *bld, int v, int b, int x) {
  if (bld == 0 || b == -1)
    return 0;
  m->bld = bld->id;
  m->entry = (unsigned char)b;
  m->type = 5;
  m->chr = -1;
  m->size = v;
  m->years = 0;
  m->price = x;
  return 1;
}

int gv_OrderAdjustEntry(AIBLD *bld, int v, int b, int x) {
  GVORDER m;

  if (gv_AdjustOrder(&m, bld, v, b, x) == 0)
    return -1;
  return cm_SendGraveOrder(&m);
}
/* 0x4f0c80, graveyard order type 5 (GVORDER m, sent by gv_OrderAdjustEntry): adds m->price (here a signed delta) to the
   byte GVENTRY.care of the entry m->entry of the size m->size of the graveyard building m->bld, clamped to 0 .. 0xff.
   Returns 0, or a negative reason as gv_BuryCharacter (-7 no such entry) */

int gv_AdjustEntry(GVORDER *m) {
  AIBLD *bld;
  GVENTRY *e;
  int size;
  int v;

  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  if (gv_Yard(bld) == 0)
    return -3;
  size = m->size;
  if (gv_SizeOpen(gv_Yard(bld), size) == 0)
    return -4;
  e = gv_ListEntry(gv_Yard(bld), size, m->entry);
  if (e == 0)
    return -7;
  v = e->care + m->price;
  v = v <= 0 ? 0 : v;
  e->care = (unsigned char)(v >= 0xff ? 0xff : v);
  return 0;
}
/* 0x4f0d70, the message 0x4c60b0 type 6 (graveyard id -1, object id +1 of o, value x at +0x13); -1 when o is 0 */

static void gv_NewDeadOrder(GVORDER *m, AIBLD *bld, int x) {
  m->size = 0;
  m->entry = 0;
  m->years = 0;
  m->type = 6;
  m->chr = -1;
  m->bld = bld->id;
  m->price = x;
}

int gv_OrderNewDead(AIBLD *bld, int x) {
  GVORDER m;

  if (bld == 0)
    return -1;
  gv_NewDeadOrder(&m, bld, x);
  return cm_SendGraveOrder(&m);
}
/* 0x4f0dd0, graveyard order type 6 (p: +8 the object id, +0x13 the number): makes that many new dead (0x4ef9c0); 0 when some were made, else -4 */

int gv_AddNewDead(GVORDER *m) {
  AIBLD *bld;
  int n;

  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      (char *)&ai_Chars[bld->owner] == (char *)ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  if (gv_Yard(bld) == 0)
    return -3;
  n = gv_BuryNewDead(bld, m->price);
  return (n > 0) - 1 & 0xfffffffc;
}
/* 0x4f0e80, sends a grave move (GVMOVE, message 0x61, cm_SendGraveMove): the character c (its AICHAR.netId) moves the
   entry `entry` of the size `from` of the graveyard building o to a free entry of the size `to` for the price `price`; returns the message's slot handle (cm_GetSlotState), -1 when it was not sent */

int gv_OrderMoveGrave(AICHAR *c, int to, AIBLD *o, int from, int entry,
                      int price) {
  GVMOVE m;

  m.chr = c->netId;
  m.bld = o->id;
  m.from = from;
  m.entry = (unsigned char)entry;
  m.to = to;
  m.price = price;
  return cm_SendGraveMove(&m);
}
/* 0x4f0ed0, runs a grave move (GVMOVE m, message 0x61, sent by gv_OrderMoveGrave): the entry m->entry of the size m->from
   of the graveyard building m->bld, held by the character m->chr (GVENTRY.familyId == AICHAR.familyId), moves to the
   first free entry of the size m->to (gv_FindEntry, gv_EntryIsFree): its dead (GVGRAVE records in use) are packed into
   the free records of the new entry and cleared at the old one; the holder goes over, the new lease runs to
   ai_Clock.year + 10. With a price the character pays it and the owner gets the target size's share (gv_SaleShares).
   Returns 0, or a negative reason as gv_BuryCharacter (-6 no such character, -7 no such held entry or no free one) */

int gv_MoveGrave(GVMOVE *m) {
  AIBLD *bld;
  AICHAR *c;
  GVENTRY *src;
  GVENTRY *dst;
  GVGRAVE *s;
  GVGRAVE *send;
  GVGRAVE *d;
  GVGRAVE *dend;
  int from;
  int n;

  gm_FindById(0, 0, &c, m->chr);
  if (c == 0)
    return -6;
  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return -1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return -2;
  if (gv_Yard(bld) == 0)
    return -3;
  from = m->from;
  if (gv_SizeOpen(gv_Yard(bld), from) == 0)
    return -4;
  src = gv_ListEntry(gv_Yard(bld), from, m->entry);
  if (src == 0 || src->familyId != c->familyId)
    return -7;
  s = gv_GraveOf(src->grave);
  n = gv_EntryCounts[from];
  dst = gv_FindEntry(c, bld, 0, gv_EntryIsFree, m->to);
  if (dst == 0)
    return -7;
  d = gv_GraveOf(dst->grave);
  dend = d + gv_EntryCounts[m->to];
  send = s + n;
  for (; d < dend; d++) {
    if (d->id == -1) {
      for (; s < send; s++) {
        if (s->id != -1) {
          gv_CopyGrave(d, s);
          gv_ClearGrave(s);
          break;
        }
      }
      if (s >= send)
        break;
    }
  }
  dst->id = src->id;
  src->id = -1;
  dst->familyId = src->familyId;
  src->familyId = 0xffff;
  dst->leaseEnd = (unsigned short)(ai_Clock.year + 10);
  dst->care = 0xff;
  src->leaseEnd = 0xff;
  if (m->price > 0) {
    gm_AddNegative(c->netId, ai_Towns[ai_TownSlot].moneyGood, m->price);
    gm_AddObjekt(ai_Chars[bld->owner].netId,
                 ai_Towns[ai_TownSlot].moneyGood,
                 (int)(m->price * gv_SaleShares[m->to]));
  }
  return 0;
}
/* 0x4f1170, sends a raising of a dead person (GVRAISE, message 0x62, cm_SendRaiseDead): the dead GVGRAVE.id `grave` of the
   entry `entry` of the size `size` of the graveyard building o, as kind `kind` (0x1b / 0x1c); first files gv_Accuse (0x1b,
   1, the owner's netId, -1, the building's id). Returns the sender's result, -1 when the building has no owner, is the
   town's (ai_TownChar) or entry is -1 */

int gv_OrderRaiseDead(AIBLD *o, int size, int entry, int grave, int kind) {
  unsigned short owner;
  GVRAISE m;

  owner = o->owner;
  if (owner != 0xffff && owner != ai_TownChar->id && entry != -1) {
    m.bld = o->id;
    m.size = size;
    m.entry = (unsigned char)entry;
    m.grave = grave;
    m.kind = kind;
    gv_Accuse(0x1b, 1, ai_Chars[owner].netId, -1, m.bld);
    return cm_SendRaiseDead(&m);
  }
  return -1;
}
/* 0x4f1200, runs a raising of a dead person (GVRAISE m, message 0x62, sent by gv_OrderRaiseDead): the dead GVGRAVE m->grave
   of the entry m->entry of the size m->size of the graveyard building m->bld becomes a living character of kind 0x14 in
   the first free ai_Chars slot (or one of kind 0xf, as ahm_CreateAlchemist): the building is its home, its title m->kind,
   its skills half the grave's traits, its names and sex the grave's, vitalityLoss = 1000 / (random * 4 + 8), its
   relations to all others random -0x20 .. 0x1f; it is placed at the building. The grave record is cleared; when the
   entry's id was this dead person's, it passes to the first other dead of the entry (none: the entry is freed). Returns
   the new character's id, 0xffff (no such entry or grave, no free slot) or a negative reason as gv_BuryCharacter (-6
   another kind, -1 no owner or the town's building (ai_TownChar), -2 not a graveyard, -3 no GVYARD, -4 the size not
   open) */

unsigned gv_RaiseDead(GVRAISE *m) {
  AIBLD *bld;
  GVENTRY *e;
  GVGRAVE *q, *z;
  AICHAR *c;
  int size, i, j, n, slot;
  float r;

  if (m->kind != 0x1b && m->kind != 0x1c)
    return (unsigned)-6;
  gm_FindById(&bld, 0, 0, m->bld);
  if (bld == 0 || bld->owner == 0xffff ||
      &ai_Chars[bld->owner] == ai_TownChar)
    return (unsigned)-1;
  if (ai_BldProtos[bld->type].kind != gt_FRIEDHOF)
    return (unsigned)-2;
  if (gv_Yard(bld) == 0)
    return (unsigned)-3;
  size = m->size;
  if (gv_SizeOpen(gv_Yard(bld), size) == 0)
    return (unsigned)-4;
  e = gv_ListEntry(gv_Yard(bld), size, m->entry);
  if (e == 0)
    return 0xffff;
  i = 0;
  if (gv_EntryCounts[size] > 0) {
    do {
      q = &gv_GraveOf(e->grave)[i];
      if (q->id == m->grave)
        break;
      i++;
    } while (i < gv_EntryCounts[size]);
    if (q->id == m->grave) {
      for (slot = 0; slot < 0x300; slot++)
        if (ai_Chars[slot].id == 0xffff)
          break;
      if (slot == 0x300) {
        for (slot = 0; slot < 0x300; slot++)
          if (ai_Chars[slot].kind == AICHAR_DEAD)
            break;
        if (slot == 0x300)
          return 0xffff;
      }
      if (ai_Chars[slot].kind == AICHAR_DEAD)
        ai_CharCount--;
      c = &ai_Chars[slot];
      memset(c, 0, sizeof(AICHAR));
      AI_SCENE(c) = 0;
      AI_SELECTED(c) = 0;
      ai_CharObjects[slot] = 0;
      ai_Chars[slot].netId = -1;
      ai_Chars[slot].id = 0xffff;
      for (i = 0; i < 8; i++)
        ai_Chars[slot].relatives[i] = -1;
      ai_CharCount++;
      c->netId = ai_Ids.nextObjectId;
      c->id = (unsigned short)slot;
      c->kind = AICHAR_UNDEAD;
      c->residence = ai_BuildingRef(bld);
      c->workplace = ai_BuildingRef(bld);
      c->avatarId = 0;
      c->feudRival = -1;
      c->feudStep = 0;
      c->feudLength = 0;
      c->warActionMask = 0;
      c->actionMask = 1;
      ai_Ids.nextObjectId++;
      c->moneyDesireRate = 1.0f;
      c->lifeState = 100;
      c->age = 0x10;
      c->professionTitle = 0;
      c->officeKind = 0;
      c->staffKind = (char)m->kind;
      c->ownName[0] = 0;
      c->portrait = -1;
      c->partyId = -1;
      c->apPerRoundShown = 4;
      c->actionPoints = 0;
      c->titleLevel = 1;
      c->familyId = 0x7fff;
      for (j = 0; j < 5; j++)
        c->skills[j] = q->traits[j] >> 1;
      c->sex = (unsigned char)q->sex;
      strcpy(c->firstName, q->firstName);
      strcpy(c->familyName, q->familyName);
      c->birthVitality = 0;
      r = util_RandomF();
      c->adultVitality = 0;
      c->vitality = 1000.0f;
      c->adultAge = 0;
      c->healthOffset = 0;
      c->deathYear = 0;
      c->ailments = 0;
      c->vitalityLoss = 1000.0f / (r * 4.0f + 8.0f);
      for (j = 0; j < 0x300; j++) {
        ai_Opinions[j][c->id] = (signed char)util_Random(0x40) - 0x20;
        ai_OpinionMemory[j][c->id] = 0;
        ai_Opinions[c->id][j] = (signed char)util_Random(0x40) - 0x20;
        ai_OpinionMemory[c->id][j] = 0;
      }
      gm_PlaceOnStage(c->netId, bld->id, -1, 0, 0);
      gm_ChooseHeadIcon(c);
      if (q->id == e->id) {
        n = 0;
        if (gv_EntryCounts[m->size] > 0) {
          z = gv_GraveOf(e->grave);
          do {
            if (z->id != -1 && z->id != q->id) {
              e->id = z->id;
              goto cleared;
            }
            n++;
            z++;
          } while (n < gv_EntryCounts[m->size]);
        }
        e->id = -1;
        e->familyId = 0xffff;
      }
    cleared:
      gv_ClearGrave(q);
      return c->id;
    }
  }
  return 0xffff;
}
/* 0x4f15e0, takes a random grave (0x4ef930) of the object o and its list entry (0x4ef900) and sends it with 0x4f1170 (type 0x1c); -1 when 0x4f1d50 (o, 0) is not 1 or nothing is found */

int gv_SendGrave(AIBLD *bld) {
  GVGRAVE *z;
  GVENTRY *e;
  int k;

  if (gv_RoomForRaised(bld, 0) != 1)
    return -1;
  z = gv_RandomGrave(bld);
  if (z == 0)
    return -1;
  e = gv_LoadGraveyard(bld, (int *)z);
  if (e == 0)
    return -1;
  k = gv_EntryIndex(gv_Yard(bld), e);
  if (k == -1)
    return -1;
  return gv_OrderRaiseDead(bld, e->size, k, z->id, 0x1c);
}
/* 0x4f1660, the daily decay of a raised dead person c (kind 0x14, gv_RaiseDead; the daily character step of f3gm.c
   0x4fbe90 removes it when this returns 1): its life value vitality loses vitalityLoss less 50 * gv_PreserveRate of its
   graveyard (cm_SendFloatDelta), all of it (-1000) when the graveyard is gone, has no owner or is the town's
   (ai_TownChar). Returns 1 when the life value is used up, 0 while some is left and for other or dead characters */

int gv_DecayRaisedDead(AICHAR *c) {
  AIBLD *bld;
  float loss, rest;

  if (c != 0 && c->kind == AICHAR_UNDEAD && c->lifeState != 0) {
    bld = ai_BuildingOf(c->workplace);
    if (bld == 0 || bld->owner == 0xffff || bld->owner == ai_TownChar->id) {
      cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, vitality), -1000.0f);
    } else {
      loss = c->vitalityLoss - gv_PreserveRate(bld) * 50.0f;
      rest = c->vitality - loss;
      cm_SendFloatDelta(c->netId, AI_FIELD(AICHAR, vitality), -loss);
      if (rest <= 0.0f)
        return 1;
      return 0;
    }
    return 1;
  }
  return 0;
}
/* 0x4f16f0, a rate of the object o: the sum of 10 / 10 / 10 / 15 / 10 / 10 / 15 for the items 0x1ff, 0x202, 0x208, 0x20d, 0x214, 0x216, 0x219 in its list, times 0.0125 */

float gv_PreserveRate(AIBLD *bld) {
  int sum;

  sum = 0;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_STEINKREIS_DRUDENFUSS) != 0)
    sum = 10;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_FRIEDHOFSBANK) != 0)
    sum += 10;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SANDUHR) != 0)
    sum += 10;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_KAPELLENALTAR) != 0)
    sum += 15;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_BILDNIS_DES_LEBENS) != 0)
    sum += 10;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_BALSAMIERKIT) != 0)
    sum += 10;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_BLUME_IN_STEINMUND) != 0)
    sum += 15;
  return (float)sum * 0.0125f;
}
/* 0x4f17f0, writes the graveyard record of the object o to the file f: +0, +4 (4 each), the four flag bytes +0x18 .. +0x1b, the zombie records (0x44 bytes: 4, 0x10, 0x10, 5, then six ints) of the
   kind's table 0x5ee074, then the graves (+0 +4 +8 short +10 short +0xc byte, and the index of the zombie record at +0x10) of the table 0x5ee064; 1 when all was written */

int gv_WriteGraveyard(void *f, AIBLD *bld) {
  GVYARD *g;
  GVGRAVE *z;
  GVENTRY *e;
  int i, idx;

  g = gv_Yard(bld);
  if (g == 0)
    return 0;
  if (vfs_fwrite(&g->buildingId, sizeof(g->buildingId), 1, f) == 0)
    return 0;
  if (vfs_fwrite(&g->level, sizeof(g->level), 1, f) == 0)
    return 0;
  if (vfs_fwrite(&g->open[0], 1, 1, f) == 0)
    return 0;
  if (vfs_fwrite(&g->open[1], 1, 1, f) == 0)
    return 0;
  if (vfs_fwrite(&g->open[2], 1, 1, f) == 0)
    return 0;
  if (vfs_fwrite(&g->open[3], 1, 1, f) == 0)
    return 0;
  z = gv_YardGraves(g);
  i = 0;
  if (gv_GraveTotals[g->level] > 0) {
    do {
      if (vfs_fwrite(&z->id, sizeof(z->id), 1, f) == 0)
        return 0;
      if (vfs_fwrite(z->firstName, sizeof(z->firstName), 1, f) == 0)
        return 0;
      if (vfs_fwrite(z->familyName, sizeof(z->familyName), 1, f) == 0)
        return 0;
      if (vfs_fwrite(z->traits, sizeof(z->traits), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->office, sizeof(z->office), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->titleLevel, sizeof(z->titleLevel), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->nameId, sizeof(z->nameId), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->sex, sizeof(z->sex), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->icon, sizeof(z->icon), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&z->burialYear, sizeof(z->burialYear), 1, f) == 0)
        return 0;
      i++;
      z++;
    } while (i < gv_GraveTotals[g->level]);
  }
  e = gv_YardEntries(g);
  i = 0;
  if (gv_EntryTotals[g->level] > 0) {
    do {
      if (vfs_fwrite(&e->size, sizeof(e->size), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&e->id, sizeof(e->id), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&e->familyId, sizeof(e->familyId), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&e->leaseEnd, sizeof(e->leaseEnd), 1, f) == 0)
        return 0;
      if (vfs_fwrite(&e->care, 1, 1, f) == 0)
        return 0;
      idx = gv_GraveOf(e->grave) - gv_YardGraves(g);
      if (vfs_fwrite(&idx, sizeof(idx), 1, f) == 0)
        return 0;
      i++;
      e++;
    } while (i < gv_EntryTotals[g->level]);
  }
  return 1;
}
/* 0x4f1aa0, reads the graveyard record of 0x4f17f0 from the file f for the object o (allocated by 0x4efc10): the same fields in the same order; the graves' zombie pointers are rebuilt from the saved indexes; 1 when all was read */

int gv_ReadGraveyard(void *f, AIBLD *o) {
  GVYARD *g;
  GVGRAVE *z;
  GVENTRY *e;
  int i, idx;

  g = gv_AllocGraveyard(o);
  if (g == 0)
    return 0;
  if (ls_Read(&g->buildingId, sizeof(g->buildingId), 1, f) == 0)
    return 0;
  if (ls_Read(&g->level, sizeof(g->level), 1, f) == 0)
    return 0;
  if (ls_Read(&g->open[0], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&g->open[1], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&g->open[2], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&g->open[3], 1, 1, f) == 0)
    return 0;
  z = gv_YardGraves(g);
  i = 0;
  if (gv_GraveTotals[g->level] > 0) {
    do {
      if (ls_Read(&z->id, sizeof(z->id), 1, f) == 0)
        return 0;
      if (ls_Read(z->firstName, sizeof(z->firstName), 1, f) == 0)
        return 0;
      if (ls_Read(z->familyName, sizeof(z->familyName), 1, f) == 0)
        return 0;
      if (ls_Read(z->traits, sizeof(z->traits), 1, f) == 0)
        return 0;
      if (ls_Read(&z->office, sizeof(z->office), 1, f) == 0)
        return 0;
      if (ls_Read(&z->titleLevel, sizeof(z->titleLevel), 1, f) == 0)
        return 0;
      if (ls_Read(&z->nameId, sizeof(z->nameId), 1, f) == 0)
        return 0;
      if (ls_Read(&z->sex, sizeof(z->sex), 1, f) == 0)
        return 0;
      if (ls_Read(&z->icon, sizeof(z->icon), 1, f) == 0)
        return 0;
      if (ls_Read(&z->burialYear, sizeof(z->burialYear), 1, f) == 0)
        return 0;
      i++;
      z++;
    } while (i < gv_GraveTotals[g->level]);
  }
  i = 0;
  e = gv_YardEntries(g);
  if (gv_EntryTotals[g->level] > 0) {
    do {
      if (ls_Read(&e->size, sizeof(e->size), 1, f) == 0)
        return 0;
      if (ls_Read(&e->id, sizeof(e->id), 1, f) == 0)
        return 0;
      if (ls_Read(&e->familyId, sizeof(e->familyId), 1, f) == 0)
        return 0;
      if (ls_Read(&e->leaseEnd, sizeof(e->leaseEnd), 1, f) == 0)
        return 0;
      if (ls_Read(&e->care, 1, 1, f) == 0)
        return 0;
      if (ls_Read(&idx, sizeof(idx), 1, f) == 0)
        return 0;
      e->grave = gv_GraveRef(gv_YardGraves(g) + idx);
      e++;
      i++;
    } while (i < gv_EntryTotals[g->level]);
  }
  return 1;
}
/* 0x4f1d50, counts the raised dead persons of the graveyard building o (kind 0x14 characters whose bld is o) into *n
   (n may be 0); returns 1 while they are fewer than its type's staff places, 0 when it is full, -1 for
   a building that is no graveyard (kind 0x1d) or has no GVYARD */

int gv_RoomForRaised(AIBLD *bld, int *n) {
  const AIBLDPROTO *t;
  AICHAR *c;
  int places;
  int cnt;

  t = &ai_BldProtos[bld->type];
  if (t->kind != gt_FRIEDHOF)
    return -1;
  if (gv_Yard(bld) == 0)
    return -1;
  places = t->staffPlaces;
  cnt = 0;
  for (c = ai_Chars; c < ai_Chars + 768; c++) {
    if (c->id != 0xffff && c->kind == AICHAR_UNDEAD && ai_BuildingOf(c->workplace) == bld)
      cnt++;
  }
  if (n != 0)
    *n = cnt;
  return cnt < places;
}
/* 0x4f1de0, the turn step of the graveyard building o (main.c): walks its used grave entries (gv_FindEntry with
   gv_EntryIsUsed, all sizes); after 0x40 orders it waits for the last one's answer (cm_GetSlotState). An entry whose
   holder is gone is freed (gv_OrderSetGraveHolder) when no dead lies in it, else its care b0c wears down by
   b0c / 255 * gv_GraveWear[size] * (random + 1) / 2 (gv_OrderAdjustEntry, on every other turn by the entry's parity);
   a held entry wears the same way. With an owner that is not the player: a holder other than the owner whose grave
   is in bad care (below 0.66) loses relation to the owner (cm_SendRelations -5 .. -20, by the year and the holder's
   netId); when the lease runs out (GVENTRY.leaseEnd == the year) it is renewed for 10 years (gv_OrderExtendGrave): free
   for the owner, offered to a player (message 0x92, AIMSG.lease), paid by a character with enough money (0.44 of
   gm_CharCurrency above gv_LeasePrice), else the entry is freed. At the end the graveyard gets 1 .. 2 new dead while
   fewer than 4 graves are in use (gv_OrderNewDead), and a player owner is told the paid leases (ai_TellGravesPaid)
   and the angered holders (ai_TellGraveNeglect).
   The port's: it runs in the round's region on every machine (main.c main_SettleRound), so its orders apply in place
   and it has no answer to wait for */

void gv_GraveyardTurn(AIBLD *bld) {
  AICHAR *pl;
  AICHAR *c;
  GVENTRY *e;
  GVGRAVE *g;
  GVYARD *yard;
  int nrel, paid, sum;
  int k, t, size, price, share;
  float f;

  pl = 0;
  nrel = 0;
  paid = 0;
  sum = 0;
  if (bld->owner != 0xffff && bld->owner != ai_TownChar->id)
    pl = &ai_Chars[bld->owner];
  e = gv_FindEntry(0, bld, 0, gv_EntryIsUsed, 0xff);
  while (e != 0) {
    c = gm_FindChar(e->id);
    if (c == 0) {
      size = e->size;
      for (k = 0; k < gv_EntryCounts[size]; k++) {
        g = &gv_GraveOf(e->grave)[k];
        if (g->id != -1) {
          f = (util_RandomF() + 1.0f) * 0.5f;
          t = (int)(f * (gv_GraveWear[e->size] * ((float)e->care / 255.0f)));
          if (t <= 0 || ((gv_EntryIndex(gv_Yard(bld), e) ^ ai_Clock.year) & 1) != 0)
            goto next;
          gv_OrderAdjustEntry(bld, e->size, gv_EntryIndex(gv_Yard(bld), e), -t);
          goto next;
        }
      }
      gv_OrderSetGraveHolder(0, bld, size, gv_EntryIndex(gv_Yard(bld), e));
    } else {
      AIMSG m;

      f = (util_RandomF() + 1.0f) * 0.5f;
      size = e->size;
      t = (int)(f * (gv_GraveWear[size] * ((float)e->care / 255.0f)));
      if (t > 0 &&
          ((gv_EntryIndex((yard = gv_Yard(bld)), e) ^ ai_Clock.year) & 1) == 0) {
        gv_OrderAdjustEntry(bld, size, gv_EntryIndex(yard, e), -t);
      }
      if (pl == 0)
        goto next;
      if (c != pl && ai_Clock.year % 4 == (c->netId & 3) &&
          (float)e->care / 255.0f < 0.66f) {
        cm_SendRelations(pl->netId, c->netId, -5 - util_Random(0x10), 1);
        nrel++;
      }
      if (e->leaseEnd != ai_Clock.year)
        goto next;
      price = gv_LeasePrice(c, e->care, e->size, 0, &share);
      if (c == pl) {
        gv_OrderExtendGrave(c, bld, e->size, gv_EntryIndex(gv_Yard(bld), e), 10, 0);
      } else if (ai_IsHuman(c)) {
        memset(&m, 0, sizeof(m));
        m.to = c->netId;
        m.fromId = bld->id;
        m.type = HE_GRABPACHT;
        m.time = ai_Clock;
        m.flags = 9;
        m.lease.bld = bld->id;
        m.lease.size = e->size;
        m.lease.entry = (unsigned char)gv_EntryIndex(gv_Yard(bld), e);
        m.lease.price = price;
        m.lease.years = 10;
        cm_SendLongMessage(&m);
      } else if ((int)(gm_CharCurrency(c, ai_TownSlot) * 0.44f) > price) {
        gv_OrderExtendGrave(c, bld, e->size, gv_EntryIndex(gv_Yard(bld), e), 10, price);
        paid++;
        sum += share;
        goto next;
      } else {
        gv_OrderSetGraveHolder(0, bld, e->size, gv_EntryIndex(gv_Yard(bld), e));
      }
    }
  next:
    e = gv_FindEntry(0, bld, e, gv_EntryIsUsed, 0xff);
  }
  if (gv_GravesInUse(bld) < 4)
    gv_OrderNewDead(bld, util_Random(2) + 1);
  if (pl != 0 && ai_IsHuman(pl)) {
    if (paid > 0)
      ai_TellGravesPaid(pl, (int)bld, paid, sum);
    if (nrel != 0)
      ai_TellGraveNeglect(pl, (int)bld);
  }
}
/* 0x4f22a0, the entry of the list 0xff of the object o (0x4ef7c0 with 0x4ef770) whose byte +0xc is below m and the smallest of them; 0 when the owner is the player or has no item 0x1f8 (list 2, key 4) or none qualifies */

GVENTRY *gv_FindWornEntry(AIBLD *bld, unsigned char m) {
  GVENTRY *best;
  GVENTRY *e;

  best = 0;
  if (bld->owner != 0xffff && bld->owner != ai_TownChar->id &&
      gm_Query(AI_BLD_OBJECTS(bld), 2, 4, 0x1f8, 6) != 0) {
    for (e = gv_FindEntry(0, bld, 0, gv_EntryIsUsed, 0xff); e != 0;
         e = gv_FindEntry(0, bld, e, gv_EntryIsUsed, 0xff)) {
      if (e->care < m && (best == 0 || e->care < best->care))
        best = e;
    }
    return best;
  }
  return 0;
}
/* 0x4f2330, the price of a grave lease for the character c (its id) in a grave of the size kind: its worth in the player's
   money (gm_GetWorth, gm_ConvertMoney) clamped to 10000 .. 1000000, log10 of it squared * 100, times 0.25 / 0.5 / 0.75 for the
   sizes 0 .. 2; unless flag, also times (0.3 + 0.7 * care / 255) * 0.75 with care the entry's GVENTRY.care. Returns the price
   in the player's terms (gm_PlayerFactor) and stores the owner's share of it (gv_SaleShares[kind]) in *out */

int gv_LeasePrice(AICHAR *c, unsigned char care, int kind, int flag, int *out) {
  double x, v;
  int r;

  x = (double)gm_ConvertMoney(gm_GetWorth(c->id), ai_TownSlot);
  x = max(min(1000000.0, x), 10000.0);
  v = log10(x);
  v = v * v * 100.0;
  if (kind == 0)
    v *= 0.25;
  else if (kind == 1)
    v *= 0.5;
  else if (kind == 2)
    v *= 0.75;
  if (flag == 0)
    v = (0.7f * (care / 255.0) + 0.3f) * (v * 0.75);
  r = gm_PlayerFactor((int)v, ai_TownSlot);
  *out = (int)(r * gv_SaleShares[kind]);
  return r;
}
/* 0x4f2440, the cost difference of two kinds: 0x4f2330 (c, 100, k1, 1) minus half of the one of k2; *out the difference times the factor of k2 */

int gv_MovePrice(AICHAR *c, int k1, int k2, int *out) {
  int a, b, d;

  a = gv_LeasePrice(c, 100, k1, 1, &d);
  b = gv_LeasePrice(c, 100, k2, 1, &d);
  d = b - a / 2;
  *out = (int)(d * gv_SaleShares[k2]);
  return d;
}
/* 0x4f24a0, the price the plunder event 0x8a (he.c 0x5707a0) demands from the character c (its id): its worth in the player's
   money (gm_GetWorth, gm_ConvertMoney) clamped to 10000 .. 100000, x / (log10 x + 1) * 0.1, in the player's terms
   (gm_PlayerFactor) */

int gv_ProtectionPrice(AICHAR *c) {
  double x;

  x = (double)gm_ConvertMoney(gm_GetWorth(c->id), ai_TownSlot);
  x = max(min(100000.0, x), 10000.0);
  return gm_PlayerFactor((int)(x / (log10(x) + 1.0) * 0.1f), ai_TownSlot);
}
/* 0x4f2540, finds the grave entry held by the character a (gv_EntryHeldBy, any size) in the first graveyard building
   (kind 0x1d) of the 256 that has one: *o = the building, *e = the entry, 1; 0 (both 0) when none has */

int gv_FindHeldEntry(void *a, AIBLD **o, GVENTRY **e) {
  int i;
  GVENTRY *r;
  AIBLD *b;

  *o = 0;
  *e = 0;
  for (i = 0, b = ai_Buildings; i < 0x100; i++, b++) {
    if (b->type != 0 && ai_BldProtos[b->type].kind == gt_FRIEDHOF) {
      r = gv_FindEntry(a, b, 0, gv_EntryHeldBy, 0xff);
      if (r != 0) {
        *o = b;
        *e = r;
        return 1;
      }
    }
  }
  return 0;
}
/* 0x4f25d0, finds the grave entry reserved for the character a (gv_EntrySameId: its id is a's netId, any size) in the
   first graveyard building (kind 0x1d) of the 256 that has one: *o = the building, *e = the entry, 1; 0 (both 0) when none
   has */

int gv_FindReservedEntry(void *a, AIBLD **o, GVENTRY **e) {
  int i;
  GVENTRY *r;
  AIBLD *b;

  *o = 0;
  *e = 0;
  for (i = 0, b = ai_Buildings; i < 0x100; i++, b++) {
    if (b->type != 0 && ai_BldProtos[b->type].kind == gt_FRIEDHOF) {
      r = gv_FindEntry(a, b, 0, gv_EntrySameId, 0xff);
      if (r != 0) {
        *o = b;
        *e = r;
        return 1;
      }
    }
  }
  return 0;
}
/* 0x4f2660, a rate of the object o: 30 (item 0x20f) + 10 (0x21f) + 15 (0x222) + 25 (0x223), times 0.0125 * 0.5 + 0.5 */

float gv_SeanceChance(AIBLD *o) {
  AIBLD *bld = o;
  float x;

  x = 0.0f;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SANDRELIEF) != 0)
    x = 30.0f;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_SCHUTZZEICHEN) != 0)
    x = x + 10.0f;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_MECHANISCHER_GEIST) != 0)
    x = x + 15.0f;
  if (gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_BILDNIS_DES_VATERS) != 0)
    x = x + 25.0f;
  x = x * 0.0125f;
  x = x *
      0.5f; /* in steps: one expression folds 0.5 * y + 0.5 into (y + 1) * 0.5 */
  return x + 0.5f;
}

/* the graveyard's named constants, this unit's first .rdata (0x5ee034..) */
const float gv_SaleShares[] = {
    0.800000012f, 0.699999988f, 0.600000024f,
    0.5f}; /* 0x5ee034, the owner's share of a grave sale per size */
const float gv_GraveWear[] = {
    15.0f, 12.5f, 10.0f,
    7.5f}; /* 0x5ee044, the care a grave entry of each size loses per step (gv_GraveyardTurn: times (random + 1) / 2 and the care / 255) */
const int gv_EntryCounts[] = {1, 2, 4, 8};    /* 0x5ee054, entries per kind */
const int gv_EntryTotals[] = {0, 12, 20, 30}; /* 0x5ee064 */
const int gv_GraveTotals[] = {0, 16, 32, 64}; /* 0x5ee074 */
/* the entries of the lists l = 0 .. 3 (the grave sizes) by the building's level (AIBLDPROTO.level): four arrays, not
   one int[4][4]: VC6 gives a const object of 64 bytes or more 8-byte alignment (and its section), and the original's
   section of these constants starts at 0x5ee034 (4 mod 8), so no object in it is that large */
const int gv_ListEntries0[4] = {0, 8, 12, 16}; /* 0x5ee084 */
const int gv_ListEntries1[4] = {0, 4, 6, 8};   /* 0x5ee094 */
const int gv_ListEntries2[4] = {0, 0, 2, 4};   /* 0x5ee0a4 */
const int gv_ListEntries3[4] = {0, 0, 0, 2};   /* 0x5ee0b4 */
