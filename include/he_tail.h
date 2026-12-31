/* The kinds' own fields over an event's tail (HEEVENT.tail, src/zig/world/event.zig): the message's words from
   its +0x58, as he_CreateEvent copies them, message 0x1d sends and takes them (cm_SendExSetHE / cm_ExSetHE) and the
   save writes them (ls.c), and each kind's own record over them (he.c's event handlers, the lc units' windows). The
   offsets count from the tail's start. Members of a union, no header of its own: world.h includes it in HEEVENT's
   tail; its types come from he_tail_types.h. */
  struct {
    union { /* +0x00..+0x3f: the generic words, or a kind's own record over them */
      struct {
        union {
          int cart; /* +0x00, the tail's first word, where the save reads it from (ls.c) */
          int ownerCh; /* +0x00, of an event 0x24 (and others: 0x26, 0x33, 0x6c) the netId of the character it is for
                          (ai_DecideChangeProfession skips a character that has one; the handlers find it with
                          gm_FindChar) */
        };
        union {
          int salePrice; /* +0x04, of a building sale event 0x1b the asking price (ai_BuyBuildingWindow
                            shows it, the buyer's money must cover it) */
          int id2; /* +0x04, a second id: of the business check (kind 100) its building, as sv_SpeakPicked looks
                      it up */
        };
        char padb4[4];
        int unkb8; /* +0x0c, a job-kind specific payload word: of a harvest job (0x28) the
                      plant it works (veg_FindPlantId, ai_SendJobOrders), else a counter / an
                      id / a news id (he.c per kind); no single role name */
        int wordbc; /* +0x10, a job-kind specific word */
        int wordc0; /* +0x14, a job-kind specific word */
        int workTotal; /* +0x18, a job-kind specific word */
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
  struct { /* of the offspring event (its run handler he_RunOffspring) */
    float
        offspringProgress; /* +0x00, stage 0: the chance built up run by run; stage 1: the runs waited (to 3) */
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
  struct { /* of the protection question event 0x63 (he_RunProtectionAsk) */
    int protectionAskEvent; /* +0x00, the id of the protection money event 0x62 it answers (he_FindEvent(1, 1, id)) */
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
