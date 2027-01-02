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
#include "viewchaos.h"
#include "lc.h"
#include "f3gm.h"
#include "d3.h"
#include "menu.h"
#include "amt.h"
#include "gv.h"
#include "f3init.h"
#include "sv.h" /* sv_SendToJob */
#include "sv_t.h" /* ai_ScriptQuery */
#include "hst.h"
#include "aishared.h"
#include "ch.h" /* CHARACTER, a character's scene: its group */
#include "he.h" /* the questions */
#include "ahm.h" /* the alchemist */
#include "d2.h"
#include "am.h" /* the cannon's aim */
#include "rt.h"
#include "mission.h" /* the mission's end */

/* the action points of the threat letter (lcdom.c), the denunciation (ai_DenounceWindow) and the intimidation
   (lcamt.c) */
#define TP_THREAT_COST 2
#define TP_DENOUNCE_COST 3
#define TP_INTIMIDATE_COST 2
/* the pamphlet's text variants (lcdom.c: util_Random(0x1d)) */
#define TP_PAMPHLET_VARIANTS 0x1d
/* AICHAR.standing's mark of a kept lover (he.c AI_STANDING_KEPT) */

int tp_SetupsOn;
static int tp_On;
static int tp_NetIdTraced;
/* the step taken from the script and not run yet: one that runs at a frame (testplay_AtFrame), due in a minute */
static TPSTEP tp_Due;
static int tp_HasDue;
/* the game minutes a dialog's step waits for the game screen's frame (a screen above it: the player's own duel or
   scene, a window) before the test player traces that it waits, once: the netsim's check names the cause of a
   step the run's end found waiting */
#define TP_SCREEN_WAIT 5
static int tp_DueWaitTraced;
/* a step runs a dialog's code, which waits for its answer and runs the network meanwhile: the steps due then wait
   for the next frame, as a player's clicks wait for the dialog */
static int tp_InDialog;
/* the send slot of the last setup (tp_Setup): a dialog's step waits until it has arrived, as the dialog reads the
   state it makes; a held step would otherwise run in the frame its setup is sent in, when steps due at different
   minutes are run together after a screen or the quicksave held them */
static int tp_SetupSlot = CM_SLOT_NONE;
/* the clock minute the last step ran in and its script time: a step held past its time runs a minute after the
   step before it, as a player's next click, so that what that one sent has arrived, as it had at the script's
   times; steps of one script time still run together */
static unsigned int tp_RanMinute = ~0u;
static unsigned int tp_RanTime;
/* ORDMSG.kind of the privileges panel's list query and an order's answer to it when listed (ai_PrivilegesPanel's
   first page) */
#define TP_ORDER_LIST 1
#define TP_ORDER_LISTED 2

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

/* the n-th building (by its id: the order they were built in) of the building type type, the player's own (own) or
   of any owner, 0: none. Not by the table's order: a building built in the run takes the first free slot, the one
   a demolished building left, so that it would come before the others of its type at random */
static AIBLD *tp_NthBuilding(int type, int n, int own) {
  AIBLD *b, *best = 0;
  int i, after = -1;

  if (own && ai_PlayerId == AI_NO_CHAR)
    return 0;
  for (; n >= 0; n--, after = best->id) {
    best = 0;
    for (i = 0; i < AI_MAX_BUILDINGS; i++) {
      b = &ai_Buildings[i];
      if (b->type != gb_NULL && (int)b->type == type && (!own || b->owner == ai_PlayerId) && b->id > after &&
          (best == 0 || b->id < best->id))
        best = b;
    }
    if (best == 0)
      return 0;
  }
  return best;
}

static AIBLD *tp_OwnBuilding(int type, int n) { return tp_NthBuilding(type, n, 1); }

static AIBLD *tp_AnyBuilding(int type, int n) { return tp_NthBuilding(type, n, 0); }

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

  store = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_LAGERFLAECHE, 6);
  if (store == 0)
    store = gm_Query(AI_BLD_OBJECTS(b), 2, 0, ob_LAGERFLAECHE_ALLGEMEIN, 6);
  if (store == 0)
    return 0;
  for (o = AI_OBJ_LINKS(store)->list; o != 0; o = AI_OBJ_LINKS(o)->next)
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
      ai_BldProtos[kind].kind == gt_RATHAUS || ai_BldProtos[kind].kind == gt_GEFAENGNIS) {
    netsum_Trace("testplayer: skipped \"%s\": the player may not build the kind %d (job %d)", line, kind,
                 me->professionTitle);
    return;
  }
  cost = gm_BuildingKindCost(me, kind);
  money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(me), ai_TownSlot);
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
    if (gm_TitleJob(me->id, group) == me->professionTitle) {
      netsum_Trace("testplayer: skipped \"%s\": the button is disabled (job %d)", line, me->professionTitle);
      return;
    }
    if (he_FindEvent(2, HE_FIND_CHR, ai_PlayerId, HE_FIND_KIND, HE_MEISTER_BESTANDEN) != 0) {
      netsum_Trace("testplayer: skipped \"%s\": the master's exam runs", line);
      return;
    }
    if (me->actionPoints < ai_ProfessionCost(me, group)) {
      netsum_Trace("testplayer: skipped \"%s\": %d action points", line, me->actionPoints);
      return;
    }
  }
  netsum_Trace("testplayer: \"%s\" (job %d, action points %d)", line, me->professionTitle, me->actionPoints);
  pcmd_ChangeProfession(group);
}

/* the master letter's goods slider and factor slider on its copy of the setting, sent as its exit sends it (lcamt.c
   ai_MasterLetterSettings) */
static void tp_Setting(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AIPRODSETTING view;
  int place = st->args[2];

  if (b == 0 || !ai_SettingView(b, &view)) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with goods", line, st->args[0], st->args[1]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d of %d, setting %s, factor %d)", line, b->id, b->owner,
               ai_FindSetting(b->id) != 0 ? "kept" : "new", (int)(view.factor * 100.0f));
  if (place >= 0 && place < AI_SETTING_SLOTS)
    ai_SpreadSettingWeight(&view, view.slots[place].good, (unsigned char)st->args[3]);
  pcmd_SetProductionSetting(b, &view, st->args[4]);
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
  kind = ai_BldProtos[b->type].kind;
  if (kind == gt_GELDLEIHE || kind == gt_LAGERHAUS || gm_FindCharacterByMaster(b) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the master letter of building %d offers no hire", line, b->id);
    return;
  }
  room = gm_BuildingMainObject(b);
  if (!lc_SendMasterHire(b, gm_IsCountrySite(b) != 0 ? -1 : room != 0 ? room->objId : -1)) {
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

/* CANNON: the cannon window's fire of one ball (svcannon.c ai_CannonScene's slot, ai_CannonExplosion) from the
   player's building at a building of any owner, aimed by the computers' solution (aicannon.c ai_AimCannon) with the
   lightest ball and no spread */
static void tp_Cannon(const TPSTEP *st, const char *line) {
  AIBLD *from = tp_OwnBuilding(st->args[0], st->args[1]);
  AIBLD *to = tp_AnyBuilding(st->args[2], st->args[3]);
  D3VECTOR4 pa, pb, dir, up, side, start;
  SPHEREVOLUME par;
  SHOTREC s;
  float rng[4], elev, yaw, speed, f, charge;
  int m, k, cost, x;
  const G9BALL *bl = &ai_CannonBalls[0];

  if (from == 0 || to == 0 || ai_BuildingAimPoints(from, &pa.v, to, &pb.v) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": no such buildings", line);
    return;
  }
  f = gv_CannonItemFactor(from);
  ai_SphereVolume(ai_IronDensity, bl->c, &par);
  ai_PositionShare(bl->a, f * bl->b, &par, rng);
  rng[2] = -0.2617994f;
  rng[3] = 0.7853982f;
  if (ai_SolveCannonAim(&pa.v, &pb.v, rng, &elev, &yaw, &speed, &dir.v, &up.v, &side.v) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": out of range", line);
    return;
  }
  k = (int)((speed - rng[0]) * 100.0f / (rng[1] - rng[0]));
  if (gv_CannonCost(&ai_Chars[ai_PlayerId], 0, k, 1, &cost, &x) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player cannot pay the ball", line);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d at %d, at %d %d %d, %d%% of the range)", line, from->id, to->id,
               (int)pb.x, (int)pb.y, (int)pb.z, k);
  tp_InDialog = 1;
  if (gv_FindEffect(from->id) == 0) {
    m = gv_RequestEffectLoad(from);
    while (m != -1 && cm_GetSlotState(m) == CM_SLOT_PENDING)
      sv_RunFrame(0, 0x20007);
  }
  m = -1;
  if (gv_FindEffect(from->id) != 0) {
    charge = (f * bl->b - bl->a) * (k * 0.01f) + bl->a;
    start.x = pa.x + dir.x * 50.0f;
    start.y = pa.y + dir.y * 50.0f;
    start.z = pa.z + dir.z * 50.0f;
    ai_InitShot(&s, &start.v, &dir.v, charge, bl->c, ai_IronDensity);
    m = gv_FireShots(from, &ai_Chars[ai_PlayerId], &s, 0, 0, gv_SalvoCharge(0, k, 1), cost, x);
    while (m != -1 && cm_GetSlotState(m) == CM_SLOT_PENDING)
      sv_RunFrame(0, 0x20007);
  }
  tp_InDialog = 0;
  /* the window's state as its close leaves it (svcannon.c ai_CannonPanel): this machine's own, which a save keeps
     in its local trailer */
  gv_Cannon.bld = from->id;
  gv_Cannon.sliderA = 0;
  gv_Cannon.sliderB = k;
  gv_Cannon.selected = 0;
  gv_Cannon.camTarget[0] = elev;
  gv_Cannon.camTarget[1] = yaw;
  gv_Cannon.camTarget[2] = 0;
  tp_Answered(line, m == -1 ? CM_SLOT_REFUSED : cm_GetSlotState(m));
}

/* the minutes a host's QUICKSAVE waits after its time while a fight is built, which refuses the save: a player waits
   for the fight's end, the steps after it with it, so the trace keeps the script's order */
#define TP_QUICKSAVE_WAIT 120
static int tp_QuicksaveWaitTraced;

static int tp_QuicksaveWaits(const TPSTEP *st, unsigned int now) {
  if (st->cmd != TP_QUICKSAVE || (ai_GameFlags & (GAME_NETWORK | GAME_HOST)) != (GAME_NETWORK | GAME_HOST) ||
      ai_HasQuicksavePlayer() != 0 || now >= st->time + TP_QUICKSAVE_WAIT) {
    tp_QuicksaveWaitTraced = 0;
    return 0;
  }
  if (!tp_QuicksaveWaitTraced)
    netsum_Trace("testplayer: the quicksave waits: a fight is built");
  tp_QuicksaveWaitTraced = 1;
  return 1;
}

/* the quicksave key's function (ai_SpeedKeys): a network game's request goes to the server, whose save then runs on
   every machine (ai_SaveNetworkGame); only the host may ask, and not while a fight is built. Single
   player saves Quicksave.SAV at once, but not in the tutorial */
static void tp_Quicksave(const char *line) {
  if ((ai_GameFlags & GAME_NETWORK) == 0) {
    if ((ai_GameFlags & GAME_TUTORIAL) != 0) {
      netsum_Trace("testplayer: skipped \"%s\": the tutorial offers no quicksave", line);
      return;
    }
    /* single player's save is written when ai_Quicksave returns: no answer to wait for, its slot state none */
    netsum_Trace("testplayer: \"%s\" (single player's quicksave)", line);
    ai_Quicksave();
    tp_Answered(line, CM_SLOT_DONE);
    return;
  }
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
  AIOBJ *store = b != 0 ? lc_StoreOf(b, AI_BLD_OBJECTS(b)) : 0;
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
  if (master != 0 && (master->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the master of building %d runs it", line, b->id);
    return;
  }
  if (slot ? (st->args[2] != LC_STORE_ROW_FIRST && st->args[2] != LC_STORE_ROW_SECOND) ||
                 !lc_StoreSlotOffered(b, store, st->args[2])
           : !lc_StoreCapacityOffered(b, store)) {
    netsum_Trace("testplayer: skipped \"%s\": the window does not offer it (levels %d %d, capacity %d)", line,
                 store->slots.first, store->slots.second, store->count);
    return;
  }
  money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot);
  if (money < price) {
    netsum_Trace("testplayer: skipped \"%s\": %d money for a price of %d", line, money, price);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, store %d, levels %d %d, capacity %d)", line, b->id, store->objId,
               store->slots.first, store->slots.second, store->count);
  tp_InDialog = 1;
  tp_Answered(line, slot ? lc_BuyStoreSlot(b, store, st->args[2]) : lc_BuyStoreCapacity(b, store));
  tp_InDialog = 0;
}

/* lc.c, lcdom.c */
int ai_UpdateMarketGoodsList(AIOBJ *stall, AIOBJ *market);
int ai_TransportFromLager(int lagerId, AIOBJ *cart, AIBLD *bld, int priced, AICHAR *source, float negotiation,
                          unsigned char town, unsigned int mode);

/* the market stand panel's objects (lcdom.c ai_TransportWindow's panelIds) */
static const int tp_MarketStands[] = {0x95, 0x92, 0x93, 0x94, 0x97, 0x96, 0x2db};
#define TP_MARKET_STANDS ((int)(sizeof(tp_MarketStands) / sizeof(tp_MarketStands[0])))
/* ai_TransportWindow's mode of the market stand: its info panel (8) and the stand's store (1) */
#define TP_MARKET_MODE 9

/* the market stand's transport window (lcdom.c ai_TransportWindow, mode 9) of the home town's market, as the player
   drops goods of its list on the inventory window: the grid of the stand's goods, the input icon at n of the k-th
   in store that the inventory takes (gm_TakeableCount), and the window's ai_TransportFromLager at a market (priced,
   the negotiation factor left at 1), which waits for its send group. The box of its money check is clicked away
   (tp_ClicksBox) */
static void tp_MarketBuy(const TPSTEP *st, const char *line) {
  AIBLD *b = ai_MarketBuilding();
  AIOBJ *stand = 0, *market, *stall = 0;
  LCPRODSLOT *slot = 0;
  int form, i, n, k, state, any = 0;

  /* the stands' goods the inventory takes sell out late in a run, each by chance: the next stand stands in */
  for (n = 0; n < TP_MARKET_STANDS && slot == 0 && b != 0 && st->args[0] >= 0 && st->args[0] < TP_MARKET_STANDS &&
              st->args[2] >= 1;
       n++) {
    stand = gm_Query(AI_BLD_OBJECTS(b), 2, 0, tp_MarketStands[(st->args[0] + n) % TP_MARKET_STANDS], 6);
    if (stand == 0 || (market = gm_Query(AI_OBJ_LINKS(stand)->list, 2, 0, ob_POTENTIAL, 6)) == 0)
      continue;
    if ((stall = gm_Query(AI_OBJ_LINKS(stand)->list, 2, 4, AI_GOODS_PRODUCTION_STORE, 6)) == 0)
      stall = gm_Query(AI_OBJ_LINKS(stand)->list, 1, 4, AI_GOODS_STORE);
    if (stall == 0)
      continue;
    any = 1;
    ai_InitProductionTables();
    ai_UpdateMarketGoodsList(stall, market);
    for (k = st->args[1], i = 0; i < 16 && slot == 0; i++)
      if (ai_ProdGoods[i].good != 0 && ai_ProdGoods[i].amount > 0 &&
          gm_TakeableCount(&ai_Chars[ai_PlayerId], ai_ProdGoods[i].good, 1) > 0 && k-- == 0)
        slot = &ai_ProdGoods[i];
  }
  if (!any) {
    netsum_Trace("testplayer: skipped \"%s\": no market stand %d with goods", line, st->args[0]);
    return;
  }
  if (slot == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no stand from %d has enough goods the inventory takes", line,
                 st->args[0]);
    return;
  }
  form = d2_OpenForm(0, 0, "Handel\\Handel_Transport");
  d2_SetForm(form, 1);
  slot->check = d2_WinOpenInputIcon(slot->x + 0xf, slot->y + 6, slot->good + 0xdf, 0x8a, d2_LastWindow);
  d2_SetObjValue(slot->check, 0, slot->amount, st->args[2], 0);
  netsum_Trace("testplayer: \"%s\" (stand %d, goods %d, amount %d, price %d, money %d)", line, stand->objId,
               slot->good, slot->amount, (int)gm_GoodsPrice(slot->good, ai_TownSlot),
               gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot));
  tp_InDialog = 1;
  ai_TransportFromLager(ai_Chars[ai_PlayerId].netId, stall, b, 1, &ai_Chars[ai_PlayerId], 1.0f, ai_TownSlot,
                        TP_MARKET_MODE);
  tp_InDialog = 0;
  state = cm_SendGroupState();
  d2_CloseView(form);
  ai_InitProductionTables();
  tp_Answered(line, state == 1 ? CM_SLOT_DONE : CM_SLOT_REFUSED);
}

int tp_ClicksBox(void) { return tp_On && tp_InDialog; }

/* the courtship order (ord.c's handler: no living spouse) with no courtship of the player's running
   (ai_CourtshipWindow's list), its list's k-th candidate (from 0) confirmed */
static void tp_Court(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *spouse = me->relatives[0] != -1 ? gm_FindChar(me->relatives[0]) : 0;
  AICHAR *partner;
  HEEVENT *ev;
  int ids[LC_COURTSHIP_CANDIDATES];
  int n;

  if (spouse != 0 && spouse->lifeState != 0 && spouse->kind != AICHAR_DEAD) {
    netsum_Trace("testplayer: skipped \"%s\": the player is married (%d)", line, spouse->netId);
    return;
  }
  for (ev = he_FindEvent(1, 0, HE_WERBUNG); ev != 0; ev = he_NextEvent())
    if (ev->courtship.suitor == (int)me->netId) {
      netsum_Trace("testplayer: skipped \"%s\": the player courts %d", line, ev->courtship.courted);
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

/* the k-th (from 0) candidate of the player's courtship list (ai_CourtshipListWindow's); 0: none, n their count */
static AICHAR *tp_Candidate(int k, int *n) {
  int ids[LC_COURTSHIP_CANDIDATES];

  ai_FindCandidateIds(&ai_Chars[ai_PlayerId], n, ids);
  return k >= 0 && k < *n ? gm_FindChar(ids[k]) : 0;
}

/* JOB's column of a move out of his job */
#define TP_NO_COLUMN (-1)

/* whether the building's master runs it, which keeps the player's windows of it shut (sv_CheckCharacterFlag) */
static int tp_MasterRuns(AIBLD *b) {
  AICHAR *master = gm_FindCharacterByMaster(b);

  return master != 0 && (master->workSet.flags & AI_WORK_ORDER_ACTIVE) != 0;
}

/* the building's k-th worker in the characters' order, 0: none */
static AICHAR *tp_Worker(AIBLD *b, int k) {
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    if (ai_Chars[i].id == AI_NO_CHAR || ai_Chars[i].kind != AICHAR_WORKER || ai_Chars[i].lifeState == 0 ||
        ai_BuildingOf(ai_Chars[i].workplace) != b)
      continue;
    if (k-- == 0)
      return &ai_Chars[i];
  }
  return 0;
}

/* the goods of the production window's column of b, -1 none; its store in *store */
static int tp_ColumnGood(AIBLD *b, int column, AIOBJ **store) {
  AIOBJ *room = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_POTENTIAL);
  int goods[LC_PRODUCTION_COLUMNS];

  *store = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_LAGERFLAECHE);
  if (room == 0 || *store == 0 || column < 0 || column >= lc_ProductionGoods(room, goods, 0))
    return -1;
  return goods[column];
}

