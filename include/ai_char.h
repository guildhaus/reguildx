/* ai.h's character record (ai_Chars) for the units that read characters without the
   rest of ai.h (he.c): types only. ai.h includes it. */
#ifndef AI_CHAR_H
#define AI_CHAR_H
#include "ai_bld.h"   /* AIBLD */
#include "ai_types.h" /* HEEVENT */

/* a site to build on, the town scene's build site object's place and angles taken when the decide picks it
   (ai_CanBuildType, ai_PickBuildSite) */
typedef struct AISITE {
  D3VECTOR4 pos; /* ai_ObjectPosition */
  float rot[3];  /* ai_ObjectAngle: [1] the turn */
} AISITE;

/* what an eval and a decide callback fill (am.h), the request a decide sends down to the sub-actions
   (ai_ChooseSubAction) included: ai_ChooseAction hands the chosen action's two to ai_ExecuteAction in the same call,
   which takes the leaf's arguments from them (AILEAF), so no record keeps them */
typedef struct AIARG {
  unsigned char kind;
  int ref;      /* what the kind refers to: a building id, an item, a character's netId (kind 7) */
  unsigned int arg; /* a second value of the kind: a count (kind 7 at 0x4a8ad0: 1..5), -1 = none */
  int ref2;     /* a second reference: a character's netId (the helper at 0x4ab3e0, the sender msg.fromId) */
  int arg2;     /* a third value of the kind, passed on in the action's message (msg.arg[3] at 0x48ff40): a count
                   (0x4a9030: graves), a step */
  float fvalue; /* a float value of the kind: the share 0..1 of a money amount to use (0x4a.. callbacks scale by it),
                   a weight factor, a count */
  AISITE site;  /* kind 0xc: the site to build on (the original's D3OBJECT * in ref) */
} AIARG;

/* The leaf actions' arguments for their execute callbacks (AIACT.exec), one variant per leaf (AICHAR.action), which
   ai_ExecuteAction takes from the pair the decides filled (amr_b.c ai_TakeLeafArgs). Scratch, as the pair. Ids:
   an object's objId, a building's id and a character's netId, which share one space (ai_Ids). A form 0 (AI_FORM_NONE)
   is a pair the execute takes nothing from: it returns 0. */
#define AI_FORM_NONE 0

/* 0x04, 0x05: the skill trained */
typedef struct AILEAFSKILL {
  int skill;
  int price; /* action points */
} AILEAFSKILL;

/* 0x0a: the office applied for */
typedef struct AILEAFOFFICE {
  unsigned char form; /* AI_FORM_OFFICE */
  int office;         /* amt_ApplyForOffice's kind */
} AILEAFOFFICE;
#define AI_FORM_OFFICE 1

/* 0x0b, 0x0c, 0x0e: a good bought from the market, at its price or (0x0b) paid by a treasury */
typedef struct AILEAFGOODS {
  unsigned char form;   /* AI_GOODS_* */
  unsigned char toKind; /* 0x0b: what gets it, AI_GOODS_TO_* */
  int to;               /* 0x0b, 0x0e: who gets it (0x0e: a building) */
  int item;             /* the good's prototype */
  unsigned int count;
  int seller;   /* 0x0c: the market's */
  int treasury; /* AI_GOODS_TREASURY: the object that pays */
} AILEAFGOODS;
#define AI_GOODS_BUY 1
#define AI_GOODS_TREASURY 2
#define AI_GOODS_TO_OBJ 1
#define AI_GOODS_TO_BLD 4
#define AI_GOODS_TO_CHAR 7

/* 0x0f: a building's repair */
typedef struct AILEAFREPAIR {
  int bld;
  int points;
  float cost; /* money */
  int payer;
} AILEAFREPAIR;

/* 0x10: a building on sale bought */
typedef struct AILEAFBUYBLD {
  unsigned char form; /* AI_FORM_BUYBLD */
  int bld;
} AILEAFBUYBLD;
#define AI_FORM_BUYBLD 1

/* 0x11, 0x13, 0x2e, 0x2f, 0x31, 0x34, 0x39, 0x3c, 0x40, 0x43: a building built, upgraded or bought on offer; 0x39 also
   a guild hall's credit */
typedef struct AILEAFBUILD {
  unsigned char form; /* AI_BUILD_* */
  int type;           /* the type built or upgraded to */
  int bld;            /* upgraded or bought */
  int sale;           /* AI_BUILD_OFFERED: the sale's event */
  AISITE site;        /* AI_BUILD_NEW */
  int payer;          /* 0x39: the object that pays (upgrade) or is paid out (credit) */
  unsigned int amount; /* AI_BUILD_CREDIT: money */
  int job;            /* 0x34: the job taken with the building */
  int slot;           /* 0x2f: the weight raised once done */
} AILEAFBUILD;
#define AI_BUILD_UPGRADE 1
#define AI_BUILD_NEW 2
#define AI_BUILD_OFFERED 3
#define AI_BUILD_CREDIT 4

/* 0x17, 0x18, 0x25: a deed against a building (0x17) or a character */
typedef struct AILEAFDEED {
  unsigned char form; /* AI_FORM_DEED */
  int target;
  int cost;     /* money */
  float weight; /* 0x17, 0x18: the factor of the action's weights */
} AILEAFDEED;
#define AI_FORM_DEED 1

