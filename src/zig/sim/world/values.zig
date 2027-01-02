//! The ids the sim names the game's records by, and the plain values its commands carry, with the game's limits.

const std = @import("std");
const builtin = @import("builtin");
const c = @import("game_c");

pub const BuildingId = enum(i32) { _ };
pub const ObjectId = enum(i32) { _ };
pub const NetId = enum(u32) { _ };
pub const BuildingType = enum(u8) {
    // AIBLD.type: 1 .. 87 in order, as the gb_* defines of ai_types.h (cName, checked by a test); gb_NULL (0) is a
    // free record
    workers_lodging = 1,
    workers_lodging_medium,
    workers_lodging_large,
    house,
    burgher_house,
    villa,
    palazzo,
    water_point,
    well,
    draw_well,
    smugglers_den,
    hideout,
    thieves_guild,
    exchange_office,
    moneylender,
    bank,
    prison,
    debtors_tower,
    dungeon,
    church,
    minster,
    cathedral,
    tincture_shop,
    herb_shop,
    alchemists_parlour,
    storage_shed,
    warehouse,
    storage_hall,
    marketplace,
    forest,
    quarry,
    mine,
    boiling_house,
    scent_workshop,
    perfumery,
    administration_house,
    council_seat,
    town_hall,
    robber_baron_fortress,
    gallows_hill,
    foundry,
    smithy,
    goldsmithy,
    town_guard_small,
    town_guard_medium,
    town_guard_large,
    masons_yard,
    stonecutters_workshop,
    stonemasons_lodge,
    joinery,
    turnery,
    sawmill,
    tavern,
    inn,
    guesthouse,
    perfumers_craft_house,
    perfumers_guild_house,
    perfumers_guild_seat,
    smiths_craft_house,
    smiths_guild_house,
    smiths_guild_seat,
    stonemasons_craft_house,
    stonemasons_guild_house,
    stonemasons_guild_seat,
    joiners_craft_house,
    joiners_guild_house,
    joiners_guild_seat,
    town_transport,
    regional_transport,
    long_distance_transport,
    trading_post,
    field_of_the_dead,
    gods_acre,
    cemetery,
    domicile,
    castle,
    palace,
    vagabonds_camp,
    gypsy_camp,
    travellers_camp,
    sewing_room,
    tailors_shop,
    clothiers,
    statue_small,
    statue_medium,
    statue_large,
    market_town,

    pub fn cName(t: BuildingType) [:0]const u8 {
        return switch (t) {
            .workers_lodging => "gb_ARBEITERUNTERKUNFT",
            .workers_lodging_medium => "gb_ARBEITERUNTERKUNFT_MITTEL",
            .workers_lodging_large => "gb_ARBEITERUNTERKUNFT_GROSS",
            .house => "gb_HAUS",
            .burgher_house => "gb_BUERGERHAUS",
            .villa => "gb_VILLA",
            .palazzo => "gb_PALAZZO",
            .water_point => "gb_SCHOEPFSTELLE",
            .well => "gb_BRUNNEN",
            .draw_well => "gb_HEBEBRUNNEN",
            .smugglers_den => "gb_SCHMUGGLERLOCH",
            .hideout => "gb_UNTERSCHLUPF",
            .thieves_guild => "gb_DIEBESGILDE",
            .exchange_office => "gb_WECHSELSTUBE",
            .moneylender => "gb_GELDLEIHE",
            .bank => "gb_BANKHAUS",
            .prison => "gb_GEFAENGNIS",
            .debtors_tower => "gb_SCHULDTURM",
            .dungeon => "gb_KERKER",
            .church => "gb_KIRCHE",
            .minster => "gb_DOM",
            .cathedral => "gb_KATHEDRALE",
            .tincture_shop => "gb_TINKTUREI",
            .herb_shop => "gb_KRAEUTERLADEN",
            .alchemists_parlour => "gb_ALCHIMISTENSTUBE",
            .storage_shed => "gb_LAGERSCHUPPEN",
            .warehouse => "gb_LAGERHAUS",
            .storage_hall => "gb_LAGERHALLE",
            .marketplace => "gb_MARKTPLATZ",
            .forest => "gb_WALDSTUECK",
            .quarry => "gb_STEINBRUCH",
            .mine => "gb_MINE",
            .boiling_house => "gb_SIEDEREI",
            .scent_workshop => "gb_DUFTWERKSTATT",
            .perfumery => "gb_PARFUMERIE",
            .administration_house => "gb_VERWALTUNGSHAUS",
            .council_seat => "gb_RATSSITZ",
            .town_hall => "gb_RATHAUS",
            .robber_baron_fortress => "gb_RAUBRITTERFESTE",
            .gallows_hill => "gb_GALGENBERG",
            .foundry => "gb_GIESSEREI",
            .smithy => "gb_SCHMIEDE",
            .goldsmithy => "gb_GOLDSCHMIEDE",
            .town_guard_small => "gb_STADTWACHE_KLEIN",
            .town_guard_medium => "gb_STADTWACHE_MITTEL",
            .town_guard_large => "gb_STADTWACHE_GROSS",
            .masons_yard => "gb_MAUREREI",
            .stonecutters_workshop => "gb_STEINSCHNEIDEREI",
            .stonemasons_lodge => "gb_STEINMETZHUETTE",
            .joinery => "gb_TISCHLEREI",
            .turnery => "gb_DRECHSLEREI",
            .sawmill => "gb_SAEGEWERK",
            .tavern => "gb_SCHAENKE",
            .inn => "gb_WIRTSHAUS",
            .guesthouse => "gb_GASTHAUS",
            .perfumers_craft_house => "gb_HANDWERKSHAUS_PARFUMEURE",
            .perfumers_guild_house => "gb_ZUNFTHAUS_PARFUMEURE",
            .perfumers_guild_seat => "gb_GILDENSITZ_PARFUMEURE",
            .smiths_craft_house => "gb_HANDWERKSHAUS_SCHMIEDE",
            .smiths_guild_house => "gb_ZUNFTHAUS_SCHMIEDE",
            .smiths_guild_seat => "gb_GILDENSITZ_SCHMIEDE",
            .stonemasons_craft_house => "gb_HANDWERKSHAUS_STEINMETZ",
            .stonemasons_guild_house => "gb_ZUNFTHAUS_STEINMETZ",
            .stonemasons_guild_seat => "gb_GILDENSITZ_STEINMETZ",
            .joiners_craft_house => "gb_HANDWERKSHAUS_TISCHLER",
            .joiners_guild_house => "gb_ZUNFTHAUS_TISCHLER",
            .joiners_guild_seat => "gb_GILDENSITZ_TISCHLER",
            .town_transport => "gb_TRANSPORT_STADT",
            .regional_transport => "gb_TRANSPORT_UMLAND",
            .long_distance_transport => "gb_TRANSPORT_FERN",
            .trading_post => "gb_KONTOR",
            .field_of_the_dead => "gb_TOTENFELD",
            .gods_acre => "gb_GOTTESACKER",
            .cemetery => "gb_FRIEDHOF",
            .domicile => "gb_DOMIZIL",
            .castle => "gb_BURG",
            .palace => "gb_SCHLOSS",
            .vagabonds_camp => "gb_VAGABUNDENLAGER",
            .gypsy_camp => "gb_ZIGEUNERLAGER",
            .travellers_camp => "gb_LAGER_DER_FAHRENSLEUTE",
            .sewing_room => "gb_NAEHSTUBE",
            .tailors_shop => "gb_SCHNEIDEREI",
            .clothiers => "gb_GEWANDSCHNEIDEREI",
            .statue_small => "gb_STATUE_KLEIN",
            .statue_medium => "gb_STATUE_MITTEL",
            .statue_large => "gb_STATUE_GROSS",
            .market_town => "gb_MARKTFLECK",
        };
    }
};
// Not pub: a command's rule asks World, which tells the humans (player) and the player characters (crestBearer) apart.
pub const CharKind = enum(u8) {
    // AICHAR.kind: 0 .. 22 in order, the AICHAR_* defines of ai_char.h (cName, checked by a test)
    worker = 0,
    foreman,
    master,
    citizen,
    founder,
    computer,
    /// a human player, whichever machine's
    human,
    /// unknown: C defines no kind with this value (the original's other machine's player, read as human)
    unknown_7,
    child,
    /// unknown: C defines no kind with this value
    unknown_9,
    gambler,
    guard,
    judge,
    spawned,
    spawn_carrier,
    dead,
    new_avatar,
    spawn_spy,
    /// unknown: C defines no kind with this value
    unknown_18,
    new_applicant,
    undead,
    new_hist_event,
    new_hist_person,

    pub fn isHuman(k: CharKind) bool {
        return k == .human;
    }

    pub fn isPlayerCharacter(k: CharKind) bool {
        return k == .computer or k.isHuman();
    }

    /// the kinds f3gmt.c gm_FindCharacterByMaster takes for a building's master
    pub fn mastersBuildings(k: CharKind) bool {
        return k == .foreman or k == .master or k.isHuman();
    }

    /// null: a kind without a define
    pub fn cName(k: CharKind) ?[:0]const u8 {
        return switch (k) {
            .unknown_7, .unknown_9, .unknown_18 => null,
            .worker => "AICHAR_WORKER",
            .foreman => "AICHAR_FOREMAN",
            .master => "AICHAR_MASTER",
            .citizen => "AICHAR_CITIZEN",
            .founder => "AICHAR_FOUNDER",
            .computer => "AICHAR_COMPUTER",
            .human => "AICHAR_HUMAN",
            .child => "AICHAR_CHILD",
            .gambler => "AICHAR_GAMBLER",
            .guard => "AICHAR_GUARD",
            .judge => "AICHAR_JUDGE",
            .spawned => "AICHAR_SPAWNED",
            .spawn_carrier => "AICHAR_SPAWN_CARRIER",
            .dead => "AICHAR_DEAD",
            .new_avatar => "AICHAR_NEW_AVATAR",
            .spawn_spy => "AICHAR_SPAWN_SPY",
            .new_applicant => "AICHAR_NEW_APPLICANT",
            .undead => "AICHAR_UNDEAD",
            .new_hist_event => "AICHAR_NEW_HISTEVENT",
            .new_hist_person => "AICHAR_NEW_HISTPERSON",
        };
    }
};
pub const CharId = enum(u16) {
    /// no character: a free character slot, a building without owner
    none = c.AI_NO_CHAR,
    _,

    pub fn of(v: u16) ?CharId {
        const id: CharId = @fromBackingInt(v);
        return if (id == .none) null else id;
    }
};

