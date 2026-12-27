/* The AI's own errands and the crime masters' crews on every machine, the port's (docs/lockstep.md, the errands):
   src/he_errand.c.

   The original made the errands events of one machine (a message's flag 1, cm.c cm_MakeLongMessageEvent): the
   issuer's, which the AI reads them back on. In the port they are shared kinds (he_IsSharedErrand, he.h
   he_KindShared): a business's (the production, mining, deposits, harvest, herbs and animals, the item sales, the
   customers, the cart repairs, the trade watches, the storage slots and capacity, the renovations and upgrades), the
   crime masters' (the kidnap, the burglary, the building spying, the attack, the pickpockets and the town guard's
   audit), the trainings (a crime master's, a character's skill, a graveyard's), a graveyard's or gypsy camp's (the
   master's own production, grave care, the owner's decay and plunder) and a computer's master exam. One record on
   every machine, run in the events' region, freed at once where its code frees it; their handlers move their workers
   in place, and a freed record's workers leave it in place in a network game.

   The crime masters' other events (the patrols, the ambush and the protection money: in a network game an active
   copy on one machine and passive ones on the others) put the crew their message names on the job on every copy at
   its creation, where the business's masters run on every machine: their handlers' joins run on the active copy
   alone, and its stages long after. Their handlers move the crew out by message (he_ErrandMoveOut), and the members
   still on a copy when every machine frees it leave it in place, their job kind too. */
#ifndef HE_ERRAND_H
#define HE_ERRAND_H

struct AIJOB;
struct AICHAR;

/* an event kind the AI gives itself as an errand, a shared kind */
int he_IsSharedErrand(int kind);

/* he_CreateEvent, before the alloc handler: a crew event's crew joins */
void he_ErrandBegin(struct AIJOB *e);
/* he_FreeEvent: the members a freed record keeps leave it, as he_ErrandLeaveAtFree has them */
void he_ErrandAtFree(struct AIJOB *e);
/* sv.c sv_MoveToGroup: the worker who left the shared errand e ends it, in place: every machine moves its workers at
   one point */
void he_ErrandEndDue(struct AIJOB *e);
/* a handler of e moves its worker c out of it (sv.c sv_MoveToGroup). Where the job is alike on every machine (a crime
   master's shared event of a business whose masters run there, ai.c ai_BuildingMastersShared) by the message 0x47
   (cm.c cm_ExChangePlayerHe), which every copy applies before the end the handler posts: in place on the active copy
   alone, the passive copies' workers would stay on the job until their free, after the next minute's masters and
   hash. Elsewhere in place */
void he_ErrandMoveOut(struct AIJOB *e, struct AICHAR *c);
/* the port's: e's handler frees it at an end that left its member c on the job (the original's training kinds and the
   audit): c is moved out first, as he_ErrandMoveOut moves him, and e freed unless his leave freed it
   (sv.c sv_MoveToGroup's training kinds) */
void he_ErrandFreeMember(struct AIJOB *e, struct AICHAR *c);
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
   original posted (cm_SendExSetHE -1): a shared errand's in place as he_ErrandEndDue, a copy's in a shared region in
   place on every copy */
void he_GroupEmptied(struct AIJOB *e);
/* he_FreeEvents: every record freed at once (a new game, a load) */
void he_ErrandsFreeAll(int on);

#endif
