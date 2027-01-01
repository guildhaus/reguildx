//! The objects: the goods, rooms, stores, carts and devices the characters, the buildings and other objects hold
//! in their lists, each made from a prototype of ai_ObjProtos (src/f3gmt.c gm_CreateObject). An object's place among
//! the lists and what each machine shows of it are tables beside it (ai.h ai_ObjectLinks, ai_ObjectViews).

const Ref = @import("ref.zig").Ref;
const Clock = @import("clock.zig").Clock;
const Event = @import("event.zig").Event;
const Route = @import("route.zig").Route;

pub const count = 0x5008;
/// the bytes of an object's kind data, as the save holds them
pub const kind_data_size = 0x1f;

/// A church's sermon settings, which cm_SendCreateSermon sends whole (ai_SermonWindow).
pub const Sermon = extern struct {
    pub const c_name = "AISERMON";
    pub const c_pack = 1;
    pub const c_by_value = true;

    /// the sermon's first text, 0x1990 + it (0 .. 7), -1 none
    text1: i8,
    /// its second text, 0x1998 + it (0 .. 7), -1 none
    text2: i8,
    /// the netId of the character the sermon speaks against, picked by the owner, -1 none
    target: i32 align(1),
    /// nonzero once the owner paid for the sermons
    enabled: u8,
};

/// A spy report on a building, as message 0x5e sends it (cm_SendSpyReport, he.c's report).
pub const SpyReport = extern struct {
    pub const c_name = "HESPYREPORT";
    pub const c_pack = 1;
    pub const c_by_value = true;

    when: Clock align(1),
    /// the id of the building it reports on
    bld: i32 align(1),
    /// a tenth of the owner's worth (at most 1.6 million)
    worth: i32 align(1),
    /// the price of the goods of the building's store
    goods_value: i32 align(1),
    /// the building's skill 7, "Einbruchschutz" in the thieves' guild's report window
    burglary_protection: u8,
    /// how much it knows, 2 .. 100 percent: the AI spies again below a random 50 .. 99, the round settlement lowers
    /// it by twice the building's rank and drops the report at 5 or less, a raid adds it to its chance
    know: u8,
};