/// A row of the feast window's menu or musicians: 0 the best .. least, the cheapest; the least musicians are none.
pub const FeastPick = struct {
    rank: u8,

    pub const count = c.AI_FEAST_PICKS;
    pub const least: FeastPick = .{ .rank = count - 1 };

    pub fn fromInt(v: i32) ?FeastPick {
        if (v < 0 or v >= count) return null;
        return .{ .rank = @intCast(v) };
    }
};

/// A room the room upgrade builds into a home (lcdom.c ai_RoomUpgradeWindow, he_c.c he_RunRoomUpgrade), of the ones a
/// command reads.
pub const HomeRoom = enum(u16) {
    salon = c.ob_SALON,
    music_room = c.ob_MUSIKZIMMER,
};

/// A piece a building's upgrade adds, of the ones the crime masters', the graveyard owners' and the innkeepers' choices
/// look for: the thieves' guild's prison a kidnapping needs (ai.c ai_CalcMeisterDiebe, he_c.c he_RunKidnap's cell),
/// the graveyard's angel statue, gargoyle head and ruins its owner's ways 3, 0 and 2 need (am_grave.c
/// ai_DecideGraveyardOwner3, 0, 2: the pact 0x8a, the haunting 0x88, the decay 0x89), the inn's dark corner its
/// robbery 0x74 needs (he_person.c he_StartDarkCorner).
pub const BuildingPiece = enum(u16) {
    prison = c.ob_DIEBESGILDE_GEFAENGNIS,
    angel_statue = c.ob_ENGELSSTATUE,
    gargoyle_head = c.ob_GARGOYLENKOPF,
    ruins = c.ob_RUINEN,
    dark_corner = c.ob_DUNKLE_ECKE,

    /// the building class (AIBLDPROTO.kind) whose upgrades hold the piece
    pub fn kind(p: BuildingPiece) u8 {
        return switch (p) {
            .prison => c.gt_DIEBESGILDE,
            .angel_statue, .gargoyle_head, .ruins => c.gt_FRIEDHOF,
            .dark_corner => c.gt_WIRTSHAUS,
        };
    }
};