/* 0x09: a bribe */
typedef struct AILEAFBRIBE {
  unsigned char form; /* AI_FORM_BRIBE */
  int target;
  unsigned int money;
  int points; /* the relation's, before the office's factor */
} AILEAFBRIBE;
#define AI_FORM_BRIBE 1

/* 0x1b..0x24, 0x48: an item of the inventory used, or (0x48) one bought */
typedef struct AILEAFUSE {
  unsigned char form; /* 0x48: AI_USE_* */
  int item;           /* the good's prototype */
  int target;
  unsigned int targetArg;
  int parent;  /* 0x23, 0x24: the action whose weights the use takes */
  int domizil; /* AI_USE_STORE: the residence whose store gets it */
} AILEAFUSE;
#define AI_USE_ITEM 1
#define AI_USE_BUY 2
#define AI_USE_STORE 3

/* 0x26: an indulgence bought with money or action points */
typedef struct AILEAFINDULGENCE {
  unsigned char form; /* AI_INDULGENCE_* */
  int church;
  int amount;
  float crimes; /* how many are forgiven; the factor of the action's weights */
} AILEAFINDULGENCE;
#define AI_INDULGENCE_MONEY 1
#define AI_INDULGENCE_AP 2

/* 0x27, 0x2b..0x2d: an order (ord_DispatchOrder) */
typedef struct AILEAFORDER {
  unsigned char form; /* AI_FORM_ORDER */
  int order;
  unsigned int kind; /* ORDMSG.kind, 3 or 4 */
  int law;           /* order 0x2b */
  int target;
  unsigned int targetArg;
} AILEAFORDER;
#define AI_FORM_ORDER 1

/* 0x28..0x2a: a deed against a character */
typedef struct AILEAFCHAR {
  unsigned char form; /* AI_FORM_CHAR */
  int target;
  unsigned int second; /* 0x2a: whom the denunciation goes to */
} AILEAFCHAR;
#define AI_FORM_CHAR 1

/* 0x32: the dark corner */
typedef struct AILEAFDARK {
  unsigned char form; /* AI_DARK_* */
  int tavern;         /* AI_DARK_ROB */
  int workroom;       /* AI_DARK_ROB: an object */
  int evidence;       /* AI_DARK_EVIDENCE */
  int price;
  int shop;
} AILEAFDARK;
#define AI_DARK_ROB 1
#define AI_DARK_EVIDENCE 2
#define AI_DARK_LOOK 3

/* 0x33: a credit taken */
typedef struct AILEAFCREDIT {
  unsigned char form; /* AI_FORM_CREDIT */
  int lender;         /* the bank */
  unsigned int own;   /* the building whose budget gets it */
  int amount;
  unsigned int term;
  int interest;
} AILEAFCREDIT;
#define AI_FORM_CREDIT 1

/* 0x35: the regulars' table */
typedef struct AILEAFTABLE {
  unsigned int op; /* 'join', 'leav', 'noop' */
  int bld;
} AILEAFTABLE;

/* 0x36..0x38: a mayor's request (G8REQ) */
typedef struct AILEAFMAYOR {
  unsigned char form; /* AI_FORM_MAYOR */
  int kind;
  int a;
  int b;
} AILEAFMAYOR;
#define AI_FORM_MAYOR 1

/* 0x3a, 0x3b: a child offered an apprenticeship or a study */
typedef struct AILEAFCHILD {
  unsigned char form; /* AI_FORM_CHILD */
  int child;
  int subject; /* 0x3a: the building class */
  int level;   /* 0x3b */
  int price;
} AILEAFCHILD;
#define AI_FORM_CHILD 1

/* 0x3d: a graveyard owner's deed by its way 0..3 */
typedef struct AILEAFGRAVEYARD {
  int way;
  int yard;
  union {
    struct {
      int victim;
      int partner;
      unsigned int place; /* a building */
      int level;
    } haunt; /* ways 0, 2 */
    struct {
      int factor1;
      unsigned int factor2;
      int place;
    } meeting; /* way 1 */
    struct {
      int target;
    } pact; /* way 3 */
  } u;
} AILEAFGRAVEYARD;

/* 0x3e: a grave reserved or moved */
typedef struct AILEAFGRAVE {
  int form; /* AI_GRAVE_* */
  int yard;
  int size;
  unsigned int price;
  int current;  /* AI_GRAVE_MOVE: the size held */
  int entry;    /* AI_GRAVE_MOVE */
} AILEAFGRAVE;
#define AI_GRAVE_RESERVE 4
#define AI_GRAVE_MOVE 5

/* 0x41: the secret room used by its way 0..3 */
typedef struct AILEAFSECRET {
  int way;
  int domizil;
  int partner;
  unsigned int ap;
  unsigned int money;
  int step;
} AILEAFSECRET;

/* 0x42: a cannon tower's shot */
typedef struct AILEAFCANNON {
  unsigned char form; /* AI_FORM_CANNON */
  int own;
  int target;
} AILEAFCANNON;
#define AI_FORM_CANNON 1

/* 0x44: a blood feud with up to four helpers */
typedef struct AILEAFFEUD {
  int victim;
  int helpers[4];
  int ap;
} AILEAFFEUD;

/* 0x45: a curse */
typedef struct AILEAFCURSE {
  int victim;
  int strength;
  int money;
} AILEAFCURSE;

