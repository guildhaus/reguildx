/* The player's commands as inputs, the port's (src/zig/sim/: cmd/ the commands, one file each, sim_c.zig these
   exports; README.md): a step towards deterministic lockstep.
   A converted command travels as one message that says what the player wants, the system message CMSYS_PLAYER_CMD
   (the server relays it unchanged: it keeps no game), and every machine works out its effect in the handler
   (cm_ExSysMessage -> pcmd_Arrived), in the server's one order of messages, from the message and its own state. A
   command applies only to what its issuer may change (its rule in its file in cmd/).

   The issuing machine applies nothing before its own message comes back (the relay echoes a sender's messages,
   single player's in-process session too).
   An issuing function returns the send slot (cm_QueueSend): the interface can wait for it (cm_GetSlotState) and
   shows the new state once the slot is no longer pending. */
#ifndef PCMD_H
#define PCMD_H

struct AIBLD;
struct AICHAR;
struct AIOBJ;
struct HEEVENT;
struct G17SYSMSG;

#define PCMD_KEEP (-1) /* a requested setting that stays as it is */

/* the personnel book's command: the wage and the workers' treatment of bld (PCMD_KEEP: unchanged); the send slot,
   -1: none */
int pcmd_SetLabour(struct AIBLD *bld, int wageRate, int treatment);

/* the building window's command: bld's new name (0-terminated; at most AI_BUILDING_NAME_MAX bytes, no control
   characters); the send slot, -1: none (also for a name that is not one) */
int pcmd_RenameBuilding(struct AIBLD *bld, const char *name);

/* the coat of arms window's command: the player's crest (a picture from AI_CREST_PICTURE); the send slot, -1: none
   (also for a value that is no crest) */
int pcmd_ChooseCrest(int crest);

/* the money lender's fees window's command: the fees of the bank bld in percent (taken into AI_BANK_FEE_MIN ..
   AI_BANK_FEE_MAX); the send slot, -1: none */
int pcmd_SetBankFees(struct AIBLD *bld, int messengerFee, int exchangeFee);

/* the money lender's credit release window's command: the interest rate of the bank bld in percent (taken into
   AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX); the send slot, -1: none */
int pcmd_SetBankInterest(struct AIBLD *bld, int interest);

/* the transport window's command: the escort kind of the cart cart (0 .. AI_CART_ESCORTS - 1); the send slot, -1:
   none (also for a value that is no escort kind) */
int pcmd_SetCartEscort(struct AIOBJ *cart, int escort);

/* the route settings' command: the patrol level of the cart cart (0 .. AI_CART_PATROL_LEVELS - 1); the send slot,
   -1: none (also for a value that is no patrol level) */
int pcmd_SetCartPatrolLevel(struct AIOBJ *cart, int level);

/* the route editor's command: whether the patrol of the cart cart runs (AI_CART_PATROL_OFF or AI_CART_PATROL_ON); the
   send slot, -1: none (also for another value) */
int pcmd_SetCartPatrolOn(struct AIOBJ *cart, int on);

/* the store windows' command: the reserve of the goods goods in a store, 0 .. AI_GOODS_RESERVE_QUARTERS quarters of
   the store's stock; the send slot, -1: none (also for a value out of that range) */
int pcmd_SetGoodsReserve(struct AIOBJ *goods, int reserve);

/* the master letter's command: sets (on 1) or clears (on 0) the order flag order (one of AI_WORK_ORDER_ACTIVE ..
   AI_WORK_ORDER_UPGRADES) in the work settings of bld and of its master; the send slot, -1: none (also for another
   order or on) */
int pcmd_SetWorkOrder(const struct AIBLD *bld, int order, int on);

/* the profession window's command: the player's profession, the title group group (AI_PROFESSION_FIRST ..
   AI_PROFESSIONS), its job the title the player holds in it or the group's first, for AI_PROFESSION_COST_HELD or
   AI_PROFESSION_COST_NEW action points; the send slot, -1: none (also for a value that is no profession) */
int pcmd_ChangeProfession(int group);

/* the money lender's credit release window's money slider: the money the bank bld holds, stock units of the home
   town's currency, the difference moved between it and its owner on arrival; the send slot, -1: none (also for a
   negative stock) */
int pcmd_SetBankStock(struct AIBLD *bld, int stock);

/* the wine cellar window's money slider: the money the wine cellar room hides, money units of the home town's
   currency, the difference moved between it and the owner of its home on arrival; the send slot, -1: none (also for
   a negative sum) */