/// A text command of the yearly history (hst.c hst_CommandCallbacks' index), run with testplay.c tp_RunHistory's
/// arguments.
pub const HistoryCommand = enum(u8) {
    siege_start = c.HST_SIEGE_START,
    faith_change = c.HST_FAITH_CHANGE,
    break_guild_seats = c.HST_BREAK_GUILD_SEATS,
    donation = c.HST_DONATION,
    participation = c.HST_PARTICIPATION,
    remote_trade_raider = c.HST_REMOTE_TRADE_RAIDER,
    plague = c.HST_PLAGUE,
    uprising = c.HST_UPRISING,
};

/// One of the order flags of the work settings that the master letter's checkboxes set (AIWORKSET.flags).
pub const WorkOrder = enum(u4) {
    active = c.AI_WORK_ORDER_ACTIVE,
    staff = c.AI_WORK_ORDER_STAFF,
    carts = c.AI_WORK_ORDER_CARTS,
    upgrades = c.AI_WORK_ORDER_UPGRADES,

    pub const count = c.AI_WORK_ORDERS;

    pub fn flag(o: WorkOrder) u32 {
        return @backingInt(o);
    }
};

/// What the store window orders for a store (lcdom.c ai_StorageWindow): a slot of one of its two rows, as
/// ai_NewStorageSlotWindow offers them, or a unit of capacity.
pub const StoreOrder = enum(i32) {
    first_slot = c.LC_STORE_ROW_FIRST,
    second_slot = c.LC_STORE_ROW_SECOND,
    capacity = c.LC_STORE_CAPACITY,

    /// null: the capacity
    pub fn row(o: StoreOrder) ?SlotRow {
        return switch (o) {
            .first_slot => .first,
            .second_slot => .second,
            .capacity => null,
        };
    }

    pub fn price(o: StoreOrder) Money {
        return .{ .units = switch (o) {
            .first_slot, .second_slot => c.LC_STORE_SLOT_PRICE,
            .capacity => c.LC_STORE_CAPACITY_PRICE,
        } };
    }
};

