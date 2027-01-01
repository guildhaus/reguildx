//! The fights (src/cmfight.c, docs/simulation.md, the fight between machines): a store per fight slot and the idle
//! store, each with a fight's state, its copies of the fighters and their members' orders. Its scene, its bodies
//! and its objects are each machine's, in the fight's View beside its store (cmfight.c CMFIGHTVIEW).

const Party = @import("party.zig").Party;
const Character = @import("character.zig").Character;

/// the fight slots, one per human player, and the idle store (cmfight.c CM_FIGHT_IDLE); the store of a shown
/// fight's end is each machine's own (cmfight.c cm_KeptStore)
pub const store_count = 8 + 1;
/// a fight's fighters, the members' records (CMPARTY.members) and their orders each
pub const fighter_count = 32;
pub const member_count = 16;
/// the carts' goods a fight shows, 3 per cart
pub const ware_count = 3 * 3;
/// the most cells of a fight's walk map: the bound of a scene's saved ground (ch.c ch_arGround1)
pub const ground_cells = 256 * 256;
/// the most goods lines of the end's bookings
pub const end_goods = 48;

/// A fighter's current order in his member's state (messages 0x50 / 0x51 copy one whole); also the fighter's part of
/// a fight command (message 0x55, G17FIGHTMSG.slot: the fighter, the command's activity, its target, the place
/// attacked and whether a blow was struck).
pub const FightOrder = extern struct {
    pub const c_name = "CMFIGHTORDER";
    pub const c_pack = 1;
    pub const c_by_value = true;
    pub const c_anonymous = .{ "aim", "outcome" };

    /// the character's netId, -1 a free slot
    char_id: i32 align(1),
    /// 0 frees the slot; message 0x51 updates only an order in the same state
    state: i32 align(1),
    /// the send slot of the order's message, -1 none
    order_slot: i32 align(1),
    /// the order's first step is under way: the walk to its cell ordered, the throw's cell fixed
    step_sent: u8,
    pad0d: [3]u8,
    aim: extern union {
        pub const c_anonymous = .{"target"};

        target: extern struct {
            pub const c_pack = 1;
            /// in state 2 the netId of the partner the fighter turns towards, 0 for an attack on a ground cell;
            /// in states 1 / 3 / 7 with x the cell walked to; a fight command's target
            state_arg: i32 align(1),
            /// in state 2 the ground cell attacked, where a pot or a bomb is thrown
            x: i32 align(1),
            z: i32 align(1),
            /// the fighter holds his place (formations 1 .. 3): he does not walk to his target
            held: u8,
            /// in state 2 the fighter turns towards state_arg; a fight command's blow struck (a bomb thrown)
            turn: u8,
        },
        /// in states 4 / 6 the name of the dummy object gone to; a fight command's escape dummy
        dummy: [16]c_char,
    },
    outcome: extern union {
        pub const c_anonymous = .{ "blow", "cell", "store" };

        /// state 2 and a fight command
        blow: extern struct {
            pub const c_pack = 1;
            /// the blow lands (the pot is laid)
            hit: i32 align(1),
            damage: i32 align(1),
            /// the target's new health offset
            target_health: i32 align(1),
        },
        /// state 4: the cell walked to near the dummy
        cell: extern struct {
            pub const c_pack = 1;
            cell_x: i32 align(1),
            cell_z: i32 align(1),
        },
        /// state 6: the goods store's cell walked to and the step: 0 to the dummy, 1 to the store, 2 back
        store: extern struct {
            store_x: u8,
            store_z: u8,
            store_step: u8,
        },
    },
};

/// A party member's state in a running party: a fight's orders, a council member's vote, a duel's round. The
/// cutscenes' are cm.c's cm_MemberStates, a fight's its store's.
pub const MemberState = extern struct {
    pub const c_name = "CMMEMBERSTATE";
    pub const c_pack = 1;
    pub const c_by_value = true;
    pub const c_anonymous = .{"kind_data"};

    pad00: [4]u8,
    ready: i32 align(1),
    valid: i32 align(1),
    /// its text is printed (cm_ShowPartyTexts)
    text_shown: i32 align(1),
    /// the member's netId (CMPARTY.members)
    member_id: i32 align(1),
    /// in a session the member's answer text
    text: [0x80]c_char,
    kind_data: extern union {
        /// of a fight
        entries: [member_count]FightOrder,
        /// of a council session or a trial's plea
        session: extern struct {
            pub const c_pack = 1;
            pub const c_anonymous = .{"given"};

            /// mode 1: 0 yes, 1 no, 2 abstain; mode 2: the netId voted for; -1 none
            answer: i32 align(1),
            given: extern union {
                /// how it was given (1 / 2 pick the remark texts)
                click: i32,
                /// of a trial's plea: the amount
                amount: f32,
            } align(1),
            /// a present member without a vote
            observer: i32 align(1),
        },
        /// of a duel: the round the player chose (2 insult, 3 roll, 4 pistol shot)
        duel: extern struct {
            round: u8,
        },
    },
    /// a fight's start dialog: 0 settled, 1 not
    result: i32 align(1),
    /// the loot of a settled fight
    loot_value: i32 align(1),
};

