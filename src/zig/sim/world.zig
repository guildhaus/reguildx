//! The game state as the sim sees it: with boundary.zig the only Zig module that knows the C layouts
//! (src/zig/sim/game_c.h, translated by the build). A World holds slices of the game's arrays (in the game the C globals, in tests
//! arrays of their own) and hands out handles to records with typed accessors; the rest of the sim names things
//! by the ids below and goes through the handles, not through C records or C integers.

const std = @import("std");
const builtin = @import("builtin");
const c = @import("game_c");
const aishared = @import("aishared");
const the_world = @import("world");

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

    fn cName(t: BuildingType) [:0]const u8 {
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
// Not pub: .player and .net_player differ between machines (netsum.c folds them), so a command's rule must not see
// them; World tells the humans (player) and the player characters (crestBearer) apart for it.
const CharKind = enum(u8) {
    // AICHAR.kind: 0 .. 22 in order, the AICHAR_* defines of ai_char.h (cName, checked by a test)
    worker = 0,
    foreman,
    master,
    citizen,
    founder,
    computer,
    /// this machine's player
    player,
    /// another machine's player
    net_player,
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
        return k == .player or k == .net_player;
    }

    pub fn isPlayerCharacter(k: CharKind) bool {
        return k == .computer or k.isHuman();
    }

    /// the kinds f3gmt.c gm_FindCharacterByMaster takes for a building's master
    fn mastersBuildings(k: CharKind) bool {
        return k == .foreman or k == .master or k.isHuman();
    }

    /// null: a kind without a define
    fn cName(k: CharKind) ?[:0]const u8 {
        return switch (k) {
            .unknown_9, .unknown_18 => null,
            .worker => "AICHAR_WORKER",
            .foreman => "AICHAR_FOREMAN",
            .master => "AICHAR_MASTER",
            .citizen => "AICHAR_CITIZEN",
            .founder => "AICHAR_FOUNDER",
            .computer => "AICHAR_COMPUTER",
            .player => "AICHAR_PLAYER",
            .net_player => "AICHAR_NETPLAYER",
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

    fn of(v: u16) ?CharId {
        const id: CharId = @fromBackingInt(v);
        return if (id == .none) null else id;
    }
};

pub const Wage = struct {
    percent: u8,

    pub const min: Wage = .{ .percent = c.AI_WAGE_RATE_MIN };
    pub const max: Wage = .{ .percent = c.AI_WAGE_RATE_MAX };

    pub fn fromInt(v: i32) ?Wage {
        if (v < min.percent or v > max.percent) return null;
        return .{ .percent = @intCast(v) };
    }

    pub fn clamp(v: i32) Wage {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const Treatment = enum(u3) {
    very_lax = 0,
    lax,
    normal,
    strict,
    inhuman,

    pub fn clamp(v: i32) Treatment {
        const first = @backingInt(Treatment.very_lax);
        const last = @backingInt(Treatment.inhuman);
        return @fromBackingInt(@as(u3, @intCast(std.math.clamp(v, first, last))));
    }
};

pub const BankFee = struct {
    percent: u8,

    pub const min: BankFee = .{ .percent = c.AI_BANK_FEE_MIN };
    pub const max: BankFee = .{ .percent = c.AI_BANK_FEE_MAX };

    pub fn clamp(v: i32) BankFee {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const BankInterest = struct {
    percent: u8,

    pub const min: BankInterest = .{ .percent = c.AI_BANK_INTEREST_MIN };
    pub const max: BankInterest = .{ .percent = c.AI_BANK_INTEREST_MAX };

    pub fn clamp(v: i32) BankInterest {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const CartEscort = struct {
    kind: u8,

    pub const count = c.AI_CART_ESCORTS;

    pub fn fromInt(v: i32) ?CartEscort {
        if (v < 0 or v >= count) return null;
        return .{ .kind = @intCast(v) };
    }
};

pub const CartPatrolLevel = struct {
    level: u8,

    pub const count = c.AI_CART_PATROL_LEVELS;

    pub fn fromInt(v: i32) ?CartPatrolLevel {
        if (v < 0 or v >= count) return null;
        return .{ .level = @intCast(v) };
    }
};

pub const CartPatrol = enum(u1) {
    off = c.AI_CART_PATROL_OFF,
    on = c.AI_CART_PATROL_ON,
};

pub const GoodsReserve = struct {
    quarters: u8,

    pub const max = c.AI_GOODS_RESERVE_QUARTERS;

    pub fn fromInt(v: i32) ?GoodsReserve {
        if (v < 0 or v > max) return null;
        return .{ .quarters = @intCast(v) };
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

    /// the building class (AIBTYPE.kind) whose upgrades hold the piece
    fn kind(p: BuildingPiece) u8 {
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
};

/// One of the order flags of the work settings that the master letter's checkboxes set (AIWORKSET.flags).
pub const WorkOrder = enum(u4) {
    active = c.AI_WORK_ORDER_ACTIVE,
    staff = c.AI_WORK_ORDER_STAFF,
    carts = c.AI_WORK_ORDER_CARTS,
    upgrades = c.AI_WORK_ORDER_UPGRADES,

    pub const count = c.AI_WORK_ORDERS;

    fn flag(o: WorkOrder) u32 {
        return @backingInt(o);
    }
};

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

/// A title number (AICHAR.professionTitle, AIBTYPE.jobs, PlayerRecord.job_by_group), whose group gm_TitleGroup gives.
pub const Title = enum(u8) {
    /// no job
    none = 0,
    _,
};

/// A profession the profession window offers: a title group (lcamt.c ai_ChangeProfessionWindow).
pub const Profession = struct {
    group: u8,

    pub const first = c.AI_PROFESSION_FIRST;
    pub const last = c.AI_PROFESSIONS;
    /// the action points a change costs: to a group whose title the character holds, to another (ai_ProfessionCost)
    pub const cost_held = c.AI_PROFESSION_COST_HELD;
    pub const cost_new = c.AI_PROFESSION_COST_NEW;

    pub fn fromInt(v: i32) ?Profession {
        if (v < first or v > last) return null;
        return .{ .group = @intCast(v) };
    }
};

/// A character's action points (AICHAR.actionPoints).
pub const ActionPoints = struct {
    points: u8,

    pub const max = c.AI_ACTION_POINTS_MAX;

    pub fn clamp(v: i32) ActionPoints {
        return .{ .points = @intCast(std.math.clamp(v, 0, max)) };
    }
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

/// The goods places of a production setting (ProductionSetting).
pub const setting_slots = c.AI_SETTING_SLOTS;

/// A goods weight of a production setting in percent: the master letter's goods sliders.
pub const SettingWeight = struct {
    percent: u8,

    pub const max = c.AI_SETTING_WEIGHT_TOTAL;

    pub fn clamp(v: i32) SettingWeight {
        return .{ .percent = @intCast(std.math.clamp(v, 0, max)) };
    }
};

pub const SettingWeights = [setting_slots]SettingWeight;

/// The goods places whose weight a spread leaves as it is (the master letter's goods pictures).
pub const SettingLocks = std.bit_set.Integer(setting_slots);

/// The place a production setting's next spread starts at (lcmap.c ai_SetSettingWeight).
pub const SettingSlot = struct {
    index: std.math.IntFittingRange(0, setting_slots - 1),

    pub fn fromInt(v: i32) ?SettingSlot {
        if (v < 0 or v >= setting_slots) return null;
        return .{ .index = @intCast(v) };
    }
};

pub const hire_rows = c.HE_HIRE_ROWS;

/// A row of the personnel book that a worker hire asks for (HEEVENT.workerHire.requests).
pub const HireRow = struct {
    index: std.math.IntFittingRange(0, hire_rows - 1),

    pub fn fromInt(v: i32) ?HireRow {
        if (v < 0 or v >= hire_rows) return null;
        return .{ .index = @intCast(v) };
    }
};

/// The book a worker is hired from: the personnel book hires the building type's apprentices, the mercenary book
/// mercenaries (lcdom.c ai_PersonnelBook, ai_MercenaryBook).
pub const HireStaff = enum(u1) {
    apprentice = c.HE_HIRE_APPRENTICE,
    mercenary = c.HE_HIRE_MERCENARY,

    /// the hire message's flag (AIMSG.hireFlag) each book sent
    pub fn flag(k: HireStaff) u8 {
        return switch (k) {
            .apprentice => 1,
            .mercenary => 0,
        };
    }
};

/// A production setting's sales factor in percent: the master letter's slider.
pub const SettingFactor = struct {
    percent: u8,

    pub const min = c.AI_SETTING_FACTOR_MIN;
    pub const max = c.AI_SETTING_FACTOR_MAX;

    pub fn clamp(v: i32) SettingFactor {
        return .{ .percent = @intCast(std.math.clamp(v, min, max)) };
    }
};

/// A building's production setting (lcmap.c, the chain ai_Settings): the goods its master draws his next product by
/// (ai_DrawSettingGood) and the factor he sells at (ai.c ai_SettingFactor).
pub const ProductionSetting = struct {
    raw: *c.AIPRODSETTING,

    /// 0: an empty place
    pub fn good(s: ProductionSetting, i: usize) i32 {
        return s.raw.slots[i].good;
    }

    pub fn weight(s: ProductionSetting, i: usize) u8 {
        return s.raw.slots[i].weight;
    }

    pub fn weights(s: ProductionSetting) SettingWeights {
        var out: SettingWeights = undefined;
        for (&out, 0..) |*x, i| x.* = .{ .percent = s.weight(i) };
        return out;
    }

    /// Of the used places: what a spread moves keeps it.
    pub fn weightSum(s: ProductionSetting) u32 {
        var sum: u32 = 0;
        for (s.raw.slots) |slot| {
            if (slot.good != 0) sum += slot.weight;
        }
        return sum;
    }

    pub fn locks(s: ProductionSetting) SettingLocks {
        var out: SettingLocks = .empty;
        for (s.raw.slots, 0..) |slot, i| out.setValue(i, slot.lock != 0);
        return out;
    }

    pub fn rotate(s: ProductionSetting) u8 {
        return s.raw.rotate;
    }

    /// As the master letter's slider shows it (lcamt.c ai_ShowWorkSettingsPage).
    pub fn factorPercent(s: ProductionSetting) i32 {
        return @intFromFloat(s.raw.factor * 100.0);
    }

    pub fn set(s: ProductionSetting, w: SettingWeights, l: SettingLocks, r: SettingSlot) void {
        for (&s.raw.slots, w, 0..) |*slot, x, i| {
            slot.weight = x.percent;
            slot.lock = @intFromBool(l.isSet(i));
        }
        s.raw.rotate = r.index;
    }

    /// As the master letter's slider set it (lcamt.c ai_MasterLetterSettings: the percent times 0.01f).
    pub fn setFactor(s: ProductionSetting, f: SettingFactor) void {
        s.raw.factor = @as(f32, @floatFromInt(f.percent)) * 0.01;
    }
};

pub const BuildingName = struct {
    bytes: [stored_name_len]u8,
    len: u8,

    pub const max_len = c.AI_BUILDING_NAME_MAX;

    comptime {
        std.debug.assert(max_len < stored_name_len);
    }

    pub fn fromBytes(s: []const u8) ?BuildingName {
        if (s.len > max_len) return null;
        for (s) |ch| if (!isAllowed(ch)) return null;
        var n: BuildingName = .{ .bytes = @splat(0), .len = @intCast(s.len) };
        @memcpy(n.bytes[0..s.len], s);
        return n;
    }

    pub fn slice(n: *const BuildingName) []const u8 {
        return n.bytes[0..n.len];
    }

    fn isAllowed(ch: u8) bool {
        return ch >= 32 and ch != 127;
    }
};

const stored_name_len = @typeInfo(@FieldType(the_world.Building, "name")).array.len;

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
        std.debug.assert(@sizeOf(c.AICHAR) == 0x21c);
        std.debug.assert(@sizeOf(c.G17SYSMSG) == 0x81);
        std.debug.assert(@sizeOf(c.AIBTYPE) == 0x24d);
        std.debug.assert(@sizeOf(c.AIGOOD) == 0x41);
    }
}

pub const Building = struct {
    raw: *the_world.Building,

    pub fn id(b: Building) BuildingId {
        return @fromBackingInt(@intCast(b.raw.id));
    }

    pub fn buildingType(b: Building) ?BuildingType {
        return std.enums.fromInt(BuildingType, b.raw.type);
    }

    pub fn owner(b: Building) ?CharId {
        return CharId.of(b.raw.owner);
    }

    pub fn isOwnedBy(b: Building, p: Player) bool {
        return b.owner() == p.id();
    }

    pub fn master(b: Building) ?CharId {
        return CharId.of(b.raw.master_id);
    }

    pub fn isMasteredBy(b: Building, p: Player) bool {
        return b.master() == p.id();
    }

    pub fn name(b: Building) BuildingName {
        const len = std.mem.indexOfScalar(u8, b.nameBytes(), 0) orelse stored_name_len;
        return .{ .bytes = b.nameBytes().*, .len = @intCast(len) };
    }

    pub fn setName(b: Building, n: BuildingName) void {
        b.nameBytes().* = @splat(0);
        @memcpy(b.nameBytes()[0..n.len], n.slice());
    }

    fn nameBytes(b: Building) *[stored_name_len]u8 {
        return @ptrCast(&b.raw.name);
    }

    pub fn wageRate(b: Building) i32 {
        return b.raw.wage_rate;
    }

    pub fn setWageRate(b: Building, v: Wage) void {
        b.raw.wage_rate = v.percent;
    }

    pub fn treatment(b: Building) i32 {
        return b.raw.treatment;
    }

    pub fn setTreatment(b: Building, v: Treatment) void {
        b.raw.treatment = @backingInt(v);
    }

    pub fn messengerFee(b: Building) i32 {
        return (&b.raw.data.bank.messenger_fee).*;
    }

    pub fn setMessengerFee(b: Building, v: BankFee) void {
        (&b.raw.data.bank.messenger_fee).* = v.percent;
    }

    pub fn exchangeFee(b: Building) i32 {
        return (&b.raw.data.bank.exchange_fee).*;
    }

    pub fn setExchangeFee(b: Building, v: BankFee) void {
        (&b.raw.data.bank.exchange_fee).* = v.percent;
    }

    pub fn interest(b: Building) i32 {
        return (&b.raw.data.bank.interest).*;
    }

    pub fn setInterest(b: Building, v: BankInterest) void {
        (&b.raw.data.bank.interest).* = v.percent;
    }

    pub fn workOrder(b: Building, o: WorkOrder) bool {
        return (&b.raw.work_set.flags).* & o.flag() != 0;
    }

    pub fn setWorkOrder(b: Building, o: WorkOrder, on: bool) void {
        setFlag((&b.raw.work_set.flags), o.flag(), on);
    }

    pub fn budget(b: Building) i32 {
        return b.raw.budget;
    }

    pub fn condition(b: Building) i32 {
        return b.raw.condition;
    }

    pub fn setCondition(b: Building, v: BuildingCondition) void {
        b.raw.condition = @intCast(v.condition);
    }

    pub fn setBudget(b: Building, v: Money) void {
        b.raw.budget = v.units;
    }

    /// Of a forest, quarry or mine (World.isResource) the value its lease is priced by with daySum; other classes
    /// hold other fields in these bytes.
    pub fn earnings(b: Building) i32 {
        return (&b.raw.data.income.earnings).*;
    }

    pub fn addEarnings(b: Building, v: Money) void {
        (&b.raw.data.income.earnings).* +%= v.units;
    }

    /// Of a forest, quarry or mine, as earnings.
    pub fn daySum(b: Building) i32 {
        return (&b.raw.data.income.day_sum).*;
    }
};

/// The character that runs a building for its owner (World.buildingMaster).
pub const Master = struct {
    raw: *c.AICHAR,

    pub fn id(m: Master) CharId {
        return @fromBackingInt(@intCast(m.raw.id));
    }

    pub fn workOrder(m: Master, o: WorkOrder) bool {
        return cField(m.raw, "flags1b4").* & o.flag() != 0;
    }

    /// Only the flag: the other bits of AICHAR.flags1b4 are the marks of the master's AI.
    pub fn setWorkOrder(m: Master, o: WorkOrder, on: bool) void {
        setFlag(cField(m.raw, "flags1b4"), o.flag(), on);
    }

    pub fn budget(m: Master) i32 {
        return cField(m.raw, "budget").*;
    }

    /// Any change: the master's AI takes its spending off the budget unchecked (ai.c).
    pub fn addBudget(m: Master, by: i32) void {
        cField(m.raw, "budget").* +%= by;
    }
};

/// r at the end of the list, as gm_CreateObject links a new object
fn appendTo(w: World, list: *align(1) ?*c.AIOBJ, r: *the_world.Object) void {
    if (objectOf(list.*)) |first| {
        var last = first;
        while (objectOf(w.links(last).next)) |next| last = next;
        w.links(last).next = objectToC(r);
    } else {
        list.* = objectToC(r);
    }
}

/// an object as C's lists point at it (ai_ObjectLinks, AICHAR.inventory), whose translation for Zig knows only its tag
fn objectOf(p: ?*c.AIOBJ) ?*the_world.Object {
    return @ptrCast(@alignCast(p));
}

fn objectToC(o: *the_world.Object) *c.AIOBJ {
    return @ptrCast(o);
}

/// a building as C's records point at it (AICHAR.workplace, residence), whose translation for Zig knows only its tag
fn fromC(p: ?*c.AIBLD) ?*the_world.Building {
    return @ptrCast(@alignCast(p));
}

fn toC(b: *the_world.Building) *c.AIBLD {
    return @ptrCast(b);
}

fn setFlag(flags: *align(1) u32, flag: u32, on: bool) void {
    if (on) flags.* |= flag else flags.* &= ~flag;
}

pub const Object = struct {
    raw: *the_world.Object,

    pub fn id(o: Object) ObjectId {
        return @fromBackingInt(o.raw.obj_id);
    }

    pub fn escort(o: Object) i32 {
        return o.raw.data.cart.escort;
    }

    pub fn setEscort(o: Object, v: CartEscort) void {
        o.raw.data.cart.escort = @intCast(v.kind);
    }

    pub fn patrolLevel(o: Object) i32 {
        return o.raw.data.cart.patrol_level;
    }

    pub fn setPatrolLevel(o: Object, v: CartPatrolLevel) void {
        o.raw.data.cart.patrol_level = v.level;
    }

    pub fn patrolOn(o: Object) i32 {
        return o.raw.data.cart.patrol_on;
    }

    pub fn setPatrolOn(o: Object, v: CartPatrol) void {
        o.raw.data.cart.patrol_on = @backingInt(v);
    }

    pub fn reserve(o: Object) u32 {
        return o.raw.data.store.reserve;
    }

    pub fn setReserve(o: Object, v: GoodsReserve) void {
        o.raw.data.store.reserve = v.quarters;
    }

    /// a salon's (World.isSalon): the next feast's menu
    pub fn feastMenu(o: Object) u8 {
        return o.raw.data.feast.menu;
    }

    pub fn setFeastMenu(o: Object, v: FeastPick) void {
        o.raw.data.feast.menu = v.rank;
    }

    /// a salon's (World.isSalon): the next feast's musicians
    pub fn feastMusic(o: Object) u8 {
        return o.raw.data.feast.music;
    }

    pub fn setFeastMusic(o: Object, v: FeastPick) void {
        o.raw.data.feast.music = v.rank;
    }
};

pub const EventId = enum(i32) { _ };

/// A reading of the game clock (the_world.Clock).
pub const Time = struct {
    year: i32,
    hour: u16,
    min: i32,
    sec: i32,

    pub const per_minute = 60;
    pub const per_hour = 60;
    pub const per_day = 24;

    /// hour:mm:ss, for the trace
    pub fn format(t: Time, out: *std.Io.Writer) std.Io.Writer.Error!void {
        const clock = .{ t.hour, @as(u32, @bitCast(t.min)), @as(u32, @bitCast(t.sec)) };
        try out.print("{d}:{d:0>2}:{d:0>2}", clock);
    }

    /// t a Clock, or C's AITIME in a record that is not yet the World's
    fn of(t: anytype) Time {
        return .{ .year = t.year, .hour = t.hour, .min = t.min, .sec = t.sec };
    }

    /// t later by the minutes and seconds, carried into the hour and the day as f3gmt.c gm_AddTime carries them
    pub fn later(t: Time, minutes: u8, seconds: u8) Time {
        var r = t;
        r.sec += seconds;
        r.min += @divTrunc(r.sec, per_minute);
        r.sec = @rem(r.sec, per_minute);
        r.min += minutes;
        var h: i32 = r.hour + @divTrunc(r.min, per_hour);
        r.min = @rem(r.min, per_hour);
        while (h >= per_day) : (h -= per_day) r.year += 1;
        r.hour = @intCast(h);
        return r;
    }
};

/// the minutes a claimed watch stays bound before its run looks again (he_c.c he_DetectAttack)
pub const watch_bind_minutes = c.HE_WATCH_BIND_MINUTES;

/// A stage a watch's step sets (he_person.c he_RunPatrol).
pub const PatrolStage = enum(i32) {
    ended = c.HE_STAGE_ENDED,
    target = c.HE_PATROL_TARGET,
    home = c.HE_PATROL_HOME,
    walking = c.HE_PATROL_WALKING,
    next = c.HE_PATROL_NEXT,
};

pub const patrol_guards = @typeInfo(CFieldType(c.HEEVENTTAIL, "patrolGuards")).array.len;
pub const patrol_way = @typeInfo(CFieldType(c.HEEVENTTAIL, "patrolWay")).array.len;

/// Places of a watch's guards (HEEVENT.patrolGuards), as pcmd_PatrolStep's drop names them.
pub const PatrolGuards = std.bit_set.Integer(patrol_guards);

/// A watch's way points (HEEVENT.patrolWay): buildings, null none.
pub const PatrolWay = [patrol_way]?BuildingId;

/// The index of a watch's next way point (HEEVENT.patrolStep): 0 .. patrol_way, past the last one at patrol_way.
pub const PatrolStep = struct {
    index: u8,

    pub fn fromInt(v: i32) ?PatrolStep {
        if (v < 0 or v > patrol_way) return null;
        return .{ .index = @intCast(v) };
    }
};

/// The parts of a watch that a patrol step sets (pcmd_PatrolStep's set, the HE_PATROL_SET_* bits).
pub const PatrolSet = packed struct(u6) {
    stage: bool = false,
    end: bool = false,
    step: bool = false,
    round: bool = false,
    way: bool = false,
    release: bool = false,

    comptime {
        const bits = .{
            .{ "stage", c.HE_PATROL_SET_STAGE }, .{ "end", c.HE_PATROL_SET_END },
            .{ "step", c.HE_PATROL_SET_STEP },   .{ "round", c.HE_PATROL_SET_ROUND },
            .{ "way", c.HE_PATROL_SET_WAY },     .{ "release", c.HE_PATROL_SET_RELEASE },
        };
        for (bits) |b| std.debug.assert(1 << @bitOffsetOf(PatrolSet, b[0]) == b[1]);
    }
};

/// An event record (he_Evts; HEEVENT), with the fields of a watch, the patrol event HE_STREIFE.
/// The jobs the player's windows put a building's workers on (HEEVENT.kind): lc.c ai_ProductionWindow, the mining and
/// deposit windows, the thieves' guild's attack and pickpocket windows (lc.c, crimewin.c).
pub const WindowJob = enum(u8) {
    production = c.HE_PRODUKTION,
    mining = c.HE_ABBAU,
    deposits = c.HE_VORKOMMEN_SUCHEN,
    new_deposits = c.HE_NEUE_VORKOMMEN_SUCHEN,
    attack = c.HE_ANGRIFF,

    /// whether it waits for its first workers before it works (Event.startWork): all but the attack, which its
    /// message makes with its crew
    pub fn waitsForWorkers(k: WindowJob) bool {
        return k != .attack;
    }
};

/// The kinds of event that ask a human a question (include/he.h HE_QUESTION_ASKING): shared kinds
/// (src/zig/aishared.zig shared_kinds) whose window the player answers by the command event_answer.
pub const Question = enum(u8) {
    feast_invitation = c.HE_FEST_MSG,
    protection = c.HE_SCHUTZGELD_MSG,
    ransom_demand = c.HE_LOESEGELD,
    denunciation = c.HE_ANSCHWAERZEN_MSG,
    duel_challenge = c.HE_BELEIDIGUNG_MSG,
    master_exam = c.HE_MEISTER_PRUEFUNG_MSG,
    donation = c.HE_EVT_SPENDE,
    investment = c.HE_EVT_BETEILIGUNG_MSG,
    exam_offer = c.HE_MEISTER_PRUEFUNG_FRAGE,
    office_award = c.HE_REICHSAMT_VERGABE,
    plunder_offer = c.HE_PAKT_ANGEBOT,
    grave_lease = c.HE_GRABPACHT,
    building_offer = c.HE_GEB_KAUFANGEBOT,
    bribe = c.HE_KERKER_MEISTER_BESTECHEN,
    exam_passed = c.HE_MEISTER_BESTANDEN,
    title = c.HE_TITEL_VERGABE,
    skill_level = c.HE_AMT_VERGABE,

    comptime {
        // an answer moves a record that every machine runs alike only where its kind is shared
        for (std.enums.values(Question)) |q| {
            if (!aishared.kindShared(@backingInt(q)))
                @compileError("a question kind not in shared_kinds: " ++ @tagName(q));
        }
    }
};

/// A question's answer, its window's button (include/he.h HE_ANSWER_*).
pub const Answer = enum(i32) {
    yes = c.HE_ANSWER_YES,
    no = c.HE_ANSWER_NO,
    dismiss = c.HE_ANSWER_DISMISS,

    comptime {
        std.debug.assert(@typeInfo(Answer).@"enum".field_names.len == c.HE_ANSWERS);
    }
};

/// the stage in which a question waits for its answer
pub const question_asking: i32 = c.HE_QUESTION_ASKING;
/// an answered question's stage, plus the answer
pub const question_answered: i32 = c.HE_QUESTION_ANSWERED;

/// One of a courtship round's gifts (HEEVENT.pairPick / pairPrice), the courtship window's buttons.
pub const PairGift = struct {
    index: u8,

    pub const count = @typeInfo(CFieldType(c.HEEVENTTAIL, "pairPick")).array.len;

    pub fn fromInt(v: i32) ?PairGift {
        if (v < 0 or v >= count) return null;
        return .{ .index = @intCast(v) };
    }
};

/// A courtship's stage of its rounds, in which a gift is paid; a gift's rounds and their scale (include/he.h
/// HE_COURTSHIP_*).
pub const courtship_rounds: i32 = c.HE_COURTSHIP_ROUNDS;
pub const courtship_gift_scale: f32 = c.HE_COURTSHIP_GIFT_SCALE;
pub const courtship_gift_rounds: i8 = c.HE_COURTSHIP_GIFT_ROUNDS;
pub const courtship_gift_minutes: u8 = c.HE_COURTSHIP_GIFT_MINUTES;
/// the action points an affair against a lover costs
pub const lover_affair_cost: i32 = c.HE_LOVER_AFFAIR_COST;

/// The stages of the lover event (include/he.h HE_LOVER_*).
pub const LoverStage = enum(i32) {
    running = c.HE_LOVER_RUNNING,
    ending = c.HE_LOVER_ENDING,
    starting = c.HE_LOVER_STARTING,
    affair = c.HE_LOVER_AFFAIR,
};

pub const Event = struct {
    raw: *the_world.Event,

    /// null: no question
    pub fn question(e: Event) ?Question {
        return std.enums.fromInt(Question, e.raw.kind);
    }

    /// The question answered: its stage HE_QUESTION_ANSWERED + the answer, due at `now`, so that its run in the
    /// events' region acts on it.
    pub fn answer(e: Event, a: Answer, now: Time) void {
        e.raw.stage = question_answered + @backingInt(a);
        e.setEnd(now);
    }

    pub fn id(e: Event) EventId {
        return @fromBackingInt(e.raw.id);
    }

    /// the netId of the character it is for
    pub fn character(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.char_net_id)));
    }

    pub fn isWatch(e: Event) bool {
        return e.raw.kind == c.HE_STREIFE;
    }

    pub fn stage(e: Event) i32 {
        return e.raw.stage;
    }

    pub fn setStage(e: Event, v: PatrolStage) void {
        e.raw.stage = @backingInt(v);
    }

    pub fn end(e: Event) Time {
        return .of(e.raw.end);
    }

    pub fn setEnd(e: Event, t: Time) void {
        e.raw.end = .{ .year = t.year, .hour = t.hour, .min = t.min, .sec = t.sec };
    }

    /// the attack the watch is bound to; null: free
    pub fn patrolWait(e: Event) ?EventId {
        const v = cField(e.raw, "patrolWait").*;
        return if (v == free_watch) null else @fromBackingInt(v);
    }

    pub fn setPatrolWait(e: Event, attack: ?EventId) void {
        cField(e.raw, "patrolWait").* = if (attack) |a| @backingInt(a) else free_watch;
    }

    /// patrolWait of a watch no attack is bound to
    pub const free_watch: i32 = c.HE_WATCH_FREE;

    /// the netIds of its guards, -1 none
    pub fn patrolGuards(e: Event) [patrol_guards]i32 {
        return cField(e.raw, "patrolGuards").*;
    }

    pub fn hasGuard(e: Event) bool {
        return std.mem.indexOfNone(i32, &e.patrolGuards(), &.{no_guard}) != null;
    }

    pub fn dropGuards(e: Event, places: PatrolGuards) void {
        const g = cField(e.raw, "patrolGuards");
        var it = places.iterator(.{});
        while (it.next()) |i| g[i] = no_guard;
    }

    /// a guard place without a guard
    pub const no_guard: i32 = -1;

    pub fn patrolStep(e: Event) i32 {
        return cField(e.raw, "patrolStep").*;
    }

    pub fn setPatrolStep(e: Event, v: PatrolStep) void {
        cField(e.raw, "patrolStep").* = v.index;
    }

    pub fn patrolRound(e: Event) u8 {
        return cField(e.raw, "patrolRound").*;
    }

    pub fn setPatrolRound(e: Event, v: u8) void {
        cField(e.raw, "patrolRound").* = v;
    }

    pub fn patrolWay(e: Event) PatrolWay {
        var out: PatrolWay = undefined;
        for (&out, cField(e.raw, "patrolWay").*) |*o, v| o.* = if (v == no_building) null else @fromBackingInt(v);
        return out;
    }

    pub fn setPatrolWay(e: Event, way: PatrolWay) void {
        for (cField(e.raw, "patrolWay"), way) |*o, v| o.* = if (v) |b| @backingInt(b) else no_building;
    }

    /// the building it belongs to (HEEVENT.from)
    pub fn from(e: Event) BuildingId {
        return @fromBackingInt(e.raw.from_id);
    }

    /// null: no job a window gives
    pub fn windowJob(e: Event) ?WindowJob {
        return std.enums.fromInt(WindowJob, e.raw.kind);
    }

    /// A job waiting for its first workers starts work (he_b.c he_RunProduktion's stage 1, which ends a job without
    /// workers); its stage before.
    pub fn startWork(e: Event) i32 {
        const before = e.raw.stage;
        if (before == c.HE_JOB_WAITING) e.raw.stage = c.HE_JOB_WORKING;
        return before;
    }

    /// a way point without a building
    pub const no_building: i32 = -1;

    /// whether a worker hire asks for the row (HEEVENT.workerHire.requests)
    pub fn hireAsked(e: Event, r: HireRow) bool {
        return e.raw.kind_data.worker_hire.requests[r.index] != 0;
    }

    /// A worker hire asks for the row too, as the personnel book's click asked a running hire (he_c.c
    /// he_RunHireWorker hires the asked rows one by one).
    pub fn askHire(e: Event, r: HireRow) void {
        e.raw.kind_data.worker_hire.requests[r.index] = 1;
    }

    pub fn isCourtship(e: Event) bool {
        return e.raw.kind == c.HE_WERBUNG;
    }

    pub fn isLover(e: Event) bool {
        return e.raw.kind == c.HE_GELIEBTE;
    }

    /// a pair event's first partner (HEEVENT.partner1): the courting character
    pub fn partner1(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(cField(e.raw, "partner1").*)));
    }

    /// a pair event's second partner (HEEVENT.partner2): the courted character
    pub fn partner2(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(cField(e.raw, "partner2").*)));
    }

    /// the character who keeps a lover and pays her
    pub fn loverKeeper(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(cField(e.raw, "loverKeeper").*)));
    }

    /// a courtship's rounds held and the rounds it takes
    pub fn pairRound(e: Event) i8 {
        return cField(e.raw, "pairRound").*;
    }

    pub fn pairRounds(e: Event) i8 {
        return cField(e.raw, "pairRounds").*;
    }

    pub fn setPairRound(e: Event, v: i8) void {
        cField(e.raw, "pairRound").* = v;
    }

    /// whether a courtship's round drew its gifts and waits for one
    pub fn pairDrawn(e: Event) bool {
        return cField(e.raw, "pairDrawn").* != 0;
    }

    pub fn setPairDrawn(e: Event, v: bool) void {
        cField(e.raw, "pairDrawn").* = @intFromBool(v);
    }

    pub fn pairPick(e: Event, g: PairGift) u8 {
        return cField(e.raw, "pairPick")[g.index];
    }

    pub fn pairPrice(e: Event, g: PairGift) i32 {
        return cField(e.raw, "pairPrice")[g.index];
    }

    /// the year of a lover's last affair (HEEVENT.loverAffairYear), -1 none
    pub fn loverAffairYear(e: Event) i32 {
        return cField(e.raw, "loverAffairYear").*;
    }

    pub fn setLoverAffairYear(e: Event, year: i32) void {
        cField(e.raw, "loverAffairYear").* = year;
    }

    pub fn setLoverStage(e: Event, v: LoverStage) void {
        e.raw.stage = @backingInt(v);
    }
};

