/* testplay.c -- The scripted test player, the port's test hook (include/testplay.h; the script's format and parser:
   src/zig/testplay.zig): TESTPLAYER=<file> makes this copy's player issue the script's commands when the game clock
   reaches their times, through the functions the interface calls (include/pcmd.h). A command that does not fit the
   game as it developed (no such building) is skipped and traced. A dialog's command runs its button's code at the
   next frame of the game screen, as a click would, not inside the minute's message: its waits run the network. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "ai.h"
#include "cm.h"
#include "netsum.h"
#include "pcmd.h"
#include "testplay.h"
#include "lc.h"
#include "f3gm.h"
#include "d3.h"
#include "menu.h"

static int tp_On;
static int tp_NetIdTraced;
/* the step taken from the script and not run yet: one that runs at a frame (testplay_AtFrame), due in a minute */
static TPSTEP tp_Due;
static int tp_HasDue;
/* a step runs a dialog's code, which waits for its answer and runs the network meanwhile: the steps due then wait
   for the next frame, as a player's clicks wait for the dialog */
static int tp_InDialog;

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

  if (ai_lpBuildings == 0 || ai_PlayerId == AI_NO_CHAR)
    return 0;
  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    if (ai_lpBuildings[i].type == gb_NULL || ai_lpBuildings[i].owner != ai_PlayerId || (int)ai_lpBuildings[i].type != type)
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

/* the building's k-th cart as the personnel book's cart list has them (lcdom.c ai_ShowBldCarts): by its home
   building, wherever it is. A building's object list holds the carts standing in it; one on its way stands in the
   town's transport building (gb_TRANSPORT_STADT), and when it leaves depends on the run's timing. */
