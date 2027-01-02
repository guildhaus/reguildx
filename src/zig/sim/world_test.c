/* The sim tests' C half (src/zig/sim/world.zig): the records' sizes and field offsets as the C compiler lays them
   out with the game's flags, and stand-ins for the globals World.game reads and the functions it calls. */
#include <stddef.h>
#include "ai.h"
#include "cm_types.h"
#include "f3gm.h"
#include "amt.h"
#include "mission.h"

typedef struct SIMLAYOUT {
  const char *name; /* "G17SYSMSG" (the size) or "G17SYSMSG.kind" (a field's offset) */
  unsigned int value;
} SIMLAYOUT;

#define SIM_SIZE(T) {#T, sizeof(T)}
#define SIM_FIELD(T, m) {#T "." #m, offsetof(T, m)}

const SIMLAYOUT sim_layout[] = {
    SIM_SIZE(G17SYSMSG),      SIM_FIELD(G17SYSMSG, kind), SIM_FIELD(G17SYSMSG, arg),
    SIM_SIZE(AITIME),         SIM_FIELD(AITIME, year),    SIM_FIELD(AITIME, hour),   SIM_FIELD(AITIME, min),
    SIM_FIELD(AITIME, sec),       SIM_SIZE(G13TYPE),          SIM_FIELD(G13TYPE, type),  SIM_FIELD(G13TYPE, kind),
};
const unsigned int sim_layout_count = sizeof(sim_layout) / sizeof(sim_layout[0]);

struct AIOBJ *ai_BuildingObjects[AI_MAX_BUILDINGS];
struct AIOBJ *ai_CharObjects[AI_MAX_CHARS];
AIOBJVIEW ai_ObjectViews[AI_MAX_OBJECTS];
AIOBJLINKS ai_ObjectLinks[AI_MAX_OBJECTS];
int gm_CurrencyRates[GM_CURRENCIES];
int f3gm_ObjectCount;
const unsigned char gm_TitleGroups[GM_TITLES];
const unsigned char gm_BuildingJobs[GM_BUILDING_CLASSES];
int tp_SetupsOn;
G13TYPE ai_MissionTypes[AI_MISSION_TYPES];
int ai_GameOver;
int ai_GameFlags;

void *ai_ProdSetting(AIBLD *bld) {
  (void)bld;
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

void sv_SetJobHere(int c, HEEVENT *g) {
  (void)c;
  (void)g;
}

void he_StartWorkerHire(AIBLD *bld, int chr, int row, int target, int flag, int title) {
  (void)bld;
  (void)chr;
  (void)row;
  (void)target;
  (void)flag;
  (void)title;
}

void he_StartStoreOrder(AIBLD *bld, int chr, int kind, int store, int first, int second) {
  (void)bld;
  (void)chr;
  (void)kind;
  (void)store;
  (void)first;
  (void)second;
}

void he_HostageEscape(AIBLD *bld, int chr, int freed) {
  (void)bld;
  (void)chr;
  (void)freed;
}

void he_StartRansom(AIBLD *bld, int victim) {
  (void)bld;
  (void)victim;
}

void he_StartFire(AIBLD *bld, int duration) {
  (void)bld;
  (void)duration;
}

float gm_GetSkill(const AICHAR *c, int skill) {
  (void)c;
  (void)skill;
  return 0.0f;
}
