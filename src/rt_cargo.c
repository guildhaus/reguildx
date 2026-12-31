/* rt_cargo.c -- Route cargo loading and unloading, saving and loading routes. */
#include "d2_types.h"
#include "txt_views.h"
#include <stdio.h>
#include <string.h>
#include "rt.h"
#include "rt_cargo.h"
#include "di_input.h"
#include "data_views.h"
#include "d3_types.h"
#include "ahm.h"
#include "cm.h"
#include "f3gm.h"
#include "he.h"
#include "hst.h"
#include "io_text.h"
#include "ls.h"
#include "mem.h"
#include "sv.h"
#include "lc.h"
#include "vfs.h"
#include "ch.h"
#include "d2.h"
#include "d3_sm.h"
#include "gfx.h"
#include "d3_pose.h"
#include "d3.h"

extern int rt_MarkGroup;
extern int rt_MarkCount;
extern AIBLD *rt_PickedBuilding;
extern RTPOINT *rt_EditRoute;
extern RTMARK rt_Marks[8];

/* 0x4bfa40, cart c unloads at its current route point (c->unk2d): the goods of the point's unloadSlots slots go from the
   cart into the building's stock (market 0x1c: its stock 0x1db, warehouse 10: 0x500ec0), bought by player pl at
   the building's price when it is not the cart owner's */

void rt_UnloadAtPoint(AIOBJ *c, char pl) {
  RTSTOP *q;
  AIBLD *b;
  const AIBLDPROTO *t;
  AICHAR *o;
  AIOBJ *st;
  AIOBJ *g;
  const RTCARGO *s;
  int k;
  int n;
  int price;
  AIGOODSLIST ci;
  AIGOODSLIST bi;

  q = rt_Stop(c, c->cart.routePoint);
  if (q == 0)
    return;
  b = gm_FindBuildingById(q->building);
  if (b == 0)
    return;
  t = &ai_BldProtos[b->type];
  if (t->kind != 10 && t->kind != 0x1c && !gm_BuildingGoodsList(b, &bi, 0))
    return;
  o = gm_ObjectBuildingOwner(c);
  if (!gm_CartGoodsList(c, &ci))
    return;
  s = q->unload;
  for (k = RT_CARGO; k != 0; k--) {
    if (s->good != 0) {
      if (t->kind == 10)
        st = gm_FindMarketObject(s->good);
      else if (t->kind == 0x1c)
        st = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_IMPORTLAGER, 6);
      else
        st = bi.store;
      g = gm_Query(AI_OBJ_LINKS(ci.store)->list, 1, 0, s->good);
      if (g != 0) {
        n = s->amount;
        if (n >= gm_ListAmount(ci.store, g))
          n = gm_ListAmount(ci.store, g);
        n = gm_FreeCapacity(st, s->good, n);
        if (n > 0) {
          price = 0;
          if ((short)b->owner != (short)o->id) {
            if (t->kind == 10)
              price = (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * 1.1f);
            else
              price =
                  (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * b->storePriceFactor);
          }
          if (gm_CharCurrency(o, pl) >= price * n)
            cm_SendExSellObject(st->objId, ci.store->objId, s->good, n, pl, price);
        }
      }
    }
    s++;
  }
}
/* 0x4bfc60, cart c loads at its current route point: the goods of the point's loadSlots slots go from the building's
   stock (warehouse kind 10: gm_FindMarketObject, market 0x1c: its stock 0x1dc, else gm_BuildingGoodsList's) into the
   cart, as much as the building holds and the cart takes; bought by player pl at the building's price (1.1 times the
   goods price at a warehouse or market) when the building is not the cart owner's, with a news to the owner when pl
   cannot afford it. The port's: run by the transport, a shared kind, in the events' region on every machine: the news
   a notice */