static void tp_Produce(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *worker;
  AIOBJ *store;
  HEEVENT *job;
  int good;
  int refusal;

  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  if (tp_MasterRuns(b)) {
    netsum_Trace("testplayer: skipped \"%s\": the master of building %d runs it", line, b->id);
    return;
  }
  good = tp_ColumnGood(b, st->args[2], &store);
  if (good < 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d's window has no column %d", line, b->id, st->args[2]);
    return;
  }
  refusal = lc_ProductionRefusal(store, good);
  if (refusal != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the window boxes the goods %d (text %d)", line, good, refusal);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, goods %d)", line, b->id, good);
  tp_InDialog = 1;
  job = lc_ProductionJob(b, store, good);
  tp_InDialog = 0;
  tp_Answered(line, job != 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED);
  if (job == 0)
    return;
  netsum_Trace("testplayer: production job %d, stage %d", job->id, job->stage);
  /* the window's marked member, sent to the job in the frame its order came back */
  worker = tp_Worker(b, st->args[3]);
  if (worker != 0)
    sv_SendToJob(b, 0, worker->id, job);
}

static void tp_Job(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AICHAR *worker = b != 0 ? tp_Worker(b, st->args[2]) : 0;
  AIOBJ *store;
  HEEVENT *job = 0;
  int good;

  if (worker == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no worker %d of a building %d.%d", line, st->args[2], st->args[0],
                 st->args[1]);
    return;
  }
  if (b->owner == ai_PlayerId && tp_MasterRuns(b)) {
    netsum_Trace("testplayer: skipped \"%s\": the master of building %d runs it", line, b->id);
    return;
  }
  if (st->args[3] != TP_NO_COLUMN) {
    good = tp_ColumnGood(b, st->args[3], &store);
    for (job = good >= 0 ? he_FindEvent(2, 0, HE_PRODUKTION, 3, b->id) : 0; job != 0; job = he_NextEvent())
      if (job->production.good == good)
        break;
    if (job == 0) {
      netsum_Trace("testplayer: skipped \"%s\": building %d has no job of column %d", line, b->id, st->args[3]);
      return;
    }
  }
  netsum_Trace("testplayer: \"%s\" (building %d of %d, worker %d, job kind %d)", line, b->id, b->owner,
               worker->netId, worker->jobKind);
  pcmd_JobMove(worker, job);
}

static void tp_Staff(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *worker;

  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  if (st->cmd == TP_HIREWORKER) {
    if (st->args[2] < 0 || st->args[2] >= HE_HIRE_ROWS) {
      netsum_Trace("testplayer: skipped \"%s\": no applicant row %d", line, st->args[2]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d)", line, b->id);
    lc_HireWorker(b, st->args[2], gm_BuildingMainObject(b), HE_HIRE_APPRENTICE);
    return;
  }
  worker = tp_Worker(b, st->args[2]);
  if (worker == 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d has no worker %d", line, b->id, st->args[2]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, worker %d)", line, b->id, worker->netId);
  lc_FireWorker(b, worker);
}

/* the k-th (from 0) upgrade of bld's type that bld lacks, as the master's ai.c ai_BuyUpgrade's first pass finds
   them (the type's slots: a workshop's goods, of type 2 or 6, then its upgrades), and its workshop; 0: none */
static int tp_Upgrade(AIBLD *bld, int k, AIOBJ **rec) {
  const AIBLDPROTO *bt = &ai_BldProtos[bld->type];
  int first = 0;
  int good, i;

  for (i = 0; i < bt->objCount; i++) {
    good = bt->treeObjects[i] & 0x7fff;
    if (good == 0)
      continue;
    if (ai_ObjProtos[good].type == 2 || ai_ObjProtos[good].type == 6)
      first = good;
    else if (first != 0 && gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, good) == 0 && k-- == 0) {
      *rec = gm_Query(AI_BLD_OBJECTS(bld), 1, 0, first);
      return *rec != 0 ? good : 0;
    }
  }
  return 0;
}

/* the purchases whose figures the round report shows, on the player's building, each paid from the player's money
   (sv_CheckGoodAmount's): a new cart of the kind (ai_BuyCartWindow, below LC_CARTS_MAX carts), the renovation's part
   (ai_RenovationWindow, a condition below 100) and the tech tree's k-th upgrade the building lacks, paid in goods
   (ai_TechTreeWindow, where the script query allows it and none of it is on order), each confirmed */
static void tp_Purchase(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIOBJ *rec = 0;
  HEEVENT *o;
  int arg = st->args[2];
  int price, points, good = 0;

  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  if (st->cmd == TP_CART) {
    if (arg < 0 || arg >= LC_CART_KINDS || gm_BuildingCarts(b, 0) >= LC_CARTS_MAX) {
      netsum_Trace("testplayer: skipped \"%s\": no cart kind %d, or building %d has %d carts", line, arg, b->id,
                   gm_BuildingCarts(b, 0));
      return;
    }
    price = lc_CartPrice(arg);
  } else if (st->cmd == TP_RENOVATE) {
    if (arg < LC_RENOVATE_QUARTER || arg > LC_RENOVATE_ALL || b->condition >= 100) {
      netsum_Trace("testplayer: skipped \"%s\": no part %d, or building %d at condition %d", line, arg, b->id,
                   b->condition);
      return;
    }
    price = lc_RenovationCost(b, arg, &points);
  } else {
    good = tp_Upgrade(b, arg, &rec);
    if (good == 0 || ai_ScriptQuery(0x2b, b, 0, good) == 0 || ai_ObjProtos[good].noSale != 0) {
      netsum_Trace("testplayer: skipped \"%s\": building %d offers no upgrade %d paid in goods (goods %d)", line,
                   b->id, arg, good);
      return;
    }
    for (o = he_FindEvent(2, 0, HE_UPGRADE_DUMMY, 3, b->id); o != 0; o = he_NextEvent())
      if (o->objectUpgrade.from == rec->objId && o->objectUpgrade.good == good)
        break;
    if (o != 0) {
      netsum_Trace("testplayer: skipped \"%s\": building %d has the goods %d on order", line, b->id, good);
      return;
    }
    price = lc_TechPrice(good);
  }
  if (gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot) < price) {
    netsum_Trace("testplayer: skipped \"%s\": not the money for a price of %d", line, price);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, price %d, goods %d)", line, b->id, price, good);
  if (st->cmd == TP_CART)
    lc_BuyCart(b, arg);
  else if (st->cmd == TP_RENOVATE)
    lc_Renovate(b, points, price);
  else
    lc_BuyTech(b, rec, good);
}

/* the setups (pcmd.h pcmd_Test*), player commands that every machine applies alike */
static void tp_Setup(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *partner;
  AIBLD *b;
  AIOBJ *store;
  int n;

  switch (st->cmd) {
  case TP_LEVEL:
    netsum_Trace("testplayer: \"%s\" (level %d)", line, me->titleLevel);
    tp_SetupSlot = pcmd_TestLevel(st->args[0]);
    return;
  case TP_POINTS:
    netsum_Trace("testplayer: \"%s\" (action points %d)", line, me->actionPoints);
    tp_SetupSlot = pcmd_TestActionPoints(st->args[0]);
    return;
  case TP_SPOUSE:
    partner = tp_Candidate(st->args[0], &n);
    if (partner == 0) {
      netsum_Trace("testplayer: skipped \"%s\": %d candidates", line, n);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (character %d of %d candidates, spouse %d)", line, partner->netId, n,
                 me->relatives[0]);
    tp_SetupSlot = pcmd_TestSpouse(partner);
    return;
  case TP_SICK:
    netsum_Trace("testplayer: \"%s\" (ailments 0x%x)", line, me->ailments);
    tp_SetupSlot = pcmd_TestSickness();
    return;
  case TP_OFFICE:
    netsum_Trace("testplayer: \"%s\" (office kind %d)", line, me->officeKind);
    tp_SetupSlot = pcmd_TestOffice(st->args[0]);
    return;
  case TP_ROOM:
    netsum_Trace("testplayer: \"%s\" (home %d)", line,
                 ai_BuildingOf(me->residence) != 0 ? ai_BuildingOf(me->residence)->id : -1);
    tp_SetupSlot = pcmd_TestHomeRoom(st->args[0]);
    return;
  case TP_CONDITION:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, condition %d)", line, b->id, b->owner, b->condition);
    tp_SetupSlot = pcmd_TestBuildingCondition(b, st->args[2]);
    return;
  case TP_PIECE:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d)", line, b->id, b->owner);
    tp_SetupSlot = pcmd_TestPiece(b, st->args[2]);
    return;
  case TP_HISTORY:
    netsum_Trace("testplayer: \"%s\" (event id %d)", line, ai_Ids.nextEventId);
    tp_SetupSlot = pcmd_TestHistory(st->args[0]);
    return;
  case TP_PEACE:
    netsum_Trace("testplayer: \"%s\" (standing 0x%x)", line, me->standing);
    tp_SetupSlot = pcmd_TestPeace();
    return;
  case TP_MONEY:
    netsum_Trace("testplayer: \"%s\" (money %d)", line, gm_SumSlotAmounts(AI_CHAR_OBJECTS(me), ai_TownSlot));
    tp_SetupSlot = pcmd_TestMoney(st->args[0]);
    return;
  case TP_MISSION:
    netsum_Trace("testplayer: \"%s\" (mission mode %d, partner %d)", line, ai_MissionMode, ai_MissionPartner);
    tp_SetupSlot = pcmd_TestMission(st->args[0]);
    return;
  case TP_SLOTS:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    store = b != 0 ? lc_StoreOf(b, AI_BLD_OBJECTS(b)) : 0;
    if (store == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no store of a building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, store %d, levels %d %d)", line, b->id, b->owner,
                 store->objId, store->slots.first, store->slots.second);
    tp_SetupSlot = pcmd_TestStoreSlots(store, st->args[2]);
    return;
  case TP_SKILLS:
    netsum_Trace("testplayer: \"%s\" (stealth %d)", line, me->skills[AI_SKILL_STEALTH]);
    tp_SetupSlot = pcmd_TestSkills(st->args[0]);
    return;
  case TP_HOSTAGE:
  case TP_BLAZE:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    if (b == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, held rounds %d)", line, b->id, b->owner, me->heldRounds);
    tp_SetupSlot = st->cmd == TP_HOSTAGE ? pcmd_TestHostage(b, st->args[2]) : pcmd_TestFire(b, st->args[2]);
    return;
  }
}

/* KIDNAPSTART: the kidnap button of a thieves' guild of any owner (crimewin.c ai_KidnapStart), issued as the window
   issues it: when a ransom to end comes before any of a character held yet */
static void tp_KidnapStart(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  HEEVENT *e;
  AICHAR *victim;
  int ransoms = 0;

  if (b == 0 || ai_BldProtos[b->type].kind != gt_DIEBESGILDE) {
    netsum_Trace("testplayer: skipped \"%s\": no thieves' guild %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  for (e = he_FindEvent(1, 0, HE_SPIELER_ENTFUEHRT); e != 0; e = he_NextEvent()) {
    if (e->ransom.guild != b->id)
      continue;
    victim = gm_FindChar(e->ransom.victim);
    if (victim != 0 && victim->heldRounds > 0)
      break;
    if (e->stage != HE_STAGE_ENDED)
      ransoms++;
  }
  if (ransoms == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no ransom of guild %d to end", line, b->id);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (guild %d of %d, %d ransoms)", line, b->id, b->owner, ransoms);
  pcmd_EndRansoms(b);
}

/* the running fire of the building b, as the building window finds it for its button; 0 none */
static HEEVENT *tp_Fire(const AIBLD *b) {
  HEEVENT *e;

  if (b == 0)
    return 0;
  for (e = he_FindEvent(1, 0, HE_EVT_BRAND); e != 0; e = he_NextEvent())
    if (e->burning.building == b->id && e->stage != HE_STAGE_ENDED)
      return e;
  return 0;
}

/* ESCAPE: the escape of the player held by a thieves' guild of any owner (crimewin.c ai_HostageEscape, confirmed),
   tried again up to the script's number of times while the player is held and has the action points, each attempt
   waited for */
static void tp_Escape(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  int k, state = CM_SLOT_REFUSED;

  if (b == 0 || ai_BldProtos[b->type].kind != gt_DIEBESGILDE || b->hostage != (int)me->netId ||
      me->heldRounds <= 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player is no hostage of a guild %d.%d", line, st->args[0],
                 st->args[1]);
    return;
  }
  if (me->actionPoints < me->heldRounds * 2) {
    netsum_Trace("testplayer: skipped \"%s\": %d action points for %d held rounds", line, me->actionPoints,
                 me->heldRounds);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (guild %d, held rounds %d, action points %d)", line, b->id, me->heldRounds,
               me->actionPoints);
  tp_InDialog = 1;
  for (k = 0; k < st->args[2]; k++) {
    if (k > 0) {
      if (b->hostage != (int)me->netId || me->heldRounds <= 0 || me->actionPoints < me->heldRounds * 2)
        break;
      netsum_Trace("testplayer: again \"%s\" (attempt %d, action points %d)", line, k + 1, me->actionPoints);
    }
    state = cm_AwaitSlot(pcmd_EscapeHostage(b), SV_FRAME_WAIT);
  }
  tp_InDialog = 0;
  tp_Answered(line, state);
}

/* EXTINGUISH: the fire fighting window's offer for the player's burning building (lcdom.c ai_FireFightingWindow),
   picked again up to the script's number of times while it burns and the player has the action points, each pick
   waited for */
static void tp_Extinguish(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  int k, state = CM_SLOT_REFUSED;

  if (tp_Fire(b) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no burning building %d.%d of the player", line, st->args[0],
                 st->args[1]);
    return;
  }
  if (me->actionPoints < st->args[2]) {
    netsum_Trace("testplayer: skipped \"%s\": %d action points", line, me->actionPoints);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, fire %d, action points %d)", line, b->id, tp_Fire(b)->id,
               me->actionPoints);
  tp_InDialog = 1;
  for (k = 0; k < st->args[3]; k++) {
    if (k > 0) {
      if (tp_Fire(b) == 0 || me->actionPoints < st->args[2])
        break;
      netsum_Trace("testplayer: again \"%s\" (pick %d, action points %d)", line, k + 1, me->actionPoints);
    }
    state = cm_AwaitSlot(pcmd_FightFire(b, st->args[2]), SV_FRAME_WAIT);
  }
  tp_InDialog = 0;
  tp_Answered(line, state);
}

void tp_RunHistory(int command) {
  /* the commands' arguments after their names: a fifth of the faith KATHOLISCH names, in two groups; the number
     ai_CommandBreakGuildSeats reads and drops; the siege's, the donation's, the participation's and the uprising's
     read none; the robber knights for three rounds from the north; the plague's count, 4, which its runs count down */
  char faith[] = "-KATHOLISCH_20_2";
  char seats[] = "-0";
  char none[] = "";
  char raider[] = "-N3";
  char plague[] = "-4";
  AISHARED region = ai_SharedBegin(AI_PART_EVENTS);

  if (command == HST_FAITH_CHANGE)
    ai_CommandFaithChange(0, 0, faith);
  else if (command == HST_BREAK_GUILD_SEATS)
    ai_CommandBreakGuildSeats(0, 0, seats);
  else if (command == HST_SIEGE_START)
    ai_CommandSiegeStart(0, 0, none);
  else if (command == HST_DONATION)
    ai_CommandViewDonation(0, 0, none);
  else if (command == HST_PARTICIPATION)
    ai_CommandParticipation(0, 0, none);
  else if (command == HST_REMOTE_TRADE_RAIDER)
    ai_CommandRemoteTradeRaider(0, 0, raider);
  else if (command == HST_PLAGUE)
    ai_CommandPlague(0, 0, plague);
  else if (command == HST_UPRISING)
    ai_CommandUprising(0, 0, none);
  ai_SharedEnd(region);
}

/* the crime master's people KIDNAP, ATTACK and RAID send (tp_Crime): the kidnapping's most (ai_CalcMeisterDiebe:
   one to three by a draw), the raid window's (crimewin.c ai_CityWatchCrewWindow), every id of a message */
#define TP_KIDNAPPERS 3
#define TP_RAIDERS 6
#define TP_CREW_IDS ((int)(sizeof(((AIMSG *)0)->ids) / sizeof(int)))

/* up to n people of b into ids as its master picks them (ai.c AI_FILL_IDS: titled, no job), wherever they stand
   (the master takes those standing in it: at the day's start they come from their homes); with busy, then
   those on a watch, then those on a country patrol, then those training in it (he_c.c he_AllocStudy), whom a town
   guard's windows send as the player selected them (crimewin.c): its master may keep all of them on these for
   hours, the patrol's out of the town. -1 for the rest of TP_CREW_IDS; their count */
static int tp_Crew(const AIBLD *b, int n, int busy, int *ids) {
  static const int jobs[] = {0, HE_STREIFE, HE_UMLAND_PATROL, HE_SPIELER_TRAINIEREN};
  const AICHAR *c;
  int i, pass, k = 0;

  for (pass = 0; pass < (busy ? (int)(sizeof(jobs) / sizeof(jobs[0])) : 1); pass++) {
    for (i = 0; i < AI_MAX_CHARS && k < n; i++) {
      c = &ai_Chars[i];
      if (c->id == AI_NO_CHAR || c->lifeState == 0 || ai_BuildingOf(c->workplace) != b || !c->staffKind)
        continue;
      if (c->job == 0 ? pass == 0 : pass != 0 && he_JobKind(c->job) == jobs[pass])
        ids[k++] = c->netId;
    }
  }
  for (i = k; i < TP_CREW_IDS; i++)
    ids[i] = -1;
  return k;
}

/* ROBBERY's gang: up to n of b's people as tp_Crew picks them, then those on an ambush, whom a camp's master may keep
   on it all day, then those training in it, for hours (the robbery window sends whom the player selected), but its
   owner; their count */
static int tp_Gang(const AIBLD *b, int n, int *ids) {
  static const int jobs[] = {HE_UEBERFALL, HE_SPIELER_TRAINIEREN};
  const AICHAR *c;
  int i, pass, k = tp_Crew(b, n, 0, ids);

  for (pass = 0; pass < (int)(sizeof(jobs) / sizeof(jobs[0])); pass++) {
    for (i = 0; i < AI_MAX_CHARS && k < n; i++) {
      c = &ai_Chars[i];
      if (c->id != AI_NO_CHAR && c->lifeState != 0 && ai_BuildingOf(c->workplace) == b && c->staffKind &&
          i != b->owner &&
          c->job != 0 && he_JobKind(c->job) == jobs[pass])
        ids[k++] = c->netId;
    }
  }
  return k;
}

/* KIDNAP, ATTACK, RAID and ROBBERY: the message the crime master of the building from sends (ai.c
   ai_CalcMeisterDiebe's kidnapping, ai_CalcAngriff's attack), or a town guard's raid window, a robbers' camp's robbery
   window (lc.c), against the building to with up to the script's number of people, from this machine */