/// The field `name` of the record at raw as C names it, also one in an anonymous struct or union of the record, and
/// a member's field as "member.field".
fn cField(raw: anytype, comptime name: []const u8) *align(1) CFieldType(CFields(@TypeOf(raw.*)), name) {
    if (@TypeOf(raw.*) == the_world.Event) return cField(@as(*c.HEEVENTTAIL, @ptrCast(&raw.kind_data)), name);
    const offset = comptime fieldOffset(@TypeOf(raw.*), name).?;
    return @ptrCast(@as([*]u8, @ptrCast(raw)) + offset);
}

const EventRef = the_world.Ref(the_world.Event);

/// an event record of the fields in init, the others 0: for the tests, which make the records C makes
fn newEvent(init: anytype) the_world.Event {
    return std.mem.zeroInit(the_world.Event, init);
}

/// the C record whose fields cField names in a T: of an event its kinds' over its tail
fn CFields(comptime T: type) type {
    return if (T == the_world.Event) c.HEEVENTTAIL else T;
}

/// the comptime branches a search of HEEVENT's union of event kinds takes
const field_search_quota = 100_000;

fn CFieldType(comptime T: type, comptime name: []const u8) type {
    @setEvalBranchQuota(field_search_quota);
    if (std.mem.indexOfScalar(u8, name, '.')) |dot| return CFieldType(CFieldType(T, name[0..dot]), name[dot + 1 ..]);
    const names, const types = fieldsOf(T) orelse @compileError(@typeName(T) ++ " has no field " ++ name);
    for (names, types) |f, F| {
        if (std.mem.eql(u8, f, name)) return F;
        if (isAnonymous(f) and fieldsOf(F) != null and fieldOffset(F, name) != null) return CFieldType(F, name);
    }
    @compileError(@typeName(T) ++ " has no field " ++ name);
}

/// The offset of T's field `name` as C names it, also of one in an anonymous struct or union of T and of a member's
/// field as "member.field"; null when T has no such field.
fn fieldOffset(comptime T: type, name: []const u8) ?usize {
    @setEvalBranchQuota(field_search_quota);
    const names, const types = comptime fieldsOf(T) orelse return null;
    inline for (names, types) |f, F| {
        const offset = if (@typeInfo(T) == .@"struct") @offsetOf(T, f) else 0;
        if (std.mem.eql(u8, f, name)) return offset;
        if (comptime fieldsOf(F) != null) {
            if (std.mem.startsWith(u8, name, f) and name.len > f.len and name[f.len] == '.') {
                if (fieldOffset(F, name[f.len + 1 ..])) |o| return offset + o;
            }
        }
        if (comptime isAnonymous(f)) {
            if (fieldOffset(F, name)) |o| return offset + o;
        }
    }
    return null;
}

fn fieldsOf(comptime T: type) ?struct { []const [:0]const u8, []const type } {
    return switch (@typeInfo(T)) {
        .@"struct" => |s| .{ s.field_names, s.field_types },
        .@"union" => |u| .{ u.field_names, u.field_types },
        else => null,
    };
}

/// translate-c's name for an anonymous struct or union member
fn isAnonymous(field: []const u8) bool {
    return std.mem.startsWith(u8, field, "unnamed_");
}

/// A player's record of the round's figures (the_world.PlayerRecord), which every machine clears at the day end (main.c
/// main_CloseRoundFigures).
pub const RoundFigures = struct {
    raw: *the_world.PlayerRecord,

    pub fn spent(r: RoundFigures, kind: Spending) i32 {
        return r.line(kind).*;
    }

    /// added as the original's += did, which wrapped in the image
    pub fn book(r: RoundFigures, kind: Spending, amount: Spent) void {
        const l = r.line(kind);
        l.* +%= amount.units;
    }

    fn line(r: RoundFigures, kind: Spending) *i32 {
        return switch (kind) {
            .upgrade => &r.raw.upgrade_spent,
            .renovation => &r.raw.renovation_spent,
            .repaid => &r.raw.loans_repaid,
            .dark => &r.raw.spy_paid,
            .other => &r.raw.cart_spent,
        };
    }
};

