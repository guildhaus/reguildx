//! The buildings: a town's houses, workshops, offices and sites, each with what its type keeps of its own
//! (src/f3gmt.c gm_CreateBuilding, ai_bld.h's defines). A building's object list and what each machine keeps of it
//! for its player and its scene are tables beside it (ai_bld.h ai_BuildingObjects, ai_BuildingViews).

const Ref = @import("ref.zig").Ref;
const Clock = @import("clock.zig").Clock;
const PlantMap = @import("plant.zig").PlantMap;
const Yard = @import("graveyard.zig").Yard;
const Alchemist = @import("alchemist.zig").Alchemist;

pub const count = 256;
/// the bytes of a building's type data, as the save holds them for the types without a writer of their own
pub const kind_data_size = 0x30;

/// The work settings a hired master takes over (cm_ExHire copies them into AICHAR.workSet).
pub const WorkSet = extern struct {
    pub const c_name = "AIWORKSET";
    pub const c_pack = 1;
    pub const c_by_value = true;

    /// the AI_WORK_ORDER_* flags (ai_bld.h)
    flags: u32 align(1) = 0,
    budget: i32 align(1) = 0,
    prod: i32 align(1) = 0,
    /// a building id, -1 none
    target: i32 align(1) = 0,
};

/// What a building keeps by its type; the others' share its bytes.
pub const KindData = extern union {
    pub const c_anonymous = .{
        "income",  "thieves", "bank",      "house",     "inn",
        "lodging", "kontor",  "graveyard", "residence",
    };

    kind_data: [kind_data_size]u8,
    /// the churches (gt_KIRCHE), the town guards (gt_STADTWACHE), the robbers' camps and the forests, quarries and
    /// mines (gm_BuildingClass 2)
    income: extern struct {
        pub const c_pack = 1;
        /// a guard house's rewards, a church's earnings (gm_BuildingBalance); with day_sum the lease price of a
        /// forest, quarry or mine (he_PostEvent67)
        earnings: i32 align(1),
        /// a church's daily sum, cleared at every round start; a robbers' camp's loot; the price a lease auction
        /// adds to a forest, quarry or mine (cm_ResolveAuction)
        day_sum: i32 align(1),
        /// a forest's plant places
        plant_map: Ref(PlantMap) align(1),
    },
    /// the thieves' guilds (gt_DIEBESGILDE)
    thieves: extern struct {
        pub const c_pack = 1;
        /// the netId of the kidnapped character it holds, -1 none
        hostage: i32 align(1),
        /// the ransoms and the burglaries' loot of the day, cleared at the day's end (gm_EndDayIncomes)
        loot: i32 align(1),
    },
    /// the banks (gt_GELDLEIHE); the offers for this machine's player are its view's (AIBLDVIEW.credits)
    bank: extern struct {
        pub const c_pack = 1;
        /// percent, AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX
        interest: i32 align(1),
        /// percent of the paid value, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX
        messenger_fee: i32 align(1),
        /// percent of the exchanged value, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX
        exchange_fee: i32 align(1),
    },
    /// the houses (gt_WOHNUNG)
    house: extern struct {
        pub const c_pack = 1;
        /// the netId of the character it was built for, -1 none
        owner_net_id: i32 align(1),
        /// when it was built: mission.c's goals measure its age
        created: Clock align(1),
    },
    /// the inns (gt_WIRTSHAUS): the round's counters of its guests, which he_InnReport reports and resets
    inn: extern struct {
        pub const c_pack = 1;
        takings: i32 align(1),
        guests: i16 align(1),
        /// the guests who bought: below half of guests the report is bad
        served: i16 align(1),
        last_takings: i32 align(1),
    },
    /// the workers' lodgings (gt_PERSONALWOHNUNG)
    lodging: extern struct {
        /// the characters living there, below its capacity (cm_ExSetHome)
        residents: u8,
    },
    /// the Kontor (gb_KONTOR) and the foreign cities
    kontor: extern struct {
        pub const c_pack = 1;
        /// its town's slot in ai_Towns
        town_slot: i32 align(1),
    },
    /// the graveyards (gt_FRIEDHOF)
    graveyard: extern struct {
        pub const c_pack = 1;
        yard: Ref(Yard) align(1),
    },
    /// the alchemist's residences (gt_DOMIZIL)
    residence: extern struct {
        pub const c_pack = 1;
        alchemist: Ref(Alchemist) align(1),
    },
};

pub const Building = extern struct {
    pub const c_name = "AIBLD";
    pub const c_pack = 1;
    pub const c_anonymous = .{"data"};
    /// what netsum names a reference to it by (reflect.zig)
    pub const stable_id = "id";

    /// its type, an index of ai_BldProtos (the gb_* defines); 0 a free slot
    type: u8 = 0,
    id: i32 align(1) = 0,
    name: [0x20]c_char = @splat(0),
    /// the character id of its master: the AI finds its buildings by it
    master_id: u16 align(1) = 0,
    /// an index of ai_Chars, AI_NO_CHAR none
    owner: u16 align(1) = 0,
    /// its main room (a scene record), as its creation chose it
    main_room: u16 align(1) = 0,
    /// summed over a transport's start and goal (he_AllocTransport): its weight on the way's time
    travel_weight: i32 align(1) = 0,
    /// of a foreign city: the side of the town map it lies at, 0 .. 7 from north clockwise (lc.c ai_BuildTownMap)
    side: u8 = 0,
    /// what it may spend this round: the round's end spreads its owner's goods value over the buildings by their
    /// level (main_EndRound)
    budget: i32 align(1) = 0,
    /// the percent of the job wages its workers get, AI_WAGE_RATE_MIN .. AI_WAGE_RATE_MAX
    wage_rate: i32 align(1) = 0,
    /// the treatment of its workers, 0 very lax .. 4 inhuman: the round settlement moves their opinion of the owner
    treatment: i32 align(1) = 0,
    /// a percent on the goods prices of a workshop's store (ai_BuildTradeOffers)
    store_price_rate: i32 align(1) = 0,
    /// the factor on the prices of the goods taken out of its store
    store_price_factor: f32 align(1) = 0,
    /// the round's takings (gm_BuildingBalance), cleared at the round settlement and the day's end
    round_income: i32 align(1) = 0,
    /// a bank's interest of the round, cleared at the round settlement
    round_interest: i32 align(1) = 0,
    /// the AIBLD_FL_* marks
    marks: u16 align(1) = 0,
    /// 0 .. AI_BLD_CONDITION_MAX: damage lowers it, 0 destroys the building, renovation raises it
    condition: i8 = 0,
    data: KindData = .{ .kind_data = @splat(0) },
    /// what a hired master takes over
    work_set: WorkSet = .{},
    /// counts the slot's reuses: a reference to the building stops resolving once it is freed
    generation: u16 align(1) = 0,
};
