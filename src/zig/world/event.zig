//! The events: the jobs, errands and happenings the AI messages start (he_CreateEvent), each run by its kind's
//! handlers until it frees itself. he_Evts holds two pools: the shared kinds' records, which every machine makes and
//! runs alike, and after them each machine's own (its display: the news boxes, the reaper).

const std = @import("std");
const Clock = @import("clock.zig").Clock;

/// the shared kinds' pool (include/he.h he_KindShared), the first records of he_Evts
pub const shared_count = 0x400;
/// each machine's own kinds' pool after it
pub const local_count = 0x400;
pub const count = shared_count + local_count;

pub const Event = extern struct {
    pub const c_name = "HEEVENT";
    pub const c_anonymous = .{ "message_words", "members", "kind_data" };
    pub const c_includes = .{"he_tail_types.h"};
    /// a record of the local pool takes a slot of each machine's own
    pub const netsum_local = .{"generation"};

    /// the message type it was made from, 0 a free record
    kind: u8,
    /// ai_Ids.next_event_id at its creation, which the messages name it by
    id: i32,
    /// the ai_Chars index of the character it is for, 0xffff none (cm_ExAddCrime: of a kind 0x18 the witness told
    /// of the crime)
    char_id: u16,
    /// that character's netId, -1 none (the message's `to`)
    char_net_id: i32,
    /// the message's fromId
    from_id: i32,
    message_words: MessageWords,
    start: Clock,
    /// the end of the kinds whose length is fixed at the start; of the others when they are due
    end: Clock,
    /// the clock the kind's work was last counted to (gm_WorkMinutesBetween counts from it): of the extraction,
    /// production, renovation, cart repair, training, grave training and market step
    work_clock: Clock,
    /// how far the kind's handlers have run it; the lc units show progress only from a kind's timed stage on
    stage: i32,
    /// the message's options (include/he.h HE_OPT_*)
    opts: u8,
    generation: u16,
    members: Members,
    kind_data: KindData,

    pub fn netsumVariant(e: *const Event, comptime field: []const u8) ?[]const u8 {
        const eql = std.mem.eql;
        if (comptime eql(u8, field, "message_words")) return "words";
        if (comptime eql(u8, field, "members")) return "ids";
        if (comptime !eql(u8, field, "kind_data")) @compileError("Event has no union " ++ field);
        return switch (e.kind) {
            kinds.extraction => "extraction",
            kinds.production => "production",
            kinds.deposit_search => "deposit_search",
            kinds.new_deposit_search => "new_deposit_search",
            kinds.occurrence_news => "occurrence_news",
            kinds.trade => "trade",
            kinds.build_object => "build_object",
            kinds.construction => "construction",
            kinds.worker_hire => "worker_hire",
            kinds.master_hire => "master_hire",
            kinds.transport => "transport",
            kinds.cart_repair => "cart_repair",
            kinds.message_box => "message_box",
            kinds.slot_order => "slot_order",
            kinds.store_extension => "store_extension",
            kinds.object_upgrade => "object_upgrade",
            kinds.building_sale => "building_sale",
            kinds.renovation => "renovation",
            kinds.building_upgrade => "building_upgrade",
            kinds.room_upgrade => "room_upgrade",
            kinds.demolition => "demolition",
            kinds.purchase_offer => "purchase_offer",
            kinds.loan => "loan",
            kinds.harvest => "harvest",
            kinds.history,
            kinds.production_done_news,
            kinds.wall,
            kinds.mission_check,
            kinds.mission_done_news,
            => null,
            else => "tail",
        };
    }
};

/// the kinds whose data is a variant of KindData (include/ai_types.h HE_*)
pub const kinds = struct {
    pub const history = 0x01;
    pub const object_upgrade = 0x02;
    pub const extraction = 0x03;
    pub const production = 0x04;
    pub const production_done_news = 0x05;
    pub const worker_hire = 0x06;
    pub const master_hire = 0x07;
    pub const deposit_search = 0x08;
    pub const new_deposit_search = 0x09;
    pub const occurrence_news = 0x0a;
    pub const trade = 0x0b;
    pub const build_object = 0x0c;
    pub const construction = 0x0d;
    pub const wall = 0x0e;
    pub const transport = 0x0f;
    pub const cart_repair = 0x10;
    pub const message_box = 0x11;
    pub const slot_order = 0x12;
    pub const store_extension = 0x13;
    pub const building_sale = 0x1b;
    pub const renovation = 0x1c;
    pub const building_upgrade = 0x1e;
    pub const room_upgrade = 0x1f;
    pub const demolition = 0x20;
    pub const purchase_offer = 0x21;
    pub const loan = 0x23;
    pub const harvest = 0x28;
    pub const mission_check = 0x4c;
    pub const mission_done_news = 0x4d;
};

