/* The kinds' own fields over an event's tail (HEEVENT.tail, src/zig/world/event.zig): the message's words from
   its +0x58, as he_CreateEvent copies them, message 0x1d sends and takes them (cm_SendExSetHE / cm_ExSetHE) and the
   save writes them (ls.c), and each kind's own record over them (he.c's event handlers, the lc units' windows). The
   offsets count from the tail's start. Members of a union, no header of its own: world.h includes it in HEEVENT's
   tail, ai_types.h in HEEVENTTAIL; its types come from he_tail_types.h. */
  struct {
    union { /* +0x00..+0x3f: the generic words, or a kind's own record over them */
      struct {
        union {
          int cart; /* +0x00, of the trade event 0xb the objId of the trading cart (he.c HEEVENT.cart;
                       ai_CalcMeisterFernhaendler skips the carts a trade event runs with) */
          int targetBld; /* +0x00, of the spy / break-in / attack events 0x40 / 0x3f / 0x49 the
                            building spied on, broken into or attacked (the message's arg[0];
                            ai_CalcAngriff, ai_CalcMeisterDiebe) */
          int bldId; /* +0x00, of the building events (0x1b, 0x1c, 0x1e, 0x20, 0x40) their building's id
                        (he_AddEventGfxInfo shows their gfx info over it) */
          int partner1; /* +0x00, of a pair event (kinds 0x41 / 0x6f / 0x45, he_EndPersonEvents; the
                           domicile event 0x9b, he_NoEvent9bFor) the first partner's netId */
          int ownerCh; /* +0x00, of an event 0x24 (and others: 0x26, 0x33, 0x6c) the netId of the character it is for
                          (ai_DecideChangeProfession skips a character that has one; the handlers find it with
                          gm_FindChar) */
        };
        union {
          int salePrice; /* +0x04, of a building sale event 0x1b the asking price (ai_BuyBuildingWindow
                            shows it, the buyer's money must cover it) */
          int partner2; /* +0x04, of a pair event the second partner's netId */
          int id2; /* +0x04, a second id: a building (kind 100) or a character (kind 0x89) as
                      sv_SpeakPicked looks them up */
          int examNoticeJob; /* +0x04, the port's: of the master exam announcement 0x25 its character's job when
                                asked (he_RunMasterExamNotice) */
        };
        int id3; /* +0x08, a third word: of the blackmail event (he_AllocBlackmail) its variant 0 / 1 / 2 */
        int unkb8; /* +0x0c, a job-kind specific payload word: of a harvest job (0x28) the
                      plant it works (veg_FindPlantId, ai_SendJobOrders), else a counter / an
                      id / a news id (he.c per kind); no single role name */
        int wordbc; /* +0x10, a job-kind specific word */
        int wordc0; /* +0x14, a job-kind specific word */
        int workTotal; /* +0x18, of a building job 0xd the total that argc8 counts up to (sv_RefreshPanel: progress
                          argc8 / workTotal) */
        int argc8; /* +0x1c, a job-kind specific word (he.c: a random table entry, a task, an
                      object); a workshop's chimney smokes only while its job has none
                      (sv.c 0x528490) */
        int wordcc; /* +0x20, a job-kind specific word; of a kind 0x78 cleared with argc8
                       after a load (ls_FixupAfterLoad) */
        unsigned short in[3];  /* +0x24, the workshop kinds */
        unsigned short out[3]; /* +0x2a */
        int amount[3];         /* +0x30 */
        int worde8; /* +0x3c, a job-kind specific word */
      };
      struct
      { /* +0x00, of the reaper event ("Sensenmann"; alloc handler 0x5509f0, run handler 0x550b60:
           its object flies from building to building) */
        int reaperHome; /* +0x00, the id of the building it flies back to when reaperLeft has run out (the
                           run handler 0x550b60) */
        int reaperFrom; /* +0x04, the id of the building the reaper starts from */
        int reaperTo; /* +0x08, the id of the building it flies to */
        int reaperNext; /* +0x0c, the ai_Buildings index the search for the next target starts at */
        int reaperStep; /* +0x10, the step of that search (mod 0x100) */
        int reaperLeft; /* +0x14, the targets left to visit (reasoned: the run handler goes on while it is > 0) */
        int reaperPlaced; /* +0x18, 1 once the object was created: reaperPos / reaperRot hold where */
        char reaperPad1c[4];
        int reaperWcc; /* +0x20, no use known */
        D3VECTOR reaperPos; /* +0x24, the object's position (D3OBJECT.pos) */
        int reaperWdc; /* +0x30, no use known */
        D3VECTOR
        reaperRot; /* +0x34, its rotation angles (D3OBJECT.rotation) */
      };
      struct { /* +0x00, of a six-group event 0x7d (its alloc handler 0x551d00, he_RunSixGroupEvent) */
        int grpMode; /* +0x00, the variant 0 / 1 (its texts 0x10bc / 0x10bd or 0x10be / 0x10bf; 1 also lets
                        the officials of level 6 / 9 send office messages) */
        int groups[6]; /* +0x04, its six figure groups (gm_Shuffled, each + 1) */
      };
      struct { /* +0x00, of the send-home event 0x77 (its init 0x54fe80, he_RunSendHomeEvent) */
        int homeBld; /* +0x00, the id of the building whose characters are sent home (AIMSG.effect.target) */
        AITIME homeUntil; /* +0x04, the time it ends: now + the duration of the goods 0x178 */
      };
      struct
      { /* +0x00, of the extraction event 3 (HE_ABBAU; he_b.c he_AllocExtraction 0x568ae0 / he_RunExtraction) */
        unsigned short extractionGood; /* +0x00, the goods extracted (an ai_Goods index) */
        char padextraction[2];
        int extractionWorkLeft; /* +0x04, the work left on the current unit: the goods' work time at the start, worn
                                   down by the work minutes times the rate */
        float extractionWorkTime; /* +0x08, the unit's work time (lc.c's progress: 1 - left / time) */
        int extractionBld;  /* +0x0c, the building whose group its workers join */
        int extractionSource; /* +0x10, the deposit: the object whose list the next batch of the goods is taken from
                                 (its run handler: gm_Query on its list, cm_SendExSellObject's source) */
        int extractionStore; /* +0x14, the object that batch goes to (cm_SendExSellObject's target) */
        float extractionRate;            /* +0x18, (gm_MeanLiking - 0.5) * 0.25 */
        unsigned char extractionMinutes; /* +0x1c, the work minutes since the workers were last rated (60: rated
                                            again), 0 at the start */
      };
      struct
      { /* +0x00, of a production job 4 (lc.c ai_UpdateProdColumns shows its progress) */
        unsigned short
            prodGood; /* +0x00, the goods it makes (an ai_Goods index) */
        char padprod[6];
        float
            prodLeft; /* +0x08, the work still to do (the progress shown is 1 - prodLeft / prodWork) */
        float prodWork; /* +0x0c, the work of the whole run */
        int prodBld; /* +0x10, a building shown with an exclamation mark while argc8 is set (he.c) */
      };
      struct
      { /* +0x00, of the harvest event (its alloc handler 0x55d490, run handler 0x55d5c0) */
        int harvestBld; /* +0x00, the id of the building whose vegetation map (AIBLD.plants) holds the plant */
        int harvestWorker; /* +0x04, the worker's netId (gm_FindChar), the spot "sp_%i" of its cutscene */
        char harvestPad08[4];
        int harvestPlant; /* +0x0c, the plant's id (veg_FindPlantId; unkb8) */
        unsigned short
            harvestType; /* +0x10, the plant's type (G15PLANT.type) when the alloc handler took it */
        char padharvbe[2];
        int harvestSlot; /* +0x14, the cm send slot of the plant message (cm_SetPlant (.., 1) of the alloc
                            handler); the run handler waits on it (cm_GetSlotState), -1: dropped (the port's
                            always: the send applies in place) */
      };
      struct
      { /* +0x00, of the feast event (its run handler 0x5437c0), read when its
           building has no feast table object (AIOBJ.feast.guests) */
        int festGuests[4];       /* +0x00, the guests' character ids */
        unsigned char festEssen; /* +0x10, the menu pick (AIGRP.essen) */
        unsigned char festMusik; /* +0x11, the musician pick (AIGRP.musik) */
        char padfestbe[2];
        int inviteGuests; /* +0x14, 1: the alloc handler 0x5436a0 sends the guests the invitation
                             message 0x36 (reasoned: its only read) */
      };
      struct
      { /* +0x00, of the feast invitation 0x36 (HE_FEST_MSG; its run handler 0x543ac0, its window prints
           TXT_MN_FEST_EVENT_EINLADUNG) */
        AITIME inviteWhen; /* +0x00, the feast's time, which the invitation's text prints (AIMSG.inviteWhen:
                              he_person.c, lcdom.c set it) */
        char padinvite[2];
        int inviteFrom; /* +0x10, where: 0 the feast table object of the building e->from (its owner
                           examines; lcdom.c's salon), 1 the feast event inviteFeast (its host examines) */
        int inviteFeast; /* +0x14, the id of that feast event (kind 0x37, he_FindEvent) */
      };
      struct
      { /* +0x00, of the courtship event 0x41 (partner1 / partner2, of different sex; its
           alloc handler 0x544630, run handler 0x544840, the picks drawn by 0x544550) */
        char padpair[0xc];
        signed char
            pairRound; /* +0x0c, the rounds held, 0 at the start (the run handler counts it up) */
        signed char
            pairRounds; /* +0x0d, the rounds it takes (0x5c6620 of the two partners; the news 0x1cf4
                           tells pairRounds - pairRound) */
        unsigned char
            pairDrawn; /* +0x0e, 1 once a round drew new picks (the run handler), 0 at the start */
        unsigned char
            pairDone; /* +0x0f, 1 once the partners are each other's relatives[0] and the party
                         message is posted (the run handler), 0 at the start */
        unsigned char pairPick
            [3]; /* +0x10, three of twelve shuffled values from half the first partner's
                    level (gm_CharLevel) on */
        char padpairbf;
        int pairPrice
            [3]; /* +0x14, per pick (pick + 1) * the partners' worths (gm_GetWorth, each at
                    least 32000) / 640 */
      };
      struct
      { /* +0x00, of the blackmail event 0x45 (partner1 / partner2, id3; he_person.c he_AllocBlackmail) */
        char padblackmail[0xc];
        int blackmailMarks; /* +0x0c, the port's: 1 while the partners' marks (flags1c8 0x100 / 0x200) are this
                               record's, set by its alloc: one refused because a partner was marked already
                               leaves those of the other blackmail; 0 in its message */
      };
      struct
      { /* +0x00, of the patrol event 0x43 ("STREIFE_INIT"; alloc handler 0x545670, run
           handler 0x545840) */
        int patrolTarget; /* +0x00, the id of the target building */
        int patrolStart;  /* +0x04, the id of the building it starts from */
        int patrolWay
            [4]; /* +0x08, up to four buildings of kind 6 within 950 of the target, in a random
                    order, -1: none */
        int patrolGuards[4]; /* +0x18, its guards (the run handler) */
        int patrolWait; /* +0x28, -1 at the start; the run handler waits while it is set */
        int patrolStep; /* +0x2c, the index into patrolWay of the next way point, 0 at the start */
        unsigned char
            patrolRound; /* +0x30, the rounds walked, 0 at the start */
      };
      struct
      { /* +0x00, of the raid event 0x44 ("Razzia"; alloc handler 0x546100, run handler
           0x5461c0; the raiders are ids[]) */
        int raidTarget; /* +0x00, the id of the building raided */
        int raidStart; /* +0x04, the id of the building the raiders start from and go back to */
        int raidSlot; /* +0x08, the cm send slot of the raid's fight party (cm_SendNewParty); an attack's
                         (he_c.c he_RunAttack) none, -1: its party made in place gives raidParty at once */
        int raidParty; /* +0x0c, the id of that party (cm_GetSlotValue of the slot; cm_PartyById) */
      };
      struct
      { /* +0x00, of the pamphlet event 0x35 (HE_PAMPHLET; he_person.c he_AllocPamphlet 0x544070 / he_RunPamphlet
           0x544330): the event's character spreads pamphlets against pamphletVictim, who is accused and loses
           relations with every character visited */
        AITIME
        pamphletUntil; /* +0x00, the end of the spreading: a day after its start */
        char pamphletPad0e[2];
        int pamphletVictim; /* +0x10, the netId of the character the pamphlet is against (he_NoPamphletAgainst; he.c
                               shows an exclamation mark on the notice board for it) */
        char pamphletPad14;
        unsigned char
            pamphletText; /* +0x15, the text variant the notice board shows (0x1916 + it;
                             ai_NoticeBoardWindow) */
        char pamphletPad16[2];
        int pamphletNext; /* +0x18, the ai_Chars index the next round starts at, random at the start */
        int pamphletStride; /* +0x1c, the step from one character to the next (mod 0x300), a random
                               ai_CharWalkSteps entry */
        int pamphletLeft; /* +0x20, the characters left to visit, 0x300 at the start */
        float
            pamphletSkill; /* +0x24, the event character's skill 4 (gm_GetSkill), mixed with each visited
                              character's to the relation change */
      };
      struct
      { /* +0x00, of the loan event 0x23 (he.c he_AllocKredit / he_RunKredit, lc.c ai_RepayLoan;
           its building is bldId) */
        int padloan;
        int loanPartner; /* +0x04, the netId of the other party (gm_FindChar; the loan's money moves between
                            it and the event character, cm_SendMoveGoodsUnchecked) */
        int loanAmount; /* +0x08, the sum (reasoned: the news 0x18d7 names it before the interest) */
        int loanDays; /* +0x0c, the term in days (the payback date is days * 24 hours ahead) */
        int loanDaysLeft; /* +0x10, days at the start */
        int loanInterest; /* +0x14, the interest (the value gv_Accuse checks against the law 0xe) */
        AITIME loanDue; /* +0x18, the payback date, at 8:00 */
      };
      struct
      { /* +0x00, of the ransom event 0x3d (he.c he_AllocRansom / he_RunRansom; he_RunKidnap's
           ransom message 0x3d posts it) */
        int ransomVictim; /* +0x00, the netId of the kidnapped character (gm_FindChar) */
        int ransomGuild; /* +0x04, the id of the thieves' guild that holds it (gm_BuildQuery(1, 1, id)) */
        AITIME
        ransomSince; /* +0x08, the time of the kidnap (he_AllocRansom: now), shown by the news 0x19c2 */
      };
      G14MSG
      msg; /* +0x00, of the random-message event 0x42: the message it runs (he_RunRandomMessage) */
    };
    unsigned long
        reaperClock; /* +0x40, the reaper's last placing / move (the port's: tb_GameTicks; the original's d3_Time) */
    unsigned char
        modes; /* +0x44, of a kind 0x11 bit 0x40: the game pauses while its event window is active (he_PickActiveEvent)
                  */
    signed char
        flags; /* +0x45, a flags byte (nonzero defers the trade message posting; the bits are unknown) */
    char pad46
        [0x5a]; /* +0x46..+0x9f: the rest of the message's words */
  };
  struct { /* of the walk event 0x7a: its ten slots (its alloc handler
              he_StartWalk clears them, its run handler steps them) */
    HEWALKSLOT walkSlots[10]; /* +0x00, the walking characters */
  };
  struct {          /* of the master exam question 0x7e (from AIMSG.exam) */
    int examBoxChr; /* +0x00, the netId of the character asked */
    int examBoxExamId; /* +0x04, the id of the exam offer event 0x7f that asks (HEEVENT.examOffer*) */
  };
  struct {            /* of the exam offer event 0x7f (he_RunExamOffer) */
    int examOfferChr; /* +0x00, the netId of the character it is for */
    int examOfferAccepted; /* +0x04, 0 at the start (he_StartExamOffer), 1 when the player said yes
                              (he_RunExamQuestion) */
  };
  struct {             /* of the conversion event 0x81 (he_RunConversion) */
    int convertLeft;   /* +0x00, the characters still to turn */
    int convertRounds; /* +0x04, the rounds (days) left */
    int convertFrom; /* +0x08, the AICHAR.faith kind turned (0 / 1) into the other */
  };
  struct { /* of the delay event 0x80 (he_StartDue starts it,
              he_RunDelay counts the days down) */
    int delayDays; /* +0x00, the days still to wait, one counted off per day, 0 frees the event */
  };
  struct
  { /* of the skill-bonus event 0x82 (he_StartSkillBonus
       starts it, 0x552820 runs it; AIMSG.skillBonus's words): gm_GetSkill adds the
       bonuses of a character's events for the two skills */
    unsigned char
        skillBonusSkill1; /* +0x00, the first skill number (0 .. 4) */
    unsigned char skillBonusSkill2; /* +0x01, the second skill number */
    char skillBonusPad02[2];
    float
        skillBonusAdd1; /* +0x04, the bonus added for skill1 (negative: a malus) */
    float skillBonusAdd2; /* +0x08, the bonus added for skill2 */
    int skillBonusHours; /* +0x0c, the hours the bonus lasts (its due clock) */
  };
  struct { /* of the applicants event 0x86 (he_RunApplicants) */
    int applicantsOffice; /* +0x00, the office kind applied for (amt_GetOpenOffice), 0 none */
    int applicantsMaxKind; /* +0x04, the highest office kind looked at (0x1b at a restart) */
    int applicantsApplicant
        [2]; /* +0x08, the handles of the two created characters (amt_CreateApplicant), -1 none */
  };
  struct { /* of the imperial office award event 0xa5 (he_StartOfficeAward /
              he_RunOfficeAward) */
    AITIME
    awardWhen; /* +0x00, the clock of the award (now, he_StartOfficeAward), shown in the news */
    char awardPad0e[2];
    int awardCh; /* +0x10, the netId of the character who gets the office (gm_FindChar) */
    int awardOffice; /* +0x14, the office kind 0x23 .. 0x25 (the voice and news by it) */
  };
  struct { /* of the object upgrade event 2 (HE_UPGRADE_DUMMY; he_c.c he_AllocObjectUpgrade 0x553e10 /
              he_RunObjectUpgrade 0x553e90): a building's object is replaced by its upgrade; the building is
              HEEVENT.from */
    unsigned short
        objUpgradeGood; /* +0x00, the upgrade's object prototype (gm_UpdateTechTree; waited for its production time
                           AIGOOD.workTime) */
    char objUpgradePad02[2];
    int objUpgradeFrom; /* +0x04, the object upgraded (its objId: gm_Query key 1 in the building's list) */
    int objUpgradeMade; /* +0x08, the objId of the upgraded object (cm_SendExSellObject in place), -1 none; the
                           original kept the send slot to ask in stage 2 (he_c.c he_RunObjectUpgrade) */
    int objUpgradeNotify; /* +0x0c, nonzero: a master's kind 1 character with flags1b4 bit 0 makes the news
                             0x60b (no setter found, also in reguild) */
  };
  struct { /* of the building purchase event 0x21 (he_AllocBuyBuilding /
              he_RunBuyBuilding); the building is HEEVENT.bldId */
    char buyPad00[0x4];
    int buyPrice; /* +0x04, the price offered (paid with cm_SendMoveGoodsUnchecked) */
    int buyBuyer; /* +0x08, the buyer's netId (gm_FindChar) */
  };
  struct { /* of the event 0x24 (he_AllocDueIsStart / he_RunMasterExam); the
              character is HEEVENT.ownerCh */
    char examPad00[0xc];
    int examRunsLeft; /* +0x0c, the runs left: counted down once per run, below 0 the event ends */
  };
  struct {             /* of the dismissal event 0x31 (he_AllocDueInOne /
                          he_RunDismissal) */
    int dismissWorker; /* +0x00, the netId of the worker dismissed (gm_FindChar) */
  };
  struct { /* of the kidnap event 0x3c (he_AllocKidnap / he_RunKidnap) */
    int kidnapVictim; /* +0x00, the netId of the victim (gm_FindChar) */
    int kidnapTarget; /* +0x04, the id of the building the gang goes to for the victim */
    int kidnapGuild; /* +0x08, the thieves' guild's id (gm_BuildQuery(1, 1, id)) */
  };
  struct { /* of the bribe event 0x39 (HE_KERKER_MEISTER_BESTECHEN; he_AllocBribeOrRansom / he_RunBribeJailer) */
    int bribeHeld; /* +0x00, the netId of the held character (AICHAR.heldRounds) the payment frees */
    int bribeJailer; /* +0x04, the netId of the jailer asked to take the bribe; kind 6 / 7 (a player) answers
                    in the message box, any other decides by gm_LikingChance */
    int bribeAmount; /* +0x08, the bribe offered */
  };
  struct { /* of the event 0x38 (he_AllocCarousal / he_RunCarousal); the
              building is HEEVENT.from */
    int carousalSpent; /* +0x00, the money paid for it (lcdom.c ai_GelageWindow); divided by gm_PlayerFactor (1000) and
                        times 20: the relation change */
  };
  struct { /* of the payment event 0x27 (he_AllocMoneyMessenger /
              he_RunMoneyMessenger); the building is HEEVENT.bldId */
    char messengerPad00[0x4];
    unsigned char
        messengerTown; /* +0x04 (reguild: ev27Payer), the town slot (ai_Towns) whose money it pays (AIMSG.payment.town;
                     lc.c ai_MoneyExchangeWindow names it) */
    char messengerPad05[3];
    int messengerAmount; /* +0x08, the amount paid */
  };
  struct { /* of the passed master exam event 0x26 (he_AllocMasterExamPass /
              he_RunMasterExamPassed); the character is HEEVENT.ownerCh */
    char examPassPad00[0x4];
    unsigned char
        examPassJob; /* +0x04, the character's job (AICHAR.professionTitle) when the event first ran */
    unsigned char
        examPassNewJob; /* +0x05, the job it gets (cm_SendSetJob): job - 1; 0 until the first run sets both */
  };
  struct
  { /* of the worker hire event 6 (HE_ARBEITER_EINSTELLEN; he_AllocHire / he_RunHireWorker; its run
       handler 0x554320, the single-row variant 0x554860); the personnel book posts 6 / 7 as
       its hire requests (AIMSG.hireTitle / hireRows, ai_PersonnelBook); the building is HEEVENT.from */
    unsigned char
        hireTitle; /* +0x00, the message's hireTitle: the title rank hired (of the hire event 7 the
                      same byte is hireJob) */
    char workerHirePad01[3];
    int workerHireRequests
        [HE_HIRE_ROWS]; /* +0x04..+0x33, per row of the personnel book the hires asked (the player command
                 hire_worker sets 1), hired one by one; ai_UpdateStaff counts the nonzero ones as staff already
                 busy */
    int workerHireTarget; /* +0x34, the objId the hired worker walks to, -1: the building's main object */
    int workerHireSlot;   /* +0x38, the spawn's send slot, -1 none; the port keeps the message's value (he_c.c
                            he_RunHireWorker reads the spawn in the run that sent it) */
    int workerHired; /* +0x3c, the netId of the hired worker, HE_NO_HIRE: none spawned */
  };
  struct
  { /* of the trial event 0x2c (HE_PROZESS: he_AllocTrial / he_RunTrial, ai_FillTrialTab) and the denunciation
       event 0x2f (he_RunDenounceMsg keeps its three characters in trialSeats) */
    int trialSeats
        [6]; /* +0x00, the netIds of the trial (trialwin.c ai_OpenTrial): the accuser, the accused, the judge, two
                assessors, then the holder of the office 0x11, -1 for none; of 0x2f the culprit, the denouncer
                and the judge; ai_EvalLeastLikedOfEvent weighs the judge and the assessors for the accused */
    AITRIALAT trialAt; /* +0x18, the trial kind and the trial's clock (+0x19) */
    char trialPad27;
    int trialCrimesAnswer; /* +0x28, the answer to the crimes' hand-over (cm_SendHandOverCrimes; the original kept
                              its send slot, which cm_GetSlotState asked) */
  };
  struct
  { /* of the hire event 7 (he_AllocHire / he_RunHireMaster); the building
       is HEEVENT.from */
    unsigned char
        hireJob; /* +0x00, the index of the job in the building type's jobs[] (the message's
                hireTitle), 0: the master (ai_PersonnelBook and the master windows look for
                the running master hire by it) */
    char hirePad01[3];
    int hireCount
        [1]; /* +0x04, the hires left (he_RunHireWorker' loops over one count) */
    int hireTarget; /* +0x08, the objId the hired character walks to; 0: the building's main room, -1: its 0xfd object
                       */
    int hireSlot;   /* +0x0c, the spawn's send slot; the port's -1 (he_c.c he_RunHireMaster reads the spawn in the
                       run that sent it) */
    int hirePerson; /* +0x10, the netId of the hired character, HE_NO_HIRE: none spawned */
  };
  struct
  { /* of the research event 0xc (its alloc 0x56b380, run handler
       he_RunBuildObject): a building orders the good it researches and hooks the object
       the order made */
    int researchBuyer; /* +0x00, the id of the building the good is ordered to (the message's buyer) */
    char researchPad04[4];
    int researchGood; /* +0x08, the goods prototype researched (gm_UpdateTechTree) */
    int researchObjId; /* +0x0c, the objId of the object the order made (the reply's AIOBJ.objId) */
    char researchPad10[4];
    int researchLimit;  /* +0x14, the rounds waited for that object (0x20) */
    int researchRounds; /* +0x18, the rounds since the order (one per minute) */
    int researchSlot; /* +0x1c, the send slot of the order (cm_SendExSellObject); the port's -1 once read, in the
                         run that sent it */
  };
  struct
  { /* of the building event 0xd (he_AllocConstruction and
       its run handler he_RunConstruction): the building type it builds and the position it
       searches the plot around */
    char buildPad00[0x4];
    int buildBldType; /* +0x04, the building kind id (ai_BuildingName's id) */
    char buildPad08[8];
    int buildWbc; /* +0x10, -1 after a load (ls_ReadEventTables) */
    char buildPad14[0x10];
    unsigned char
        buildCount; /* +0x24, the placements left (the object callback counts it down; reasoned) */
    char buildPad25[3];
    float buildPos
        [3]; /* +0x28, the position ai_FindNearestObject measures the plots from */
  };
  struct { /* of the transport event 15 (he_AllocTransport / he_RunTransport):
              a cart driven from one building to another */
    int transportCart;  /* +0x00, the cart's objId (gm_FindById) */
    int transportStart; /* +0x04, the id of the start building */
    int transportGoal; /* +0x08, the id of the goal building (a kind 0xa goal of an escorted cart: the
                      nearest one) */
    int transportTravel; /* +0x0c, the two buildings' AIBLD.travelWeight summed */
    char transportPad10[4];
    float
        transportSpeed; /* +0x14, the cart's walk speed (its CHARACTER.walkSpeed after the driver's skill) */
    int transportAt; /* +0x18, the id of the building the cart is at (the start) */
    int transportMode; /* +0x1c, by gm_IsCountrySite of start / goal: 3 neither, 2 the start, 1 the goal, 4 both */
    int transportEscorts; /* +0x20, the escort kind 0 .. 2 (the goods' value / 16000 + random 0 .. 1) */
    unsigned char
        transportStarted; /* +0x24, 1 once the leg's first round sent the cart off, 0 at the start */
    char transportPad25[3];
    int transportRounds; /* +0x28, the rounds the cart has been under way (a leg ends after 6 at the latest) */
    D3VECTOR
    transportLastPos; /* +0x2c, the cart body's position at the last round (arrived: it did not move) */
    char transportPad38[4];
    int transportSlotE8; /* +0x3c, -1 at the start (its run handler's slot) */
    int transportRoute; /* +0x40, the send slot of the cart's route (cm_SendCartRoute), -1 at the start; the
                           port's -2 when the route was refused, else -1 (he_c.c he_SendTransportRoute) */
    unsigned char
        transportAmbushed; /* +0x44, 1 once an ambush (he_RunAmbush) picked the transport, 0 at the start */
    unsigned char
        transportWeatherStage; /* +0x45, 2: the cart slowed once more (he_SetCartSpeed) */
    unsigned char transportQuiet; /* +0x46, nonzero: no arrival news */
    char transportPad47;
    int transportOrder; /* +0x48, the id of the event that ordered the transport, 0 / -1 none */
  };
  struct
  { /* of the event 16 (he_AllocCartRepair / he_RunCartRepair); reasoned: a
       cart repair */
    int cartRepairCart;   /* +0x00, the cart's objId (gm_FindById) */
    int cartRepairPoints; /* +0x04, the points the cart's byte +0x12 rises by */
    int cartRepairTarget; /* +0x08, that byte after the work, 100 at most */
    int cartRepairPer;    /* +0x0c, the minutes per point */
    char cartRepairPad10[4];
    AITIME cartRepairDone; /* +0x14, the start + per * points minutes */
    char cartRepairPad22[0xa];
    int cartRepairNotify; /* +0x2c, nonzero: the news 0x1c49 when done (he_RunCartRepair) */
  };
  struct
  { /* of the message box event 17 (he_AllocMessageBox / he_RunMessageBox); the
       text is HEEVENTTEXT.text (after its NUL the text to speak) */
    int msgBoxPic; /* +0x00, the picture of the window (he_OpenEventSlot) */
    int msgBoxBld; /* +0x04, the quick jump's building id, -1: none */
    int msgBoxObj; /* +0x08, the quick jump's object in it (sv_SelectPanelObject), -1: the building */
    int msgBoxParty; /* +0x0c, of a cutscene box: the party it shows (cm_PartyById) */
    char
        msgBoxSel; /* +0x10, sv_SelectPanelObject's third argument (written by it) */
    char msgBoxPad11[0x2f];
    char msgBoxPad40[4];
    unsigned char
        msgBoxFlags; /* +0x44, 1 big, 2 quick jump, 4 cutscene, 8 activate, 0x10 speak, 0x20 history, 0x40 help */
  };
  struct
  { /* of the slot order event 18 (he_AllocSlotOrderStore / he_RunSlotOrder; HEEVENT's
       slotOrder1c / slotOrder1d) */
    int slotOrderObj; /* +0x00, the objId of the workshop object (gm_FindById) */
    int slotOrder1c; /* +0x04, the number of first-kind slots it adds (the type 0x12 message ai_BuySlots
                        posts), added to AIOBJ.level.lvl1c and checked against AIBTYPE.storeLevel0Max */
    int slotOrder1d; /* +0x08, the number of second-kind slots it adds, added to AIOBJ.level.lvl1d and
                        checked against AIBTYPE.storeLevel1Max (ai_BuySlots) */
  };
  struct { /* of the store extension event 19 (he_AllocSlotOrderStore /
              he_RunStoreExtension) */
    int storeExtObj; /* +0x00, the objId of the store object (gm_FindById) */
    int storeExtRounds; /* +0x04, the extension rounds still to run, one capacity unit each (ai_StorageWindow
                          adds the levels ordered) */
  };
  struct { /* of the herb gathering event 20 (he_AllocHerbGathering /
              he_RunHerbGathering); the gatherers' netIds are HEEVENT.ids[] */
    unsigned char herbsN; /* +0x00, the gatherers in HEEVENT.ids[] */
    char herbsPad01;
    unsigned short
        herbsGood; /* +0x02, the good gathered (gm_FreeCapacity; its name is the text 0x9a8 + 2 * good), 0: none */
    int herbsRoom; /* +0x04, the object (room) of the event's building the gatherers come back to
                  (cm_SendChrGotoBuilding's objId, the news' quick jump) */
    int herbsField; /* +0x08, the id of the nearest building of type 0xb they gather at */
  };
  struct {               /* of the animal hunt event 21 (he_AllocAnimalHunt /
                            he_RunAnimalHunt); the hunters' netIds are HEEVENT.ids[] */
    unsigned char huntN; /* +0x00, the hunters in HEEVENT.ids[] */
    char huntPad01;
    unsigned short
        huntGood; /* +0x02, the good caught (cm_SendExSellObject; its name is the text 0x9a8 + 2 * good) */
    char huntPad04[4];
    int huntRoom; /* +0x08, the object (room) of each hunter's building (AICHAR.workplace) it goes to */
  };
  struct
  { /* of the study event 22 (he_AllocStudy / he_RunStudy;
       reasoned: a stay at a building that raises one skill of the character) */
    unsigned char
        studySkill; /* +0x00, the skill raised: the character's byte 0x80 + skill, up to 252 (AIMSG.thiefClass:
                       2 / 3 the two thief rows of lcdom.c ai_TrainingWindow) */
    char studyPad01[3];
    int studyChr;  /* +0x04, the netId of the character (gm_FindChar; ai_TrainingWindow selects it) */
    int studyRoom; /* +0x08, the objId of its room in the building (an object of type 1), -1: none */
    AITIME
    studyUntil; /* +0x0c, the latest end: 6 units after the first due clock */
  };
  struct { /* of the event type 0x17 (he_AllocSecretMeeting / he_RunSecretMeeting) */
    char secretMeetingPad00[0x8];
    AITIME
    secretMeetingDue; /* +0x08, the due clock the allocation handler copies to HEEVENT.end */
  };
  struct
  { /* of the sabotage event 25 (he_AllocSabotage / he_RunSabotage);
       HEEVENT.from is the building the saboteur is hired at and goes back to */
    int sabotageTarget; /* +0x00, the id of the building attacked */
    char sabotagePad04[0x12];
    unsigned char
        sabotageBlasts; /* +0x16, the explosions set off so far (stage 5) */
    char sabotagePad17;
    int sabotageSaboteur; /* +0x18, the netId of the saboteur (the character the spawn request made), -1: none */
    int sabotageCrime; /* +0x1c, the id of the crime the accusation made (gv_Accuse) when the watch saw it, -1: none;
                          the original kept its pending cm requests' slot here, the port reads each in the run that
                          sent it */
    int sabotageWatch; /* +0x20, the id of the watch event that caught the saboteur (HEDETECT.found,
                          HEEVENT.patrolGuards / patrolWait) */
    int sabotageFee;   /* +0x24, the money the event's character pays for it */
  };
  struct {            /* of the spying event 24 (he_AllocSpying / 0x55a030) */
    int spyingTarget; /* +0x00, the id of the building spied on (gm_FindById; none: ai_PickActionBuilding
                     picks one of the gypsyFilter kinds) */
    char spyingPad04[4];
    int spyingAt; /* +0x08, the id of the building the walk is at, -1 at the start */
    int spyingB8; /* +0x0c, 0 at the start (reasoned: a counter of the run handler) */
    int spyingCursor; /* +0x10, the walk over the 0x100 buildings: the index it is at, random */
    int spyingStep; /* +0x14, the walk's step, a random ai_RandomStrides entry */
    int spyingVictim; /* +0x18, the netId of the character spied on */
    AITIME
    spyingUntil; /* +0x1c, the end: 3 days (4 when order 0x26 answers 2) + HEEVENT.spyingDays from now */
    char spyingPad2a[2];
    int spyingSpy; /* +0x2c, the netId of the spy its creation made, -1: none; the original kept the creation's cm
                      slot here until its run's stage 0 */
    char spyingPad30[8];
    int spyingFee; /* +0x38, the money the event's character pays for the spy */
    int spyingDays; /* +0x3c, the days of spying asked for */
  };
  struct
  { /* of the brawl event 26 (he_AllocBrawl / he_RunBrawl);
       HEEVENT.from is the building the thug is hired at and goes back to */
    int brawlPlace; /* +0x00, a building id from the event's message: the place the accusations name
                   (gv_Accuse), which must still exist when the watch's proof is sent */
    char brawlPad04[4];
    int brawlVictim; /* +0x08, the netId of the character beaten up (gm_FindChar; the run handler's
                    money moves and accusation name it) */
    char brawlPad0c[0x10];
    int brawlThug; /* +0x1c, the netId of the thug the spawn made, -1: none */
    int brawlCrime; /* +0x20, the id of the crime the accusation made (gv_Accuse) when the watch saw it, -1: none;
                       the original kept its pending cm requests' slot here (the spawn, the walk, the accusation) */
    int brawlMeet; /* +0x24, the id of the building the thug goes to: the victim's home, else one of
                  its buildings, else one of the gypsyFilter kinds near it */
    int brawlWatch; /* +0x28, the id of the watch event that caught the thug (HEDETECT.found, HEEVENT.patrolGuards /
                       patrolWait) */
    int brawlFee;   /* +0x2c, the money the event's character pays for it */
  };
  struct { /* of the building sale event 0x1b (HE_GEB_VERKAUFEN; he_AllocBuildingSale / he_RunBuildingSale); its
              asking price is HEEVENT.salePrice */
    int saleBld; /* +0x00, the id of the building for sale (HEEVENT.bldId) */
    char salePad04[8];
    int saleRounds; /* +0x0c, 0 at the start (the run handler looks for a buyer from 2 on) */
  };
  struct
  {                /* of the repair event 28 (he_AllocRepair / he_RunRepair):
                      the run handler raises the building's state (gm_ChangeBuildingCondition) by the
                      minutes passed since HEEVENT.workClock */
    int repairBld; /* +0x00, the id of the building repaired */
    int repairPoints; /* +0x04, the state points still to repair (the run handler counts them down) */
    char repairPad08[4];
    AITIME
    repairUntil; /* +0x0c, the planned end: 10 minutes per point, less for a higher ranked character */
  };
  struct
  {               /* of the inn meeting event 0x2a (HEEVENT has no name at
                     +0x04: a field there flips d3_CloneObject's bytes, the unit's lead comment) */
    int innInnId; /* +0x00, the inn building's id (gm_FindById) */
    AITIME
    innMeeting; /* +0x04, when the meeting is held: the hour set to a random 0x13 .. 0x16 */
    char innPad12[2];
    int innState; /* +0x14, 1 after the start, counted down by the run handler 0x542100 */
  };
  struct
  { /* of the duel challenge 0x46 (HE_BELEIDIGUNG_MSG; he_RunDuelChallenge) and the insult 0x47 (HE_BELEIDIGUNG;
       he_RunInsult): the challenge names its insult, the insult keeps the two texts of its letter */
    int challengeInsult; /* +0x00, of the challenge 0x46: the id of its insult event (he_FindEvent(1, 1, id)) */
    char insultPad04[4];
    unsigned short
        insultOccasion; /* +0x08, of the insult: its letter's first text (AIMSG.letter.text1, 0x1d6d + a roll),
                           the first value of the challenge's news 0x1d6b */
    unsigned short
        insultText; /* +0x0a, of the insult: its letter's second text (AIMSG.letter.text2, 0x1d76 + a roll), the
                       third value of that news */
    int insultMarks; /* +0x0c, of the insult 0x47, the port's: 1 while its partners' quarrel marks (flags1c8 0x400)
                        are this record's, set when it starts the quarrel: a declined or refused one leaves those of
                        another quarrel; 0 in its message */
  };
  struct { /* of the "RndGeselle" (a random journeyman) event (event 0x4a:
              its init 0x547ee0, run handler he_RunGeselle) */
    int geselleChrId; /* +0x00, the character the news goes to (gm_FindById's character) */
    int geselleBldId; /* +0x04, the building the journeyman is sent to (gm_FindById's building) */
    int geselleBldArg; /* +0x08, cm_SendChrGotoBuilding's third value with that building, also the
                      news box's jump target's second word */
    unsigned short geselleNewsId; /* +0x0c, the text id of the news */
    char gesellePad0e[2];
    int geselleHired; /* +0x10, the port's: the netId of the journeyman its hire made (cm_SendHire, in place),
                         -1 none; the original kept the hire's cm slot, which differs between machines */
  };
  struct { /* of the investment offer 0x55 (the BETEILIGUNG text command; he_RunInvestmentOffer) */
    char investmentPad00[0x4];
    int investmentFee; /* +0x04, the sum the message box asks to invest (5% of the character's worth,
                          HE_INVESTMENT_SHARE, TXT_H2_BETEILIGUNG), paid on yes */
  };
  struct
  { /* of the investment's return 0x56 (its init 0x5482c0, run handler he_RunInvestmentReturn) */
    unsigned char
        investmentWait; /* +0x00, the runs left before it pays, counted down */
    char investmentPad01[3];
    unsigned int
        investmentStake; /* +0x04, the sum invested: twice it or half of it is paid back */
  };
  struct
  { /* of the countdown event 0x51 (its init he_AllocNextDay, run
       handler he_RunRobberKnights): counted down once per run, 0 frees the event */
    unsigned char
        countdownRuns; /* +0x00, the runs left (the message's first word) */
  };
  struct
  { /* of the history comment event 0x52 (the KOMMENTARE text
       command ai_CommandComments posts message 0x52; its init he_AllocComment, run
       handler 0x548380) */
    int commentEntry; /* +0x00, the index into the history list (AIMSG.arg[0]) */
    int commentNext;  /* +0x04, the next index (entry + 1) */
  };
  struct
  { /* of the festival payouts event 0x53 (the FEST text command
       posts message 0x53; its init he_AllocTownFestival, run handler he_RunTownFestival) */
    char festPayoutPad00[0x4];
    int festPayoutBld; /* +0x04, -1 at the init (reasoned: no building; the run handler picks one per
                      character and keeps no event-level word, so nothing reads it back) */
  };
  struct { /* of the offspring event (its run handler he_RunOffspring) */
    float
        offspringProgress; /* +0x00, stage 0: the chance built up run by run; stage 1: the runs waited (to 3) */
  };
  struct { /* of the apprenticeship 0x5e (HE_BERUFSAUSBILDUNG; its alloc handler he_StartApprenticeship,
              run handler he_RunApprenticeship): the child e->chr learns a job */
    int apprenticeParent; /* +0x00, the netId of the parent who pays (AIMSG.apprenticeship.parent; gm_FindChar);
                             the rounds' cost goes to its AP events, the news 0x1a9c to it */
    unsigned char
        apprenticeJob; /* +0x04, the job the child gets at the end (cm_SendSetJob; its title
                 group picks the two abilities raised, the job title text 0x130 + it) */
    char apprenticePad05[3];
    int apprenticeCost; /* +0x08, the cost of a round (he_AddApEvent's cost, negated) */
    unsigned char
        apprenticeRounds; /* +0x0c, the round counter (he_StartApprenticeship clears it; 1 at the first
                    round, the third one moves the event to the state 1) */
  };
  struct { /* of the university 0x5f (HE_UNI; its alloc handler he_StartUniversity, run handler
              he_RunUniversity): the child e->chr studies in five steps */
    int universityParent; /* +0x00, the netId of the parent who pays (AIMSG.study.parent; gm_FindChar) */
    char universityPad04[4];
    int universityCost; /* +0x08, the cost of a step (he_AddApEvent's cost, negated) */
    unsigned char universitySkills
        [2]; /* +0x0c, the two skills each step raises (ai_ApplyTrialStep's index 0 .. 4) */
    unsigned char
        universitySteps; /* +0x0e, the steps taken (he_StartUniversity clears it; 5 end it) */
  };
  struct {                   /* of the training event 0x60 (its alloc handler
                                he_StartTraining, run handler 0x549aa0) */
    unsigned char trainBase; /* +0x00, the most the skill rises: 0x15 */
    unsigned char
        trainRange; /* +0x01, the random amount taken off it (util_Random), 2 * (2 + skill / 42 + 1) */
    unsigned char
        trainSkill; /* +0x02, the skill trained (AICHAR.skills index; AIMSG.training.talent, the talent
                   lcdom.c ai_TalentWindow names) */
  };
  struct
  { /* of the skill level-up event 0x6a's words: AIMSG.skillLevel's words as the
       event takes them over (its +0x58 at the tail's +0x00; its init he_StartSkillUp, run handler
       he_RunSkillUp) */
    unsigned char skillUpSkill; /* +0x00, the skill (AICHAR.skills index) */
    char skillUpPad01[3];
    int skillUpLevel; /* +0x04, its new level: below 6 the news 0x16e6 + level, else the skill's master news */
    int skillUpVariant; /* +0x08, one of six texts per skill (random(6), its init) */
  };
  struct { /* of the bard event 0x6b (its init he_StartBard, run handler
              he_RunBard; ai_BardWindow sells its song) */
    unsigned short
        bardRec; /* +0x00, the hmt record the song is about (hmt_GetSong) */
    unsigned short
        bardTextOff; /* +0x02, its text offset (hmt_SongTextId) */
    char bardPad04[4];
    int bardScript; /* +0x08, the id of the bard's script (barde_create.esc), -1: none */
  };
  struct { /* of the population event 0x6d (its init he_StartPopulation,
              run handler he_RunPopulation) */
    int populationCount; /* +0x00, the newcomers and the dead of this round */
    float
        populationChance; /* +0x04, the chance of the next newcomer (or death) */
    float populationStep; /* +0x08, what each failed draw takes off chance */
    int populationNewcomer; /* +0x0c, the netId of the newcomer created, -1: none (the port's: the original kept
                               the creation's cm slot, which differs between the machines) */
  };
  struct { /* of the lover event 0x6f ("Geliebte"; its init he_StartLover,
              run handler he_RunLover) */
    int loverKeeper; /* +0x00, the netId of the character who keeps the lover (and pays) */
    int loverLover; /* +0x04, the netId of the lover (flagged HE_LOVER_FLAG while it lasts) */
    int loverDays; /* +0x08, the days paid, 0 at the start */
    int loverPay;    /* +0x0c, what the keeper pays a day, 2 at the start */
    int loverAffairYear; /* +0x10, the year of the last affair (ai_MistressAffairWindow: once a year), -1 at
                            the start */
  };
  struct { /* of the "Dunkle Ecke" robbery event 0x74 (its init
              he_StartDarkCorner, run handler 0x54f160) */
    int darkCornerCarrier; /* +0x00, the netId of the carrier figure its creation made, -1: none; the original
                              kept the creation's cm slot here until its run's stage 0 */
    int darkCornerVictim; /* +0x04, the id of the victim building */
    int darkCornerRoom; /* +0x08, the objId of the inn's workroom (ob_WIRTSHAUS_ARBEITSRAUM) the carrier goes to and
                           the news jumps to (aip.c ai_FindDarkCornerTarget, the message's arg[2]) */
    int darkCornerTarget; /* +0x0c, the next target building, -1 at the start */
    int darkCornerSteps; /* +0x10, the robbery steps left, 5 + random(4) at the start */
    int darkCornerLoot; /* +0x14, the loot level 0 .. 3, 0 at the start */
    int darkCornerCursor; /* +0x18, the walk over the 0x100 buildings: the index it is at, random */
    int darkCornerStep; /* +0x1c, the walk's step, a random ai_RandomStrides entry */
  };
  struct
  { /* of the plague event 0x59 (he_BeginPlague, its run handler 0x54a020) */
    int plagueLeft; /* +0x00, counted down by the run handler at every infected target */
    int plagueWalk; /* +0x04, the walk over the 0x100 buildings: the index it is at, random at the start */
    int plagueStep; /* +0x08, the walk's step, a random ai_RandomStrides entry */
    char plaguePad0c[4];
    int plagueCarriers
        [4]; /* +0x10, the four carriers: the cm slots of their creation, then their ids (the port's: their
                ids at once, -1 none) */
    int plagueTarget; /* +0x20, the id of the building the carriers are sent to */
    int plagueHome; /* +0x24, the id of the start building, where they go back after each target */
  };
  struct
  { /* of the pickpocket gang event 0x61 (its alloc handler
       he_StartGang, run handler 0x54a7b0; the gang is HEEVENT.ids[0..5]) */
    int gangTargets
        [6]; /* +0x00, the buildings the members are sent to, -1 at the start */
    AITIME
    gangStart; /* +0x18, the start (sv_RefreshPanel's eight hours): after 0x1e0 minutes the gang is collected */
    unsigned char
        gangNext; /* +0x26, the member the run handler handles next */
    char gangPad27;
    int gangLeader; /* +0x28, the netId of the gang's leader */
    unsigned char
        gangMembers; /* +0x2c, the members the gang has (ids[] not -1) */
  };
  struct
  { /* of the protection money event 0x62 (its run handler
       0x54b1e0; the question event 0x63 he_RunProtectionAsk answers it); the
       collector is HEEVENT.chr */
    int protectionCollector; /* +0x00, the collector figure's netId */
    int protectionVictim; /* +0x04, the victim building's id (its owner pays) */
    int protectionAmount; /* +0x08, the protection money */
    int protectionAnswer; /* +0x0c, -1 open, 0 refused, 1 paid, 2 asked a player (the event 0x63) */
    int protectionHome; /* +0x10, the collector's building, which counts the money, -1: none */
    int protectionHomeRoom; /* +0x14, the room object there the collector goes back to */
  };
  struct { /* of the room upgrade event 0x1f (he_AllocRoomUpgrade / he_RunRoomUpgrade) */
    int upgradeBld; /* +0x00, the id of the building the room is built in (he.c shows its gfx info over it) */
    unsigned short
        upgradeGood; /* +0x04, the good being built in (AIMSG.roomUpgrade.good; lcdom.c ai_RoomUpgradeWindow) */
  };
  struct { /* of the promotion event 0x32 (he_AllocPromotion / he_RunPromotion) */
    int promoteCh; /* +0x00, the netId of the character promoted (gm_FindChar) */
    int dropSlot; /* +0x04, the cm slot handle gm_DropRank leaves, -1: none (he_AllocPromotion sets -1); the port's
                     -1, the drop applied in place */
  };
  struct { /* of the protection question event 0x63 (he_RunProtectionAsk) */
    int protectionAskEvent; /* +0x00, the id of the protection money event 0x62 it answers (he_FindEvent(1, 1, id)) */
  };
  struct { /* of the audit event 0x64 (he_StartAudit / he_RunAudit);
              the one who ordered it is HEEVENT.chr */
    int auditInspector; /* +0x00, the inspector figure's netId */
    int auditBld;       /* +0x04, the audited building's id */
    int auditHome;      /* +0x08, the building the inspector goes back to */
    int auditHomeRoom;  /* +0x0c, the room object there */
  };
  struct { /* of the patrol gathering event 0x65 (he_StartCountryPatrol /
              he_RunCountryPatrol; its figures are HEEVENT.ids[0..5]) */
    char gatheringPlace
        [0x20]; /* +0x00, the name of the scene object the figures gather at; an event 0x48 of
               another character at the same place is its opponent */
    int gatheringHome; /* +0x20, the building the figures go back to (the fight party's fight.attackerBld) */
    int gatheringHomeRoom; /* +0x24, the room object there */
    int gatheringParty; /* +0x28, the id of the fight party (cm_GetSlotValue), -1 at the start */
    int gatheringPartySlot; /* +0x2c, the cm send slot of the fight party (cm_SendNewParty) */
    unsigned char gatheringDc; /* +0x30, 0 at the start (no reader known) */
  };
  struct {         /* of the tutorial hint event 0x83 (its alloc handler
                      0x5679b0, run handler 0x567a80) */
    int hintEntry; /* +0x00, the index into he_Hints_arr the run handler is at */
  };
  struct { /* of the trade event 0xb (he_AllocTrade / he_RunTrade) */
    char tradePad00[4]; /* +0x00: HEEVENT.cart */
    int tradeBld; /* +0x04, the id of the building it trades at, then the next one it goes to */
    int tradeChr; /* +0x08, the trading character (its budget pays the buys) */
    int tradeSellBld
        [3]; /* +0x0c, per sell slot the building that buys its goods, -1: done */
    int tradeBuyBld
        [3]; /* +0x18, per buy slot the building to buy at, -1: done */
    unsigned short tradeSell[3]; /* +0x24, per sell slot the good, 0: none */
    unsigned short tradeBuy[3];  /* +0x2a, per buy slot the good, 0: none */
    int tradeBuyAmount[3];       /* +0x30, per buy slot the amount wanted */
    int tradeMoveSlot; /* +0x3c, the cm send slot of the last goods move (cm_SendExSellObject), -1: none (the
                          port's always: the move applies in place, he_b.c he_RunTrade) */
    int tradeMsgSlot; /* +0x40, the cm send slot of the move-on message 0xf, -1: none (the port's always) */
    unsigned char
        tradeTries; /* +0x44, HEEVENT.modes: the half-hour retries left for a buy that found nothing
                   (4 from the alloc handler when the character exists) */
    char
        tradeDeferred; /* +0x45, HEEVENT.flags: nonzero defers the move-on message (and the cart check) */
  };
  struct { /* of the production event (he_AllocProduktion 0x5690c0,
              he_RunProduktion) */
    unsigned short
        productionGood; /* +0x00, the good produced (an ai_Goods index) */
    char productionPadg[2];
    char productionPad04[4];
    float
        productionWorkLeft; /* +0x08, the work left on the current unit: starts at the good's work time
                         (AIGOOD.workTime), worn down by the work minutes, one unit made per work time */
    float productionAmount2; /* +0x0c, the same, set when a unit starts */
    int productionBld;       /* +0x10, the producing building's id */
    int productionStore; /* +0x14, the id of the object the goods are made in (kind 0x2a / 0x116: its list
                        holds the inputs, cm_SendMakeGoods' target) */
    int productionSlot; /* +0x18, the cm send slot of the last make / order message (cm_GetSlotState), -1: none;
                           the port's: what it did, he.h HE_PRODUCTION_SENT */
    int productionLacking; /* +0x1c, 1 once a shortage was reported (its news box event 0x11 is freed when the work
                              resumes) */
    float productionRate;  /* +0x20, (the owner's mean liking - 0.5) * 0.25 */
    unsigned char
        productionMinutes; /* +0x24, the work minutes since the workers were last rated (every 60) */
    char productionPad25[3];
    float
        productionStaff; /* +0x28, the workers' mean factor (health, skill, place), 1.0 at the allocation */
  };
  struct
  { /* of the search event 8 (he_AllocDepositSearch / he_RunDepositSearch) */
    unsigned short
        searchGood; /* +0x00, the good searched for (an ai_Goods index) */
    char searchPadg[2];
    int searchBld;   /* +0x04, the id of the building the workers belong to */
    int searchStore; /* +0x08, the id of the object the found goods go to */
  };
  struct { /* of the search event 9 (he_AllocNewDepositSearch / he_RunNewDepositSearch) */
    int newDepositBld; /* +0x00, the id of the building the workers belong to */
    int newDepositSource; /* +0x04, the id of the object searched (its list holds the kind 0x17 goods) */
    int newDepositStore; /* +0x08, the id of the object the found goods go to */
  };
  struct { /* of the new-occurrence debug event 0xa (its run handler
              he_RunNewOccurrenceMsg) */
    int occurrenceGood; /* +0x00, the goods index the bug text names (0x9a8 + 2 * good) */
  };
  struct { /* of the building construction event 0xd (its run handler
              he_RunConstruction, he_ShowConstruction) */
    int constructPayer; /* +0x00, the netId of the character paying for the building */
    int constructBldType; /* +0x04, the building kind id (HEEVENT.buildBldType), sent with the message 10 */
    int constructCarry; /* +0x08, the price paid in stage 0; from stage 6 on the work minutes carried over
                       to the next stage */
    int constructBld; /* +0x0c, the id of the building under construction (he_ShowConstruction) */
    int constructScript; /* +0x10, the id of the event script playing (evt_FindById), -1: none */
    int constructMinutes; /* +0x14, the work minutes per construction stage */
    int constructStages; /* +0x18, the last construction stage (HEEVENT.workTotal) */
    int constructStage; /* +0x1c, the stage reached, -1: not started (HEEVENT.argc8) */
    int constructSlot; /* +0x20, the cm slot of the payment / the building message (cm_GetSlotState); the port's
                          -1, both read in the run that sent them */
    unsigned char
        constructPlacing; /* +0x24, the "vg_" objects still being placed (HEEVENT.buildCount) */
    char constructPad25[3];
    D3VECTOR
    constructPos; /* +0x28, where the building stands (HEEVENT.buildPos) */
    char constructPad34[4];
    D3VECTOR constructRot; /* +0x38, its rotation */
    char constructModel
        [0x40]; /* +0x44, the building's group model file (the length reasoned: what fits in HEEVENT) */
  };
  struct
  { /* of the mission check event 0x4c (he_AllocMissionCheck / he_RunMissionCheck) */
    int missionCheckSlot; /* +0x00, the cm slot of the system message 8 that tells the mission's owner, -1: none */
  };
  struct
  { /* of the research event 0x95 (he_AllocRecipeResearch / he_RunRecipeResearch) */
    int recipeAlchemist; /* +0x00, the netId of the researching character */
    int recipeRecipe; /* +0x04, the recipe's id (the first word of ahm_RandomRecipe's record) */
    int recipeLeft; /* +0x08, the research minutes left (ahm_ResearchMinutes at the start) */
    int recipeTotal; /* +0x0c, the research minutes at the start */
    AITIME
    recipeWorked; /* +0x10, the clock the minutes worked are counted from */
  };
  struct
  { /* of the alchemist's daily laboratory event 0x98 (he_AllocAlchemistDay /
       he_RunAlchemistDay) */
    int ahmDayBonus; /* +0x00, nonzero: the next run adds a bonus to the alchemist's contentment
                    instead of the roll (0 at the start; he_LabIncident sets it to the mishap it ran) */
    int ahmDayPayloadB0; /* +0x04, a kind-specific payload word the alloc clears to -1 (none); no handler of
                        event 0x98 reads it, cm_SendExSetHE sends it in the event's data block */
    int ahmDayPayloadB4; /* +0x08, the second such word, -1: none */
  };
  struct
  { /* of the graveyard owner's haunting event 0x88 (the message's
       arg[0 .. 3]: am.c ai_ExecGraveyardOwner0, sv_t.c; he_AllocHaunting / he_RunHaunting) */
    int hauntHome; /* +0x00, the id of the victim's building the haunter goes to */
    int hauntVictim; /* +0x04, the netId of the character haunted */
    int hauntHaunter; /* +0x08, the netId of the character who haunts (the one selected), -1: none */
    int hauntPaid;     /* +0x0c, the money paid for it (the slider's amount) */
    int hauntWalkSlot; /* +0x10, the cm slot of the haunter's walk, -1: none */
  };
  struct
  { /* of the graveyard owner's "breath of decay" event 0x89 (the
       message's arg[0 .. 3]: am.c ai_ExecGraveyardOwner2, sv_t.c; he_AllocDecay / he_RunDecay) */
    int decayHome; /* +0x00, the id of the victim's building the agent goes to */
    int decayVictim; /* +0x04, the netId of the character it is against */
    int decayAgent; /* +0x08, the netId of the character who goes (the one selected) */
    int decayPaid; /* +0x0c, the price (sv_t.c: 4) */
    int decayAged; /* +0x10, 1 when the victim aged, 0 when it failed */
  };
  struct { /* of the secret room event 0x99 (am.c ai_ExecSecretRoom0 .. 3
              post it; he_AllocSecretRoom / he_RunSecretRoom) */
    int secretRoomTarget; /* +0x00, the id of the building the agent goes to (of the way 3: the spied
                         building of the spy hunted, or one ai_PickActionBuilding picks) */
    int secretRoomHome; /* +0x04, the id of the secret room's building: the agent is spawned there and
                       goes back to it */
    int secretRoomVictim; /* +0x08, the netId of the character the deed is against */
    int secretRoomAgent; /* +0x0c, the netId of the agent ("ASSASSIN", spawned by he_AllocSecretRoom) */
    int secretRoomWay; /* +0x10, 1 an attack, 2 an accusation, 3 a spy hunt ("Spy Killer"), 4 the domicile
                      event (am.c's ways 1, 2, 3, 0) */
    int secretRoomStrength; /* +0x14, of an attack the strength (he_SecretRoomAttack; the news 0x4007 + it) */
    int secretRoomSpyEvent; /* +0x18, of a spy hunt the id of the spying event followed, -1: none */
    int secretRoomHunting; /* +0x1c, of a spy hunt 1 while it follows a spy, 0 while it searches */
    int secretRoomWalkSlot; /* +0x20, the cm slot of the agent's spawn, then of its walk; -1: none */
    int secretRoomTries; /* +0x24, the port's: of a spy hunt the catch's tries at the spy followed
                            (he_SecretRoomCatchSpy), where the original counted them in secretRoomSpyEvent */
  };
  struct {        /* of the tips event 0x84 (its alloc handler 0x567b80,
                     run handler 0x567c00) */
    int tipEntry; /* +0x00, the index into he_TipOrder_gzu2 the run handler is at */
  };
  struct { /* of the new-worker event 0x6e (its alloc handler 0x565850,
              run handler 0x565940) */
    int newWorkerSlot; /* +0x00, the cm send slot of the hire message (cm_GetSlotState / cm_GetSlotValue); the
                          port's -1 (newWorkerChar) */
    int newWorkerChar; /* +0x04, the port's: the netId of the worker the alloc hired or made in place, -1 none */
    int newWorkerBld; /* +0x08, the id of the building that gets the worker (gm_FindBuildingById) */
    char newWorkerPad0c[4];
    int newWorkerShare; /* +0x10, the share of the reward paid to the building's owner, 0: none */
  };
  struct
  { /* of the daily routine event 0x3a (he_PostEvent3a posts
       it at the start of the day; its run handler he_RunRoutine walks ai_Chars) */
    int routineChrIdx; /* +0x00, the ai_Chars index of the last character sent (he_RunRoutine stores its loop
                      index here and clears it for the next stage), 0 at the allocation */
    int routineStep; /* +0x04, 3 at the allocation (reasoned: the unit's note calls it the routine step;
                    he_RunRoutine never reads it) */
  };
  struct {          /* of the auction event 0x67 (he_StartLeaseAuction /
                       he_RunLeaseAuction) */
    int auctionBld; /* +0x00, the id of the building auctioned */
    int auctionPrice; /* +0x04, the start price; a bidder must be worth at least as much */
  };
  struct { /* of the title ceremony event 0x69 (he_StartTitleCeremony /
              he_RunTitleCeremony; the player is HEEVENT.chr) */
    unsigned char
        titleTitle; /* +0x00, the title given: 2 the citizenship, 7 .. 9 the highest ones */
    char titlePad01[3];
    int titleCh;   /* +0x04, the netId of the character who gets it */
    int titleSent; /* +0x08, 1 once the title was sent as the character's field 0xd, 0 at the start */
  };
  struct
  { /* of the alchemist research event 0x96 (he_AllocResearchRecipe
       and its run handler he_RunResearchRecipe) and the training event 0x97; ahm_ResearchState reads
       Start / Amount, the event 0x95's words at +0x08 / +0x0c are recipeLeft / recipeTotal */
    int ahmResearchChr; /* +0x00, the id of the character researching (gm_FindChar) */
    int ahmResearchId; /* +0x04, the recipe / share researched (ahm_FindRecipe) */
    float
        ahmResearchProgress; /* +0x08, the progress of this round (ahm_ResearchProgress; the run handler adds it to the
                                share) */
    int ahmResearchAmount; /* +0x0c, the amount left (the run handler counts it down by the elapsed minutes) */
    int ahmResearchStart; /* +0x10, the amount the research started with (the minutes the progress is measured in) */
    AITIME
    ahmResearchClock; /* +0x14, the clock the elapsed minutes are measured from (ai_Clock) */
  };
  struct
  { /* of the plunder event 0x8a (its alloc he_AllocPlunder and run
       handler 0x5707a0): the buildings the character plunders one after the other */
    int plunderAgent; /* +0x00, the netId of the character who walks the round (the run handler finds it
                     with gm_FindChar, sends it to the buildings and names it in the message 0x8b) */
    int plunderAt;    /* +0x04, the index of the building being plundered */
    int plunderBld
        [5]; /* +0x08, the ids of the buildings to plunder (ai_PickActionBuildings' out) */
    unsigned short plunderVictims
        [5]; /* +0x1c, the character picked at each building (ai_PickPartnerRandomWalk's
           exclusion list: the run handler passes it with n = 4) */
  };
  struct { /* of the plunder offer 0x8b (the message's arg[0..3] from
              he_RunPlunder; its run handler 0x570cc0) */
    int plunderOffer
        [4]; /* +0x00, the deal he_PlunderTakePrice / he_PlunderFailNews take: [0] the client's
            netId (the plunder event's character), [1] the agent's, [2] the victim's,
            [3] the price */
  };
  struct
  { /* of the a master's production job 0x8c (its alloc handler
       0x570ef0 and run handler 0x571000; the workers are ids[0..3], the building from) */
    unsigned short
        masterworkGood; /* +0x00, the goods produced (an ai_Goods index; its name is the text 0x9a8 + 2 * good) */
    char masterworkPad02[2];
    float masterworkMade; /* +0x04, the units made so far, 0 at the start */
    int masterworkLeft; /* +0x08, the working minutes left, 0x168 at the start */
    AITIME
    masterworkSince; /* +0x0c, the time the last production step counted up to */
  };
  struct
  { /* of the grave care job 0x8d (the message's graveWork words
       from ai_GraveCare; its alloc handler 0x571550, run handler 0x571640; the worker is ids[0]) */
    float
        graveCareDone; /* +0x00, the care done so far, 0 at the start (handed to gv_OrderAdjustEntry at the end) */
    int graveCareSize; /* +0x04, the grave's size: the list of the building's graveyard (gv_ListEntry's i) */
    unsigned char graveCareEntry; /* +0x08, the entry in that list */
    char graveCarePad09[3];
    int graveCareLeft; /* +0x0c, the working minutes left, 0x1fe at the start */
    AITIME
    graveCareSince; /* +0x10, the time the last care step counted up to */
  };
  struct
  { /* of the pact's due day 0x8e (HE_PAKT_FRIST; its alloc handler he_AllocPactDue 0x571990, run handler
       he_RunPactDue 0x5719e0) */
    int pactDuePrice; /* +0x00, the amount the character pays when it can (cm_SendMoveGoods) */
  };
  struct { /* of the graveyard worker's theft 0x94 (the message's
              arg[0] from he_RunGraveyardWorkers; run handler 0x572fd0) */
    int graveTheftWorker; /* +0x00, the netId of the worker */
  };
  struct
  { /* of the training job 0x8f (the message's arg[0..2] from
       ai_SendFreeSpies; its alloc handler 0x571ac0, run handler 0x571c30) */
    int graveTrainingTrainee; /* +0x00, the netId of the character trained */
    int graveTrainingSkill; /* +0x04, the index of the skill trained (AICHAR.skills: 1, 2 or 4) */
    int graveTrainingObjId; /* +0x08, the id of the building's object it trains at (0x211), -1: none */
    AITIME
    graveTrainingUntil; /* +0x0c, the time the training ends: 3 hours after the first due time */
  };
  struct { /* of the meeting event 0x90 (its alloc he_AllocMeeting and
              run handler 0x5725b0) */
    int meetingBld; /* +0x00, the id of the building the meeting is held in */
    int meetingRadius; /* +0x04, the radius kind of the disease spread (he_SpreadMeetingDisease's radiusKind), capped
                          at 2 */
    int meetingKind; /* +0x08, the kind of the meeting (he_SpreadMeetingDisease's kind), capped at 2 */
    int meetingRounds; /* +0x0c, the rounds held (the run handler holds up to 4) */
  };
  struct {                /* of the meeting scene object event 0x91 (its alloc
                             handler he_AllocMeetingScene and run handler 0x5726b0) */
    int meetScenePartner; /* +0x00, the id of the partner event 0x90 the scene is shown for */
    char meetScenePad04[4];
    int meetSceneKind; /* +0x08, the meeting kind: 2 / 1 / other loads the big / middle / small script */
  };
  struct
  {                    /* of the grave lease offer event 0x92 (the message
                          0x92 lease gv_GraveyardTurn posts; its run handler 0x572a50 and the answer
                          0x5728d0) */
    int graveLeaseBld; /* +0x00, the graveyard building's id */
    int graveLeaseSize; /* +0x04, the size of the grave the order names, an index into ai_GraveNames (of the
                      master exam's order 0x93 too: he_ExamCancelled passes it as the order's size) */
    unsigned char
        graveLeaseEntry; /* +0x08, the grave entry the order names (gv_OrderSetGraveHolder's entry, a byte) */
    char graveLeasePad09[3];
    int graveLeasePrice; /* +0x0c, the lease price (gv_LeasePrice) */
    unsigned short
        graveLeaseYears; /* +0x10, the years the lease is extended by (10) */
  };
  struct
  { /* of the gypsy event 0x9d (its alloc he_AllocGypsyApproach,
       run he_RunGypsyApproach; he_GypsyApproach dispatches the approach) */
    int gypsyApproach; /* +0x00, the approach he_GypsyApproach dispatches (0 disease .. 5+ slowdown) */
    int gypsyFigure; /* +0x04, the netId of the gypsy character (gm_FindChar) */
  };
  struct { /* of the gypsy curse event 0x9e (the message 0x9e
              he_GypsyCurse posts: arg[0] at +0x00, arg[1] at +0x04; its alloc
              he_AllocGypsyCurse, run he_RunGypsyCurse) */
    int curseGypsy; /* +0x00, the netId of the gypsy character the curse pays, -1: the cursed
                   character is the gypsy himself (he_GypsyCurse sends -1 then) */
    int curseCursed; /* +0x04, the netId of the cursed character (he_GypsyCurse's arg[1]) */
  };
  struct { /* of the theatre play 0xa0 (its alloc he_AllocTheaterPlay, run he_RunTheaterPlay and the takings
              he_TheaterTakings) */
    unsigned int
        theaterPlay; /* +0x00, the play staged, its title TXT_MN_THEATERSTUECK_HEAD + it (below 4 / 7 raises the
                        takings' bar; compared unsigned): the message's arg[0], the slider's value ai_TheaterWindow
                        sends */
  };
  struct
  { /* of the circus show event 0xa1 (its alloc he_AllocMeeting4, run
       he_RunCircusShow and the room query he_FindMeetingRoom); the four figures are HEEVENT.ids */
    int circusIncome; /* +0x00, the income of the meeting (he_CircusShowIncome adds to it) */
    int circusTimeLeft; /* +0x04, the show's time left (0xf0, 0x78 less per round); > 0: the room is looked up
                           (he_FindMeetingRoom) */
    int circusStop; /* +0x08, cm_SendChrStop's argument */
    char circusPad0c[4];
    int circusStart; /* +0x10, the index into circusClasses the room query starts at (he_AllocMeeting4:
                    0, one more per round) */
    union {
      struct {
        unsigned short circusClasses
            [4]; /* +0x14, the building classes the room query hands to gm_BuildQuery
                (key 5), picked by he_AllocMeeting4 from 7 / 0x16 / 0xf / 0xa */
        unsigned short circusObjs
            [4]; /* +0x1c, the meeting object ids (he_CircusShowIncome fills the first free one) */
      };
      /* clang-format off */
      unsigned short circusRoomKeys[5];   /* +0x14, the classes as he_FindMeetingRoom reads them: its index
                                         (circusStart, then n % 4 + 1) reaches 4, the word after the classes,
                                         circusObjs[0] (@original: the bytes of the original's off-by-one) */
      /* clang-format on */
    };
    int circusBld; /* +0x24, the id of the building the show is at (he_RunCircusShow), -1 at the allocation */
  };
  struct { /* of the ransom demand event 0x3e (he_RunRansom's message 0x3e) */
    int ransomDemandVictim; /* +0x00, the netId of the kidnapped character (gm_FindChar), who is asked to pay */
    int ransomDemandMaster; /* +0x04, the netId of the guild's master (gm_FindChar), who is paid */
    int ransomDemandRansom; /* +0x08, the ransom */
  };
  struct { /* of the burglary event 0x3f (he_AllocBurglary / he_RunBurglary);
              the gang is HEEVENT.ids */
    char burglaryPad00[4]; /* +0x00: HEEVENT.targetBld */
    int burglaryGuild; /* +0x04, the id of the thieves' guild the gang comes from */
    int burglaryCrime; /* +0x08, the id of the crime the accusation made (gv_Accuse) when the watch saw it, -1: none;
                          the original kept the accusation's cm slot, the port reads it in the run that sent it */
    int burglaryWatch; /* +0x0c, the id of the patrol event 0x43 that saw it (HEDETECT.found) */
    int burglaryGuardBld; /* +0x10, that patrol's start building (patrolStart), which counts the reward */
  };
  struct { /* of the building spying event 0x40 (he_AllocDueInOne /
              he_RunBuildingSpying); the spies are HEEVENT.ids */
    char bldSpyPad00[4]; /* +0x00: HEEVENT.targetBld */
    int bldSpyHome; /* +0x04, the id of the spies' building (its owner is told), where the report goes */
  };
  struct
  { /* of the ambush event 0x48 (he_AllocAmbush / he_RunAmbush): the
       gang (HEEVENT.ids) lies in wait at a scene object for passing transports */
    char ambushPlace
        [0x20]; /* +0x00, the name of the scene object the gang waits at (a name with "STADT":
               the fight's variant flag 8) */
    AITIME
    ambushUntil; /* +0x20, the time it gives up (the alloc handler: 48 hours ahead) */
    char ambushPad2e[2];
    int ambushPartySlot; /* +0x30, the cm send slot of the fight party (cm_SendNewParty) */
    int ambushParty; /* +0x34, the id of that party (cm_GetSlotValue; cm_PartyById) */
    unsigned int ambushSkill; /* +0x38, the gang's mean skills[2] */
  };
  struct { /* of the fire event 0x4e (he_AllocFire / the run handler
              0x5644e0), laid out as the storm event's (HEEVENT.stormBlds) */
    int fireBlds
        [16]; /* +0x00, [0] the burning building's id (the message's, else a random pick),
             [1 ..] the buildings within radius of it, -1: none */
    int fireCenter; /* +0x40, the id of the building of blds[0] */
    int fireRadius; /* +0x44, the distance a neighbour building must be within (the message's value) */
  };
  struct
  { /* of the storm (WIRBELSTURM) event 0x50 (he_AllocStorm / he_RunStormEvent) */
    int stormBlds
        [16]; /* +0x00, the ids of the 16 buildings its alloc handler collected, [0] the target,
             -1: none */
    unsigned char
        stormDue; /* +0x40, nonzero: the run handler damages the buildings once, then clears it */
    char stormPad41[3];
    int stormRadius; /* +0x44, the distance a follower building must be within (the message's value,
                    1000: AIMSG.disaster.radius of the WIRBELSTURM command) */
    char stormPad48[0xc];
    int stormW100; /* +0x54, 0 at the allocation (no reader known) */
    int stormW104; /* +0x58, 0 at the allocation (no reader known) */
  };
  struct {       /* of the burning event 0x4f (its alloc handler he_AllocBurn,
                    its run handler 0x5649b0) */
    int burnBld; /* +0x00, the id of the burning building (the message's arg[0]) */
    int burnDuration; /* +0x04, the burning time (the message's arg[1]), scaled by the alloc handler */
    unsigned char
        burnState; /* +0x08, the run handler's state, 0 at the start */
    char burnPad09[3];
    int burnHelpers
        [16]; /* +0x0c, the netIds of the characters the run handler sends to fetch water
             (cm_SendChrGotoBuilding "Brand"), -1: none */
    int burnFire; /* +0x4c, the id of the fire event 0x4e whose message 0x4f started it (AIMSG.srcEvent) */
    unsigned
        burnVoiceAt; /* +0x50, the last "Brand_Zerstoert" voice (the port's: tb_GameTicks; the original's tb_Calls) */
    char burnPad54[4];
    unsigned char
        burnNews; /* +0x58, nonzero: the owner gets the message box (the message's extraFlag) */
  };
  struct { /* of the effect event 0x76 (he_StartEffectEvent / he_RunEffectEvent; the effect
              message 0x76's words 0x54 further) */
    int effectBld; /* +0x00, the id of the building the effect is shown on (AIMSG.effect.target) */
    char effectPad04[4];
    AITIME effectEnd; /* +0x08, the end time: now + the duration of effectGood */
    unsigned short
        effectGood; /* +0x16, the Domizil table id (ai_FindUsableGood, AIMSG.effect.good) */
  };
  struct { /* of the healing event 0x6c (he_AllocHealing / he_RunHealing) */
    int healCharId; /* +0x00, the netId of the character healed (gm_FindChar) */
    unsigned
        healAmount; /* +0x04, the health left to heal, 200 at the allocation (the run's step takes it down) */
    AITIME healEnd; /* +0x08, the next run (sv_RefreshPanel measures the progress to it) */
    char healPad16[2];
    int healRoom; /* +0x18, the room object the character is sent to (gm_FindObjectInst), -1: none */
  };
  struct {       /* of the kill-player event 0x72 (its alloc handler 0x565d10,
                    run handler he_RunKillPlayer) */
    int killChr; /* +0x00, the netId of the character to die (gm_FindChar) */
    int killParty; /* +0x04, the id of its funeral party (cm_PartyById), -1: none */
    int killSlot; /* +0x08, the cm send slot of the party (cm_SendNewParty), -1: none */
  };
  struct { /* of the night watchman event 0x73 (its alloc handler
              he_AllocNightWatch, run handler he_RunNightWatch) */
    int nightWatchSpeaker; /* +0x00, the voice source of the announcements (snd_QueueVoice's first argument) */
  };
  struct
  { /* of the robbery event 0x75 (he_AllocDueInOne / he_RunRobbery),
       laid out as the burglary's HEEVENT.burglary*; the gang is HEEVENT.ids */
    int robberyTarget; /* +0x00, the id of the building raided */
    int robberyHome; /* +0x04, the id of the gang's building, where it goes back to */
    int robberyCrime; /* +0x08, the id of the crime the accusation made (gv_Accuse) when the watch saw it, -1: none;
                         the original kept the accusation's cm slot */
    int robberyWatch; /* +0x0c, the id of the patrol event 0x43 that saw it (HEDETECT.found) */
    int robberyGuardBld; /* +0x10, that patrol's start building (patrolStart), which counts the reward */
  };
  struct
  { /* of the search events 0x14 / 0x15 (the two trade search windows count them) */
    unsigned char
        groupSize; /* +0x00, how many characters search: rank1Count + rank2Count (ls_FixupAfterLoad
                  recounts it after a load) */
    char groupPad01;
    unsigned short groupGood; /* +0x02, the good searched for */
  };
  struct
  { /* of the trial-punishment events 0x5b (the fine, he_RunFinePayment) and 0x5c (the
       pillory, he_RunPilloryPunishment; their alloc handler he_AllocPunishment) */
    int punishAmount; /* +0x00, the amount of each payment (the message's first argument): taken from
                     the character by the fine, the negated income of the pillory's AP event */
    int punishPaymentsLeft; /* +0x04, the payments left (the message's second argument), counted down */
  };
  struct
  { /* of the simulation events 0x66 (he_RunAccidentSim), 0x68 (the inn) and 0x70 (the
       disease twin of 0x66); their alloc handlers clear them */
    int simCursor; /* +0x00, the ai_Chars index the next run starts at */
    int simStep; /* +0x04, the stride through ai_Chars, one of 16 numbers prime to 0x300; 0: not
                started (the next run picks one and a random cursor) */
    int simDone; /* +0x08, the characters visited this round */
  };
  struct
  { /* of an event that orders a transport (HEEVENT.transportOrder): the building ids it
       names, which he_AllocTransport moves to a replaced goal */
    char orderPad00[4];
    int orderGoalBld; /* +0x04, the building the trade goes to next (tradeBld) */
    char orderPad08[4];
    int orderSellBld[3]; /* +0x0c, the buildings the sell stops are at (AIMSG.dst[0 .. 2], as tradeSellBld) */
    int orderBuyBld[3];  /* +0x18, the buildings the buy stops are at (AIMSG.dst[3 .. 5], as tradeBuyBld) */
  };
