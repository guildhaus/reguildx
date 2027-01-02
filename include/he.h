/* he.h -- the event bar (0x53d430 ..), see src/game/he.c */
#ifndef HE_H
#define HE_H

struct D3OBJECT;
struct D3VECTOR;
struct HEEVENT;
struct HEEVSLOT;
struct AIMSG;
struct AICHAR;
struct AIBLD;
struct AIOBJ;

typedef void (*HEHANDLER)(
    struct HEEVENT *
        ev); /* an event type's alloc or run handler (he_SetEventHandlers, he_AllocHandlersTbl / he_aRunHandlers) */

typedef struct
    HEGFXINFO { /* 16 bytes, a gfx info: a 3D model shown over an object for an event (he_CreateGfxInfo) */
  int eventId;  /* 0x0, the event's HEEVENT.id */
  struct HEEVENT *ev; /* 0x4, the event */
  struct D3OBJECT *
      parent; /* 0x8, the object it is shown over (he_CreateGfxObject sets it), 0: a free entry */
  struct D3OBJECT *obj; /* 0xc, its model object (he_CreateGfxObject) */
} HEGFXINFO;
extern HEGFXINFO he_GraphicsInfos_arr[0x40]; /* 0x7588a0, the gfx infos */

void he_AllocNone(struct HEEVENT *ev);
void he_RunNone(struct HEEVENT *ev);
int he_InitEvents(void);
void he_FreeEvents(void);
int he_ReleaseEvents(void);
int he_FigureContact(
    const struct AICHAR *p, int *bldId,
    int *
        contact); /* 0x55ea60, 1 with the building and contact the character works at, 0: not at work */
int he_FindFigurePlace(
    const struct AICHAR *p, int *bldId, int *objId,
    int *
        scene); /* 0x55eba0, 1 with the building, object and scene where the character is, 0: none */
int he_SetEventHandlers(int type, HEHANDLER alloc, HEHANDLER run);
int he_BuildingMarks(struct AIBLD *b, int marks); /* the port's (he_c.c) */
int he_FreeOldestSlot(void);
/* x / y are shorts (he_OpenEventSlot tl:0x52bdde reads them with movsx word) */
int he_OpenEventSlot(struct HEEVENT *ev, short x, short y, char *form, int pic);
void he_ReleaseSlot(struct HEEVENT *ev);
void he_CreateEventBar(void);
void he_CloseEventSlots(void);
void he_ShowEventBar(int pl);
void he_SetBarEnabled(int state);
void he_PickActiveEvent(void);
void he_ActivateSlot(struct HEEVSLOT *sl);

typedef struct
    HEEVSLOT { /* 12 bytes, a slot of the event bar (he_EventSlots_tbl) */
  struct HEEVENT *
      ev; /* 0x00, the event record the slot shows (ai.h HEEVENT: its kind at +0) */
  int obj; /* 0x04, the slot's d2 object, -1 = the slot is free (0x53d6f0) */
  int win; /* 0x08, the event window (0x53dcb0 enables / raises it) */
} HEEVSLOT;
extern HEEVSLOT he_EventSlots_tbl[16]; /* 0x6faa80 */

struct SBSAMPLE;
struct D3PARTSYS;
/* what only this machine has of an event record, by the record's slot in he_Evts: its display, the send slot of its
   last post, and the scene and sound handles each machine makes for itself */