/// One of a store's two rows of slots (AIOBJ.slots.first, .second); a general store (ob_LAGERFLAECHE_ALLGEMEIN) has
/// only the first.
pub const SlotRow = enum { first, second };

/// the capacity the store window's upgrades stop at (AIOBJ.count of a store)
pub const store_capacity_max = c.LC_STORE_CAPACITY_MAX;

pub const Crest = enum(u3) {
    _,

    pub const count = c.AI_CRESTS;

    comptime {
        std.debug.assert(count == 1 << @bitSizeOf(Crest));
    }

    pub fn fromPicture(v: i32) ?Crest {
        const i = std.math.sub(i32, v, c.AI_CREST_PICTURE) catch return null;
        if (i < 0 or i >= c.AI_CRESTS) return null;
        return @fromBackingInt(@intCast(i));
    }

    pub fn picture(cr: Crest) i32 {
        return c.AI_CREST_PICTURE + @as(i32, @backingInt(cr));
    }
};

/// A title number (AICHAR.professionTitle, AIBLDPROTO.jobs, PlayerRecord.job_by_group), whose group gm_TitleGroup
/// gives.
pub const Title = enum(u8) {
    /// no job
    none = 0,
    _,
};

/// An amount of money: a count of the home town's currency (World.currency), the unit of AIOBJ.count that cm.c's money
/// moves carry.
pub const Money = struct {
    units: u31,

    pub fn fromInt(v: i32) ?Money {
        return .{ .units = std.math.cast(u31, v) orelse return null };
    }
};