/* 0x46: a theater play */
typedef struct AILEAFTHEATER {
  int bld;
  int roll;
  int ap;
} AILEAFTHEATER;

/* 0x47: a homage */
typedef struct AILEAFHOMAGE {
  int target;
  int ap;
} AILEAFHOMAGE;

typedef union AILEAF {
  AILEAFSKILL skill;
  AILEAFOFFICE office;
  AILEAFGOODS goods;
  AILEAFREPAIR repair;
  AILEAFBUYBLD buyBld;
  AILEAFBUILD build;
  AILEAFDEED deed;
  AILEAFBRIBE bribe;
  AILEAFUSE use;
  AILEAFINDULGENCE indulgence;
  AILEAFORDER order;
  AILEAFCHAR character;
  AILEAFDARK dark;
  AILEAFCREDIT credit;
  AILEAFTABLE table;
  AILEAFMAYOR mayor;
  AILEAFCHILD child;
  AILEAFGRAVEYARD graveyard;
  AILEAFGRAVE grave;
  AILEAFSECRET secret;
  AILEAFCANNON cannon;
  AILEAFFEUD feud;
  AILEAFCURSE curse;
  AILEAFTHEATER theater;
  AILEAFHOMAGE homage;
} AILEAF;

/* the player records (gm_PlayerRecords) and how a dynasty head's AICHAR.familyId names its own: AI_PLAYER_RECORD set,
   the record's index in the bits AI_PLAYER_RECORD_SLOT (f3gmt.c gm_CreateCharacter, gm_PlayerRecord) */
#define AI_PLAYER_RECORDS 16
#define AI_PLAYER_RECORD 0x8000
#define AI_PLAYER_RECORD_SLOT 0xf

/* AICHAR.kind, what a character is (gm_CreateCharacter). 5 / 6 are the dynasty heads with a player record; the
   creation kinds marked "becomes" are only passed to the creators */
#define AICHAR_WORKER 0     /* a plain worker or inhabitant: a building's staff kind, no job */
#define AICHAR_FOREMAN 1    /* an employee who runs a building's job for its owner (hired with a staff kind and job) */
#define AICHAR_MASTER 2     /* a computer-run business owner (hired with a job, then given the building) */
#define AICHAR_CITIZEN 3    /* a citizen without a business: holds or seeks offices, paid wages, never buys or builds */
#define AICHAR_FOUNDER 4    /* a computer-run entrepreneur: founds the businesses the town lacks (he_SpawnFounders); also
                               an heir who takes over a dead owner's buildings. Ranked with the players */
#define AICHAR_COMPUTER 5  /* a computer player */
/* a human player, the same on every machine: the named character a machine's message created. Which machine's it
   is, is each machine's own (ai_IsLocalPlayer); the original told it by the kind, 6 its own machine's and 7 another's,
   and an older save holds 7 (ls.c ls_ReadCharacters reads it as 6) */
#define AICHAR_HUMAN 6
#define AICHAR_CHILD 8     /* a child born to a couple; AICHAR_CITIZEN when grown up without its parents */
#define AICHAR_GAMBLER 10   /* a stand-in of the games of chance (the bank made at the start, the poker opponents, the dice duel's
                              computer side); never hurt (gm_AddHealth) */
#define AICHAR_FIRST_SPECIAL 10 /* the kinds below it live a normal day (gm_DailyCharacters); the town's staff from it on */
#define AICHAR_GUARD 0xb   /* the eight town guards (ai_KindBChars), armed with a dagger at the start */
#define AICHAR_JUDGE 0xc   /* the two judges, Catholic and Protestant (ai_JudgeCatholic / ai_JudgeProtestant) */
#define AICHAR_SPAWNED 0xd  /* an event's extra (message 0x49, cm_ExSpawnCharacter): every spawn kind becomes it */
#define AICHAR_SPAWN_CARRIER 0xe /* spawn kind of an event's carrier ("PEST", "DunkleEcke") */
#define AICHAR_DEAD 0xf     /* dead, the record kept (gm_KillSpieler); its slot is reused when no other is free */
#define AICHAR_NEW_AVATAR 0x10     /* from a free avatar record (gv_AllocAvatar); becomes AICHAR_CITIZEN */
#define AICHAR_SPAWN_SPY 0x11 /* spawn kind of a spy or thug ("SPIONAGE", "PRUEGEL"): the spy heads */
#define AICHAR_NEW_APPLICANT 0x13  /* an office applicant (amt_InitApplicant); becomes AICHAR_CITIZEN */
#define AICHAR_UNDEAD 0x14 /* a dead person raised from a grave (gv_RaiseDead), decays daily */
#define AICHAR_NEW_HISTEVENT 0x15  /* the character of a historical event (hmt_Create); becomes AICHAR_CITIZEN */
#define AICHAR_NEW_HISTPERSON 0x16 /* a historical person (hmt_Create); becomes AICHAR_CITIZEN */
/* offices (AICHAR.officeKind; the AI's "Buergermeister" / "Baumeister" callbacks, amr_b.c) */
#define AI_OFFICE_BUILDER 0xa
#define AI_OFFICE_MAYOR 0xf

/* the coats of arms a dynasty bears (AICHAR.crestPicture): pictures AI_CREST_PICTURE .. + AI_CRESTS - 1 */
#define AI_CREST_PICTURE 0x59a
#define AI_CRESTS 8