typedef struct HEEVENTVIEW {
  HEEVSLOT *slot;               /* of an event shown in the event bar its slot (he_EventSlots_tbl), 0: none */
  HEGFXINFO *gfx;               /* the gfx info shown over its object (he_CreateGfxInfo), 0: none */
  int exSlot;                   /* the cm slot cm_SendExSetHE gave the event (cm_GetSlotState asks it), -1: none */
  struct D3OBJECT *reaper;      /* of the reaper event 0x78 its flying object, 0: none */
  int harvestScript;            /* of the harvest event 0x28 the id of its running cutscene script, -1: none */
  struct SBSAMPLE *msgBoxVoice; /* of a message box 0x11 the spoken text's sample (snd_QueueVoice), 0: none */
  int meetSceneObj;             /* of the meeting scene 0x91 the id of the fog script it shows, -1: none */
  struct D3PARTSYS *effectObj;  /* of the effect event 0x76 its particle system, 0: none yet */
} HEEVENTVIEW;
/* a message box's text, by its record's slot in he_Evts: the records hold no pointer */
typedef struct HEEVENTTEXT {
  char *text; /* "messagebox" (cm.c), 0: none */
  int size;
} HEEVENTTEXT;
/* ev a record of he_Evts */
HEEVENTVIEW *he_View(const struct HEEVENT *ev);
HEEVENTTEXT *he_Text(const struct HEEVENT *ev);
typedef struct
    HEHINT { /* 16 bytes, an entry of the tutorial hint table he_Hints_arr */
  int year;  /* 0x00, the due day */
  union {
    unsigned short hour; /* 0x04, the due hour */
    int hourW; /* 0x04, the same as he_OpenHelpEvents stores it (a dword) */
  };
  int min;  /* 0x08, the due minute */
  int text; /* 0x0c, the hint's text id (txt_FindKey, txt_Ptrs) */
} HEHINT;
extern HEHINT he_Hints_arr
    [128]; /* 0x6fa260, the tutorial hints he_OpenHelpEvents fills and he_RunHint walks */
extern HEHANDLER he_AllocHandlersTbl
    [0xa8]; /* 0x74df40, the event alloc handlers by type (he_SetEventHandlers; 0xa7 types) */
extern HEHANDLER he_aRunHandlers
    [0xa8]; /* 0x758600, the event run handlers by type (he_SetEventHandlers) */
extern struct HEEVENT *he_QuickList
    [0x100]; /* 0x74db40, the event records shown in the event bar (he_QuickTop the last used) */
extern struct HEEVENT *
    main_CursorPtr; /* 0x7585e0, the record he_NextEvent stands on, 0: the search ended */
extern int he_TipOrder_gzu2
    [0x20]; /* 0x6fa1e0, the tip order: 27 indices into TXT_HINTS_D (gm_Shuffled fills it) */
extern HEEVSLOT *
    he_ActiveSlot; /* 0x6f262c, the slot of the active event window (0x53dcb0, 0x53daf0), 0 = none */
extern unsigned char
    he_SlotConfirmed; /* 0x6f2630, set by a right click / Enter on the active window of the
                         ceremony kinds 0x11 / 0x26 / 0x69 (0x52d940); their run handlers
                         proceed on it and clear it */
extern int
    he_ReaperMusic; /* 0x6f2634, 1 while the reaper event's track "cd2\DerSeuchenzug.mp3" plays (he.c 0x550b60) */
extern struct AIBLD *
    he_PatrolBuilding; /* 0x6f2638, the building kind 0x44 the guard patrol event 0xa6 runs
                          from (0x568220 looks it up; 0x567f50 compares a cart's building with it) */
extern int
    he_MessageFilterMask; /* 0x6f263c, INI "Game" / "message_filter_mask": one bit per message kind 0x605 .. 0x60d
                             (he_IsMessageKindFiltered / he_SetMessageKindFiltered) */
extern char he_OptsPathArr
    [256]; /* 0x6fa0e0, the options INI path he_LoadMessageFilter copies from ai_OptionsFileArray */
/* the event kinds with handlers: a record's kind below it runs (he_SetEventHandlers' range) */
#define HE_KINDS 0xa7
/* HEEVENT.opts 1, 2 and 4, the message's flags: 1 the record is made only where its target plays (a computer's where
   the message was sent; cm.c cm_MakeLongMessageEvent), 2 the original's handlers post it when due. A shared kind's
   record has none of them; an older network save's records carry them as copy marks (2 active, 4 passive), which
   its load takes off (he_ShareLoadedEvents) */
#define HE_OPT_TARGET_ONLY 0x1
#define HE_OPT_POST 0x2
#define HE_OPT_COPY_MARKS 0x7
/* HEEVENT.opts 8: the record is listed in the event bar's quick list (he_QuickList), whose runner runs it every frame;
   a shared question's window only (he.c he_RunQuickList) */