int pcmd_SetCellarMoney(struct AIOBJ *room, int money);

/* the feast window's picks: the menu and the musicians of the next feast of the home whose salon is salon, 0 the best
   .. AI_FEAST_PICKS - 1 (no musicians), below 0 kept; refused unless the issuer owns the home and no feast of it is
   planned or running, musicians other than none unless it has a music room. The send slot, -1: none (also for a pick
   out of its range, or both kept) */
int pcmd_SetFeastMenu(struct AIOBJ *salon, int menu, int music);

/* the master letter's budget counter and the statistics' masters page: the budget of bld, budget in the player's
   currency (taken into AI_MASTER_BUDGET_MIN .. AI_MASTER_BUDGET_MAX), set in money into bld on arrival, its master's
   budget changed by the difference; the send slot, -1: none */
int pcmd_SetMasterBudget(const struct AIBLD *bld, int budget);

/* the master letter's production setting, sent at its exit: the weights and locks of view's places and the place its
   next spread starts at (view: the letter's copy of bld's setting, lcmap.c ai_SpreadSettingWeight's rule), and the
   factor in percent (taken into AI_SETTING_FACTOR_MIN .. AI_SETTING_FACTOR_MAX, below 0 kept), set into bld's setting
   on arrival, which is made first where bld has none; refused unless the issuer owns bld, it has a master and work
   settings, and the weights keep the setting's goods and their sum. The send slot, -1: none */
int pcmd_SetProductionSetting(const struct AIBLD *bld, const struct AIPRODSETTING *view, int factor);

/* the building window's sale of a forest, quarry or mine bld to the town: on arrival the owner is paid half of its
   earnings and daySum, the town becomes its master and owner, the price is added to its earnings; the send slot, -1:
   none */
int pcmd_TownBuyout(struct AIBLD *bld);

/* the watch's claim of an attack (seam C, docs/simulation.md), which no code issues: every attack binds in place
   (sim_BindWatchHere): binds the watch (a patrol event HE_STREIFE not of the character attacker, a netId, and
   with a guard) to the attack event attack while its patrol.wait is HE_WATCH_FREE, due in HE_WATCH_BIND_MINUTES; the
   first claim in the server's order wins, a later one is refused on every machine; the send slot, -1: none */
int pcmd_BindWatch(struct HEEVENT *watch, int attack, int attacker);
/* pcmd_BindWatch's rule applied in place, for an attack of a shared kind that every machine runs at one point
   (he_c.c he_WatchCatchesHere): 0 bound, -1 refused */
int sim_BindWatchHere(struct HEEVENT *watch, int attack, int attacker);

/* a watch's post (seam C; the selection's sv.c sv_SendSelectedToBuilding) in place of the whole record's
   cm_SendExSetHE, which could wipe a claim: the parts of set (HE_PATROL_SET_*): the stage (HE_STAGE_ENDED or
   HE_PATROL_TARGET .. HE_PATROL_NEXT), the end (endMinutes and endSeconds, 0 .. 59 each, after the clock or,
   endFromEnd 1, after the end), patrol.step (0 .. the way's length), patrol.round (0 .. 255), patrol.way (way, -1:
   none), the release of the bound attack; bit k of drop clears patrol.guards[k]. A step that sets the stage, end,
   step or round or releases applies only while the watch's patrol.wait is still the one it was computed from, the
   issuer's at the call. The send slot, -1: none (also for a value out of its range) */
int pcmd_PatrolStep(struct HEEVENT *watch, int set, int stage, int endFromEnd, int endMinutes, int endSeconds, int step,
                    int round, int drop, const int *way);
/* pcmd_PatrolStep's step applied in place, for the run of a watch, a shared kind that every machine runs at one
   point (he_person.c he_AllocPatrol, he_RunPatrol): 0 applied, -1 refused or out of its range */
int sim_PatrolStepHere(struct HEEVENT *watch, int set, int stage, int endFromEnd, int endMinutes, int endSeconds,
                       int step, int round, int drop, const int *way);

/* the windows' move of the character worker into the job job or, job 0, out of his job (sv.c sv_SendToJob, the
   member list, the orders of the selection, the training): on arrival every machine moves him (sv.c sv_SetJobHere);
   refused unless the issuer owns the worker's building (he leads him) and the building of the job, a kind the windows
   give (production, mining, the deposits, the guild's attack). The send slot, -1: none */
int pcmd_JobMove(const struct AICHAR *worker, const struct HEEVENT *job);

