//! The route editor's command: whether a cart's patrol runs (the patrol event steps only the carts with it on,
//! he_c.c he_RunPatrolEvent). Set, not toggled: the original sent the new value as a field value, from the route
//! settings' toggle and from the route editor (on for a cart without a route, off when its route is cleared; rt.c
//! rt_CartSettingsDialog, rt_EditCartRoute). Only for a cart (World.isCart) the issuing player owns
//! (World.objectOwner), as only the owner reaches the route editor: the transport window lists the player's own carts
//! (lcdom.c ai_TransportWindow, gm_Query's criterion 3: gm_ObjectOwnerNo), the cart panel shows its route button to
//! the owner only (sv.c, gm_ObjectBuildingOwner).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const CartPatrolOn = @This();

object: world.ObjectId,
patrol: world.CartPatrol,

// ---- the wire: [0] the cart, [1] off or on ---------------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: CartPatrolOn, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.object);
    args[1] = @backingInt(f.patrol);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!CartPatrolOn {
    return .{
        .object = @fromBackingInt(args[0]),
        .patrol = std.enums.fromInt(world.CartPatrol, args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoObject, NotCart, NotOwner };

pub const Effect = struct {
    object: world.Object,
    owner: world.CharId,
    on: i32,
};

pub fn apply(f: CartPatrolOn, w: *const world.World, p: world.Player) ApplyError!Effect {
    const o = w.object(f.object) orelse return error.NoObject;
    if (!w.isCart(o)) return error.NotCart;
    if (w.objectOwner(o) != p.id()) return error.NotOwner;
    const effect: Effect = .{ .object = o, .owner = p.id(), .on = o.patrolOn() };
    o.setPatrolOn(f.patrol);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: CartPatrolOn, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: cart patrol on by {d} object {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.object), @errorName(err) });
}

pub fn writeApplied(_: CartPatrolOn, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const o = e.object;
    const unchanged = if (e.on == o.patrolOn()) " (unchanged)" else "";
    try out.print("pcmd: cart patrol on by {d} object {d} (owner {d}): on {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(o.id()), @backingInt(e.owner), e.on, o.patrolOn(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.cart_patrol_on);
const off: i32 = @backingInt(world.CartPatrol.off);
const on: i32 = @backingInt(world.CartPatrol.on);

fn set(object: i32, v: world.CartPatrol) command.Command {
    return .{ .cart_patrol_on = .{ .object = @fromBackingInt(object), .patrol = v } };
}

fn message(object: i32, v: world.CartPatrol) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(object, v) };
}

test "encode: the wire layout" {
    const w = command.encode(message(900, .on));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 900, on }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for ([_]world.CartPatrol{ .off, .on }) |v| {
        const m = message(900, v);
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
    const m = message(-5, .off);
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 900 }));
    for ([_]i32{ off - 1, on + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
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

test "apply: sets the patrol of a cart the player holds or whose building the player owns" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(900, .on));
    try testing.expectEqual(off, e.cart_patrol_on.on);
    try testing.expectEqual(on, s.own.patrolOn());
    // set, not toggled: on again stays on
    _ = try sim_apply.apply(&s.w, p624, set(900, .on));
    try testing.expectEqual(on, s.own.patrolOn());
    _ = try sim_apply.apply(&s.w, p624, set(900, .off));
    try testing.expectEqual(off, s.own.patrolOn());
    _ = try sim_apply.apply(&s.w, p624, set(901, .on));
    try testing.expectEqual(on, s.at_bld.patrolOn());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    const before = std.mem.toBytes(s.other.raw.*);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), set(900, .on)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p624, set(999, .on)));
    // the same bytes of an object that is no cart are no patrol switch
    try testing.expectError(error.NotCart, sim_apply.apply(&s.w, p624, set(903, .on)));
    // another player's carts, a cart of a building without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(900, .on)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(901, .on)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, set(902, .on)));
    try testing.expectEqual(off, s.own.patrolOn());
    try testing.expectEqual(off, s.at_bld.patrolOn());
    try testing.expectEqualSlices(u8, &before, &std.mem.toBytes(s.other.raw.*));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = cartWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = set(900, .on).cart_patrol_on;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: cart patrol on by 624 object 900 (owner 2): on {d} -> {d}", .{ off, on }), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: cart patrol on by 623 object 900 refused: NotOwner", out.buffered());
}
