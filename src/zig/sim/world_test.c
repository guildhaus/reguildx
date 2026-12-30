/* The sim tests' C half (src/zig/sim/world.zig): the records' sizes and field offsets as the C compiler lays them
   out with the game's flags, and stand-ins for the globals World.game reads and the functions it calls. */
#include <stddef.h>
#include "ai.h"
#include "cm_types.h"
#include "f3gm.h"
#include "amt.h"

typedef struct SIMLAYOUT {
  const char *name; /* "AIBLD" (the size) or "AIBLD.id" (a field's offset) */
  unsigned int value;
} SIMLAYOUT;

#define SIM_SIZE(T) {#T, sizeof(T)}
#define SIM_FIELD(T, m) {#T "." #m, offsetof(T, m)}

const SIMLAYOUT sim_layout[] = {
    SIM_SIZE(AIBLD),          SIM_FIELD(AIBLD, type),     SIM_FIELD(AIBLD, id),      SIM_FIELD(AIBLD, name),
    SIM_FIELD(AIBLD, masterId), SIM_FIELD(AIBLD, owner),
    SIM_FIELD(AIBLD, wageRate), SIM_FIELD(AIBLD, treatment), SIM_FIELD(AIBLD, objList), SIM_FIELD(AIBLD, object),
    SIM_FIELD(AIBLD, interest), SIM_FIELD(AIBLD, messengerFee), SIM_FIELD(AIBLD, exchangeFee),
    SIM_FIELD(AIBLD, workSet.flags), SIM_FIELD(AIBLD, budget), SIM_FIELD(AIBLD, earnings), SIM_FIELD(AIBLD, daySum),
    SIM_SIZE(AICHAR),         SIM_FIELD(AICHAR, id),      SIM_FIELD(AICHAR, kind),   SIM_FIELD(AICHAR, netId),
    SIM_FIELD(AICHAR, crestPicture), SIM_FIELD(AICHAR, residence), SIM_FIELD(AICHAR, inventory),
    SIM_FIELD(AICHAR, actionPoints), SIM_FIELD(AICHAR, professionTitle), SIM_FIELD(AICHAR, jobDays),
    SIM_FIELD(AICHAR, familyId), SIM_FIELD(AICHAR, workplace), SIM_FIELD(AICHAR, flags1b4), SIM_FIELD(AICHAR, budget),
    SIM_FIELD(AICHAR, lifeState), SIM_FIELD(AICHAR, sex), SIM_FIELD(AICHAR, titleLevel), SIM_FIELD(AICHAR, ailments),
    SIM_FIELD(AICHAR, relatives), SIM_FIELD(AICHAR, officeKind), SIM_FIELD(AICHAR, job), SIM_FIELD(AICHAR, jobKind),
    SIM_SIZE(AIOBJ),          SIM_FIELD(AIOBJ, id),       SIM_FIELD(AIOBJ, objId),   SIM_FIELD(AIOBJ, count),
    SIM_FIELD(AIOBJ, holderId), SIM_FIELD(AIOBJ, cart.escort), SIM_FIELD(AIOBJ, cart.patrolLevel),
    SIM_FIELD(AIOBJ, cart.patrolOn), SIM_FIELD(AIOBJ, next), SIM_FIELD(AIOBJ, ownerId), SIM_FIELD(AIOBJ, reserve),
    SIM_FIELD(AIOBJ, list), SIM_FIELD(AIOBJ, feast.essen), SIM_FIELD(AIOBJ, feast.musik),
    SIM_SIZE(AIGOOD),         SIM_FIELD(AIGOOD, type),
    SIM_SIZE(G17SYSMSG),      SIM_FIELD(G17SYSMSG, kind), SIM_FIELD(G17SYSMSG, arg),
    SIM_SIZE(AIBTYPE),        SIM_FIELD(AIBTYPE, kind),   SIM_FIELD(AIBTYPE, jobs),
    SIM_SIZE(AIPLAYERREC),          SIM_FIELD(AIPLAYERREC, jobByGroup), SIM_FIELD(AIPLAYERREC, upgradeSpent),
    SIM_FIELD(AIPLAYERREC, renovationSpent), SIM_FIELD(AIPLAYERREC, loansRepaid), SIM_FIELD(AIPLAYERREC, spyPaid),
    SIM_FIELD(AIPLAYERREC, cartSpent),
    SIM_SIZE(AIJOB),          SIM_FIELD(AIJOB, kind),     SIM_FIELD(AIJOB, id),      SIM_FIELD(AIJOB, netId),
    SIM_FIELD(AIJOB, from),   SIM_FIELD(AIJOB, end),    SIM_FIELD(AIJOB, stage),   SIM_FIELD(AIJOB, patrolWay),
    SIM_FIELD(AIJOB, patrolGuards), SIM_FIELD(AIJOB, patrolWait), SIM_FIELD(AIJOB, patrolStep),
    SIM_FIELD(AIJOB, patrolRound), SIM_FIELD(AIJOB, partner1), SIM_FIELD(AIJOB, partner2),
    SIM_FIELD(AIJOB, pairRound), SIM_FIELD(AIJOB, pairRounds), SIM_FIELD(AIJOB, pairDrawn), SIM_FIELD(AIJOB, pairPick),
    SIM_FIELD(AIJOB, pairPrice), SIM_FIELD(AIJOB, loverKeeper), SIM_FIELD(AIJOB, loverAffairYear),
    SIM_SIZE(AITIME),         SIM_FIELD(AITIME, year),    SIM_FIELD(AITIME, hour),   SIM_FIELD(AITIME, min),
    SIM_FIELD(AITIME, sec),
    SIM_SIZE(AMTOFFICE), SIM_FIELD(AMTOFFICE, office), SIM_FIELD(AMTOFFICE, holder), SIM_FIELD(AMTOFFICE, kind),
    SIM_FIELD(AMTOFFICE, state), SIM_FIELD(AMTOFFICE, challenger),
    SIM_SIZE(AIPRODSETTING), SIM_FIELD(AIPRODSETTING, bldId), SIM_FIELD(AIPRODSETTING, rotate),
    SIM_FIELD(AIPRODSETTING, slots), SIM_FIELD(AIPRODSETTING, factor), SIM_FIELD(AIPRODSETTING, next),
    SIM_SIZE(AIPRODSLOT), SIM_FIELD(AIPRODSLOT, good), SIM_FIELD(AIPRODSLOT, weight), SIM_FIELD(AIPRODSLOT, lock),
};
const unsigned int sim_layout_count = sizeof(sim_layout) / sizeof(sim_layout[0]);

