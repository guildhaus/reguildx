/* ai.h's character record (ai_Chars) for the units that read characters without the
   rest of ai.h (he.c): types only. ai.h includes it. */
#ifndef AI_CHAR_H
#define AI_CHAR_H
#include "ai_bld.h"   /* AIBLD */
#include "ai_types.h" /* AIJOB */

typedef struct
    AIARG { /* 0x18 bytes, what a decide callback fills for its execute callback (am.h; AICHAR.arg1 / arg2) */
  unsigned char kind; /* 0x00 */
  char pad01[3];
  union {
    int ref; /* 0x04, what the kind refers to: a building id, an item, a character's netId (kind 7) */
    struct D3OBJECT
        *plot; /* 0x04, kind 0xc: the building site object (ai_PickBuildSite) */
  };
  unsigned int
      arg; /* 0x08, a second value of the kind: a count (kind 7 at 0x4a8ad0: 1..5), -1 = none */
  int ref2; /* 0x0c, a second reference: a character's netId (the helper at 0x4ab3e0, the sender msg.fromId) */
  int arg2; /* 0x10, a third value of the kind, passed on in the action's message (msg.arg[3] at 0x48ff40): a count (0x4a9030: graves), a step */
  float
      fvalue; /* 0x14, a float value of the kind: the share 0..1 of a money amount to use (0x4a.. callbacks scale by it), a weight factor, a count */
} AIARG;

/* the player records (gm_PlayerRecsArr) and how a dynasty head's AICHAR.familyId names its own: AI_PLAYER_RECORD set,
   the record's index in the bits AI_PLAYER_RECORD_SLOT (f3gmt.c gm_CreateCharacter, gm_PlayerRecord) */
#define AI_PLAYER_RECORDS 16
#define AI_PLAYER_RECORD 0x8000
#define AI_PLAYER_RECORD_SLOT 0xf

/* AICHAR.kind, what a character is (gm_CreateCharacter). 5 / 6 / 7 are the dynasty heads with a player record;
   the creation kinds marked "becomes" are only passed to the creators */
#define AICHAR_WORKER 0     /* a plain worker or inhabitant: a building's staff kind, no job */
#define AICHAR_FOREMAN 1    /* an employee who runs a building's job for its owner (hired with a staff kind and job) */
#define AICHAR_MASTER 2     /* a computer-run business owner (hired with a job, then given the building) */
#define AICHAR_CITIZEN 3    /* a citizen without a business: holds or seeks offices, paid wages, never buys or builds */
#define AICHAR_FOUNDER 4    /* a computer-run entrepreneur: founds the businesses the town lacks (he_SpawnFounders); also
                               an heir who takes over a dead owner's buildings. Ranked with the players */
#define AICHAR_COMPUTER 5  /* a computer player */
#define AICHAR_PLAYER 6    /* the player of this machine (the named character its own message created) */
#define AICHAR_NETPLAYER 7 /* another machine's player in a network game */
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
/* a human player's kind (AICHAR_PLAYER or AICHAR_NETPLAYER, tested in that order) */
#define AICHAR_IS_HUMAN(k) ((k) == AICHAR_PLAYER || (k) == AICHAR_NETPLAYER)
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

/* AICHAR.flags1c8 bits; 1, 2 and 0x20 are not named yet. main_BeginPlayerRound clears the round ones
   (all but 0xe0874703) */
#define AI_CHF_STAFF_CHECKED 4     /* a master looked for free thieves / staff this round (ai_CheckFreeThieves) */
#define AI_CHF_MASTER_DONE 8       /* a master's once-a-round buy or step is done (ai_BuySlots, ai_CalcMeisterBank) */
#define AI_CHF_DEPOSITS_ORDERED 0x10 /* a mine's or quarry's master looked for new deposits this round
                                        (ai_EvaluateProductionCategory2) */
