//! The player's commands as inputs: what a player wants, as one message that every machine applies (apply.zig) in
//! the server's one order of messages, from the message and its own state.
//!
//! A message comes from another machine: decode checks it. A setting out of its range is taken to its nearest end,
//! not refused, so that recorded games replay alike; a name that is no BuildingName is refused.
//!
//! Each command is a file of cmd/ with its fields, its wire format (arg_count, encode, decode), its rule (ApplyError,
//! Effect, apply) and its trace lines (writeRefused, writeApplied). A new command is a new file and a line in Kind
//! and Command.

const std = @import("std");
const world = @import("world.zig");
const wire = @import("wire.zig");
const NetId = world.NetId;

pub const Labour = @import("cmd/labour.zig");
pub const RenameBuilding = @import("cmd/rename_building.zig");
pub const ChooseCrest = @import("cmd/choose_crest.zig");
pub const BankFees = @import("cmd/bank_fees.zig");
pub const BankInterest = @import("cmd/bank_interest.zig");
pub const CartEscort = @import("cmd/cart_escort.zig");
pub const CartPatrolLevel = @import("cmd/cart_patrol_level.zig");
pub const CartPatrolOn = @import("cmd/cart_patrol_on.zig");
pub const GoodsReserve = @import("cmd/goods_reserve.zig");

/// The commands' numbers on the wire: never reuse or reorder one.
pub const Kind = enum(i32) {
    labour = 1,
    rename_building,
    choose_crest,
    bank_fees,
    bank_interest,
    cart_escort,
    cart_patrol_level,
    cart_patrol_on,
    goods_reserve,
};

pub const Command = union(Kind) {
    labour: Labour,
    rename_building: RenameBuilding,
    choose_crest: ChooseCrest,
    bank_fees: BankFees,
    bank_interest: BankInterest,
    cart_escort: CartEscort,
    cart_patrol_level: CartPatrolLevel,
    cart_patrol_on: CartPatrolOn,
    goods_reserve: GoodsReserve,
};

pub const Message = struct {
    issuer: NetId,
    command: Command,
};

pub const Words = wire.Words;
pub const DecodeError = wire.DecodeError;

// the words: [0] the kind, [1] the issuer, [2..] the command's arguments
const arg_kind = 0;
const arg_issuer = 1;
const arg_first = 2;

comptime {
    for (@typeInfo(Command).@"union".field_types) |T| {
        std.debug.assert(arg_first + T.arg_count <= @typeInfo(Words).array.len);
    }
}

pub fn encode(m: Message) Words {
    var w = std.mem.zeroes(Words);
    w[arg_kind] = @backingInt(m.command);
    w[arg_issuer] = @bitCast(@backingInt(m.issuer));
    switch (m.command) {
        inline else => |c| c.encode(w[arg_first..][0..@TypeOf(c).arg_count]),
    }
    return w;
}

pub fn decode(w: []const i32) DecodeError!Message {
    if (w.len < arg_first) return error.Truncated;
    const issuer: NetId = @fromBackingInt(@as(u32, @bitCast(w[arg_issuer])));
    const kind = std.enums.fromInt(Kind, w[arg_kind]) orelse return error.UnknownCommand;
    const a = w[arg_first..];
    switch (kind) {
        inline else => |k| {
            const T = @FieldType(Command, @tagName(k));
            if (a.len < T.arg_count) return error.Truncated;
            const c = try T.decode(a[0..T.arg_count]);
            return .{ .issuer = issuer, .command = @unionInit(Command, @tagName(k), c) };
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

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;

test {
    _ = Labour;
    _ = RenameBuilding;
    _ = ChooseCrest;
    _ = BankFees;
    _ = BankInterest;
    _ = CartEscort;
    _ = CartPatrolLevel;
    _ = CartPatrolOn;
    _ = GoodsReserve;
}

test "decode: refuses an unknown command and a message without its header" {
    try testing.expectError(error.UnknownCommand, decode(&.{ 0, 623, 4, 100, 2 }));
    try testing.expectError(error.UnknownCommand, decode(&.{ 99, 623, 4, 100, 2 }));
    try testing.expectError(error.UnknownCommand, decode(&.{ -1, 623, 4, 100, 2 }));
    try testing.expectError(error.Truncated, decode(&.{1}));
    try testing.expectError(error.Truncated, decode(&.{}));
}

test "header: the kind and issuer as sent" {
    try testing.expectEqual(Header{ .kind = 99, .issuer = 623 }, header(&.{ 99, 623, 4 }));
    try testing.expectEqual(Header{ .kind = 1, .issuer = 0xffff_fff0 }, header(&.{ 1, -16 }));
    try testing.expectEqual(Header{ .kind = 1, .issuer = 0 }, header(&.{1}));
    try testing.expectEqual(Header{ .kind = 0, .issuer = 0 }, header(&.{}));
}