/* the most action points a character holds (AICHAR.actionPoints; cm_ExApDelta keeps it in 0 .. this) */
#define AI_ACTION_POINTS_MAX 0x32

/* the title levels (AICHAR.titleLevel): gv_CheckRankUp raises a character no higher than AI_LEVEL_LAST, the title
   ceremony's highest (he_RunTitleCeremony) */
#define AI_LEVEL_FIRST 1
#define AI_LEVEL_LAST 9
#define AI_LEVEL_CITIZEN 2 /* the citizenship's (ai_CitizenRightWindow), the least the office application takes */

/* AICHAR.ailments: the diseases' fields, from the disease 2's at bit 4 (gm_CatchMinorDisease), any of which makes the
   character sick for the medicus (ord_MedicusOrder); the disease 2's least severity, its field's unit */
#define AI_AILMENTS_DISEASES 0xfffffff0u
#define AI_AILMENT_DISEASE2 0x10

/* AICHAR.roundDeeds: what a character did this round, each at most once a round; main_BeginPlayerRound clears the
   word at every round start */
#define AI_DEED_STAFF_CHECKED 1        /* a master looked for free thieves / staff (ai_CheckFreeThieves) */
#define AI_DEED_MASTER_DONE 2          /* a master's buy or step is done (ai_BuySlots, ai_CalcMeisterBank) */
#define AI_DEED_DEPOSITS_ORDERED 4     /* a mine's or quarry's master looked for new deposits
                                          (ai_EvaluateProductionCategory2) */
#define AI_DEED_HIRED 8                /* an applicant already taken (gm_FindApplicant; the port's: within cm_ExHire) */
#define AI_DEED_SENT_HOME 0x10         /* sent home this evening (he_RunRoutine) */
#define AI_DEED_SENT_TO_WORK 0x20      /* sent to work this morning (he_RunRoutine; he_StepWalk holds one by clearing
                                          it) */
#define AI_DEED_GIFT_GIVEN 0x40        /* gave a child a gift (ai_GiftWindow); the child's menu offers none then */
#define AI_DEED_MEDICUS 0x80           /* paid the medicus (ai_MedicusHandler, ord_MedicusOrder) */
#define AI_DEED_BUILT 0x100            /* built a building (ai_ExecBuildBuilding; ai_DecideBuildBusiness) */
#define AI_DEED_STAMMTISCH 0x200       /* made a regulars' table decision (ai_ExecuteStammtisch) */
#define AI_DEED_EXPEL_USED 0x400       /* the office's worker expulsion used (ai_ExpelWorkerWindow) */
#define AI_DEED_HEARING_USED 0x800     /* the office's hearing used (ai_HearingWindow) */
#define AI_DEED_LAW1_USED 0x1000       /* the office's first law change used (ord_LawOrder) */
#define AI_DEED_LAW2_USED 0x2000       /* the office's second law change used (ord_LawOrder2) */
#define AI_DEED_DISMISS_USED 0x4000    /* the office's dismissal used (ai_DismissOfficeAsk) */
#define AI_DEED_EMBEZZLE_USED 0x8000   /* the office's misappropriation used (ai_MisappropriationWindow) */
#define AI_DEED_MAYOR_PRICE 0x10000    /* the mayor's price power used (amt_ExecutePriceMessage) */
#define AI_DEED_MAYOR_SHARE 0x20000    /* the mayor's share power used (amt_ExecuteShareMessage) */
#define AI_DEED_MAYOR_POWER 0x40000    /* the mayor's third power used (amt_ExecuteMayorPowerMessage) */
#define AI_DEED_BLOODFEUD_USED 0x80000 /* called a blood feud (ai_ExecBlutrache, ai_BloodRevengeWindow) */
#define AI_DEED_CURSE_USED 0x100000    /* cursed somebody (ai_ExecVerfluchen, ai_CurseWindow) */
#define AI_DEED_HOMAGE_USED 0x200000   /* paid homage (ai_ExecEhrerbietung, ai_HomageWindow) */
#define AI_DEED_CHAT_HELD 0x400000     /* held a chat at the tailor's (ai_TailorChatWindow) */
#define AI_DEED_DISMISSAL_USED 0x800000 /* had an office holder dismissed (ai_DismissalHandler) */
#define AI_DEED_INTERROGATED 0x1000000 /* held an interrogation (ai_Interrogate) */
#define AI_DEED_DISTRUST 0x2000000     /* costs a candidate 0.2 trust (ai_UseGoodDistrust; aip.c) */
#define AI_DEED_DARK_CORNER 0x4000000  /* bought the dark corner (ai_ExecuteDarkCorner) */
#define AI_DEED_ALCHEMY_USED 0x8000000 /* used the alchemy items (ai_ExecUseAlchemyItems) */

/* AICHAR.standing: the character's lasting states, which outlive the round */
#define AI_STANDING_BLACKMAILER 1      /* runs a blackmail (he_AllocBlackmail, its blackmailer) */
#define AI_STANDING_BLACKMAILED 2      /* is blackmailed (he_AllocBlackmail, its victim) */
#define AI_STANDING_QUARREL 4          /* in a quarrel: insulted / challenged to a duel (he_AllocInsult) */
#define AI_STANDING_CITIZENSHIP_DUE 8  /* the next rank needs the citizenship (gv_CheckRankUp, ai_DecideCitizenship) */
#define AI_STANDING_STUDY_OFFERED 0x10 /* a child with a study offered (ai_ExecuteStudy, ai_UniversityWindow) */
#define AI_STANDING_BARD_SONG 0x20     /* heard the bard's song (hmt_ApplyRecord; he_RunBard clears it) */
#define AI_STANDING_COURTING 0x40      /* in a courtship (he_RunCourtship; the wedding clears it) */
/* has a keeper (he_StartLover / he_RunLover); also set on starting anew (gm_ForfeitEstate). Message 0x19 may not set
   it on a character that has it (cm_CheckSetField) */