#define AI_CHF_MEDICUS 0x40        /* paid the medicus (ai_MedicusHandler, ord_MedicusOrder) */
#define AI_CHF_EXPEL_USED 0x80     /* the office's worker expulsion used (ai_ExpelWorkerWindow) */
#define AI_CHF_BLACKMAILER 0x100   /* runs a blackmail (he_AllocBlackmail, partner1) */
#define AI_CHF_BLACKMAILED 0x200   /* is blackmailed (he_AllocBlackmail, partner2) */
#define AI_CHF_QUARREL 0x400       /* in a quarrel: insulted / challenged to a duel (he_AllocInsult) */
#define AI_CHF_SENT_HOME 0x800     /* sent home this evening (he_RunRoutine) */
#define AI_CHF_SENT_TO_WORK 0x1000 /* sent to work this morning (he_RunRoutine; he_StepWalk holds one by clearing it) */
#define AI_CHF_HIRED 0x2000        /* an applicant already taken (gm_FindApplicant; the port's: within cm_ExHire) */
#define AI_CHF_CITIZENSHIP_DUE 0x4000 /* the next rank needs the citizenship (gv_CheckRankUp, ai_DecideCitizenship) */
#define AI_CHF_HEARING_USED 0x8000    /* the office's hearing used (ai_HearingWindow) */
#define AI_CHF_STUDY_OFFERED 0x10000  /* a child with a study offered (ai_ExecuteStudy, ai_UniversityWindow) */
#define AI_CHF_BARD_SONG 0x20000      /* heard the bard's song (hmt_ApplyRecord; he_RunBard clears it) */
#define AI_CHF_COURTING 0x40000       /* in a courtship (he_RunCourtship; the wedding clears it) */
#define AI_CHF_LAW1_USED 0x80000      /* the office's first law change used (ord_LawOrder) */
#define AI_CHF_LAW2_USED 0x100000     /* the office's second law change used (ord_LawOrder2) */
#define AI_CHF_DISMISS_USED 0x200000  /* the office's dismissal used (ai_DismissOfficeAsk) */
#define AI_CHF_EMBEZZLE_USED 0x400000 /* the office's misappropriation used (ai_MisappropriationWindow) */
#define AI_CHF_KEPT 0x800000          /* has a keeper (he_StartLover / he_RunLover); also set on starting anew */
#define AI_CHF_BUILT 0x1000000        /* built a building (ai_ExecBuildBuilding; ai_DecideBuildBusiness) */
#define AI_CHF_STAMMTISCH 0x2000000   /* made a regulars' table decision (ai_ExecuteStammtisch) */
#define AI_CHF_MAYOR_PRICE 0x4000000  /* the mayor's price power used (amt_ExecutePriceMessage) */
#define AI_CHF_MAYOR_SHARE 0x8000000  /* the mayor's share power used (amt_ExecuteShareMessage) */
#define AI_CHF_MAYOR_POWER 0x10000000 /* the mayor's third power used (amt_ExecuteMayorPowerMessage) */
#define AI_CHF_FOUGHT 0x20000000      /* fought (cm_Attack, cm_RunCutOrders; cm_FightWeaponLoss clears it) */
#define AI_CHF_WALKING 0x40000000     /* on a walk through town (he_FillWalkSlot / he_StepWalkSlot) */
#define AI_CHF_TITLE_TOLD 0x80000000  /* told that the title period is served (he_RunTitleDue) */

/* AICHAR.flags1cc bits; main_BeginPlayerRound clears the round ones (all but 0x3d31ffc7). Nothing sets 0x80000000:
   ai_DecideCannonTower reads it */
#define AI_CHF2_DEATH_PACT 1 /* bought the pact with death, an insurance ("Pakt mit dem Tod", he_PlunderTakePrice):
                                saved from death once (gm_DailyCharacterStep; a human: cm_RunDeath) */
#define AI_CHF2_PACT_USED 2  /* the pact saved it: from then on its vitality wastes away daily
                                (gm_DailyCharacterStep) */
