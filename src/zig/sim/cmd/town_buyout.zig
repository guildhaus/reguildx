//! The sale of a forest, quarry or mine to the town: the building window's button "Verkaufen" (lcdom.c
//! ai_BuildingWindow, text 0x17af), which it shows its master or owner for these buildings only (World.isResource,
//! the class 2 that is leased, never built). As the original's three messages did, in their order: the town pays the
//! owner half of the lease's values earnings and daySum (cm_SendMoveGoods from none), the town (World.town)
//! becomes master and owner (cm_SendOwnership, World.assignBuilding), and the price is added to earnings (a field
//! delta, cm_SendFieldDeltas: added, not set). The price is reckoned at the arrival from the state every machine
//! shares, not the one the issuer's question showed.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const TownBuyout = @This();

building: world.BuildingId,

// ---- the wire: [0] the building -----------------------------------------------------------------------------------

pub const arg_count = 1;

pub fn encode(t: TownBuyout, args: *[arg_count]i32) void {
    args[0] = @backingInt(t.building);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!TownBuyout {
    return .{ .building = @fromBackingInt(args[0]) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

/// NoOwner: the original paid ai_Chars[AI_NO_CHAR], past the table. NoPrice: a negative half of the lease's values,
/// which the original paid as money taken from the owner.
pub const ApplyError = error{ NoBuilding, NotOwner, NotResource, NoOwner, NoTown, NoPrice } || world.World.MoneyError;

/// What was before: the state the trace line shows on every machine.
pub const Effect = struct {
    building: world.Building,
    master: ?world.CharId,
    owner: world.CharId,
    price: world.Money,
    earnings: i32,
    owners_money: Change,

    const Change = struct { before: i32, after: i32 };
};

pub fn apply(t: TownBuyout, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(t.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p) and !b.isMasteredBy(p)) return error.NotOwner;
    if (!w.isResource(b)) return error.NotResource;
    const owner_id = b.owner() orelse return error.NoOwner;
    const owner = w.inventory(owner_id) orelse return error.NoOwner;
    const town = w.town() orelse return error.NoTown;
    // as lcdom.c: (int)((earnings + daySum) * 0.5), truncated toward 0
    const price = world.Money.fromInt(@divTrunc(b.earnings() +% b.daySum(), 2)) orelse return error.NoPrice;
    const before = w.money(owner);
    // a price of 0 would give the owner an empty money object
    if (price.units > 0) try w.moveMoney(null, owner, price);
    const effect: Effect = .{
        .building = b,
        .master = b.master(),
        .owner = owner_id,
        .price = price,
        .earnings = b.earnings(),
        .owners_money = .{ .before = before, .after = w.money(owner) },
    };
    w.assignBuilding(b, town, town);
    b.addEarnings(price);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(t: TownBuyout, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: town buyout by {d} building {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(t.building), @errorName(err),
    });
}

pub fn writeApplied(_: TownBuyout, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    try out.print("pcmd: town buyout by {d} building {d}: price {d}, owner {d}'s money {d} -> {d}, master {d} -> {d}, " ++
        "owner {d} -> {d}, earnings {d} -> {d}", .{
        @backingInt(issuer),   @backingInt(b.id()),   e.price.units,        @backingInt(e.owner),
        e.owners_money.before, e.owners_money.after,  charNumber(e.master), charNumber(b.master()),
        @backingInt(e.owner),  charNumber(b.owner()), e.earnings,           b.earnings(),
    });
}

/// -1: none
fn charNumber(id: ?world.CharId) i32 {
    return if (id) |v| @backingInt(v) else -1;
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.town_buyout);

fn sell(building: i32) command.Command {
    return .{ .town_buyout = .{ .building = @fromBackingInt(building) } };
}

fn message(building: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = sell(building) };
}

test "encode: the wire layout" {
    const w = command.encode(message(440));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 440 }, w[0..3]);
    for (w[3..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(440), message(-5), message(std.math.maxInt(i32)) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623 }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));
