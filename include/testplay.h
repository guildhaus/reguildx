/* The scripted test player, the port's test hook (src/testplay.c; the script's format and parser:
   src/zig/testplay.zig). TESTPLAYER=<file> on the command line makes this copy's player issue the script's
   commands at their game times, through the functions the interface calls (include/pcmd.h). Off by default. */
#ifndef TESTPLAY_H
#define TESTPLAY_H

#define TP_MAX_ARGS 6
#define TP_MAX_TEXT 31
#define TP_LINE_SIZE 0x100 /* a step's script line as tp_Run formats it to trace it (testplay_Format) */

/* one step of the script (testplay.zig Step) */
typedef struct TPSTEP {
  unsigned int time; /* year * 1440 + hour * 60 + minute */
  int cmd;           /* TP_* */
  int nargs;
  int args[TP_MAX_ARGS];
  char text[TP_MAX_TEXT + 1]; /* the text argument, 0-terminated */
} TPSTEP;

/* testplay.zig commands: its index + 1 (testplay_c.zig's test compares them) */
enum { TP_WAGE = 1, TP_TREATMENT = 2, TP_NAME = 3, TP_CREST = 4, TP_FEES = 5, TP_INTEREST = 6, TP_ESCORT = 7,
       TP_PATROL = 8, TP_PATROLON = 9, TP_RESERVE = 10, TP_PROFESSION = 11, TP_BUILD = 12, TP_WORKORDER = 13,
       TP_HIRE = 14, TP_STOCK = 15, TP_CELLAR = 16, TP_BUDGET = 17, TP_BUYOUT = 18, TP_QUICKSAVE = 19,
       TP_STORESLOT = 20, TP_STORECAP = 21, TP_COURT = 22, TP_LEVEL = 23, TP_POINTS = 24, TP_SPOUSE = 25, TP_SICK = 26,
       TP_OFFICE = 27, TP_DIVORCE = 28, TP_MEDICUS = 29, TP_INSULT = 30, TP_EMBEZZLE = 31, TP_DEPOSE = 32,
       TP_APPLYOFFICE = 33, TP_DISMISS = 34, TP_FIGHT = 35, TP_HOSTFIGHT = 36,
       TP_FEAST = 37, TP_ROOM = 38, TP_CONDITION = 39, TP_SETTING = 40, TP_PRODUCE = 41, TP_JOB = 42,
       TP_HIREWORKER = 43, TP_FIRE = 44, TP_CART = 45, TP_RENOVATE = 46, TP_UPGRADE = 47, TP_PIECE = 48,
       TP_HISTORY = 49, TP_KIDNAP = 50, TP_ATTACK = 51, TP_HAUNT = 52, TP_INVITE = 53, TP_PROTECT = 54,
       TP_ANSWER = 55, TP_MEET = 56, TP_PACT = 57, TP_OFFER = 58, TP_LEASE = 59, TP_THEFT = 60,
       TP_RAID = 61, TP_WATCH = 62, TP_DEMOLISH = 63, TP_SABOTAGE = 64, TP_DARKCORNER = 65,
       TP_ROBBERY = 66, TP_SENTENCE = 67, TP_THREAT = 68, TP_DENOUNCE = 69, TP_PAMPHLET = 70, TP_BLACKMAIL = 71,
       TP_INTIMIDATE = 72, TP_LOVER = 73, TP_ENDLOVER = 74,
       TP_LATEINSULT = 75, TP_TRIAL = 76, TP_CAROUSAL = 77, TP_HEAL = 78, TP_SHOW = 79, TP_CURSE = 80,
       TP_SECRETROOM = 81, TP_USE = 82, TP_PEACE = 83, TP_TRANSPORT = 84, TP_SELL = 85, TP_WITHDRAW = 86,
       TP_RESEARCH = 87, TP_EXTEND = 88, TP_VISIT = 89, TP_CREDIT = 90, TP_REPAY = 91, TP_PROMOTE = 92,
       TP_MESSENGER = 93, TP_ALCHEMIST = 94, TP_ALCHEMY = 95,
       TP_BUYOFFER = 96, TP_EXAM = 97, TP_TALENT = 98, TP_DUEL = 99, TP_AFFAIR = 100, TP_GIFT = 101,
       TP_WEDDING = 102, TP_SCENE = 103, TP_DEATH = 104, TP_SPEED = 105,
       TP_AUCTION = 106, TP_BID = 107, TP_OFFICEDUEL = 108, TP_MONEY = 109,
       TP_MARKETBUY = 110, TP_GUARDFIGHT = 111, TP_LOSSFIGHT = 112, TP_CAPTURE = 113, TP_AICAPTURE = 114,
       TP_DAMAGED = 115, TP_OPINION = 116, TP_STAYED = 117, TP_BOMBFIGHT = 118,
       TP_CANNON = 119, TP_LEVELUP = 120, TP_GRAVEMOVE = 121, TP_RAISE = 122,
       TP_ROUTE = 123, TP_SERMON = 124, TP_PREACHED = 125, TP_MISSION = 126, TP_MISSIONEND = 127,
       TP_SLOTS = 128, TP_HOSTAGE = 129, TP_BLAZE = 130, TP_KIDNAPSTART = 131, TP_ESCAPE = 132,
       TP_EXTINGUISH = 133, TP_SKILLS = 134 };