#define AI_STANDING_KEPT 0x80
#define AI_STANDING_FOUGHT 0x100       /* fought (cm_Attack, cm_RunCutOrders; cm_FightWeaponLoss clears it) */
#define AI_STANDING_WALKING 0x200      /* on a walk through town (he_FillWalkSlot / he_StepWalkSlot) */
#define AI_STANDING_TITLE_TOLD 0x400   /* told that the title period is served (he_RunTitleDue) */
#define AI_STANDING_DEATH_PACT 0x800   /* bought the pact with death, an insurance ("Pakt mit dem Tod",
                                          he_PlunderTakePrice): saved from death once (gm_DailyCharacterStep; a
                                          human: cm_RunDeath) */
#define AI_STANDING_PACT_USED 0x1000   /* the pact saved it: from then on its vitality wastes away daily
                                          (gm_DailyCharacterStep) */
#define AI_STANDING_ALCHEMIST 0x2000   /* an alchemist (ahm_CreateAlchemist; ahm_HasRecord) */
#define AI_STANDING_DRAIN_AP3 0x4000   /* loses 3 action points at the next round start (ai_UseGoodDrainActionPoints) */
#define AI_STANDING_DRAIN_AP8 0x8000   /* the same of ai_UseGoodDrainActionPoints8 */
#define AI_STANDING_PROMOTION 0x10000  /* a promotion event runs (he_AllocPromotion / he_RunPromotion); the person
                                          tooltip names no activity then (sv.c) */

/* AICHAR.elections: the side offices 0x23 .. 0x27 and the yearly elections to the first three. May stand in the
   election for the office kind 0x23 / 0x24 / 0x25 (hmt_ElectionGroupBits): holding the office 0x0f / 0x15 / 0x1b sets
   it (amt.c), as do the start's office holders and the citizens hmt.c adds */
#define AI_ELECT_ELECTABLE23 1
#define AI_ELECT_ELECTABLE24 2
#define AI_ELECT_ELECTABLE25 4
#define AI_ELECT_OFFICE23 8          /* holds the side office 0x23 (amt_ExecuteOfficeMessage; +0.5 on skill 3) */
#define AI_ELECT_OFFICE24 0x10       /* holds the side office 0x24 (+0.5 on skill 4) */
#define AI_ELECT_OFFICE25 0x20       /* holds the side office 0x25 (+0.5 on skill 2) */
#define AI_ELECT_HISTEVENT 0x40      /* the historical event character, the side office 0x26 (hmt_Create) */
#define AI_ELECT_HISTPERSON 0x80     /* the historical person character, the side office 0x27 (hmt_Create) */
/* one of the four the yearly election picked for the office kind 0x23 / 0x24 / 0x25 (hmt_ElectionOfficeBits);
   cleared at every character when the office is filled (amt.c) */
#define AI_ELECT_CANDIDATE23 0x100
#define AI_ELECT_CANDIDATE24 0x200
#define AI_ELECT_CANDIDATE25 0x400
#define AI_ELECT_OFFICES (AI_ELECT_OFFICE23 | AI_ELECT_OFFICE24 | AI_ELECT_OFFICE25)
#define AI_ELECT_SIDE_OFFICES (AI_ELECT_OFFICES | AI_ELECT_HISTEVENT | AI_ELECT_HISTPERSON)
/* a character of the history (hmt_Create), which the original's gate 0x47e7f0 left out */
#define AI_IS_HISTORY_CHAR(c) (((c)->elections & (AI_ELECT_HISTEVENT | AI_ELECT_HISTPERSON)) != 0)

/* AICHAR.aiConduct: ai_RollCharFlags draws 2 / 4 / 8 every day for the citizens (kind 3): a citizen without the bit
   leaves the actions it gates alone */
#define AI_CONDUCT_MAY_FOUL 2          /* the bribe, sabotage, beat-up and the training of skill 2 */
#define AI_CONDUCT_MAY_DEFAME 4        /* the threat, pamphlets, denunciation and the training of skill 4 */
#define AI_CONDUCT_MAY_TRAIN3 8        /* the training of skill 3 */
#define AI_CONDUCT_PAMPHLETS 0x100     /* spread pamphlets (ai_ExecutePamphlets): ai_DecidePamphlets 1 in 4 */
#define AI_CONDUCT_DENOUNCED 0x200     /* denounced somebody (ai_ExecuteDenounce): ai_DecideDenounce 1 in 8 */
#define AI_CONDUCT_BRIBED 0x400        /* bribed somebody (ai_ExecuteBribe): ai_DecideBribe 1 in 8 */