#define AI_CHF2_ALCHEMIST 4             /* an alchemist (ahm_CreateAlchemist; ahm_HasRecord) */
#define AI_CHF2_BLOODFEUD_USED 8        /* called a blood feud (ai_ExecBlutrache, ai_BloodRevengeWindow) */
#define AI_CHF2_CURSE_USED 0x10         /* cursed somebody (ai_ExecVerfluchen, ai_CurseWindow) */
#define AI_CHF2_HOMAGE_USED 0x20        /* paid homage (ai_ExecEhrerbietung, ai_HomageWindow) */
/* may stand in the yearly election for the office kind 0x23 / 0x24 / 0x25 (hmt_ElectionGroupBits): holding the
   office 0x0f / 0x15 / 0x1b sets it (amt.c), as do the start's office holders and the citizens hmt.c adds */
#define AI_CHF2_ELECTABLE23 0x40
#define AI_CHF2_ELECTABLE24 0x80
#define AI_CHF2_ELECTABLE25 0x100
#define AI_CHF2_OFFICE23 0x200          /* holds the office kind 0x23 (amt_ExecuteOfficeMessage; +0.5 on skill 3) */
#define AI_CHF2_OFFICE24 0x400          /* holds the office kind 0x24 (+0.5 on skill 4) */
#define AI_CHF2_OFFICE25 0x800          /* holds the office kind 0x25 (+0.5 on skill 2) */
#define AI_CHF2_HISTEVENT 0x1000        /* the historical event character (hmt_Create) */
#define AI_CHF2_HISTPERSON 0x2000       /* the historical person character (hmt_Create) */
/* a character of the history (hmt_Create), which the original's gate 0x47e7f0 left out */
#define AI_IS_HISTORY_CHAR(c) (((c)->flags1cc & (AI_CHF2_HISTEVENT | AI_CHF2_HISTPERSON)) != 0)
/* one of the four the yearly election picked for the office kind 0x23 / 0x24 / 0x25 (hmt_ElectionOfficeBits);
   cleared at every character when the office is filled (amt.c) */
#define AI_CHF2_CANDIDATE23 0x4000
#define AI_CHF2_CANDIDATE24 0x8000
#define AI_CHF2_CANDIDATE25 0x10000
#define AI_CHF2_CHAT_HELD 0x20000       /* held a chat at the tailor's (ai_TailorChatWindow) */
#define AI_CHF2_DISMISSAL_USED 0x40000  /* had an office holder dismissed (ai_DismissalHandler) */
#define AI_CHF2_INTERROGATED 0x80000    /* held an interrogation (ai_Interrogate) */
#define AI_CHF2_DRAIN_AP3 0x100000      /* loses 3 action points next round (ai_UseGoodDrainActionPoints) */
#define AI_CHF2_DRAIN_AP8 0x200000      /* the same of ai_UseGoodDrainActionPoints8 */
#define AI_CHF2_DISTRUST 0x400000       /* costs a candidate 0.2 trust (ai_UseGoodDistrust; aip.c) */
#define AI_CHF2_SEANCE_HELD 0x800000    /* held a seance (ai_GraveSeance) */
#define AI_CHF2_PROMOTION 0x1000000     /* a promotion event runs (he_AllocPromotion / he_RunPromotion) */
#define AI_CHF2_DARK_CORNER 0x2000000   /* bought the dark corner (ai_ExecuteDarkCorner) */
#define AI_CHF2_ALCHEMY_USED 0x40000000 /* used the alchemy items (ai_ExecUseAlchemyItems) */

/* AICHAR.flags1e8 bits. ai_RollCharFlags draws 2 / 4 / 8 / 0x10 every day for the citizens (kind 3): a citizen
   without the bit leaves the actions it gates alone */