static void tp_Crime(const TPSTEP *st, const char *line) {
  AIBLD *from = tp_AnyBuilding(st->args[0], st->args[1]);
  AIBLD *to = tp_AnyBuilding(st->args[2], st->args[3]);
  int most = st->cmd == TP_KIDNAP ? TP_KIDNAPPERS : st->cmd == TP_RAID ? TP_RAIDERS : TP_CREW_IDS;
  AIMSG msg;
  int kind, n;

  if (st->args[4] < 1 || st->args[4] > most) {
    netsum_Trace("testplayer: skipped \"%s\": not 1 .. %d people", line, most);
    return;
  }
  if (from == 0 || to == 0 || from->owner == AI_NO_CHAR || to->owner == AI_NO_CHAR || from->owner == to->owner) {
    netsum_Trace("testplayer: skipped \"%s\": no two buildings of two owners", line);
    return;
  }
  kind = ai_BldProtos[from->type].kind;
  memset(&msg, 0, sizeof(msg));
  msg.to = ai_Chars[from->owner].netId;
  msg.fromId = from->id;
  msg.time = ai_Clock;
  msg.flags = 1;
  if (st->cmd == TP_KIDNAP) {
    if (kind != gt_DIEBESGILDE || gm_Query(AI_BLD_OBJECTS(from), 1, 0, ob_DIEBESGILDE_GEFAENGNIS) == 0 ||
        from->hostage != -1) {
      netsum_Trace("testplayer: skipped \"%s\": building %d is no thieves' guild with a prison and no hostage", line,
                   from->id);
      return;
    }
    msg.type = HE_ENTFUEHREN;
    msg.arg[0] = ai_Chars[to->owner].netId;
    msg.arg[1] = to->id;
    msg.arg[2] = from->id;
  } else if (st->cmd == TP_RAID) {
    if (kind != gt_STADTWACHE) {
      netsum_Trace("testplayer: skipped \"%s\": building %d is no town guard", line, from->id);
      return;
    }
    msg.type = HE_RAZZIA;
    msg.flags = 2;
    msg.arg[0] = to->id;
    msg.arg[1] = from->id;
  } else if (st->cmd == TP_ROBBERY) {
    if (kind != gt_RAEUBERLAGER) {
      netsum_Trace("testplayer: skipped \"%s\": building %d is no robbers' camp", line, from->id);
      return;
    }
    msg.type = HE_RAUBZUG;
    msg.arg[0] = to->id;
    msg.arg[1] = from->id;
  } else {
    if (kind != gt_DIEBESGILDE && kind != gt_STADTWACHE) {
      netsum_Trace("testplayer: skipped \"%s\": building %d is no thieves' guild or town guard", line, from->id);
      return;
    }
    msg.type = HE_ANGRIFF;
    msg.arg[0] = to->id;
    msg.arg[1] = from->id;
  }
  if (st->cmd == TP_ROBBERY)
    n = tp_Gang(from, st->args[4], msg.ids);
  else
    n = tp_Crew(from, st->args[4], st->cmd == TP_RAID, msg.ids);
  if (n == 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d has nobody free%s", line, from->id,
                 st->cmd == TP_RAID      ? " or on a watch, patrol or training"
                 : st->cmd == TP_ROBBERY ? " or on an ambush or training"
                                         : "");
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d of %d against building %d of %d, %d people, event id %d)", line,
               from->id, from->owner, to->id, to->owner, n, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* WATCH: the watch a human's city watch window (crimewin.c ai_CityWatchWindow) sends from the town guard from to the
   building to, with up to the script's number of people, as the owner's message from this machine */