pub const Player = struct {
    raw: *c.AICHAR,

    pub fn id(p: Player) CharId {
        return @fromBackingInt(@intCast(p.raw.id));
    }

    pub fn netId(p: Player) NetId {
        return @fromBackingInt(@intCast(p.raw.netId));
    }

    pub fn crest(p: Player) i32 {
        return p.raw.crestPicture;
    }

    /// the player's own building (AICHAR.residence), the residence; null: none, or a free record
    pub fn home(p: Player) ?Building {
        const b = fromC(p.raw.residence) orelse return null;
        return if (b.type != 0) .{ .raw = b } else null;
    }

    pub fn setCrest(p: Player, v: Crest) void {
        p.raw.crestPicture = v.picture();
    }

    pub fn job(p: Player) Title {
        return @fromBackingInt(p.raw.professionTitle);
    }

    /// the days served in the job (World.setJob clears them for a new one)
    pub fn jobDays(p: Player) i32 {
        return p.raw.jobDays;
    }

    pub fn actionPoints(p: Player) i32 {
        return p.raw.actionPoints;
    }

    pub fn setActionPoints(p: Player, v: ActionPoints) void {
        p.raw.actionPoints = v.points;
    }

    pub fn level(p: Player) u8 {
        return p.raw.titleLevel;
    }

    pub fn setLevel(p: Player, v: TitleLevel) void {
        p.raw.titleLevel = v.level;
    }

    pub fn person(p: Player) Person {
        return .{ .raw = p.raw };
    }

    pub fn ailments(p: Player) u32 {
        return p.raw.ailments;
    }

    /// sick by a disease, as ord.c ord_MedicusOrder asks
    pub fn hasDisease(p: Player) bool {
        return p.raw.ailments & c.AI_AILMENTS_DISEASES != 0;
    }

    /// The disease 2 at its least severity in its field, as gm_CatchMinorDisease writes it; the health it would take
    /// is left as it is.
    pub fn catchDisease(p: Player) void {
        p.raw.ailments |= c.AI_AILMENT_DISEASE2;
    }

    pub fn officeKind(p: Player) u8 {
        return p.raw.officeKind;
    }
};

/// A title level (AICHAR.titleLevel), which the level orders test (ord.c).
pub const TitleLevel = struct {
    level: u8,

    pub const first = c.AI_LEVEL_FIRST;
    pub const last = c.AI_LEVEL_LAST;

    pub fn fromInt(v: i32) ?TitleLevel {
        if (v < first or v > last) return null;
        return .{ .level = @intCast(v) };
    }
};

/// AIBLD.condition: renovated below a roll (main.c main_EndRound), destroyed at 0
pub const BuildingCondition = struct {
    condition: u8,

    pub const max = c.AI_BLD_CONDITION_MAX;

    pub fn fromInt(v: i32) ?BuildingCondition {
        if (v < 0 or v > max) return null;
        return .{ .condition = @intCast(v) };
    }
};

/// AICHAR.relatives' none, as gm_KillSpieler and the divorce write it
const no_relative: i32 = -1;

/// Any character, as f3gmt.c gm_FindChar finds one by its netId (World.person).
pub const Person = struct {
    raw: *c.AICHAR,

    pub fn id(q: Person) CharId {
        return @fromBackingInt(@intCast(q.raw.id));
    }

    pub fn netId(q: Person) NetId {
        return @fromBackingInt(@intCast(q.raw.netId));
    }

    pub fn isHuman(q: Person) bool {
        const kind = std.enums.fromInt(CharKind, q.raw.kind) orelse return false;
        return kind.isHuman();
    }

    /// alive as the courtship sees a spouse (ord.c ord_ApplyForOffice): a lifeState and not AICHAR_DEAD
    pub fn isAlive(q: Person) bool {
        return q.raw.lifeState != 0 and q.raw.kind != c.AICHAR_DEAD;
    }

    pub fn sex(q: Person) u8 {
        return q.raw.sex;
    }

    pub fn level(q: Person) u8 {
        return q.raw.titleLevel;
    }

    /// the husband or wife (AICHAR.relatives[0]); null: none
    pub fn spouse(q: Person) ?NetId {
        const v = q.raw.relatives[0];
        return if (v == no_relative) null else @fromBackingInt(@as(u32, @bitCast(v)));
    }

    /// the family word (AICHAR.familyId), the player record's slot of a dynasty head
    pub fn family(q: Person) u16 {
        return q.raw.familyId;
    }

    /// the building the character works for (AICHAR.workplace); null: none. Its owner leads him (f3gmt.c
    /// gm_PermissionBits' 0x800, which lets a player select him)
    pub fn workplace(q: Person) ?Building {
        return .{ .raw = fromC(cField(q.raw, "workplace").*) orelse return null };
    }

    /// the kind of his job (AICHAR.jobKind), 0: none
    pub fn jobKind(q: Person) u8 {
        return q.raw.jobKind;
    }
};

/// An office kind (Office.kind, AICHAR.officeKind): an index of amt_Kinds, not 0 (none).
pub const OfficeKind = struct {
    kind: u8,

    pub const max = c.AMT_KINDS - 1;

    pub fn fromInt(v: i32) ?OfficeKind {
        if (v < 1 or v > max) return null;
        return .{ .kind = @intCast(v) };
    }
};

/// An office record of amt_Offices (src/zig/world/office.zig).
pub const Office = struct {
    raw: *the_world.Office,

    pub fn index(o: Office) u8 {
        return o.raw.number;
    }

    /// the holder's netId; null: none
    pub fn owner(o: Office) ?NetId {
        return if (o.raw.holder == no_owner) null else @fromBackingInt(@as(u32, @bitCast(o.raw.holder)));
    }

    /// Office.holder's none (amt_InitTable)
    const no_owner: c_int = -1;
};

/// A news box's picture, he_ShowNews' news id (HEEVENT.msgBoxPic), by the names he.h gives them.
pub const NewsPicture = enum(c_int) {
    office = c.HE_NEWS_OFFICE,
};

/// A notice's text: he.c's buffer holds it with its NUL, and the C copies it up to its first NUL.
pub const NoticeText = struct {
    bytes: []const u8,

    pub const max_len = c.HE_NEWS_TEXT_MAX - 1;

    pub fn fromBytes(s: []const u8) ?NoticeText {
        if (s.len > max_len or std.mem.indexOfScalar(u8, s, 0) != null) return null;
        return .{ .bytes = s };
    }
};

/// What a test world keeps of World.notice: the event ids he_Notice counts and the last notice.
pub const NoticeLog = struct {
    event_id: i32 = 0,
    player: ?NetId = null,
    picture: ?NewsPicture = null,
    text: [NoticeText.max_len]u8 = undefined,
    text_len: usize = 0,

    pub fn lastText(l: *const NoticeLog) []const u8 {
        return l.text[0..l.text_len];
    }
};

/// What holds money in its object list, as the ids of cm.c's money moves name it (gm_FindById): a player's inventory,
/// a building's objects or the list an object holds (a room's).
pub const MoneyHolder = union(enum) {
    player: Player,
    building: Building,
    object: Object,

    fn list(h: MoneyHolder, w: World) *align(1) ?*c.AIOBJ {
        return switch (h) {
            .player => |p| cField(p.raw, "inventory"),
            .building => |b| w.objectsOf(b),
            .object => |o| &w.links(o.raw).list,
        };
    }

    /// The id the original's message named it by, which gm_CreateObject writes as AIOBJ.heldBy: a character's
    /// netId, a building's id, an object's objId.
    fn id(h: MoneyHolder) i32 {
        return switch (h) {
            .player => |p| @bitCast(p.raw.netId),
            .building => |b| b.raw.id,
            .object => |o| o.raw.obj_id,
        };
    }

    /// What gm_CreateObject writes as AIOBJ.belongsTo: the id for a character or a building, an object's own holderId
    /// (the character or building the object belongs to).
    fn holderId(h: MoneyHolder) i32 {
        return switch (h) {
            .player, .building => h.id(),
            .object => |o| o.raw.belongs_to,
        };
    }
};

/// The counters a money object made or removed changes: the World's next object id (the_world.Ids), which netsum.c's
/// table g holds, and f3gm_ObjectCount, the records in use that gm_FindById and gm_Query walk.
pub const ObjectCounters = struct {
    next_id: *i32,
    in_use: *c_int,
};