#define HE_OPT_IN_BAR 0x8
/* HEEVENT.opts 0x10: its run handler runs whatever its due clock, at the round's start (he_RunEveryFrameEvents, whose
   one caller is main.c main_BeginPlayerRound); a shared kind's record runs once a round too (he.c he_RunsByRound,
   he_RunSharedPass) */
#define HE_OPT_EVERY_FRAME 0x10
/* HEEVENT.stage of an ended event, the stage cm_SendExSetHE(-1, e) posts: the run handlers free it when next due */
#define HE_STAGE_ENDED (-1)
/* HEEVENT.stage of a job a window gives its workers (lc.c ai_ProductionWindow, the mining and deposit windows): it
   waits until the window has put its first workers on it, then works (he_b.c he_RunProduktion's stage 1) */
#define HE_JOB_WAITING 0
#define HE_JOB_WORKING 1
/* the port's HEEVENT.production.slot: what a production's last make or order did (he_b.c he_RunProduktion), taken in
   the run that sent it, where the original kept the send's slot to ask in a later run. The send applies in place in
   the events' region, and a slot's number is each machine's own (he.c he_RunSharedPass) */
#define HE_PRODUCTION_NONE (-1) /* none since the last refusal */
#define HE_PRODUCTION_SENT (-2)
#define HE_PRODUCTION_REFUSED (-3)
#define HE_PRODUCTION_NO_INPUTS (-4) /* refused for want of the inputs or room (cm.c cm_ExMakeGoods' kind 8) */
/* HEEVENT.workerHire.hired when the worker hire's spawn made none (he_c.c he_RunHireWorker) */
#define HE_NO_HIRE (-1)
/* HEEVENT.workerHire.target (the message's hireRoom) for the building's main object (he_c.c he_RunHireWorker) */
#define HE_HIRE_MAIN_OBJECT (-1)
/* the worker hire event 6 of bld for the character chr (a netId) asking for the row (0 .. HE_HIRE_ROWS - 1), the
   hired worker walking to the object target (-1: the building's main object), with the message's flag and the staff
   kind title; made in the events' region, for a command every machine applies (he_c.c) */
void he_StartWorkerHire(struct AIBLD *bld, int chr, int row, int target, int flag, int title);
/* the store order of bld for the character chr (a netId) on the store object store (its objId): kind
   HE_LAGERSLOTS_BAUEN adds first slots of the store's first row and second of its second, HE_LAGER_ERWEITERN first
   units of its capacity; made in the events' region, for a command every machine applies (he_c.c) */
void he_StartStoreOrder(struct AIBLD *bld, int chr, int kind, int store, int first, int second);
/* what follows the attempt of the character chr (a netId) to get free of the thieves' guild bld: freed, held no
   more and walking out; the news to it and the guild's owner; in the events' region, for a command every machine
   applies (he_c.c) */
void he_HostageEscape(struct AIBLD *bld, int chr, int freed);
/* the ransom event of the thieves' guild bld for the character victim (a netId), as a kidnapping's success makes it;
   in the events' region, for the test player's setup every machine applies (he_c.c) */
void he_StartRansom(struct AIBLD *bld, int victim);
/* the fire of the building bld for the burning time duration, as a cannon ball's fire starts it; in the events'
   region, for the test player's setup every machine applies (he_c.c) */
void he_StartFire(struct AIBLD *bld, int duration);
/* the book a worker hire is asked from (pcmd.h pcmd_HireWorker): the personnel book's apprentices, the mercenary
   book's mercenaries */
#define HE_HIRE_APPRENTICE 0
#define HE_HIRE_MERCENARY 1
/* HEEVENT.patrol.wait of a watch (the patrol event HE_STREIFE) that no attack is bound to */
#define HE_WATCH_FREE (-1)
/* the minutes a watch bound to an attack waits before its run looks again (he_c.c he_DetectAttack's gm_AddTime) */
#define HE_WATCH_BIND_MINUTES 8
/* the stages of the lover event HE_GELIEBTE (he_person.c he_RunLover): its daily pay, its end that the mistress window
   asks, its first post (he_StartLover) and the affair against her that the window pays for (lc.c
   ai_MistressAffairWindow), whose run at her next due time pays her day again at once */
