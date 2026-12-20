//! The game state as the sim sees it: the only Zig module that knows the C layouts (src/zig/sim/game_c.h,
//! translated by the build). A World holds slices of the game's arrays (in the game the C globals, in tests
//! arrays of their own) and hands out handles to records with typed accessors; the rest of the sim names things
//! by the ids below and goes through the handles, not through C records or C integers.
//!
//! Besides the state, the few pieces of C the sim's boundary (sim_c.zig) needs: the player command's message
//! (Message, send) and the local player.

const std = @import("std");
const builtin = @import("builtin");
const c = @import("game_c");

/// A building's id (AIBLD.id): what messages and orders name a building by.
pub const BuildingId = enum(i32) { _ };
/// A character's network id (AICHAR.netId): the same on every machine; a player command names its issuer by it.
pub const NetId = enum(u32) { _ };
/// A building's type (AIBLD.type, an index into ai_BTypesPtr): the gb_* defines of ai_types.h, one per record of
/// Data/A_Geb.dat. gb_NULL (0, a free record) is no type. The C names are cName's, checked against C by a test.
pub const BuildingType = enum(u8) {
    // 1 .. 87 in order, as the gb_* defines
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

    /// The type's gb_* define.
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
/// A character's index in ai_Chars (AICHAR.id, the same number): what AIBLD.owner names the owner by.
pub const CharId = enum(u16) { _ };

/// ai_lpBuildings' entries.
pub const max_buildings = c.AI_MAX_BUILDINGS;
/// ai_Chars' entries.
pub const max_chars = c.AI_MAX_CHARS;
/// AICHAR.id of a free character slot; AIBLD.owner of a building without owner.
const no_char = std.math.maxInt(u16);

comptime {
    // the game's layouts (the C half asserts the same sizes); the tests compare more against the C compiler
    if (builtin.cpu.arch == .x86) {
        std.debug.assert(@sizeOf(c.AIBLD) == 0xa9);
        std.debug.assert(@sizeOf(c.AICHAR) == 0x21c);
        std.debug.assert(@sizeOf(c.AIOBJ) == 0x43);
        std.debug.assert(@sizeOf(c.G17SYSMSG) == 0x81);
    }
}

/// A used building record (ai_lpBuildings[i]).
pub const Building = struct {
    raw: *c.AIBLD,

    pub fn id(b: Building) BuildingId {
        return @fromBackingInt(@intCast(b.raw.id));
    }

    /// The building's type, null: a value that is no type (as stored: a save game or message may hold any value).
    pub fn buildingType(b: Building) ?BuildingType {
        return std.enums.fromInt(BuildingType, b.raw.type);
    }

    /// The owning character, null: none.
    pub fn owner(b: Building) ?CharId {
        return if (b.raw.owner == no_char) null else @fromBackingInt(@intCast(b.raw.owner));
    }

    /// Whether the player owns the building (AIBLD.owner == AICHAR.id, as the game tests "the player's own building":
    /// bld->owner == ai_PlayerId, gm_PermissionBits' owner case).
    pub fn isOwnedBy(b: Building, p: Player) bool {
        return b.owner() == p.id();
    }

    /// The wage, in percent of the job wages (AIBLD.wageRate). As stored: a save game may hold any value.
    pub fn wageRate(b: Building) i32 {
        return b.raw.wageRate;
    }

    pub fn setWageRate(b: Building, v: u8) void {
        b.raw.wageRate = v;
    }

    /// The working hours, an index into the personnel book's list (AIBLD.workRate). As stored.
    pub fn workRate(b: Building) i32 {
        return b.raw.workRate;
    }

    pub fn setWorkRate(b: Building, v: u3) void {
        b.raw.workRate = v;
    }
};

/// A human player's character record (ai_Chars[i], AICHAR_PLAYER or AICHAR_NETPLAYER).
pub const Player = struct {
    raw: *c.AICHAR,

    pub fn id(p: Player) CharId {
        return @fromBackingInt(@intCast(p.raw.id));
    }

    pub fn netId(p: Player) NetId {
        return @fromBackingInt(@intCast(p.raw.netId));
    }
};

pub const World = struct {
    /// the building records, used or not (empty before a game); other files use the lookups
    buildings: []c.AIBLD,
    /// the character records, used or not
    chars: []c.AICHAR,

    /// The game's state: ai_lpBuildings (null before a game: no buildings) and ai_Chars.
    pub fn game() World {
        return .{
            .buildings = if (c.ai_lpBuildings == null) &.{} else c.ai_lpBuildings[0..max_buildings],
            .chars = &c.ai_Chars,
        };
    }

    /// The used building with the id, the first by index (gm_FindBuildingById: a record is used when its type is
    /// not 0).
    pub fn building(w: World, id: BuildingId) ?Building {
        for (w.buildings) |*b| {
            if (b.type != 0 and b.id == @backingInt(id)) return .{ .raw = b };
        }
        return null;
    }

    /// The human player with the network id, the first by index.
    pub fn player(w: World, net_id: NetId) ?Player {
        for (w.chars) |*ch| {
            if (ch.id != no_char and ch.netId == @backingInt(net_id) and isHuman(ch.kind)) return .{ .raw = ch };
        }
        return null;
    }
};

/// AICHAR_IS_HUMAN
fn isHuman(kind: u8) bool {
    return kind == c.AICHAR_PLAYER or kind == c.AICHAR_NETPLAYER;
}

// ---- the C boundary's pieces (sim_c.zig) --------------------------------------------------------------------

/// A building record as the C half passes it.
pub const CBuilding = c.AIBLD;
/// A system message as the C half passes it (G17MSG.sys).
pub const CSysMessage = c.G17SYSMSG;

/// This machine's player (ai_PlayerId), null before a game. Local: never read by a command's effect.
pub fn localPlayer() ?Player {
    if (c.ai_PlayerId == no_char) return null;
    return .{ .raw = &c.ai_Chars[c.ai_PlayerId] };
}

/// The words of a player command's message, what cm_SendExSysMessage sends of a system message (0x1f words).
pub const SendWords = [0x1f]i32;

/// Sends a player command (the system message CMSYS_PLAYER_CMD with the words); the send slot.
pub fn sendCommand(words: *const SendWords) i32 {
    var copy = words.*;
    return c.cm_SendExSysMessage(c.CMSYS_PLAYER_CMD, &copy);
}

/// The words of an arrived system message (G17SYSMSG.arg, unaligned in the message).
pub fn messageWords(m: *const CSysMessage) [32]i32 {
    var out: [32]i32 = undefined;
    for (&out, m.arg) |*o, a| o.* = a;
    return out;
}

/// The slot states the handler of a player command returns (cm_GetSlotState).
pub const slot_done: c_int = c.CM_SLOT_DONE;
pub const slot_refused: c_int = c.CM_SLOT_REFUSED;

// ---- test worlds --------------------------------------------------------------------------------------------

/// A small World of its own for tests (apply.zig's): records set up by value, no C types outside this file.
pub const TestWorld = struct {
    buildings: [4]c.AIBLD = @splat(.{}),
    chars: [4]c.AICHAR = @splat(.{ .id = no_char }),

    pub fn world(t: *TestWorld) World {
        return .{ .buildings = &t.buildings, .chars = &t.chars };
    }

    /// Record i as a used building of type 4.
    pub fn addBuilding(t: *TestWorld, i: usize, id: i32, owner: ?CharId, wage: i32, hours: i32) Building {
        t.buildings[i] = .{
            .type = 4,
            .id = id,
            .owner = if (owner) |o| @backingInt(o) else no_char,
            .wageRate = wage,
            .workRate = hours,
        };
        return .{ .raw = &t.buildings[i] };
    }

    /// Record i as a human player (its CharId is i).
    pub fn addPlayer(t: *TestWorld, i: u16, net_id: u32) Player {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_NETPLAYER, .netId = net_id };
        return .{ .raw = &t.chars[i] };
    }
};