pub const World = struct {
    buildings: []the_world.Building,
    /// the head of each building's object list, by the building's place in buildings (ai_BuildingObjects)
    building_objects: []?*c.AIOBJ,
    chars: []c.AICHAR,
    building_types: []const c.AIBTYPE = &.{},
    objects: []the_world.Object = &.{},
    /// each object's place among the lists, by its place in objects (ai_ObjectLinks)
    object_links: []c.AIOBJLINKS = &.{},
    object_types: []const c.AIGOOD = &.{},
    player_records: []the_world.PlayerRecord = &.{},
    title_groups: []const u8 = &.{},
    building_jobs: []const u8 = &.{},
    /// the object prototype the money is counted in; 0: none
    currency: u16 = 0,
    /// the money one unit of the player's currency is worth (f3gmt.c gm_PlayerFactor); 0: none
    currency_rate: i32 = 0,
    /// null: no money object can be made or removed
    object_counters: ?ObjectCounters = null,
    /// the town's character (World.town); null: none
    town_char: ?CharId = null,
    events: []the_world.Event = &.{},
    /// the game clock (ai_Clock); null: none, World.now reads a zero clock
    clock: ?*const the_world.Clock = null,
    /// what World.assignBuilding runs; the tests' worlds write the two fields only
    assign_building: *const fn (Building, CharId, CharId) void = assignFields,
    /// what World.notice runs; the tests' worlds log it in notice_log
    make_notice: *const fn (World, Player, NewsPicture, NoticeText) void = logNotice,
    notice_log: ?*NoticeLog = null,
    /// whether the test player's setups apply (testplay.h tp_SetupsOn: the game flag of the host's TESTSETUP)
    test_setups: bool = false,
    offices: []the_world.Office = &.{},
    /// what World.giveOffice runs; the tests' worlds write the record and the holder's office kind only
    give_office: *const fn (Office, Player) void = giveOfficeFields,
    /// the head of the production settings chain (lcmap.c ai_Settings); null: none
    settings: ?*[*c]c.AIPRODSETTING = null,
    /// what World.makeProductionSetting runs; the tests' worlds link spare_setting
    make_setting: *const fn (World, Building) ?*c.AIPRODSETTING = linkSpareSetting,
    /// what World.moveToJob runs; the tests' worlds write the job and its kind only
    move_to_job: *const fn (World, Person, ?Event) void = jobFields,
    spare_setting: ?*c.AIPRODSETTING = null,
    /// what World.runHistory runs; the tests' worlds keep the command in history_log
    run_history: *const fn (World, HistoryCommand) void = logHistory,
    history_log: ?*?HistoryCommand = null,
    /// what World.startWorkerHire runs; the tests' worlds write the record's fields in a free one
    start_worker_hire: *const fn (World, WorkerHire) void = workerHireFields,

    pub fn game() World {
        return .{
            .buildings = the_world.buildings,
            .building_objects = &c.ai_BuildingObjects,
            .chars = &c.ai_Chars,
            .building_types = if (c.ai_BTypesPtr == null) &.{} else c.ai_BTypesPtr[0..building_types],
            .objects = the_world.objects,
            .object_links = &c.ai_ObjectLinks,
            .object_types = if (c.ai_Goods == null) &.{} else c.ai_Goods[0..object_types],
            .player_records = the_world.player_records,
            .title_groups = &c.gm_TitleGroups,
            .building_jobs = &c.gm_BuildingJobs,
            // the money good of the home town's slot, as the interface pays with ai_TownSlot: the city file
            // and the saves give both, the same on every machine (netsum.c's table g holds them)
            .currency = if (c.ai_TownSlot < c.GM_TOWNS) c.ai_Towns[c.ai_TownSlot].moneyGood else 0,
            .currency_rate = if (c.ai_TownSlot < c.GM_TOWNS)
                currencyRate(c.ai_Towns[c.ai_TownSlot].moneyGood)
            else
                0,
            .object_counters = .{ .next_id = &the_world.ids.next_object_id, .in_use = &c.f3gm_ObjectCount },
            .town_char = if (@as(?*c.AICHAR, c.ai_TownChar)) |t| CharId.of(t.id) else null,
            .events = the_world.events[0..the_world.event.shared_count],
            .clock = the_world.clock,
            .assign_building = gameAssignBuilding,
            .make_notice = gameNotice,
            // the game flag, the host's, which the session hands to every machine alike
            .test_setups = c.tp_SetupsOn != 0,
            .offices = the_world.offices,
            .give_office = gameGiveOffice,
            .settings = &c.ai_Settings,
            .make_setting = gameMakeSetting,
            .move_to_job = gameMoveToJob,
            .run_history = gameRunHistory,
            .start_worker_hire = gameStartWorkerHire,
        };
    }

    /// The history's text command, as the yearly history runs it (hst.c hst_ParseCommandline_2nd_Pass), on every
    /// machine in the events' region, where the shared kinds' events it makes apply in place (testplay.c
    /// tp_RunHistory).
    pub fn runHistory(w: World, k: HistoryCommand) void {
        w.run_history(w, k);
    }

    fn gameRunHistory(_: World, k: HistoryCommand) void {
        c.tp_RunHistory(@backingInt(k));
    }

    fn logHistory(w: World, k: HistoryCommand) void {
        const l = w.history_log orelse return;
        l.* = k;
    }

    fn gameMakeSetting(_: World, b: Building) ?*c.AIPRODSETTING {
        _ = c.ai_ProdSetting(toC(b.raw));
        return c.ai_FindSetting(b.raw.id);
    }

    /// spare_setting for b at the chain's head, as ai_ProdSetting links a new one: for the tests, which have no C game
    fn linkSpareSetting(w: World, b: Building) ?*c.AIPRODSETTING {
        const s = w.spare_setting orelse return null;
        const head = w.settings orelse return null;
        s.bldId = b.raw.id;
        s.next = head.*;
        head.* = s;
        return s;
    }

    /// As lcmap.c ai_FindSetting finds it by the building's id.
    pub fn productionSetting(w: World, b: Building) ?ProductionSetting {
        const head = w.settings orelse return null;
        var s: ?*c.AIPRODSETTING = head.*;
        while (s) |r| : (s = r.next) {
            if (r.bldId == b.raw.id) return .{ .raw = r };
        }
        return null;
    }

    /// A new setting of the building, as the master letter's first opening made it (lcmap.c ai_ProdSetting: the goods
    /// of its type, even weights, a seed from the masters' stream); null for a building without goods.
    pub fn makeProductionSetting(w: World, b: Building) ?ProductionSetting {
        const s = w.make_setting(w, b) orelse return null;
        return .{ .raw = s };
    }

    fn gameGiveOffice(o: Office, p: Player) void {
        _ = c.amt_GiveOffice(o.raw.number, p.raw);
    }

    /// of what amt_GiveOffice does, the record's owner and state and the holder's office kind: for the tests, which
    /// have no C game
    fn giveOfficeFields(o: Office, p: Player) void {
        o.raw.holder = @bitCast(p.raw.netId);
        o.raw.state = .held;
        p.raw.officeKind = o.raw.kind;
    }

    pub fn testSetups(w: World) bool {
        return w.test_setups;
    }

    /// The first office record of the kind, as amt.c amt_GetFirstOffice finds it; null: none.
    pub fn firstOffice(w: World, k: OfficeKind) ?Office {
        for (w.offices) |*r| if (r.kind == k.kind) return .{ .raw = r };
        return null;
    }

    /// p holds the office, as an election's owner message gives it (amt.c amt_GiveOffice): its holder before loses
    /// it, p leaves its own office of the first 30 records, the kind's rank and status bits are p's.
    pub fn giveOffice(w: World, o: Office, p: Player) void {
        w.give_office(o, p);
    }

    /// The character of the netId, of any kind, as f3gmt.c gm_FindChar.
    pub fn person(w: World, net_id: NetId) ?Person {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) != null and ch.netId == @backingInt(net_id)) return .{ .raw = ch };
        }
        return null;
    }

    /// whether q has a living spouse, as the courtship order asks (ord.c ord_ApplyForOffice)
    pub fn isMarried(w: World, q: Person) bool {
        const s = w.person(q.spouse() orelse return false) orelse return false;
        return s.isAlive();
    }

    /// p and partner married as he_person.c he_RunCourtship's stage 1 links them: each other's relatives[0], the
    /// partner takes p's family word (familyId). The wedding party, its relations and the courting flags are left out.
    pub fn marry(_: World, p: Player, partner: Person) void {
        p.raw.relatives[0] = @bitCast(partner.raw.netId);
        partner.raw.relatives[0] = @bitCast(p.raw.netId);
        partner.raw.familyId = p.raw.familyId;
    }

    fn gameAssignBuilding(b: Building, master: CharId, owner: CharId) void {
        c.gm_AssignBuilding(toC(b.raw), @backingInt(master), @backingInt(owner));
    }

    /// of what gm_AssignBuilding does, only the two fields: for the tests, which have no C game
    fn assignFields(b: Building, master: CharId, owner: CharId) void {
        b.raw.master_id = @backingInt(master);
        b.raw.owner = @backingInt(owner);
    }

    /// Shows the player a news box with the text, as a command's announcement (seam A, docs/simulation.md): he.c
    /// he_Notice, run by every machine's apply alike, makes the box on the player's machine only and counts one event
    /// id on every machine, so that the counter stays shared.
    pub fn notice(w: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        w.make_notice(w, p, picture, text);
    }

    fn gameNotice(_: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        var buf: [c.HE_NEWS_TEXT_MAX]u8 = undefined;
        @memcpy(buf[0..text.bytes.len], text.bytes);
        buf[text.bytes.len] = 0;
        _ = c.he_Notice(@bitCast(p.raw.netId), no_sender, &buf, plain_box, @backingInt(picture), null);
    }

    /// he_ShowNews' sender of a news nobody sent, as the C callers pass it
    const no_sender: c_int = -1;
    /// he_ShowNews' text flags of the plain box ("misc\EventMessagebox", he_RunMessageBox)
    const plain_box: c_int = 0;

    fn logNotice(w: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        const l = w.notice_log orelse return;
        l.event_id += 1;
        l.player = p.netId();
        l.picture = picture;
        @memcpy(l.text[0..text.bytes.len], text.bytes);
        l.text_len = text.bytes.len;
    }

    /// The town's character "STADT" (ai.h ai_TownChar): no player, the owner of the town's buildings, the same on
    /// every machine.
    pub fn town(w: World) ?CharId {
        return w.town_char;
    }

    /// Gives b the master and the owner as the ownership message 0x38 does (cm.c cm_ExOwnership): f3gmt.c
    /// gm_AssignBuilding, which also hands on the production setting, the owners' homes, the carts' holder and the
    /// banners. The C function, not a copy: every other ownership change runs it too, and its scene's part is C's.
    pub fn assignBuilding(w: World, b: Building, master: CharId, owner: CharId) void {
        w.assign_building(b, master, owner);
    }

    /// Moves q into the job e or, null, out of his job, as every machine moves him at one message point: sv.c
    /// sv_SetJobHere (sv_MoveToGroup with the job kind written in place: the groups' member lists and counts, the old
    /// job's end where its last worker left). The C function: the masters' moves run it too.
    pub fn moveToJob(w: World, q: Person, e: ?Event) void {
        w.move_to_job(w, q, e);
    }

    fn gameMoveToJob(_: World, q: Person, e: ?Event) void {
        c.sv_SetJobHere(q.raw.id, if (e) |x| @ptrCast(x.raw) else null);
    }

    /// of what sv_SetJobHere does, the job and its kind: for the tests, which have no C game
    fn jobFields(w: World, q: Person, e: ?Event) void {
        q.raw.job = @backingInt(if (e) |x| EventRef.of(w.events, x.raw) else .none);
        q.raw.jobKind = if (e) |x| x.raw.kind else 0;
    }

    /// The worker hire of b (the event HE_ARBEITER_EINSTELLEN from it) of the lowest id; null: none.
    pub fn workerHire(w: World, b: Building) ?Event {
        // as he.c he_FindEvent finds it in a shared region, by the ids, which are the same on every machine
        var best: ?*the_world.Event = null;
        for (w.events) |*e| {
            if (e.kind != c.HE_ARBEITER_EINSTELLEN or e.from_id != b.raw.id) continue;
            if (best == null or e.id < best.?.id) best = e;
        }
        return if (best) |e| .{ .raw = e } else null;
    }

    /// A new worker hire, as the personnel book's message (he_c.c he_StartWorkerHire).
    pub const WorkerHire = struct {
        building: Building,
        /// the player it is for, who pays
        player: Player,
        row: HireRow,
        /// the object the hired worker walks to; null: the building's main object
        target: ?Object,
        staff: HireStaff,
        /// the staff kind hired (AIMSG.hireTitle)
        title: u8,
    };

    /// The staff kind the book hires for b: its type's apprenticeKind or AI_STAFF_MERCENARY; null: b has no type.
    pub fn hireTitle(w: World, b: Building, k: HireStaff) ?u8 {
        return switch (k) {
            .apprentice => if (b.raw.type < w.building_types.len) w.building_types[b.raw.type].apprenticeKind else null,
            .mercenary => c.AI_STAFF_MERCENARY,
        };
    }

    /// Starts a worker hire every machine makes alike: its event made in the events' region (seam A's event id,
    /// counted on every machine), which hires the row's worker when due.
    pub fn startWorkerHire(w: World, h: WorkerHire) void {
        w.start_worker_hire(w, h);
    }

    fn gameStartWorkerHire(_: World, h: WorkerHire) void {
        c.he_StartWorkerHire(
            toC(h.building.raw),
            @bitCast(h.player.raw.netId),
            h.row.index,
            hireTarget(h.target),
            h.staff.flag(),
            h.title,
        );
    }

    fn hireTarget(o: ?Object) c_int {
        return if (o) |x| x.raw.obj_id else c.HE_HIRE_MAIN_OBJECT;
    }

    /// of what he_StartWorkerHire makes, the record's kind, id, building, player, row, target and title: for the
    /// tests, which have no C game
    fn workerHireFields(w: World, h: WorkerHire) void {
        var next: i32 = 1;
        for (w.events) |e| next = @max(next, e.id + 1);
        for (w.events) |*e| {
            if (e.kind != 0) continue;
            e.* = newEvent(.{ .kind = c.HE_ARBEITER_EINSTELLEN, .id = next, .from_id = h.building.raw.id });
            e.char_net_id = @bitCast(h.player.raw.netId);
            e.kind_data.worker_hire.title = h.title;
            e.kind_data.worker_hire.target = hireTarget(h.target);
            (Event{ .raw = e }).askHire(h.row);
            return;
        }
    }

    /// Whether b is a forest, a quarry or a mine, the class 2 of f3gmt.c gm_BuildingClass: leased, never built.
    pub fn isResource(w: World, b: Building) bool {
        if (b.raw.type >= w.building_types.len) return false;
        const kind = w.building_types[b.raw.type].kind;
        return kind == c.gt_WALDSTUECK or kind == c.gt_STEINBRUCH or kind == c.gt_MINE;
    }

    /// The inventory of the used character record id (an index of ai_Chars, as AIBLD.owner) as a money holder.
    pub fn inventory(w: World, id: CharId) ?MoneyHolder {
        const at: usize = @backingInt(id);
        if (at >= w.chars.len or CharId.of(w.chars[at].id) == null) return null;
        return .{ .player = .{ .raw = &w.chars[at] } };
    }

    fn currencyRate(currency: u16) i32 {
        // as f3gmt.c gm_PlayerFactor: the table by the currency's prototype id
        const at = std.math.sub(u16, currency, c.GM_CURRENCY_FIRST) catch return 0;
        return if (at < c.gm_CurrencyRates.len) c.gm_CurrencyRates[at] else 0;
    }

    /// The budget in money, as the interface converts what the player enters (f3gmt.c gm_PlayerFactor); null without
    /// a currency.
    pub fn budgetMoney(w: World, v: MasterBudget) ?Money {
        if (w.currency_rate <= 0) return null;
        return Money.fromInt(std.math.mul(i32, w.currency_rate, v.units) catch return null);
    }

    /// The holder's money as cm.c cm_CheckMoveGoods counts it (f3gmt.c gm_SumSlotAmounts): the counts of the
    /// currency's objects in its list, not in the lists they hold.
    pub fn money(w: World, h: MoneyHolder) i32 {
        var sum: i32 = 0;
        var at = objectOf(h.list(w).*);
        while (at) |o| : (at = objectOf(w.links(o).next)) {
            if (o.proto == w.currency and w.isMoney(o)) sum +%= o.count;
        }
        return sum;
    }

    fn isMoney(w: World, o: *const the_world.Object) bool {
        return o.proto < w.object_types.len and w.object_types[o.proto].type == c.AI_GOODS_MONEY;
    }

    pub const MoneyError = error{ NoMoney, NoCurrency, ObjectsFull };

    /// Moves the amount of the currency from the payer to the payee as cm.c's message 0xf; null: none, the money
    /// leaves or enters the game. Refused when the payer has less (cm_CheckMoveGoods) or its first currency object
    /// holds less (f3gmt.c gm_TakeObjekt). The payer's object goes when it drops to 0 or below (gm_RemoveObject); the
    /// payee's first currency object takes the amount, else a new one at the end of its list (gm_AddObjekt,
    /// gm_CreateObject). The port's: a payee that needs a new object while the object table is full refuses the
    /// move before the payer pays (cm_ExMoveGoods took the money and failed on the payee).
    pub fn moveMoney(w: World, payer: ?MoneyHolder, payee: ?MoneyHolder, amount: Money) MoneyError!void {
        // gm_AddObjekt makes nothing of the prototype 0
        if (w.currency == 0) return error.NoCurrency;
        const n: i32 = amount.units;
        var paying: ?*the_world.Object = null;
        if (payer) |h| {
            if (w.money(h) < n) return error.NoMoney;
            const o = w.firstOf(h.list(w).*, w.currency) orelse return error.NoMoney;
            if (o.count < n) return error.NoMoney;
            paying = o;
        }
        const taking = if (payee) |h| w.firstOf(h.list(w).*, w.currency) else null;
        if (payee != null and taking == null) {
            const counters_ok = w.object_counters != null;
            const freed = if (paying) |o| o.count - n <= 0 else false;
            if (!counters_ok or (w.freeObject() == null and !freed)) return error.ObjectsFull;
        }
        if (paying) |o| {
            o.count -= n;
            if (o.count <= 0) w.removeObject(payer.?.list(w), o);
        }
        if (payee) |h| {
            if (taking) |o| {
                o.count +%= n;
            } else {
                // after the payer's removal, as gm_FindFreeObject runs after gm_TakeObjekt
                w.createObject(h, w.freeObject().?, w.currency, n);
            }
        }
    }

    /// the object's place among the lists, o one of objects
    fn links(w: World, o: *const the_world.Object) *c.AIOBJLINKS {
        return &w.object_links[(@intFromPtr(o) - @intFromPtr(w.objects.ptr)) / @sizeOf(the_world.Object)];
    }

    fn objectsOf(w: World, b: Building) *?*c.AIOBJ {
        return &w.building_objects[(@intFromPtr(b.raw) - @intFromPtr(w.buildings.ptr)) / @sizeOf(the_world.Building)];
    }

    fn firstOf(w: World, head: ?*c.AIOBJ, proto: u16) ?*the_world.Object {
        // as gm_Query(list, 1, 0, proto): the list itself, not the lists its objects hold
        var at = objectOf(head);
        while (at) |o| : (at = objectOf(w.links(o).next)) {
            if (o.proto == proto) return o;
        }
        return null;
    }

    fn freeObject(w: World) ?*the_world.Object {
        // as f3gmt.c gm_FindFreeObject
        for (w.objects) |*o| {
            if (o.proto == 0) return o;
        }
        return null;
    }

    fn removeObject(w: World, list: *align(1) ?*c.AIOBJ, o: *the_world.Object) void {
        // as f3gmt.c gm_RemoveObject of o's prototype, whose first object o is; gm_FreeList unlinks a held list
        // without freeing its records, gm_FreeObjectExtra frees only a cart's route
        const l = w.links(o);
        l.list = null;
        if (objectOf(list.*) == o) {
            list.* = l.next;
        } else {
            var at = objectOf(list.*);
            while (at) |prev| : (at = objectOf(w.links(prev).next)) {
                if (objectOf(w.links(prev).next) == o) {
                    w.links(prev).next = l.next;
                    break;
                }
            }
        }
        o.proto = 0;
        w.object_counters.?.in_use.* -= 1;
    }

    fn createObject(w: World, h: MoneyHolder, r: *the_world.Object, proto: u16, n: i32) void {
        // as f3gmt.c gm_CreateObject for a prototype without start values of its own
        const counters = w.object_counters.?;
        appendTo(w, h.list(w), r);
        r.proto = proto;
        r.obj_id = counters.next_id.*;
        counters.next_id.* += 1;
        r.belongs_to = h.holderId();
        r.held_by = h.id();
        r.count = n;
        r.fill = c.AI_OBJ_FULL;
        r.flags = 0;
        w.links(r).* = .{};
        counters.in_use.* += 1;
        r.data = .{ .kind_data = @splat(0) };
    }

    /// Whether o is a wine cellar, the room of a home whose list holds the owner's hidden money (lc.c
    /// ai_WineCellarWindow, opened from the room ob_WEINKELLER: ai_WineCellarContact).
    pub fn isWineCellar(_: World, o: Object) bool {
        return o.raw.proto == c.ob_WEINKELLER;
    }

    /// Whether o is a salon, the room of a home whose record holds the next feast's menu and musicians (lcdom.c
    /// ai_FeastWindow, opened from the room ob_SALON: lc.c ai_FeastContact).
    pub fn isSalon(_: World, o: Object) bool {
        return o.raw.proto == c.ob_SALON;
    }

    /// Whether the building has the room, as lcdom.c ai_FeastWindow asks for the music room, the stage it offers
    /// musicians for (gm_Query).
    pub fn hasRoom(w: World, b: Building, r: HomeRoom) bool {
        return w.firstOf(w.objectsOf(b).*, @backingInt(r)) != null;
    }

    pub const ObjectError = error{ObjectsFull};

    /// A new room at the end of the building's objects, as the room upgrade's stage 0 adds it (he_c.c
    /// he_RunRoomUpgrade, cm.c cm_ExSellObjekt: gm_AddObjekt, gm_CreateObject, whose kindData is 0 for a room); its id
    /// the next of ai_Ids.nextObjectId. Refused when the object table is full, before anything changes.
    pub fn addRoom(w: World, b: Building, r: HomeRoom) ObjectError!Object {
        return w.addUpgradeObject(b, @backingInt(r));
    }

    fn addUpgradeObject(w: World, b: Building, proto: u16) ObjectError!Object {
        if (w.object_counters == null) return error.ObjectsFull;
        const o = w.freeObject() orelse return error.ObjectsFull;
        w.createObject(.{ .building = b }, o, proto, 1);
        return .{ .raw = o };
    }

    /// Whether the building's class holds the piece among its upgrades (BuildingPiece.kind).
    pub fn takesPiece(w: World, b: Building, p: BuildingPiece) bool {
        if (b.raw.type >= w.building_types.len) return false;
        return w.building_types[b.raw.type].kind == p.kind();
    }

    /// Whether the building has the piece, as the choices ask (gm_Query of the list itself).
    pub fn hasPiece(w: World, b: Building, p: BuildingPiece) bool {
        return w.firstOf(w.objectsOf(b).*, @backingInt(p)) != null;
    }

    /// A new piece at the end of the building's objects, as addRoom adds a room: the upgrade's stage 0 (he_c.c
    /// he_RunRoomUpgrade) adds both alike.
    pub fn addPiece(w: World, b: Building, p: BuildingPiece) ObjectError!Object {
        return w.addUpgradeObject(b, @backingInt(p));
    }

    /// The building's feast, planned or running: the first event of the kind HE_FEST from it, as lcdom.c
    /// ai_FeastWindow finds it (he_FindEvent, he_NextEvent). Every machine makes and ends the feast (he_person.c).
    pub fn buildingFeast(w: World, b: Building) ?Event {
        for (w.events) |*e| {
            if (e.kind == c.HE_FEST and e.from_id == b.raw.id) return .{ .raw = e };
        }
        return null;
    }

    pub fn isBank(w: World, b: Building) bool {
        // as amr_b.c ai_DecideTakeCredit finds a bank: ai_BTypesPtr[type].kind
        if (b.raw.type >= w.building_types.len) return false;
        return w.building_types[b.raw.type].kind == c.gt_GELDLEIHE;
    }

    /// Whether the master letter of the building shows the work settings: not for the classes whose letter is only a
    /// notice (lcamt.c ai_MasterLetterWindow, its mode 0x40: ai_MasterLetterKindWindow).
    pub fn hasWorkSettings(w: World, b: Building) bool {
        if (b.raw.type >= w.building_types.len) return false;
        const kind = w.building_types[b.raw.type].kind;
        return kind != c.gt_GELDLEIHE and kind != c.gt_LAGERHAUS;
    }

    /// The character that runs the building for its owner: one of the kinds of a master or a human with a job there.
    pub fn buildingMaster(w: World, b: Building) ?Master {
        // as f3gmt.c gm_FindCharacterByMaster, the first in the table; that also takes a free record, which netsum.c
        // leaves out, so its stale fields may differ between machines
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) == null or ch.professionTitle == 0) continue;
            if (fromC(cField(ch, "workplace").*) != b.raw) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.mastersBuildings()) return .{ .raw = ch };
        }
        return null;
    }

    pub fn building(w: World, id: BuildingId) ?Building {
        for (w.buildings) |*b| {
            if (b.type != 0 and b.id == @backingInt(id)) return .{ .raw = b };
        }
        return null;
    }

    pub fn event(w: World, id: EventId) ?Event {
        // as he.c he_FindEvent by id finds one; a free record's kind is 0
        for (w.events) |*e| {
            if (e.kind != 0 and e.id == @backingInt(id)) return .{ .raw = e };
        }
        return null;
    }

    /// The quarrels of p end as a character's release ends them (he_c.c's events of a released character, he.c
    /// he_EndEventNow): the insults 0x47 naming p and their duel challenges 0x46, ended and due now, so that their
    /// runs in the events' region take the quarrel marks (flags1c8 0x400) and free them, the challenge's question
    /// with it. The count of the insults.
    pub fn endQuarrels(w: World, p: Player) i32 {
        const me: i32 = @bitCast(@backingInt(p.netId()));
        const t = w.now();
        var n: i32 = 0;
        for (w.events) |*e| {
            if (e.kind != c.HE_BELEIDIGUNG) continue;
            if (cField(e, "partner1").* != me and cField(e, "partner2").* != me) continue;
            for (w.events) |*q| {
                if (q.kind == c.HE_BELEIDIGUNG_MSG and cField(q, "challengeInsult").* == e.id) endNow(q, t);
            }
            endNow(e, t);
            n += 1;
        }
        return n;
    }

    fn endNow(e: *the_world.Event, t: Time) void {
        e.stage = c.HE_STAGE_ENDED;
        (Event{ .raw = e }).setEnd(t);
    }

    /// The game clock, the same on every machine: a command reads it at its arrival.
    pub fn now(w: World) Time {
        return if (w.clock) |t| .of(t.*) else .{ .year = 0, .hour = 0, .min = 0, .sec = 0 };
    }

    pub fn object(w: World, id: ObjectId) ?Object {
        // as f3gmt.c gm_FindById finds an object; a free record's prototype (AIOBJ.proto) is 0
        for (w.objects) |*o| {
            if (o.proto != 0 and o.obj_id == @backingInt(id)) return .{ .raw = o };
        }
        return null;
    }

    pub fn isCart(w: World, o: Object) bool {
        // as gm_Query's criterion 4 (f3gmt.c gm_QueryNext): ai_Goods[id].type
        if (o.raw.proto >= w.object_types.len) return false;
        return w.object_types[o.raw.proto].type == c.AI_GOODS_CART;
    }

    pub fn objectOwner(w: World, o: Object) ?CharId {
        // as f3gmt.c gm_ObjectOwnerNo; AIOBJ.belongsTo is a character's netId or a building's id
        const holder = o.raw.belongs_to;
        if (w.charWithNetId(holder)) |ch| return CharId.of(ch.id);
        const b = w.building(@fromBackingInt(holder)) orelse return null;
        return b.owner();
    }

    fn charWithNetId(w: World, net_id: i32) ?*const c.AICHAR {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) != null and ch.netId == @as(u32, @bitCast(net_id))) return ch;
        }
        return null;
    }

    pub fn isStore(w: World, o: Object) bool {
        // the kinds the transport window finds a room's store by (lcdom.c ai_TransportWindow, gm_Query's criterion 4)
        if (o.raw.proto >= w.object_types.len) return false;
        const kind = w.object_types[o.raw.proto].type;
        return kind == c.AI_GOODS_PRODUCTION_STORE or kind == c.AI_GOODS_STORE;
    }

    /// The object whose list holds o (AIOBJ.heldBy); null when a character or a building holds it.
    pub fn objectHolder(w: World, o: Object) ?Object {
        // f3gmt.c gm_FindById looks an id up among the characters' netIds first, then the buildings, then the objects
        const id = o.raw.held_by;
        if (w.charWithNetId(id) != null or w.building(@fromBackingInt(id)) != null) return null;
        return w.object(@fromBackingInt(id));
    }

    /// The building that holds o, through the objects holding it in turn.
    pub fn objectBuilding(w: World, o: Object) ?Building {
        // as f3gmt.c gm_ObjectBuilding; the bound only stops a list that holds itself
        var at = o;
        for (0..w.objects.len) |_| {
            const id = at.raw.held_by;
            if (w.charWithNetId(id) != null) return null;
            if (w.building(@fromBackingInt(id))) |b| return b;
            at = w.object(@fromBackingInt(id)) orelse return null;
        }
        return null;
    }

    /// Whether the player works the building: the bit GM_PERM_WORK of f3gmt.c gm_PermissionBits (svgrave.c
    /// ai_PermissionBits1d for gt_FRIEDHOF), which only an owner gets. Left out: the grant to an office holder in
    /// the classes gt_PERSONALWOHNUNG, gt_BRUNNEN, gt_RATHAUS and the guild houses, none of whose types holds a store
    /// (A_Geb.dat), and gm_AllowAll, which nothing sets.
    pub fn worksBuilding(w: World, b: Building, p: Player) bool {
        if (!b.isOwnedBy(p) or b.raw.type >= w.building_types.len) return false;
        const t = &w.building_types[b.raw.type];
        return switch (t.kind) {
            c.gt_WOHNUNG,
            c.gt_GEFAENGNIS,
            c.gt_WALDSTUECK,
            c.gt_STEINBRUCH,
            c.gt_MINE,
            c.gt_RICHTPLATZ,
            c.gt_DOMIZIL,
            c.gt_ZIGEUNERLAGER,
            c.gt_STATUE,
            => true,
            c.gt_DIEBESGILDE,
            c.gt_GELDLEIHE,
            c.gt_KIRCHE,
            c.gt_KRAEUTERLADEN,
            c.gt_LAGERHAUS,
            c.gt_PARFUMERIE,
            c.gt_RAEUBERLAGER,
            c.gt_SCHMIEDE,
            c.gt_STADTWACHE,
            c.gt_STEINMETZ,
            c.gt_TISCHLER,
            c.gt_WIRTSHAUS,
            c.gt_FRIEDHOF,
            c.gt_SCHNEIDEREI,
            => w.holdsJobOf(t, p),
            else => false,
        };
    }

    fn holdsJobOf(w: World, t: *const c.AIBTYPE, p: Player) bool {
        // gm_PermissionBits: gm_TitleJob(p, gm_BuildingJob(class)) among the type's jobs, up to the first 0
        const group = if (t.kind < w.building_jobs.len) w.building_jobs[t.kind] else 0;
        const job = w.titleJob(p, group);
        for (t.jobs) |j| {
            if (j == 0) break;
            if (j == job) return true;
        }
        return false;
    }

    /// The title p holds in the profession: its job when that is of the group, else its player record's of the group.
    pub fn heldTitle(w: World, p: Player, prof: Profession) Title {
        return @fromBackingInt(w.titleJob(p, prof.group));
    }

    fn titleJob(w: World, p: Player, group: u8) u8 {
        // as f3gmt.c gm_TitleJob: the current job when it is of the group, else the player record's of the group
        const job = p.raw.professionTitle;
        if (w.titleGroup(job) == group) return job;
        const rec = w.playerRecord(p) orelse return 0;
        return if (group < rec.job_by_group.len) rec.job_by_group[group] else 0;
    }

    fn titleGroup(w: World, job: u8) u8 {
        // as f3gmt.c gm_TitleGroup
        return if (job < w.title_groups.len) w.title_groups[job] else 0;
    }

    /// The title a newcomer to the profession gets; null for a group without titles.
    pub fn firstTitle(w: World, prof: Profession) ?Title {
        // as f3gmt.c gm_TitleNumber(group, GM_TITLE_FIRST_RANK): the group's last title number, which its switch and
        // the table gm_TitleGroups (gm_jobs.c) agree on for every profession
        var n = w.title_groups.len;
        while (n > 0) {
            n -= 1;
            if (w.title_groups[n] == prof.group) return @fromBackingInt(@intCast(n));
        }
        return null;
    }

    /// Gives p the job t as f3gmt.c gm_SetJob: a new job clears the days served; a player character's record keeps the
    /// job it leaves in that job's group and takes t in t's group when the group's slot is empty or t is lower.
    pub fn setJob(w: World, p: Player, t: Title) void {
        const n = @backingInt(t);
        const old = p.raw.professionTitle;
        if (n != old) p.raw.jobDays = 0;
        if (w.playerRecord(p)) |rec| {
            const slots = &rec.job_by_group;
            const left = w.titleGroup(old);
            if (left < slots.len) slots[left] = old;
            const k = w.titleGroup(n);
            if (k < slots.len and (n < slots[k] or slots[k] == 0)) slots[k] = n;
        }
        p.raw.professionTitle = n;
    }

    /// null: p has no player record
    pub fn roundFigures(w: World, p: Player) ?RoundFigures {
        return .{ .raw = w.playerRecord(p) orelse return null };
    }

    fn playerRecord(w: World, p: Player) ?*the_world.PlayerRecord {
        // as f3gmt.c gm_PlayerRecord
        const kind = std.enums.fromInt(CharKind, p.raw.kind) orelse return null;
        if (!kind.isPlayerCharacter() or p.raw.familyId & c.AI_PLAYER_RECORD == 0) return null;
        const slot = p.raw.familyId & @as(u16, c.AI_PLAYER_RECORD_SLOT);
        return if (slot < w.player_records.len) &w.player_records[slot] else null;
    }

    pub fn player(w: World, net_id: NetId) ?Player {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) == null or ch.netId != @backingInt(net_id)) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.isHuman()) return .{ .raw = ch };
        }
        return null;
    }

    pub fn crestBearer(w: World, v: Crest, p: Player) ?CharId {
        // as lcdom.c ai_ChooseCoatOfArms disables a crest
        for (w.chars) |*ch| {
            const id = CharId.of(ch.id) orelse continue;
            if (id == p.id() or ch.crestPicture != v.picture()) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.isPlayerCharacter()) return id;
        }
        return null;
    }
};