#define HE_LOVER_RUNNING 0
#define HE_LOVER_ENDING 1
#define HE_LOVER_STARTING 2
#define HE_LOVER_AFFAIR 3
/* the action points the affair costs */
#define HE_LOVER_AFFAIR_COST 2
/* the courtship event HE_WERBUNG's stage of its rounds (he_person.c he_RunCourtship), in which a human pays a round's
   gift (lcamt.c ai_CourtshipWindow): the gift's pick above the partner's level counts (pick - level) * SCALE * ROUNDS
   + 0.5 rounds, at most ROUNDS, and the gift that reaches the rounds makes the courtship due MINUTES on */
#define HE_COURTSHIP_ROUNDS 0
#define HE_COURTSHIP_GIFT_SCALE 0.11111111f
#define HE_COURTSHIP_GIFT_ROUNDS 3
#define HE_COURTSHIP_GIFT_MINUTES 1
/* the stages of a watch (he_person.c he_RunPatrol); HE_PATROL_BOUND is no stored stage: a bound watch's run takes it
   whatever its stage (the original's cm_SendExSetHE posted it as a byte, 0) */
#define HE_PATROL_TARGET 0  /* to the target building */
#define HE_PATROL_HOME 1    /* back to the start building, then it ends */
#define HE_PATROL_WALKING 2 /* waits while a guard walks */
#define HE_PATROL_NEXT 3    /* to the next way point */
#define HE_PATROL_BOUND 0x400
/* the parts of a watch a patrol step sets (pcmd_PatrolStep's set) */
#define HE_PATROL_SET_STAGE 0x1
#define HE_PATROL_SET_END 0x2
#define HE_PATROL_SET_STEP 0x4
#define HE_PATROL_SET_ROUND 0x8
#define HE_PATROL_SET_WAY 0x10
#define HE_PATROL_SET_RELEASE 0x20 /* patrol.wait back to HE_WATCH_FREE */
/* the port's (docs/events.md, the shared events): an event kind whose records are shared simulation
   (src/zig/aishared.zig shared_kinds). Every machine makes such a record from its message without copy marks (cm.c
   cm_MakeLongMessageEvent), runs its alloc handler (he_CreateEvent) and its run handler (he_RunEvents, in the order
   of the records' ids, not their slots) in the events' region (aishared.h, AI_PART_EVENTS), where its posts and
   messages apply in place; the per-frame runners leave it out, but for a question's window (he_RunQuickList) */
int he_KindShared(int kind);
/* the shared kinds' records a load read into their slots (ls.c ls_ReadEventTables): each one's own state as a new
   record's, counted, he_EventTop raised to them */
void he_TakeLoadedRecords(void);
/* a free record of the pool of the event kind `kind` (ai.h HE_EVENTS), he_EventTop raised to it; 0 when the pool is
   full */
struct HEEVENT *he_FreeRecord(int kind);
/* the running blackmail 0x45 of the blackmailer netId (he_person.c), 0 none */
struct HEEVENT *he_BlackmailOf(int netId);
/* the port's: the live record of the event id `id`, 0 none; no search cursor moves (he_FindEvent's do) */
struct HEEVENT *he_EventById(int id);
/* the port's: a loaded save's records of the shared kinds without the copy marks an older save gave them; an older
   save's machine copy of a town simulation is dropped, he_RemakeLoadedTownSims makes the town's own, and so is a
   network game's machine copy of a human's own event (he_MakeLoadedHumanEvents) and of a day's routine
   (he_RemakeLoadedTownDay) */
void he_ShareLoadedEvents(void);
/* the port's (docs/events.md, the shared events): the town's one record of each simulation (the accident 0x66,
   the disease 0x70, the inn 0x68), made in place on every machine where there is none, its id counted as a
   message's */