static void tp_Watch(const TPSTEP *st, const char *line) {
  AIBLD *from = tp_AnyBuilding(st->args[0], st->args[1]);
  AIBLD *to = tp_AnyBuilding(st->args[2], st->args[3]);
  int most = (int)(sizeof(((AIMSG *)0)->patrol.guards) / sizeof(int));
  int ids[TP_CREW_IDS];
  AIMSG msg;
  int i, n;

  if (st->args[4] < 1 || st->args[4] > most) {
    netsum_Trace("testplayer: skipped \"%s\": not 1 .. %d people", line, most);
    return;
  }
  if (from == 0 || to == 0 || from->owner == AI_NO_CHAR) {
    netsum_Trace("testplayer: skipped \"%s\": no owned building and another", line);
    return;
  }
  if (ai_BldProtos[from->type].kind != gt_STADTWACHE) {
    netsum_Trace("testplayer: skipped \"%s\": building %d is no town guard", line, from->id);
    return;
  }
  n = tp_Crew(from, st->args[4], 1, ids);
  if (n == 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d has nobody free or on a watch, patrol or training", line,
                 from->id);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_STREIFE;
  msg.to = ai_Chars[from->owner].netId;
  msg.fromId = from->id;
  msg.time = ai_Clock;
  msg.flags = 2;
  msg.patrol.target = to->id;
  msg.patrol.bld = from->id;
  for (i = 0; i < most; i++)
    msg.patrol.guards[i] = ids[i];
  netsum_Trace("testplayer: \"%s\" (building %d of %d to building %d, %d people, event id %d)", line, from->id,
               from->owner, to->id, n, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* DEMOLISH: the building window's demolition (lcdom.c), its owner's message, from this machine */
static void tp_Demolish(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AIMSG msg;

  if (b == 0 || b->owner == AI_NO_CHAR) {
    netsum_Trace("testplayer: skipped \"%s\": no owned building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_GEB_ABREISSEN;
  msg.flags = 1;
  msg.to = ai_Chars[b->owner].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.arg[0] = b->id;
  netsum_Trace("testplayer: \"%s\" (building %d of %d, event id %d)", line, b->id, b->owner, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* whether the privileges panel offers the order to the player: ord_DispatchOrder's list query without a partner,
   answered 2, as ai_PrivilegesPanel lists its first page */
static int tp_OrderOffered(int order) {
  ORDMSG m;

  memset(&m, 0, sizeof(m));
  m.kind = TP_ORDER_LIST;
  return ord_DispatchOrder(order, &ai_Chars[ai_PlayerId], &m) == TP_ORDER_LISTED;
}

/* whether the player has the action points and the money a window asks (sv_CheckActionPoints, sv_CheckGoodAmount, which
   would show a box instead); traced as skipped when not */
static int tp_Affords(const char *line, int points, int price) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  int money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(me), ai_TownSlot);

  if (me->actionPoints >= points && money >= price)
    return 1;
  netsum_Trace("testplayer: skipped \"%s\": %d action points and %d money for %d and %d", line, me->actionPoints, money,
               points, price);
  return 0;
}

/* an order's window where the panel offers it: traced as skipped when not */
static int tp_Offered(const char *line, int order) {
  AICHAR *me = &ai_Chars[ai_PlayerId];

  if (tp_OrderOffered(order))
    return 1;
  netsum_Trace("testplayer: skipped \"%s\": the panel does not offer the order %d (level %d, spouse %d, ailments "
               "0x%x, standing 0x%x, elections 0x%x, office %d)",
               line, order, me->titleLevel, me->relatives[0], me->ailments, me->standing, me->elections,
               me->officeKind);
  return 0;
}

/* SABOTAGE: the player's sabotage window's order (lcdom.c ai_SabotageCallback) against the building of another owner,
   at the window's price, from the player's residence, from this machine */
static void tp_Sabotage(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AICHAR *me = &ai_Chars[ai_PlayerId];
  ORDMSG arg;
  AIMSG msg;
  int price;

  if (b == 0 || b->owner == AI_NO_CHAR || b->owner == ai_PlayerId) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d of another owner", line, st->args[0], st->args[1]);
    return;
  }
  if (he_NoProtectionEvent(b) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d is protected", line, b->id);
    return;
  }
  memset(&arg, 0, sizeof(arg));
  arg.kind = 1;
  price = (int)(gm_GetWorth(me->id) * 0.02f + gm_EquipmentValue(b, 100) * 0.05f);
  if (ord_DispatchOrder(0x1b, me, &arg) & 2)
    price /= 2;
  if (!tp_Affords(line, 0, price))
    return;
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_SABOTAGE;
  msg.to = me->netId;
  msg.fromId = ai_BuildingOf(me->residence) != 0 ? ai_BuildingOf(me->residence)->id : -1;
  msg.time = ai_Clock;
  msg.flags = 1;
  msg.sabotage.price = price;
  msg.sabotage.bld = b->id;
  netsum_Trace("testplayer: \"%s\" (building %d of %d, price %d, event id %d)", line, b->id, b->owner, price,
               ai_Ids.nextEventId);
  cm_BeginGroup("sabotage");
  cm_SendLongMessage(&msg);
  cm_EndGroup("sabotage");
}

/* DARKCORNER: the dark corner window's robbery (lc.c ai_DarkCornerTable) of the inn with its dark corner, as its
   owner's message from the inn's work room, from this machine */
static void tp_DarkCorner(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AIOBJ *room;
  AIMSG msg;

  if (b == 0 || b->owner == AI_NO_CHAR || ai_BldProtos[b->type].kind != gt_WIRTSHAUS ||
      gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_DUNKLE_ECKE) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no owned inn %d.%d with a dark corner", line, st->args[0],
                 st->args[1]);
    return;
  }
  room = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_WIRTSHAUS_ARBEITSRAUM);
  if (room == 0)
    room = gm_GetGebaeudeHauptraum(b);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_DUNKLE_ECKE;
  msg.flags = 2;
  msg.to = ai_Chars[b->owner].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.arg[1] = b->id;
  msg.arg[2] = room != 0 ? room->objId : -1;
  netsum_Trace("testplayer: \"%s\" (inn %d of %d, room %d, event id %d)", line, b->id, b->owner, msg.arg[2],
               ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* the k-th (from 0, in the character table's order) other living player character, human or computer: a computer
   answers an insult with a duel by a chance (he_person.c he_RunInsult), a human never */
static AICHAR *tp_OtherPlayer(int k) {
  AICHAR *c;
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    c = &ai_Chars[i];
    if (c->id == AI_NO_CHAR || i == ai_PlayerId || c->lifeState == 0 || c->kind == AICHAR_DEAD)
      continue;
    if (c->kind != AICHAR_COMPUTER && !ai_IsHuman(c))
      continue;
    if (k-- == 0)
      return c;
  }
  return 0;
}

/* the haunting's price (HEEVENT.haunting.paid) the graveyard owner's way 0 sets (am_grave.c ai_DecideGraveyardOwner0)
   */
#define TP_HAUNT_PAID 4

/* HAUNT's haunter: one of the graveyard's raised dead, as the owner picks them (am_grave.c ai_PickRandomBuildingChar:
   not haunting already), else one of its workers (a short run raises few), else another of its people but its owner
   (a run's course may take its workers: one who dislikes its owner quits by a draw at a round's end, main.c
   main_EndRound); without a job, or for busy one on a job (one of the graveyard's errands: a production, the grave
   care, a training), which the haunting takes him from, before one of the other kind; 0 none */
static AICHAR *tp_Haunter(const AIBLD *b, int busy) {
  AICHAR *pick = 0;
  AICHAR *c;
  int i, rank, best = -1;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    c = &ai_Chars[i];
    if (c->id == AI_NO_CHAR || c->lifeState == 0 || ai_BuildingOf(c->workplace) != b || c->jobKind == HE_SPUK ||
        i == b->owner)
      continue;
    rank = ((c->job != 0) == (busy != 0)) * 4 + (c->kind == AICHAR_UNDEAD) * 2 +
           (c->kind == AICHAR_UNDEAD || c->kind == AICHAR_WORKER);
    if (rank > best) {
      best = rank;
      pick = c;
    }
  }
  return pick;
}

/* HAUNT: the graveyard owner's haunting 0x88 of the k-th other player character (tp_OtherPlayer) at its home, the
   message am_grave.c ai_ExecGraveyardOwner0 sends, from this machine */
static void tp_Haunt(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AICHAR *victim = tp_OtherPlayer(st->args[2]);
  AICHAR *haunter;
  AIBLD *home;
  AIMSG msg;

  if (b == 0 || b->owner == AI_NO_CHAR || ai_BldProtos[b->type].kind != gt_FRIEDHOF || victim == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no owned graveyard %d.%d or no such player", line, st->args[0],
                 st->args[1]);
    return;
  }
  home = ai_BuildingOf(victim->residence) != 0 ? ai_BuildingOf(victim->residence) : ai_BuildingOf(victim->workplace);
  if (home == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player %u has no home", line, victim->netId);
    return;
  }
  haunter = tp_Haunter(b, st->args[3]);
  if (haunter == 0) {
    netsum_Trace("testplayer: skipped \"%s\": graveyard %d has nobody to haunt", line, b->id);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_SPUK;
  msg.flags = 2;
  msg.to = ai_Chars[b->owner].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.arg[0] = home->id;
  msg.arg[1] = victim->netId;
  msg.arg[2] = haunter->netId;
  msg.arg[3] = TP_HAUNT_PAID;
  msg.ids[0] = haunter->netId;
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %d, %u kind %d, job kind %d, haunts %u at building %d, event id "
               "%d)",
               line, b->id, b->owner, haunter->netId, haunter->kind, haunter->jobKind, victim->netId, home->id,
               ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* an owned graveyard of any owner, else 0 and the line traced as skipped */
static AIBLD *tp_Graveyard(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);

  if (b != 0 && b->owner != AI_NO_CHAR && ai_BldProtos[b->type].kind == gt_FRIEDHOF && gv_Yard(b) != 0)
    return b;
  netsum_Trace("testplayer: skipped \"%s\": no owned graveyard %d.%d", line, st->args[0], st->args[1]);
  return 0;
}

/* MEET: the graveyard owner's meeting 0x90, the fog of the radius and the kind (0 .. 2) over the building to, the
   message am_grave.c ai_ExecGraveyardOwner1 sends, from this machine */
static void tp_Meet(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  AIBLD *to = tp_AnyBuilding(st->args[2], st->args[3]);
  AIMSG msg;

  if (b == 0)
    return;
  if (to == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[2], st->args[3]);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_TREFFEN;
  msg.flags = 2;
  msg.to = ai_Chars[b->owner].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.arg[0] = to->id;
  msg.arg[1] = st->args[4];
  msg.arg[2] = st->args[5];
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %d over building %d, event id %d)", line, b->id, b->owner, to->id,
               ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* PACT: the player's pact 0x8e of the seance's sacrifice for the amount, due 72 hours later, the message svgrave.c
   ai_SeanceSacrifice sends (without the seance), from this machine */
static void tp_Pact(const TPSTEP *st, const char *line) {
  AIMSG msg;

  if (st->args[0] <= 0) {
    netsum_Trace("testplayer: skipped \"%s\": no amount", line);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_PAKT_FRIST;
  msg.to = ai_Chars[ai_PlayerId].netId;
  msg.fromId = -1;
  msg.time = ai_Clock;
  msg.flags = 1;
  msg.arg[0] = st->args[0];
  netsum_Trace("testplayer: \"%s\" (event id %d)", line, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* SENTENCE: the trial's sentence of the other player character k, as the trial's host passes it (cmscene.c
   cm_RunTrial); only the pillory's and the fine's, whose judges it does not read */
static void tp_Sentence(const TPSTEP *st, const char *line) {
  AICHAR *c = tp_OtherPlayer(st->args[0]);

  if (st->args[1] < 0 || st->args[1] > 3) {
    netsum_Trace("testplayer: skipped \"%s\": no pillory or fine", line);
    return;
  }
  if (c == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no other player %d", line, st->args[0]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (character %d, event id %d)", line, c->id, ai_Ids.nextEventId);
  gv_PassSentence(c, st->args[1], 0, 0, 0);
}

/* the k-th other player character (tp_OtherPlayer), else 0 and the line traced as skipped */
static AICHAR *tp_Other(int k, const char *line) {
  AICHAR *c = tp_OtherPlayer(k);

  if (c == 0)
    netsum_Trace("testplayer: skipped \"%s\": no other player %d", line, k);
  return c;
}

/* a quarrel's or deed's message from the player to the character `to` about `about`, as its window sends it, from
   this machine */
static void tp_SendDeed(const char *line, AIMSG *msg, const AICHAR *about) {
  msg->time = ai_Clock;
  netsum_Trace("testplayer: \"%s\" (character %d of kind %d, event id %d)", line, about->id, about->kind,
               ai_Ids.nextEventId);
  cm_SendLongMessage(msg);
}

/* THREAT: the threat window's letter 0x2e (lcdom.c) to the k-th other player character once its roll passed, for its
   2 action points */
static void tp_Threat(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AIMSG msg;

  if (c == 0 || !tp_Affords(line, TP_THREAT_COST, 0))
    return;
  cm_SendApDelta(me->netId, -TP_THREAT_COST);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_DROHEN;
  msg.to = c->netId;
  msg.fromId = -1;
  msg.flags = 2;
  msg.arg[0] = c->netId;
  msg.arg[1] = me->netId;
  tp_SendDeed(line, &msg, c);
}

/* DENOUNCE: the denunciation window's message 0x2f (lcdom.c ai_DenounceWindow) of the k-th other player character to
   the j-th, the judge, for its 3 action points */
static void tp_Denounce(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AICHAR *judge = tp_Other(st->args[1], line);
  AIMSG msg;

  if (c == 0 || judge == 0)
    return;
  if (c == judge) {
    netsum_Trace("testplayer: skipped \"%s\": the culprit is the judge", line);
    return;
  }
  if (!tp_Affords(line, TP_DENOUNCE_COST, 0))
    return;
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_ANSCHWAERZEN_MSG;
  msg.to = judge->netId;
  msg.fromId = judge->netId;
  msg.flags = 9;
  msg.arg[0] = c->netId;
  msg.arg[1] = me->netId;
  msg.arg[2] = judge->netId;
  tp_SendDeed(line, &msg, judge);
  cm_SendApDelta(me->netId, -TP_DENOUNCE_COST);
}

/* PAMPHLET: the pamphlet window's message 0x35 (lcdom.c) about the k-th other player character */
static void tp_Pamphlet(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AIMSG msg;

  if (c == 0)
    return;
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_PAMPHLET;
  msg.to = me->netId;
  msg.fromId = me->netId;
  msg.flags = 2;
  msg.pamphlet.when = ai_Clock;
  msg.pamphlet.variant = (unsigned char)(st->args[0] % TP_PAMPHLET_VARIANTS);
  msg.pamphlet.about = c->netId;
  tp_SendDeed(line, &msg, c);
}

/* BLACKMAIL: the blackmail 0x45 of the k-th other player character: variant 0 the blackmail order's once its roll
   passed (lcamt.c), which is not offered while the player blackmails (ord.c ord_BlackmailBuildingOrder), 1 / 2 the
   refused interrogation's of the council or the church (trialwin.c ai_SendInterrogationRefusal) */
static void tp_Blackmail(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AIMSG msg;

  if (c == 0)
    return;
  if (st->args[1] < 0 || st->args[1] > 2) {
    netsum_Trace("testplayer: skipped \"%s\": no variant %d", line, st->args[1]);
    return;
  }
  if (st->args[1] == 0 && (me->standing & AI_STANDING_BLACKMAILER) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player blackmails already", line);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_ERPRESSUNG;
  msg.to = me->netId;
  msg.fromId = st->args[1] == 0 ? (int)me->netId : -1;
  msg.flags = 2;
  msg.arg[0] = me->netId;
  msg.arg[1] = c->netId;
  msg.arg[2] = st->args[1];
  tp_SendDeed(line, &msg, c);
}

/* LATEINSULT: the insult order's letter 0x47 (lcamt.c lc_SendInsult, its first texts 0x1d6d / 0x1d76) to the k-th
   other player character for its action points, sent while one of the two may quarrel, which the panel's order
   would not offer: one sent before a quarrel began */
static void tp_LateInsult(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AIMSG msg;

  if (c == 0 || !tp_Affords(line, LC_INSULT_COST, 0))
    return;
  cm_SendApDelta(me->netId, -LC_INSULT_COST);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_BELEIDIGUNG;
  msg.to = me->netId;
  msg.fromId = me->netId;
  msg.flags = 2;
  msg.letter.from = me->netId;
  msg.letter.text1 = 0x1d6d;
  msg.letter.text2 = 0x1d76;
  msg.letter.victim = c->netId;
  tp_SendDeed(line, &msg, c);
}

/* the minutes LATEINSULT waits after its time for the quarrel it is sent into: the other's insult that begins it may
   be late, its dialog waiting for a cutscene that player's machine shows */
#define TP_LATEINSULT_WAIT 120

static int tp_LateInsultWaits(const TPSTEP *st, unsigned int now) {
  AICHAR *c;

  if (st->cmd != TP_LATEINSULT || now >= st->time + TP_LATEINSULT_WAIT)
    return 0;
  c = tp_OtherPlayer(st->args[0]);
  return c != 0 && ((ai_Chars[ai_PlayerId].standing | c->standing) & AI_STANDING_QUARREL) == 0;
}

/* INTIMIDATE: the intimidation order's message 0x4b (lcamt.c) to the k-th other player character, for its 2 action
   points */
static void tp_Intimidate(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  AIMSG msg;

  if (c == 0 || !tp_Affords(line, TP_INTIMIDATE_COST, 0))
    return;
  cm_SendApDelta(me->netId, -TP_INTIMIDATE_COST);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_FURCHT_EINFLOESSEN;
  msg.to = me->netId;
  msg.fromId = me->netId;
  msg.flags = 2;
  msg.arg[0] = me->netId;
  msg.arg[1] = c->netId;
  tp_SendDeed(line, &msg, c);
}

/* LOVER's pick: the k-th (from 0, in the character table's order) living townsperson of the other sex (a worker, a
   foreman, a master, a citizen or a founder) whom nobody keeps; 0 none */
static AICHAR *tp_LoverPick(int k) {
  AICHAR *c;
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    c = &ai_Chars[i];
    if (c->id == AI_NO_CHAR || c->lifeState == 0 || c->kind >= AICHAR_COMPUTER || c->sex == ai_Chars[ai_PlayerId].sex ||
        (c->standing & AI_STANDING_KEPT) != 0)
      continue;
    if (k-- == 0)
      return c;
  }
  return 0;
}

/* LOVER: the mistress window's message 0x6f (lc.c ai_MistressWindow, its pick confirmed) from the player's residence
   for the k-th townsperson (tp_LoverPick) */
static void tp_Lover(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_LoverPick(st->args[0]);
  AIMSG msg;

  if (c == 0 || ai_BuildingOf(me->residence) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no townsperson %d or no residence", line, st->args[0]);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_GELIEBTE;
  msg.to = me->netId;
  msg.fromId = ai_BuildingOf(me->residence)->id;
  msg.flags = 2;
  msg.arg[0] = me->netId;
  msg.arg[1] = c->netId;
  tp_SendDeed(line, &msg, c);
}

/* the player's first event of the kind by id whose first partner (the courting one, a lover's keeper) is the player,
   in the stage when stage is not -1; 0 none */
static HEEVENT *tp_OwnPairEvent(int kind, int stage) {
  HEEVENT *e, *first = 0;

  for (e = he_FindEvent(1, 0, kind); e != 0; e = he_NextEvent())
    if ((kind == HE_WERBUNG ? e->courtship.suitor : e->lover.keeper) == (int)ai_Chars[ai_PlayerId].netId &&
        (stage == -1 || e->stage == stage) && (first == 0 || e->id < first->id))
      first = e;
  return first;
}

/* ENDLOVER / AFFAIR: the mistress window's buttons (lc.c ai_MistressAffairWindow, confirmed) for the player's first
   affair by id that runs: the affair ends, or the affair against her */
static void tp_LoverButton(int command, const char *line) {
  HEEVENT *e = tp_OwnPairEvent(HE_GELIEBTE, HE_LOVER_RUNNING);

  if (e == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no affair of the player runs", line);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (event %d)", line, e->id);
  if (command == TP_ENDLOVER)
    pcmd_LoverEnd(e);
  else
    pcmd_LoverAffair(e);
}

/* GIFT: the courtship window's gift button k, or -1 its close button (lcamt.c ai_CourtshipWindow), for the player's
   first courtship by id, whatever its round's state */
static void tp_Gift(const TPSTEP *st, const char *line) {
  HEEVENT *e = tp_OwnPairEvent(HE_WERBUNG, -1);

  if (e == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player courts nobody", line);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (event %d)", line, e->id);
  pcmd_CourtshipGift(e, st->args[0]);
}

/* the k-th other player character (tp_OtherPlayer) when a human, else 0 and the line traced as skipped */
static AICHAR *tp_OtherHuman(int k, const char *line) {
  AICHAR *c = tp_OtherPlayer(k);

  if (c != 0 && ai_IsHuman(c))
    return c;
  netsum_Trace("testplayer: skipped \"%s\": the other player %d is no human", line, k);
  return 0;
}

/* OFFER: the plunder offer 0x8b of the graveyard owner's plunder to the k-th other player character, a human, for the
   price, the message he_grave.c he_RunPlunder sends, from this machine; its agent one of the graveyard's people
   (HAUNT's pick), else none */
static void tp_Offer(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  AICHAR *victim, *agent;
  AIMSG msg;

  if (b == 0 || (victim = tp_OtherHuman(st->args[2], line)) == 0)
    return;
  agent = tp_Haunter(b, 0);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_PAKT_ANGEBOT;
  msg.to = victim->netId;
  msg.fromId = victim->netId;
  msg.time = ai_Clock;
  msg.flags = 9;
  msg.arg[0] = ai_Chars[b->owner].netId;
  msg.arg[1] = agent != 0 ? (int)agent->netId : -1;
  msg.arg[2] = victim->netId;
  msg.arg[3] = st->args[3];
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %d to %u, event id %d)", line, b->id, b->owner, victim->netId,
               ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* the grave lease's years (grave.c gv_GraveyardTurn) */
#define TP_LEASE_YEARS 10

/* LEASE: the grave lease offer 0x92 of the graveyard to the k-th other player character, a human, for the price and
   the first free grave of the smallest size, so that an answer changes no one's grave, the message grave.c
   gv_GraveyardTurn sends for a lease that runs out, from this machine */
static void tp_Lease(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  AICHAR *lessee;
  GVENTRY *e;
  AIMSG msg;

  if (b == 0 || (lessee = tp_OtherHuman(st->args[2], line)) == 0)
    return;
  e = gv_FindEntry(0, b, 0, gv_EntryIsFree, 0);
  if (e == 0) {
    netsum_Trace("testplayer: skipped \"%s\": graveyard %d has no free grave", line, b->id);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_GRABPACHT;
  msg.to = lessee->netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.flags = 9;
  msg.lease.bld = b->id;
  msg.lease.size = 0;
  msg.lease.entry = (unsigned char)gv_EntryIndex(gv_Yard(b), e);
  msg.lease.price = st->args[3];
  msg.lease.years = TP_LEASE_YEARS;
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %d to %u, entry %d, event id %d)", line, b->id, b->owner,
               lessee->netId, msg.lease.entry, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* THEFT's opinion of the graveyard's worker of its owner: between the lowest at which the graveyard workers' event
   sends the theft's message (he_grave.c he_RunGraveyardWorkers: above -random(0x4a)) and the highest at which the
   theft goes on (he_RunGraveyardTheft: -0x1a) */
#define TP_THEFT_OPINION (-50)

/* THEFT's thief: the first of the graveyard's people (the characters whose building it is, as the graveyard workers'
   event takes them) without a job, else the first other than its owner */
static AICHAR *tp_Thief(const AIBLD *b) {
  AICHAR *pick = 0;
  AICHAR *c;
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    c = &ai_Chars[i];
    if (c->id == AI_NO_CHAR || c->lifeState == 0 || ai_BuildingOf(c->workplace) != b || i == b->owner)
      continue;
    if (c->job == 0)
      return c;
    if (pick == 0)
      pick = c;
  }
  return pick;
}

/* THEFT: the graveyard worker's theft 0x94 by one of the graveyard's people (tp_Thief): his opinion of its owner
   set to TP_THEFT_OPINION (cm_SendRelations), then the message he_grave.c he_RunGraveyardWorkers sends, from this
   machine */
static void tp_Theft(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  AICHAR *owner, *worker;
  AIMSG msg;
  int before;

  if (b == 0)
    return;
  worker = tp_Thief(b);
  if (worker == 0) {
    netsum_Trace("testplayer: skipped \"%s\": graveyard %d has nobody", line, b->id);
    return;
  }
  owner = &ai_Chars[b->owner];
  before = gm_Opinion(owner->id, worker->id);
  cm_SendRelations(owner->netId, worker->netId, TP_THEFT_OPINION - before, 0);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_FRIEDHOF_DIEBSTAHL;
  msg.to = owner->netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.flags = 1;
  msg.arg[0] = worker->netId;
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %u, %u kind %d, job kind %d, opinion %d, event id %d)", line,
               b->id, owner->netId, worker->netId, worker->kind, worker->jobKind, before, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* LEVELUP: the building's (of any owner) next level, the message he_b.c he_RunUpgrade sends when its upgrade's work
   ends, from this machine; skipped at its type's highest level */
static void tp_LevelUp(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  const AIBLDPROTO *t;

  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  t = &ai_BldProtos[b->type];
  if (t->level >= t->maxLevel) {
    netsum_Trace("testplayer: skipped \"%s\": building %d is at its highest level %d", line, b->id, t->level);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d of %d, type %d level %d)", line, b->id, b->owner, b->type, t->level);
  cm_SendUpgradeDone(b->id);
}

/* ROUTE: the route the route editor gives the first cart of the player's building (rt.c rt_EditCartRoute), sent as
   it sends it: the building, where the cart loads up to the amount of the k-th goods of the building's store, then
   the second building (of any owner), where it unloads it; the cart's patrol switched on first, as the editor does */
static void tp_Route(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIBLD *to = tp_AnyBuilding(st->args[2], st->args[3]);
  AIOBJ *cart = b != 0 ? tp_Cart(b, 0) : 0;
  AIOBJ *goods = b != 0 ? tp_StoreGoods(b, st->args[4]) : 0;
  RTPOINT pts[2];

  if (cart == 0 || goods == 0 || to == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no cart or goods %d of a building %d.%d or no building %d.%d", line,
                 st->args[4], st->args[0], st->args[1], st->args[2], st->args[3]);
    return;
  }
  memset(pts, 0, sizeof(pts));
  pts[0].next = &pts[1];
  pts[1].prev = &pts[0];
  pts[0].cartId = pts[1].cartId = cart->objId;
  pts[0].buildingId = b->id;
  pts[1].buildingId = to->id;
  pts[0].loadSlots[0] = pts[1].unloadSlots[0] = goods->proto;
  pts[0].loadSlots[1] = pts[1].unloadSlots[1] = st->args[5];
  netsum_Trace("testplayer: \"%s\" (object %d, building %d to %d, good %d)", line, cart->objId, b->id, to->id,
               goods->proto);
  if (cart->cart.patrolOn != AI_CART_PATROL_ON)
    pcmd_SetCartPatrolOn(cart, AI_CART_PATROL_ON);
  cm_SendSetRoute(cart, pts);
}

/* the first living character of the family, 0 none */
static AICHAR *tp_FamilyMember(unsigned short familyId) {
  int i;

  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != AI_NO_CHAR && ai_Chars[i].lifeState != 0 && ai_Chars[i].familyId == familyId)
      return &ai_Chars[i];
  return 0;
}

/* the number of dead in the entry's graves */
static int tp_EntryDead(const GVENTRY *e) {
  const GVGRAVE *z = gv_GraveOf(e->grave);
  int i, n = 0;

  for (i = 0; i < gv_EntryCounts[e->size]; i++)
    if (z[i].id != -1)
      n++;
  return n;
}

/* GRAVEMOVE: the grave move 0x61 of the graveyard's (of any owner) entry of the size from that a living family
   holds, the one with the most dead, by a member of the family to a free entry of the size to, without a price: the
   message the graveyard window's move sends (gv_OrderMoveGrave), from this machine. The town's dead (familyId
   0x7fff) count as a family once one of them is raised (gv_RaiseDead gives him that family) */
static void tp_GraveMove(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  GVENTRY *e, *pick = 0;
  AICHAR *holder = 0, *c;

  if (b == 0)
    return;
  for (e = gv_FindEntry(0, b, 0, gv_EntryIsUsed, st->args[2]); e != 0;
       e = gv_FindEntry(0, b, e, gv_EntryIsUsed, st->args[2])) {
    if (e->familyId == 0xffff || (c = tp_FamilyMember(e->familyId)) == 0)
      continue;
    if (pick == 0 || tp_EntryDead(e) > tp_EntryDead(pick)) {
      pick = e;
      holder = c;
    }
  }
  if (pick == 0) {
    netsum_Trace("testplayer: skipped \"%s\": graveyard %d has no entry of the size %d a family holds", line, b->id,
                 st->args[2]);
    return;
  }
  if (gv_FindEntry(0, b, 0, gv_EntryIsFree, st->args[3]) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": graveyard %d has no free entry of the size %d", line, b->id,
                 st->args[3]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (graveyard %d of %d, entry %d of %u, %d dead)", line, b->id, b->owner,
               gv_EntryIndex(gv_Yard(b), pick), holder->netId, tp_EntryDead(pick));
  gv_OrderMoveGrave(holder, st->args[3], b, st->args[2], gv_EntryIndex(gv_Yard(b), pick), 0);
}

/* the raised dead's title the raise window offers first (grave.c gv_RaiseDead takes 0x1b and 0x1c) */
#define TP_RAISE_KIND 0x1b

/* RAISE: the raising 0x62 of the first dead in the graveyard's (of any owner) graves, by the lists' order, as its
   owner's raise window sends it (gv_OrderRaiseDead), from this machine */
static void tp_Raise(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Graveyard(st, line);
  GVENTRY *e;
  GVGRAVE *z;
  int i;

  if (b == 0)
    return;
  for (e = gv_FindEntry(0, b, 0, gv_EntryIsUsed, 0xff); e != 0; e = gv_FindEntry(0, b, e, gv_EntryIsUsed, 0xff)) {
    z = gv_GraveOf(e->grave);
    for (i = 0; i < gv_EntryCounts[e->size]; i++)
      if (z[i].id != -1) {
        netsum_Trace("testplayer: \"%s\" (graveyard %d of %d, size %d entry %d, dead %d)", line, b->id, b->owner,
                     e->size, gv_EntryIndex(gv_Yard(b), e), z[i].id);
        gv_OrderRaiseDead(b, e->size, gv_EntryIndex(gv_Yard(b), e), z[i].id, TP_RAISE_KIND);
        return;
      }
  }
  netsum_Trace("testplayer: skipped \"%s\": graveyard %d has no dead", line, b->id);
}

/* the feast window's guests at most, its time (lcdom.c ai_FeastWindow: tomorrow at 20:00) and the question kinds
   ANSWER takes */
#define TP_FEAST_GUESTS 4
#define TP_FEAST_DAYS_HOURS 0x18
#define TP_FEAST_HOUR 0x14

/* INVITE: the feast window's invitation (lcdom.c ai_FeastWindow's OK) of the player's building b with its salon:
   the feast event 0x37, the salon's guests and each guest's invitation 0x36 (a human's asks him, he.h
   HE_QUESTION_ASKING), from this machine; the other player characters k1 and k2 (tp_OtherPlayer, -1 none) */
static void tp_Invite(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIOBJ *table = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_SALON) : 0;
  AICHAR *guests[TP_FEAST_GUESTS] = {0};
  AITIME when;
  HEEVENT *ev;
  AIMSG msg;
  int k, n = 0, none = -1;

  if (table == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d with a salon", line, st->args[0],
                 st->args[1]);
    return;
  }
  for (ev = he_FindEvent(1, 0, HE_FEST); ev != 0; ev = he_NextEvent())
    if (ev->fromId == b->id)
      break;
  if (ev != 0) {
    netsum_Trace("testplayer: skipped \"%s\": building %d has its feast planned", line, b->id);
    return;
  }
  for (k = 2; k < 4; k++)
    if (st->args[k] >= 0 && (guests[n] = tp_OtherPlayer(st->args[k])) != 0)
      n++;
  if (n == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no such player", line);
    return;
  }
  when = ai_Clock;
  gm_AddTime(&when, TP_FEAST_DAYS_HOURS, 0, 0);
  when.hour = TP_FEAST_HOUR;
  when.min = 0;
  netsum_Trace("testplayer: \"%s\" (building %d, %d guests, event id %d)", line, b->id, n, ai_Ids.nextEventId);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_FEST;
  msg.flags = 2;
  msg.to = ai_Chars[ai_PlayerId].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  cm_SendLongMessage(&msg);
  for (k = 0; k < TP_FEAST_GUESTS; k++) {
    cm_BeginFieldBlock(table, table->objId);
    cm_AddFieldDelta(sizeof(int), 1, AI_FIELD(AIOBJ, feast.guests[k]), k < n ? (int *)&guests[k]->netId : &none);
    cm_SendFieldDeltas();
    if (k >= n)
      continue;
    msg.type = HE_FEST_MSG;
    msg.to = guests[k]->netId;
    msg.inviteWhen = when;
    msg.flags = ai_IsHuman(guests[k]) ? 9 : 1;
    cm_SendLongMessage(&msg);
  }
}

int ai_OpenTrial(AICHAR *me, AICHAR *target, int n, int byFaith); /* trialwin.c */

/* TRIAL: the accusation window's trial (trialwin.c ai_AccuseWindow's button, ai_OpenTrial) of the k-th culprit of the
   player's evidence book (gv_RankCulpritsAll's order) with open crimes, as its rows list them, else, when the book
   holds no open crime, of the k-th other player character (as INSULT's), whose crimes' hand-over is then refused;
   from this machine, unless the player accuses in a trial already (ord.c ord_AccusationOrder) */
static void tp_Trial(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = 0;
  int ids[0x20], open[0x20], total[0x20];
  int held[0x200];
  HEEVENT *ev;
  int count, i, k, booked = 0;

  for (ev = he_FindEvent(1, 0, HE_PROZESS); ev != 0; ev = he_NextEvent())
    if (ev->trial.seats[0] == (int)me->netId) {
      netsum_Trace("testplayer: skipped \"%s\": the player accuses in the trial %d", line, ev->id);
      return;
    }
  count = gv_RankCulpritsAll(ids, open, total, me->id);
  for (i = 0, k = st->args[0]; i < count; i++) {
    if (open[i] == 0 || gm_FindChar(ids[i]) == 0)
      continue;
    booked++;
    if (k-- == 0 && c == 0)
      c = gm_FindChar(ids[i]);
  }
  if (booked == 0)
    c = tp_Other(st->args[0], line);
  else if (c == 0)
    netsum_Trace("testplayer: skipped \"%s\": no culprit %d in the evidence book", line, st->args[0]);
  if (c == 0)
    return;
  k = gv_HeldCrimesOf(c->netId, held, me->id);
  netsum_Trace("testplayer: \"%s\" (character %d of kind %d, %d culprits booked, %d crimes held, event id %d)", line,
               c->id, c->kind, booked, k, ai_Ids.nextEventId);
  ai_OpenTrial(me, c, k, 0);
}

/* CAROUSAL: the carousal window's OK (lcdom.c ai_GelageWindow) at the mine, forest or quarry of any owner: the player
   pays the amount in his currency and the carousal 0x38 follows, from this machine */
static void tp_Carousal(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AIMSG msg;
  int cost;

  if (b == 0 || (b->type != gb_MINE && b->type != gb_WALDSTUECK && b->type != gb_STEINBRUCH)) {
    netsum_Trace("testplayer: skipped \"%s\": no mine, forest or quarry %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  cost = gm_PlayerFactor(st->args[2], ai_TownSlot);
  netsum_Trace("testplayer: \"%s\" (building %d, %d, event id %d)", line, b->id, cost, ai_Ids.nextEventId);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_GELAGE;
  msg.flags = 1;
  msg.arg[0] = cost;
  msg.to = me->netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  cm_BeginGroup("party");
  cm_SendMoveGoods(-1, me->netId, ai_TownSlot, cost);
  cm_SendLongMessage(&msg);
  cm_EndGroup("party");
}

/* HEAL: the training window's healing row (lcdom.c ai_TrainingWindow) for the k-th worker of the player's building:
   he leaves his job and heals there, the healing 0x6c, from this machine */
static void tp_Heal(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *w = b != 0 ? tp_Worker(b, st->args[2]) : 0;
  AIMSG msg;

  if (w == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no worker %d of the player's building %d.%d", line, st->args[2],
                 st->args[0], st->args[1]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, worker %d, event id %d)", line, b->id, w->id, ai_Ids.nextEventId);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_HEILEN;
  msg.to = ai_Chars[b->owner].netId;
  msg.fromId = b->id;
  msg.time = ai_Clock;
  msg.flags = 1;
  msg.arg[0] = w->netId;
  msg.arg[6] = -1;
  sv_LeaveJob(w);
  cm_SendLongMessage(&msg);
}

/* SHOW: the begging window's show (contacts2.c ai_GypsyBeggingWindow) of the first gypsy camp of any owner with up
   to k (1 .. 4) of its people (the characters whose building it is), its owner last, as its owner's window sends the
   selected ones: the show 0xa1, from this machine. Its worker may be gone by a run's course; its owner works there */
static void tp_Show(const TPSTEP *st, const char *line) {
  AIBLD *camp = 0;
  AIMSG msg;
  int i, n = 0;

  for (i = 0; i < AI_MAX_BUILDINGS && camp == 0; i++)
    if (ai_Buildings[i].type != gb_NULL && ai_Buildings[i].owner != AI_NO_CHAR &&
        ai_BldProtos[ai_Buildings[i].type].kind == gt_ZIGEUNERLAGER)
      camp = &ai_Buildings[i];
  memset(&msg, 0, sizeof(msg));
  for (i = 0; camp != 0 && i < AI_MAX_CHARS && n < st->args[0] && n < 4; i++)
    if (ai_Chars[i].id != AI_NO_CHAR && ai_Chars[i].lifeState != 0 && ai_BuildingOf(ai_Chars[i].workplace) == camp &&
        i != camp->owner)
      msg.ids[n++] = ai_Chars[i].netId;
  if (camp != 0 && n < st->args[0] && n < 4 && ai_Chars[camp->owner].lifeState != 0 &&
      ai_BuildingOf(ai_Chars[camp->owner].workplace) == camp)
    msg.ids[n++] = ai_Chars[camp->owner].netId;
  if (n == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no gypsy camp with people (%d)", line, camp != 0 ? camp->id : -1);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (camp %d of %d, %d people, event id %d)", line, camp->id, camp->owner, n,
               ai_Ids.nextEventId);
  msg.type = HE_GAUKLER_VORSTELLUNG;
  msg.flags = 1;
  msg.to = ai_Chars[camp->owner].netId;
  msg.fromId = camp->id;
  msg.time = ai_Clock;
  cm_SendLongMessage(&msg);
}

/* CURSE: the gypsy's curse window's OK (contacts2.c ai_CurseWindow) on the k-th other player character with the
   approach (0 a disease, 1 a rumour, 2 a worker quits, 3 the skills swapped, 4 the curse 0x9e, 5 the slowdown 0x9f):
   the player is marked, pays as at another's camp, and the approach 0x9d follows, from this machine */
static void tp_Curse(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[0], line);
  int v = st->args[1];
  AIMSG msg;

  if (c == 0)
    return;
  cm_SendSetField(me->netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_CURSE_USED, 0);
  cm_SendMoveGoodsUnchecked(-1, me->netId, ai_TownSlot, (v > 1 ? v : 1) * 32000);
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_ZIGEUNER_BESUCH;
  msg.fromId = -1;
  msg.flags = 2;
  msg.arg[0] = v;
  msg.arg[1] = c->netId;
  msg.to = me->netId;
  tp_SendDeed(line, &msg, c);
}

/* SECRETROOM: the secret room's cabinet window (cabinet.c) of the player's residence against the k-th other player
   character by the way (1 the poisoning, 2 the forged evidence, 3 the spy hunt, 4 the creeping paralysis 0x9b) at
   its first step: the secret room 0x99, from this machine. Its agent walks to the victim's residence; the spy hunt
   searches the spies on the player from there */
static void tp_SecretRoom(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[1], line);
  AIBLD *home = ai_BuildingOf(me->residence);
  AIBLD *at;
  AIMSG msg;

  if (c == 0)
    return;
  at = ai_BuildingOf(c->residence) != 0 ? ai_BuildingOf(c->residence) : ai_BuildingOf(c->workplace);
  if (home == 0 || at == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no residence of the player or the victim", line);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  msg.type = HE_GEHEIMRAUM;
  msg.flags = 2;
  msg.to = me->netId;
  msg.fromId = home->id;
  msg.arg[0] = at->id;
  msg.arg[1] = home->id;
  msg.arg[2] = st->args[0] == 3 ? -1 : (int)c->netId;
  msg.arg[3] = -1;
  msg.arg[4] = st->args[0];
  msg.arg[5] = 0;
  tp_SendDeed(line, &msg, c);
}

/* USE: the event a used Domizil good's callback sends (usegood.c, the computer's path) by its kind: 118 the toad slime
   0x177's smoke 0x76 on the k-th other player character's residence, 119 the 0x178's points 0x76 and its people sent
   home 0x77 there, 130 the strong beer 0x17b's skill malus 0x82 on him, 163 the petty loss 0xa3 of him, 164 the event
   good 0xa4 of the player; from this machine */
static void tp_Use(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *c = tp_Other(st->args[1], line);
  AIBLD *at;
  AIMSG msg;

  if (c == 0)
    return;
  at = ai_BuildingOf(c->residence) != 0 ? ai_BuildingOf(c->residence) : ai_BuildingOf(c->workplace);
  memset(&msg, 0, sizeof(msg));
  msg.fromId = -1;
  msg.time = ai_Clock;
  switch (st->args[0]) {
  case HE_EFFEKT:
  case HE_HEIMSCHICKEN:
    if (at == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building of the other player %d", line, st->args[1]);
      return;
    }
    msg.type = HE_EFFEKT;
    msg.to = me->netId;
    msg.flags = 10;
    msg.effect.target = at->id;
    msg.effect.good = st->args[0] == HE_EFFEKT ? ob_KROETENSCHLEIM : ob_UNKENDUNK;
    tp_SendDeed(line, &msg, c);
    if (st->args[0] == HE_EFFEKT)
      return;
    memset(&msg, 0, sizeof(msg));
    msg.type = HE_HEIMSCHICKEN;
    msg.to = me->netId;
    msg.fromId = -1;
    msg.time = ai_Clock;
    msg.flags = 1;
    msg.effect.target = at->id;
    cm_SendLongMessage(&msg);
    return;
  case HE_TALENT_BONUS:
    msg.type = HE_TALENT_BONUS;
    msg.to = c->netId;
    msg.flags = 2;
    msg.skillBonus.skill1 = 3;
    msg.skillBonus.bonus1 = -1.0f / 6.0f;
    msg.skillBonus.skill2 = 2;
    msg.skillBonus.bonus2 = -1.0f / 6.0f;
    msg.skillBonus.hours = 24;
    tp_SendDeed(line, &msg, c);
    return;
  case HE_KLEINER_VERLUST:
    msg.type = HE_KLEINER_VERLUST;
    msg.to = c->netId;
    msg.flags = 1;
    tp_SendDeed(line, &msg, c);
    return;
  case HE_EREIGNIS_WARE:
    msg.type = HE_EREIGNIS_WARE;
    msg.to = me->netId;
    msg.flags = 1;
    tp_SendDeed(line, &msg, me);
    return;
  }
  netsum_Trace("testplayer: skipped \"%s\": no used good's event %d", line, st->args[0]);
}

/* TRANSPORT: the transport window's order (lcdom.c ai_SendTransportOrder) of the player's building's k-th cart, which
   stands at the building and runs no transport, to the goal (of any owner); a running order of it ends first
   (ai_TransportOrderDue), as the window ends one; from this machine */
static void tp_Transport(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIBLD *to = tp_AnyBuilding(st->args[3], st->args[4]);
  AIOBJ *cart = b != 0 ? tp_Cart(b, st->args[2]) : 0;

  if (cart == 0 || to == 0 || to == b || ai_CartAtBuilding(b, cart) == 0 ||
      he_FindEvent(3, 0, HE_TRANSPORT, 2, ai_PlayerId, 3, cart->objId) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": no cart %d at the player's building %d.%d without a transport, or no "
                 "other goal %d.%d",
                 line, st->args[2], st->args[0], st->args[1], st->args[3], st->args[4]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (object %d from building %d to %d of %d, event id %d)", line, cart->objId, b->id,
               to->id, to->owner, ai_Ids.nextEventId);
  ai_TransportOrderDue(cart);
  ai_SendTransportOrder(ai_PlayerId, cart, b, to);
}

static HEEVENT *tp_Sale(const AIBLD *b) {
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_GEB_VERKAUFEN); e != 0; e = he_NextEvent())
    if (e->buildingSale.building == b->id)
      return e;
  return 0;
}