// ---- test worlds --------------------------------------------------------------------------------------------

/// A small World of its own for tests (apply.zig's): records set up by value, no C types outside this file.
pub const TestWorld = struct {
    buildings: [4]the_world.Building = @splat(.{}),
    building_objects: [4]?*c.AIOBJ = @splat(null),
    chars: [4]c.AICHAR = @splat(.{ .id = @backingInt(CharId.none) }),
    building_types: [building_types]c.AIBTYPE = @splat(.{}),
    objects: [8]the_world.Object = @splat(.{}),
    object_links: [8]c.AIOBJLINKS = @splat(.{}),
    object_types: [object_types]c.AIGOOD = @splat(.{}),
    player_records: [c.AI_PLAYER_RECORDS]the_world.PlayerRecord = @splat(std.mem.zeroes(the_world.PlayerRecord)),
    title_groups: [c.GM_TITLES]u8 = @splat(0),
    building_jobs: [c.GM_BUILDING_CLASSES]u8 = @splat(0),
    next_object_id: i32 = first_object_id,
    objects_in_use: c_int = 0,
    town_char: ?CharId = null,
    notices: NoticeLog = .{},
    events: [4]the_world.Event = @splat(std.mem.zeroes(the_world.Event)),
    clock: the_world.Clock = .{ .year = 0, .hour = 0, .min = 0, .sec = 0 },
    test_setups: bool = false,
    offices: [4]the_world.Office = @splat(.{
        .number = 0,
        .holder = Office.no_owner,
        .kind = 0,
        .applicant_count = 0,
        .state = .none,
        .challenger = Office.no_owner,
    }),
    settings: [2]c.AIPRODSETTING = @splat(.{}),
    settings_head: [*c]c.AIPRODSETTING = null,
    spare_setting: ?*c.AIPRODSETTING = null,
    history_run: ?HistoryCommand = null,

    /// the currency of the test worlds, a money good of the city files
    pub const currency = c.ob_TALER;
    /// any rate above 1, so that a test sees the conversion
    pub const currency_rate = 3;
    /// any: the id the first money object made gets
    pub const first_object_id = 5000;

    /// A World of the records, ob_TALER its currency and of the goods kind money.
    pub fn world(t: *TestWorld) World {
        t.object_types[currency].type = c.AI_GOODS_MONEY;
        return .{
            .buildings = &t.buildings,
            .building_objects = &t.building_objects,
            .chars = &t.chars,
            .building_types = &t.building_types,
            .objects = &t.objects,
            .object_links = &t.object_links,
            .object_types = &t.object_types,
            .player_records = &t.player_records,
            .title_groups = &t.title_groups,
            .building_jobs = &t.building_jobs,
            .currency = currency,
            .currency_rate = currency_rate,
            .object_counters = .{ .next_id = &t.next_object_id, .in_use = &t.objects_in_use },
            .town_char = t.town_char,
            .notice_log = &t.notices,
            .events = &t.events,
            .clock = &t.clock,
            .test_setups = t.test_setups,
            .offices = &t.offices,
            .settings = &t.settings_head,
            .spare_setting = t.spare_setting,
            .history_log = &t.history_run,
        };
    }

    /// the setups on, as TESTSETUP turns them on in a game
    pub fn allowTestSetups(t: *TestWorld) void {
        t.test_setups = true;
    }

    /// the history command World.runHistory ran last; null: none
    pub fn historyRun(t: *const TestWorld) ?HistoryCommand {
        return t.history_run;
    }

    /// Record i as an office of the kind without an owner, open for applications (amt_InitTable).
    pub fn addOffice(t: *TestWorld, i: usize, index: u8, kind: OfficeKind) Office {
        t.offices[i] = .{
            .number = index,
            .holder = Office.no_owner,
            .kind = kind.kind,
            .applicant_count = 0,
            .state = .open,
            .challenger = Office.no_owner,
        };
        return .{ .raw = &t.offices[i] };
    }

    pub fn setOfficeOwner(_: *TestWorld, o: Office, p: Player) void {
        o.raw.holder = @bitCast(p.raw.netId);
        o.raw.state = .held;
    }

    /// All office records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn officesBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "offices"))]u8 {
        return std.mem.toBytes(t.offices);
    }

    /// Record i as a living citizen of the sex without a spouse, as a courtship's candidate; its CharId i.
    pub fn addPerson(t: *TestWorld, i: u16, net_id: u32, sex: u8) Person {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_CITIZEN, .netId = net_id, .lifeState = alive, .sex = sex };
        t.chars[i].relatives[0] = no_relative;
        return .{ .raw = &t.chars[i] };
    }

    /// any lifeState above 0
    const alive = 100;

    pub fn setSpouse(_: *TestWorld, q: Person, spouse: ?NetId) void {
        q.raw.relatives[0] = if (spouse) |s| @bitCast(@backingInt(s)) else no_relative;
    }

    pub fn setSex(_: *TestWorld, q: Person, sex: u8) void {
        q.raw.sex = sex;
    }

    pub fn kill(_: *TestWorld, q: Person) void {
        q.raw.kind = c.AICHAR_DEAD;
    }

    pub fn setFamily(_: *TestWorld, q: Person, v: u16) void {
        q.raw.familyId = v;
    }

    pub const disease2 = c.AI_AILMENT_DISEASE2;

    pub fn setAilments(_: *TestWorld, p: Player, v: u32) void {
        p.raw.ailments = v;
    }

    pub fn setClock(t: *TestWorld, v: Time) void {
        t.clock = .{ .year = v.year, .hour = v.hour, .min = v.min, .sec = v.sec };
    }

    /// Record i as a free watch (the patrol event HE_STREIFE) for the character for_net_id, with the guards (netIds,
    /// -1 none), at its first stage, its step and round 0.
    pub fn addWatch(t: *TestWorld, i: usize, id: i32, for_net_id: u32, guards: [patrol_guards]i32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_STREIFE,
            .id = id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
            .stage = c.HE_PATROL_TARGET,
        });
        const e: Event = .{ .raw = &t.events[i] };
        e.setPatrolWait(null);
        cField(e.raw, "patrolGuards").* = guards;
        e.setPatrolWay(@splat(null));
        return e;
    }

    /// Record i as the feast of the building (HE_FEST), planned or running.
    pub fn addFeast(t: *TestWorld, i: usize, id: i32, b: Building) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_FEST, .id = id, .from_id = b.raw.id });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the question of the kind to the character for_net_id, waiting for the answer.
    pub fn addQuestion(t: *TestWorld, i: usize, id: i32, kind: Question, for_net_id: u32) Event {
        t.events[i] = newEvent(.{
            .kind = @backingInt(kind),
            .id = id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
            .stage = question_asking,
        });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the insult (HE_BELEIDIGUNG) of b by a (netIds) at the stage, and with challenge, record i + 1 as
    /// its duel challenge (HE_BELEIDIGUNG_MSG) asking b.
    pub fn addInsult(t: *TestWorld, i: usize, id: i32, a: u32, b: u32, stage: i32, challenge: bool) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_BELEIDIGUNG,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = stage,
        });
        cField(&t.events[i], "partner1").* = @bitCast(a);
        cField(&t.events[i], "partner2").* = @bitCast(b);
        if (challenge) {
            const kind = c.HE_BELEIDIGUNG_MSG;
            t.events[i + 1] = newEvent(.{
                .kind = kind,
                .id = id + 1,
                .char_net_id = @as(i32, @bitCast(b)),
                .stage = question_asking,
            });
            cField(&t.events[i + 1], "challengeInsult").* = id;
        }
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the courtship (HE_WERBUNG) of a by b (netIds) in its rounds, held of rounds, a round's gifts drawn
    /// with the picks and prices.
    pub fn addCourtship(
        t: *TestWorld,
        i: usize,
        id: i32,
        a: u32,
        b: u32,
        held: i8,
        rounds: i8,
        picks: [PairGift.count]u8,
        prices: [PairGift.count]i32,
    ) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_WERBUNG,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = c.HE_COURTSHIP_ROUNDS,
        });
        const r = &t.events[i];
        cField(r, "partner1").* = @bitCast(a);
        cField(r, "partner2").* = @bitCast(b);
        cField(r, "pairRound").* = held;
        cField(r, "pairRounds").* = rounds;
        cField(r, "pairDrawn").* = 1;
        cField(r, "pairPick").* = picks;
        cField(r, "pairPrice").* = prices;
        return .{ .raw = r };
    }

    /// Record i as the lover b (netId) that a keeps, running, without an affair yet.
    pub fn addLover(t: *TestWorld, i: usize, id: i32, a: u32, b: u32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_GELIEBTE,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = c.HE_LOVER_RUNNING,
        });
        cField(&t.events[i], "loverKeeper").* = @bitCast(a);
        cField(&t.events[i], "loverLover").* = @bitCast(b);
        cField(&t.events[i], "loverAffairYear").* = -1;
        return .{ .raw = &t.events[i] };
    }

    pub fn setLevel(_: *TestWorld, q: Person, v: u8) void {
        q.raw.titleLevel = v;
    }

    /// Record i as an event of another kind, a burglary (HE_EINBRUCH).
    pub fn addAttack(t: *TestWorld, i: usize, id: i32, for_net_id: u32) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_EINBRUCH, .id = id, .char_net_id = @as(i32, @bitCast(for_net_id)) });
        return .{ .raw = &t.events[i] };
    }

    /// HEEVENT.stage of a window's job before and after its first workers (Event.startWork)
    pub const job_waiting: i32 = c.HE_JOB_WAITING;
    pub const job_working: i32 = c.HE_JOB_WORKING;

    /// Record i as the building's job of the kind, waiting for its first workers.
    pub fn addJob(t: *TestWorld, i: usize, id: i32, kind: WindowJob, b: Building) Event {
        t.events[i] = newEvent(.{
            .kind = @backingInt(kind),
            .id = id,
            .from_id = b.raw.id,
            .stage = c.HE_JOB_WAITING,
        });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as a worker of the building without a job; its CharId i.
    pub fn addWorker(t: *TestWorld, i: u16, net_id: u32, b: Building) Person {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_WORKER, .netId = net_id, .lifeState = alive };
        cField(&t.chars[i], "workplace").* = toC(b.raw);
        return .{ .raw = &t.chars[i] };
    }

    /// Record i as the building's worker hire, which asks for no row yet.
    pub fn addWorkerHire(t: *TestWorld, i: usize, id: i32, b: Building, for_net_id: u32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_ARBEITER_EINSTELLEN,
            .id = id,
            .from_id = b.raw.id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
        });
        return .{ .raw = &t.events[i] };
    }

    /// Every event record used, by an attack for the player: a full table.
    pub fn fillEvents(t: *TestWorld, for_net_id: u32) void {
        for (0..t.events.len) |i| _ = t.addAttack(i, @intCast(first_filled_event + i), for_net_id);
    }

    /// any: the id of fillEvents' first record
    const first_filled_event = 50;

    pub fn setApprenticeKind(t: *TestWorld, b: Building, title: u8) void {
        t.building_types[b.raw.type].apprenticeKind = title;
    }

    pub const mercenary_title: u8 = c.AI_STAFF_MERCENARY;
    pub const hire_main_object: i32 = c.HE_HIRE_MAIN_OBJECT;

    /// What a worker hire was made with: the staff kind, the target's objId and the player's netId.
    pub const HireFields = struct { title: u8, target: i32, for_net_id: u32 };

    pub fn hireFields(_: *TestWorld, e: Event) HireFields {
        return .{
            .title = e.raw.kind_data.worker_hire.title,
            .target = e.raw.kind_data.worker_hire.target,
            .for_net_id = @bitCast(e.raw.char_net_id),
        };
    }

    /// q's job; null: none
    pub fn jobOf(t: *TestWorld, q: Person) ?EventId {
        const e = EventRef.get(@fromBackingInt(q.raw.job), &t.events) orelse return null;
        return @fromBackingInt(e.id);
    }

    /// All event records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn eventsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "events"))]u8 {
        return std.mem.toBytes(t.events);
    }

    /// Record i as the town's character (World.town), its CharId i, of the kind f3init.c init_InitTown makes it.
    pub fn addTown(t: *TestWorld, i: u16, net_id: u32) CharId {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_GAMBLER, .netId = net_id };
        t.town_char = @fromBackingInt(i);
        return t.town_char.?;
    }

    /// Record i as addBuilding's, of the type gb_MINE, the lease's values earnings and day_sum.
    pub fn addMine(t: *TestWorld, i: usize, id: i32, owner: ?CharId, earnings: i32, day_sum: i32) Building {
        const b = t.addBuilding(i, id, owner, 100, 2);
        b.raw.type = c.gb_MINE;
        t.building_types[c.gb_MINE].kind = c.gt_MINE;
        (&b.raw.data.income.earnings).* = earnings;
        (&b.raw.data.income.day_sum).* = day_sum;
        return b;
    }

    /// Record i as a currency object of the count at the end of the holder's list, counted in use; its objId from
    /// first_object_id down, apart from those World.moveMoney makes.
    pub fn addMoney(t: *TestWorld, i: usize, h: MoneyHolder, count: i32) Object {
        const r = &t.objects[i];
        r.* = .{ .proto = currency, .obj_id = first_object_id - 1 - @as(i32, @intCast(i)), .count = count };
        r.held_by = h.id();
        r.belongs_to = h.holderId();
        appendTo(t.world(), h.list(t.world()), r);
        t.objects_in_use += 1;
        return .{ .raw = r };
    }

    pub fn nextObjectId(t: *const TestWorld) i32 {
        return t.next_object_id;
    }

    /// The holder's objects in list order, as their objIds, up to out's length.
    pub fn listIds(t: *TestWorld, h: MoneyHolder, out: []i32) []i32 {
        var n: usize = 0;
        var at = objectOf(h.list(t.world()).*);
        while (at) |o| : (at = objectOf(t.world().links(o).next)) {
            if (n == out.len) break;
            out[n] = o.obj_id;
            n += 1;
        }
        return out[0..n];
    }

    /// All object records and the object counters as bytes: equal before and after shows that nothing wrote any.
    pub fn objectsAndCountersBytes(t: *const TestWorld) [objects_and_counters_size]u8 {
        return std.mem.toBytes(t.objects) ++ std.mem.toBytes(t.object_links) ++ std.mem.toBytes(t.next_object_id) ++
            std.mem.toBytes(t.objects_in_use);
    }

    const objects_and_counters_size = @sizeOf(@FieldType(TestWorld, "objects")) +
        @sizeOf(@FieldType(TestWorld, "object_links")) + 2 * @sizeOf(c_int);

    /// Record i as a used building of the type gb_HAUS, owner its master too, without a name.
    pub fn addBuilding(t: *TestWorld, i: usize, id: i32, owner: ?CharId, wage: i32, treatment: i32) Building {
        const o = if (owner) |v| @backingInt(v) else @backingInt(CharId.none);
        t.buildings[i] = .{
            .type = c.gb_HAUS,
            .id = id,
            .master_id = o,
            .owner = o,
            .wage_rate = wage,
            .treatment = treatment,
        };
        return .{ .raw = &t.buildings[i] };
    }

    pub fn addBank(t: *TestWorld, i: usize, id: i32, owner: ?CharId, messenger_fee: i32, exchange_fee: i32) Building {
        const b = t.addBuilding(i, id, owner, 100, 2);
        b.raw.type = c.gb_GELDLEIHE;
        t.building_types[c.gb_GELDLEIHE].kind = c.gt_GELDLEIHE;
        (&b.raw.data.bank.messenger_fee).* = messenger_fee;
        (&b.raw.data.bank.exchange_fee).* = exchange_fee;
        return b;
    }

    pub fn setOwner(_: *TestWorld, b: Building, owner: ?CharId) void {
        b.raw.owner = if (owner) |v| @backingInt(v) else @backingInt(CharId.none);
    }

    pub fn setMaster(_: *TestWorld, b: Building, master: ?CharId) void {
        b.raw.master_id = if (master) |v| @backingInt(v) else @backingInt(CharId.none);
    }

    /// Any bytes, as a save game may hold them.
    pub fn setStoredName(_: *TestWorld, b: Building, bytes: [stored_name_len]u8) void {
        b.nameBytes().* = bytes;
    }

    /// Record i as a human player (its CharId is i).
    pub fn addPlayer(t: *TestWorld, i: u16, net_id: u32) Player {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_NETPLAYER, .netId = net_id };
        return .{ .raw = &t.chars[i] };
    }

    pub fn setHome(_: *TestWorld, p: Player, b: Building) void {
        p.raw.residence = toC(b.raw);
    }

    pub fn addComputer(t: *TestWorld, i: u16, crest: Crest) void {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_COMPUTER, .crestPicture = crest.picture() };
    }

    pub fn setStoredCrest(_: *TestWorld, p: Player, v: i32) void {
        p.raw.crestPicture = v;
    }

    /// holder: a character's netId or a building's id (AIOBJ.belongsTo)
    pub fn addCart(t: *TestWorld, i: usize, id: i32, holder: i32, escort: CartEscort) Object {
        t.object_types[c.ob_KARREN].type = c.AI_GOODS_CART;
        t.objects[i] = .{ .proto = c.ob_KARREN, .obj_id = id, .belongs_to = holder };
        const o: Object = .{ .raw = &t.objects[i] };
        o.setEscort(escort);
        return o;
    }

    /// ob_EISEN: no cart, as addCart marks only ob_KARREN a cart in object_types
    pub fn addObject(t: *TestWorld, i: usize, id: i32, holder: i32) Object {
        t.objects[i] = .{ .proto = c.ob_EISEN, .obj_id = id, .belongs_to = holder };
        return .{ .raw = &t.objects[i] };
    }

    pub fn addStore(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        t.object_types[c.ob_LAGERFLAECHE].type = c.AI_GOODS_PRODUCTION_STORE;
        t.objects[i] = .{ .proto = c.ob_LAGERFLAECHE, .obj_id = id, .held_by = b.raw.id, .belongs_to = b.raw.id };
        return .{ .raw = &t.objects[i] };
    }

    /// A wine cellar room of the building, in its object list, as gm_CreateBuilding makes a home's rooms.
    pub fn addCellar(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        return t.addRoom(i, id, c.ob_WEINKELLER, b);
    }

    /// A salon of the building, its feast's menu and musicians the least (a fresh record's 0 is the best).
    pub fn addSalon(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        const o = t.addRoom(i, id, c.ob_SALON, b);
        o.setFeastMenu(.least);
        o.setFeastMusic(.least);
        return o;
    }

    pub fn addMusicRoom(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        return t.addRoom(i, id, c.ob_MUSIKZIMMER, b);
    }

    fn addRoom(t: *TestWorld, i: usize, id: i32, proto: u16, b: Building) Object {
        t.objects[i] = .{ .proto = proto, .obj_id = id, .held_by = b.raw.id, .belongs_to = b.raw.id };
        appendTo(t.world(), t.world().objectsOf(b), &t.objects[i]);
        t.objects_in_use += 1;
        return .{ .raw = &t.objects[i] };
    }

    /// holder: the id of the object, building or character whose list holds the goods (AIOBJ.heldBy)
    pub fn addGoods(t: *TestWorld, i: usize, id: i32, holder: i32) Object {
        const o = t.addObject(i, id, holder);
        o.raw.held_by = holder;
        return o;
    }

    /// holder: the id of the object, building or character whose list holds o (AIOBJ.heldBy)
    pub fn setListHolder(_: *TestWorld, o: Object, holder: i32) void {
        o.raw.held_by = holder;
    }

    /// All object records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn objectsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "objects"))]u8 {
        return std.mem.toBytes(t.objects);
    }

    /// gt_WOHNUNG for the houses addBuilding makes: a class whose owner works its buildings (World.worksBuilding)
    pub fn classifyHouses(t: *TestWorld) void {
        t.building_types[c.gb_HAUS].kind = c.gt_WOHNUNG;
    }

    /// b a graveyard, of the class whose upgrades hold the graveyard's pieces
    pub fn makeGraveyard(tw: *TestWorld, b: Building) void {
        b.raw.type = c.gb_FRIEDHOF;
        tw.building_types[c.gb_FRIEDHOF].kind = c.gt_FRIEDHOF;
    }

    pub fn setClass(tw: *TestWorld, b: Building, t: u8, class: u8, group: u8, jobs: []const u8) void {
        b.raw.type = t;
        tw.building_types[t].kind = class;
        @memcpy(tw.building_types[t].jobs[0..jobs.len], jobs);
        tw.building_jobs[class] = group;
    }

    pub fn setJob(t: *TestWorld, p: Player, job: u8, group: u8) void {
        p.raw.professionTitle = job;
        t.title_groups[job] = group;
    }

    /// the title number in the group: the group's titles for World.firstTitle
    pub fn addTitle(t: *TestWorld, title: u8, group: u8) void {
        t.title_groups[title] = group;
    }

    pub fn recordJob(t: *const TestWorld, slot: u4, group: u8) u8 {
        return t.player_records[slot].job_by_group[group];
    }

    pub fn setJobDays(_: *TestWorld, p: Player, days: i32) void {
        p.raw.jobDays = days;
    }

    /// as stored: any value, also out of 0 .. ActionPoints.max
    pub fn setActionPoints(_: *TestWorld, p: Player, v: i32) void {
        p.raw.actionPoints = v;
    }

    /// Record i as b's production setting at the chain's head, as ai_ProdSetting links one: the goods (0 an empty
    /// place)
    /// and their weights, the factor 1.0.
    pub fn addSetting(
        t: *TestWorld,
        i: usize,
        b: Building,
        goods: [setting_slots]i32,
        weights: [setting_slots]u8,
    ) ProductionSetting {
        t.fillSetting(i, goods, weights);
        t.settings[i].bldId = b.raw.id;
        t.settings[i].next = t.settings_head;
        t.settings_head = &t.settings[i];
        return .{ .raw = &t.settings[i] };
    }

    /// Record i as the setting World.makeProductionSetting links (goods and weights as addSetting's); call before
    /// world().
    pub fn spareSetting(t: *TestWorld, i: usize, goods: [setting_slots]i32, weights: [setting_slots]u8) void {
        t.fillSetting(i, goods, weights);
        t.spare_setting = &t.settings[i];
    }

    fn fillSetting(t: *TestWorld, i: usize, goods: [setting_slots]i32, weights: [setting_slots]u8) void {
        t.settings[i] = .{ .factor = 1.0 };
        for (&t.settings[i].slots, goods, weights) |*slot, g, x| {
            slot.good = g;
            slot.weight = x;
        }
    }

    /// The setting records and the chain's head as bytes: equal before and after shows that nothing wrote any.
    pub fn settingsBytes(t: *const TestWorld) [settings_size]u8 {
        return std.mem.toBytes(t.settings) ++ std.mem.toBytes(t.settings_head);
    }

    const settings_size = @sizeOf(@FieldType(TestWorld, "settings")) + @sizeOf(@FieldType(TestWorld, "settings_head"));

    /// All character and player record bytes: equal before and after shows that nothing wrote any of them.
    pub fn charsAndRecordsBytes(t: *const TestWorld) [chars_and_records_size]u8 {
        return std.mem.toBytes(t.chars) ++ std.mem.toBytes(t.player_records);
    }

    const chars_and_records_size = @sizeOf(@FieldType(TestWorld, "chars")) +
        @sizeOf(@FieldType(TestWorld, "player_records"));

    pub fn setRecord(_: *TestWorld, p: Player, slot: u4) void {
        p.raw.familyId = @as(u16, c.AI_PLAYER_RECORD) | slot;
    }

    pub fn setRecordJob(t: *TestWorld, p: Player, slot: u4, job: u8, group: u8) void {
        p.raw.familyId = @as(u16, c.AI_PLAYER_RECORD) | slot;
        t.player_records[slot].job_by_group[group] = job;
        t.title_groups[job] = group;
    }

    /// Record i as a hired master (AICHAR_FOREMAN, as he_c.c he_RunHireMaster hires) with a job at b, and with every
    /// bit of AICHAR.flags1b4 set, so that a test sees which of them a write touched.
    pub fn addMaster(t: *TestWorld, i: u16, b: Building) Master {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_FOREMAN, .professionTitle = job_a };
        cField(&t.chars[i], "workplace").* = toC(b.raw);
        const m: Master = .{ .raw = &t.chars[i] };
        cField(m.raw, "flags1b4").* = std.math.maxInt(u32);
        return m;
    }

    /// AICHAR_WORKER: a kind gm_FindCharacterByMaster does not take
    pub fn makeWorker(_: *TestWorld, m: Master) void {
        m.raw.kind = c.AICHAR_WORKER;
    }

    pub fn dropJob(_: *TestWorld, m: Master) void {
        m.raw.professionTitle = 0;
    }

    pub fn freeChar(_: *TestWorld, m: Master) void {
        m.raw.id = @backingInt(CharId.none);
    }

    pub fn masterFlags(_: *const TestWorld, m: Master) u32 {
        return cField(m.raw, "flags1b4").*;
    }

    /// All building and character records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn buildingsAndCharsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "buildings")) + @sizeOf(@FieldType(TestWorld, "chars"))]u8 {
        return std.mem.toBytes(t.buildings) ++ std.mem.toBytes(t.chars);
    }
};