/// A line of the round report that a player's windows book in his record (RoundFigures).
pub const Spending = enum(u3) {
    upgrade = c.AI_SPENT_UPGRADE,
    renovation = c.AI_SPENT_RENOVATION,
    repaid = c.AI_SPENT_REPAID,
    dark = c.AI_SPENT_DARK,
    other = c.AI_SPENT_OTHER,

    pub const count = c.AI_SPENT_KINDS;
};

/// A sum booked on a spending line: above 0.
pub const Spent = struct {
    units: u31,

    pub fn fromInt(v: i32) ?Spent {
        if (v <= 0) return null;
        return .{ .units = @intCast(v) };
    }
};

/// A master's budget as the player enters it, in the player's currency (World.budgetMoney gives it in money): the
/// master letter's budget counter and the masters page of the statistics.
pub const MasterBudget = struct {
    units: u16,

    pub const min = c.AI_MASTER_BUDGET_MIN;
    pub const max = c.AI_MASTER_BUDGET_MAX;

    pub fn clamp(v: i32) MasterBudget {
        return .{ .units = @intCast(std.math.clamp(v, min, max)) };
    }
};

pub const max_buildings = c.AI_MAX_BUILDINGS;
pub const max_chars = c.AI_MAX_CHARS;
pub const building_types = c.AI_BUILDING_TYPES;
pub const max_objects = c.AI_MAX_OBJECTS;
pub const titles = c.GM_TITLES;
pub const max_player_records = c.AI_PLAYER_RECORDS;
pub const object_types = c.AI_OBJECT_TYPES;
/// a system message's words as sent (wire.Words)
pub const message_args = c.CMSYS_ARGS;

comptime {
    // the game's layouts (the C half asserts the same sizes); the tests compare more against the C compiler
    if (builtin.cpu.arch == .x86) {
        std.debug.assert(@sizeOf(c.G17SYSMSG) == 0x81);
    }
}

test "Crest: only the AI_CRESTS pictures from AI_CREST_PICTURE" {
    const first = c.AI_CREST_PICTURE;
    const last = c.AI_CREST_PICTURE + c.AI_CRESTS - 1;
    for ([_]i32{ first - 1, last + 1, 0, -1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?Crest, null), Crest.fromPicture(v));
    }
    try std.testing.expectEqual(@as(Crest, @fromBackingInt(0)), Crest.fromPicture(first).?);
    try std.testing.expectEqual(@as(Crest, @fromBackingInt(c.AI_CRESTS - 1)), Crest.fromPicture(last).?);
    for (0..c.AI_CRESTS) |i| {
        const cr: Crest = @fromBackingInt(@intCast(i));
        try std.testing.expectEqual(cr, Crest.fromPicture(cr.picture()).?);
    }
}

test "Money: only 0 and up" {
    for ([_]i32{ -1, std.math.minInt(i32) }) |v| try std.testing.expectEqual(@as(?Money, null), Money.fromInt(v));
    try std.testing.expectEqual(@as(u31, 0), Money.fromInt(0).?.units);
    try std.testing.expectEqual(@as(u31, std.math.maxInt(i32)), Money.fromInt(std.math.maxInt(i32)).?.units);
}