/// What an object keeps by its kind; the others' share its bytes, which gm_CreateObject clears before it sets them.
/// A city file holds these bytes as the original laid them out (ls.c ls_ReadCityObjects): a variant keeps its offsets.
pub const KindData = extern union {
    pub const c_anonymous = .{ "store", "table" };

    kind_data: [kind_data_size]u8,
    /// a workshop's store slots, bought by the order ai_BuySlots sends (HEEVENT.slotOrder first / second) and
    /// compared with AIENTRY need1c / need20; a market's potential its goods' count, a cargo's its slots
    slots: extern struct {
        first: u8,
        second: u8,
    },
    /// of the objects 0x2a / 0x116: two capacities from the building kind (gm_SetCapacities)
    capacity: [2]u8,
    /// of goods in a store
    store: extern struct {
        pub const c_pack = 1;
        /// the quarters of the store's stock (gm_ListStock) kept from buyers other than its owner, 0 ..
        /// AI_GOODS_RESERVE_QUARTERS; AI_GOODS_RESERVE_QUARTERS when made there for a character of kind 6 / 7; set
        /// by the player command pcmd_SetGoodsReserve
        reserve: u32 align(1),
    },
    /// of a cart (ai_ObjProtos type AI_GOODS_CART)
    cart: extern struct {
        pub const c_pack = 1;
        /// the id of its building (main_EndRound looks it up with gm_BuildQuery(1, 1, id))
        building_id: i32 align(1),
        /// bit 0: a master of its building works on an order, the cart is his (sv_MarkMasterCarts sets it each
        /// minute): its transport's escorts come from the goods' value, a market goal is the nearest market, no
        /// arrival news, no patrol, and the transport window keeps the player's escort, route and sending off it
        flags: u32 align(1),
        /// the transport it runs, found again on load
        job: Ref(Event) align(1),
        /// its escort kind 0 .. AI_CART_ESCORTS - 1 (he_AllocTransport picks it by the goods' value,
        /// gm_LevelPayout prices it; set by the player command pcmd_SetCartEscort)
        escort: i8,
        /// its route (message 0x68 sets it)
        route: Ref(Route) align(1),
        /// the index of its current point in that route (rt_PointAt; he_RunTransport, rt.c)
        route_point: i32 align(1),
        /// of a guard cart: picks the steps it waits at its route's start, 12, 8, 4, 2, 0 for 0 ..
        /// AI_CART_PATROL_LEVELS - 1 (he_PatrolStep; set by the player command pcmd_SetCartPatrolLevel)
        patrol_level: u8,
        /// of a guard cart: the steps waited so far at its route's start (he_PatrolStep)
        patrol_wait: u8,
        /// of a guard cart: AI_CART_PATROL_ON for the carts the patrol event 0xa6 steps (he_RunPatrolEvent); set
        /// by the player command pcmd_SetCartPatrolOn
        patrol_on: u8,
    },
    /// of a weapon item (kind 5 in a character's inventory)
    weapon: extern struct {
        pub const c_pack = 1;
        pad00: [4]u8,
        /// the uses left of a kind 1 / 2 weapon (cm_CharWeapon refuses it at 0; the portrait box shows it)
        uses_left: i32 align(1),
    },
    /// of a good in a character's inventory (ai_InventoryHas, ai_BuildingHasItem, the inventory window, the
    /// Domizil goods' clock lc_UpdateGoodsReserves)
    good: extern struct {
        pub const c_pack = 1;
        /// of a Domizil good in use: the minutes its effect still runs (lc_UpdateGoodsReserves counts it down from
        /// G9DOMIZIL.minutes)
        minutes_left: i32 align(1),
        pad04: [1]u8,
        /// nonzero when the object counts as held, of a Domizil good while its effect runs (ai_InventoryHas tests
        /// it; lc_UpdateGoodsReserves clears it when minutes_left runs out)
        active: i32 align(1),
        /// the id of the building the object stands in (ai_BuildingHasItem compares it with AIBLD.id)
        place_bld_id: i32 align(1),
        pad0d: [4]u8,
        /// of a Domizil good in use: when minutes_left was last counted down
        since: Clock align(1),
    },
    /// of a dark corner (gm_Query kind 300 in a shop / a tavern room)
    corner: extern struct {
        pub const c_pack = 1;
        /// three record ids for gv_EvidencePrice, tried in turn: the three evidence offers
        evidence: [3]i32 align(1),
        /// the dark-corner menu offers its order 0x74 only while this is below ai_Clock.year (ai_DarkCornerMenu)
        order_year: i32 align(1),
    },
    /// of a room of a building (the objects of its list the enter-building driver walks)
    room: extern struct {
        pub const c_pack = 1;
        /// nonzero: the room's contacts open ai_UnlockRoomWindow, which clears it when paid
        locked: i32 align(1),
        /// the money ai_UnlockRoomWindow asks; cleared with locked
        unlock_price: i32 align(1),
    },
    /// of an alchemist's laboratory device (kinds 0x24b / 0x256 / 0x266 in the building's list, he_LabIncident)
    lab: extern struct {
        pub const c_pack = 1;
        /// 0 while it works; the laboratory incident adds 1
        broken: i32 align(1),
    },
    /// of a church's sermon object (gm_Query kind 0x1b5 in its list; cm_SendCreateSermon makes it)
    sermon: Sermon,
    /// of a spy report (gm_Query kind 0xca in a building), as message 0x5e sends it (the cm_ExSpyReport handler
    /// writes it)
    report: SpyReport,
    /// of a table (kind 0x12d in a building)
    table: extern struct {
        pub const c_pack = 1;
        /// the ids of the characters at its four seats, -1 free (message 0x54 'join' / 'leav' / 'cler',
        /// cm_SendTableRequest)
        seats: [4]i32 align(1),
    },
    /// of a feast table object (gm_Query kind 0x17 in a building)
    feast: extern struct {
        pub const c_pack = 1;
        /// the guests' netIds (gm_FindChar; ai_FeastWindow writes them), -1 none
        guests: [4]i32 align(1),
        /// the menu pick (AIGRP.essen), below AI_FEAST_PICKS
        menu: u8,
        /// the musician pick (AIGRP.musik), below AI_FEAST_PICKS
        music: u8,
    },
};

pub const Object = extern struct {
    pub const c_name = "AIOBJ";
    pub const c_pack = 1;
    pub const c_anonymous = .{"data"};

    /// its prototype, an index of ai_ObjProtos (the ob_* defines); 0 a free slot
    proto: u16 align(1) = 0,
    /// its own id (ai_Ids), which the messages name it by (gm_FindById)
    obj_id: i32 align(1) = 0,
    /// the id of the building, object or character whose list holds it, of a character its netId
    held_by: i32 align(1) = 0,
    /// set at its creation: the holding building's id, the holding object's belongs_to or the holding character's
    /// netId (of a cart: its owner's netId); of a good shown as a fight scene's object the id of the fight side's
    /// leader holding it (cm_CheckDeath hands it to the defender)
    belongs_to: i32 align(1) = 0,
    count: i32 align(1) = 0,
    /// how full a cart is, in percent: below 0x21 it is free for a load (ai_MeisterTrade, ai_UnloadCarts)
    fill: u8 = 0,
    /// of a cart 0x20 (under repair: the guard patrol skips it) and 0x40 (on a transport); of another object the
    /// saves' AI_OBJ_UPGRADE_MARK (ls.c)
    flags: i8 = 0,
    data: KindData = .{ .kind_data = @splat(0) },
    /// counts the slot's reuses: a reference to the object stops resolving once it is freed
    generation: u16 align(1) = 0,
};