#define AI_CHF3_ROLLED 1               /* always set by the roll (and at creation for the kinds 3 / 0x10 / 0x13) */
#define AI_CHF3_MAY_FOUL 2             /* the bribe, sabotage, beat-up and the training of skill 2 */
#define AI_CHF3_MAY_DEFAME 4           /* the threat, pamphlets, denunciation and the training of skill 4 */
#define AI_CHF3_MAY_TRAIN3 8           /* the training of skill 3 */
#define AI_CHF3_PAMPHLETS 0x100        /* spread pamphlets (ai_ExecutePamphlets): ai_DecidePamphlets 1 in 4 */
#define AI_CHF3_DENOUNCED 0x200        /* denounced somebody (ai_ExecuteDenounce): ai_DecideDenounce 1 in 8 */
#define AI_CHF3_BRIBED 0x400           /* bribed somebody (ai_ExecuteBribe): ai_DecideBribe 1 in 8 */
#define AI_CHF3_EFFECT_ASKED 0x80000000 /* asked for the cannon tower's effect (ai_DecideCannonTower) */

/* AICHAR.skills: the talents 0 .. 252 in the order of their names (TXT_TALENTE + skill) */
#define AI_SKILL_NEGOTIATION 0 /* "Verhandeln": price advantages in trade (gm_NegotiationFactor) */
#define AI_SKILL_CRAFT 1       /* "Handwerkskunst": leading the workers of a business */
#define AI_SKILL_STEALTH 2     /* "Bei Nacht und Nebel": theft, espionage, sabotage */
#define AI_SKILL_COMBAT 3      /* "Kampf": raids, beatings, the hit chance in fights */
#define AI_SKILL_RHETORIC 4    /* "Rhetorik": sessions, court, pamphlets */
#define AI_SKILLS 5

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
  unsigned short familyId; /* 0x050, the dynasty: a running number (ai_NextCharNumber), a child's from its parent,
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
  unsigned char prev; /* 0x131, the previous action */
  unsigned char act;  /* 0x132, the current action */
  char pad133;
  AIARG
  arg1; /* 0x134, what the current action's decide callback filled (am.h) */
  AIARG arg2;          /* 0x14c */
  unsigned char professionTitle; /* 0x164, the profession's title 0 .. 0x5e (TXT_BERUFE_MAENNLICH + it;
                                    gm_TitleGroup gives its group of six), 0 "Kein Meistergrad" */
  unsigned char staffKind; /* 0x165, the kind of a worker (TXT_PERSONAL_MAENNLICH + it), as AIBTYPE.journeymanKind /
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
  union {
    AIBLD *workplace; /* 0x16c, the building the character works in or runs (its job's), 0 none */
    struct AICHAR *
        side; /* 0x16c, of a fighter record (cm_FightersTbl): the leader of its side,
                 cm_FightAttacker or cm_FightDefender (cm_SetupFightScene 0x4d0fa0) */
  };
  AIBLD *residence; /* 0x170, where the character lives (the desire WOHNUNG grows without it; the daily step's skill 8,
                       the residence's AP), 0 none */
  int jobDays; /* 0x174, the days served in the current job: 0 when hired (cm_ExHire), a job change
                  clears it (gm_SetJob), gm_TitlePeriodServed weighs it against the title period; ai.c 0x487b40 wants it >= 4 with a title
                  (reasoned: rounds in the job) */
  struct AIOBJ *
      inventory; /* 0x178, the character's goods inventory (a G8 object list of item ids,
                    next at +0x3f): gm_Query finds a prototype kind in it, gm_SumSlotAmounts
                    sums a need slot over it (am.c 0x4a5760) */
  AIJOB *job; /* 0x17c */
  unsigned char
      jobKind; /* 0x180, the kind (first byte) of job, refreshed on load */
  char pad181[3];
  union {
    struct CHARACTER *
        scene; /* 0x184, the scene character (ch.h): its group is the building the character
                  was sent to (f3gm.c 0x4fbd10), its obj the body */
    int sceneId; /* 0x184, the scene character's id as loaded (ls_ReadCharacters), until the
                    fix-up sets the pointer */
  };
  unsigned char
      selected; /* 0x188, nonzero: the character is in the player's selection (sv_ClearSelection clears it, sv_HandleObjects sets it) */
  char pad189[3];
  int picture; /* 0x18c, the portrait picture of the head record (gm_ChooseHeadIcon; the player's INIT_PLAYER.modelId,
                  main_CreateStartCouple), shared. Windows draw gm_Portrait: the head the body shows when it has one */
  int apPerRound; /* 0x190, the AP per round the round change prints on the player's balance page (text 0x1eff, main.c 0x5384e0) */
  int actionPoints; /* 0x194, 0 .. AI_ACTION_POINTS_MAX (sv_CheckActionPoints, cm_ExApDelta) */
  int goodsBought; /* 0x198, the round's money paid for goods (cm.c 0x4c70b0 adds count * price, unless the goods go
                      into a trading post's store ob_IMPORTLAGER / ob_EXPORTLAGER); the round's balance page shows it
                      (TXT_AR_2_PUNKTE_EINKAUF), gm_EndDayIncomes clears it */
  int earnings; /* 0x19c, the round's money from goods sold (cm.c 0x4c70b0, not from a trading post's store) and the
                   wages main_SettleRound pays; the balance page shows it (TXT_AR_2_PUNKTE_VERKAUF), the income laws
                   of the decisions 9 / 10 / 0xb tax it, gm_EndDayIncomes clears it */
  int kontorTrade; /* 0x1a0, the money of a trading post's trade in its stores' own directions: sales from
                      ob_EXPORTLAGER and purchases into ob_IMPORTLAGER (cm.c 0x4c70b0); the decision 0xc taxes it
                      with kontorTradeReverse (gm_IncomeKind4), missions count both (AI_MISSION_MONEY_TRADE) */
  int kontorTradeReverse; /* 0x1a4, the same the other way: sales from ob_IMPORTLAGER and purchases into
                             ob_EXPORTLAGER; what such trade means in the game is not known */
  int inheritance; /* 0x1a8, the worth inherited: a heir gets the dead's (gm_InheritEstate), a character taking
                      over another its own (gm_TakeOverCharacter); the decision 0xd taxes it once (gm_IncomeKind3) */
  union {
    int donated; /* 0x1ac, the money the character gave the church: ai_IndulgenceWindow adds the
                    price (cm_AddFieldValues 0x1ac) and shows it (text 0x1964), gm_DonationRank
                    ranks the characters by it */
    struct D3OBJECT *
        fightWare; /* 0x1ac, in a fight: the ware the fighter picked up and carries (cm_PickUpAction
                      sets it, a fallen fighter's is put at the body, shown and cleared; the fighter
                      copy cm_AddFighter starts with 0) */
  };
  unsigned char
      handoutChance; /* 0x1b0, 0 .. 7 at creation: a quarter of it is the chance to be paid when a building's
                        owner hands out money (gm_HandOutMoney) */
  unsigned char
      heldRounds; /* 0x1b1, rounds the character is held: message 0x5b (cm.c 0x4ccb10) adds to it, each
                     round adds 0xff (main.c); nonzero: the AI chooses no new action (ai.c
                     0x47e360), the character takes no office (amt.c), the player's room click
                     does not switch rooms (sv.c); reasoned (a jail term or the like) */
  char pad1b2[2];
  union {
    AIWORKSET
    workSet; /* 0x1b4, the work settings the character took over from its building (AIBLD.workSet;
                cm_ExHire copies the 16 bytes, main_SettleRound and the master letter window too) */
    struct {
      unsigned int flags1b4; /* 0x1b4, the order flags */
      int budget;            /* 0x1b8, money */
      union {
        int prodAll;         /* 0x1bc, prod read as the whole int */
        unsigned short prod; /* 0x1bc, the item the workshop makes */
      };
      int target; /* 0x1c0, a building id or -1 */
    };
  };
  unsigned char
      formation; /* 0x1c4, the fighter's formation type 0 .. 5 (cm.c 0x4d3120 switches on it, 0x4d2e30 rates by it) */
  unsigned char
      weaponWear; /* 0x1c5, the chance in 10 that a fight takes the weapons (cm_FightWeaponLoss): each fight kept
                     adds 1, a loss clears it, the whetstone ob_SCHLEIFSTEIN halves it (ai_UseGoodWhetstone) */
  char pad1c6[2];
  unsigned int flags1c8; /* 0x1c8, AI_CHF_* */
  unsigned int flags1cc; /* 0x1cc, AI_CHF2_* */
  float
      loyalty; /* 0x1d0, 0 .. 1, starts at 0.25 .. 0.75; gm_ShiftLoyalty / gm_HandOutMoney move it
                  (reasoned guess: the loyalty) */
  int worth
      [4]; /* 0x1d4, the character's worth (gm_GetWorth) of the last rounds, worth[3] the newest
              (gm_UpdateWorthDesire shifts it); saved and loaded as one block (ls_WriteCharacters) */
  float
      moneyDesireRate; /* 0x1e4, scales the base growth of desire 3 (GELD, money); message 0x1a keeps it in sync */
  unsigned int
      flags1e8; /* 0x1e8, AI_CHF3_*; 1 at creation for the kinds 3 / 0x10 / 0x13 (gm_CreateCharacter) */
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
  int feudRival; /* 0x210, the netId of the rival, -1 none: the character that likes it least, once its dislike
                    runs deep enough */
  signed char feudStartMemory; /* 0x214, the rival's relation memory of the character when the feud began: the
                                  feud ends once the memory now outweighs it */
  unsigned char feudStep;   /* 0x215, the feud's step: war past 3, stepped on by the actions at war (ai_ExecuteAction);
                               from feudLength on it cools down, past feudLength + 5 it is over */
  unsigned char feudLength; /* 0x216, from the dislike, clamped by ai_Difficulty */
  unsigned char warActionMask; /* 0x217, actionMask at war: inherited from a parent or drawn by kind and title group
                                  (gm_CreateCharacter) */
  unsigned char actionMask; /* 0x218, the action groups (AIACT.flags) the AI may choose for the character: 1 at peace,
                               warActionMask at war */
  char pad219[3];
} AICHAR;