/// A cart's good in the fight and who holds it (cmfight.c cm_WareHolder): a character's id, or the fight's own.
pub const Ware = extern struct {
    pub const c_name = "CMFIGHTWARE";

    obj_id: i32,
    holder: i32,
};

/// A fight's run.
pub const Sim = extern struct {
    pub const c_name = "CMFIGHTSIM";

    /// CMFIGHTPHASE (cm.h)
    phase: i32,
    /// the last fight built, kept after its end for its presentation
    party_id: i32 = -1,
    /// the simulation's ticks since its start
    clock: u32,
    /// the clock of the computers' next orders (cm_GiveFightOrders)
    orders_at: u32,
    /// the start dialog settled it: no fight
    settled: i32,
    /// the start dialog's loot (cm_FightLootValue), -1 a refused offer
    loot: i32,
    n_wares: i32,
    wares: [ware_count]Ware,
};

/// What a fight booked, by its party's record until another party takes the record (cmfight.c cm_FightOutcome).
pub const Outcome = extern struct {
    pub const c_name = "CMOUTCOME";

    /// 0 none
    set: i32,
    party: i32 = -1,
    winner: i32,
    loot: i32,
    n_health: i32,
    /// netId and the health carried back, each fighter's
    health: [2 * fighter_count]i32,
    n_lost: i32,
    /// the netIds of the fighters whose weapons were lost
    lost: [fighter_count]i32,
    /// the capture's choice, -1 none
    end: i32,
    /// the loot, robbery or bounty the end booked
    end_value: i32,
};

/// The end as every machine booked it (cm_FightFinish), which the end dialog shows.
pub const End = extern struct {
    pub const c_name = "CMFIGHTEND";

    booked: i32,
    /// the capture: the attacker's answer or the computer's roll, -1 none
    choice: i32,
    /// the robbery's share of the defender's money
    money: i32,
    n_goods: i32,
    /// the robbery's goods: id, count
    goods: [end_goods][2]i32,
    n_cart: i32,
    /// the carts' goods before the end: id, count, holder
    cart: [end_goods][3]i32,
};

/// A bomb laid in a fight (cm_LayBomb).
pub const Bomb = extern struct {
    pub const c_name = "CMBOMB";

    /// 0 a free slot
    laid: i32,
    /// the fight's clock when it was laid
    time: u32,
    /// where it lies
    x: f32,
    y: f32,
    z: f32,
};

/// A fight's store.
pub const Fight = extern struct {
    pub const c_name = "CMFIGHT";

    sim: Sim,
    /// the party record as the fight opened, its gone characters dropped
    rec: Party,
    /// the copies of the fighters
    fighters: [fighter_count]Character,
    /// the members' orders, the fight's own
    orders: [member_count]MemberState,
    /// the sides' leaders and the winner's side, by their sideId (cmfight.c cm_SideId), 0 none
    attacker: u32,
    defender: u32,
    winner: u32,
    /// the fight's generator (cm_CutRandom while its code runs)
    rng: u32,
    /// the flags the scene's dummies got (cm_PlaceFlagObjects)
    n_flags: i32,
    /// by flag: the fighter who took it, his place in fighters plus 1, 0 none
    holders: [fighter_count]i32,
    bombs: [fighter_count]Bomb,
    /// the defender's building's strength in a raid
    defense_factor: f32 = 1.0,
    /// single player's pause
    paused: i32,
    /// the fight's order clock (cm_RunCutOrders)
    order_ticks: i32,
    /// what the running fight books (cm_OutcomeBegin .. cm_OutcomeDone)
    outcome: Outcome,
    /// its walk map's size as built, 0 none
    ground_size: i32,
    /// its walk map's ground types as built (cm_FightGround), which its path searches restore
    ground: [ground_cells]i32,
    end: End,
};