/* SELL / WITHDRAW: the player's building's sale 0x1b at the percent of its value (50 .. 150, the sale window's
   slider), as ai_SellBuildingWindow sends it, while it is not for sale; its withdrawal, as ai_WithdrawSaleWindow
   sends it, while it is; from this machine */
static void tp_SellBuilding(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  HEEVENT *sale = b != 0 ? tp_Sale(b) : 0;
  int value;

  if (b == 0 || (st->cmd == TP_SELL) != (sale == 0) ||
      (st->cmd == TP_SELL && (st->args[2] < 50 || st->args[2] > 150))) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d of the player %s", line, st->args[0], st->args[1],
                 st->cmd == TP_SELL ? "not for sale, or no percent 50 .. 150" : "for sale");
    return;
  }
  if (st->cmd == TP_WITHDRAW) {
    netsum_Trace("testplayer: \"%s\" (building %d, event %d)", line, b->id, sale->id);
    lc_WithdrawSale(b, sale);
    return;
  }
  value = gm_ConvertMoney(gm_EquipmentValue(b, b->condition), ai_TownSlot);
  netsum_Trace("testplayer: \"%s\" (building %d, value %d, event id %d)", line, b->id, value, ai_Ids.nextEventId);
  lc_SellBuilding(b, value * st->args[2] / 100);
}

/* CREDIT: the credit window's choice (lc.c ai_NewCreditWindow) of the k-th offer with an amount that the bank (of
   any owner but the player) makes the player, while the player holds fewer than three loans there (the credit list's
   button), its offer slot marked taken as the window marks it; from this machine */
static void tp_Credit(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  HEEVENT *loans[9];
  ORDCREDIT offers[3];
  int k = st->args[2], i;

  if (b == 0 || ai_BldProtos[b->type].kind != gt_GELDLEIHE || b->owner == AI_NO_CHAR || b->owner == ai_PlayerId ||
      gm_CreditEvents(ai_PlayerId, b, loans) >= 3) {
    netsum_Trace("testplayer: skipped \"%s\": no bank %d.%d of another owner with fewer than 3 loans of the player",
                 line, st->args[0], st->args[1]);
    return;
  }
  memset(offers, 0, sizeof(offers));
  gm_GetCreditOffers(b, &ai_Chars[ai_PlayerId], 3, offers);
  for (i = 0; i < 3 && (offers[i].amount <= 0 || k-- > 0); i++)
    ;
  if (i == 3) {
    netsum_Trace("testplayer: skipped \"%s\": bank %d offers no credit %d", line, b->id, st->args[2]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (bank %d of %d, amount %d, term %d, interest %d, event id %d)", line, b->id,
               b->owner, offers[i].amount, offers[i].term, offers[i].interest, ai_Ids.nextEventId);
  lc_TakeCredit(b, &ai_Chars[ai_PlayerId], &offers[i]);
  AI_BLD_VIEW(b)->credits[i].amount = -1;
}

/* REPAY: the credit list's payback (lc.c ai_RepayLoan, confirmed) of the player's first loan at the bank (of any
   owner), while the player has its amount; from this machine */
static void tp_Repay(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  HEEVENT *loans[9];
  int money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot);

  if (b == 0 || gm_CreditEvents(ai_PlayerId, b, loans) == 0 || money < loans[0]->loan.amount) {
    netsum_Trace("testplayer: skipped \"%s\": no loan of the player at building %d.%d that its %d money pay",
                 line, st->args[0], st->args[1], money);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (bank %d, event %d, amount %d of %d money)", line, b->id, loans[0]->id,
               loans[0]->loan.amount, money);
  lc_RepayLoan(b, loans[0]);
}

/* PROMOTE: the personnel book's promotion (lcdom.c lc_PromoteWorker) of the k-th worker of the player's building,
   one of the type's second title (the book's button) in the building, without the book's four days on the job, which
   the run's days do not bring; not while his promotion runs; from this machine */
static void tp_Promote(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *c = b != 0 ? tp_Worker(b, st->args[2]) : 0;
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_BEFOERDERN); e != 0 && c != 0 && e->promotion.character != (int)c->netId;
       e = he_NextEvent())
    ;
  if (c == 0 || c->staffKind != ai_BldProtos[b->type].apprenticeKind ||
      (AI_SCENE(c) != 0 && AI_SCENE(c)->group != b->id) || e != 0) {
    netsum_Trace("testplayer: skipped \"%s\": no worker %d of the second title in the player's building %d.%d "
                 "without a promotion",
                 line, st->args[2], st->args[0], st->args[1]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, worker %d, job days %d, event id %d)", line, b->id, c->netId,
               c->jobDays, ai_Ids.nextEventId);
  lc_PromoteWorker(b, c);
}

/* MESSENGER: the money messenger (lc.c ai_MoneyMessengerWindow) of the amount of the player's own money from the
   player's bank (found among any owner's) to the town slot, as the exchange window sends it while no messenger of
   the bank runs; from this machine */
static void tp_Messenger(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  int good = ai_Towns[ai_TownSlot].moneyGood;
  int money = b != 0 ? gm_SumSlotAmounts(AI_BLD_OBJECTS(b), ai_TownSlot) : 0;
  HEEVENT *e;

  for (e = he_FindEvent(1, 0, HE_GELDBOTE); e != 0 && b != 0 && e->moneyMessenger.building != b->id; e = he_NextEvent())
    ;
  if (b == 0 || b->owner != ai_PlayerId || ai_BldProtos[b->type].kind != gt_GELDLEIHE || e != 0 || st->args[3] <= 0 ||
      money < st->args[3] ||
      st->args[2] < 0 || st->args[2] > 3 || ai_Towns[st->args[2]].name[0] == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no bank %d.%d of the player without a messenger that holds %d of its "
                 "money, or no town slot %d",
                 line, st->args[0], st->args[1], st->args[3], st->args[2]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (bank %d, %d of %d money, event id %d)", line, b->id, st->args[3], money,
               ai_Ids.nextEventId);
  lc_SendMoneyMessenger(b, good, st->args[3], (unsigned char)st->args[2]);
}

float gm_TitlePeriodServed(int n, struct AITIME *out);

/* BUYOFFER: the purchase window's offer (lcdom.c ai_BuyBuildingOfferWindow) for the building of any owner whose
   master is another character, at the percent of its equipment value (the window's slider: 50 .. 1000), while the
   player may hold its kind, has the price and no offer for it runs; from this machine */
static void tp_BuyOffer(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  int money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot), price = 0;

  if (b != 0)
    price = (int)((float)gm_EquipmentValue(b, b->condition) * st->args[2] * 0.01f);
  if (b == 0 || b->masterId == AI_NO_CHAR || b->masterId == ai_PlayerId || gm_MayTakeJob(b->type, ai_PlayerId) != 1 ||
      (b->marks & AIBLD_FL_PURCHASE_OFFER) != 0 || st->args[2] < 50 || st->args[2] > 1000 || money < price) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d of another master the player may buy at %d percent "
                 "with his %d money, or an offer for it runs",
                 line, st->args[0], st->args[1], st->args[2], money);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d of master %d, price %d, event id %d)", line, b->id,
               ai_Chars[b->masterId].netId, price, ai_Ids.nextEventId);
  lc_OfferForBuilding(b, price);
}

/* EXAM: the master exam window's button (lc.c ai_MasterExamWindow) while the player's title period is served, a
   next title is left and no exam runs, for its four action points; from this machine */
static void tp_Exam(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AITIME left;
  float served = gm_TitlePeriodServed(ai_PlayerId, &left);

  (void)st;
  if (he_FindEvent(2, HE_FIND_CHR, ai_PlayerId, HE_FIND_KIND, HE_MEISTER_BESTANDEN) != 0 || served < 1.0f ||
      gm_TitleRank(me->professionTitle) + 1 > 6 || me->actionPoints < 4) {
    netsum_Trace("testplayer: skipped \"%s\": an exam runs, the title period is %d percent served, no title is "
                 "left (job %d) or %d action points",
                 line, (int)(served * 100.0f), me->professionTitle, me->actionPoints);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (job %d, event id %d)", line, me->professionTitle, ai_Ids.nextEventId);
  lc_TakeMasterExam(me);
}

/* TALENT: the talent window's training (lcdom.c ai_TalentWindow) of the player's talent (0 .. 4) while no training
   of his runs, the talent below 252 and its price in action points his; from this machine */
static void tp_Talent(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  int talent = st->args[0], price;

  if (talent < 0 || talent >= 5 || he_FindEvent(2, HE_FIND_CHR, ai_PlayerId, HE_FIND_KIND, HE_TALENT_SPIELER) != 0 ||
      me->skills[talent] >= 0xfc || me->actionPoints < (price = lc_TalentPrice(talent))) {
    netsum_Trace("testplayer: skipped \"%s\": no talent %d to train, a training runs or %d action points", line,
                 talent, me->actionPoints);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (talent %d at %d, price %d)", line, talent, me->skills[talent], price);
  lc_TrainTalent(talent, price);
}

/* the player's first domicile (a building of the class gt_DOMIZIL) with its alchemist record, 0: none */
static AIBLD *tp_Domicile(void) {
  AIBLD *b;
  int i;

  for (i = 0; (b = tp_OwnBuilding(gb_DOMIZIL, i)) != 0 || (b = tp_OwnBuilding(gb_BURG, i)) != 0 ||
              (b = tp_OwnBuilding(gb_SCHLOSS, i)) != 0;
       i++)
    if (ahm_Record(b) != 0)
      return b;
  return 0;
}

/* ALCHEMIST: the candidates window's hire (alchwin.c ai_AlchemistHire, confirmed) of the k-th candidate of the walk's
   steps for the player's domicile without an alchemist, at the candidate's price, while the player has it; issued at
   a frame, as the hire waits for the creation's answer */
static void tp_Alchemist(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Domicile();
  AHMCANDIDATE *step = 0;
  int k = st->args[0], i, value, money = gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot);

  for (i = 0; i < 3 && step == 0; i++)
    if (ahm_WalkStep(i)->offered && k-- == 0)
      step = ahm_WalkStep(i);
  if (b == 0 || ahm_OwnerChar(b) != 0 || step == 0 || money < (value = ahm_StepValue(step))) {
    netsum_Trace("testplayer: skipped \"%s\": no domicile of the player without an alchemist, or no candidate %d "
                 "that its %d money pay",
                 line, st->args[0], money);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, price %d of %d money)", line, b->id, value, money);
  tp_InDialog = 1;
  tp_Answered(line, ai_AlchemistSendHire(b, step, value) ? CM_SLOT_DONE : CM_SLOT_REFUSED);
  tp_InDialog = 0;
}

/* ALCHEMY: the alchemist's windows' research of the player's domicile with its alchemist and laboratory while none
   runs: 0 the own research 0x95 (ai_AlchemistSendResearchStart), 1 the research 0x96 of the k-th place
   (ai_AlchemistSendRecipeResearch, while a recipe is left), 2 the training 0x97 of the k-th share (0 .. 2,
   ai_AlchemistTrainShareWindow's first answer); from this machine */
static void tp_Alchemy(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_Domicile();
  AICHAR *c = b != 0 ? ahm_OwnerChar(b) : 0;
  AHMREC *rec = b != 0 ? ahm_Record(b) : 0;
  int what = st->args[0], k = st->args[1], a;
  float f;

  if (c == 0 || gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_ALCHIMISTENKAMMER) == 0 ||
      ahm_ResearchState(b, &a, &f, 0) != 0 || what < 0 || what > 2 ||
      (what == 1 && (k < 0 || k >= 6 || rec->recipes[k].good == 0 || ahm_RandomRecipe(c) == 0)) ||
      (what == 2 && (k < 0 || k > 2))) {
    netsum_Trace("testplayer: skipped \"%s\": no domicile of the player with an alchemist and laboratory without a "
                 "research, or no research %d of %d",
                 line, what, k);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, alchemist %d, event id %d)", line, b->id, c->netId,
               ai_Ids.nextEventId);
  if (what == 0)
    ai_AlchemistSendResearchStart(b, rec);
  else if (what == 1)
    ai_AlchemistSendRecipeResearch(b, rec, k);
  else
    ai_AlchemistSendTrainTalent(b, rec, k);
}

