//! The money lender's credit release window's money slider: the money a bank holds to lend. The difference to the
//! bank's money moves between its owner and the bank (World.moveMoney), as lc.c ai_CreditReleaseWindow sent it
//! (cm_SendMoveGoods); an unchanged stock moves nothing. Only for a bank (World.isBank) the issuing player owns, as
//! only its owner opens the window (ai_CreditGiverWindow), and not above the owner's money, the slider's end. The
//! command carries the stock the slider sets, not the difference the original sent, so that every machine moves the
//! difference to its own state at the arrival, which is the same on every machine.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const BankStock = @This();

building: world.BuildingId,
stock: world.Money,

// ---- the wire: [0] the building, [1] the stock --------------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(s: BankStock, args: *[arg_count]i32) void {
    args[0] = @backingInt(s.building);
    args[1] = s.stock.units;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!BankStock {
    return .{
        .building = @fromBackingInt(args[0]),
        .stock = world.Money.fromInt(args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NotBank, AboveOwnersMoney } || world.World.MoneyError;

/// The money as before and after: the state the trace line shows on every machine.
pub const Effect = struct {
    building: world.Building,
    owner: world.Player,
    stock: Change,
    owners_money: Change,

    const Change = struct { before: i32, after: i32 };
};

pub fn apply(s: BankStock, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(s.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.isBank(b)) return error.NotBank;
    const bank: world.MoneyHolder = .{ .building = b };
    const owner: world.MoneyHolder = .{ .player = p };
    const stock = w.money(bank);
    const owners_money = w.money(owner);
    const want: i32 = s.stock.units;
    if (want > owners_money) return error.AboveOwnersMoney;
    if (want > stock) {
        try w.moveMoney(owner, bank, .{ .units = @intCast(want - stock) });
    } else if (want < stock) {
        try w.moveMoney(bank, owner, .{ .units = @intCast(stock - want) });
    }
    return .{
        .building = b,
        .owner = p,
        .stock = .{ .before = stock, .after = w.money(bank) },
        .owners_money = .{ .before = owners_money, .after = w.money(owner) },
    };
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(s: BankStock, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: bank stock by {d} building {d} stock {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(s.building), s.stock.units, @errorName(err),
    });
}

pub fn writeApplied(_: BankStock, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const unchanged = if (e.stock.before == e.stock.after) " (unchanged)" else "";
    try out.print("pcmd: bank stock by {d} building {d} (owner {d}): stock {d} -> {d}, owner's money {d} -> {d}{s}", .{
        @backingInt(issuer),  @backingInt(e.building.id()), @backingInt(e.owner.id()),
        e.stock.before,       e.stock.after,                e.owners_money.before,
        e.owners_money.after, unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.bank_stock);

fn setStock(building: i32, units: u31) command.Command {
    return .{ .bank_stock = .{ .building = @fromBackingInt(building), .stock = .{ .units = units } } };
}

fn message(building: i32, units: u31) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = setStock(building, units) };
}

test "encode: the wire layout" {
    const w = command.encode(message(440, 3200));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 440, 3200 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(440, 0), message(-5, std.math.maxInt(u31)), message(1, 1) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 440 }));
    for ([_]i32{ -1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 440, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, and bank 440 of player 624 (character 2), who holds 1000, the bank 300
fn bankWorld(t: *world.TestWorld) struct { w: world.World, owner: world.MoneyHolder, bank: world.MoneyHolder } {
    _ = sim_apply.testWorld(t);
    const bank = t.addBank(3, 440, @fromBackingInt(@intCast(2)), world.BankFee.min.percent, world.BankFee.min.percent);
    const w = t.world();
    const owner: world.MoneyHolder = .{ .player = w.player(p624).? };
    _ = t.addMoney(0, owner, 1000);
    _ = t.addMoney(1, .{ .building = bank }, 300);
    return .{ .w = w, .owner = owner, .bank = .{ .building = bank } };
}

test "apply: the owner's money to the bank, back, all of it" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, setStock(440, 1000));
    try testing.expectEqual(@as(i32, 300), e.bank_stock.stock.before);
    try testing.expectEqual(@as(i32, 1000), s.w.money(s.bank));
    try testing.expectEqual(@as(i32, 300), s.w.money(s.owner));
    _ = try sim_apply.apply(&s.w, p624, setStock(440, 100));
    try testing.expectEqual(@as(i32, 100), s.w.money(s.bank));
    try testing.expectEqual(@as(i32, 1200), s.w.money(s.owner));
    // the bank's object goes with its last coin; a new one comes with the next
    _ = try sim_apply.apply(&s.w, p624, setStock(440, 0));
    try testing.expectEqual(@as(i32, 0), s.w.money(s.bank));
    try testing.expectEqual(@as(i32, 1300), s.w.money(s.owner));
    _ = try sim_apply.apply(&s.w, p624, setStock(440, 1300));
    try testing.expectEqual(@as(i32, 1300), s.w.money(s.bank));
    try testing.expectEqual(@as(i32, 0), s.w.money(s.owner));
    try testing.expectEqual(world.TestWorld.first_object_id + 1, t.nextObjectId());
}

test "apply: the same stock moves nothing" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    const before = t.objectsAndCountersBytes();
    const e = try sim_apply.apply(&s.w, p624, setStock(440, 300));
    try testing.expectEqual(e.bank_stock.stock.before, e.bank_stock.stock.after);
    try testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    const before = t.objectsAndCountersBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), setStock(440, 0)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, setStock(999, 0)));
    // another player's bank, the own building that is no bank
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, setStock(440, 0)));
    try testing.expectError(error.NotBank, sim_apply.apply(&s.w, p624, setStock(428, 0)));
    // beyond the slider's end, the owner's money
    try testing.expectError(error.AboveOwnersMoney, sim_apply.apply(&s.w, p624, setStock(440, 1001)));
    try testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = bankWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = setStock(440, 400).bank_stock;
    const p = s.owner.player;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    const applied = "pcmd: bank stock by 624 building 440 (owner 2): stock 300 -> 400, owner's money 1000 -> 900";
    try testing.expectEqualStrings(applied, out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: bank stock by 623 building 440 stock 400 refused: NotOwner", out.buffered());
}
