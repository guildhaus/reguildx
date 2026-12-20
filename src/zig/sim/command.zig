//! The player's commands as inputs: what a player wants, as one message that every machine applies (apply.zig) in
//! the server's one order of messages, from the message and its own state.
//!
//! A message comes from another machine: decode checks it. A setting out of its range is taken to its nearest end,
//! not refused, so that recorded games replay alike; a name that is no BuildingName is refused.

const std = @import("std");
const world = @import("world.zig");
const BuildingId = world.BuildingId;
const NetId = world.NetId;
const Wage = world.Wage;
const Treatment = world.Treatment;
const BuildingName = world.BuildingName;

pub const Kind = enum(i32) {
    labour = 1,
    rename_building,
};

/// A building's personnel settings. Null: unchanged.
pub const Labour = struct {
    building: BuildingId,
    wage: ?Wage = null,
    treatment: ?Treatment = null,
};

pub const RenameBuilding = struct {
    building: BuildingId,
    name: BuildingName,
};

pub const Command = union(Kind) {
    labour: Labour,
    rename_building: RenameBuilding,
};

pub const Message = struct {
    issuer: NetId,
    command: Command,
};

/// A message as it is sent.
pub const Words = [31]i32;

// the words: [0] the kind, [1] the issuer, [2..] the command's arguments, keep for a setting that stays as it is
const arg_kind = 0;
const arg_issuer = 1;
const arg_first = 2;
const keep: i32 = -1;
// a name: its bytes 4 to a word, the first in the low byte, then 0 up to the words' end; room for the terminating 0
const name_words = (BuildingName.max_len + 1 + 3) / 4;

comptime {
    std.debug.assert(arg_first + 1 + name_words <= @typeInfo(Words).array.len);
}

pub fn encode(m: Message) Words {
    var w = std.mem.zeroes(Words);
    w[arg_kind] = @backingInt(m.command);
    w[arg_issuer] = @bitCast(@backingInt(m.issuer));
    switch (m.command) {
        .labour => |l| {
            w[arg_first] = @backingInt(l.building);
            w[arg_first + 1] = if (l.wage) |v| v.percent else keep;
            w[arg_first + 2] = if (l.treatment) |v| @backingInt(v) else keep;
        },
        .rename_building => |r| {
            w[arg_first] = @backingInt(r.building);
            var bytes: [name_words * 4]u8 = @splat(0);
            @memcpy(bytes[0..r.name.len], r.name.slice());
            for (w[arg_first + 1 ..][0..name_words], 0..) |*x, i| {
                x.* = std.mem.readInt(i32, bytes[i * 4 ..][0..4], .little);
            }
        },
    }
    return w;
}

pub const DecodeError = error{
    /// fewer words than the command has
    Truncated,
    UnknownCommand,
    /// a setting below 0 other than unchanged
    BadValue,
    /// a name too long, without its terminating 0, with a byte not allowed, or not 0 after its end
    BadName,
};

pub fn decode(w: []const i32) DecodeError!Message {
    if (w.len < arg_first) return error.Truncated;
    const issuer: NetId = @fromBackingInt(@as(u32, @bitCast(w[arg_issuer])));
    const kind = std.enums.fromInt(Kind, w[arg_kind]) orelse return error.UnknownCommand;
    const a = w[arg_first..];
    switch (kind) {
        .labour => {
            if (a.len < 3) return error.Truncated;
            return .{ .issuer = issuer, .command = .{ .labour = .{
                .building = @fromBackingInt(a[0]),
                .wage = try setting(Wage, a[1]),
                .treatment = try setting(Treatment, a[2]),
            } } };
        },
        .rename_building => {
            if (a.len < 1 + name_words) return error.Truncated;
            return .{ .issuer = issuer, .command = .{ .rename_building = .{
                .building = @fromBackingInt(a[0]),
                .name = try nameOf(a[1..][0..name_words]),
            } } };
        },
    }
}

/// A message's kind and issuer as sent, unchecked: for the trace of a refused message.
pub const Header = struct { kind: i32, issuer: u32 };

/// Missing words are 0.
pub fn header(w: []const i32) Header {
    return .{
        .kind = if (w.len > arg_kind) w[arg_kind] else 0,
        .issuer = if (w.len > arg_issuer) @bitCast(w[arg_issuer]) else 0,
    };
}

// keep is null, another value below 0 refused, the rest taken into the range
fn setting(comptime T: type, v: i32) DecodeError!?T {
    if (v == keep) return null;
    if (v < 0) return error.BadValue;
    return T.clamp(v);
}

fn nameOf(words: *const [name_words]i32) DecodeError!BuildingName {
    var bytes: [name_words * 4]u8 = undefined;
    for (words, 0..) |x, i| std.mem.writeInt(i32, bytes[i * 4 ..][0..4], x, .little);
    const len = std.mem.indexOfScalar(u8, &bytes, 0) orelse return error.BadName;
    for (bytes[len..]) |b| if (b != 0) return error.BadName;
    return BuildingName.fromBytes(bytes[0..len]) orelse error.BadName;
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;

fn labour(building: i32, wage: ?i32, treatment: ?Treatment) Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = .{ .labour = .{
        .building = @fromBackingInt(building),
        .wage = if (wage) |v| Wage.fromInt(v).? else null,
        .treatment = treatment,
    } } };
}