/* RESEARCH: the tech tree's research (lc.c lc_BuyTech, as ai_TechTreeWindow buys it, confirmed) of the k-th goods
   of type 6, a room, of the type of the building (of any owner: few types have such a room, a robber baron's fortress
   one, and no player's start), which has a master, that the building lacks and has not on order, paid in goods by
   its owner: the research event 0xc to the master; from this machine */
static void tp_Research(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  const AIBLDPROTO *bt;
  HEEVENT *o;
  int k = st->args[2], good = 0, price, g, i;

  for (i = 0; b != 0 && b->masterId != AI_NO_CHAR && good == 0 && i < ai_BldProtos[b->type].objCount; i++) {
    bt = &ai_BldProtos[b->type];
    g = bt->treeObjects[i] & 0x7fff;
    if (g == 0 || ai_ObjProtos[g].type != 6 || gm_Query(AI_BLD_OBJECTS(b), 1, 0, g) != 0)
      continue;
    for (o = he_FindEvent(2, 0, HE_OBJEKT_BAUEN, 3, b->id); o != 0 && o->buildObject.good != g; o = he_NextEvent())
      ;
    if (o == 0 && k-- == 0)
      good = g;
  }
  if (good == 0 || ai_ScriptQuery(0x2b, b, 0, good) == 0 || ai_ObjProtos[good].noSale != 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with a master that offers research %d paid in goods "
                 "(goods %d)",
                 line, st->args[0], st->args[1], st->args[2], good);
    return;
  }
  price = lc_TechPrice(good);
  netsum_Trace("testplayer: \"%s\" (building %d of %d, goods %d, price %d, event id %d)", line, b->id, b->owner, good,
               price, ai_Ids.nextEventId);
  lc_BuyTech(b, 0, good);
}

/* EXTEND: the room upgrade 0x1f (lcdom.c ai_RoomUpgradeWindow) of the k-th room (goods of type 2 or 6) of the type of
   the player's building that it neither has nor builds, at the window's price, while its built and building rooms
   stay below the type's maxRooms; from this machine */
static void tp_Extend(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  const AIBLDPROTO *bt = b != 0 ? &ai_BldProtos[b->type] : 0;
  AIOBJ *obj;
  HEEVENT *e;
  int k = st->args[2], good = 0, rooms = 0, price = 0, g, i;

  for (e = b != 0 ? he_FindEvent(2, 0, HE_GEB_RAUM_UPGRADEN, 3, b->id) : 0; e != 0; e = he_NextEvent())
    rooms++;
  for (obj = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 5) : 0; obj != 0; obj = gm_QueryNext())
    if ((ai_ObjProtos[obj->proto].type == 2 || ai_ObjProtos[obj->proto].type == 6) && obj->proto != ob_AUSSEN_RAUM)
      rooms++;
  for (i = 0; bt != 0 && good == 0 && i < 0x40; i++) {
    g = bt->treeObjects[i] & 0x7fff;
    if (bt->treeObjects[i] == 0xffff || (ai_ObjProtos[g].type != 2 && ai_ObjProtos[g].type != 6) || g == 0xfd ||
        gm_Query(AI_BLD_OBJECTS(b), 1, 0, g) != 0)
      continue;
    for (e = he_FindEvent(2, 0, HE_GEB_RAUM_UPGRADEN, 3, b->id); e != 0 && e->roomUpgrade.good != g; e = he_NextEvent())
      ;
    if (e == 0 && k-- == 0)
      good = g;
  }
  if (good != 0)
    price = (int)(gm_ItemPrice(good, 100) * (ai_Difficulty * 0.25 + 0.5));
  if (good == 0 || rooms >= bt->maxRooms ||
      gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[ai_PlayerId]), ai_TownSlot) < price) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d of the player with a room %d to build (goods %d, "
                 "%d rooms of %d), or not the money for %d",
                 line, st->args[0], st->args[1], st->args[2], good, rooms, bt != 0 ? bt->maxRooms : 0, price);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, goods %d, price %d, event id %d)", line, b->id, good, price,
               ai_Ids.nextEventId);
  lc_UpgradeRoom(b, good, price);
}

/* PROTECT: the protection money 0x62 the first robbers' camp (gt_RAEUBERLAGER) no human owns demands of the
   player's building b, with one of its free people as collector, the message ai.c ai_CalcMeisterRaeuber sends; the
   victim's question 0x63 follows from the collector's arrival */
static void tp_Protect(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AIBLD *camp = 0;
  AIOBJ *room;
  AIMSG msg;
  int i;

  for (i = 0; i < AI_MAX_BUILDINGS && camp == 0; i++)
    if (ai_Buildings[i].type != gb_NULL && ai_Buildings[i].owner != AI_NO_CHAR &&
        !ai_IsHuman(&ai_Chars[ai_Buildings[i].owner]) &&
        ai_BldProtos[ai_Buildings[i].type].kind == gt_RAEUBERLAGER)
      camp = &ai_Buildings[i];
  room = camp != 0 ? gm_GetGebaeudeHauptraum(camp) : 0;
  if (b == 0 || room == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d of the player or no robbers' camp (%d)", line,
                 st->args[0], st->args[1], camp != 0 ? camp->id : -1);
    return;
  }
  memset(&msg, 0, sizeof(msg));
  if (tp_Crew(camp, 1, 0, msg.ids) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the robbers' camp %d has nobody free", line, camp->id);
    return;
  }
  msg.type = HE_SCHUTZGELD;
  msg.to = ai_Chars[camp->owner].netId;
  msg.fromId = camp->id;
  msg.time = ai_Clock;
  msg.flags = 2;
  msg.arg[0] = msg.ids[0];
  msg.arg[1] = b->id;
  msg.arg[4] = camp->id;
  msg.arg[5] = room->objId;
  for (i = 0; i < TP_CREW_IDS; i++)
    msg.ids[i] = 0;
  netsum_Trace("testplayer: \"%s\" (camp %d of %d, collector %d, building %d, event id %d)", line, camp->id,
               camp->owner, msg.arg[0], b->id, ai_Ids.nextEventId);
  cm_SendLongMessage(&msg);
}

/* ANSWER: the click on the question window of the kind (he.h HE_QUESTION_ASKING) that asks the player, the first by
   id, with the answer (HE_ANSWER_*); not the window's own check of an answer sent, so that a second one in the same
   minute shows the command's refusal */
static void tp_Answer(const TPSTEP *st, const char *line) {
  HEEVENT *e = he_QuestionFor(ai_PlayerId, st->args[0]);

  if (e == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no question of the kind 0x%x asks the player", line, st->args[0]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (event %d)", line, e->id);
  he_AnswerQuestion(e, st->args[1]);
}

/* the k-th (from 0) held office of the player's office column (amt_GetColumnOfficesOwned's order) whose holder is
   not the player, as the deposition's list offers them; 0: none. Only an office in AMT_OFFICE_HELD counts: the
   order refuses another (lcamt.c ai_DismissOfficeAsk), and which ones an election has open or contested differs from
   run to run */
static AICHAR *tp_OfficeOfColumn(int k) {
  AMTOFFICE recs[AMT_OFFICES];
  AMTKIND kind;
  int n;
  int i;

  if (amt_GetKind(ai_Chars[ai_PlayerId].officeKind, &kind) == 0)
    return 0;
  n = amt_GetColumnOfficesOwned(kind.col, AMT_OFFICES, recs);
  for (i = 0; i < n; i++) {
    if (recs[i].holder == (int)ai_Chars[ai_PlayerId].netId || recs[i].state != AMT_OFFICE_HELD)
      continue;
    if (k-- == 0)
      return gm_FindChar(recs[i].holder);
  }
  return 0;
}

/* the waits of a dialog's button code: the slot state traced once answered */
#define TP_DIALOG(line, call)                                                                                          \
  do {                                                                                                                 \
    tp_InDialog = 1;                                                                                                   \
    tp_Answered(line, call);                                                                                           \
    tp_InDialog = 0;                                                                                                   \
  } while (0)

/* the orders' windows (lc.h): their first buttons, as a click would, where the panel offers the order and the
   window would go on */
static void tp_Order(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *ch;
  AMTKIND kind;
  AMTOFFICE office;
  char text[LC_MEDICUS_TEXT];
  unsigned short text1;
  unsigned short text2;
  int price;

  switch (st->cmd) {
  case TP_DIVORCE:
    if (!tp_Offered(line, LC_ORDER_DIVORCE))
      return;
    price = lc_DivorcePrice(me);
    if (!tp_Affords(line, LC_DIVORCE_COST, price))
      return;
    ch = gm_FindChar(me->relatives[0]);
    netsum_Trace("testplayer: \"%s\" (spouse %d, price %d)", line, ch->netId, price);
    TP_DIALOG(line, lc_Divorce(me, ch, price));
    return;
  case TP_MEDICUS:
    if (!tp_Offered(line, LC_ORDER_MEDICUS))
      return;
    price = lc_MedicusPrice(me);
    if (!tp_Affords(line, LC_MEDICUS_COST, price))
      return;
    netsum_Trace("testplayer: \"%s\" (ailments 0x%x, price %d)", line, me->ailments, price);
    TP_DIALOG(line, lc_PayMedicus(me, price, text));
    return;
  case TP_INSULT:
    if (!tp_Offered(line, LC_ORDER_INSULT))
      return;
    ch = tp_OtherPlayer(st->args[0]);
    if (ch == 0 || (ch->standing & AI_STANDING_QUARREL) != 0) {
      netsum_Trace("testplayer: skipped \"%s\": no player character %d out of a quarrel", line, st->args[0]);
      return;
    }
    if (!tp_Affords(line, LC_INSULT_COST, 0))
      return;
    netsum_Trace("testplayer: \"%s\" (character %d of kind %d)", line, ch->netId, ch->kind);
    TP_DIALOG(line, lc_SendInsult(ch, &text1, &text2));
    return;
  case TP_EMBEZZLE:
    if (!tp_Offered(line, LC_ORDER_EMBEZZLE) || !tp_Affords(line, LC_EMBEZZLE_COST, 0))
      return;
    price = lc_EmbezzleSum(me);
    netsum_Trace("testplayer: \"%s\" (office %d, sum %d)", line, me->officeKind, price);
    TP_DIALOG(line, lc_Embezzle(me, me, price));
    return;
  case TP_DEPOSE:
    if (!tp_Offered(line, LC_ORDER_DEPOSE))
      return;
    ch = tp_OfficeOfColumn(st->args[0]);
    if (ch == 0 || amt_FindOffice(ch, &kind, &office) == 0 || office.state != AMT_OFFICE_HELD) {
      netsum_Trace("testplayer: skipped \"%s\": no held office %d in the column of the office %d", line, st->args[0],
                   me->officeKind);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (character %d, office %d of kind %d)", line, ch->netId, office.number,
                 office.kind);
    TP_DIALOG(line, lc_DeposeOffice(me, me, ch));
    return;
  case TP_DISMISS:
    if (!tp_Offered(line, LC_ORDER_DISMISSAL) || !tp_Affords(line, LC_DISMISSAL_COST, 0))
      return;
    /* by the record, not the holder: the table's kinds are fixed, its holders differ from run to run */
    ch = st->args[0] >= 0 && st->args[0] < AMT_OFFICES ? gm_FindChar(amt_Offices[st->args[0]].holder) : 0;
    if (ch == 0 || ch == me || amt_Offices[st->args[0]].state != AMT_OFFICE_HELD) {
      netsum_Trace("testplayer: skipped \"%s\": the office %d is held by no other", line, st->args[0]);
      return;
    }
    office = amt_Offices[st->args[0]];
    netsum_Trace("testplayer: \"%s\" (character %d, office %d of kind %d)", line, ch->netId, office.number,
                 office.kind);
    TP_DIALOG(line, lc_DismissOfficeHolder(me, &office));
    return;
  }
}

/* the town hall's office application (townwin.c ai_OfficeApplicationWindow, the applicants window's button): from
   the citizenship on, once, an office with room for an applicant */
static void tp_ApplyOffice(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AMTCAND list[LC_OFFICE_CANDIDATES];
  int n;
  int applied;
  int i;

  if (me->titleLevel < AI_LEVEL_CITIZEN || me->appliedOffice != 0) {
    netsum_Trace("testplayer: skipped \"%s\": level %d, applied for %d", line, me->titleLevel, me->appliedOffice);
    return;
  }
  n = amt_GetOfficeCandidates(me, LC_OFFICE_CANDIDATES, list);
  if (st->args[0] < 0 || st->args[0] >= n) {
    netsum_Trace("testplayer: skipped \"%s\": %d offices offered", line, n);
    return;
  }
  applied = 0;
  for (i = 0; i < AI_MAX_CHARS; i++)
    if (ai_Chars[i].id != AI_NO_CHAR && ai_Chars[i].appliedOffice == list[st->args[0]].kind)
      applied++;
  if (applied >= LC_OFFICE_APPLICANTS) {
    netsum_Trace("testplayer: skipped \"%s\": %d applicants", line, applied);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (office kind %d of %d offered, %d applicants)", line, list[st->args[0]].kind, n,
               applied);
  TP_DIALOG(line, lc_ApplyForOffice(me, list[st->args[0]].kind));
}

/* the forced fight (tp_Fight): the fighters per side (the attack parties have up to six), the attack parties' flags
   (he_c.c, he_person.c), its delay in minutes and the residence's building type; the fight is a patrol's
   (CM_FIGHT_PATROL), on the mountain pass */
#define TP_FIGHTERS 4
#define TP_FIGHT_FLAGS (CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS)
#define TP_FIGHT_DELAY 0x1e
/* a wedding's flags, as an accepted courtship's party (he_person.c) */
#define TP_WEDDING_FLAGS (CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_AT_BUILDING | CM_PARTYF_HOST_RUNS)
#define TP_RESIDENCE 4

/* a defender of the forced fight (tp_Fight): a living worker of a building, plain or its foreman */
static int tp_Defender(const AICHAR *c) {
  return c->id != AI_NO_CHAR && c->lifeState != 0 && ai_BuildingOf(c->workplace) != 0 &&
         (c->kind == AICHAR_WORKER || c->kind == AICHAR_FOREMAN);
}

/* the defenders of the forced fight into ids (TP_FIGHTERS, -1 ended): the workers of the building with the most of
   them, not the attackers' building skip; the count */
static int tp_Defenders(const AIBLD *skip, int *ids) {
  const AIBLD *best = 0;
  int i, j, n, most = 0;

  for (i = 0; i < AI_MAX_CHARS; i++) {
    if (!tp_Defender(&ai_Chars[i]) || ai_BuildingOf(ai_Chars[i].workplace) == skip)
      continue;
    for (n = 0, j = 0; j < AI_MAX_CHARS; j++)
      n += tp_Defender(&ai_Chars[j]) && ai_BuildingOf(ai_Chars[j].workplace) == ai_BuildingOf(ai_Chars[i].workplace);
    if (n > most) {
      most = n;
      best = ai_BuildingOf(ai_Chars[i].workplace);
    }
  }
  for (n = 0, i = 0; i < AI_MAX_CHARS && n < TP_FIGHTERS && best != 0; i++)
    if (tp_Defender(&ai_Chars[i]) && ai_BuildingOf(ai_Chars[i].workplace) == best)
      ids[n++] = ai_Chars[i].netId;
  return n;
}

/* the attackers of the forced fight into ids: the living town guards (ai_Guard) of the first one's building */
static int tp_Guards(int *ids) {
  const AICHAR *c;
  const AIBLD *bld = 0;
  int i, n = 0;

  for (i = 0; i < AI_GUARDS && n < TP_FIGHTERS; i++) {
    c = ai_Guard(i);
    if (c == 0 || c->id == AI_NO_CHAR || c->lifeState == 0 || (n != 0 && ai_BuildingOf(c->workplace) != bld))
      continue;
    bld = ai_BuildingOf(c->workplace);
    ids[n++] = c->netId;
  }
  return n;
}

/* the forced fight's variants: in the mountain pass, no building at stake (FIGHT, HOSTFIGHT), its fighters having
   fought, sure to lose their weapons when it ends (LOSSFIGHT: cmfight.c cm_FightWeaponLoss, AICHAR.weaponWear 10 in
   10), on a building (CM_FIGHT_ASSAULT) without defenders, which its attackers take at once (CAPTURE, AICAPTURE),
   and the pass's fight from the guards' building, which makes it theirs, against defenders wounded to a twentieth of
   their life (GUARDFIGHT), and HOSTFIGHT's with its first guard armed with a pot alone, which he throws (BOMBFIGHT) */
enum { TP_FIGHT_PLAIN, TP_FIGHT_WORN, TP_FIGHT_CAPTURE, TP_FIGHT_GUARDS, TP_FIGHT_BOMBS };
/* the choices the test player makes in CAPTURE's end dialogs (cm_MessageBox's value), by their target building's
   id, the last first */
#define TP_CAPTURES 8
static int tp_Captures[TP_CAPTURES][2];
static int tp_NextCapture;
/* the guards' building (gt_STADTWACHE), 0 none */
static AIBLD *tp_GuardHouse(void) {
  int i;

  for (i = 0; i < AI_MAX_BUILDINGS; i++)
    if (ai_Buildings[i].type != gb_NULL && ai_BldProtos[ai_Buildings[i].type].kind == gt_STADTWACHE)
      return &ai_Buildings[i];
  return 0;
}

/* a fight the player hosts, as a gathering's fight starts (he_person.c, the attack's variant 4) in half an hour: the
   town guards (AICHAR_GUARD, whose health the fight does not carry back) attack, led by lead from home (else the
   player's residence, 4.0), workers of one building defend, led by other; a capture's target is target. The party goes
   out by the host's message, as theirs */
