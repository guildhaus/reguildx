//! The money lender's credit release window's command: a bank's interest rate. Only for a bank (World.isBank) the
//! issuing player owns (Building.isOwnedBy), as only its owner opens the window (lc.c ai_MoneyLenderContact,
//! ai_CreditGiverWindow).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const BankInterest = @This();

building: world.BuildingId,
interest: world.BankInterest,

// ---- the wire: [0] the building, [1] the interest -------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: BankInterest, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = f.interest.percent;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!BankInterest {
    return .{ .building = @fromBackingInt(args[0]), .interest = world.BankInterest.clamp(args[1]) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NotBank };

pub const Effect = struct {
    building: world.Building,
    interest: i32,
};

pub fn apply(f: BankInterest, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.isBank(b)) return error.NotBank;
    const effect: Effect = .{ .building = b, .interest = b.interest() };
    b.setInterest(f.interest);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: BankInterest, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: bank interest by {d} building {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.building), @errorName(err) });
}

pub fn writeApplied(_: BankInterest, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const owner = @backingInt(b.owner() orelse world.CharId.none);
    const unchanged = if (e.interest == b.interest()) " (unchanged)" else "";
    try out.print("pcmd: bank interest by {d} building {d} (owner {d}): interest {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(b.id()), owner, e.interest, b.interest(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.bank_interest);
const min = world.BankInterest.min.percent;
const max = world.BankInterest.max.percent;

fn rate(building: i32, interest: i32) command.Command {
    return .{ .bank_interest = .{ .building = @fromBackingInt(building), .interest = world.BankInterest.clamp(interest) } };
}

fn message(building: i32, interest: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = rate(building, interest) };
}

test "encode: the wire layout" {
    const w = command.encode(message(440, max));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 440, max }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(440, min), message(-5, max), message(1, min + 1) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: an out-of-range interest is taken to its nearest end" {
    try testing.expectEqualDeep(message(4, min), try command.decode(&.{ kind, 623, 4, min - 1 }));
    try testing.expectEqualDeep(message(4, max), try command.decode(&.{ kind, 623, 4, max + 1 }));
    try testing.expectEqualDeep(message(4, min), try command.decode(&.{ kind, 623, 4, std.math.minInt(i32) }));
    try testing.expectEqualDeep(message(4, max), try command.decode(&.{ kind, 623, 4, std.math.maxInt(i32) }));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 4 }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, and bank 440 of player 624 (character 2) at the lowest interest
fn bankWorld(t: *world.TestWorld) struct { w: world.World, bank: world.Building } {
    _ = sim_apply.testWorld(t);
    const bank = t.addBank(3, 440, @fromBackingInt(@intCast(2)), world.BankFee.min.percent, world.BankFee.min.percent);
    bank.setInterest(world.BankInterest.min);
    return .{ .w = t.world(), .bank = bank };
}

test "apply: sets the interest" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, rate(440, max));
    try testing.expectEqual(@as(i32, min), e.bank_interest.interest);
    try testing.expectEqual(@as(i32, max), s.bank.interest());
    // set, not added: the same interest again stays
    _ = try sim_apply.apply(&s.w, p624, rate(440, max));
    try testing.expectEqual(@as(i32, max), s.bank.interest());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), rate(440, max)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, rate(999, max)));
    // another player's bank, the own building that is no bank
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, rate(440, max)));
    try testing.expectError(error.NotBank, sim_apply.apply(&s.w, p624, rate(428, max)));
    try testing.expectEqual(@as(i32, min), s.bank.interest());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = rate(440, max).bank_interest;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: bank interest by 624 building 440 (owner 2): interest {d} -> {d}", .{ min, max }), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: bank interest by 623 building 440 refused: NotOwner", out.buffered());
}
