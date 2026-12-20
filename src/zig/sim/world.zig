//! The game state as the sim sees it: the only Zig module that knows the C layouts (src/zig/sim/game_c.h,
//! translated by the build). A World holds slices of the game's arrays (in the game the C globals, in tests
//! arrays of their own) and hands out typed lookups; the rest of the sim names things by the ids below, not by
//! C integers.

const std = @import("std");
const builtin = @import("builtin");
const c = @import("game_c");

/// A building's id (AIBLD.id): what messages and orders name a building by.
pub const BuildingId = enum(i32) { _ };
/// A character's network id (AICHAR.netId): the same on every machine; a player command names its issuer by it.
pub const NetId = enum(u32) { _ };

/// A building record (ai_lpBuildings[i]). For now the C record itself.
pub const Building = c.AIBLD;
/// A character record (ai_Chars[i]). For now the C record itself.
pub const Char = c.AICHAR;

/// ai_lpBuildings' entries.
pub const max_buildings = 0x100;
/// ai_Chars' entries.
pub const max_chars = 0x300;
/// AICHAR.id of a free character slot.
const free_char: u16 = 0xffff;

comptime {
    // the game's layouts (the C half asserts the same sizes); the tests compare more against the C compiler
    if (builtin.cpu.arch == .x86) {
        std.debug.assert(@sizeOf(c.AIBLD) == 0xa9);
        std.debug.assert(@sizeOf(c.AICHAR) == 0x21c);
        std.debug.assert(@sizeOf(c.AIOBJ) == 0x43);
    }
}

pub const World = struct {
    /// the building records, used or not (empty before a game)
    buildings: []Building,
    /// the character records, used or not
    chars: []Char,

    /// The game's state: ai_lpBuildings (null before a game: no buildings) and ai_Chars.
    pub fn game() World {
        return .{
            .buildings = if (c.ai_lpBuildings == null) &.{} else c.ai_lpBuildings[0..max_buildings],
            .chars = &c.ai_Chars,
        };
    }

    /// The used building with the id, the first by index (gm_FindBuildingById: a record is used when its type is
    /// not 0).
    pub fn building(w: World, id: BuildingId) ?*Building {
        for (w.buildings) |*b| {
            if (b.type != 0 and b.id == @intFromEnum(id)) return b;
        }
        return null;
    }

    /// The human player (AICHAR_PLAYER or AICHAR_NETPLAYER) with the network id, the first by index (pcmd.c's
    /// pcmd_Player).
    pub fn player(w: World, net_id: NetId) ?*Char {
        for (w.chars) |*ch| {
            if (ch.id != free_char and ch.netId == @intFromEnum(net_id) and isHuman(ch.kind)) return ch;
        }
        return null;
    }
};

/// AICHAR_IS_HUMAN
fn isHuman(kind: u8) bool {
    return kind == c.AICHAR_PLAYER or kind == c.AICHAR_NETPLAYER;
}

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
    const records = .{ .{ "AIBLD", c.AIBLD }, .{ "AICHAR", c.AICHAR }, .{ "AIOBJ", c.AIOBJ } };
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

test "game: ai_Chars, and no buildings before a game" {
    const w = World.game();
    try std.testing.expectEqual(@as(usize, 0), w.buildings.len);
    try std.testing.expectEqual(@as([*]Char, &c.ai_Chars), w.chars.ptr);
    try std.testing.expectEqual(@as(usize, max_chars), w.chars.len);
}

test "building: the first used record with the id" {
    var blds = [_]Building{ .{}, .{}, .{}, .{} };
    blds[0] = .{ .@"type" = 0, .id = 7 }; // free: skipped even with the id
    blds[1] = .{ .@"type" = 3, .id = 5 };
    blds[2] = .{ .@"type" = 4, .id = 7 };
    blds[3] = .{ .@"type" = 5, .id = 7 };
    const w: World = .{ .buildings = &blds, .chars = &.{} };
    try std.testing.expectEqual(&blds[2], w.building(@enumFromInt(7)).?);
    try std.testing.expectEqual(&blds[1], w.building(@enumFromInt(5)).?);
    try std.testing.expectEqual(null, w.building(@enumFromInt(9)));
    try std.testing.expectEqual(null, (World{ .buildings = &.{}, .chars = &.{} }).building(@enumFromInt(5)));
}

test "player: the first used human with the network id" {
    var chars = [_]Char{ .{}, .{}, .{}, .{} };
    chars[0] = .{ .id = free_char, .kind = c.AICHAR_PLAYER, .netId = 3 }; // free slot
    chars[1] = .{ .id = 1, .kind = c.AICHAR_CHILD, .netId = 3 }; // not human
    chars[2] = .{ .id = 2, .kind = c.AICHAR_NETPLAYER, .netId = 3 };
    chars[3] = .{ .id = 3, .kind = c.AICHAR_PLAYER, .netId = 4 };
    const w: World = .{ .buildings = &.{}, .chars = &chars };
    try std.testing.expectEqual(&chars[2], w.player(@enumFromInt(3)).?);
    try std.testing.expectEqual(&chars[3], w.player(@enumFromInt(4)).?);
    try std.testing.expectEqual(null, w.player(@enumFromInt(5)));
}