// ---- tests ----------------------------------------------------------------------------------------------------

/// src/zig/sim/world_test.c: a size ("AICHAR") or a field's offset ("AICHAR.id") as the C compiler has it
const LayoutEntry = extern struct { name: [*:0]const u8, value: c_uint };
extern const sim_layout: LayoutEntry;
extern const sim_layout_count: c_uint;

test "the records' sizes and field offsets are the C compiler's" {
    const entries = @as([*]const LayoutEntry, @ptrCast(&sim_layout))[0..sim_layout_count];
    const records = .{
        .{ "AICHAR", c.AICHAR },   .{ "G17SYSMSG", c.G17SYSMSG },
        .{ "AIBTYPE", c.AIBTYPE }, .{ "AIGOOD", c.AIGOOD },
        .{ "AITIME", c.AITIME },
    } ++ .{ .{ "AIPRODSETTING", c.AIPRODSETTING }, .{ "AIPRODSLOT", c.AIPRODSLOT } } ++
        .{.{ "HEEVENTTAIL", c.HEEVENTTAIL }};
    var checked: usize = 0;
    for (entries) |e| {
        const name = std.mem.span(e.name);
        const dot = std.mem.indexOfScalar(u8, name, '.');
        inline for (records) |r| {
            if (std.mem.eql(u8, name[0 .. dot orelse name.len], r[0])) {
                const zig_value = if (dot) |d| fieldOffset(r[1], name[d + 1 ..]) else @sizeOf(r[1]);
                if (zig_value != e.value) {
                    std.debug.print("{s}: C {d}, Zig {?d}\n", .{ name, e.value, zig_value });
                    return error.LayoutMismatch;
                }
                checked += 1;
            }
        }
    }
    try std.testing.expectEqual(entries.len, checked);
}

test "the character kinds are the AICHAR_* defines" {
    const fields = @typeInfo(CharKind).@"enum".field_names;
    var named: usize = 0;
    inline for (fields) |f| {
        const k = @field(CharKind, f);
        if (comptime k.cName()) |name| {
            try std.testing.expectEqual(@as(c_int, @field(c, name)), @backingInt(k));
            named += 1;
        }
    }
    // every AICHAR_* name but AICHAR_FIRST_SPECIAL (a bound) and AICHAR_IS_HUMAN (a macro) is a kind
    const defines = comptime blk: {
        const decls = @typeInfo(c).@"struct".decl_names;
        @setEvalBranchQuota(decls.len * 8);
        var n = 0;
        for (decls) |d| {
            if (std.mem.startsWith(u8, d, "AICHAR_")) n += 1;
        }
        break :blk n;
    };
    try std.testing.expectEqual(defines, named + 2);
    try std.testing.expectEqual(fields.len, named + 2); // unknown_9, unknown_18
    try std.testing.expect(CharKind.player.isHuman() and CharKind.net_player.isHuman());
    try std.testing.expect(!CharKind.computer.isHuman());
}

test "aishared's party postponement is CMSYS_PARTY_POSTPONE" {
    try std.testing.expectEqual(@as(c_int, c.CMSYS_PARTY_POSTPONE), aishared.sys_party_postpone);
}

test "the work orders: AI_WORK_ORDERS flags, one bit each" {
    const fields = @typeInfo(WorkOrder).@"enum".field_names;
    try std.testing.expectEqual(WorkOrder.count, fields.len);
    var all: u32 = 0;
    inline for (fields) |f| {
        const flag = @field(WorkOrder, f).flag();
        try std.testing.expect(std.math.isPowerOfTwo(flag));
        try std.testing.expectEqual(0, all & flag);
        all |= flag;
    }
}

test "buildingMaster: a hired master, a human with a job there; not a worker, the jobless, a free record" {
    var t: TestWorld = .{};
    const b = t.addBuilding(0, 420, null, 100, 2);
    const other = t.addBuilding(1, 428, null, 100, 2);
    const w = t.world();
    try std.testing.expectEqual(null, w.buildingMaster(b));
    const m = t.addMaster(1, b);
    try std.testing.expectEqual(m.raw, w.buildingMaster(b).?.raw);
    try std.testing.expectEqual(null, w.buildingMaster(other));
    t.makeWorker(m);
    try std.testing.expectEqual(null, w.buildingMaster(b));
    const p = t.addPlayer(2, 623);
    p.raw.professionTitle = job_a;
    cField(p.raw, "workplace").* = toC(b.raw);
    try std.testing.expectEqual(p.raw, w.buildingMaster(b).?.raw);
    const m2 = t.addMaster(3, b);
    t.freeChar(Master{ .raw = p.raw });
    try std.testing.expectEqual(m2.raw, w.buildingMaster(b).?.raw);
    t.dropJob(m2);
    try std.testing.expectEqual(null, w.buildingMaster(b));
}

test "the building types are the gb_* defines" {
    const fields = @typeInfo(BuildingType).@"enum".field_names;
    inline for (fields) |f| {
        const t = @field(BuildingType, f);
        try std.testing.expectEqual(@as(c_int, @field(c, t.cName())), @backingInt(t));
    }
    // every gb_* define but gb_NULL is a type
    const defines = comptime blk: {
        const decls = @typeInfo(c).@"struct".decl_names;
        @setEvalBranchQuota(decls.len * 8);
        var n = 0;
        for (decls) |d| {
            if (std.mem.startsWith(u8, d, "gb_")) n += 1;
        }
        break :blk n;
    };
    try std.testing.expectEqual(defines, fields.len + 1);
    try std.testing.expectEqual(0, c.gb_NULL);
}

test "buildingType: null for a value that is no type" {
    var t: TestWorld = .{};
    const b = t.addBuilding(0, 420, null, 100, 2);
    try std.testing.expectEqual(BuildingType.house, b.buildingType().?);
    inline for (.{ c.gb_NULL, c.gb_MARKTFLECK + 1, 0xff }) |v| {
        b.raw.type = v;
        try std.testing.expectEqual(null, b.buildingType());
    }
}

test "game: ai_Chars, ai_Buildings and ai_Objects" {
    const w = World.game();
    try std.testing.expectEqual(@as([*]the_world.Building, the_world.buildings), w.buildings.ptr);
    try std.testing.expectEqual(@as(usize, max_buildings), w.buildings.len);
    try std.testing.expectEqual(@as([*]c.AICHAR, &c.ai_Chars), w.chars.ptr);
    try std.testing.expectEqual(@as(usize, max_chars), w.chars.len);
    try std.testing.expectEqual(@as(usize, 0), w.building_types.len);
    try std.testing.expectEqual(@as([*]the_world.Object, the_world.objects), w.objects.ptr);
    try std.testing.expectEqual(@as(usize, max_objects), w.objects.len);
    try std.testing.expectEqual(@as([*]c.AIOBJLINKS, &c.ai_ObjectLinks), w.object_links.ptr);
    try std.testing.expectEqual(@as(usize, max_objects), w.object_links.len);
    try std.testing.expectEqual(@as(usize, 0), w.object_types.len);
    try std.testing.expectEqual(@as(usize, c.AI_PLAYER_RECORDS), w.player_records.len);
    try std.testing.expectEqual(@as(usize, c.GM_TITLES), w.title_groups.len);
    try std.testing.expectEqual(@as(usize, c.GM_BUILDING_CLASSES), w.building_jobs.len);
}

test "Time.later: seconds into minutes, minutes into hours, hours into the next day, as gm_AddTime" {
    const t: Time = .{ .year = 3, .hour = 23, .min = 55, .sec = 30 };
    try std.testing.expectEqual(Time{ .year = 3, .hour = 23, .min = 57, .sec = 30 }, t.later(2, 0));
    try std.testing.expectEqual(Time{ .year = 3, .hour = 23, .min = 56, .sec = 0 }, t.later(0, 30));
    try std.testing.expectEqual(Time{ .year = 4, .hour = 0, .min = 3, .sec = 30 }, t.later(c.HE_WATCH_BIND_MINUTES, 0));
    try std.testing.expectEqual(Time{ .year = 4, .hour = 0, .min = 0, .sec = 29 }, t.later(4, 59));
    var buf: [16]u8 = undefined;
    const t2: Time = .{ .year = 3, .hour = 23, .min = 5, .sec = 9 };
    try std.testing.expectEqualStrings("23:05:09", try std.fmt.bufPrint(&buf, "{f}", .{t2}));
}

test "event: the first used record with the id; now: the clock" {
    var t: TestWorld = .{};
    const free = t.addAttack(0, 7, 623);
    free.raw.kind = 0; // free: skipped even with the id
    const a = t.addAttack(1, 5, 623);
    const watch = t.addWatch(2, 7, 624, .{ 1, -1, -1, -1 });
    t.setClock(.{ .year = 1, .hour = 6, .min = 12, .sec = 0 });
    const w = t.world();
    try std.testing.expectEqual(watch.raw, w.event(@fromBackingInt(7)).?.raw);
    try std.testing.expectEqual(a.raw, w.event(@fromBackingInt(5)).?.raw);
    try std.testing.expectEqual(null, w.event(@fromBackingInt(9)));
    try std.testing.expectEqual(Time{ .year = 1, .hour = 6, .min = 12, .sec = 0 }, w.now());
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).event(@fromBackingInt(5)));
    try std.testing.expect(watch.isWatch());
    try std.testing.expect(!a.isWatch());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(624)), watch.character());
}