test "encode: the wire layout" {
    const w = encode(labour(420, 120, null));
    try testing.expectEqualSlices(i32, &.{ 1, 623, 420, 120, -1, 0 }, w[0..6]);
    for (w[6..]) |x| try testing.expectEqual(@as(i32, 0), x);
    try testing.expectEqualSlices(i32, &.{ 1, 623, 7, -1, 4 }, encode(labour(7, null, .inhuman))[0..5]);
    try testing.expectEqualSlices(i32, &.{ 1, 623, 7, 50, 0 }, encode(labour(7, 50, .very_lax))[0..5]);
}

test "encode and decode: a round trip" {
    const cases = [_]Message{ labour(420, 120, .strict), labour(-5, null, null), labour(1, 50, .very_lax), labour(2, 150, null) };
    for (cases) |m| try testing.expectEqualDeep(m, try decode(&encode(m)));
    // an issuer id above i32's range survives the sign
    var m = labour(1, 70, .lax);
    m.issuer = @fromBackingInt(@as(u32, 0xffff_fff0));
    try testing.expectEqualDeep(m, try decode(&encode(m)));
}

test "decode: out-of-range settings are taken to their nearest end" {
    try testing.expectEqualDeep(labour(4, 150, .inhuman), try decode(&.{ 1, 623, 4, 200, 9 }));
    try testing.expectEqualDeep(labour(4, 50, .very_lax), try decode(&.{ 1, 623, 4, 10, 0 }));
    try testing.expectEqualDeep(labour(4, 50, .normal), try decode(&.{ 1, 623, 4, 0, 2 }));
    try testing.expectEqualDeep(labour(4, 150, null), try decode(&.{ 1, 623, 4, std.math.maxInt(i32), -1 }));
    try testing.expectEqualDeep(labour(4, null, .inhuman), try decode(&.{ 1, 623, 4, -1, std.math.maxInt(i32) }));
}

test "decode: refuses garbage" {
    try testing.expectError(error.UnknownCommand, decode(&.{ 0, 623, 4, 100, 2 }));
    try testing.expectError(error.UnknownCommand, decode(&.{ 99, 623, 4, 100, 2 }));
    try testing.expectError(error.UnknownCommand, decode(&.{ -1, 623, 4, 100, 2 }));
    try testing.expectError(error.Truncated, decode(&.{1}));
    try testing.expectError(error.Truncated, decode(&.{ 1, 623, 4, 100 }));
    try testing.expectError(error.BadValue, decode(&.{ 1, 623, 4, -2, 2 }));
    try testing.expectError(error.BadValue, decode(&.{ 1, 623, 4, 100, std.math.minInt(i32) }));
}

test "header: the kind and issuer as sent" {
    try testing.expectEqual(Header{ .kind = 99, .issuer = 623 }, header(&.{ 99, 623, 4 }));
    try testing.expectEqual(Header{ .kind = 1, .issuer = 0xffff_fff0 }, header(&.{ 1, -16 }));
    try testing.expectEqual(Header{ .kind = 1, .issuer = 0 }, header(&.{1}));
    try testing.expectEqual(Header{ .kind = 0, .issuer = 0 }, header(&.{}));
}

fn rename(building: i32, name: []const u8) Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = .{ .rename_building = .{
        .building = @fromBackingInt(building),
        .name = BuildingName.fromBytes(name).?,
    } } };
}

test "encode: a name's wire layout" {
    const w = encode(rename(420, "Haus M\xfcller"));
    try testing.expectEqualSlices(i32, &.{ 2, 623, 420, 0x73756148, 0x6cfc4d20, 0x0072656c, 0, 0 }, w[0..8]);
    for (w[8..]) |x| try testing.expectEqual(@as(i32, 0), x);
    // 16 bytes: the terminating 0 in the fifth word
    const full = encode(rename(7, "\xff\xff\xff\xffbbbbccccdddd"));
    try testing.expectEqualSlices(i32, &.{ -1, 0x62626262, 0x63636363, 0x64646464, 0 }, full[3..8]);
}

test "encode and decode a rename: a round trip" {
    const names = [_][]const u8{ "", "x", "Haus M\xfcller", "Gro\xdfe \xc4cker \x80", "abcdefghijklmnop", " a \"b\" ~" };
    for (names) |n| try testing.expectEqualDeep(rename(420, n), try decode(&encode(rename(420, n))));
    try testing.expectEqualDeep(rename(-5, "\xa0\xff"), try decode(&encode(rename(-5, "\xa0\xff"))));
}

test "decode: refuses a bad name" {
    const ok = encode(rename(4, "Haus"));
    // too short for the name's words
    try testing.expectError(error.Truncated, decode(ok[0..7]));
    _ = try decode(ok[0..8]);
    // no terminating 0 in the 20 bytes
    var w = ok;
    for (w[3..8]) |*x| x.* = 0x41414141;
    try testing.expectError(error.BadName, decode(&w));
    // 17 bytes and the terminating 0; 16
    w[7] = 0x41;
    try testing.expectError(error.BadName, decode(&w));
    w[7] = 0;
    try testing.expectEqual(@as(usize, 16), (try decode(&w)).command.rename_building.name.len);
    // a byte after the end
    w = ok;
    w[5] = 0x100;
    try testing.expectError(error.BadName, decode(&w));
    w = ok;
    w[7] = std.math.minInt(i32);
    try testing.expectError(error.BadName, decode(&w));
    // control characters
    for ([_]i32{ 0x7375610a, 0x7375617f, 0x73756101, 0x0975611f }) |first| {
        w = ok;
        w[3] = first;
        try testing.expectError(error.BadName, decode(&w));
    }
}
