/* The AI's own errands on every machine, the port's (docs/events.md, the errands): src/he_errand.c.

   The original made the errands events of one machine (a message's flag 1, cm.c cm_MakeLongMessageEvent): the
   issuer's, which the AI reads them back on, and the crime masters' crews copies on every machine, the sender's
   active (opts 2) and the others' passive (4). In the port they are shared kinds (he_IsSharedErrand, he.h
   he_KindShared), as every other simulation event is, without copies: a business's (the production, mining,
   deposits, harvest, herbs and animals, the item sales, the worker hires, the cart repairs, the trade watches, the
   storage slots and capacity, the renovations and upgrades), the crime masters' (the kidnap, the burglary, the
   building spying, the attack, the pickpockets, the town guard's audit, the watches, the raids, the patrols of the
   surroundings, the ambushes and the robbers' camp's robberies and protection money), the trainings (a crime
   master's, a character's skill, a graveyard's) and the healing, a graveyard's or gypsy camp's (the master's own
   production, grave care, the owner's decay and plunder, the camp's show) and a computer's master exam. One record
   on every machine, run in the events' region, freed at once where its code frees it; their handlers move their
   workers in place, and a freed record's workers leave it in place in a network game. */
#ifndef HE_ERRAND_H
#define HE_ERRAND_H

struct HEEVENT;
struct AICHAR;

/* an event kind the AI gives itself as an errand, a shared kind */
int he_IsSharedErrand(int kind);

/* he_FreeEvent: the members a freed record keeps leave it, as he_ErrandLeaveAtFree has them */
void he_ErrandAtFree(struct HEEVENT *e);
/* sv.c sv_MoveToGroup: the worker who left the shared errand e ends it, in place: every machine moves its workers at
   one point */
void he_ErrandEndDue(struct HEEVENT *e);
/* a handler of e moves its worker c out of it (sv.c sv_MoveToGroup) */
void he_ErrandMoveOut(struct HEEVENT *e, struct AICHAR *c);
/* the port's: e's handler frees it at an end that left its member c on the job (the original's training kinds and the
   audit): c is moved out first, as he_ErrandMoveOut moves him, and e freed unless his leave freed it
   (sv.c sv_MoveToGroup's training kinds) */
void he_ErrandFreeMember(struct HEEVENT *e, struct AICHAR *c);
/* a crime event's handler puts c on the job (sv.c sv_MoveToGroup) */
void he_ErrandJoin(struct HEEVENT *e, struct AICHAR *c);
/* c leaves e where every machine frees it at one point: in place with his job kind, as the leave messages the
   handler sent would find no job once it is freed */
void he_ErrandLeaveAtFree(struct HEEVENT *e, struct AICHAR *c);
/* the port's: a handler that frees e with the members the original left on it (the watch, the protection money):
   each leaves as he_ErrandLeaveAtFree has him */
void he_ErrandFreeCrew(struct HEEVENT *e);
/* sv.c sv_MoveToGroup: the last member left the group event e (an ambush, an attack, a robbery, a show), whose end the
   original posted (cm_SendExSetHE -1): in place as he_ErrandEndDue */
void he_GroupEmptied(struct HEEVENT *e);
/* he_FreeEvents: every record freed at once (a new game, a load) */
void he_ErrandsFreeAll(int on);

#endif