AICHAR ai_Chars[AI_MAX_CHARS];
AIBLD *ai_lpBuildings;
AIBTYPE *ai_BTypesPtr;
AIOBJ *ai_Objects;
AIGOOD *ai_Goods;
AIPLAYERREC gm_PlayerRecsArr[AI_PLAYER_RECORDS];
unsigned char ai_TownSlot;
GMTOWN ai_Towns[GM_TOWNS];
int gm_CurrencyRates[GM_CURRENCIES];
int ai_NextObjectId;
int f3gm_ObjectCount;
const unsigned char gm_TitleGroups[GM_TITLES];
const unsigned char gm_BuildingJobs[GM_BUILDING_CLASSES];
AICHAR *ai_TownChar;
AIJOB he_Evts[HE_EVENTS];
AITIME ai_Time_rec;
int tp_SetupsOn;
AMTOFFICE amt_Table_tbl[AMT_OFFICES];
AIPRODSETTING *ai_Settings;

void *ai_ProdSetting(AIBLD *bld) {
  (void)bld;
  return 0;
}

AIPRODSETTING *ai_FindSetting(int id) {
  (void)id;
  return 0;
}

int amt_GiveOffice(unsigned char office, AICHAR *owner) {
  (void)office;
  (void)owner;
  return -1;
}

void gm_AssignBuilding(AIBLD *b, unsigned master, unsigned own) {
  (void)b;
  (void)master;
  (void)own;
}

int he_Notice(int pid, int from, char *text, int tflags, int news,
              char *text2) {
  (void)pid;
  (void)from;
  (void)text;
  (void)tflags;
  (void)news;
  (void)text2;
  return -1;
}

void tp_RunHistory(int command) {
  (void)command;
}

void sv_SetJobHere(int c, AIJOB *g) {
  (void)c;
  (void)g;
}