/// the message's 12 words from its +0x10
pub const MessageWords = extern union {
    pub const c_anonymous = .{"group"};

    words: [12]i32,
    /// of a group job (AICHAR.job): its members counted by the title ranks of their building type
    /// (sv_CountGroupMembers)
    group: extern struct {
        rank1_count: i32,
        rank2_count: i32,
    },
};

/// the message's ids
pub const Members = extern union {
    ids: [8]i32,
    /// of a helper job 0x8c the characters on it, -1 a free place
    helpers: [4]i32,
    /// of a group job (AICHAR.job: sv_AddGroupMember) the members' netIds, -1 a free place
    group_members: [8]i32,
};

/// A kind's own data: the variants below, decoded from its message (he.c he_TakeKindData), or for the other kinds
/// the message's words from its +0x58, whose fields C names per kind (include/he_tail.h). A variant keeps the
/// offsets of those words: the save and the record's post (message 0x1d) carry the tail as it is.
pub const KindData = extern union {
    pub const c_members = "he_tail.h";

    tail: [40]i32,
    extraction: Extraction,
    production: Production,
    deposit_search: DepositSearch,
    new_deposit_search: NewDepositSearch,
    occurrence_news: OccurrenceNews,
    trade: Trade,
    build_object: BuildObject,
    construction: Construction,
    worker_hire: WorkerHire,
    master_hire: MasterHire,
    transport: Transport,
    cart_repair: CartRepair,
    message_box: MessageBox,
    slot_order: SlotOrder,
    store_extension: StoreExtension,
    object_upgrade: ObjectUpgrade,
    building_sale: BuildingSale,
    renovation: Renovation,
    building_upgrade: BuildingUpgrade,
    room_upgrade: RoomUpgrade,
    demolition: Demolition,
    purchase_offer: PurchaseOffer,
    loan: Loan,
    harvest: Harvest,
};

/// a mine's extraction of a good from a deposit (he_b.c he_RunExtraction)
pub const Extraction = extern struct {
    good: u16,
    /// the work left on the current unit: the good's work time at the start, worn down by the work minutes times
    /// the rate
    unit_left: i32,
    /// the unit's work time (the windows' progress: 1 - left / work)
    unit_work: f32,
    /// the building whose group its workers join
    building: i32,
    /// the deposit: the object whose list the next batch is taken from
    source: i32,
    /// the object that batch goes to
    store: i32,
    /// (the workers' mean liking - 0.5) * 0.25
    rate: f32,
    /// the work minutes since the workers were last rated (every 60)
    minutes: u8,
};

/// a workshop's production of a good (he_b.c he_RunProduktion)
pub const Production = extern struct {
    good: u16,
    pad02: [6]u8,
    /// the work left on the current unit, from the good's work time (AIGOOD.workTime) down by the work minutes
    unit_left: f32,
    /// the current unit's work time (the windows' progress: 1 - left / work)
    unit_work: f32,
    building: i32,
    /// the object the goods are made in (kind 0x2a / 0x116: its list holds the inputs)
    store: i32,
    /// what the last make or order did (include/he.h HE_PRODUCTION_SENT)
    slot: i32,
    /// 1 once a shortage was reported: the workshop's chimney does not smoke, the player sees the building marked
    lacking: i32,
    /// (the owner's mean liking - 0.5) * 0.25
    rate: f32,
    /// the work minutes since the workers were last rated (every 60)
    minutes: u8,
    /// the workers' mean factor (health, skill, place), 1.0 at the start
    staff: f32,
};

/// a mine's search for more of a good (he_b.c he_RunDepositSearch)
pub const DepositSearch = extern struct {
    good: u16,
    /// the building whose workers search
    building: i32,
    /// the object the found goods go to
    store: i32,
};

/// a mine's search for a new deposit (he_b.c he_RunNewDepositSearch)
pub const NewDepositSearch = extern struct {
    /// the building whose workers search
    building: i32,
    /// the object searched: its list holds the deposits (goods of type 0x17)
    source: i32,
    /// the object the found goods go to
    store: i32,
};

/// the news of a deposit found, which no sender makes (he_b.c he_RunNewOccurrenceMsg)
pub const OccurrenceNews = extern struct {
    good: i32,
};

