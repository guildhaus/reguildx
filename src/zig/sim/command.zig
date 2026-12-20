//! The player's commands as inputs (include/pcmd.h): what a player wants, as one message (the system message
//! CMSYS_PLAYER_CMD, relayed unchanged by the server) that every machine applies (apply.zig) in the server's one
//! order of messages, from the message and its own state.
//!
//! The message's words (G17SYSMSG.arg): [0] the command's kind, [1] the issuer's network id, [2..] the
//! command's arguments, -1 for a setting that stays as it is. A message comes from another machine: decode checks
//! every word. A setting's value out of its range is taken to its nearest end (not refused), as since the first
//! version, so recorded games replay alike.

const std = @import("std");
const world = @import("world.zig");
const BuildingId = world.BuildingId;
const NetId = world.NetId;

/// The command kinds on the wire (include/pcmd.h lists them as PCMD_*).
pub const Kind = enum(i32) {
    labour = 1,
};

pub const arg_kind = 0;
pub const arg_issuer = 1;
/// the command's first argument
pub const arg_first = 2;
/// a requested setting that stays as it is
pub const keep: i32 = -1;

/// The personnel settings of a building, set in the personnel book (lcdom.c ai_PersonnelBook): the wage, in percent
/// of the job wages, and the working hours. Null: unchanged.
pub const Labour = struct {
    building: BuildingId,
    wage: ?u8 = null,
    hours: ?u3 = null,

    /// the wage slider's range (ai_PersonnelBook: d2_SetObjValue(wageSlider, 0x32, 0x96, ..))
    pub const wage_min: u8 = 50;
    pub const wage_max: u8 = 150;
    /// the working hours' list, five entries (the texts 0x1a2e .. 0x1a32)
    pub const hours_max: u3 = 4;

    /// A requested wage (below 0: unchanged) taken into its range.
    pub fn wageFrom(v: i32) ?u8 {
        if (v < 0) return null;
        return @intCast(std.math.clamp(v, wage_min, wage_max));
    }

    /// Requested working hours (below 0: unchanged) taken into their range.
    pub fn hoursFrom(v: i32) ?u3 {
        if (v < 0) return null;
        return @intCast(@min(v, hours_max));
    }
};

pub const Command = union(Kind) {
    labour: Labour,
};

/// A command with the player who issued it.
pub const Message = struct {
    issuer: NetId,
    command: Command,
};

/// The message's words, as sent (world.sendCommand); the rest are 0.
pub fn encode(m: Message) world.SendWords {
    var w = std.mem.zeroes(world.SendWords);
    w[arg_kind] = @backingInt(m.command);
    w[arg_issuer] = @bitCast(@backingInt(m.issuer));
    switch (m.command) {
        .labour => |l| {
            w[arg_first] = @backingInt(l.building);
            w[arg_first + 1] = if (l.wage) |v| v else keep;
            w[arg_first + 2] = if (l.hours) |v| v else keep;
        },
    }
    return w;
}

pub const DecodeError = error{
    /// fewer words than the command has
    Truncated,
    /// no such command kind
    UnknownCommand,
    /// a setting below 0 other than keep
    BadValue,
};

/// The message of the words (an arrived message's, world.messageWords), checked.
pub fn decode(w: []const i32) DecodeError!Message {
    if (w.len < arg_first) return error.Truncated;
    const issuer: NetId = @fromBackingInt(@intCast(@as(u32, @bitCast(w[arg_issuer]))));
    const kind = std.enums.fromInt(Kind, w[arg_kind]) orelse return error.UnknownCommand;
    const a = w[arg_first..];
    switch (kind) {
        .labour => {
            if (a.len < 3) return error.Truncated;
            return .{ .issuer = issuer, .command = .{ .labour = .{
                .building = @fromBackingInt(@intCast(a[0])),
                .wage = try setting(u8, a[1], Labour.wageFrom),
                .hours = try setting(u3, a[2], Labour.hoursFrom),
            } } };
        },
    }
}

/// a setting's word: keep is null, another value below 0 is refused, the rest taken into the range
fn setting(comptime T: type, v: i32, comptime from: fn (i32) ?T) DecodeError!?T {
    if (v == keep) return null;
    if (v < 0) return error.BadValue;
    return from(v);
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;

fn labour(building: i32, wage: ?u8, hours: ?u3) Message {
    return .{ .issuer = @fromBackingInt(@intCast(623)), .command = .{ .labour = .{ .building = @fromBackingInt(@intCast(building)), .wage = wage, .hours = hours } } };
}

test "encode: the wire layout" {
    const w = encode(labour(420, 120, null));
    try testing.expectEqualSlices(i32, &.{ 1, 623, 420, 120, -1, 0 }, w[0..6]);
    for (w[6..]) |x| try testing.expectEqual(@as(i32, 0), x);
    try testing.expectEqualSlices(i32, &.{ 1, 623, 7, -1, 4 }, encode(labour(7, null, 4))[0..5]);
}

test "encode and decode: a round trip" {
    const cases = [_]Message{ labour(420, 120, 3), labour(-5, null, null), labour(1, 50, 0), labour(2, 150, null) };
    for (cases) |m| try testing.expectEqualDeep(m, try decode(&encode(m)));
    // an issuer id above i32's range survives the sign
    var m = labour(1, 70, 1);
    m.issuer = @fromBackingInt(@intCast(0xffff_fff0));
    try testing.expectEqualDeep(m, try decode(&encode(m)));
}

test "decode: out-of-range settings are taken to their nearest end" {
    try testing.expectEqualDeep(labour(4, 150, 4), try decode(&.{ 1, 623, 4, 200, 9 }));
    try testing.expectEqualDeep(labour(4, 50, 0), try decode(&.{ 1, 623, 4, 10, 0 }));
    try testing.expectEqualDeep(labour(4, 150, null), try decode(&.{ 1, 623, 4, std.math.maxInt(i32), -1 }));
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

test "wageFrom, hoursFrom: the interface's values" {
    try testing.expectEqual(@as(?u8, null), Labour.wageFrom(keep));
    try testing.expectEqual(@as(?u8, 50), Labour.wageFrom(0));
    try testing.expectEqual(@as(?u8, 150), Labour.wageFrom(1000));
    try testing.expectEqual(@as(?u3, null), Labour.hoursFrom(-7));
    try testing.expectEqual(@as(?u3, 4), Labour.hoursFrom(9));
    try testing.expectEqual(@as(?u3, 2), Labour.hoursFrom(2));
}