/* whether the test setups (pcmd.h pcmd_Test*) apply: a game flag, the host's command line's TESTSETUP, which the
   session hands to every machine with its net player (cm.c CMSYS_NET_PLAYER), so that every machine applies or
   refuses a setup alike */
extern int tp_SetupsOn;

/* the yearly history's text commands a test setup runs (hst.c hst_CommandCallbacks' indexes): BELAGERUNG_START
   (ai_CommandSiegeStart), GLAUBENSWECHSEL (ai_CommandFaithChange), GILDENSITZE_BRACH (ai_CommandBreakGuildSeats),
   SPENDE_ANSEHEN (ai_CommandViewDonation), BETEILIGUNG (ai_CommandParticipation), FERNHANDEL_RAUBRITTER
   (ai_CommandRemoteTradeRaider), PEST (ai_CommandPlague) and AUFSTAND (ai_CommandUprising) */
#define HST_SIEGE_START 1
#define HST_FAITH_CHANGE 15
#define HST_BREAK_GUILD_SEATS 17
#define HST_DONATION 22
#define HST_PARTICIPATION 23
#define HST_REMOTE_TRADE_RAIDER 21
#define HST_PLAGUE 25
#define HST_UPRISING 2
/* the test setup's run of the history text command (HST_*) on every machine, in the events' region: the events of
   the shared kinds it makes apply in place, as their messages do there (include/aishared.h) */
void tp_RunHistory(int command);

/* reads the script file (TESTPLAYER=<file>, from the command line by main.c) */
void tp_Configure(const char *file);
/* the game clock moved on a minute (cm_ExTime): issues the steps due, up to the first that runs at a frame */
void tp_Minute(void);
/* a frame of the game screen with no window open (sv_RunFrame, where a click on the panel opens one): issues the
   steps due, those that run a dialog's code (testplay_AtFrame) among them, as a click would */
void tp_Frame(void);
/* 1 while the test player has a step due that runs at a frame, runs a dialog's code or shows a building (VISIT): the
   view chaos keeps the screen as it is for it (viewchaos.h), and a cutscene owed here waits (cmscene.c
   cm_RunOwedParties) */
int tp_WantsScreen(void);
/* 1 while the test player runs a dialog's code, which ends by itself (sv.c sv_CloseViews leaves it to its end) */
int tp_RunsDialog(void);
/* 1 when the test player clicks a cutscene shown for presentation alone away at its first wait, as its player may
   (cmscene.c cm_RunOwedParties): its script keeps its times, which the cutscene's real time would push back */
int tp_ClicksCutscene(void);
/* 1 while the test player runs a dialog's code: it clicks a message box the dialog shows away (sv.c sv_MessageBox),
   which netsim's window takes no click for */
int tp_ClicksBox(void);
/* the game's ticks the test player waits before it answers a death's question (DEATH's second argument), whether
   it plays on and the heir it picks in the family tree (by its third), -1 none */
unsigned tp_AnswerDelay(void);
int tp_DeathRevives(void);
int tp_DeathHeir(void);
/* what the test player bids above an auction round's price (BID), 0: it passes */
int tp_AuctionRaise(void);
/* the choice the test player makes at the end of its mission (MISSIONEND's, once): a mission type, 0 none, 0xff
   quit (mission.h AI_MISSION_CHOICE_*); -1: none, the player chooses in the dialogs */
int tp_MissionChoice(void);
/* the choice the test player makes in the capture of the building id in a fight's end dialog (CAPTURE's third
   argument), 0 none */
int tp_CaptureChoice(int building);

/* src/zig/testplay_c.zig */
int testplay_Load(const char *text, unsigned int len, unsigned int *bad, unsigned int *firstBad);
int testplay_Next(unsigned int time, TPSTEP *out);
int testplay_Format(const TPSTEP *step, char *buf, unsigned int size);
int testplay_AtFrame(int cmd);
unsigned int testplay_TimeKey(int year, int hour, int minute);

#endif