const char2: world.CharId = @fromBackingInt(@intCast(2));

/// any: the lease's values
const earnings = 301;
const day_sum = 100;
const half = (earnings + day_sum) / 2;

/// testWorld's with the town (character 3, netId 625) and the mine 440 of player 624 (character 2)
fn mineWorld(t: *world.TestWorld) struct { w: world.World, mine: world.Building, town: world.CharId } {
    _ = sim_apply.testWorld(t);
    const town = t.addTown(3, 625);
    const mine = t.addMine(3, 440, char2, earnings, day_sum);
    return .{ .w = t.world(), .mine = mine, .town = town };
}

test "apply: the town pays the owner half of the lease's values, takes the building, adds the price to earnings" {
    var t: world.TestWorld = .{};
    const s = mineWorld(&t);
    const owner = s.w.inventory(char2).?;
    const e = try sim_apply.apply(&s.w, p624, sell(440));
    try testing.expectEqual(@as(u31, half), e.town_buyout.price.units);
    try testing.expectEqual(@as(i32, half), s.w.money(owner));
    try testing.expectEqual(@as(?world.CharId, s.town), s.mine.owner());
    try testing.expectEqual(@as(?world.CharId, s.town), s.mine.master());
    try testing.expectEqual(@as(i32, earnings + half), s.mine.earnings());
    try testing.expectEqual(@as(i32, day_sum), s.mine.daySum());
    // the town's now: the player may not sell it again
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, sell(440)));
}

test "apply: the master who is not the owner may sell; the owner is paid" {
    var t: world.TestWorld = .{};
    const s = mineWorld(&t);
    t.setMaster(s.mine, @fromBackingInt(@intCast(1)));
    _ = try sim_apply.apply(&s.w, p623, sell(440));
    try testing.expectEqual(@as(i32, half), s.w.money(s.w.inventory(char2).?));
    try testing.expectEqual(@as(i32, 0), s.w.money(s.w.inventory(@fromBackingInt(@intCast(1))).?));
}

test "apply: a price of 0 moves no money" {
    var t: world.TestWorld = .{};
    const s = mineWorld(&t);
    const m = t.addMine(2, 441, char2, 1, 0);
    const before = t.objectsAndCountersBytes();
    _ = try sim_apply.apply(&s.w, p624, sell(441));
    try testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
    try testing.expectEqual(@as(?world.CharId, s.town), m.owner());
    try testing.expectEqual(@as(i32, 1), m.earnings());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = mineWorld(&t);
    _ = t.addMine(2, 441, char2, -3, 0);
    const before = t.buildingsAndCharsBytes();
    const objects = t.objectsAndCountersBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), sell(440)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, sell(999)));
    // another player's mine
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, sell(440)));
    // the player's house
    try testing.expectError(error.NotResource, sim_apply.apply(&s.w, p624, sell(428)));
    try testing.expectError(error.NoPrice, sim_apply.apply(&s.w, p624, sell(441)));
    try testing.expectEqualSlices(u8, &before, &t.buildingsAndCharsBytes());
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
}

test "apply: a master's mine without owner, a world without the town" {
    var t: world.TestWorld = .{};
    _ = sim_apply.testWorld(&t);
    const mine = t.addMine(3, 440, char2, earnings, day_sum);
    const w = t.world();
    try testing.expectError(error.NoTown, sim_apply.apply(&w, p624, sell(440)));
    t.setOwner(mine, null);
    try testing.expectError(error.NoOwner, sim_apply.apply(&w, p624, sell(440)));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = mineWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = sell(440).town_buyout;
    try f.writeApplied(p624, try f.apply(&s.w, s.w.player(p624).?), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(
        &want,
        "pcmd: town buyout by 624 building 440: price {d}, owner 2's money 0 -> {d}, master 2 -> 3, owner 2 -> 3, " ++
            "earnings {d} -> {d}",
        .{ half, half, earnings, earnings + half },
    ), out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: town buyout by 623 building 440 refused: NotOwner", out.buffered());
}