/// a master's cart trading at the buildings of its slots (he_b.c he_RunTrade)
pub const Trade = extern struct {
    /// the cart's objId (the AI's masters skip the carts a trade runs with)
    cart: i32,
    /// the building it trades at, then the next one it goes to
    building: i32,
    /// the trading character's netId: his budget pays the buys
    trader: i32,
    /// per sell slot the building that buys its good, -1 done
    sell_building: [3]i32,
    /// per buy slot the building to buy at, -1 done
    buy_building: [3]i32,
    /// per sell slot the good, 0 none
    sell: [3]u16,
    /// per buy slot the good, 0 none
    buy: [3]u16,
    /// per buy slot the amount wanted
    buy_amount: [3]i32,
    pad3c: [8]u8,
    /// the half-hour retries left for a buy that found nothing
    tries: u8,
    /// nonzero defers the move-on message and the cart check: the AI was over its work limit
    deferred: u8,
};

/// a building's research of a good: the order of one piece, whose object is hooked into the building after a
/// countdown (he_b.c he_RunBuildObject)
pub const BuildObject = extern struct {
    /// the building the good is ordered to
    building: i32,
    pad04: [4]u8,
    good: i32,
    /// the objId of the object the order made
    object: i32,
    pad10: [4]u8,
    /// the rounds the countdown runs
    limit: i32,
    /// the rounds counted (one per minute)
    rounds: i32,
    /// the send slot of the order, -1 once its answer was taken
    slot: i32,
};

/// a building's construction on its plot (he_b.c he_RunConstruction)
pub const Construction = extern struct {
    /// the netId of the character paying for it
    payer: i32,
    /// the building type
    building_kind: i32,
    /// the price paid at the start; from the building stages on the work minutes carried to the next stage
    carry: i32,
    /// the building under construction
    building: i32,
    /// the event script playing, -1 none
    script: i32,
    /// the work minutes per construction stage
    stage_minutes: i32,
    /// the last construction stage
    stages: i32,
    /// the stage reached, -1 not started
    stage: i32,
    pad20: [4]u8,
    /// the scene objects of the plot still being placed
    placing: u8,
    /// where the building stands, the place the plots are measured from
    pos: [3]f32,
    pad34: [4]u8,
    /// its rotation
    rot: [3]f32,
    /// the path of the building's group model
    model: [0x5c]c_char,
};

/// a cart driven from one building to another (he_c.c he_RunTransport)
pub const Transport = extern struct {
    /// the cart's objId
    cart: i32,
    start: i32,
    /// the goal building (of an escorted cart bound for a kind 0xa building the nearest one)
    goal: i32,
    /// the two buildings' AIBLD.travelWeight summed
    travel: i32,
    pad10: [4]u8,
    /// the cart's walk speed after the driver's skill
    speed: f32,
    /// the building the cart is at
    at: i32,
    /// by which of start and goal are country sites: 3 neither, 2 the start, 1 the goal, 4 both
    mode: i32,
    /// the escort kind 0 .. 2
    escorts: i32,
    /// 1 once the leg's first round sent the cart off
    started: u8,
    /// the rounds the cart has been under way (a leg ends after 6 at the latest)
    rounds: i32,
    /// the cart body's position at the last round: one that did not move has arrived
    last_pos: [3]f32,
    pad38: [8]u8,
    /// the send slot of the cart's route, -1 none, -2 refused (he_c.c he_SendTransportRoute)
    route: i32,
    /// 1 once an ambush (he_RunAmbush) picked the transport
    ambushed: u8,
    /// 2: the cart slowed once more by the weather (he_SetCartSpeed)
    weather_stage: u8,
    /// nonzero: no arrival news
    quiet: u8,
    /// the trade event that ordered the transport, 0 / -1 none
    order: i32,
};

/// the repair of a cart's state (he_c.c he_RunCartRepair)
pub const CartRepair = extern struct {
    /// the cart's objId
    cart: i32,
    /// the points the cart's state (AIOBJ.fill) rises by
    points: i32,
    /// its state after the work, 100 at most
    target: i32,
    /// the minutes per point
    per: i32,
    pad10: [4]u8,
    /// the start + per * points minutes
    done: Clock,
    pad22: [10]u8,
    /// nonzero: the owner's news when done
    notify: i32,
};

/// a news box (he_c.c he_RunMessageBox); its text is the record's text (HEEVENTTEXT, after its NUL the text to
/// speak)
pub const MessageBox = extern struct {
    /// the window's picture
    picture: i32,
    /// the quick jump's building, -1 none
    building: i32,
    /// the quick jump's object in it, -1 the building
    object: i32,
    /// of a cutscene box the party it shows
    party: i32,
    /// sv_SelectPanelObject's mark, which it writes
    selected: c_char,
    pad11: [0x33]u8,
    /// 1 big, 2 quick jump, 4 cutscene, 8 activate, 0x10 speak, 0x20 history, 0x40 help (the game pauses while its
    /// window is active)
    flags: u8,
};