static AIOBJ *tp_Cart(AIBLD *b, int k) {
  AIOBJ *carts[sizeof(ai_stBldCartList.carts) / sizeof(ai_stBldCartList.carts[0])];

  return k >= 0 && k < gm_BuildingCarts(b, carts) ? carts[k] : 0;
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

/* the n-th (from 0) free site of the building kind, in ai_FindBauplaetze's order; 0: none */
static D3OBJECT *tp_BuildSite(int kind, int n) {
  char name[LC_BUILD_NAME];
  D3OBJECT *sites[LC_BUILD_SITES];
  int count;
  int i;

  if (ai_BuildingName(kind, name) == 0)
    return 0;
  memset(sites, 0, sizeof(sites));
  count = ai_FindBauplaetze(name, sites);
  for (i = 0; i < count; i++)
    if (sites[i] != 0 && n-- == 0)
      return sites[i];
  return 0;
}

/* ai_ConstructionWindow's choice of a kind and lc_GebaeudeAusrichten's of a site, without their windows: the kinds
   the window lists, paid from the player's money (the town's buildings, paid from its seat, are left out); of the
   kind's models the first, where the window takes one at random */
static void tp_Build(const TPSTEP *st, const char *line) {
  char models[LC_MODELS][LC_MODEL_PATH];
  AICHAR *me = &ai_Chars[ai_PlayerId];
  D3OBJECT *site;
  int kind = st->args[0];
  int group;
  int cost;
  int money;
  int scene;

  if (kind <= gb_NULL || kind >= AI_BUILDING_TYPES) {
    netsum_Trace("testplayer: skipped \"%s\": no building kind %d", line, kind);
    return;
  }
  group = gm_BuildingClass(kind);
  if (!lc_BuildGroupOpen(group) || group == LC_BUILD_GROUP_TOWN || gm_MayTakeJob(kind, ai_PlayerId) != 1 ||
      ai_BTypesPtr[kind].kind == gt_RATHAUS || ai_BTypesPtr[kind].kind == gt_GEFAENGNIS) {
    netsum_Trace("testplayer: skipped \"%s\": the player may not build the kind %d (job %d)", line, kind, me->jobId);
    return;
  }
  cost = gm_BuildingKindCost(me, kind);
  money = gm_SumSlotAmounts(me->inventory, ai_OwnPlayer);
  if (money < cost) {
    netsum_Trace("testplayer: skipped \"%s\": %d money for a cost of %d", line, money, cost);
    return;
  }
  if (lc_BuildingModels(kind, models) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no model of the kind %d", line, kind);
    return;
  }
  scene = d3_CurrentScene;
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  site = tp_BuildSite(kind, st->args[1]);
  if (site == 0) {
    d3if_SelectScene(scene, 1);
    netsum_Trace("testplayer: skipped \"%s\": no free site %d of the kind %d", line, st->args[1], kind);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (cost %d of %d money)", line, cost, money);
  lc_SendConstruction(kind, group, site, models[0]);
  d3if_SelectScene(scene, 1);
}

/* ai_ChangeProfessionWindow's checks before it asks, for a profession it offers (another one pcmd_ChangeProfession
   does not issue): another profession than the current one (a player without any job finds every one disabled), not
   while its master's exam runs, the action points */
static void tp_Profession(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  int group = st->args[0];

  if (group >= AI_PROFESSION_FIRST && group <= AI_PROFESSIONS) {
    if (gm_TitleJob(me->id, group) == me->jobId) {
      netsum_Trace("testplayer: skipped \"%s\": the button is disabled (job %d)", line, me->jobId);
      return;
    }
    if (he_FindEvent(2, HE_FIND_CHR, ai_PlayerId, HE_FIND_KIND, HE_MEISTER_BESTANDEN) != 0) {
      netsum_Trace("testplayer: skipped \"%s\": the master's exam runs", line);
      return;
    }
    if (me->money < ai_ProfessionCost(me, group)) {
      netsum_Trace("testplayer: skipped \"%s\": %d action points", line, me->money);
      return;
    }
  }
  netsum_Trace("testplayer: \"%s\" (job %d, action points %d)", line, me->jobId, me->money);
  pcmd_ChangeProfession(group);
}

/* ai_MasterLetterWindow's choice of the hire window (a building without a master whose letter is no notice) and
   ai_MasterHireWindow's request; the master walks to the building's main object, where the window takes the room its
   panel shows */
static void tp_Hire(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIOBJ *room;
  int kind;

  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  kind = ai_BTypesPtr[b->type].kind;
  if (kind == gt_GELDLEIHE || kind == gt_LAGERHAUS || gm_FindCharacterByMaster(b) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the master letter of building %d offers no hire", line, b->id);
    return;
  }
  room = gm_BuildingMainObject(b);
  if (!lc_SendMasterHire(b, gm_IsHomeType(b) != 0 ? -1 : room != 0 ? room->objId : -1)) {
    netsum_Trace("testplayer: skipped \"%s\": a master is being hired for building %d", line, b->id);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d)", line, b->id);
}

/* the dialog's code ran: its waits ended with the answer's slot state (CM_SLOT_DONE, CM_SLOT_REFUSED), which the
   netsim checks (tools/testplay_check.zig) */
static void tp_Answered(const char *line, int state) {
  netsum_Trace("testplayer: answered \"%s\": %s", line,
               state == CM_SLOT_DONE      ? "done"
               : state == CM_SLOT_REFUSED ? "refused"
                                          : "none");
}

/* the quicksave key's function (ai_SpeedKeys): a network game's request goes to the server, whose save then runs on
   every machine (ai_SaveNetworkGame); only the host may ask, and not while a player takes part in a party */
static void tp_Quicksave(const char *line) {
  if ((ai_GameFlags & GAME_HOST) == 0 || ai_HasQuicksavePlayer() == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the game offers no quicksave (flags 0x%x)", line, ai_GameFlags);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (the network's quicksave)", line);
  tp_InDialog = 1;
  tp_Answered(line, ai_Quicksave());
  tp_InDialog = 0;
}

/* ai_StorageWindow's buttons on the player's building, with what greys them out (sv_CheckCharacterFlag's box: the
   master's work orders keep the window shut) and the money sv_CheckGoodAmount asks; the capacity's confirmation
   box answered yes */
static void tp_Store(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIOBJ *store = b != 0 ? lc_StoreOf(b, b->objList) : 0;
  AICHAR *master;
  int slot = st->cmd == TP_STORESLOT;
  int price = slot ? LC_STORE_SLOT_PRICE : LC_STORE_CAPACITY_PRICE;
  int money;

  if (store == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no store of a building %d.%d", line, st->args[0],
                 st->args[1]);
    return;
  }
  master = gm_FindCharacterByMaster(b);
  if (master != 0 && (master->flags1b4 & AI_WORK_ORDER_ACTIVE) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the master of building %d runs it", line, b->id);
    return;
  }
  if (slot ? (st->args[2] != LC_STORE_ROW_FIRST && st->args[2] != LC_STORE_ROW_SECOND) ||
                 !lc_StoreSlotOffered(b, store, st->args[2])
           : !lc_StoreCapacityOffered(b, store)) {
    netsum_Trace("testplayer: skipped \"%s\": the window does not offer it (levels %d %d, capacity %d)", line,
                 store->level.lvl1c, store->level.lvl1d, store->count);
    return;
  }
  money = gm_SumSlotAmounts(ai_Chars[ai_PlayerId].inventory, ai_OwnPlayer);
  if (money < price) {
    netsum_Trace("testplayer: skipped \"%s\": %d money for a price of %d", line, money, price);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, store %d, levels %d %d, capacity %d)", line, b->id, store->objId,
               store->level.lvl1c, store->level.lvl1d, store->count);
  tp_InDialog = 1;
  tp_Answered(line, slot ? lc_BuyStoreSlot(b, store, st->args[2]) : lc_BuyStoreCapacity(b, store));
  tp_InDialog = 0;
}

/* the courtship order (ord.c's handler: no living spouse) with no courtship of the player's running
   (ai_CourtshipWindow's list), its list's k-th candidate (from 0) confirmed */
