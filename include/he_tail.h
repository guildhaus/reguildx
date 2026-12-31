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
    };
    char pad40[4];
    unsigned char
        modes; /* +0x44, of a kind 0x11 bit 0x40: the game pauses while its event window is active (he_PickActiveEvent)
                  */
    signed char
        flags; /* +0x45, a flags byte (nonzero defers the trade message posting; the bits are unknown) */
    char pad46
        [0x5a]; /* +0x46..+0x9f: the rest of the message's words */
  };