/* AICHAR.skills: the talents 0 .. 252 in the order of their names (TXT_TALENTE + skill) */
#define AI_SKILL_NEGOTIATION 0 /* "Verhandeln": price advantages in trade (gm_NegotiationFactor) */
#define AI_SKILL_CRAFT 1       /* "Handwerkskunst": leading the workers of a business */
#define AI_SKILL_STEALTH 2     /* "Bei Nacht und Nebel": theft, espionage, sabotage */
#define AI_SKILL_COMBAT 3      /* "Kampf": raids, beatings, the hit chance in fights */
#define AI_SKILL_RHETORIC 4    /* "Rhetorik": sessions, court, pamphlets */
#define AI_SKILLS 5

#define AI_SIDE_NONE 0u /* AICHAR.sideId of no side */

typedef struct AICHAR { /* 0x21c bytes, ai_Chars[768] */
  unsigned short id;    /* 0x000 */
  unsigned char kind;   /* 0x002, AICHAR_* */
  char pad003;
  unsigned int netId; /* 0x004 */
  unsigned char
      lifeState; /* 0x008, 100 alive, 0 dead (gm_KillSpieler); in a fight 4 stunned by the poison dagger, counted
                    down to 1, then 100 again (cm_PoisonStep). How healthy it is: gm_CharacterHealth */
  unsigned char
      sex; /* 0x009, 0 / non-0 (reasoned: 0x4a8ad0 asks the partner search for flags 0xf00502 / 0xf00501 by it, the other sex) */
  unsigned short
      age; /* 0x00a, the age in years (gm_CharAge; children above 11, below 40; 0x4fc7a0 projects
              the age at death from it); 0x10 for a raised dead person (gv_RaiseDead) */
  unsigned char
      faith; /* 0x00c, the faith, 0 / 1: the person tooltip names it (text 0x486 + it,
                ai_OpenCharTooltip), the baptism window sets it to 1 - it (text 0x197a + it),
                the church donation reaches the characters of the owner's faith (lc.c) */
  unsigned char titleLevel; /* 0x00d, AI_LEVEL_FIRST .. AI_LEVEL_LAST: the rank gv_CheckRankUp and the title ceremony
                               raise (he_RunTitleCeremony); a grave keeps it (GVGRAVE.titleLevel) */
  char pad00e[2];
  /* the life model (gm_CharacterHealth): a child's vitality runs from birthVitality at birth to vitality at adultAge;
     from then on vitality falls by v = v - loss + loss / v a year (gm_AgeCharacter from adultVitality, the daily step
     gm_DailyCharacterStep); the health is the vitality plus healthOffset, the character dies when it is used up */
  float birthVitality; /* 0x010, vitality * 0.33 plus a random share at creation (gm_CreateCharacter) */
  float vitalityLoss;  /* 0x014, the yearly loss, 30 .. 37 at creation, inherited in part; a raised dead person's daily
                          loss (gv_DecayRaisedDead) */
  float adultVitality; /* 0x018, the vitality at adultAge, 1000 at creation: gm_AgeCharacter ages from it */
  float vitality;      /* 0x01c, 1000 at creation; 100 when the pact with death revives the character */
  float adultAge;      /* 0x020, 12 at creation: a child below it (gm_IsUnderAge, the parents' and applicants' tests) */
  int healthOffset;    /* 0x024, the hurt and healing on top of the vitality: hits and poisons subtract
                          (cm_FighterAct, cm_PoisonStep, gm_AddHealth), the medicus heals half, ai.c's character
                          pass lets it fade toward 0 */
  short deathYear;     /* 0x028, the year of the death (gm_KillSpieler; gm_BirthDate counts back from it) */
  char pad02a[2];
  unsigned int
      ailments; /* 0x02c, the ailment counters, 0 at creation: the fields at bits 0, 4, 8, 12, 14, 17,
                   20, 23, 25 (4, 4, 4, 2, 3, 3, 3, 2, 4 bits), the daily step 0x4fbe90 halves each,
                   the diseases 2 .. 9 sit in the field pairs (f3gm.c gm_CatchDisease) */
  char first
      [0x10]; /* 0x030, the first name (gv: copied to the grave, GVGRAVE.first); its first four bytes
                 read as one number (*(unsigned int *)first) are gm_BirthDate's seed for the birthday */
  char family[0x10]; /* 0x040, the family name (GVGRAVE.family) */
  unsigned short familyId; /* 0x050, the dynasty: a running number (ai_Ids.nextFamilyId), a child's from its parent,
                              a spouse's from the wedding; a dynasty head with a player record has AI_PLAYER_RECORD
                              and the record's index; a family grave is its (GVENTRY.familyId, gv_BuryCharacter) */
  char pad052[2];
  int crestPicture; /* 0x054, the dynasty's coat of arms, AI_CREST_PICTURE + 0 .. AI_CRESTS - 1 (the save keeps it
                       less AI_CREST_PICTURE); its low byte picks a cart's texture set ('g' + it,
                       ls_ReadSceneRecords) */
  unsigned char
      generation; /* 0x058, 1 for a character created without parents, else the parent's + 1
                     (gm_CreateCharacter; reasoned guess: the generation); 0 at creation by hmt_Create */
  char pad059[3];
  int relatives
      [8]; /* 0x05c, the netIds of the character's relatives (gm_KillSpieler clears
              them when one dies, ai_DecideUseDynastyObject walks [3..7]): [0] the husband / wife (the
              start couple point at each other; never picked as a partner, ai_DecideOfficePartner),
              [1] / [2] the parents (the player gets the start couple), [3] a child (the start couple
              get the player) */
  float
      pregnancy; /* 0x07c, above 1.0 the mother gives birth (gm_PartnerStep), set from the birth
                    chance, reset below 0 after the birth; set to 1.1 for the partner of sex 1 when
                    a courtship ends in the party (he.c 0x544840, a float delta of 1.1 - it) */
  unsigned char skills[AI_SKILLS]; /* 0x080, AI_SKILL_* (gv: copied to the grave, GVGRAVE.traits) */
  char pad085[3];
  AIDESIRE desires[AI_DESIRES]; /* 0x088 */
  unsigned char currentDesire;  /* 0x130, the desire the AI follows (ai_GrowDesires picks the strongest) */
  unsigned char prevAction; /* 0x131, the previous action */
  unsigned char action;     /* 0x132, the current action */
  char pad133;
  unsigned int sideId; /* 0x134, of a fighter record (cm_FightersTbl): the leader of its side, cm_FightAttacker or
                          cm_FightDefender (cm_SetupFightScene 0x4d0fa0), by cm_SideId; the original held the leader's
                          pointer in place of the workplace's */
  char pad138[0x2c]; /* 0x138, the rest of the original's two AIARG of the current action */
  unsigned char professionTitle; /* 0x164, the profession's title 0 .. 0x5e (TXT_BERUFE_MAENNLICH + it;
                                    gm_TitleGroup gives its group of six), 0 "Kein Meistergrad" */
  unsigned char staffKind; /* 0x165, the kind of a worker (TXT_PERSONAL_MAENNLICH + it), as AIBLDPROTO.journeymanKind /
                              apprenticeKind name the ones a building hires; its talents gm_TitleTalents */
  unsigned char
      officeKind; /* 0x166, the kind of the office held, 0 = none (amt.h AMTCHARVIEW.officeKind;
                     amt_KindColumn / amt_GetKind take it) */
  unsigned char
      prevOffice; /* 0x167, the office kind held before the current one (amt.h AMTCHARVIEW.prevOffice) */
  unsigned char
      appliedOffice; /* 0x168, the office kind applied for, 0 = none (amt.h AMTCHARVIEW.appliedOffice) */
  unsigned char
      secondOffice; /* 0x169, the second office kind, the deputy one (amt.h AMTCHARVIEW.secondOffice) */
  char pad16a[2];
  AIBLD_REF workplace; /* 0x16c, the building the character works in or runs (its job's), WORLD_REF_NONE none and a
                          fighter record's */
  AIBLD_REF residence; /* 0x170, where the character lives (the desire WOHNUNG grows without it; the daily step's
                           skill 8, the residence's AP), WORLD_REF_NONE none */
  int jobDays; /* 0x174, the days served in the current job: 0 when hired (cm_ExHire), a job change
                  clears it (gm_SetJob), gm_TitlePeriodServed weighs it against the title period; ai.c 0x487b40 wants it >= 4 with a title
                  (reasoned: rounds in the job) */
  char pad178[4]; /* 0x178, the original's inventory head: ai_CharObjects */
  HEEVENT_REF job; /* 0x17c, the event it works in; WORLD_REF_FREED: its record was freed under him (he.c) */
  unsigned char
      jobKind; /* 0x180, the kind (first byte) of job, refreshed on load */
  char pad181[3];
  char pad184[4]; /* 0x184, the original's scene character: AI_SCENE */
  unsigned char
      selected; /* 0x188, nonzero: the character is in the player's selection (sv_ClearSelection clears it, sv_HandleObjects sets it) */
  char pad189[3];
  int picture; /* 0x18c, the portrait picture of the head record (gm_ChooseHeadIcon; the player's INIT_PLAYER.modelId,
                  main_CreateStartCouple), shared. Windows draw gm_Portrait: the head the body shows when it has one */
  int apPerRoundShown; /* 0x190, the AP per round the round change prints on the player's balance page (text 0x1eff,
                          main.c 0x5384e0) */
  int actionPoints; /* 0x194, 0 .. AI_ACTION_POINTS_MAX (sv_CheckActionPoints, cm_ExApDelta) */
  int goodsBought; /* 0x198, the round's money paid for goods (cm.c 0x4c70b0 adds count * price, unless the goods go
                      into a trading post's store ob_IMPORTLAGER / ob_EXPORTLAGER); the round's balance page shows it
                      (TXT_AR_2_PUNKTE_EINKAUF), gm_EndDayIncomes clears it */
  int earnings; /* 0x19c, the round's money from goods sold (cm.c 0x4c70b0, not from a trading post's store) and the
                   wages main_SettleRound pays; the balance page shows it (TXT_AR_2_PUNKTE_VERKAUF), the income laws
                   of the decisions 9 / 10 / 0xb tax it, gm_EndDayIncomes clears it */
  int kontorOwnDirection; /* 0x1a0, the money of a trading post's trade in its stores' own directions: sales from
                      ob_EXPORTLAGER and purchases into ob_IMPORTLAGER (cm.c 0x4c70b0); the decision 0xc taxes it
                      with kontorOtherDirection (gm_IncomeKind4), missions count both (AI_MISSION_MONEY_TRADE) */
  int kontorOtherDirection; /* 0x1a4, the same the other way: sales from ob_IMPORTLAGER and purchases into
                             ob_EXPORTLAGER; what such trade means in the game is not known */
  int inheritance; /* 0x1a8, the worth inherited: a heir gets the dead's (gm_InheritEstate), a character taking
                      over another its own (gm_TakeOverCharacter); the decision 0xd taxes it once (gm_IncomeKind3) */
  int donated; /* 0x1ac, the money the character gave the church: ai_IndulgenceWindow adds the price
                  (cm_AddFieldValues 0x1ac) and shows it (text 0x1964), gm_DonationRank ranks the characters by it.
                  The original held a fighter copy's ware here (cmfight.c cm_FightWares) */
  unsigned char
      collectionChance; /* 0x1b0, 0 .. 7 at creation: a quarter of it is the chance to give to a church
                           service's collection (gm_TakeChurchCollection) */
  unsigned char
      heldRounds; /* 0x1b1, rounds the character is held: message 0x5b (cm.c 0x4ccb10) adds to it, each
                     round adds 0xff (main.c); nonzero: the AI chooses no new action (ai.c
                     0x47e360), the character takes no office (amt.c), the player's room click
                     does not switch rooms (sv.c); reasoned (a jail term or the like) */
  char pad1b2[2];
  AIWORKSET workSet; /* 0x1b4, the work settings the character took over from its building (AIBLD.workSet;
                        cm_ExHire copies them, main_SettleRound and the master letter window too); prod an item id,
                        which fits 16 bits as the original's field */
  unsigned char
      formation; /* 0x1c4, the fighter's formation type 0 .. 5 (cm.c 0x4d3120 switches on it, 0x4d2e30 rates by it) */
  unsigned char
      weaponWear; /* 0x1c5, the chance in 10 that a fight takes the weapons (cm_FightWeaponLoss): each fight kept
                     adds 1, a loss clears it, the whetstone ob_SCHLEIFSTEIN halves it (ai_UseGoodWhetstone) */
  unsigned short elections; /* 0x1c6, AI_ELECT_* */
  unsigned int roundDeeds;  /* 0x1c8, AI_DEED_* */
  unsigned int standing;    /* 0x1cc, AI_STANDING_* */
  float
      loyalty; /* 0x1d0, 0 .. 1, starts at 0.25 .. 0.75; gm_ShiftLoyalty / gm_TakeChurchCollection move it
                  (reasoned guess: the loyalty) */
  int worthHistory
      [4]; /* 0x1d4, the character's worth (gm_GetWorth) of the last rounds, worth[3] the newest
              (gm_UpdateWorthDesire shifts it); saved and loaded as one block (ls_WriteCharacters) */
  float
      moneyDesireRate; /* 0x1e4, scales the base growth of desire 3 (GELD, money); message 0x1a keeps it in sync */
  unsigned int aiConduct; /* 0x1e8, AI_CONDUCT_* */
  unsigned int
      goodsMask; /* 0x1ec, the classes of the Domizil goods in use (am.h / lc.c goodsMask: ai_UseGood sets them), cleared for every character at the round start (main_BeginPlayerRound) */
  int avatarId;  /* 0x1f0, the avatar record the character came from (gv_AllocAvatar's GVAVATAR.id), 0 none: a
                    newcomer (gm_PopulationStep counts them) */
  char ownName
      [0x18]; /* 0x1f4, the character's own name, empty: the job's name record
                 (gm_CharNameRecord) */
  int partyId; /* 0x20c, the scene party the character belongs to (sv_RunFrame passes it to
                  cm_PartyById) */
  /* the family feud of an office holder or a computer player (ai_StepFeud; the news "Eine Warnung", "Familienfehde",
     "Ein Friedensangebot") */
  int feudRival; /* 0x210, the netId of the rival, -1 none: the character it remembers worst, once its dislike
                    of that one runs deep enough */
  signed char feudStartMemory; /* 0x214, the character's memory of the rival when the feud began: the feud ends
                                  once the memory now outweighs it */
  unsigned char feudStep;   /* 0x215, the feud's step: war past 3, stepped on by the actions at war (ai_ExecuteAction);
                               from feudLength on it cools down, past feudLength + 5 it is over */
  unsigned char feudLength; /* 0x216, from the dislike, clamped by ai_Difficulty */
  unsigned char warActionMask; /* 0x217, actionMask at war: inherited from a parent or drawn by kind and title group
                                  (gm_CreateCharacter) */
  unsigned char actionMask; /* 0x218, the action groups (AIACT.flags) the AI may choose for the character: 1 at peace,
                               warActionMask at war */
  char pad219[3];
} AICHAR;

/* the netId of this machine's player's character, -1 none: Session (main.c). Its creation message (cm.c
   cm_ExCreateNamedCharacter) sets it on the machine that sent it, a load from the player the save names */
extern int ai_LocalHuman;
static inline int ai_IsHuman(const AICHAR *c) { return c->kind == AICHAR_HUMAN; }
/* this machine's human, or a copy of him */
static inline int ai_IsLocalPlayer(const AICHAR *c) { return ai_IsHuman(c) && (int)c->netId == ai_LocalHuman; }
/* another machine's human */
static inline int ai_IsRemoteHuman(const AICHAR *c) { return ai_IsHuman(c) && (int)c->netId != ai_LocalHuman; }

typedef char ai_AssertAICHAR[sizeof(AICHAR) == 0x21c ? 1 : -1];

#endif