void he_MakeTownSims(void);
/* after a load whose save held machine copies of the town simulations or the graveyards' workers
   (he_ShareLoadedEvents): the town's records */
void he_RemakeLoadedTownSims(void);
/* the port's (docs/events.md, the shared events): the town's one record of the graveyards' workers 0x93, made in
   place on every machine where there is none, its id counted as a message's */
void he_MakeGraveyardWorkers(void);
/* the port's (docs/events.md, the town's routines): the round (main.c main_EndRound) marks the day's routines due;
   the next minute (cm.c cm_ExTime) makes them in place on every machine with the new day's clock: the population
   0x6d, the bard 0x6b and the walk 0x7a where there are none, the routine 0x3a, the market supervisor 0x3b, the
   guard patrol 0xa6 and the night watchman 0x73 anew. The mark is shared state, kept by the save */
void he_TownDayBegins(void);
void he_MakeTownDay(void);
/* after a load whose save held a machine's copies of the day's routines (he_ShareLoadedEvents): the town's records */
void he_RemakeLoadedTownDay(void);
/* the port's (docs/events.md, the shared events): each human's own events, made in place on every machine for every
   human still playing at the round's end: the title period's check 0x7c and the mission check 0x4c where he has
   none, and his random messages 0x42 of the day, drawn from the events' stream */
void he_MakeHumanEvents(void);
/* after a load: the checks of he_MakeHumanEvents where a human has none */
void he_MakeLoadedHumanEvents(void);
/* the port's questions (docs/events.md, the questions): a shared kind whose record asks its character, a human, in
   a window of the event bar. The record waits in the stage HE_QUESTION_ASKING until its end; the window opens only
   on the machine where the asked character plays, and its click is the player command event_answer
   (pcmd_EventAnswer), which on every machine sets the stage HE_QUESTION_ANSWERED + the answer and makes the record
   due, so that its run handler acts on the answer in the events' region. src/zig/sim/world.zig Question lists the
   kinds the command takes */
#define HE_QUESTION_ASKING 1
#define HE_QUESTION_ANSWERED 0x40
/* the answers: the window's text button (D2CLICK_TEXT), its button 1, any other click on it */
#define HE_ANSWER_YES 0
#define HE_ANSWER_NO 1
#define HE_ANSWER_DISMISS 2
#define HE_ANSWERS 3
typedef void (*HEWINDOW)(struct HEEVENT *ev);
/* the question kind's window: opens ev's slot with its text (he_OpenEventSlot), presentation only */
void he_SetQuestionWindow(int kind, HEWINDOW open);
typedef void (*HECLICK)(struct HEEVENT *ev, int answer);
/* what the question kind's window shows on its click (HE_ANSWER_*) before the answer goes, presentation only */
void he_SetQuestionClick(int kind, HECLICK click);
/* a question's record from now on waits `hours` for the answer */
void he_AskQuestion(struct HEEVENT *ev, int hours);
/* the answer of this machine's player to the question ev (HE_ANSWER_*), as its window's click sends it: the player
   command, the window closed until the record moves on; the send slot, -1 none */
int he_AnswerQuestion(struct HEEVENT *ev, int answer);
/* the first question of the kind, by id, that asks the character `chr` (an index of ai_Chars) now; 0 none */
struct HEEVENT *he_QuestionFor(int chr, int kind);
int he_ShowNews(int pid, int from, char *text, int tflags, int news,
                char *text2);
/* the port's: he_ShowNews as a local output: called on every machine alike, the box only where `pid` plays (he.c) */
int he_Notice(int pid, int from, char *text, int tflags, int news,
              char *text2);
void he_NoticeAll(int except, int from, char *text, int tflags, int news,
                  char *text2);
/* he_ShowNews' buffer of the two texts with their NULs */
#define HE_NEWS_TEXT_MAX 0x1fa0
/* the port's name of a news id (the box's picture, HEEVENT.messageBox.picture): the office news, as amt_SendOfficeNews
   and ai_ShowOfficeNews tell it */
#define HE_NEWS_OFFICE 0x5fd
void he_MessageBoxQuickjump(int a1, int a2, char *text, int fl, int a5, int a6,
                            int a7, char *jump, char *text2);
