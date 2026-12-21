//! The store windows' command: the reserve of goods in a store, the quarters of the store's stock kept from buyers
//! other than its owner (cm.c, the sale's check). Set, not cycled: the original sent the new value as a field value
//! (lc.c ai_UpdateProdGoodsList, ai_UpdateStoreGoods). Only for goods in a store (World.isStore: the same bytes of
//! other objects are another kind's data), and only by a player who works the store's building (World.worksBuilding),
//! as the reserve button answers only with the permission GM_PERM_WORK.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const GoodsReserve = @This();

object: world.ObjectId,
reserve: world.GoodsReserve,

// ---- the wire: [0] the goods, [1] the reserve in quarters ------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: GoodsReserve, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.object);
    args[1] = f.reserve.quarters;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!GoodsReserve {
    return .{
        .object = @fromBackingInt(args[0]),
        .reserve = world.GoodsReserve.fromInt(args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoObject, NotInStore, NoBuilding, NotWorker };

pub const Effect = struct {
    object: world.Object,
    building: world.BuildingId,
    reserve: u32,
};

pub fn apply(f: GoodsReserve, w: *const world.World, p: world.Player) ApplyError!Effect {
    const o = w.object(f.object) orelse return error.NoObject;
    const store = w.objectHolder(o) orelse return error.NotInStore;
    if (!w.isStore(store)) return error.NotInStore;
    const b = w.objectBuilding(store) orelse return error.NoBuilding;
    if (!w.worksBuilding(b, p)) return error.NotWorker;
    const effect: Effect = .{ .object = o, .building = b.id(), .reserve = o.reserve() };
    o.setReserve(f.reserve);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: GoodsReserve, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: goods reserve by {d} object {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.object), @errorName(err) });
}

pub fn writeApplied(_: GoodsReserve, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const o = e.object;
    const unchanged = if (e.reserve == o.reserve()) " (unchanged)" else "";
    try out.print("pcmd: goods reserve by {d} object {d} (building {d}): reserve {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(o.id()), @backingInt(e.building), e.reserve, o.reserve(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.goods_reserve);
const all = world.GoodsReserve.max;

fn set(object: i32, v: i32) command.Command {
    return .{ .goods_reserve = .{ .object = @fromBackingInt(object), .reserve = world.GoodsReserve.fromInt(v).? } };
}

fn message(object: i32, v: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(object, v) };
}

test "encode: the wire layout" {
    const w = command.encode(message(900, all));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 900, all }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (0..all + 1) |v| {
        const m = message(900, @intCast(v));
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
    const m = message(-5, 0);
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 900 }));
    for ([_]i32{ -1, all + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 900, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

fn storeWorld(t: *world.TestWorld) struct { w: world.World, own: world.Object } {
    const s = sim_apply.testWorld(t);
    t.classifyHouses();
    _ = t.addStore(0, 800, s.b428);
    _ = t.addStore(1, 801, s.b420);
    const by_char = t.addStore(2, 802, s.b428);
    by_char.raw.ownerId = 624;
    const own = t.addGoods(3, 900, 800);
    _ = t.addGoods(4, 901, 801);
    _ = t.addGoods(5, 902, 428);
    _ = t.addGoods(6, 903, 802);
    return .{ .w = t.world(), .own = own };
}

test "apply: sets the reserve of goods in a store of a building the player works" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(900, all));
    try testing.expectEqual(@as(u32, 0), e.goods_reserve.reserve);
    try testing.expectEqual(@as(u32, all), s.own.reserve());
    // set, not cycled: the same reserve again stays
    _ = try sim_apply.apply(&s.w, p624, set(900, all));
    try testing.expectEqual(@as(u32, all), s.own.reserve());
    _ = try sim_apply.apply(&s.w, p624, set(900, 0));
    try testing.expectEqual(@as(u32, 0), s.own.reserve());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t);
    const before = std.mem.toBytes(t.objects);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), set(900, all)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p624, set(999, all)));
    // the same bytes of goods outside a store, and of a store itself, are no reserve
    try testing.expectError(error.NotInStore, sim_apply.apply(&s.w, p624, set(902, all)));
    try testing.expectError(error.NotInStore, sim_apply.apply(&s.w, p624, set(800, all)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, set(903, all)));
    // another player's store; the player's house once it has no owner
    try testing.expectError(error.NotWorker, sim_apply.apply(&s.w, p623, set(900, all)));
    try testing.expectError(error.NotWorker, sim_apply.apply(&s.w, p624, set(901, all)));
    t.buildings[1].owner = @backingInt(world.CharId.none);
    try testing.expectError(error.NotWorker, sim_apply.apply(&s.w, p624, set(900, all)));
    try testing.expectEqualSlices(u8, &before, &std.mem.toBytes(t.objects));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = set(900, all).goods_reserve;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: goods reserve by 624 object 900 (building 428): reserve 0 -> {d}", .{all}), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotWorker, &out);
    try testing.expectEqualStrings("pcmd: goods reserve by 623 object 900 refused: NotWorker", out.buffered());
}
