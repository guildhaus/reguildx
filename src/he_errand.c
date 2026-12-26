/* The AI's own errands on every machine: see include/he_errand.h. The port's own (docs/lockstep.md, the errands).
   The copies are made by cm.c cm_MakeLongMessageEvent, run by he.c he_RunEvents, freed by he_FreeEvent. */
#include <stddef.h>
#include <string.h>
#include "ai.h"
#include "cm.h"
#include "he.h"
#include "ls.h" /* he_EventTop */
#include "sv.h" /* sv_CountGroupMembers */
#include "f3gm.h" /* GAME_SOLO */
#include "rd.h" /* veg_FindPlantId */
#include "aishared.h"
#include "he_errand.h"

/* he_grave.c he_AllocMasterWork's workers, ids[0..3] */
#define HE_MASTERWORK_WORKERS 4
/* the gang of a kidnap, a burglary, a spying, an attack or an ambush (he_c.c): ids[0..7] */
#define HE_GANG_MEMBERS ((int)(sizeof(((AIJOB *)0)->ids) / sizeof(int)))
/* the pickpockets (he_person.c he_RunGang), one target building each */
#define HE_PICKPOCKETS ((int)(sizeof(((AIJOB *)0)->gangTargets) / sizeof(int)))
/* the figures of a patrol of the surroundings (he_person.c he_RunCountryPatrol): ids[0..5] */
#define HE_COUNTRY_PATROL_FIGURES 6
#define HE_PATROL_GUARDS ((int)(sizeof(((AIJOB *)0)->patrolGuards) / sizeof(int)))

/* where a copy is in its end, by its record's slot in he_Evts */
enum {
  ERRAND_RUNNING,
  /* its worker left it (he_ErrandEndDue): its end is posted, the active copy's handler waits for the post */
  ERRAND_END_DUE,
  /* the active copy's code freed it here: its end is posted, the copy waits for the post */
  ERRAND_END_SENT,
  /* an end post arrived that no freeing sent (he_ErrandEndDue's, or another machine's code): the active copy runs its
     handler's end once more, as the one machine's event did */
  ERRAND_END_ARRIVED,
  /* the end is decided on every machine: the copy is freed at its next run, its handler not run again */
  ERRAND_DONE
};

static unsigned char he_ErrandState[HE_EVENTS];
/* the player index whose message made the copy, -1 unknown (a loaded game's) */
static signed char he_ErrandIssuers[HE_EVENTS];
/* the active copy's last post: a hash of what cm_SendExSetHE carries */
static unsigned int he_ErrandPosted[HE_EVENTS];
/* a graveyard owner's errand whose agent joined it at its post (he_ErrandAgentJoins) */
static unsigned char he_ErrandAgentJoined[HE_EVENTS];
static int he_ErrandFreeAll;

