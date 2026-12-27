/* The AI's own errands and the crime masters' crews on every machine: see include/he_errand.h. The port's own
   (docs/lockstep.md, the errands). */
#include "ai.h"
#include "cm.h"
#include "he.h"
#include "sv.h" /* sv_MoveToGroup */
#include "f3gm.h" /* GAME_SOLO */
#include "aishared.h"
#include "he_errand.h"

static int he_ErrandFreeAll;

/* the kinds the original made events of one machine, its issuer's, which the AI reads back */
static int he_IsErrandKind(int kind) {
  switch (kind) {
  /* a business's: its master's work orders, repairs, trade watches, hires and building work */
  case HE_UPGRADE_DUMMY:
  case HE_ABBAU:
  case HE_PRODUKTION:
  case HE_ARBEITER_EINSTELLEN:
  case HE_VORKOMMEN_SUCHEN:
  case HE_NEUE_VORKOMMEN_SUCHEN:
  case HE_AI_WATCH_TRANSPORT:
  case HE_REPARATUR:
  case HE_LAGERSLOTS_BAUEN:
  case HE_LAGER_ERWEITERN:
  case HE_KRAEUTER_SAMMELN:
  case HE_GETIER_FANGEN:
  case HE_GEB_RENOVIEREN:
  case HE_GEB_UPGRADEN:
  case HE_ERNTEN:
  /* the trainings: a crime master's, a character's skill, a graveyard's */
  case HE_SPIELER_TRAINIEREN:
  case HE_TALENT_SPIELER:
  case HE_FRIEDHOF_TRAINIEREN:
  /* a graveyard's or gypsy camp's: the master's own production, grave care, the owner's decay and plunder */
  case HE_MEISTER_PRODUKTION:
  case HE_GRABPFLEGE:
  case HE_HAUCH_DES_VERFALLS:
  case HE_PAKT_MIT_DEM_TOD:
  /* a computer's master exam, which the round's master machine gives */
  case HE_MEISTER_PRUEFUNG:
  /* what the crime masters (ai.c ai_CalcMeisterDiebe, ai_CalcAngriff) look for: the kidnap, the burglary, the spying
     and the attack; and the pickpockets and the town guard's audit, whose crew's job they read */
  case HE_ENTFUEHREN:
  case HE_EINBRUCH:
  case HE_GEB_SPIONAGE:
  case HE_ANGRIFF:
  case HE_TASCHENDIEB:
  case HE_BETRIEBS_PRUEFUNG:
  /* the crews whose job the crime masters read too: the watches, the raids, the ambushes and the patrols of the
     surroundings; and the robbers' camp's robbery, whose gang its workers are, as the raid's are the town guard's */
  case HE_STREIFE:
  case HE_RAZZIA:
  case HE_UEBERFALL:
  case HE_UMLAND_PATROL:
  case HE_RAUBZUG:
    return 1;
  }
  return 0;
}

int he_IsSharedErrand(int kind) { return he_IsErrandKind(kind) && he_KindShared(kind); }

/* a copy every machine holds: a network game's shared event's (cm.c cm_MakeLongMessageEvent) */
static int he_HasCopies(const AIJOB *e) { return !GAME_SOLO() && (e->opts & (HE_OPT_ACTIVE | HE_OPT_PASSIVE)) != 0; }

/* the crime masters' event whose crew joins every copy (he_CrewJoins): the protection money */
static int he_IsCrewEvent(const AIJOB *e) { return e->kind == HE_SCHUTZGELD && he_HasCopies(e); }

/* a copy of the protection money of a business whose masters run on every machine: its members and their job are
   alike everywhere. A crime master's event names its business as the message's fromId (ai.c ai_CalcMeisterRaeuber) */
static int he_ErrandJobsShared(const AIJOB *e) {
  return he_IsCrewEvent(e) && ai_BuildingMastersShared(gm_FindBuildingById(e->from));
}

/* the members on a record that is freed: a member's job points to his machine's copy or record, which every machine
   frees at the same point. A record keeps members its handler did not move out (he_ErrandMoveOut moves them out by
   message, on the active copy alone, once their business is gone): a dangling job, which another machine's copy
   could not follow. A shared errand, one record in another slot on each machine, drops them too in a network game */
static void he_ErrandDropWorkers(AIJOB *e) {
  AICHAR *c;

  for (c = ai_Chars; c < &ai_Chars[AI_MAX_CHARS]; c++)
    if (c->id != 0xffff && c->job == e)
      he_ErrandLeaveAtFree(e, c);
}

void he_ErrandLeaveAtFree(AIJOB *e, AICHAR *c) {
  if (he_ErrandJobsShared(e) || he_IsSharedErrand(e->kind)) {
    c->job = 0;
    c->jobKind = 0;
  } else if (he_HasCopies(e) && !he_IsActive(e))
    c->job = 0;
  else
    sv_MoveToGroup(0, 0, c->id, 0);
}

void he_GroupEmptied(AIJOB *e) {
  if (he_IsSharedErrand(e->kind)) {
    he_ErrandEndDue(e);
    return;
  }
  /* the original's post of the end, whose members were its machine's alone. Where they are alike on every copy, every
     machine empties the group at one point (a shared region, a death's or a leave's message): the region ends every
     copy in place as the post would, a message's point posts once, from the active copy */
  if (!he_ErrandJobsShared(e))
    cm_SendExSetHE(HE_STAGE_ENDED, e);
  else if (ai_InShared())
    e->stage = HE_STAGE_ENDED;
  else if (he_IsActive(e))
    cm_SendExSetHE(HE_STAGE_ENDED, e);
}

void he_ErrandJoin(AIJOB *e, AICHAR *c) {
  if (!he_ErrandJobsShared(e))
    sv_MoveToGroup(0, 0, c->id, e);
}

/* the collector the protection money's message names, as its handler puts him on the job, joined on every copy at
   its creation with the job kind its handler's field value would send */
static void he_CrewJoins(AIJOB *e) {
  AICHAR *c;

  if ((c = gm_FindChar(e->protectionCollector)) != 0)
    sv_JoinGroupWithKind(c->id, e);
}

void he_ErrandFreeCrew(AIJOB *e) {
  AICHAR *c;

  for (c = ai_Chars; c < &ai_Chars[AI_MAX_CHARS]; c++)
    if (c->id != 0xffff && c->job == e)
      he_ErrandLeaveAtFree(e, c);
  he_FreeEvent(e);
}

void he_ErrandMoveOut(AIJOB *e, AICHAR *c) {
  if (he_ErrandJobsShared(e))
    cm_SendCharClear(c->netId, 0, 0);
  else
    sv_MoveToGroup(0, 0, c->id, 0);
}

void he_ErrandFreeMember(AIJOB *e, AICHAR *c) {
  if (c != 0 && c->job == e)
    he_ErrandMoveOut(e, c);
  if (e->kind != 0)
    he_FreeEvent(e);
}

void he_ErrandBegin(AIJOB *e) {
  if (he_ErrandJobsShared(e))
    he_CrewJoins(e);
}

void he_ErrandAtFree(AIJOB *e) {
  /* single player keeps the original's job on a freed shared errand */
  if (!he_ErrandFreeAll && (he_ErrandJobsShared(e) || (he_IsSharedErrand(e->kind) && !GAME_SOLO())))
    he_ErrandDropWorkers(e);
}

void he_ErrandEndDue(AIJOB *e) {
  e->end = ai_Time_rec;
  e->stage = HE_STAGE_ENDED;
}

void he_ErrandsFreeAll(int on) { he_ErrandFreeAll = on; }
