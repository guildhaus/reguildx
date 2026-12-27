/* The AI's own errands and the crime masters' crews on every machine: see include/he_errand.h. The port's own
   (docs/lockstep.md, the errands). */
#include "ai.h"
#include "cm.h"
#include "he.h"
#include "sv.h" /* sv_MoveToGroup */
#include "f3gm.h" /* GAME_SOLO */
#include "aishared.h"
#include "he_errand.h"

/* the gang of an ambush (he_c.c he_RunAmbush): ids[0..7] */
#define HE_GANG_MEMBERS ((int)(sizeof(((AIJOB *)0)->ids) / sizeof(int)))
/* the figures of a patrol of the surroundings (he_person.c he_RunCountryPatrol): ids[0..5] */
#define HE_COUNTRY_PATROL_FIGURES 6
#define HE_PATROL_GUARDS ((int)(sizeof(((AIJOB *)0)->patrolGuards) / sizeof(int)))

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
    return 1;
  }
  return 0;
}

int he_IsSharedErrand(int kind) { return he_IsErrandKind(kind) && he_KindShared(kind); }

/* a copy every machine holds: a network game's shared event's (cm.c cm_MakeLongMessageEvent) */
static int he_HasCopies(const AIJOB *e) { return !GAME_SOLO() && (e->opts & (HE_OPT_ACTIVE | HE_OPT_PASSIVE)) != 0; }

/* the shared events of the crime masters whose crew joins every copy (he_CrewJoins) */
static int he_IsCrewEvent(const AIJOB *e) {
  switch (e->kind) {
  case HE_STREIFE:
  case HE_UEBERFALL:
  case HE_UMLAND_PATROL:
  case HE_SCHUTZGELD:
    return he_HasCopies(e);
  }
  return 0;
}

/* a copy of a crime master's shared event of a business whose masters run on every machine: its members and their
   job are alike everywhere. A crime master's event names its business as the message's fromId
   (ai.c ai_CalcMeisterWache) */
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

/* the crew a crime master's message names, as its handler puts it on the job: every one found (the scene's: those
   with a model), joined on every copy at its creation with the job kind its handler's field value would send */
static void he_CrewJoins(AIJOB *e) {
  AICHAR *c;
  int i;

  switch (e->kind) {
  case HE_UEBERFALL:
    for (i = 0; i < HE_GANG_MEMBERS; i++)
      if ((c = gm_FindChar(e->ids[i])) != 0)
        sv_JoinGroupWithKind(c->id, e);
    break;
  case HE_UMLAND_PATROL:
    for (i = 0; i < HE_COUNTRY_PATROL_FIGURES; i++)
      if ((c = gm_FindChar(e->ids[i])) != 0 && c->scene != 0)
        sv_JoinGroupWithKind(c->id, e);
    break;
  case HE_STREIFE:
    for (i = 0; i < HE_PATROL_GUARDS; i++)
      if ((c = gm_FindChar(e->patrolGuards[i])) != 0 && c->scene != 0)
        sv_JoinGroupWithKind(c->id, e);
    break;
  case HE_SCHUTZGELD:
    if ((c = gm_FindChar(e->protectionCollector)) != 0)
      sv_JoinGroupWithKind(c->id, e);
    break;
  }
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