/* the port's: he_MessageBoxQuickjump as a local output, as he_Notice (he.c) */
int he_NoticeQuickjump(int pid, int from, char *text, int tflags, int news, int obj, int obj2, char *jump,
                       char *text2);
/* he_NoticeQuickjump whose box this machine's display may leave out: `shown` 0 where `pid` plays counts its event id
   alone (he.c) */
int he_NoticeQuickjumpShown(int shown, int pid, int from, char *text, int tflags, int news, int obj, int obj2,
                            char *jump, char *text2);

struct HEEVENT *he_CreateEvent(struct AIMSG *msg);
void he_FreeEvent(struct HEEVENT *r);
struct HEEVENT *he_NextEvent(void);
struct HEEVENT *he_FindEvent(int n, ...);
int he_NoEvent9aFor(
    int bldId,
    struct AICHAR *
        c); /* 0x56f360, 1 when no running type 0x9a event has both the building bldId and the netId of the character c */
int he_NoEvent9bFor(
    const struct AICHAR *
        a); /* 0x56f3b0, 1 when no running domicile event 0x9b has the netId of the character a as its victim */
void he_LabIncident(struct AICHAR *c, struct HEEVENT *ev, struct AIBLD *b,
                    int state); /* 0x56e070 */
int he_SecretRoomAccuse(struct AICHAR *a, struct AICHAR *b,
                        int c); /* 0x56f1b0 */
int he_FindMeetingSlot(int c);  /* 0x56f260 */
int he_SecretRoomAttack(struct AICHAR *a, struct AICHAR *b,
                        int c);                             /* 0x56f2e0 */
int he_SecretRoomDomizil(int bldId, struct AICHAR *victim); /* 0x56f3f0 */
struct HEEVENT *he_FindNearestSpying(struct AICHAR *per, struct AICHAR *agent,
                                   int skip); /* 0x56f600 */
int he_SecretRoomCatchSpy(struct AICHAR *agent, struct HEEVENT *ev,
                          struct HEEVENT *spy); /* 0x56f740 */
int he_RoomBusy(
    struct AIBLD *b,
    unsigned short
        kind); /* 0x56ddc0, 1 when the room `kind` of the building b is locked */
struct AIBLD *he_FindMeetingRoom(
    struct HEEVENT *
        ev); /* 0x574fe0, the first building of the meeting event's room classes, 0 when none */
void he_ShowConstruction(
    struct HEEVENT
        *ev); /* 0x56b780, the construction state of the building event ev */
void he_PlaceGebaeudeObject(struct D3OBJECT *o, struct HEEVENT *ev); /* 0x56b700, the builders' script's callback */
void he_SpreadGfxInfos(struct D3OBJECT *obj);
struct D3OBJECT *he_CreateGfxObject(HEGFXINFO *e, char *name,
                                    struct D3OBJECT *obj);
void he_CreateGfxInfo(struct HEEVENT *ev, char *name, struct D3OBJECT *parent);
void he_FreeGfxInfo(HEGFXINFO *g);
void he_AddEventGfxInfo(struct HEEVENT *ev);
void he_RemoveStaleGfxInfos(void);
void he_RemoveGfxInfos(struct D3OBJECT *obj);
void he_ShowObjectInfos(struct D3OBJECT *obj, int a);
void he_RecheckEventPerson(struct HEEVENT *r);
void he_RecheckPersonEvents(unsigned short *pl);
void he_RunEvents(void);
void he_RunQuickList(void);
void he_RunEveryFrameEvents(void);
/* the port's: the shared records that run once a round (the ransom 0x3d), on every machine in the events' region at
   the day end's message, after the round's AP events are summed (main.c main_RundenBeginn) and before the held
   rounds count down */
void he_RunRoundEvents(void);

void he_CountDownApEvents(void);
int he_SumApEvents(int chr);
/* 0x53eec0, registers an AP event, returns it (0 when full). The port's: its callers run in a shared region (the
   round's, the events'), so every machine has the same entries in the same slots; an older save's load registers
   the ones its queues held (ls.c ls_TakeQueuedApEvents) */
