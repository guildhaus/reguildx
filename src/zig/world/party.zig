//! The scene parties: a council session, a trial, a duel, a wedding, an auction, a fight and the other gatherings
//! whose cutscene the members watch together (src/cmscene.c, src/cmfight.c). A party is posted whole as a message
//! (cm_SendNewParty) and stored in a free record by every machine (cm_AllocParty).

const Clock = @import("clock.zig").Clock;

pub const count = 96;

/// What a party's kind keeps from +0x7c; the kinds' share its bytes.
pub const KindData = extern union {
    pub const c_anonymous = .{"sentence"};

    /// of an execution or a duel
    sentence: extern struct {
        /// written by gv_PassSentence with a random 0 .. 4; read signed (cm_RunDuel, cm_RunExecution)
        variant: i8,
        /// of an execution: 1, the aftermath sends no notes (cm_ExecutionAftermath; ai_CommandExecution sets it,
        /// gv_PassSentence clears it)
        quiet: u8,
    },
    /// of a wedding party: the id of the offer event (HEEVENT.id) that made it
    event_id: i32,
    /// of a trial: the state its crimes were handed over in (cm_CheckTrial opens them again with
    /// cm_SendHandOverCrimes)
    crime_state: i32,
    /// of an auction (kind 10, cm_RunAuction)
    auction: extern struct {
        /// the id of the building auctioned (gm_BuildQuery 1, 1)
        building: i32,
        /// the start price
        price: i32,
    },
    /// of a fight (kind 3, posted by he.c's raid / ambush events; cm_RunFight, cm_SetupFightScene, cm_FightRecord)
    fight: extern struct {
        /// CM_FIGHT_*: what led to the fight; picks the scenario, voices and aftermath
        flags: u8,
        pad7d: [3]u8,
        /// the netIds of the defending fighters (up to six living characters whose building, AICHAR.workplace, is
        /// the one raided), -1: none
        defenders: [16]i32,
        /// the netIds of the attacking fighters (up to six raiders), -1: none
        attackers: [16]i32,
        /// the objIds of the carts in the fight (an ambush raids them, he_RunAmbush), -1: none
        carts: [3]i32,
        /// the id of the attackers' start building: its role picks the attacker voices
        attacker_bld: i32,
        /// the carts' escort: the arming kind ai_ArmGateGuards keeps (0 none, 1 .. 3); the AI side of a won raid
        /// takes the loot when random 0 .. 4 is above it
        escort: i32,
    },
};

/// A scene party record of cm_Parties_arr, id -1 when free; a fight is one too (cm_RunFight's record,
/// cm_FightRecord).
pub const Party = extern struct {
    pub const c_name = "CMPARTY";
    pub const c_anonymous = .{"kind_data"};
    pub const c_by_value = true;

    id: i32,
    /// 1: this machine runs the party's cutscene once its hour has come (cm_UpdateParties; an invitation accepted,
    /// he_c.c); this machine's own
    runs_here: i32,
    kind: u8,
    pad09: [3]u8,
    /// the netId of the player's character who holds it (gv_PassSentence, he.c); of a fight the player whose fight
    /// it is (cm_FightOwner)
    host: i32,
    pad10: [4]u8,
    /// what the party is about, -1 none: of a fight the defender's building (its type picks the scenario, its role
    /// the defender voices), of an auction or a bankruptcy the building sold, of a sale (kind 11) the object, of a
    /// party at a building that one (CM_PARTYF_AT_BUILDING)
    target_id: i32,
    /// when it takes place (ai_Clock plus some hours)
    time: Clock,
    /// CM_PARTYF_*
    flags: u8,
    pad27: u8,
    /// 0 until the ready message 0x59 arrives (cm_ExCutsceneReady), then 1: no more ready check before its time
    /// (cm_UpdateParties)
    ready: i32,
    /// the form the local run prints the members' texts in (d2_SetForm); this machine's own
    form: i32,
    /// the number of members (cm_AddPartyMember: at most 16)
    used: u8,
    pad31: u8,
    /// counts the record's reuses: a reference to it (a send slot's, CM_SLOT_PARTY) stops resolving once it is
    /// cleared
    generation: u16,
    /// the members' netIds (-1 for one removed, cm_RemovePartyMember); of a fight the leading characters, [0] the
    /// attacker (cm_FightAttacker), [1] the defender (cm_FightDefender); cm_MemberStates[i] is the member state of
    /// members[i]
    members: [16]i32,
    /// of a wedding party (he.c's offer event): the offer's kind (HEEVENT.trial.at.kind)
    offer_kind: u8,
    pad75: [3]u8,
    /// the random seed the scene runs with (cut_RandSeed)
    seed: u32,
    kind_data: KindData,
};

/// the answer slots of a run
pub const answers = 16;
/// the words of a run's own state: a kind that asks in phases (the trial, the auction) keeps there what it settled
/// in those before
pub const state_words = 32;

/// The shared run of the party record of the same place in cm_Parties_arr (cmscene.c): its answers, its phases and
/// what they settled.
pub const Run = extern struct {
    pub const c_name = "CMPARTYRUN";

    /// the party's while not CM_RUN_NONE: a record ended or taken since drops it
    id: i32,
    /// CM_RUN_*
    stage: i32,
    /// a kind that asks: the game's tick (tb_GameTicks) its answers are taken until
    deadline: u32,
    /// the answer slots it waits for, a bit each
    asked: u32,
    /// those done
    answered: u32,
    /// by slot, CM_NO_ANSWER none yet
    answers: [answers]i32,
    /// a kind that asks in phases: the one whose answers are taken, from 0
    phase: i32,
    /// the party's generator (cut_RandomState, cm_CutRandom) between its phases, from its seed
    rnd: u32,
    /// the kind's: what its phases settled
    state: [state_words]i32,
};