/* the personnel book's (staff HE_HIRE_APPRENTICE, the type's apprentices) or the mercenary book's
   (HE_HIRE_MERCENARY) hire of a worker for the applicant row (0 .. HE_HIRE_ROWS - 1) of bld, who walks to the
   object target (its objId, HE_HIRE_MAIN_OBJECT: the building's main object): on arrival every machine has the
   building's running worker hire ask for the row too, or starts one for it (he_c.c he_StartWorkerHire); refused
   unless the issuer owns bld and target is a room of it. The send slot, -1: none (also for another row or staff) */
int pcmd_HireWorker(struct AIBLD *bld, int row, int target, int staff);

/* the store window's orders (lcdom.c ai_StorageWindow) for the store object store of bld: order LC_STORE_ROW_FIRST or
   LC_STORE_ROW_SECOND a slot of that row, LC_STORE_CAPACITY a unit of capacity (lc.h). On arrival every machine takes
   the price (LC_STORE_SLOT_PRICE, LC_STORE_CAPACITY_PRICE) from the issuer, books it on the issuer's round report's
   other purchases and adds the slot to the building's running slot order of the row or starts one, or starts the store
   extension (he_c.c he_StartStoreOrder); refused unless the issuer owns bld, no master of it runs its work orders,
   store is a store of bld, the row's slots with those on order are below the type's limit (a general store has no
   second row), the capacity is below LC_STORE_CAPACITY_MAX with no extension running and not in the tutorial, and the
   issuer has the price. The send slot, -1: none (also for another order) */
int pcmd_OrderStore(struct AIBLD *bld, struct AIOBJ *store, int order);

/* the kidnapping room's kidnap button (crimewin.c ai_KidnapStart): ends the ransoms of the thieves' guild bld whose
   characters are held no more or gone, only their stage and end, in the table's order up to one whose character is
   held yet; refused unless the issuer works bld, no master of it runs its work orders, no kidnapping of it runs and
   one of its ransoms runs. The send slot, -1: none */
int pcmd_EndRansoms(struct AIBLD *bld);

/* the kidnapping room's escape (crimewin.c ai_HostageEscape): the issuer's attempt to get free of the thieves' guild
   bld for twice the held rounds in action points, its outcome drawn from the simulation's generator on arrival;
   freed, the guild's hostage cleared, its ransom of the issuer ended and the issuer released (he_c.c
   he_HostageEscape); refused unless the issuer is bld's hostage, held yet and has the action points. The send slot,
   -1: none */
int pcmd_EscapeHostage(struct AIBLD *bld);

/* the fire fighting window's offer (lcdom.c ai_FireFightingWindow): cost 1, 2 or 4 action points for a chance of 0.2,
   0.5 or 0.8 to put out the fire of bld, drawn on arrival; put out, the fire ends; refused unless the issuer owns
   bld, it is not torn down, burns and the issuer has the action points. The send slot, -1: none (also for another
   cost) */
int pcmd_FightFire(struct AIBLD *bld, int cost);

/* the windows' spending on a line of the player's round report: amount (above 0) added to the line kind
   (AI_SPENT_UPGRADE .. AI_SPENT_KINDS - 1) of the issuer's player record on arrival, which every machine clears at
   the day end (main.c main_CloseRoundFigures); refused for an issuer without a record. The send slot, -1: none (also
   for another kind or a sum of 0 or below) */
int pcmd_BookSpending(int kind, int amount);

/* a question window's click (he.c he_AnswerQuestion): the answer (HE_ANSWER_*) of the issuer to the question ev, a
   shared kind's record that asks him, in its stage `stage`. On arrival every machine sets the record's stage
   HE_QUESTION_ANSWERED + the answer and its end to the clock; refused unless the record is a question (world.zig
   Question) for the issuer's character and still in that stage, its asking one (a second or late answer). The send
   slot, -1: none (also for an answer that is none of HE_ANSWER_*) */
int pcmd_EventAnswer(struct HEEVENT *ev, int stage, int answer);

/* the courtship window's buttons (lcamt.c ai_CourtshipWindow): the gift 0 .. 2 of the issuer's courtship ev's round,
   or -1 the close button. On arrival every machine, while the round still waits for its gift (HE_COURTSHIP_ROUNDS,
   courtship.drawn), takes the gift's price from the issuer, counts its rounds (HE_COURTSHIP_GIFT_*; the gift that
   reaches the rounds makes the courtship due HE_COURTSHIP_GIFT_MINUTES on) and closes the round; refused unless the
   issuer courts in ev and has the price. The send slot, -1: none (also for another gift) */