void rt_LoadAtPoint(AIOBJ *c, signed char pl) {
  RTSTOP *q;
  AICHAR *o;
  AIBLD *b;
  const AIBLDPROTO *t;
  AIOBJ *st;
  AIOBJ *g;
  const RTCARGO *s;
  int k;
  int n;
  int price;
  AIGOODSLIST bi = {0};
  char name[0x80];
  AIGOODSLIST ci = {0};
  char buf[0x400];

  q = rt_Stop(c, c->cart.routePoint);
  if (q == 0)
    return;
  o = gm_ObjectBuildingOwner(c);
  b = gm_FindBuildingById(q->building);
  if (b == 0)
    return;
  t = &ai_BldProtos[b->type];
  if ((t->kind != gt_MARKTPLATZ && t->kind != gt_KONTOR && !gm_BuildingGoodsList(b, &bi, 0)) ||
      !gm_CartGoodsList(c, &ci))
    return;
  s = q->load;
  for (k = RT_CARGO; k != 0; k--) {
    if (s->good != 0) {
      price = 0;
      if (t->kind == gt_MARKTPLATZ)
        st = gm_FindMarketObject(s->good);
      else if (t->kind == gt_KONTOR)
        st = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_EXPORTLAGER, 6);
      else
        st = bi.store;
      g = gm_Query(AI_OBJ_LINKS(st)->list, 1, 0, s->good);
      if (g != 0) {
        n = s->amount;
        if (n >= gm_ListAmount(st, g))
          n = gm_ListAmount(st, g);
        n = gm_FreeCapacity(ci.store, s->good, n);
        if (b->owner != o->id) {
          if (t->kind == gt_MARKTPLATZ)
            price = (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * 1.1f);
          else if (t->kind == gt_KONTOR)
            price = (int)(gm_GoodsPrice(g->proto, b->townSlot) * 1.1f);
          else
            price = (int)(gm_GoodsPrice(g->proto, ai_TownSlot) * b->storePriceFactor);
        }
        if (n > 0) {
          if (gm_CharCurrency(o, pl) < n * price) {
            io_TownDisplayName(ai_Towns[pl].name, name);
            txt_Format(buf, TXT_ROUTE_CITY_NO_MONEY, name, TXT_OBJ_KARREN_GROSS_NAME, name, pl);
            he_Notice(o->netId, -1, buf, 0, 0x5ef, "");
          }
          cm_SendExSellObject(ci.store->objId, st->objId, s->good, n, pl, price);
        }
      }
    }
    s++;
  }
}
/* 0x4bff40, saves the routes of all carts (0x4ffe90(0, 2, 7, 4, 0x1d)): the number of points, then each point */

int rt_SaveRoutes(void *f) {
  AIOBJ *c;
  RTROUTE *r;
  int n, i, k, slots[2 * RT_CARGO];

  n = 0;
  for (c = gm_Query(0, 2, 7, 4, 0x1d); c != 0; c = gm_QueryNext()) {
    if ((r = rt_Route(c)) != 0)
      n += r->stopCount;
  }
  if (vfs_fwrite(&n, sizeof(n), 1, f) <= 0)
    return 0;
  for (c = gm_Query(0, 2, 7, 4, 0x1d); c != 0; c = gm_QueryNext()) {
    if ((r = rt_Route(c)) == 0)
      continue;
    for (i = 0; i < r->stopCount; i++) {
      if (vfs_fwrite(&c->objId, sizeof(c->objId), 1, f) <= 0)
        return 0;
      if (vfs_fwrite(&r->stops[i].building, sizeof(r->stops[i].building), 1, f) <= 0)
        return 0;
      for (k = 0; k < RT_CARGO; k++) {
        slots[2 * k] = r->stops[i].load[k].good;
        slots[2 * k + 1] = r->stops[i].load[k].amount;
      }
      if (vfs_fwrite(slots, sizeof(slots), 1, f) <= 0)
        return 0;
      for (k = 0; k < RT_CARGO; k++) {
        slots[2 * k] = r->stops[i].unload[k].good;
        slots[2 * k + 1] = r->stops[i].unload[k].amount;
      }
      if (vfs_fwrite(slots, sizeof(slots), 1, f) <= 0)
        return 0;
    }
  }
  return 1;
}
/* 0x4c0040, "rt_load": reads the route points of a saved game from f (a count, then per point its cartId,
   buildingId, loadSlots, unloadSlots) and makes each cart's route of the consecutive points with its id
   (rt_SetRoute); returns 0 on a read error or when no route is left */

int rt_LoadRoutes(void *f) {
  RTPOINT *buf;
  AIOBJ *c;
  int i, k;
  int n;

  if (!ls_Read(&n, sizeof(n), 1, f))
    return 0;
  buf = mem_Alloc(n << 6, "rt_load");
  for (i = 0; i < n; i++) {
    if (!ls_Read(&buf[i].cartId, sizeof(buf[i].cartId), 1, f))
      return 0;
    if (!ls_Read(&buf[i].buildingId, sizeof(buf[i].buildingId), 1, f))
      return 0;
    if (!ls_Read(buf[i].loadSlots, sizeof(buf[i].loadSlots), 1, f))
      return 0;
    if (!ls_Read(buf[i].unloadSlots, sizeof(buf[i].unloadSlots), 1, f))
      return 0;
  }
  for (i = 0; i < n; i += k) {
    for (k = 1; i + k < n && buf[i + k].cartId == buf[i].cartId; k++)
      ;
    c = gm_FindObjectInst(buf[i].cartId);
    if (rt_SetRoute(c, &buf[i], k) == 0) {
      mem_Free(buf);
      return 0;
    }
  }
  mem_Free(buf);
  return 1;
}