typedef char ai_AssertAICHAR[sizeof(AICHAR) == 0x21c ? 1 : -1];

/* declpad_*: not from the original, the prefix marks them. They keep the declaration count (notes/vc6/declarations.md,
   period 64) of every unit that includes this header as before: the overlay unions at 0x030 and 0x1f4 (the views
   name / nameKey / sk81 .. sk84 / spouse .. child / padname*, padOwnName and their anonymous structs) were 24
   declarations more than the sequential fields. Never defined nor used. */
extern int declpad_aichar_00;
extern int declpad_aichar_01;
extern int declpad_aichar_02;
extern int declpad_aichar_03;
extern int declpad_aichar_04;
extern int declpad_aichar_05;
extern int declpad_aichar_06;
extern int declpad_aichar_07;
extern int declpad_aichar_08;
extern int declpad_aichar_09;
extern int declpad_aichar_10;
extern int declpad_aichar_11;
extern int declpad_aichar_12;
extern int declpad_aichar_13;
extern int declpad_aichar_14;
extern int declpad_aichar_15;
extern int declpad_aichar_16;
extern int declpad_aichar_17;
extern int declpad_aichar_18;
extern int declpad_aichar_19;
extern int declpad_aichar_20;
extern int declpad_aichar_21;
extern int declpad_aichar_22;
extern int declpad_aichar_23;

#endif