struct HEAPEVENT *he_AddApEvent(int chr, char *name, int apIncome, int cost);
int he_SumApEventCosts(int chr);
void he_PostEvent6d(void);
void he_PostEvent6b(void);
void he_PostEvent7a(void);
void he_PostChurchServices(void);
void he_PostPlayerEvents86a2(void);
void he_PostWorkshopEvents98(void);
void he_InnStaffLeave(void);
void he_ClearInnDarkCorner(void);
void he_TopUpCharMoney(void);

void he_PostEvent67(void);
void he_InnReport(void);
/* the town's daily affairs (docs/events.md: the church services 0x2b, the applicants 0x86, the council 0xa2, the lease
   auction 0x67, the alchemists' days 0x98) and the inns' day, in the day's turn on every machine (main.c
   main_DayTurn) */
void he_DailyEventChecks(void);
/* an older network save's council 0xa2 (he_council.c): a passive copy whose alloc set nothing (opts 4) and that its
   first post had not reached takes the due its active copy's alloc gave it at the same start */
void he_ShareLoadedCouncil(struct HEEVENT *e);
void he_PostEvent3a(void);
void he_PostEvent3b(void);
void he_PostEvent73(void);
void he_PostEventA6(void);
void he_EndEventNow(struct HEEVENT *r);
/* the port's: sv_MoveToGroup of the character c into the room it of building o for the job e from e's alloc
   handler: sent from an event on one machine (sv_SendToGroup), in place where every machine has the event */
void he_MoveToGroup(struct HEEVENT *e, struct AIBLD *o, struct AIOBJ *it, int c);
int he_SendDueNow(int key, struct HEEVENT *e);
void he_SetEventChar(struct HEEVENT *r, int pl);

void he_CharacterBehavior(struct HEEVENT *ev, struct D3VECTOR *pos);
void he_CharAccident(
    struct HEEVENT *ev, struct AICHAR *c, struct AICHAR *boss, struct AIBLD *bld,
    float value,
    int quiet); /* 0x5414a0, a character's accident: carried away ("Unfall") or dead, with the boss's news */
void he_CharIllness(
    struct HEEVENT *ev, struct AICHAR *c, struct AICHAR *boss, struct AIBLD *bld,
    int disease,
    float
        value); /* 0x5417d0, a character's illness: carried away ("Unfall") or dead, with the boss's news */
void he_AllocStammtisch(struct HEEVENT *r);

void he_RunPamphlet(struct HEEVENT *ev);
void he_DrawPairPicks(struct HEEVENT *ev, struct AICHAR *a, struct AICHAR *b);
void he_AllocCourtship(struct HEEVENT *ev);
void he_DuelAccepted(struct HEEVENT *ev, struct AICHAR *p2, struct AICHAR *p3);

void he_RunFeast(struct HEEVENT *ev);

void he_RunRandomMessage(struct HEEVENT *ev);

void he_AllocPatrol(struct HEEVENT *ev);

void he_AllocPamphlet(struct HEEVENT *ev);

void he_SpawnFounders(void);
extern const float he_FounderOdds[5]; /* 0x5eebc4 */
typedef struct HEBLDMODEL { /* 0x50 bytes, a record of he_BuildingModels */
  int types[4];     /* 0x00, the building types it serves (0 ends the list) */
  char model[0x40]; /* 0x10, the construction model's group file */
} HEBLDMODEL;
extern HEBLDMODEL he_BuildingModels
    [37]; /* 0x627e98, the construction models, the record with type 0 ends it */

void he_StammtischCommand(
    unsigned cmd, struct AIBLD *inn, struct AIOBJ *table,
    int figId); /* 0x541b40, the inn meeting hears of a table request: join / leav / cler / exec / new */

void he_AllocChurchService(struct HEEVENT *ev);

void he_RunChurchService(struct HEEVENT *ev);

void he_AllocThreat(struct HEEVENT *ev);
void he_RunThreat(struct HEEVENT *ev);

void he_RunDenounceMsg(struct HEEVENT *ev);

