//! The route settings' command: a cart's patrol level. Only for a cart (World.isCart) the issuing player owns
//! (World.objectOwner), as only the owner reaches the route editor (rt.c rt_EditCartRoute): the transport window
//! lists the player's own carts (lcdom.c ai_TransportWindow, gm_Query's criterion 3: gm_ObjectOwnerNo), the cart
//! panel shows its route button to the owner only (sv.c, gm_ObjectBuildingOwner).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const CartPatrolLevel = @This();

object: world.ObjectId,
level: world.CartPatrolLevel,

// ---- the wire: [0] the cart, [1] the patrol level -------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: CartPatrolLevel, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.object);
    args[1] = f.level.level;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!CartPatrolLevel {
    return .{
        .object = @fromBackingInt(args[0]),
        .level = world.CartPatrolLevel.fromInt(args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoObject, NotCart, NotOwner };

pub const Effect = struct {
    object: world.Object,
    owner: world.CharId,
    level: i32,
};

pub fn apply(f: CartPatrolLevel, w: *const world.World, p: world.Player) ApplyError!Effect {
    const o = w.object(f.object) orelse return error.NoObject;
    if (!w.isCart(o)) return error.NotCart;
    if (w.objectOwner(o) != p.id()) return error.NotOwner;
    const effect: Effect = .{ .object = o, .owner = p.id(), .level = o.patrolLevel() };
    o.setPatrolLevel(f.level);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: CartPatrolLevel, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: cart patrol level by {d} object {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.object), @errorName(err) });
}

pub fn writeApplied(_: CartPatrolLevel, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const o = e.object;
    const unchanged = if (e.level == o.patrolLevel()) " (unchanged)" else "";
    try out.print("pcmd: cart patrol level by {d} object {d} (owner {d}): level {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(o.id()), @backingInt(e.owner), e.level, o.patrolLevel(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.cart_patrol_level);
const last = world.CartPatrolLevel.count - 1;

fn set(object: i32, v: i32) command.Command {
    return .{ .cart_patrol_level = .{ .object = @fromBackingInt(object), .level = world.CartPatrolLevel.fromInt(v).? } };
}

fn message(object: i32, v: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(object, v) };
}

test "encode: the wire layout" {
    const w = command.encode(message(900, last));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 900, last }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (0..world.CartPatrolLevel.count) |v| {
        const m = message(900, @intCast(v));
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
    const m = message(-5, 0);
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 900 }));
    for ([_]i32{ -1, world.CartPatrolLevel.count, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 900, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

fn cartWorld(t: *world.TestWorld) struct { w: world.World, own: world.Object, at_bld: world.Object, other: world.Object } {
    _ = sim_apply.testWorld(t);
    const none = world.CartEscort.fromInt(0).?;
    const own = t.addCart(0, 900, 624, none);
    const at_bld = t.addCart(1, 901, 428, none);
    _ = t.addCart(2, 902, 430, none);
    const other = t.addObject(3, 903, 624);
    return .{ .w = t.world(), .own = own, .at_bld = at_bld, .other = other };
}

test "apply: sets the level of a cart the player holds or whose building the player owns" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(900, last));
    try testing.expectEqual(@as(i32, 0), e.cart_patrol_level.level);
    try testing.expectEqual(@as(i32, last), s.own.patrolLevel());
    // set, not added: the same level again stays
    _ = try sim_apply.apply(&s.w, p624, set(900, last));
    try testing.expectEqual(@as(i32, last), s.own.patrolLevel());
    _ = try sim_apply.apply(&s.w, p624, set(901, last));
    try testing.expectEqual(@as(i32, last), s.at_bld.patrolLevel());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    const before = std.mem.toBytes(s.other.raw.*);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), set(900, last)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p624, set(999, last)));
    // the same bytes of an object that is no cart are no patrol level
    try testing.expectError(error.NotCart, sim_apply.apply(&s.w, p624, set(903, last)));
    // another player's carts, a cart of a building without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(900, last)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(901, last)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, set(902, last)));
    try testing.expectEqual(@as(i32, 0), s.own.patrolLevel());
    try testing.expectEqual(@as(i32, 0), s.at_bld.patrolLevel());
    try testing.expectEqualSlices(u8, &before, &std.mem.toBytes(s.other.raw.*));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = set(900, last).cart_patrol_level;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: cart patrol level by 624 object 900 (owner 2): level 0 -> {d}", .{last}), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: cart patrol level by 623 object 900 refused: NotOwner", out.buffered());
}
