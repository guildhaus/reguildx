/* The AI's own errands on every machine, the port's (docs/lockstep.md, the errands): src/he_errand.c.

   The original made them events of one machine (a message's flag 1, cm.c cm_MakeLongMessageEvent): the issuer's,
   which the AI reads them back on.

   A business's errands (the production, mining, deposits, harvest, herbs and animals, the item sales, the customers,
   the cart repairs, the trade watches, the storage slots and capacity, the renovations and upgrades) and the crime
   masters' (the kidnap, the burglary, the building spying, the attack, the pickpockets and the town guard's audit) are
   shared kinds (he_IsSharedErrand, he.h he_KindShared): one record on every machine, run in the events' region, freed
   at once where its code frees it; their handlers move their workers in place, and a freed record's workers leave it
   in place in a network game. The rest of this header is the other errands'.

   The master's own production at a graveyard or gypsy camp, grave care, training, the master exam and the graveyard
   owner's decay and plunder are made on every machine, a human's as a computer's, as a shared event's copies are: the
   issuer's active, the others passive.

   The active copy runs as the one machine's event did: its alloc and run handlers, its draws and sends. A passive copy
   runs neither: it follows the active one's posts (cm_SendExSetHE: the clocks, the stage and the tail), which go
   after the copy is made and once a minute when they changed (he_PostErrands), so the copies agree at the next minute's
   message point in what the post carries. What an alloc handler sets outside those words from the message alone is
   set on every copy (the workers it names). Its group (ids and the rank counts in words14) is alike on every
   machine where the business's masters run on every machine (ai.c ai_BuildingMastersShared): they move its workers
   there, the workers its message names join every copy, its handlers move them out by message, every copy recounts
   at a post, and a freed copy takes its workers' job off it; elsewhere it is the home machine's, local in netsum.

   The end goes from the active copy: where its code frees it, the end is posted instead (HE_STAGE_ENDED, due now) and
   every copy is freed at the first run after the post arrived, the same run on every machine. Where a worker's leave
   ends it (sv.c sv_MoveToGroup), the end is posted too, and the active copy runs its handler's end once after the
   post. A copy of an issuer that left the game ends at once on every machine. Single player keeps the one machine's
   events (no copies).

   The crime masters' other events (the patrols, the ambush and the protection money, a network game's shared events)
   put the crew their message names on the job on every copy at its creation, where the business's masters run
   on every machine: their handlers' joins run on the active copy alone, and its stages long after. Their handlers move
   the crew out by message (he_ErrandMoveOut), and the members still on a copy when every machine frees it leave it in
   place, their job kind too. */
#ifndef HE_ERRAND_H
#define HE_ERRAND_H

struct AIJOB;
struct AICHAR;

/* the event kinds the AI gives itself as errands */
int he_IsErrandKind(int kind);
/* a copy of an errand made on every machine (a network game's; single player's are one machine's events) */
int he_IsErrand(const struct AIJOB *e);
/* an errand kind that is a shared kind, a business's or a crime master's: no copies */
int he_IsSharedErrand(int kind);

/* he_CreateEvent: before the alloc handler, which runs on the active copy only (0: skip it) */
int he_ErrandBegin(struct AIJOB *e);
/* after it: the active copy's first post */
void he_ErrandAllocated(struct AIJOB *e);
/* cm.c: the player index of the machine whose message made the copy */
void he_ErrandIssuer(struct AIJOB *e, int issuer);
/* he_FreeEvent: 1 when the record stays (its end is posted, or awaited from the active copy) */
int he_ErrandKeeps(struct AIJOB *e);
/* sv.c sv_MoveToGroup: the worker who left e ends it, its end posted due now (another event's too, as the original
   posted it). An errand ends at the post's message point on every machine, and a later post of the minute
   (he_PostErrands) does not undo it. In a shared region (aishared.h) every copy ends it in place, as he_ErrandKeeps
   does there. A shared errand ends in place: every machine moves its workers at one point */
void he_ErrandEndDue(struct AIJOB *e);
/* a handler of e moves its worker c out of it (sv.c sv_MoveToGroup). Where the job is alike on every machine (an
   errand or a crime master's shared event of a business whose masters run there, ai.c ai_BuildingMastersShared) by
   the message 0x47 (cm.c cm_ExChangePlayerHe), which every copy applies before the end the handler posts: in place on
   the active copy alone, the passive copies' workers would stay on the job until their free, after the next minute's
   masters and hash. Elsewhere in place */
void he_ErrandMoveOut(struct AIJOB *e, struct AICHAR *c);
/* the port's: e's handler frees it at an end that left its member c on the job (the original's training kinds and the
   audit): c is moved out first, as he_ErrandMoveOut moves him, and e freed unless his leave freed it
   (sv.c sv_MoveToGroup's training kinds) */
void he_ErrandFreeMember(struct AIJOB *e, struct AICHAR *c);
/* the stage 0 run of a graveyard owner's decay or plunder (he_grave.c) puts its agent c on the job. Where the job is
   alike on every machine (ai.c ai_BuildingMastersShared) every copy does at the post of that run
   (he_ErrandPostArrived), the active one's handler not in place: a join written in place on the active copy alone,
   where no message carries it, would leave the other copies' agent on his old job. Elsewhere in place */
void he_ErrandJoinAgent(struct AIJOB *e, struct AICHAR *c);
/* a crime event's handler puts c on the job (sv.c sv_MoveToGroup): in place, unless the crew joined every copy at its
   creation */
void he_ErrandJoin(struct AIJOB *e, struct AICHAR *c);
/* c leaves e where every machine frees it at one message point: in place with his job kind where the job is alike on
   every machine or e is a shared errand, as the leave messages the handler sent would find no job once the copy
   is freed; elsewhere as sv.c sv_MoveToGroup moves him */
void he_ErrandLeaveAtFree(struct AIJOB *e, struct AICHAR *c);
/* the port's: a shared event's handler, which every copy runs at the free (the patrol, the protection money), frees e
   with the members the original left on it: each leaves as he_ErrandLeaveAtFree has him */
void he_ErrandFreeCrew(struct AIJOB *e);
/* sv.c sv_MoveToGroup: the last member left the group event e (an ambush, an attack, a robbery, a show), whose end the
   original posted (cm_SendExSetHE -1): an errand's as he_ErrandEndDue (a shared errand's in place), in a shared region
   in place on every copy */
void he_GroupEmptied(struct AIJOB *e);
/* he_FreeEvents: every record freed at once (a new game, a load) */
void he_ErrandsFreeAll(int on);
/* he_RunEvents: 1 when it ran the errand e (its handler on the active copy, the end on every copy) */
int he_ErrandRun(struct AIJOB *e);
/* cm.c cm_ExSetHE: a post applied to e */
void he_ErrandPostArrived(struct AIJOB *e);
/* cm.c cm_ExTime, after the minute's steps: the active copies whose clocks, stage or tail changed since their last
   post are posted */
void he_PostErrands(void);
/* cm.c CMSYS_PLAYER_LEFT: the errands the player index made end on every machine */
void he_ErrandsIssuerLeft(int issuer);

#endif