int pcmd_CourtshipGift(struct HEEVENT *ev, int gift);
/* the mistress window's buttons (lc.c ai_MistressAffairWindow) on the lover event ev the issuer keeps: its end (the
   stage HE_LOVER_ENDING, due now), and once a year the affair against her (the stage HE_LOVER_AFFAIR, for
   HE_LOVER_AFFAIR_COST action points); both stamp the year. Refused once the affair is no longer running (an affair
   still ends). The send slot, -1: none */
int pcmd_LoverEnd(struct HEEVENT *ev);
int pcmd_LoverAffair(struct HEEVENT *ev);
/* the choice at the end of the issuer's mission (mission.c ai_MissionCompleteSingle, ai_MissionCompleteDialog,
   ai_MissionNextDialog): AI_MISSION_END_NEXT with the next mission's type (mission.h; AI_MISSION_TYPE_DRAWN: one of
   the next kind drawn from the simulation's generator), AI_MISSION_END_NONE or AI_MISSION_END_QUIT. On arrival every
   machine frees the issuer's running mission and gives him the next one, the mission mode its kind, or sets the mode
   AI_MISSION_MODE_NONE; ends the game on AI_MISSION_END_QUIT (ai_GameOver); clears ai_MissionPartner. Refused unless
   the issuer is the mission partner, and for a type of a kind the choice does not offer (src/zig/sim/cmd/
   mission_end.zig). The send slot, -1: none (also for another choice, a type beside a choice without one) */
int pcmd_MissionEnd(int choice, int type);

/* the scripted test player's setups (src/zig/sim/cmd/test_setup.zig; testplay.c), applied only in a game whose host
   runs with TESTSETUP (testplay.h tp_SetupsOn), refused NotTesting elsewhere: the player's title level
   AI_LEVEL_FIRST .. AI_LEVEL_LAST, its action points (taken into 0 .. AI_ACTION_POINTS_MAX), married to the character
   partner, sick by the disease 2, the holder of the first office record of the office kind (1 .. AMT_KINDS - 1),
   the room (the prototype ob_SALON or ob_MUSIKZIMMER) built into its residence, the condition of the building bld of
   any owner (AIBLD.condition, 0 .. AI_BLD_CONDITION_MAX), the upgrade's piece (the prototype
   ob_DIEBESGILDE_GEFAENGNIS of a thieves' guild, ob_ENGELSSTATUE, ob_GARGOYLENKOPF or ob_RUINEN of a graveyard) in the building bld of any owner,
   the history's text command (testplay.h HST_*) run on every machine, the player's money in units of the home
   town's currency, the player's running mission of the type, done (the mission check's partner and the mission mode
   its kind), the level of the first row of slots of the store object store of any owner (0 .. 255). The send slot,
   -1: none (also for a level, kind, room, piece, command, money or type out of its range) */
int pcmd_TestLevel(int level);
int pcmd_TestActionPoints(int points);
int pcmd_TestSpouse(struct AICHAR *partner);
int pcmd_TestSickness(void);
int pcmd_TestOffice(int kind);
int pcmd_TestHomeRoom(int room);
int pcmd_TestBuildingCondition(struct AIBLD *bld, int level);
int pcmd_TestPiece(struct AIBLD *bld, int piece);
int pcmd_TestHistory(int command);
int pcmd_TestPeace(void);
int pcmd_TestMoney(int amount);
int pcmd_TestMission(int type);
int pcmd_TestStoreSlots(struct AIOBJ *store, int level);
int pcmd_TestHostage(struct AIBLD *guild, int rounds);
int pcmd_TestFire(struct AIBLD *bld, int duration);
int pcmd_TestSkills(int points);

/* not a command, the money seam for C that every machine runs alike (docs/simulation.md, seam B): World.moveMoney
   in place of a money move the original sent (message 0xf): amount units of the home town's currency from the
   objects of bld to the inventory of the character to (an index of ai_Chars); 0 moved, -1 refused (nothing changed:
   no such holder, too little money, the object table full) */
int sim_MoveBuildingMoney(struct AIBLD *bld, int to, int amount);

/* the handler of CMSYS_PLAYER_CMD (cm_ExSysMessage), with the message's G17MSG.sys: runs the command on this
   machine; the slot state for the sender (CM_SLOT_DONE, CM_SLOT_REFUSED when the command does not apply) */
int pcmd_Arrived(const struct G17SYSMSG *m);

#endif