/// slots added to a workshop object (he_c.c he_RunSlotOrder)
pub const SlotOrder = extern struct {
    /// the workshop object's objId
    object: i32,
    /// the slots of the first kind it adds (AIOBJ.level.lvl1c, at most AIBTYPE.storeLevel0Max)
    first: i32,
    /// the slots of the second kind (AIOBJ.level.lvl1d, at most AIBTYPE.storeLevel1Max)
    second: i32,
};

/// a store's extension by capacity units (he_c.c he_RunStoreExtension)
pub const StoreExtension = extern struct {
    /// the store object's objId
    store: i32,
    /// the rounds still to run, one unit each
    rounds: i32,
};

/// the rows of a building's personnel book (include/he_tail_types.h HE_HIRE_ROWS)
pub const hire_rows = 12;

/// the hire of workers for the rows of a building's personnel book (he_c.c he_RunHireWorker); the building is the
/// record's from_id
pub const WorkerHire = extern struct {
    /// the staff kind hired (AIBTYPE.apprenticeKind)
    title: u8,
    /// per row the hires asked (the player command hire_worker sets 1), hired one by one; the AI counts the asked
    /// rows as staff already busy
    requests: [hire_rows]i32,
    /// the objId the hired worker walks to, -1 the building's main object
    target: i32,
    pad38: [4]u8,
    /// the netId of the worker hired last, HE_NO_HIRE none
    hired: i32,
};

/// the hire of a building's master or another of its type's jobs (he_c.c he_RunHireMaster); the building is the
/// record's from_id
pub const MasterHire = extern struct {
    /// the index of the job in the building type's jobs, 0 the master (the windows look for the running master
    /// hire by it)
    job: u8,
    /// the hires left
    left: i32,
    /// the objId the hired character walks to; 0 the building's main room, -1 its outside room
    target: i32,
    pad0c: [4]u8,
    /// the netId of the character hired, HE_NO_HIRE none
    hired: i32,
};

/// the replacement of a building's object by its upgrade (he_c.c he_RunObjectUpgrade); the building is the record's
/// from_id
pub const ObjectUpgrade = extern struct {
    /// the upgrade's object prototype, waited for its production time
    good: u16,
    /// the objId of the object upgraded
    from: i32,
    /// the objId of the upgraded object, -1 none
    made: i32,
    /// nonzero: a master's character with the work order bit gets the news (the AI's upgrades)
    notify: i32,
};

/// a building offered for sale (he_c.c he_RunBuildingSale)
pub const BuildingSale = extern struct {
    building: i32,
    /// the asking price, which the buyer's money must cover
    price: i32,
    pad08: [4]u8,
    /// the rounds run; a buyer is looked for from 2 on
    rounds: i32,
};

/// the repair of a building's state (he_c.c he_RunRepair)
pub const Renovation = extern struct {
    building: i32,
    /// the state points still to repair
    points: i32,
    pad08: [4]u8,
    /// the planned end: 10 minutes per point, less for a higher ranked character (the panel's progress)
    until: Clock,
};

/// the upgrade of a building to its type's next level (he_c.c he_RunUpgrade)
pub const BuildingUpgrade = extern struct {
    building: i32,
};

/// a room built into a building (he_c.c he_RunRoomUpgrade)
pub const RoomUpgrade = extern struct {
    building: i32,
    /// the upgrade good built in
    good: u16,
};

/// the demolition of a building (he_c.c he_RunDemolish)
pub const Demolition = extern struct {
    building: i32,
};

/// an offer to buy a building from its master (he_c.c he_RunBuyBuilding)
pub const PurchaseOffer = extern struct {
    building: i32,
    price: i32,
    /// the buyer's netId
    buyer: i32,
};

/// a loan between a bank's owner and another character (he_c.c he_RunKredit)
pub const Loan = extern struct {
    /// the bank
    building: i32,
    /// the netId of the other party, between whom and the record's character the money moves
    partner: i32,
    amount: i32,
    /// the term in days
    days: i32,
    days_left: i32,
    /// the rate, which the law against usury checks
    interest: i32,
    /// the payback date, at 8:00
    due: Clock,
};

/// a worker's harvest of a plant on a building's vegetation map (he_c.c he_RunHarvest)
pub const Harvest = extern struct {
    building: i32,
    /// the worker's netId, also the spot of its cutscene
    worker: i32,
    pad08: [4]u8,
    /// the plant's id on the map
    plant: i32,
    /// the plant's type when the harvest began: the good the character panel shows for the work
    type: u16,
};