static void tp_SendFight(const char *line, const AICHAR *lead, const AICHAR *other, int kind, AIBLD *home,
                         AIBLD *target) {
  CMPARTY party;
  AICHAR *guard, *c;
  AIBLD *house = kind == TP_FIGHT_GUARDS ? tp_GuardHouse() : 0;
  unsigned char sure = 10;
  int i, na, nd;

  if (home == 0)
    home = tp_OwnBuilding(TP_RESIDENCE, 0);
  if (home == 0 || lead == 0 || other == 0 || lead == other) {
    netsum_Trace("testplayer: skipped \"%s\": no residence or no such players", line);
    return;
  }
  memset(&party, 0, sizeof(party));
  for (i = 0; i < 16; i++) {
    party.members[i] = -1;
    party.fight.attackers[i] = -1;
    party.fight.defenders[i] = -1;
  }
  na = tp_Guards(party.fight.attackers);
  guard = na != 0 ? gm_FindChar(party.fight.attackers[0]) : 0;
  nd = kind == TP_FIGHT_CAPTURE ? 0 : tp_Defenders(guard != 0 ? ai_BuildingOf(guard->workplace) : 0,
                                                   party.fight.defenders);
  if (na == 0 || (nd == 0 && kind != TP_FIGHT_CAPTURE) || (kind == TP_FIGHT_GUARDS && house == 0)) {
    netsum_Trace("testplayer: skipped \"%s\": %d guards, %d workers of one building", line, na, nd);
    return;
  }
  party.kind = CM_PARTY_FIGHT;
  party.flags = TP_FIGHT_FLAGS;
  party.targetId = target != 0 ? target->id : -1;
  party.used = 2;
  party.fight.flags = CM_FIGHT_PATROL;
  party.host = ai_Chars[ai_PlayerId].netId;
  party.members[0] = lead->netId;
  party.members[1] = other->netId;
  for (i = 0; i < 3; i++)
    party.fight.carts[i] = -1;
  party.fight.attackerBld = house != 0 ? house->id : home->id;
  if (kind == TP_FIGHT_CAPTURE)
    party.fight.flags = CM_FIGHT_ASSAULT;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, TP_FIGHT_DELAY, 0);
  netsum_Trace("testplayer: \"%s\" (%u kind %d against %u kind %d, %d guards, %d workers, flags %d, target %d)", line,
               lead->netId, lead->kind, other->netId, other->kind, na, nd, party.fight.flags, party.targetId);
  if (kind == TP_FIGHT_BOMBS && (c = gm_FindChar(party.fight.attackers[0])) != 0) {
    cm_DiscardWeapons(c);
    cm_SendExSellObject(c->netId, -1, ob_TOPFGRANATE, 1, ai_TownSlot, 0);
  }
  if (kind == TP_FIGHT_WORN || kind == TP_FIGHT_GUARDS) {
    for (i = 0; i < 32; i++) {
      int id = i < 16 ? party.fight.attackers[i] : party.fight.defenders[i - 16];

      if (id == -1 || (c = gm_FindChar(id)) == 0)
        continue;
      if (kind == TP_FIGHT_GUARDS) {
        if (i >= 16)
          gm_AddHealth(c->id, (int)(gm_CharacterBaseHealth(c) * 0.05f - gm_CharacterHealth(c)));
        continue;
      }
      cm_SendSetField(c->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_FOUGHT, 0);
      cm_BeginFieldBlock(c, c->netId);
      cm_AddFieldValue(1, 1, AI_FIELD(AICHAR, weaponWear), &sure);
      cm_SendFieldValues();
    }
  }
  cm_SendNewParty(&party);
}
/* OFFICEDUEL's opponent: the k-th living citizen or computer player free to go that holds an office, the weakest
   (gm_HealthRatio, then the lowest netId) first */
static AICHAR *tp_OfficeHolder(int k) {
  AICHAR *c, *best;
  float r, last = -1.0f, br;
  int i, lastId = -1;

  do {
    best = 0;
    br = 0;
    for (i = 0; i < 0x300; i++) {
      c = &ai_Chars[i];
      if ((c->kind != AICHAR_CITIZEN && c->kind != AICHAR_COMPUTER) || c->lifeState == 0 || c->heldRounds != 0 ||
          c->officeKind == 0)
        continue;
      r = gm_HealthRatio(c);
      if (r < last || (r == last && (int)c->netId <= lastId))
        continue;
      if (best == 0 || r < br || (r == br && c->netId < best->netId)) {
        best = c;
        br = r;
      }
    }
    if (best == 0)
      return 0;
    last = br;
    lastId = best->netId;
  } while (k-- > 0);
  return best;
}

/* DUEL: the duel of the player and the k-th other player character (tp_OtherPlayer), or with OFFICEDUEL the k-th
   office holder (tp_OfficeHolder), in half an hour, the party of a challenge taken up (he_person.c he_RunInsult),
   sent by the host's message as the fights' */
static void tp_Duel(const TPSTEP *st, const char *line) {
  AICHAR *other = st->cmd == TP_OFFICEDUEL ? tp_OfficeHolder(st->args[0]) : tp_OtherPlayer(st->args[0]);
  CMPARTY party;
  unsigned char best = 0xff;

  if (other == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no such player", line);
    return;
  }
  memset(&party, 0, sizeof(party));
  party.host = ai_Chars[ai_PlayerId].netId;
  party.members[0] = ai_Chars[ai_PlayerId].netId;
  party.members[1] = other->netId;
  party.kind = CM_PARTY_DUEL;
  party.flags = TP_FIGHT_FLAGS;
  party.targetId = -1;
  party.used = 2;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, TP_FIGHT_DELAY, 0);
  /* OFFICEDUEL's office holder is wounded to a twentieth of his life (gm_AddHealth's field delta, the message a hit
     sends), so that a hit downs him (cm_DuelShot) after the half hour's healing; the player's shooting skill is the
     highest (a field value), so that one of his shots hits (0.8 each) */
  if (st->cmd == TP_OFFICEDUEL) {
    gm_AddHealth(other->id, (int)(gm_CharacterBaseHealth(other) * 0.05f - gm_CharacterHealth(other)));
    cm_BeginFieldBlock(&ai_Chars[ai_PlayerId], ai_Chars[ai_PlayerId].netId);
    cm_AddFieldValue(1, 1, AI_FIELD(AICHAR, skills[AI_SKILL_COMBAT]), &best);
    cm_SendFieldValues();
  }
  netsum_Trace("testplayer: \"%s\" (%u kind %d against %u kind %d)", line, ai_Chars[ai_PlayerId].netId,
               ai_Chars[ai_PlayerId].kind, other->netId, other->kind);
  cm_SendNewParty(&party);
}
/* WEDDING: the wedding of the player and the k-th courtship candidate (tp_Candidate) in m minutes, the party of an
   accepted courtship (he_person.c), the player its host */
static void tp_Wedding(const TPSTEP *st, const char *line) {
  AICHAR *partner;
  CMPARTY party;
  int n;

  partner = tp_Candidate(st->args[0], &n);
  if (partner == 0) {
    netsum_Trace("testplayer: skipped \"%s\": %d candidates", line, n);
    return;
  }
  memset(&party, 0, sizeof(party));
  party.host = ai_Chars[ai_PlayerId].netId;
  party.members[0] = ai_Chars[ai_PlayerId].netId;
  party.members[1] = partner->netId;
  party.kind = CM_PARTY_WEDDING;
  party.flags = TP_WEDDING_FLAGS;
  party.targetId = -1;
  party.used = 2;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, st->args[1], 0);
  netsum_Trace("testplayer: \"%s\" (%u and %u of %d candidates)", line, ai_Chars[ai_PlayerId].netId,
               partner->netId, n);
  cm_SendNewParty(&party);
}
/* the crimes' state of SCENE's trial: no crime's (a job id never made) */
#define TP_TRIAL_NO_CRIMES 0xfffffff0u

/* SCENE 2: the trial of the player without crimes, its accuser the k-th courtship candidate, its judge the first
   other player character, a human (else the candidate k + 3), its assessors the candidates k + 1 and k + 2 */
static void tp_SceneTrial(const TPSTEP *st, const char *line) {
  AICHAR *judge = tp_OtherPlayer(0), *c[3];
  CMPARTY party;
  int i, n = 0;

  for (i = 0; i < 3; i++)
    if ((c[i] = tp_Candidate(st->args[1] + i, &n)) == 0) {
      netsum_Trace("testplayer: skipped \"%s\": %d candidates", line, n);
      return;
    }
  if (judge == 0 && (judge = tp_Candidate(st->args[1] + 3, &n)) == 0) {
    netsum_Trace("testplayer: skipped \"%s\": %d candidates, no judge", line, n);
    return;
  }
  memset(&party, 0, sizeof(party));
  party.host = ai_Chars[ai_PlayerId].netId;
  party.members[0] = c[0]->netId;
  party.members[1] = ai_Chars[ai_PlayerId].netId;
  party.members[2] = judge->netId;
  party.members[3] = c[1]->netId;
  party.members[4] = c[2]->netId;
  party.members[5] = -1;
  party.used = 5;
  party.crimeState = TP_TRIAL_NO_CRIMES;
  party.kind = 2;
  party.flags = CM_PARTYF_INVITED | CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
  party.targetId = -1;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, st->args[2], 0);
  netsum_Trace("testplayer: \"%s\" (accuser %u, judge %u of kind %d)", line, c[0]->netId, judge->netId, judge->kind);
  cm_SendNewParty(&party);
}
/* SCENE: a party in m minutes, the player its host, of a kind that asks nobody (cmscene.c cm_SharedKinds): 0 the
   picture show, 5 the execution of the k-th courtship candidate witnessed by the player (quiet: the aftermath sends
   no notes), 11 the sale of nothing (targetId -1) by the player to that candidate; or 2 the player's trial
   (tp_SceneTrial) */
static void tp_Scene(const TPSTEP *st, const char *line) {
  AICHAR *other = 0;
  CMPARTY party;
  int kind = st->args[0], n = 0;

  if (kind == 2) {
    tp_SceneTrial(st, line);
    return;
  }
  if (kind != 0 && kind != 5 && kind != 11) {
    netsum_Trace("testplayer: skipped \"%s\": kind %d", line, kind);
    return;
  }
  memset(&party, 0, sizeof(party));
  party.host = ai_Chars[ai_PlayerId].netId;
  party.members[0] = ai_Chars[ai_PlayerId].netId;
  party.used = 1;
  if (kind != 0) {
    other = tp_Candidate(st->args[1], &n);
    if (other == 0) {
      netsum_Trace("testplayer: skipped \"%s\": %d candidates", line, n);
      return;
    }
    party.members[kind == 5 ? 0 : 1] = other->netId;
    party.members[kind == 5 ? 1 : 0] = ai_Chars[ai_PlayerId].netId;
    party.used = 2;
  }
  party.kind = (unsigned char)kind;
  party.quiet = 1;
  party.flags = TP_FIGHT_FLAGS;
  party.targetId = -1;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, st->args[2], 0);
  netsum_Trace("testplayer: \"%s\" (%u and %d of %d candidates)", line, ai_Chars[ai_PlayerId].netId,
               other != 0 ? (int)other->netId : -1, n);
  cm_SendNewParty(&party);
}
/* the ticks the test player waits before it answers a death's question, whether it plays on and the heir it
   picks (-1 none) */
static unsigned tp_DeathDelay;
static int tp_Revive;
static int tp_Heir = -1;

unsigned tp_AnswerDelay(void) { return tp_DeathDelay; }
int tp_DeathRevives(void) { return tp_Revive; }
int tp_DeathHeir(void) { return tp_Heir; }

/* DEATH: but for the heir 1, the insurance (he_grave.c's AI_STANDING_DEATH_PACT); the k-th courtship candidate as the
   first child (relatives[3]) with the player's coat of arms, title and skills, then the death as gm_AddHealth deals
   it (the death's event, he_c.c, posts its party) */
static void tp_Death(const TPSTEP *st, const char *line) {
  AICHAR *me = &ai_Chars[ai_PlayerId];
  AICHAR *child;
  int n;

  child = tp_Candidate(st->args[0], &n);
  if (child == 0 || me->lifeState == 0) {
    netsum_Trace("testplayer: skipped \"%s\": %d candidates, health %d", line, n, me->lifeState);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (%u, child %u of %d candidates, standing 0x%x)", line, me->netId, child->netId,
               n, me->standing);
  tp_DeathDelay = (unsigned)st->args[1];
  tp_Revive = st->args[2] == 0;
  tp_Heir = st->args[2] == 1 || st->args[2] == 2 ? (int)child->netId : -1;
  if (st->args[2] != 1)
    cm_SendSetField(me->netId, AI_FIELD(AICHAR, standing), 4, AI_STANDING_DEATH_PACT, 0);
  cm_BeginFieldBlock(me, me->netId);
  cm_AddFieldValue(4, 1, AI_FIELD(AICHAR, relatives[3]), &child->netId);
  cm_SendFieldValues();
  /* the coat of arms a child takes from its parent (f3gmt.c): another player's would make his machine ask for a new
     one. The player's title, its days and his skills too, so that a take-over leaves what the script's later lines
     read of the player as it was */
  cm_BeginFieldBlock(child, child->netId);
  cm_AddFieldValue(4, 1, AI_FIELD(AICHAR, crestPicture), &me->crestPicture);
  cm_AddFieldValue(1, 1, AI_FIELD(AICHAR, professionTitle), &me->professionTitle);
  cm_AddFieldValue(4, 1, AI_FIELD(AICHAR, jobDays), &me->jobDays);
  cm_AddFieldValue(1, 5, AI_FIELD(AICHAR, skills), me->skills);
  cm_SendFieldValues();
  gm_AddHealth(me->id, -0x7fff);
}
/* MISSIONEND's choice at the player's next mission end (mission.h AI_MISSION_CHOICE_*, a type), -1 none */
static int tp_MissionNext = -1;

int tp_MissionChoice(void) {
  int r = tp_MissionNext;

  tp_MissionNext = -1;
  return tp_On ? r : -1;
}

static void tp_MissionEnd(const TPSTEP *st, const char *line) {
  if (st->args[0] < AI_MISSION_CHOICE_NONE || st->args[0] > AI_MISSION_CHOICE_QUIT) {
    netsum_Trace("testplayer: skipped \"%s\": no choice", line);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (choice %d before)", line, tp_MissionNext);
  tp_MissionNext = st->args[0];
}
/* SPEED: the network game's speed level, as the player's speed keys set it (cm_SetSpeedLevel) */
static void tp_Speed(const TPSTEP *st, const char *line) {
  netsum_Trace("testplayer: \"%s\" (from %u)", line, cm_GetSpeedLevel());
  cm_SetSpeedLevel((unsigned)st->args[0]);
}
/* BID's raise above an auction round's price, 0 none */
static int tp_AuctionBid;

int tp_AuctionRaise(void) { return tp_AuctionBid; }

/* AUCTION: the lease auction of the town's forest, mine or quarry in half an hour, as the event's second stage posts
   it (he_person.c): the humans who can pay the price, then the eight richest computers who can */
static void tp_Auction(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AICHAR *host, *c;
  CMPARTY party;
  int best[8], val[8], i, j, k, n = 0, v;

  if (b == 0 || (b->type != gb_MINE && b->type != gb_WALDSTUECK && b->type != gb_STEINBRUCH) ||
      b->owner != ai_TownChar()->id) {
    netsum_Trace("testplayer: skipped \"%s\": no forest, mine or quarry %d.%d of the town", line, st->args[0],
                 st->args[1]);
    return;
  }
  memset(&party, 0, sizeof(party));
  memset(best, -1, sizeof(best));
  memset(val, 0, sizeof(val));
  for (k = 0; k < 0x300 && n < 8; k++) {
    c = &ai_Chars[k];
    if (ai_IsHuman(c) && c->lifeState > 0 && c->heldRounds == 0 && gm_CharCash(c) >= st->args[2])
      party.members[n++] = c->netId;
  }
  for (k = 0; k < 0x300; k++) {
    c = &ai_Chars[k];
    if (c->lifeState == 0 || c->heldRounds != 0 ||
        (c->kind != AICHAR_COMPUTER && c->kind != AICHAR_CITIZEN && c->kind != AICHAR_FOUNDER) ||
        (v = gm_CharCash(c)) < st->args[2])
      continue;
    for (i = 0; i < 8 && best[i] != -1 && v <= val[i]; i++)
      ;
    if (i == 8)
      continue;
    for (j = 7; j > i; j--) {
      best[j] = best[j - 1];
      val[j] = val[j - 1];
    }
    best[i] = c->netId;
    val[i] = v;
  }
  for (i = 0; i < 8 && n < 8; i++)
    if (best[i] != -1)
      party.members[n++] = best[i];
  host = ai_FirstHomePlayer();
  party.host = host != 0 ? host->netId : -1;
  party.auction.price = st->args[2];
  party.kind = 0xa;
  party.flags = CM_PARTYF_CINEMASCOPE | CM_PARTYF_HOST_RUNS;
  party.targetId = -1;
  party.used = (unsigned char)n;
  party.auction.building = b->id;
  party.time = ai_Clock;
  gm_AddTime(&party.time, 0, 0x1e, 0);
  netsum_Trace("testplayer: \"%s\" (building %d, %d bidders)", line, b->id, n);
  cm_SendNewParty(&party);
}
/* the player leads the fight against the k-th other player character (tp_OtherPlayer) */
static void tp_Fight(const TPSTEP *st, const char *line) {
  tp_SendFight(line, &ai_Chars[ai_PlayerId], tp_OtherPlayer(st->args[0]),
               st->cmd == TP_GUARDFIGHT ? TP_FIGHT_GUARDS : TP_FIGHT_PLAIN, 0, 0);
}
/* CAPTURE: the player attacks the building of any owner but him, its owner defending, and makes the choice in its
   end dialog */
static void tp_SendCapture(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);

  if (b == 0 || b->owner == 0xffff || b->owner == ai_PlayerId) {
    netsum_Trace("testplayer: skipped \"%s\": no such building of another owner", line);
    return;
  }
  tp_Captures[tp_NextCapture][0] = b->id;
  tp_Captures[tp_NextCapture][1] = st->args[2];
  tp_NextCapture = (tp_NextCapture + 1) % TP_CAPTURES;
  tp_SendFight(line, &ai_Chars[ai_PlayerId], &ai_Chars[b->owner], TP_FIGHT_CAPTURE, 0, b);
}
/* AICAPTURE's attack: a human's building of the lowest id whose job the title of a computer player character holds,
   no wood, mine or quarry (*b), the first such computer (*c) and its building of the lowest id (*home); 0 none */
static int tp_AiCapture(AIBLD **b, AICHAR **c, AIBLD **home) {
  AIBLD *o;
  int i, j, k, kind;

  for (i = 0; i < AI_MAX_BUILDINGS; i++) {
    *b = &ai_Buildings[i];
    if ((*b)->type == gb_NULL || (*b)->owner == 0xffff || !ai_IsHuman(&ai_Chars[(*b)->owner]))
      continue;
    kind = ai_BldProtos[(*b)->type].kind;
    if (kind == gt_MINE || kind == gt_STEINBRUCH || kind == gt_WALDSTUECK)
      continue;
    for (j = 0; j < AI_MAX_CHARS; j++) {
      *c = &ai_Chars[j];
      if ((*c)->id == AI_NO_CHAR || (*c)->kind != AICHAR_COMPUTER || (*c)->lifeState == 0 ||
          !gm_TitleJob((*c)->id, gm_BuildingJob(kind)))
        continue;
      for (*home = 0, k = 0; k < AI_MAX_BUILDINGS; k++) {
        o = &ai_Buildings[k];
        if (o->type != gb_NULL && o->owner == j && (*home == 0 || o->id < (*home)->id))
          *home = o;
      }
      if (*home != 0)
        return 1;
    }
  }
  return 0;
}

/* the minutes AICAPTURE waits after its time for its attack: the capture that gives a human such a building may
   start late, its fight waiting for the player's other parties */
#define TP_AICAPTURE_WAIT 120

static int tp_AiCaptureWaits(const TPSTEP *st, unsigned int now) {
  AIBLD *b, *home;
  AICHAR *c;

  return st->cmd == TP_AICAPTURE && now < st->time + TP_AICAPTURE_WAIT && !tp_AiCapture(&b, &c, &home);
}