test "event handle: a watch's binding, guards, stage, end, step, round and way" {
    var t: TestWorld = .{};
    const e = t.addWatch(0, 7, 624, .{ 1, -1, 3, -1 });
    try std.testing.expectEqual(null, e.patrolWait());
    e.setPatrolWait(@fromBackingInt(12));
    try std.testing.expectEqual(@as(?EventId, @fromBackingInt(12)), e.patrolWait());
    e.setPatrolWait(null);
    try std.testing.expectEqual(@as(i32, c.HE_WATCH_FREE), cField(e.raw, "patrolWait").*);
    try std.testing.expect(e.hasGuard());
    var places: PatrolGuards = .empty;
    places.set(0);
    e.dropGuards(places);
    try std.testing.expectEqual([patrol_guards]i32{ -1, -1, 3, -1 }, e.patrolGuards());
    places.set(2);
    e.dropGuards(places);
    try std.testing.expect(!e.hasGuard());
    e.setStage(.ended);
    try std.testing.expectEqual(@as(i32, c.HE_STAGE_ENDED), e.stage());
    e.setEnd(.{ .year = 2, .hour = 7, .min = 1, .sec = 2 });
    try std.testing.expectEqual(Time{ .year = 2, .hour = 7, .min = 1, .sec = 2 }, e.end());
    e.setPatrolStep(PatrolStep.fromInt(patrol_way).?);
    try std.testing.expectEqual(@as(i32, patrol_way), e.patrolStep());
    e.setPatrolRound(std.math.maxInt(u8));
    try std.testing.expectEqual(@as(u8, std.math.maxInt(u8)), e.patrolRound());
    const way: PatrolWay = .{ @fromBackingInt(420), null, @fromBackingInt(428), null };
    e.setPatrolWay(way);
    try std.testing.expectEqual(way, e.patrolWay());
    try std.testing.expectEqual(@as(i32, -1), cField(e.raw, "patrolWay")[1]);
}

test "event handle: a question's kind and its answer" {
    var t: TestWorld = .{};
    const q = t.addQuestion(0, 7, .protection, 624);
    const watch = t.addWatch(1, 8, 624, .{ 1, -1, -1, -1 });
    try std.testing.expectEqual(@as(?Question, .protection), q.question());
    try std.testing.expectEqual(null, watch.question());
    const now: Time = .{ .year = 1, .hour = 9, .min = 30, .sec = 0 };
    q.answer(.no, now);
    try std.testing.expectEqual(@as(i32, c.HE_QUESTION_ANSWERED + c.HE_ANSWER_NO), q.stage());
    try std.testing.expectEqual(now, q.end());
}

test "PatrolStep: only 0 .. the way's length" {
    for ([_]i32{ -1, patrol_way + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?PatrolStep, null), PatrolStep.fromInt(v));
    }
    for (0..patrol_way + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), PatrolStep.fromInt(@intCast(v)).?.index);
    }
}

test "Wage: only AI_WAGE_RATE_MIN .. AI_WAGE_RATE_MAX" {
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(c.AI_WAGE_RATE_MIN - 1));
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(c.AI_WAGE_RATE_MAX + 1));
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(-1));
    try std.testing.expectEqual(@as(u8, c.AI_WAGE_RATE_MIN), Wage.fromInt(c.AI_WAGE_RATE_MIN).?.percent);
    try std.testing.expectEqual(@as(u8, c.AI_WAGE_RATE_MAX), Wage.fromInt(c.AI_WAGE_RATE_MAX).?.percent);
    try std.testing.expectEqual(Wage.min, Wage.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(Wage.min, Wage.clamp(0));
    try std.testing.expectEqual(@as(u8, 120), Wage.clamp(120).percent);
    try std.testing.expectEqual(Wage.max, Wage.clamp(c.AI_WAGE_RATE_MAX + 1));
    try std.testing.expectEqual(Wage.max, Wage.clamp(std.math.maxInt(i32)));
}

test "BankFee: clamp into AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX" {
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MIN), BankFee.min.percent);
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MAX), BankFee.max.percent);
    try std.testing.expectEqual(BankFee.min, BankFee.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(BankFee.min, BankFee.clamp(c.AI_BANK_FEE_MIN - 1));
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MIN + 1), BankFee.clamp(c.AI_BANK_FEE_MIN + 1).percent);
    try std.testing.expectEqual(BankFee.max, BankFee.clamp(c.AI_BANK_FEE_MAX + 1));
    try std.testing.expectEqual(BankFee.max, BankFee.clamp(std.math.maxInt(i32)));
}

test "building handle: a bank's fees; isBank: the class of its type" {
    var t: TestWorld = .{};
    const bank = t.addBank(0, 420, null, c.AI_BANK_FEE_MIN, c.AI_BANK_FEE_MAX);
    const house = t.addBuilding(1, 421, null, 100, 2);
    const w = t.world();
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MIN), bank.messengerFee());
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MAX), bank.exchangeFee());
    bank.setMessengerFee(BankFee.max);
    bank.setExchangeFee(BankFee.min);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MAX), bank.messengerFee());
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MIN), bank.exchangeFee());
    try std.testing.expect(w.isBank(bank));
    try std.testing.expect(!w.isBank(house));
    bank.raw.type = building_types;
    try std.testing.expect(!w.isBank(bank));
    bank.raw.type = c.gb_GELDLEIHE;
    try std.testing.expect(!(World{
        .buildings = w.buildings,
        .building_objects = w.building_objects,
        .chars = w.chars,
    }).isBank(bank));
}

test "building handle: a mine's earnings and daySum; isResource: the class 2 kinds" {
    var t: TestWorld = .{};
    const house = t.addBuilding(0, 420, null, 100, 2);
    const mine = t.addMine(1, 421, null, 7, 3);
    const w = t.world();
    try std.testing.expect(w.isResource(mine) and !w.isResource(house));
    inline for (.{ c.gt_WALDSTUECK, c.gt_STEINBRUCH }) |kind| {
        t.building_types[c.gb_MINE].kind = kind;
        try std.testing.expect(w.isResource(mine));
    }
    try std.testing.expectEqual(@as(i32, 7), mine.earnings());
    try std.testing.expectEqual(@as(i32, 3), mine.daySum());
    mine.addEarnings(Money.fromInt(5).?);
    try std.testing.expectEqual(@as(i32, 12), mine.earnings());
}

test "inventory: a used character's of any kind; town; assignBuilding" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 77);
    try std.testing.expectEqual(null, t.world().town());
    const town = t.addTown(2, 78);
    const w = t.world();
    try std.testing.expectEqual(@as(?CharId, town), w.town());
    try std.testing.expectEqual(p.raw, w.inventory(p.id()).?.player.raw);
    try std.testing.expectEqual(&t.chars[2], w.inventory(town).?.player.raw);
    try std.testing.expectEqual(null, w.inventory(@fromBackingInt(@intCast(3))));
    try std.testing.expectEqual(null, w.inventory(.none));
    const b = t.addBuilding(0, 420, p.id(), 100, 2);
    w.assignBuilding(b, town, town);
    try std.testing.expectEqual(@as(?CharId, town), b.owner());
    try std.testing.expectEqual(@as(?CharId, town), b.master());
}

test "notice: the test world counts an event id per notice and keeps the last" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 77);
    const q = t.addPlayer(2, 78);
    const w = t.world();
    w.notice(p, .office, NoticeText.fromBytes("first").?);
    w.notice(q, .office, NoticeText.fromBytes("second").?);
    try std.testing.expectEqual(2, t.notices.event_id);
    try std.testing.expectEqual(@as(?NetId, q.netId()), t.notices.player);
    try std.testing.expectEqual(@as(?NewsPicture, .office), t.notices.picture);
    try std.testing.expectEqualStrings("second", t.notices.lastText());
}

test "NoticeText: up to max_len bytes, no NUL" {
    const long: [NoticeText.max_len + 1]u8 = @splat('a');
    try std.testing.expect(NoticeText.fromBytes(long[0..NoticeText.max_len]) != null);
    try std.testing.expectEqual(null, NoticeText.fromBytes(&long));
    try std.testing.expectEqual(null, NoticeText.fromBytes("a\x00b"));
    try std.testing.expect(NoticeText.fromBytes("") != null);
}

test "BankInterest: clamp into AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX" {
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MIN), BankInterest.min.percent);
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MAX), BankInterest.max.percent);
    try std.testing.expectEqual(BankInterest.min, BankInterest.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(BankInterest.min, BankInterest.clamp(c.AI_BANK_INTEREST_MIN - 1));
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MIN + 1), BankInterest.clamp(c.AI_BANK_INTEREST_MIN + 1).percent);
    try std.testing.expectEqual(BankInterest.max, BankInterest.clamp(c.AI_BANK_INTEREST_MAX + 1));
    try std.testing.expectEqual(BankInterest.max, BankInterest.clamp(std.math.maxInt(i32)));
}

test "building handle: a bank's interest" {
    var t: TestWorld = .{};
    const bank = t.addBank(0, 420, null, c.AI_BANK_FEE_MIN, c.AI_BANK_FEE_MAX);
    bank.setInterest(BankInterest.max);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_INTEREST_MAX), bank.interest());
    bank.setInterest(BankInterest.min);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_INTEREST_MIN), bank.interest());
}

test "CartEscort: only 0 .. AI_CART_ESCORTS - 1" {
    for ([_]i32{ -1, c.AI_CART_ESCORTS, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?CartEscort, null), CartEscort.fromInt(v));
    }
    for (0..c.AI_CART_ESCORTS) |v| try std.testing.expectEqual(@as(u8, @intCast(v)), CartEscort.fromInt(@intCast(v)).?.kind);
}

test "object handle: a cart's escort; isCart: the kind of its prototype" {
    var t: TestWorld = .{};
    const last = CartEscort.fromInt(c.AI_CART_ESCORTS - 1).?;
    const cart = t.addCart(0, 900, 420, last);
    const other = t.addObject(1, 901, 420);
    const w = t.world();
    try std.testing.expectEqual(@as(ObjectId, @fromBackingInt(900)), cart.id());
    try std.testing.expectEqual(@as(i32, c.AI_CART_ESCORTS - 1), cart.escort());
    cart.setEscort(CartEscort.fromInt(0).?);
    try std.testing.expectEqual(@as(i32, 0), cart.escort());
    try std.testing.expect(w.isCart(cart));
    try std.testing.expect(!w.isCart(other));
    cart.raw.proto = object_types;
    try std.testing.expect(!w.isCart(cart));
    cart.raw.proto = c.ob_KARREN;
    try std.testing.expect(!(World{
        .buildings = w.buildings,
        .building_objects = w.building_objects,
        .chars = w.chars,
    }).isCart(cart));
}

test "CartPatrolLevel: only 0 .. AI_CART_PATROL_LEVELS - 1" {
    for ([_]i32{ -1, c.AI_CART_PATROL_LEVELS, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?CartPatrolLevel, null), CartPatrolLevel.fromInt(v));
    }
    for (0..c.AI_CART_PATROL_LEVELS) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), CartPatrolLevel.fromInt(@intCast(v)).?.level);
    }
}

test "object handle: a cart's patrol level" {
    var t: TestWorld = .{};
    const cart = t.addCart(0, 900, 420, CartEscort.fromInt(0).?);
    cart.setPatrolLevel(CartPatrolLevel.fromInt(c.AI_CART_PATROL_LEVELS - 1).?);
    try std.testing.expectEqual(@as(i32, c.AI_CART_PATROL_LEVELS - 1), cart.patrolLevel());
    try std.testing.expectEqual(@as(i32, 0), cart.escort());
    cart.setPatrolLevel(CartPatrolLevel.fromInt(0).?);
    try std.testing.expectEqual(@as(i32, 0), cart.patrolLevel());
}

test "object handle: a cart's patrol on or off" {
    var t: TestWorld = .{};
    const cart = t.addCart(0, 900, 420, CartEscort.fromInt(0).?);
    cart.setPatrolOn(.on);
    try std.testing.expectEqual(@as(i32, @backingInt(CartPatrol.on)), cart.patrolOn());
    try std.testing.expectEqual(@as(i32, 0), cart.patrolLevel());
    cart.setPatrolOn(.off);
    try std.testing.expectEqual(@as(i32, @backingInt(CartPatrol.off)), cart.patrolOn());
}

test "object: the first used record with the objId" {
    var t: TestWorld = .{};
    const free = t.addObject(0, 7, 420);
    free.raw.proto = c.ob_NULL; // free: skipped even with the id
    const a = t.addObject(1, 5, 420);
    const b = t.addObject(2, 7, 420);
    _ = t.addObject(3, 7, 420);
    const w = t.world();
    try std.testing.expectEqual(b.raw, w.object(@fromBackingInt(7)).?.raw);
    try std.testing.expectEqual(a.raw, w.object(@fromBackingInt(5)).?.raw);
    try std.testing.expectEqual(null, w.object(@fromBackingInt(9)));
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).object(@fromBackingInt(5)));
}

test "objectOwner: the holding character, else the holding building's owner" {
    var t: TestWorld = .{};
    _ = t.addPlayer(1, 623);
    _ = t.addPlayer(2, 624);
    _ = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    _ = t.addBuilding(1, 430, null, 100, 2);
    const by_char = t.addCart(0, 900, 623, CartEscort.fromInt(0).?);
    const by_bld = t.addCart(1, 901, 420, CartEscort.fromInt(0).?);
    const no_owner = t.addCart(2, 902, 430, CartEscort.fromInt(0).?);
    const unknown = t.addCart(3, 903, 999, CartEscort.fromInt(0).?);
    const w = t.world();
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(1))), w.objectOwner(by_char));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), w.objectOwner(by_bld));
    try std.testing.expectEqual(null, w.objectOwner(no_owner));
    try std.testing.expectEqual(null, w.objectOwner(unknown));
    // a free character slot holds nothing
    t.chars[1].id = @backingInt(CharId.none);
    try std.testing.expectEqual(null, w.objectOwner(by_char));
}

test "GoodsReserve: only 0 .. AI_GOODS_RESERVE_QUARTERS" {
    for ([_]i32{ -1, c.AI_GOODS_RESERVE_QUARTERS + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?GoodsReserve, null), GoodsReserve.fromInt(v));
    }
    for (0..c.AI_GOODS_RESERVE_QUARTERS + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), GoodsReserve.fromInt(@intCast(v)).?.quarters);
    }
}

test "object handle: the reserve of goods" {
    var t: TestWorld = .{};
    const goods = t.addGoods(0, 900, 800);
    goods.setReserve(GoodsReserve.fromInt(c.AI_GOODS_RESERVE_QUARTERS).?);
    try std.testing.expectEqual(@as(u32, c.AI_GOODS_RESERVE_QUARTERS), goods.reserve());
    goods.setReserve(GoodsReserve.fromInt(0).?);
    try std.testing.expectEqual(@as(u32, 0), goods.reserve());
}

test "isStore, objectHolder, objectBuilding: the store holding goods and its building" {
    var t: TestWorld = .{};
    _ = t.addPlayer(1, 623);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(1)), 100, 2);
    const store = t.addStore(0, 800, b);
    const goods = t.addGoods(1, 900, 800);
    const in_bld = t.addGoods(2, 901, 420);
    const by_char = t.addGoods(3, 902, 623);
    const inner = t.addGoods(4, 903, 900);
    const lost = t.addGoods(5, 904, 999);
    const w = t.world();
    try std.testing.expect(w.isStore(store));
    try std.testing.expect(!w.isStore(goods));
    t.object_types[c.ob_LAGERFLAECHE].type = c.AI_GOODS_STORE;
    try std.testing.expect(w.isStore(store));
    try std.testing.expectEqual(store.raw, w.objectHolder(goods).?.raw);
    try std.testing.expectEqual(goods.raw, w.objectHolder(inner).?.raw);
    try std.testing.expectEqual(null, w.objectHolder(in_bld));
    try std.testing.expectEqual(null, w.objectHolder(by_char));
    try std.testing.expectEqual(null, w.objectHolder(lost));
    try std.testing.expectEqual(b.raw, w.objectBuilding(store).?.raw);
    try std.testing.expectEqual(b.raw, w.objectBuilding(goods).?.raw);
    try std.testing.expectEqual(b.raw, w.objectBuilding(inner).?.raw);
    try std.testing.expectEqual(null, w.objectBuilding(by_char));
    try std.testing.expectEqual(null, w.objectBuilding(lost));
    // a list that holds itself: no building
    store.raw.held_by = 900;
    try std.testing.expectEqual(null, w.objectBuilding(goods));
}

// two title groups and title numbers of them: any below GM_TITLE_GROUPS and GM_TITLES
const group_a: u8 = c.GM_TITLE_GROUPS - 1;
const group_b: u8 = c.GM_TITLE_GROUPS - 2;
const job_a: u8 = c.GM_TITLES - 1;
const job_a2: u8 = c.GM_TITLES - 2;
const job_b: u8 = c.GM_TITLES - 3;

test "worksBuilding: the owner, in some classes with a job of the type" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const other = t.addPlayer(2, 624);
    const home = t.addBuilding(0, 420, p.id(), 100, 2);
    const smithy = t.addBuilding(1, 421, p.id(), 100, 2);
    const office = t.addBuilding(2, 422, p.id(), 100, 2);
    t.setClass(home, c.gb_HAUS, c.gt_WOHNUNG, 0, &.{});
    t.setClass(smithy, c.gb_SCHMIEDE, c.gt_SCHMIEDE, group_a, &.{job_a});
    t.setClass(office, c.gb_KONTOR, c.gt_KONTOR, 0, &.{});
    const w = t.world();
    try std.testing.expect(w.worksBuilding(home, p));
    try std.testing.expect(!w.worksBuilding(home, other));
    try std.testing.expect(!w.worksBuilding(office, p));
    // no job, a job of the group the type does not list, the listed one
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setJob(p, job_a2, group_a);
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setJob(p, job_a, group_a);
    try std.testing.expect(w.worksBuilding(smithy, p));
    try std.testing.expect(!w.worksBuilding(smithy, other));
    home.raw.owner = @backingInt(CharId.none);
    try std.testing.expect(!w.worksBuilding(home, p));
}

test "worksBuilding: a job of another group, the player record's of the type's" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const smithy = t.addBuilding(0, 420, p.id(), 100, 2);
    t.setClass(smithy, c.gb_SCHMIEDE, c.gt_SCHMIEDE, group_a, &.{job_a});
    t.setJob(p, job_b, group_b);
    const w = t.world();
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setRecordJob(p, c.AI_PLAYER_RECORDS - 1, job_a, group_a);
    try std.testing.expect(w.worksBuilding(smithy, p));
    // a character kind without a record
    p.raw.kind = c.AICHAR_CITIZEN;
    try std.testing.expect(!w.worksBuilding(smithy, p));
    p.raw.kind = c.AICHAR_NETPLAYER;
    p.raw.familyId &= ~@as(u16, c.AI_PLAYER_RECORD);
    try std.testing.expect(!w.worksBuilding(smithy, p));
    // the current job of the group is taken, not the record's
    p.raw.familyId |= @as(u16, c.AI_PLAYER_RECORD);
    t.setJob(p, job_a2, group_a);
    try std.testing.expect(!w.worksBuilding(smithy, p));
}

