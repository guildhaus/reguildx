/* testplay.c -- The scripted test player, the port's test hook (include/testplay.h; the script's format and parser:
   src/zig/testplay.zig): TESTPLAYER=<file> makes this copy's player issue the script's commands when the game clock
   reaches their times, through the functions the interface calls (include/pcmd.h). A command that does not fit the
   game as it developed (no such building) is skipped and traced. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "ai.h"
#include "cm.h"
#include "netsum.h"
#include "pcmd.h"
#include "testplay.h"

static int tp_On;

void tp_Configure(const char *file) {
  FILE *f;
  char *text;
  long len;
  unsigned int bad = 0, firstBad = 0;
  int n;

  f = fopen(file, "rb");
  if (f == 0) {
    netsum_Trace("testplayer: no script %s", file);
    return;
  }
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  text = (char *)malloc(len + 1);
  if (text == 0) {
    fclose(f);
    return;
  }
  len = (long)fread(text, 1, len, f);
  fclose(f);
  n = testplay_Load(text, (unsigned int)len, &bad, &firstBad);
  free(text);
  netsum_Trace("testplayer: script %s: %d steps, %u lines skipped (the first: line %u)", file, n, bad, firstBad);
  tp_On = n > 0;
}

/* the player's own n-th building (in the building table's order) of the building type type, 0: none */
static AIBLD *tp_OwnBuilding(int type, int n) {
  int i;

  if (ai_lpBuildings == 0 || ai_PlayerId == 0xffff)
    return 0;
  for (i = 0; i < 0x100; i++) {
    if (ai_lpBuildings[i].type == 0 || ai_lpBuildings[i].owner != ai_PlayerId || (int)ai_lpBuildings[i].type != type)
      continue;
    if (n-- == 0)
      return &ai_lpBuildings[i];
  }
  return 0;
}

static AIBLD *tp_AnyBuilding(int type, int n) {
  int i;

  if (ai_lpBuildings == 0)
    return 0;
  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    if (ai_lpBuildings[i].type == gb_NULL || (int)ai_lpBuildings[i].type != type)
      continue;
    if (n-- == 0)
      return &ai_lpBuildings[i];
  }
  return 0;
}

static AIOBJ *tp_Cart(const AIBLD *b, int k) {
  AIOBJ *o;

  for (o = b->objList; o != 0; o = o->next)
    if (ai_Goods != 0 && ai_Goods[o->id].type == AI_GOODS_CART && k-- == 0)
      return o;
  return 0;
}

/* the k-th goods of the building's store, found as the transport window finds it (lcdom.c ai_TransportWindow) */
static AIOBJ *tp_StoreGoods(AIBLD *b, int k) {
  AIOBJ *store;
  AIOBJ *o;

  store = gm_Query(b->objList, 2, 0, ob_LAGERFLAECHE, 6);
  if (store == 0)
    store = gm_Query(b->objList, 2, 0, ob_LAGERFLAECHE_ALLGEMEIN, 6);
  if (store == 0)
    return 0;
  for (o = store->list; o != 0; o = o->next)
    if (k-- == 0)
      return o;
  return 0;
}

static void tp_Run(const TPSTEP *st) {
  char line[0x100];
  AIBLD *b;
  AIOBJ *cart;
  AIOBJ *goods;

  if (testplay_Format(st, line, sizeof(line)) < 0)
    strcpy(line, "?");
  switch (st->cmd) {
  case TP_WAGE:
  case TP_TREATMENT:
    b = tp_OwnBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d)", line, b->id);
    if (st->cmd == TP_WAGE)
      pcmd_SetLabour(b, st->args[2], PCMD_KEEP);
    else
      pcmd_SetLabour(b, PCMD_KEEP, st->args[2]);
    return;
  case TP_NAME:
  case TP_FEES:
  case TP_INTEREST:
    b = tp_OwnBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d)", line, b->id);
    if (st->cmd == TP_NAME)
      pcmd_RenameBuilding(b, st->text);
    else if (st->cmd == TP_FEES)
      pcmd_SetBankFees(b, st->args[2], st->args[3]);
    else
      pcmd_SetBankInterest(b, st->args[2]);
    return;
  case TP_ESCORT:
    b = tp_OwnBuilding(st->args[0], st->args[1]);
    cart = b != 0 ? tp_Cart(b, st->args[2]) : 0;
    if (cart == 0) {
      netsum_Trace("testplayer: skipped \"%s\": the player has no cart %d at a building %d.%d", line, st->args[2],
                   st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (object %d, escort %d)", line, cart->objId, cart->cart.escort);
    pcmd_SetCartEscort(cart, st->args[3]);
    return;
  case TP_PATROL:
  case TP_PATROLON:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    cart = b != 0 ? tp_Cart(b, st->args[2]) : 0;
    if (cart == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no cart %d at a building %d.%d", line, st->args[2], st->args[0],
                   st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, object %d, level %d, on %d)", line, b->id, b->owner,
                 cart->objId, cart->cart.patrolLevel, cart->cart.patrolOn);
    if (st->cmd == TP_PATROL)
      pcmd_SetCartPatrolLevel(cart, st->args[3]);
    else
      pcmd_SetCartPatrolOn(cart, st->args[3]);
    return;
  case TP_RESERVE:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    goods = b != 0 ? tp_StoreGoods(b, st->args[2]) : 0;
    if (goods == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no goods %d in a store of a building %d.%d", line, st->args[2],
                   st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, object %d, reserve %u)", line, b->id, b->owner, goods->objId,
                 goods->reserve);
    pcmd_SetGoodsReserve(goods, st->args[3]);
    return;
  case TP_CREST:
    netsum_Trace("testplayer: \"%s\" (crest %d)", line, ai_Chars[ai_PlayerId].ref54);
    pcmd_ChooseCrest(AI_CREST_PICTURE + st->args[0]);
    return;
  }
  netsum_Trace("testplayer: skipped \"%s\": unknown command", line);
}

void tp_Minute(void) {
  TPSTEP st;
  unsigned int now;

  if (!tp_On || ai_PlayerId == 0xffff)
    return;
  now = testplay_TimeKey(ai_Time_rec.year, ai_Time_rec.hour, ai_Time_rec.min);
  while (testplay_Next(now, &st))
    tp_Run(&st);
}