void he_AllocFeast(struct HEEVENT *ev);

void he_AllocTrial(struct HEEVENT *ev);

void he_RunTrial(struct HEEVENT *ev);

void he_RunStammtisch(struct HEEVENT *ev);

void he_SaveMessageFilter(void); /* 0x575600 */

/* declared in other units' headers before (moved to the owner) */
int he_NoProtectionEvent(const struct AIBLD *p);                /* 0x553cc0 */
int he_NoEvent2ePair(const struct AICHAR *a, const struct AICHAR *b); /* 0x553d10 */
int he_NoEvent4bPair(const struct AICHAR *a, const struct AICHAR *b); /* 0x553d60 */
int he_EventOnBuilding(int owner);                        /* 0x56f170 */
int he_NoEvent88Pair(
    const struct AICHAR *a,
    const struct AICHAR *
        b); /* 0x570ea0, 1 when no running haunting event 0x88 has b's netId as its character and a's netId as its victim */
int he_IsMessageKindFiltered(int id);                        /* 0x575640 */
struct D3OBJECT *he_RandomTransporter(struct D3OBJECT *obj); /* 0x555210 */
struct D3OBJECT *he_SharedTransporter(struct D3OBJECT *obj); /* the port's: by the shared generator */
void he_UpdateCartSpeeds(void); /* the port's: the minute step's cart speeds, on every machine */
struct HEEVENT *ai_FindTheaterPlay(struct AIBLD *a);            /* 0x5741d0 */
int he_HasGraveWork(
    struct AIBLD *bld, int size,
    int index); /* 0x573200, 1 when a work event 0x8d of bld is pending on the grave (size, index) */
int he_NoPamphletAgainst(const struct AICHAR *a, const struct AICHAR *b,
                     int *count); /* 0x553db0 */

extern unsigned char
    he_FindKind; /* 0x625708, he_FindEvent's filter on HEEVENT.kind (key 0), 0xff = any */
extern int he_FindId; /* 0x62570c, its filter on HEEVENT.id (key 1), -1 = any */
extern unsigned short
    he_FindChr; /* 0x625710, its filter on HEEVENT.chr (key 2), 0xffff = any */
extern int
    he_FindFrom; /* 0x625714, its filter on HEEVENT.from (key 3: the sending building), -1 = any */
extern int
    he_FindUnused; /* 0x6f2628, set 0 by he_FindEvent; nothing reads it (the name says only that) */
extern char
    he_FindFirst; /* 0x6f2624, 1 while main_CursorPtr stands on the first record he_FindEvent found:
                     he_NextEvent tests it before stepping on */
/* the port's: a shared region's search (aishared.h) walks the records by their id, he_FindAfter the last one found,
   and leaves out a network game's records of the kinds that are not shared, each machine's display (the news boxes);
   he_SeenShared(e): whether the code running now may read e */
extern char he_FindOrdered;
extern int he_FindAfter;
int he_SeenShared(const struct HEEVENT *e);
/* the port's: he_FindEvent of the kind (key 0) walked by the records' id outside a shared region too (he_NextEvent
   goes on so): for a message's handler that walks a shared kind's records with an effect of its order */
struct HEEVENT *he_FindKindById(int kind);
/* the same for the character's records (key 2, the index) of the kind */
struct HEEVENT *he_FindCharKindById(int chr, int kind);
extern int
    he_LastSlot; /* 0x625718, the highest slot index given an event (he_OpenEventSlot), -1 = none; sv_UpdateCityPanel places the bar's end by it */
extern int
    he_BarShown; /* 0x62571c, he_BarView_val while the event bar is shown (he_ShowEventBar), -1 = hidden */
extern int
    he_BarView_val; /* 0x6faa60, the view "Panel\Event_Leiste" (he_CreateEventBar opens it) */
void he_SetLifeByAge(
    const struct AICHAR *c,
    unsigned short
        num); /* 0x56fbc0, ages the character's life value by num years */
void he_LoadMessageFilter(
    char *s); /* 0x5755c0, reads the message filter from the INI */

#endif