test "Treatment: five values, clamp to the nearest" {
    try std.testing.expectEqual(5, @typeInfo(Treatment).@"enum".field_names.len);
    try std.testing.expectEqual(@as(u3, 4), @backingInt(Treatment.inhuman));
    try std.testing.expectEqual(Treatment.very_lax, Treatment.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(Treatment.very_lax, Treatment.clamp(0));
    try std.testing.expectEqual(Treatment.strict, Treatment.clamp(3));
    try std.testing.expectEqual(Treatment.inhuman, Treatment.clamp(5));
    try std.testing.expectEqual(Treatment.inhuman, Treatment.clamp(std.math.maxInt(i32)));
    try std.testing.expectEqual(null, std.enums.fromInt(Treatment, 5));
}

test "building: the first used record with the id" {
    var blds = [_]the_world.Building{ .{}, .{}, .{}, .{} };
    blds[0] = .{ .type = 0, .id = 7 }; // free: skipped even with the id
    blds[1] = .{ .type = 3, .id = 5 };
    blds[2] = .{ .type = 4, .id = 7 };
    blds[3] = .{ .type = 5, .id = 7 };
    var heads: [4]?*c.AIOBJ = @splat(null);
    const w: World = .{ .buildings = &blds, .building_objects = &heads, .chars = &.{} };
    try std.testing.expectEqual(&blds[2], w.building(@fromBackingInt(@intCast(7))).?.raw);
    try std.testing.expectEqual(&blds[1], w.building(@fromBackingInt(@intCast(5))).?.raw);
    try std.testing.expectEqual(null, w.building(@fromBackingInt(@intCast(9))));
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).building(@fromBackingInt(@intCast(5))));
}

test "player: the first used human with the network id" {
    var chars = [_]c.AICHAR{ .{}, .{}, .{}, .{} };
    chars[0] = .{ .id = @backingInt(CharId.none), .kind = c.AICHAR_PLAYER, .netId = 3 }; // free slot
    chars[1] = .{ .id = 1, .kind = c.AICHAR_CHILD, .netId = 3 }; // not human
    chars[2] = .{ .id = 2, .kind = c.AICHAR_NETPLAYER, .netId = 3 };
    chars[3] = .{ .id = 3, .kind = c.AICHAR_PLAYER, .netId = 4 };
    const w: World = .{ .buildings = &.{}, .building_objects = &.{}, .chars = &chars };
    try std.testing.expectEqual(&chars[2], w.player(@fromBackingInt(@intCast(3))).?.raw);
    try std.testing.expectEqual(&chars[3], w.player(@fromBackingInt(@intCast(4))).?.raw);
    try std.testing.expectEqual(null, w.player(@fromBackingInt(@intCast(5))));
}

test "building handle: id, owner, labour" {
    var t: TestWorld = .{};
    const p = t.addPlayer(2, 77);
    const q = t.addPlayer(3, 78);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    const free = t.addBuilding(1, 421, null, 100, 2);
    try std.testing.expectEqual(@as(BuildingId, @fromBackingInt(@intCast(420))), b.id());
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), b.owner());
    try std.testing.expect(b.isOwnedBy(p));
    try std.testing.expect(!b.isOwnedBy(q));
    try std.testing.expectEqual(null, free.owner());
    try std.testing.expect(!free.isOwnedBy(p));
    b.setWageRate(Wage.fromInt(120).?);
    b.setTreatment(.inhuman);
    try std.testing.expectEqual(@as(i32, 120), b.wageRate());
    try std.testing.expectEqual(@as(i32, 4), b.treatment());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(@intCast(77))), p.netId());
}

test "BuildingName: up to 16 bytes, no control characters" {
    try std.testing.expectEqualStrings("", BuildingName.fromBytes("").?.slice());
    const umlauts = "M\xfcller \xc4\xd6\xdf \x80"; // Windows-1252 umlauts, sharp s, euro sign
    try std.testing.expectEqualStrings(umlauts, BuildingName.fromBytes(umlauts).?.slice());
    try std.testing.expectEqualStrings("abcdefghijklmnop", BuildingName.fromBytes("abcdefghijklmnop").?.slice());
    try std.testing.expectEqual(null, BuildingName.fromBytes("abcdefghijklmnopq"));
    inline for (.{ "a\x00b", "\t", "a\nb", "\x1f", "\x7f" }) |s|
        try std.testing.expectEqual(null, BuildingName.fromBytes(s));
    const n = BuildingName.fromBytes("Haus").?;
    try std.testing.expectEqualSlices(u8, &@as([stored_name_len - 4]u8, @splat(0)), n.bytes[4..]);
}

test "building handle: master, name" {
    var t: TestWorld = .{};
    const p = t.addPlayer(2, 77);
    const q = t.addPlayer(3, 78);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), b.master());
    try std.testing.expect(b.isMasteredBy(p));
    t.setMaster(b, @fromBackingInt(@intCast(3)));
    try std.testing.expect(b.isMasteredBy(q) and !b.isMasteredBy(p));
    try std.testing.expect(b.isOwnedBy(p));
    t.setMaster(b, null);
    try std.testing.expectEqual(null, b.master());
    try std.testing.expect(!b.isMasteredBy(p));

    try std.testing.expectEqualStrings("", b.name().slice());
    t.setStoredName(b, @splat('x'));
    try std.testing.expectEqual(@as(usize, 32), b.name().slice().len);
    b.setName(BuildingName.fromBytes("Gro\xdfes Haus").?);
    try std.testing.expectEqualStrings("Gro\xdfes Haus", b.name().slice());
    // the rest of the field cleared
    try std.testing.expectEqualSlices(u8, &@as([21]u8, @splat(0)), b.nameBytes()[11..]);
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

test "player handle: crest; crestBearer: another player character" {
    const crests: [4]Crest = .{ @fromBackingInt(1), @fromBackingInt(2), @fromBackingInt(3), @fromBackingInt(4) };
    var t: TestWorld = .{};
    const p = t.addPlayer(0, 77);
    const q = t.addPlayer(1, 78);
    t.addComputer(2, crests[1]);
    t.chars[3] = .{ .id = 3, .kind = c.AICHAR_CHILD, .crestPicture = crests[2].picture() };
    const w = t.world();
    try std.testing.expectEqual(@as(i32, 0), p.crest());
    p.setCrest(crests[0]);
    try std.testing.expectEqual(crests[0].picture(), p.crest());
    try std.testing.expectEqual(null, w.crestBearer(crests[0], p));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(0))), w.crestBearer(crests[0], q));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), w.crestBearer(crests[1], p));
    try std.testing.expectEqual(null, w.crestBearer(crests[2], p));
    try std.testing.expectEqual(null, w.crestBearer(crests[3], p));
    t.chars[2].id = @backingInt(CharId.none);
    try std.testing.expectEqual(null, w.crestBearer(crests[1], p));
}

test "Profession: only AI_PROFESSION_FIRST .. AI_PROFESSIONS" {
    for ([_]i32{ c.AI_PROFESSION_FIRST - 1, c.AI_PROFESSIONS + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?Profession, null), Profession.fromInt(v));
    }
    for (c.AI_PROFESSION_FIRST..c.AI_PROFESSIONS + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), Profession.fromInt(@intCast(v)).?.group);
    }
    // every profession is a slot of a player record
    try std.testing.expect(Profession.last < c.GM_TITLE_GROUPS);
}

test "ActionPoints: clamp into 0 .. AI_ACTION_POINTS_MAX" {
    try std.testing.expectEqual(@as(u8, 0), ActionPoints.clamp(std.math.minInt(i32)).points);
    try std.testing.expectEqual(@as(u8, 0), ActionPoints.clamp(-1).points);
    const below = c.AI_ACTION_POINTS_MAX - 1;
    try std.testing.expectEqual(@as(u8, below), ActionPoints.clamp(below).points);
    try std.testing.expectEqual(@as(u8, c.AI_ACTION_POINTS_MAX), ActionPoints.clamp(c.AI_ACTION_POINTS_MAX + 1).points);
    try std.testing.expectEqual(@as(u8, c.AI_ACTION_POINTS_MAX), ActionPoints.clamp(std.math.maxInt(i32)).points);
}

test "budgetMoney: the budget times the currency's rate, none without a rate" {
    var t: TestWorld = .{};
    var w = t.world();
    const most = MasterBudget.clamp(std.math.maxInt(i32));
    try std.testing.expectEqual(@as(u16, MasterBudget.max), most.units);
    try std.testing.expectEqual(@as(u16, MasterBudget.min), MasterBudget.clamp(std.math.minInt(i32)).units);
    try std.testing.expectEqual(MasterBudget.max * TestWorld.currency_rate, w.budgetMoney(most).?.units);
    w.currency_rate = 0;
    try std.testing.expectEqual(null, w.budgetMoney(most));
}

test "currencyRate: the table's by the currency, none outside it" {
    try std.testing.expectEqual(c.gm_CurrencyRates[0], World.currencyRate(c.GM_CURRENCY_FIRST));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(c.GM_CURRENCY_FIRST - 1));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(c.GM_CURRENCY_FIRST + c.GM_CURRENCIES));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(0));
}

test "player handle: action points, job, the days served" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    try std.testing.expectEqual(Title.none, p.job());
    t.setActionPoints(p, c.AI_ACTION_POINTS_MAX + 1);
    try std.testing.expectEqual(@as(i32, c.AI_ACTION_POINTS_MAX + 1), p.actionPoints());
    p.setActionPoints(ActionPoints.clamp(0));
    try std.testing.expectEqual(@as(i32, 0), p.actionPoints());
    t.setJobDays(p, c.AI_ACTION_POINTS_MAX);
    try std.testing.expectEqual(@as(i32, c.AI_ACTION_POINTS_MAX), p.jobDays());
}

const profession_a: Profession = .{ .group = Profession.last };

test "firstTitle: the group's last title number; heldTitle: the job of the group, else the record's" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const w = t.world();
    try std.testing.expectEqual(null, w.firstTitle(profession_a));
    t.addTitle(job_b, profession_a.group);
    t.addTitle(job_a2, profession_a.group);
    try std.testing.expectEqual(@as(?Title, @fromBackingInt(job_a2)), w.firstTitle(profession_a));
    try std.testing.expectEqual(Title.none, w.heldTitle(p, profession_a));
    t.setJob(p, job_b, profession_a.group);
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), w.heldTitle(p, profession_a));
    t.setRecordJob(p, c.AI_PLAYER_RECORDS - 1, job_a2, profession_a.group);
    t.setJob(p, job_a, group_a);
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_a2)), w.heldTitle(p, profession_a));
}

test "setJob: gm_SetJob's days and player record" {
    const slot = c.AI_PLAYER_RECORDS - 1;
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    t.setRecordJob(p, slot, job_a, group_a);
    t.addTitle(job_a2, group_a);
    t.addTitle(job_b, group_b);
    t.setJobDays(p, 1);
    const w = t.world();
    // the job left stays in its group's slot; an empty slot takes the new job
    w.setJob(p, @fromBackingInt(job_b));
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), p.job());
    try std.testing.expectEqual(@as(i32, 0), p.jobDays());
    try std.testing.expectEqual(job_a, t.recordJob(slot, group_a));
    try std.testing.expectEqual(job_b, t.recordJob(slot, group_b));
    // a lower title replaces a group's slot, a higher one does not
    w.setJob(p, @fromBackingInt(job_a2));
    try std.testing.expectEqual(job_a2, t.recordJob(slot, group_a));
    t.setJobDays(p, 1);
    w.setJob(p, @fromBackingInt(job_a2));
    try std.testing.expectEqual(@as(i32, 1), p.jobDays());
    t.setRecordJob(p, slot, job_a2, group_a);
    w.setJob(p, @fromBackingInt(job_a));
    try std.testing.expectEqual(job_a2, t.recordJob(slot, group_a));
    // a character without a record: the job only
    p.raw.familyId = 0;
    const before = t.player_records;
    w.setJob(p, @fromBackingInt(job_b));
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), p.job());
    try std.testing.expectEqualSlices(u8, std.mem.asBytes(&before), std.mem.asBytes(&t.player_records));
}

test "Money: only 0 and up" {
    for ([_]i32{ -1, std.math.minInt(i32) }) |v| try std.testing.expectEqual(@as(?Money, null), Money.fromInt(v));
    try std.testing.expectEqual(@as(u31, 0), Money.fromInt(0).?.units);
    try std.testing.expectEqual(@as(u31, std.math.maxInt(i32)), Money.fromInt(std.math.maxInt(i32)).?.units);
}

/// player 623 (character 1) and building 420 with no objects
fn moneyWorld(t: *TestWorld) struct { w: World, p: MoneyHolder, b: MoneyHolder } {
    const p = t.addPlayer(1, 623);
    const b = t.addBuilding(0, 420, p.id(), 100, 2);
    return .{ .w = t.world(), .p = .{ .player = p }, .b = .{ .building = b } };
}

test "money: the currency's objects of the list, not other goods, not a held list's" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    _ = t.addMoney(0, s.p, 300);
    _ = t.addMoney(1, s.p, 20);
    const other = t.addMoney(2, s.p, 4000);
    other.raw.proto = c.ob_EISEN;
    try std.testing.expectEqual(@as(i32, 320), s.w.money(s.p));
    // a currency object of a goods kind other than money, as gm_SumSlotAmounts's criterion 4 leaves it
    t.object_types[TestWorld.currency].type = c.AI_GOODS_CART;
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    _ = t.world();
    // money in the list of an object of the list
    const held = t.addMoney(3, .{ .building = s.b.building }, 1);
    t.object_links[0].list = objectToC(held.raw);
    try std.testing.expectEqual(@as(i32, 320), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 1), s.w.money(s.b));
}

test "moveMoney: a new object for a payee without one, the payer's object gone at 0" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 500);
    try s.w.moveMoney(s.p, s.b, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 300), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 200), s.w.money(s.b));
    // gm_CreateObject's record: the first free one, the next id, the building as holder and owner, full
    const made = t.objects[1];
    try std.testing.expectEqual(@as(c_ushort, TestWorld.currency), made.proto);
    try std.testing.expectEqual(@as(c_int, TestWorld.first_object_id), made.obj_id);
    try std.testing.expectEqual(@as(c_int, 420), made.held_by);
    try std.testing.expectEqual(@as(c_int, 420), made.belongs_to);
    try std.testing.expectEqual(@as(u8, c.AI_OBJ_FULL), made.fill);
    try std.testing.expectEqual(@as(i32, TestWorld.first_object_id + 1), t.next_object_id);
    try std.testing.expectEqual(@as(c_int, 2), t.objects_in_use);
    // back, all of it: the building's object goes, the player's takes it
    try s.w.moveMoney(s.b, s.p, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 500), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.b));
    try std.testing.expectEqual(@as(c_ushort, 0), t.objects[1].proto);
    try std.testing.expectEqual(@as(c_int, 1), t.objects_in_use);
    var ids: [4]i32 = undefined;
    try std.testing.expectEqual(@as(usize, 0), t.listIds(s.b, &ids).len);
    try std.testing.expectEqual(@as(i32, TestWorld.first_object_id + 1), t.next_object_id);
}

test "moveMoney: the payer's object unlinked from the middle of its list, its record taken for the payee's" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    const before = t.addGoods(0, 900, 623);
    const p = s.p.player;
    p.raw.inventory = objectToC(before.raw);
    _ = t.addMoney(1, s.p, 70);
    const after = t.addGoods(2, 901, 623);
    t.object_links[1].next = objectToC(after.raw);
    t.objects_in_use = 3;
    // the table is full but for the record the payer frees
    for (t.objects[3..]) |*o| o.proto = c.ob_EISEN;
    try s.w.moveMoney(s.p, s.b, Money.fromInt(70).?);
    var ids: [4]i32 = undefined;
    try std.testing.expectEqualSlices(i32, &.{ 900, 901 }, t.listIds(s.p, &ids));
    try std.testing.expectEqualSlices(i32, &.{TestWorld.first_object_id}, t.listIds(s.b, &ids));
    try std.testing.expectEqual(@as(i32, 70), s.w.money(s.b));
    try std.testing.expectEqual(@as(c_int, 3), t.objects_in_use);
}

test "moveMoney: into the payee's first currency object; none: the money leaves or enters the game" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 500);
    _ = t.addMoney(1, s.b, 5);
    _ = t.addMoney(2, s.b, 7);
    try s.w.moveMoney(s.p, s.b, Money.fromInt(100).?);
    try std.testing.expectEqual(@as(c_int, 105), t.objects[1].count);
    try std.testing.expectEqual(@as(c_int, 7), t.objects[2].count);
    try s.w.moveMoney(s.p, null, Money.fromInt(400).?);
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    try s.w.moveMoney(null, s.p, Money.fromInt(9).?);
    try std.testing.expectEqual(@as(i32, 9), s.w.money(s.p));
    try std.testing.expectEqual(@as(c_int, 3), t.objects_in_use);
}

test "moveMoney: an object's list, a new object there held by the object's own holder" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    const cellar = t.addCellar(0, 430, s.b.building);
    try std.testing.expect(s.w.isWineCellar(cellar));
    try std.testing.expect(!s.w.isWineCellar(t.addGoods(1, 431, 420)));
    t.objects[1] = .{};
    const room: MoneyHolder = .{ .object = cellar };
    _ = t.addMoney(2, s.p, 500);
    try s.w.moveMoney(s.p, room, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 200), s.w.money(room));
    // not counted in the building's own list, which holds the room
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.b));
    const made = t.objects[1];
    try std.testing.expectEqual(@as(c_int, 430), made.held_by);
    try std.testing.expectEqual(@as(c_int, 420), made.belongs_to);
    try s.w.moveMoney(room, s.p, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 500), s.w.money(s.p));
    var ids: [4]i32 = undefined;
    try std.testing.expectEqual(@as(usize, 0), t.listIds(room, &ids).len);
}

test "moveMoney: refusals change nothing" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 50);
    _ = t.addMoney(1, s.p, 50);
    const before = t.objectsAndCountersBytes();
    // the sum covers it, the first object does not (gm_TakeObjekt)
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.p, s.b, Money.fromInt(51).?));
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.p, s.b, Money.fromInt(101).?));
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.b, s.p, Money.fromInt(0).?));
    // a payee without a currency object and no free record
    for (t.objects[2..]) |*o| o.proto = c.ob_EISEN;
    const full = t.objectsAndCountersBytes();
    try std.testing.expectError(error.ObjectsFull, s.w.moveMoney(s.p, s.b, Money.fromInt(10).?));
    try std.testing.expectEqualSlices(u8, &full, &t.objectsAndCountersBytes());
    for (t.objects[2..]) |*o| o.proto = 0;
    try std.testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
    const no_counters: World = .{
        .buildings = &t.buildings,
        .building_objects = &t.building_objects,
        .chars = &t.chars,
        .objects = &t.objects,
        .object_links = &t.object_links,
        .object_types = &t.object_types,
        .currency = TestWorld.currency,
    };
    try std.testing.expectError(error.ObjectsFull, no_counters.moveMoney(s.p, s.b, Money.fromInt(10).?));
    const no_currency: World = .{
        .buildings = &t.buildings,
        .building_objects = &t.building_objects,
        .chars = &t.chars,
    };
    try std.testing.expectError(error.NoCurrency, no_currency.moveMoney(null, s.p, Money.fromInt(10).?));
    try std.testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}