/* AICAPTURE: tp_AiCapture's attack, its computer's choice made at the fight's end */
static void tp_SendAiCapture(const char *line) {
  AIBLD *b, *home;
  AICHAR *c;

  if (tp_AiCapture(&b, &c, &home))
    tp_SendFight(line, c, &ai_Chars[b->owner], TP_FIGHT_CAPTURE, home, b);
  else
    netsum_Trace("testplayer: skipped \"%s\": no computer holds the job of a human's building", line);
}
/* DAMAGED: the building's condition below the value */
static void tp_Damaged(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);

  if (b == 0)
    netsum_Trace("testplayer: skipped \"%s\": no such building", line);
  else if (b->condition >= st->args[2])
    netsum_Trace("testplayer: skipped \"%s\": condition %d", line, b->condition);
  else
    netsum_Trace("testplayer: \"%s\" (condition %d)", line, b->condition);
}
/* OPINION's workers (netIds), which STAYED checks */
static int tp_OpinionWorkers[24];
static int tp_OpinionCount;

/* OPINION: each worker's opinion of the player, the building's owner, set to the value, from this machine */
static void tp_Opinion(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  int workers[0x26];
  AICHAR *q;
  int j;

  tp_OpinionCount = 0;
  if (b == 0) {
    netsum_Trace("testplayer: skipped \"%s\": the player has no building %d.%d", line, st->args[0], st->args[1]);
    return;
  }
  gm_ListWorkers(b, workers);
  for (j = 1; j <= 24; j++) {
    if (workers[j] == 0xffff)
      continue;
    q = &ai_Chars[workers[j]];
    cm_SendRelations(ai_Chars[b->owner].netId, q->netId, st->args[2] - gm_Opinion(b->owner, q->id), 0);
    tp_OpinionWorkers[tp_OpinionCount++] = q->netId;
  }
  if (tp_OpinionCount == 0)
    netsum_Trace("testplayer: skipped \"%s\": building %d has no workers", line, b->id);
  else
    netsum_Trace("testplayer: \"%s\" (building %d, %d workers)", line, b->id, tp_OpinionCount);
}
/* STAYED: OPINION's workers all still in the building, and no quit or theft of the building pending */
static void tp_Stayed(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *q;
  int j;

  if (b == 0 || tp_OpinionCount == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building or no OPINION before", line);
    return;
  }
  for (j = 0; j < tp_OpinionCount; j++) {
    q = gm_FindChar(tp_OpinionWorkers[j]);
    if (q == 0 || ai_BuildingOf(q->workplace) != b) {
      netsum_Trace("testplayer: skipped \"%s\": worker %d left", line, tp_OpinionWorkers[j]);
      return;
    }
  }
  if (he_FindEvent(2, 0, HE_PERSONAL_KUENDIGEN, 3, b->id) != 0 ||
      he_FindEvent(2, 0, HE_PERSONAL_STEHLEN, 3, b->id) != 0) {
    netsum_Trace("testplayer: skipped \"%s\": a quit or theft is pending", line);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d, %d workers)", line, b->id, tp_OpinionCount);
}
/* SERMON's church (id) and target (netId), and the target's standing then, which PREACHED compares */
static int tp_SermonChurch = -1;
static int tp_SermonTarget = -1;
static int tp_SermonStanding;

/* the sum of every other character's opinion of c: cm_SendRelations(c, other) moves ai_Opinions[c][other] */
static int tp_Standing(const AICHAR *c) {
  int j, sum = 0;

  for (j = 0; j < AI_MAX_CHARS; j++)
    if (j != c->id && ai_Chars[j].id != AI_NO_CHAR)
      sum += ai_Opinions[c->id][j];
  return sum;
}
/* SERMON: the sermon of the player's church against the k-th other player character, paid, with its texts, as the
   sermon window sends it (townwin.c ai_SermonWindow), while the church's service has not begun */
static void tp_Sermon(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_OwnBuilding(st->args[0], st->args[1]);
  AICHAR *target = tp_OtherPlayer(st->args[2]);
  AIOBJ *sermon = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_THEMA_PREDIGT) : 0;
  HEEVENT *ev = b != 0 ? he_FindEvent(2, 0, HE_GOTTESDIENST, 3, b->id) : 0;
  signed char paid = 1, text1 = 0, text2 = 1;

  if (sermon == 0 || target == 0 || ev == 0 || ev->stage > 0) {
    netsum_Trace("testplayer: skipped \"%s\": no church of the player, no target or its service begun", line);
    return;
  }
  tp_SermonChurch = b->id;
  tp_SermonTarget = target->netId;
  tp_SermonStanding = tp_Standing(target);
  cm_BeginFieldBlock(sermon, sermon->objId);
  cm_AddFieldDelta(4, 1, AI_FIELD(AIOBJ, sermon.target), &target->netId);
  cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.enabled), &paid);
  cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.text1), &text1);
  cm_AddFieldDelta(1, 1, AI_FIELD(AIOBJ, sermon.text2), &text2);
  cm_SendFieldDeltas();
  netsum_Trace("testplayer: \"%s\" (church %d, target %d, standing %d)", line, b->id, target->netId,
               tp_SermonStanding);
}
/* PREACHED: SERMON's sermon held (its object reset) and its target's standing below what it was */
static void tp_Preached(const char *line) {
  AIBLD *b = 0;
  AICHAR *target = tp_SermonTarget != -1 ? gm_FindChar(tp_SermonTarget) : 0;
  AIOBJ *sermon;
  int standing;

  if (tp_SermonChurch != -1)
    gm_FindById(&b, 0, 0, tp_SermonChurch);
  sermon = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_THEMA_PREDIGT) : 0;
  if (sermon == 0 || target == 0) {
    netsum_Trace("testplayer: skipped \"%s\": no SERMON before", line);
    return;
  }
  if (sermon->sermon.enabled != 0) {
    netsum_Trace("testplayer: skipped \"%s\": the sermon is not held yet", line);
    return;
  }
  standing = tp_Standing(target);
  if (standing >= tp_SermonStanding)
    netsum_Trace("testplayer: skipped \"%s\": standing %d, %d before", line, standing, tp_SermonStanding);
  else
    netsum_Trace("testplayer: \"%s\" (standing %d, %d before)", line, standing, tp_SermonStanding);
}
int tp_CaptureChoice(int building) {
  int i, k;

  for (i = 1; i <= TP_CAPTURES; i++) {
    k = (tp_NextCapture + TP_CAPTURES - i) % TP_CAPTURES;
    if (tp_Captures[k][0] == building)
      return tp_Captures[k][1];
  }
  return 0;
}
/* VISIT: the building's room shown on this machine for the minutes (sv_VisitBuilding), then left (sv_LeaveBuilding) */
static AIBLD *tp_VisitBld;
static unsigned int tp_VisitUntil;
static int tp_VisitEntered;
static char tp_VisitLine[TP_LINE_SIZE];

static void tp_Visit(const TPSTEP *st, const char *line) {
  AIBLD *b = tp_AnyBuilding(st->args[0], st->args[1]);
  AIOBJ *room = b != 0 ? sv_BuildingRoom(b) : 0;

  if (room == 0 || st->args[2] < 1 || tp_VisitBld != 0 || sv_VisitedBuilding() != 0) {
    netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with a room to show, or one shown", line, st->args[0],
                 st->args[1]);
    return;
  }
  netsum_Trace("testplayer: \"%s\" (building %d of %d, room %d)", line, b->id, b->owner, room->objId);
  tp_VisitBld = b;
  tp_VisitEntered = 0;
  tp_VisitUntil = testplay_TimeKey(ai_Clock.year, ai_Clock.hour, ai_Clock.min) + (unsigned)st->args[2];
  strncpy(tp_VisitLine, line, sizeof(tp_VisitLine) - 1);
  tp_InDialog = 1;
  sv_VisitBuilding(b);
  tp_InDialog = 0;
}

/* at a frame of the shown building: its time over, the right click's exit (sv.c, the camera at the stored view) */
static void tp_VisitFrame(void) {
  AIBLD *shown = sv_VisitedBuilding();

  if (tp_VisitBld == 0)
    return;
  if (shown == tp_VisitBld && !tp_VisitEntered) {
    tp_VisitEntered = 1;
    netsum_Trace("testplayer: shows building %d", tp_VisitBld->id);
  }
  if (testplay_TimeKey(ai_Clock.year, ai_Clock.hour, ai_Clock.min) < tp_VisitUntil)
    return;
  if (shown == tp_VisitBld) {
    sv_LeaveBuilding();
    return;
  }
  netsum_Trace("testplayer: left building %d", tp_VisitBld->id);
  tp_Answered(tp_VisitLine, tp_VisitEntered ? CM_SLOT_DONE : CM_SLOT_REFUSED);
  tp_VisitBld = 0;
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
                 gm_SumSlotAmounts(AI_BLD_OBJECTS(b), ai_TownSlot),
                 b->owner != AI_NO_CHAR ? gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[b->owner]), ai_TownSlot) : 0);
    pcmd_SetBankStock(b, st->args[2]);
    return;
  case TP_CELLAR:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    room = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_WEINKELLER) : 0;
    if (room == 0 && b != 0)
      room = AI_BLD_OBJECTS(b);
    if (room == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with an object", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, object %d of type %d, cellar %d, owner's money %d)", line,
                 b->id, b->owner, room->objId, room->proto, gm_SumSlotAmounts(AI_OBJ_LINKS(room)->list, ai_TownSlot),
                 b->owner != AI_NO_CHAR ? gm_SumSlotAmounts(AI_CHAR_OBJECTS(&ai_Chars[b->owner]), ai_TownSlot) : 0);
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
  case TP_FEAST:
    b = tp_AnyBuilding(st->args[0], st->args[1]);
    room = b != 0 ? gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_SALON) : 0;
    if (room == 0 && b != 0)
      room = AI_BLD_OBJECTS(b);
    if (room == 0) {
      netsum_Trace("testplayer: skipped \"%s\": no building %d.%d with an object", line, st->args[0], st->args[1]);
      return;
    }
    netsum_Trace("testplayer: \"%s\" (building %d of %d, object %d of type %d, menu %d, music %d)", line, b->id,
                 b->owner, room->objId, room->proto, room->feast.menu, room->feast.music);
    pcmd_SetFeastMenu(room, st->args[2], st->args[3]);
    return;
  case TP_SETTING:
    tp_Setting(st, line);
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
  case TP_LEVEL:
  case TP_POINTS:
  case TP_SPOUSE:
  case TP_SICK:
  case TP_OFFICE:
  case TP_ROOM:
  case TP_CONDITION:
  case TP_PIECE:
  case TP_HISTORY:
  case TP_PEACE:
  case TP_MONEY:
  case TP_MISSION:
  case TP_SLOTS:
  case TP_SKILLS:
  case TP_HOSTAGE:
  case TP_BLAZE:
    tp_Setup(st, line);
    return;
  case TP_KIDNAPSTART:
    tp_KidnapStart(st, line);
    return;
  case TP_ESCAPE:
    tp_Escape(st, line);
    return;
  case TP_EXTINGUISH:
    tp_Extinguish(st, line);
    return;
  case TP_MISSIONEND:
    tp_MissionEnd(st, line);
    return;
  case TP_MARKETBUY:
    tp_MarketBuy(st, line);
    return;
  case TP_KIDNAP:
  case TP_ATTACK:
  case TP_RAID:
  case TP_ROBBERY:
    tp_Crime(st, line);
    return;
  case TP_WATCH:
    tp_Watch(st, line);
    return;
  case TP_DEMOLISH:
    tp_Demolish(st, line);
    return;
  case TP_SABOTAGE:
    tp_Sabotage(st, line);
    return;
  case TP_DARKCORNER:
    tp_DarkCorner(st, line);
    return;
  case TP_HAUNT:
    tp_Haunt(st, line);
    return;
  case TP_INVITE:
    tp_Invite(st, line);
    return;
  case TP_PROTECT:
    tp_Protect(st, line);
    return;
  case TP_ANSWER:
    tp_Answer(st, line);
    return;
  case TP_MEET:
    tp_Meet(st, line);
    return;
  case TP_PACT:
    tp_Pact(st, line);
    return;
  case TP_SENTENCE:
    tp_Sentence(st, line);
    return;
  case TP_THREAT:
    tp_Threat(st, line);
    return;
  case TP_DENOUNCE:
    tp_Denounce(st, line);
    return;
  case TP_PAMPHLET:
    tp_Pamphlet(st, line);
    return;
  case TP_BLACKMAIL:
    tp_Blackmail(st, line);
    return;
  case TP_INTIMIDATE:
    tp_Intimidate(st, line);
    return;
  case TP_LOVER:
    tp_Lover(st, line);
    return;
  case TP_ENDLOVER:
  case TP_AFFAIR:
    tp_LoverButton(st->cmd, line);
    return;
  case TP_GIFT:
    tp_Gift(st, line);
    return;
  case TP_LATEINSULT:
    tp_LateInsult(st, line);
    return;
  case TP_TRIAL:
    tp_Trial(st, line);
    return;
  case TP_CAROUSAL:
    tp_Carousal(st, line);
    return;
  case TP_HEAL:
    tp_Heal(st, line);
    return;
  case TP_SHOW:
    tp_Show(st, line);
    return;
  case TP_CURSE:
    tp_Curse(st, line);
    return;
  case TP_SECRETROOM:
    tp_SecretRoom(st, line);
    return;
  case TP_USE:
    tp_Use(st, line);
    return;
  case TP_TRANSPORT:
    tp_Transport(st, line);
    return;
  case TP_SELL:
  case TP_WITHDRAW:
    tp_SellBuilding(st, line);
    return;
  case TP_RESEARCH:
    tp_Research(st, line);
    return;
  case TP_EXTEND:
    tp_Extend(st, line);
    return;
  case TP_OFFER:
    tp_Offer(st, line);
    return;
  case TP_LEASE:
    tp_Lease(st, line);
    return;
  case TP_THEFT:
    tp_Theft(st, line);
    return;
  case TP_LEVELUP:
    tp_LevelUp(st, line);
    return;
  case TP_GRAVEMOVE:
    tp_GraveMove(st, line);
    return;
  case TP_RAISE:
    tp_Raise(st, line);
    return;
  case TP_ROUTE:
    tp_Route(st, line);
    return;
  case TP_SERMON:
    tp_Sermon(st, line);
    return;
  case TP_PREACHED:
    tp_Preached(line);
    return;
  case TP_DIVORCE:
  case TP_MEDICUS:
  case TP_INSULT:
  case TP_EMBEZZLE:
  case TP_DEPOSE:
  case TP_DISMISS:
    tp_Order(st, line);
    return;
  case TP_FIGHT:
  case TP_GUARDFIGHT:
    tp_Fight(st, line);
    return;
  case TP_HOSTFIGHT:
  case TP_LOSSFIGHT:
  case TP_BOMBFIGHT:
    tp_SendFight(line, tp_OtherPlayer(st->args[0]), tp_OtherPlayer(st->args[1]),
                 st->cmd == TP_LOSSFIGHT   ? TP_FIGHT_WORN
                 : st->cmd == TP_BOMBFIGHT ? TP_FIGHT_BOMBS
                                           : TP_FIGHT_PLAIN,
                 0, 0);
    return;
  case TP_CAPTURE:
    tp_SendCapture(st, line);
    return;
  case TP_AICAPTURE:
    tp_SendAiCapture(line);
    return;
  case TP_DAMAGED:
    tp_Damaged(st, line);
    return;
  case TP_OPINION:
    tp_Opinion(st, line);
    return;
  case TP_STAYED:
    tp_Stayed(st, line);
    return;
  case TP_CANNON:
    tp_Cannon(st, line);
    return;
  case TP_DUEL:
  case TP_OFFICEDUEL:
    tp_Duel(st, line);
    return;
  case TP_WEDDING:
    tp_Wedding(st, line);
    return;
  case TP_SCENE:
    tp_Scene(st, line);
    return;
  case TP_DEATH:
    tp_Death(st, line);
    return;
  case TP_SPEED:
    tp_Speed(st, line);
    return;
  case TP_AUCTION:
    tp_Auction(st, line);
    return;
  case TP_BID:
    netsum_Trace("testplayer: \"%s\" (from %d)", line, tp_AuctionBid);
    tp_AuctionBid = st->args[0];
    return;
  case TP_APPLYOFFICE:
    tp_ApplyOffice(st, line);
    return;
  case TP_PRODUCE:
    tp_Produce(st, line);
    return;
  case TP_JOB:
    tp_Job(st, line);
    return;
  case TP_HIREWORKER:
  case TP_FIRE:
    tp_Staff(st, line);
    return;
  case TP_CART:
  case TP_RENOVATE:
  case TP_UPGRADE:
    tp_Purchase(st, line);
    return;
  case TP_VISIT:
    tp_Visit(st, line);
    return;
  case TP_CREDIT:
    tp_Credit(st, line);
    return;
  case TP_REPAY:
    tp_Repay(st, line);
    return;
  case TP_PROMOTE:
    tp_Promote(st, line);
    return;
  case TP_MESSENGER:
    tp_Messenger(st, line);
    return;
  case TP_ALCHEMIST:
    tp_Alchemist(st, line);
    return;
  case TP_ALCHEMY:
    tp_Alchemy(st, line);
    return;
  case TP_BUYOFFER:
    tp_BuyOffer(st, line);
    return;
  case TP_EXAM:
    tp_Exam(st, line);
    return;
  case TP_TALENT:
    tp_Talent(st, line);
    return;
  case TP_CREST:
    netsum_Trace("testplayer: \"%s\" (crest %d)", line, ai_Chars[ai_PlayerId].crestPicture);
    pcmd_ChooseCrest(AI_CREST_PICTURE + st->args[0]);
    return;
  }
  netsum_Trace("testplayer: skipped \"%s\": unknown command", line);
}

/* the steps due; at a minute up to the first that runs at a frame, which waits for it */
static void tp_RunDue(int frame) {
  TPSTEP st;
  unsigned int now;
  char line[TP_LINE_SIZE];

  if (!tp_On || ai_PlayerId == AI_NO_CHAR || tp_InDialog)
    return;
  now = testplay_TimeKey(ai_Clock.year, ai_Clock.hour, ai_Clock.min);
  for (;;) {
    if (!tp_HasDue && !testplay_Next(now, &tp_Due))
      return;
    tp_HasDue = 1;
    if (tp_RanMinute == now && tp_Due.time > tp_RanTime)
      return;
    if (!frame && testplay_AtFrame(tp_Due.cmd)) {
      if (!tp_DueWaitTraced && now >= tp_Due.time + TP_SCREEN_WAIT) {
        tp_DueWaitTraced = 1;
        if (testplay_Format(&tp_Due, line, sizeof(line)) >= 0)
          netsum_Trace("testplayer: waits for the game screen: \"%s\"", line);
      }
      return;
    }
    if (testplay_AtFrame(tp_Due.cmd) && cm_GetSlotState(tp_SetupSlot) == CM_SLOT_PENDING)
      return;
    /* the view chaos leaves the building it shows for it (viewchaos.h) */
    if (testplay_AtFrame(tp_Due.cmd) && viewchaos_ShowsBuilding())
      return;
    if (tp_QuicksaveWaits(&tp_Due, now) || tp_AiCaptureWaits(&tp_Due, now) || tp_LateInsultWaits(&tp_Due, now))
      return;
    tp_HasDue = 0;
    tp_DueWaitTraced = 0;
    tp_RanMinute = now;
    tp_RanTime = tp_Due.time;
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

int tp_ClicksCutscene(void) { return tp_On; }

int tp_RunsDialog(void) { return tp_On && tp_InDialog; }

int tp_WantsScreen(void) {
  return tp_On && (tp_InDialog || tp_VisitBld != 0 || (tp_HasDue && testplay_AtFrame(tp_Due.cmd)));
}

void tp_Frame(void) {
  if (tp_On)
    tp_VisitFrame();
  tp_RunDue(1);
}
