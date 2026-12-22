//! The wine cellar window's money slider: the money hidden in the wine cellar of a home. The difference to the
//! cellar's money moves between the owner and the cellar room (World.moveMoney), as lc.c ai_WineCellarWindow sent it
//! (cm_SendMoveGoods); an unchanged sum moves nothing. Only for a wine cellar (World.isWineCellar) in a building the
//! issuing player owns, as only the owner enters a home (f3gmt.c gm_PermissionBits gives no one else the bit to
//! enter its class, lc.c ai_MayEnterBuilding), and not above the owner's and the cellar's money together, the
//! slider's end. The command carries the sum the slider sets, not the difference the original sent, so that every
//! machine moves the difference to its own state at the arrival, which is the same on every machine.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const CellarMoney = @This();

room: world.ObjectId,
money: world.Money,

// ---- the wire: [0] the cellar room, [1] the money ---------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(s: CellarMoney, args: *[arg_count]i32) void {
    args[0] = @backingInt(s.room);
    args[1] = s.money.units;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!CellarMoney {
    return .{
        .room = @fromBackingInt(args[0]),
        .money = world.Money.fromInt(args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoObject, NoBuilding, NotOwner, NotCellar, AboveMoneyHeld } || world.World.MoneyError;

/// The money as before and after: the state the trace line shows on every machine.
pub const Effect = struct {
    room: world.Object,
    building: world.Building,
    owner: world.Player,
    cellar: Change,
    owners_money: Change,

    const Change = struct { before: i32, after: i32 };
};

pub fn apply(s: CellarMoney, w: *const world.World, p: world.Player) ApplyError!Effect {
    const room = w.object(s.room) orelse return error.NoObject;
    const b = w.objectBuilding(room) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.isWineCellar(room)) return error.NotCellar;
    const cellar_holder: world.MoneyHolder = .{ .object = room };
    const owner: world.MoneyHolder = .{ .player = p };
    // the port's: the cellar's money in the home town's currency, which moveMoney moves; the window showed every
    // money good of the cellar (gm_SumListMoney)
    const cellar = w.money(cellar_holder);
    const owners_money = w.money(owner);
    const want: i32 = s.money.units;
    if (want > cellar +| owners_money) return error.AboveMoneyHeld;
    if (want > cellar) {
        try w.moveMoney(owner, cellar_holder, .{ .units = @intCast(want - cellar) });
    } else if (want < cellar) {
        try w.moveMoney(cellar_holder, owner, .{ .units = @intCast(cellar - want) });
    }
    return .{
        .room = room,
        .building = b,
        .owner = p,
        .cellar = .{ .before = cellar, .after = w.money(cellar_holder) },
        .owners_money = .{ .before = owners_money, .after = w.money(owner) },
    };
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(s: CellarMoney, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: cellar money by {d} object {d} money {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(s.room), s.money.units, @errorName(err),
    });
}

pub fn writeApplied(_: CellarMoney, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const unchanged = if (e.cellar.before == e.cellar.after) " (unchanged)" else "";
    const fmt = "pcmd: cellar money by {d} object {d} (building {d}, owner {d}): cellar {d} -> {d}, " ++
        "owner's money {d} -> {d}{s}";
    try out.print(fmt, .{
        @backingInt(issuer),       @backingInt(e.room.id()), @backingInt(e.building.id()),
        @backingInt(e.owner.id()), e.cellar.before,          e.cellar.after,
        e.owners_money.before,     e.owners_money.after,     unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.cellar_money);

fn setMoney(room: i32, units: u31) command.Command {
    return .{ .cellar_money = .{ .room = @fromBackingInt(room), .money = .{ .units = units } } };
}

fn message(room: i32, units: u31) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = setMoney(room, units) };
}

test "encode: the wire layout" {
    const w = command.encode(message(450, 3200));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 450, 3200 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(450, 0), message(-5, std.math.maxInt(u31)), message(1, 1) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 450 }));
    for ([_]i32{ -1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 450, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, the wine cellar 450 of building 428 (player 624, character 2), who holds 1000, the cellar 300, and the
/// building's room 451, no cellar
fn cellarWorld(t: *world.TestWorld) struct { w: world.World, owner: world.MoneyHolder, cellar: world.MoneyHolder } {
    const s = sim_apply.testWorld(t);
    const room = t.addCellar(0, 450, s.b428);
    _ = t.addGoods(1, 451, 428);
    const owner: world.MoneyHolder = .{ .player = s.w.player(p624).? };
    const cellar: world.MoneyHolder = .{ .object = room };
    _ = t.addMoney(2, owner, 1000);
    _ = t.addMoney(3, cellar, 300);
    return .{ .w = s.w, .owner = owner, .cellar = cellar };
}

test "apply: the owner's money into the cellar, back, all of it" {
    var t: world.TestWorld = .{};
    const s = cellarWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, setMoney(450, 1300));
    try testing.expectEqual(@as(i32, 300), e.cellar_money.cellar.before);
    try testing.expectEqual(@as(i32, 1300), s.w.money(s.cellar));
    try testing.expectEqual(@as(i32, 0), s.w.money(s.owner));
    _ = try sim_apply.apply(&s.w, p624, setMoney(450, 100));
    try testing.expectEqual(@as(i32, 100), s.w.money(s.cellar));
    try testing.expectEqual(@as(i32, 1200), s.w.money(s.owner));
    // the cellar's object goes with its last coin; a new one in the room's list comes with the next, the second
    // made: the owner's went with all his money at the first move
    _ = try sim_apply.apply(&s.w, p624, setMoney(450, 0));
    try testing.expectEqual(@as(i32, 0), s.w.money(s.cellar));
    _ = try sim_apply.apply(&s.w, p624, setMoney(450, 50));
    var ids: [4]i32 = undefined;
    try testing.expectEqualSlices(i32, &.{world.TestWorld.first_object_id + 1}, t.listIds(s.cellar, &ids));
    try testing.expectEqual(@as(i32, 50), s.w.money(s.cellar));
    try testing.expectEqual(@as(i32, 1250), s.w.money(s.owner));
}

test "apply: the same sum moves nothing" {
    var t: world.TestWorld = .{};
    const s = cellarWorld(&t);
    const before = t.objectsAndCountersBytes();
    const e = try sim_apply.apply(&s.w, p624, setMoney(450, 300));
    try testing.expectEqual(e.cellar_money.cellar.before, e.cellar_money.cellar.after);
    try testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = cellarWorld(&t);
    const before = t.objectsAndCountersBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), setMoney(450, 0)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p624, setMoney(999, 0)));
    // money a character holds is in no building
    const coin = world.TestWorld.first_object_id - 1 - 2;
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, setMoney(coin, 0)));
    // another player's cellar; the own building's room that is no cellar
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, setMoney(450, 0)));
    try testing.expectError(error.NotCellar, sim_apply.apply(&s.w, p624, setMoney(451, 0)));
    // beyond the slider's end, the owner's and the cellar's money together
    try testing.expectError(error.AboveMoneyHeld, sim_apply.apply(&s.w, p624, setMoney(450, 1301)));
    try testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = cellarWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = setMoney(450, 400).cellar_money;
    const p = s.owner.player;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    const applied = "pcmd: cellar money by 624 object 450 (building 428, owner 2): cellar 300 -> 400, " ++
        "owner's money 1000 -> 900";
    try testing.expectEqualStrings(applied, out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: cellar money by 623 object 450 money 400 refused: NotOwner", out.buffered());
}