// ---- tests ----------------------------------------------------------------------------------------------------

/// src/zig/sim/world_test.c: a size ("AIBLD") or a field's offset ("AIBLD.id") as the C compiler has it
const LayoutEntry = extern struct { name: [*:0]const u8, value: c_uint };
extern const sim_layout: LayoutEntry;
extern const sim_layout_count: c_uint;

/// T's field `name`'s offset, null when T has no such field
fn fieldOffset(comptime T: type, name: []const u8) ?usize {
    inline for (@typeInfo(T).@"struct".field_names) |f| {
        if (std.mem.eql(u8, f, name)) return @offsetOf(T, f);
    }
    return null;
}

test "the records' sizes and field offsets are the C compiler's" {
    const entries = @as([*]const LayoutEntry, @ptrCast(&sim_layout))[0..sim_layout_count];
    const records = .{ .{ "AIBLD", c.AIBLD }, .{ "AICHAR", c.AICHAR }, .{ "AIOBJ", c.AIOBJ }, .{ "G17SYSMSG", c.G17SYSMSG } };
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

test "game: ai_Chars, and no buildings before a game" {
    const w = World.game();
    try std.testing.expectEqual(@as(usize, 0), w.buildings.len);
    try std.testing.expectEqual(@as([*]c.AICHAR, &c.ai_Chars), w.chars.ptr);
    try std.testing.expectEqual(@as(usize, max_chars), w.chars.len);
}

test "building: the first used record with the id" {
    var blds = [_]c.AIBLD{ .{}, .{}, .{}, .{} };
    blds[0] = .{ .type = 0, .id = 7 }; // free: skipped even with the id
    blds[1] = .{ .type = 3, .id = 5 };
    blds[2] = .{ .type = 4, .id = 7 };
    blds[3] = .{ .type = 5, .id = 7 };
    const w: World = .{ .buildings = &blds, .chars = &.{} };
    try std.testing.expectEqual(&blds[2], w.building(@fromBackingInt(@intCast(7))).?.raw);
    try std.testing.expectEqual(&blds[1], w.building(@fromBackingInt(@intCast(5))).?.raw);
    try std.testing.expectEqual(null, w.building(@fromBackingInt(@intCast(9))));
    try std.testing.expectEqual(null, (World{ .buildings = &.{}, .chars = &.{} }).building(@fromBackingInt(@intCast(5))));
}

test "player: the first used human with the network id" {
    var chars = [_]c.AICHAR{ .{}, .{}, .{}, .{} };
    chars[0] = .{ .id = no_char, .kind = c.AICHAR_PLAYER, .netId = 3 }; // free slot
    chars[1] = .{ .id = 1, .kind = c.AICHAR_CHILD, .netId = 3 }; // not human
    chars[2] = .{ .id = 2, .kind = c.AICHAR_NETPLAYER, .netId = 3 };
    chars[3] = .{ .id = 3, .kind = c.AICHAR_PLAYER, .netId = 4 };
    const w: World = .{ .buildings = &.{}, .chars = &chars };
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
    b.setWageRate(120);
    b.setWorkRate(4);
    try std.testing.expectEqual(@as(i32, 120), b.wageRate());
    try std.testing.expectEqual(@as(i32, 4), b.workRate());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(@intCast(77))), p.netId());
}

test "messageWords: the unaligned words of a system message" {
    var m: CSysMessage = .{ .kind = 0x41 };
    m.arg[0] = 1;
    m.arg[31] = -1;
    const w = messageWords(&m);
    try std.testing.expectEqual(@as(i32, 1), w[0]);
    try std.testing.expectEqual(@as(i32, -1), w[31]);
}