int he_IsErrandKind(int kind) {
  switch (kind) {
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
  case HE_SPIELER_TRAINIEREN:
  case HE_GEB_RENOVIEREN:
  case HE_GEB_UPGRADEN:
  case HE_ERNTEN:
  case HE_TALENT_SPIELER:
  case HE_MEISTER_PRODUKTION:
  case HE_GRABPFLEGE:
  case HE_FRIEDHOF_TRAINIEREN:
  /* the port's: what the choice of an action (on every machine) looks for: a computer's master exam, which the round's
     master machine gives, and the graveyard owner's decay and plunder, which his execute gives */
  case HE_MEISTER_PRUEFUNG:
  case HE_HAUCH_DES_VERFALLS:
  case HE_PAKT_MIT_DEM_TOD:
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

int he_IsErrand(const AIJOB *e) {
  return he_IsErrandKind(e->kind) && (e->opts & (HE_OPT_ACTIVE | HE_OPT_PASSIVE)) != 0;
}

static int he_ErrandSlot(const AIJOB *e) { return (int)(e - he_Evts); }

/* FNV-1a over what a post carries (cm.c cm_SendExSetHE, cm_ExSetHE) */
static unsigned int he_ErrandHash(const AIJOB *e) {
  const unsigned char *p;
  unsigned int h = 2166136261u;
  size_t i;

  for (p = (const unsigned char *)&e->start, i = 0; i < offsetof(AIJOB, clock60) + sizeof(e->clock60) -
                                                          offsetof(AIJOB, start);
       i++)
    h = (h ^ p[i]) * 16777619u;
  for (p = (const unsigned char *)&e->stage, i = 0; i < sizeof(e->stage); i++)
    h = (h ^ p[i]) * 16777619u;
  for (p = (const unsigned char *)e->tail, i = 0; i < sizeof(e->tail); i++)
    h = (h ^ p[i]) * 16777619u;
  return h;
}

static void he_ErrandPost(AIJOB *e) {
  he_ErrandPosted[he_ErrandSlot(e)] = he_ErrandHash(e);
  cm_SendExSetHE(e->stage, e);
}

/* the end a post due now brings (he.c he_SendDueNow), decided in a shared region on every copy alike (aishared.h): the
   region's code ends the errand on every machine at once */
static void he_ErrandEndHere(AIJOB *e, int state) {
  e->end = ai_Time_rec;
  e->stage = HE_STAGE_ENDED;
  he_ErrandState[he_ErrandSlot(e)] = (unsigned char)state;
}

/* a copy every machine holds: an errand's, or a network game's shared event's (cm.c cm_MakeLongMessageEvent) */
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

/* a copy of an errand or a crime master's shared event of a business whose masters run on every machine: its members
   and their job are alike everywhere. A job order and a crime master's event name their business as the message's
   fromId (ai.c ai_SendJobOrders, ai_CalcMeisterWache) */
static int he_ErrandJobsShared(const AIJOB *e) {
  return (he_IsErrand(e) || he_IsCrewEvent(e)) && ai_BuildingMastersShared(gm_FindBuildingById(e->from));
}

/* the workers on a copy that is freed: a worker's job points to his machine's copy, which every machine frees at the
   same point. A copy keeps workers its handler did not move out by message (he_ErrandMoveOut moves them out in place,
   on the active copy alone, once their business is gone): a dangling job, which another machine's copy could not
   follow */
static void he_ErrandDropWorkers(AIJOB *e) {
  AICHAR *c;

  for (c = ai_Chars; c < &ai_Chars[AI_MAX_CHARS]; c++)
    if (c->id != 0xffff && c->job == e)
      he_ErrandLeaveAtFree(e, c);
}

void he_ErrandLeaveAtFree(AIJOB *e, AICHAR *c) {
  if (he_ErrandJobsShared(e)) {
    c->job = 0;
    c->jobKind = 0;
  } else if (he_HasCopies(e) && (he_IsErrand(e) || !he_IsActive(e)))
    c->job = 0;
  else
    sv_MoveToGroup(0, 0, c->id, 0);
}

void he_GroupEmptied(AIJOB *e) {
  if (he_IsErrand(e)) {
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
  case HE_ENTFUEHREN:
  case HE_EINBRUCH:
  case HE_GEB_SPIONAGE:
  case HE_ANGRIFF:
  case HE_UEBERFALL:
    for (i = 0; i < HE_GANG_MEMBERS; i++)
      if ((c = gm_FindChar(e->ids[i])) != 0)
        sv_JoinGroupWithKind(c->id, e);
    break;
  case HE_TASCHENDIEB:
    for (i = 0; i < HE_PICKPOCKETS; i++)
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
  case HE_BETRIEBS_PRUEFUNG:
    if ((c = gm_FindChar(e->auditInspector)) != 0)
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

/* the agent of a graveyard owner's errand, whom its run handler's stage 0 puts on the job (he_grave.c) */
static AICHAR *he_ErrandAgent(const AIJOB *e) {
  switch (e->kind) {
  case HE_HAUCH_DES_VERFALLS:
    return gm_FindChar(e->decayAgent);
  case HE_PAKT_MIT_DEM_TOD:
    return gm_FindChar(e->plunderAgent);
  }
  return 0;
}

static int he_ErrandAgentJoins(const AIJOB *e) { return he_ErrandAgent(e) != 0 && he_ErrandJobsShared(e); }

void he_ErrandJoinAgent(AIJOB *e, AICHAR *c) {
  if (!he_ErrandAgentJoins(e))
    sv_MoveToGroup(0, 0, c->id, e);
}

/* the group jobs whose rank counts follow their members (sv.c sv_MoveToGroup) */
static int he_ErrandCountsMembers(int kind) {
  switch (kind) {
  case HE_ABBAU:
  case HE_PRODUKTION:
  case HE_VORKOMMEN_SUCHEN:
  case HE_NEUE_VORKOMMEN_SUCHEN:
  case HE_KRAEUTER_SAMMELN:
  case HE_GETIER_FANGEN:
  case HE_MEISTER_PRODUKTION:
    return 1;
  }
  return 0;
}

/* what an alloc handler sets outside a post's words (cm_SendExSetHE), from the message alone: decided on every machine.
   The renovation's building is its place (he_c.c he_AllocRepair; the issuers' fromId is -1), which he_FindEvent's
   key 3 searches */
static void he_ErrandPassiveBegin(AIJOB *e) {
  AICHAR *c;
  AIBLD *b;
  G15PLANT *pl;
  int i;

  switch (e->kind) {
  case HE_GEB_RENOVIEREN:
    e->from = e->repairBld;
    break;
  /* the gatherers and hunters the message names join it (he_c.c he_AllocHerbGathering, he_AllocAnimalHunt) on every
     copy where their job is alike on every machine */
  case HE_KRAEUTER_SAMMELN:
  case HE_GETIER_FANGEN:
    if (!he_ErrandJobsShared(e))
      break;
    for (i = 0; i < (e->kind == HE_KRAEUTER_SAMMELN ? e->herbsN : e->huntN); i++)
      if ((c = gm_FindChar(e->ids[i])) != 0)
        sv_JoinGroupHere(c->id, e);
    break;
  /* the harvester joins it where he_c.c he_AllocHarvest puts him on the job: the plant free, he not harvesting */
  case HE_ERNTEN:
    if (!he_ErrandJobsShared(e) || (b = gm_FindBuildingById(e->harvestBld)) == 0)
      break;
    pl = veg_FindPlantId(b->plants, e->harvestPlant);
    c = gm_FindChar(e->harvestWorker);
    if (pl != 0 && pl->fallId == -1 && c != 0 && c->jobKind != HE_ERNTEN)
      sv_JoinGroupHere(c->id, e);
    break;
  /* the workers he_grave.c's alloc handlers put on the job: the master's production's (he_AllocMasterWork), the grave
     care's (he_AllocGraveCare) and the trainee where the training starts (he_AllocGraveTraining) */
  case HE_MEISTER_PRODUKTION:
    if (!he_ErrandJobsShared(e))
      break;
    for (i = 0; i < HE_MASTERWORK_WORKERS; i++)
      if ((c = gm_FindChar(e->ids[i])) != 0)
        sv_JoinGroupHere(c->id, e);
    break;
  case HE_GRABPFLEGE:
    if (he_ErrandJobsShared(e) && (c = gm_FindChar(e->ids[0])) != 0)
      sv_JoinGroupHere(c->id, e);
    break;
  case HE_FRIEDHOF_TRAINIEREN:
    c = gm_FindChar(e->graveTrainingTrainee);
    if (he_ErrandJobsShared(e) && c != 0 && (c->job == 0 || c->job->kind != HE_FRIEDHOF_TRAINIEREN))
      sv_JoinGroupHere(c->id, e);
    break;
  /* the trainee of a crime master's training (he_c.c he_AllocStudy): he, not training, and the business there */
  case HE_SPIELER_TRAINIEREN:
    c = gm_FindChar(e->studyChr);
    if (he_ErrandJobsShared(e) && c != 0 && (c->job == 0 || c->job->kind != HE_SPIELER_TRAINIEREN) &&
        gm_BuildQuery(1, 1, e->from) != 0)
      sv_JoinGroupHere(c->id, e);
    break;
  }
}

int he_ErrandBegin(AIJOB *e) {
  int k = he_ErrandSlot(e);

  he_ErrandState[k] = ERRAND_RUNNING;
  he_ErrandIssuers[k] = -1;
  he_ErrandPosted[k] = 0;
  he_ErrandAgentJoined[k] = 0;
  if (he_ErrandJobsShared(e))
    he_CrewJoins(e);
  if (!he_IsErrand(e) || he_IsActive(e))
    return 1;
  he_ErrandPassiveBegin(e);
  return 0;
}

void he_ErrandAllocated(AIJOB *e) {
  if (e->kind != 0 && he_IsErrand(e) && he_IsActive(e) && he_ErrandState[he_ErrandSlot(e)] == ERRAND_RUNNING)
    he_ErrandPost(e);
}

void he_ErrandIssuer(AIJOB *e, int issuer) {
  if (he_IsErrand(e))
    he_ErrandIssuers[he_ErrandSlot(e)] = (signed char)issuer;
}

int he_ErrandKeeps(AIJOB *e) {
  int k = he_ErrandSlot(e);

  if (he_ErrandFreeAll || !he_IsErrand(e) || he_ErrandState[k] == ERRAND_END_ARRIVED ||
      he_ErrandState[k] == ERRAND_DONE) {
    /* a shared event's copies are freed at one point too (their stage posted, or the same run's code) */
    if (!he_ErrandFreeAll && (he_IsErrand(e) || he_ErrandJobsShared(e)))
      he_ErrandDropWorkers(e);
    he_ErrandState[k] = ERRAND_RUNNING;
    he_ErrandIssuers[k] = -1;
    return 0;
  }
  if (ai_InShared()) {
    he_ErrandEndHere(e, ERRAND_DONE);
    return 1;
  }
  if (he_IsActive(e) && (he_ErrandState[k] == ERRAND_RUNNING || he_ErrandState[k] == ERRAND_END_DUE)) {
    if (he_ErrandState[k] == ERRAND_RUNNING)
      he_SendDueNow(HE_STAGE_ENDED, e);
    he_ErrandState[k] = ERRAND_END_SENT;
  }
  return 1;
}

void he_ErrandEndDue(AIJOB *e) {
  int k = he_ErrandSlot(e);

  if (!he_IsErrand(e)) {
    he_SendDueNow(HE_STAGE_ENDED, e);
    return;
  }
  if (ai_InShared()) {
    if (he_ErrandState[k] == ERRAND_RUNNING)
      he_ErrandEndHere(e, ERRAND_END_ARRIVED);
    return;
  }
  /* posted once, from the active copy: a second end post would run its handler's end again */
  if (!he_IsActive(e) || he_ErrandState[k] != ERRAND_RUNNING)
    return;
  he_ErrandState[k] = ERRAND_END_DUE;
  he_SendDueNow(HE_STAGE_ENDED, e);
}

void he_ErrandsFreeAll(int on) {
  he_ErrandFreeAll = on;
  if (!on)
    return;
  /* a loader fills the records in place (ls.c): their copies' issuers are unknown */
  memset(he_ErrandState, ERRAND_RUNNING, sizeof(he_ErrandState));
  memset(he_ErrandIssuers, -1, sizeof(he_ErrandIssuers));
  memset(he_ErrandPosted, 0, sizeof(he_ErrandPosted));
  memset(he_ErrandAgentJoined, 0, sizeof(he_ErrandAgentJoined));
}

int he_ErrandRun(AIJOB *e) {
  int k, id;

  if (!he_IsErrand(e))
    return 0;
  k = he_ErrandSlot(e);
  if (he_ErrandState[k] == ERRAND_END_ARRIVED && he_IsActive(e)) {
    id = e->id;
    he_aRunHandlers[e->kind](e);
    if (e->kind != 0 && e->id == id)
      he_FreeEvent(e);
    return 1;
  }
  if (he_ErrandState[k] == ERRAND_END_ARRIVED || he_ErrandState[k] == ERRAND_DONE) {
    he_FreeEvent(e);
    return 1;
  }
  /* its code freed it: the one machine's event ran no more; its worker left: the one machine's event ran its end next,
     which comes with the post */
  return !he_IsActive(e) || he_ErrandState[k] == ERRAND_END_SENT || he_ErrandState[k] == ERRAND_END_DUE;
}

void he_ErrandPostArrived(AIJOB *e) {
  int k;

  if (!he_IsErrand(e))
    return;
  /* the active copy's handler recounts its group by the hour (he_b.c he_RunProduktion): every copy counts at the
     post, from the members, which every machine moves alike (sv.c sv_SendToGroup in the masters' shared region) */
  if (he_ErrandCountsMembers(e->kind))
    sv_CountGroupMembers(e);
  k = he_ErrandSlot(e);
  /* the post of the stage 0 run, the first past it: every copy puts the agent on the job here, the active one too,
     whose handler left the join to it (he_ErrandJoinAgent). His job kind is written here, as the handler's field value
     would have come with this post */
  if (e->stage > 0 && !he_ErrandAgentJoined[k] && he_ErrandAgentJoins(e)) {
    he_ErrandAgentJoined[k] = 1;
    sv_JoinGroupWithKind(he_ErrandAgent(e)->id, e);
  }
  if (e->stage != HE_STAGE_ENDED)
    return;
  /* an end decided in place (he_ErrandEndHere) stays: an end posted before it does not run the handler's end again */
  if (he_ErrandState[k] != ERRAND_DONE)
    he_ErrandState[k] = he_ErrandState[k] == ERRAND_END_SENT ? ERRAND_DONE : ERRAND_END_ARRIVED;
}

void he_PostErrands(void) {
  AIJOB *e;
  int k;

  for (k = 0; k <= he_EventTop && k < HE_EVENTS; k++) {
    e = &he_Evts[k];
    if (e->kind != 0 && he_IsErrand(e) && he_IsActive(e) && he_ErrandState[k] == ERRAND_RUNNING &&
        he_ErrandHash(e) != he_ErrandPosted[k])
      he_ErrandPost(e);
  }
}

void he_ErrandsIssuerLeft(int issuer) {
  AIJOB *e;
  int k;

  for (k = 0; k <= he_EventTop && k < HE_EVENTS; k++) {
    e = &he_Evts[k];
    if (e->kind != 0 && he_IsErrand(e) && he_ErrandIssuers[k] == issuer) {
      he_ErrandState[k] = ERRAND_DONE;
      e->end = ai_Time_rec;
    }
  }
}