static void tp_Court(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *spouse = me->relatives[0] != -1 ? gm_FindChar(me->relatives[0]) : 0;
  AICHAR *partner;
  AIJOB *ev;
  int ids[LC_COURTSHIP_CANDIDATES];
  int n;

  if (spouse != 0 && spouse->health != 0 && spouse->kind != AICHAR_DEAD) {
    netsum_Trace("testplayer: skipped \"%s\": the player is married (%d)", line, spouse->netId);
    return;
  }
  for (ev = he_FindEvent(1, 0, HE_WERBUNG); ev != 0; ev = he_NextEvent())
    if (ev->partner1 == me->netId) {
      netsum_Trace("testplayer: skipped \"%s\": the player courts %d", line, ev->partner2);
      return;
    }
  ai_FindCandidateIds(me, &n, ids);
  partner = st->args[0] >= 0 && st->args[0] < n ? gm_FindChar(ids[st->args[0]]) : 0;
  if (partner == 0) {
    netsum_Trace("testplayer: skipped \"%s\": %d candidates", line, n);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (character %d of %d candidates)", line, partner->netId, n);
  tp_InDialog = 1;
  tp_Answered(line, lc_SendCourtship(partner));
  tp_InDialog = 0;
}

static void tp_Run(const TPSTEP *st) {
  char line[TP_LINE_SIZE];
  AIBLD *b;
  AIOBJ *cart;
  AIOBJ *goods;
  AIOBJ *room;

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
      netsum_Trace("testplayer: skipped \"%s\": the player has no cart %d of a building %d.%d", line, st->args[2],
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
      netsum_Trace("testplayer: skipped \"%s\": no cart %d of a building %d.%d", line, st->args[2], st->args[0],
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
  case TP_WORKORDER:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, flags 0x%x)", line, b->id, b->owner, b->workSet.flags);
    pcmd_SetWorkOrder(b, st->args[2], st->args[3]);
    return;
  case TP_STOCK:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, stock %d, owner's money %d)", line, b->id, b->owner,
                 gm_SumSlotAmounts(b->objList, ai_OwnPlayer),
                 b->owner != AI_NO_CHAR ? gm_SumSlotAmounts(ai_Chars[b->owner].inventory, ai_OwnPlayer) : 0);
    pcmd_SetBankStock(b, st->args[2]);
    return;
  case TP_CELLAR:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    room = b != 0 ? gm_Query(b->objList, 1, 0, ob_WEINKELLER) : 0;
    if (room == 0 && b != 0)
      room = b->objList;
    if (room == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with an object", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, object %d of type %d, cellar %d, owner's money %d)", line,
                 b->id, b->owner, room->objId, room->id, gm_SumSlotAmounts(room->list, ai_OwnPlayer),
                 b->owner != AI_NO_CHAR ? gm_SumSlotAmounts(ai_Chars[b->owner].inventory, ai_OwnPlayer) : 0);
    pcmd_SetCellarMoney(room, st->args[2]);
    return;
  case TP_BUDGET:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, budget %d)", line, b->id, b->owner, b->budget);
    pcmd_SetMasterBudget(b, st->args[2]);
    return;
  case TP_BUYOUT:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, master %d, earnings %d, daySum %d)", line, b->id, b->owner,
                 b->masterId, b->earnings, b->daySum);
    pcmd_TownBuyout(b);
    return;
  case TP_HIRE:
    tp_Hire(st, line);
    return;
  case TP_PROFESSION:
    tp_Profession(st, line);
    return;
  case TP_BUILD:
    tp_Build(st, line);
    return;
  case TP_QUICKSAVE:
    tp_Quicksave(line);
    return;
  case TP_STORESLOT:
  case TP_STORECAP:
    tp_Store(st, line);
    return;
  case TP_COURT:
    tp_Court(st, line);
    return;
  case TP_CREST:
    netsum_Trace("testplayer: \"%s\" (crest %d)", line, ai_Chars[ai_PlayerId].ref54);
    pcmd_ChooseCrest(AI_CREST_PICTURE + st->args[0]);
    return;
  }
  netsum_Trace("testplayer: skipped \"%s\": unknown command", line);
}

/* the steps due; at a minute up to the first that runs at a frame, which waits for it */
static void tp_RunDue(int frame) {
  TPSTEP st;
  unsigned int now;

  if (!tp_On || ai_PlayerId == AI_NO_CHAR || tp_InDialog)
    return;
  now = testplay_TimeKey(ai_Time_rec.year, ai_Time_rec.hour, ai_Time_rec.min);
  for (;;) {
    if (!tp_HasDue && !testplay_Next(now, &tp_Due))
      return;
    tp_HasDue = 1;
    if (!frame && testplay_AtFrame(tp_Due.cmd))
      return;
    tp_HasDue = 0;
    st = tp_Due;
    /* the issuer of the player commands' outcome lines (pcmd: ... by <net id>), by which the netsim finds them
       (tools/testplay_check.zig) */
    if (!tp_NetIdTraced) {
      netsum_Trace("testplayer: net id %u", ai_Chars[ai_PlayerId].netId);
      tp_NetIdTraced = 1;
    }
    tp_Run(&st);
  }
}

void tp_Minute(void) {
  tp_RunDue(0);
}

void tp_Frame(void) {
  tp_RunDue(1);
}
