//! The money lender's fees window's command: a bank's money messenger fee and exchange fee. Only for a bank
//! (World.isBank) the issuing player owns (Building.isOwnedBy), as only its owner opens the window
//! (lc.c ai_MoneyLenderContact).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const BankFees = @This();

building: world.BuildingId,
messenger_fee: world.BankFee,
exchange_fee: world.BankFee,

// ---- the wire: [0] the building, [1] the messenger fee, [2] the exchange fee ----------------------------------

pub const arg_count = 3;

pub fn encode(f: BankFees, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = f.messenger_fee.percent;
    args[2] = f.exchange_fee.percent;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!BankFees {
    return .{
        .building = @fromBackingInt(args[0]),
        .messenger_fee = world.BankFee.clamp(args[1]),
        .exchange_fee = world.BankFee.clamp(args[2]),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NotBank };

pub const Effect = struct {
    building: world.Building,
    messenger_fee: i32,
    exchange_fee: i32,
};

pub fn apply(f: BankFees, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.isBank(b)) return error.NotBank;
    const effect: Effect = .{ .building = b, .messenger_fee = b.messengerFee(), .exchange_fee = b.exchangeFee() };
    b.setMessengerFee(f.messenger_fee);
    b.setExchangeFee(f.exchange_fee);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: BankFees, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: bank fees by {d} building {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.building), @errorName(err) });
}

pub fn writeApplied(_: BankFees, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const owner = @backingInt(b.owner() orelse world.CharId.none);
    const unchanged = if (e.messenger_fee == b.messengerFee() and e.exchange_fee == b.exchangeFee()) " (unchanged)" else "";
    try out.print("pcmd: bank fees by {d} building {d} (owner {d}): messenger fee {d} -> {d}, exchange fee {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(b.id()), owner, e.messenger_fee, b.messengerFee(), e.exchange_fee, b.exchangeFee(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.bank_fees);
const min = world.BankFee.min.percent;
const max = world.BankFee.max.percent;

fn fees(building: i32, messenger: i32, exchange: i32) command.Command {
    return .{ .bank_fees = .{
        .building = @fromBackingInt(building),
        .messenger_fee = world.BankFee.clamp(messenger),
        .exchange_fee = world.BankFee.clamp(exchange),
    } };
}

fn message(building: i32, messenger: i32, exchange: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = fees(building, messenger, exchange) };
}

test "encode: the wire layout" {
    const w = command.encode(message(440, min, max));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 440, min, max }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(440, min, max), message(-5, max, min), message(1, min + 1, max - 1) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: out-of-range fees are taken to their nearest end" {
    try testing.expectEqualDeep(message(4, min, max), try command.decode(&.{ kind, 623, 4, min - 1, max + 1 }));
    try testing.expectEqualDeep(message(4, min, max), try command.decode(&.{ kind, 623, 4, -1, std.math.maxInt(i32) }));
    try testing.expectEqualDeep(message(4, min, min), try command.decode(&.{ kind, 623, 4, std.math.minInt(i32), 0 }));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 4, min }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, and bank 440 of player 624 (character 2)
fn bankWorld(t: *world.TestWorld) struct { w: world.World, bank: world.Building } {
    _ = sim_apply.testWorld(t);
    const bank = t.addBank(3, 440, @fromBackingInt(@intCast(2)), min, min);
    return .{ .w = t.world(), .bank = bank };
}

test "apply: sets both fees" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, fees(440, max, min + 1));
    try testing.expectEqual(@as(i32, min), e.bank_fees.messenger_fee);
    try testing.expectEqual(@as(i32, min), e.bank_fees.exchange_fee);
    try testing.expectEqual(@as(i32, max), s.bank.messengerFee());
    try testing.expectEqual(@as(i32, min + 1), s.bank.exchangeFee());
    // set, not added: the same fees again stay
    _ = try sim_apply.apply(&s.w, p624, fees(440, max, min + 1));
    try testing.expectEqual(@as(i32, max), s.bank.messengerFee());
    try testing.expectEqual(@as(i32, min + 1), s.bank.exchangeFee());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), fees(440, max, max)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, fees(999, max, max)));
    // another player's bank, the own building that is no bank
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, fees(440, max, max)));
    try testing.expectError(error.NotBank, sim_apply.apply(&s.w, p624, fees(428, max, max)));
    try testing.expectEqual(@as(i32, min), s.bank.messengerFee());
    try testing.expectEqual(@as(i32, min), s.bank.exchangeFee());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = fees(440, max, min).bank_fees;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: bank fees by 624 building 440 (owner 2): messenger fee {d} -> {d}, exchange fee {d} -> {d}", .{ min, max, min, min }), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: bank fees by 623 building 440 refused: NotOwner", out.buffered());
}
