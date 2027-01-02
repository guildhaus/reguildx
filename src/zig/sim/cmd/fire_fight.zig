//! The fire fighting window of a burning building (lcdom.c ai_FireFightingWindow, its button shown to the owner): one
//! of three offers, 1, 2 or 4 action points for a chance of 0.2, 0.5 or 0.8 to put the fire out, drawn from the
//! simulation's generator. Put out, the fire ends now (he_c.c he_RunBurn then frees it); the window tells the owner.
//! Not for a building being torn down, which closes the window.
//!
//! The original drew the outcome on the issuer's machine and sent the fire's record whole as at the click
//! (cm_SendExSetHE), which could undo what the fire's run changed meanwhile; every machine draws it alike, and of the
//! fire only the stage and the end change.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const FireFight = @This();

building: world.BuildingId,
effort: Effort,

/// an offer by the action points it costs
pub const Effort = enum(i32) {
    low = 1,
    mid = 2,
    high = 4,

    pub fn chance(e: Effort) f32 {
        return switch (e) {
            .low => 0.2,
            .mid => 0.5,
            .high => 0.8,
        };
    }
};

// ---- the wire: [0] the building, [1] the effort -----------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: FireFight, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = @backingInt(f.effort);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!FireFight {
    return .{
        .building = @fromBackingInt(args[0]),
        .effort = std.enums.fromInt(Effort, args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, Demolishing, NoFire, NoActionPoints };

pub const Effect = struct {
    player: world.Player,
    fire: world.Event,
    put_out: bool,
    action_points: i32,
};

pub fn apply(f: FireFight, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (b.isDemolishing()) return error.Demolishing;
    const fire = w.buildingFire(b) orelse return error.NoFire;
    if (fire.isEnded()) return error.NoFire;
    const cost = @backingInt(f.effort);
    if (p.actionPoints() < cost) return error.NoActionPoints;
    var effect: Effect = .{ .player = p, .fire = fire, .put_out = false, .action_points = p.actionPoints() };
    p.setActionPoints(.clamp(effect.action_points - cost));
    effect.put_out = w.drawBelow(f.effort.chance());
    if (effect.put_out) fire.endNow(w.now());
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(
    f: FireFight,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: fire fight by {d} building {d} {s} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.building), @tagName(f.effort), @errorName(err),
    });
}

pub fn writeApplied(f: FireFight, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const outcome = if (e.put_out) "put out" else "burns on";
    try out.print("pcmd: fire fight by {d} building {d} {s}: fire {d} {s}, action points {d} -> {d}", .{
        @backingInt(issuer), @backingInt(f.building), @tagName(f.effort),      @backingInt(e.fire.id()),
        outcome,             e.action_points,         e.player.actionPoints(),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.fire_fight);

fn fight(building: i32, effort: Effort) command.Command {
    return .{ .fire_fight = .{ .building = @fromBackingInt(building), .effort = effort } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = fight(420, .high) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 420, 4 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for ([_]Effort{ .low, .mid, .high }) |e| {
        const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = fight(420, e) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 420 }));
    for ([_]i32{ 0, 3, 5, -1, std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 420, v }));
    }
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 2, .hour = 9, .min = 30, .sec = 0 };

const Burning = struct { w: world.World, fire: world.Event, p: world.Player };

/// player 623's building 420 burns (the fire 57, record 0); the player has 5 action points
fn burningWorld(t: *world.TestWorld) Burning {
    const s = sim_apply.testWorld(t);
    const fire = t.addFire(0, 57, s.b420);
    t.setClock(clock);
    const w = t.world();
    const p = w.player(p623).?;
    t.setActionPoints(p, 5);
    return .{ .w = w, .fire = fire, .p = p };
}

/// a seed whose first draw falls below the chance (below: true) or not
fn seedFor(t: *world.TestWorld, chance: f32, below: bool) void {
    var v: u32 = 0;
    while (true) : (v += 1) {
        t.seed(v);
        if (t.nextDrawBelow(chance) == below) break;
    }
}

test "apply: put out, the fire ends now; the offer's action points paid" {
    var t: world.TestWorld = .{};
    const s = burningWorld(&t);
    seedFor(&t, Effort.low.chance(), true);
    const draws = t.draws();
    _ = try sim_apply.apply(&s.w, p623, fight(420, .low));
    try testing.expectEqual(draws + 1, t.draws());
    try testing.expect(s.fire.isEnded());
    try testing.expectEqual(clock, s.fire.end());
    try testing.expectEqual(@as(i32, 4), s.p.actionPoints());
}

test "apply: burns on, only the action points paid" {
    var t: world.TestWorld = .{};
    const s = burningWorld(&t);
    seedFor(&t, Effort.high.chance(), false);
    const before = t.eventsBytes();
    _ = try sim_apply.apply(&s.w, p623, fight(420, .high));
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    try testing.expectEqual(@as(i32, 1), s.p.actionPoints());
}

test "apply: refusals change nothing and draw nothing" {
    var t: world.TestWorld = .{};
    const s = burningWorld(&t);
    const events = t.eventsBytes();
    const chars = t.buildingsAndCharsBytes();
    const draws = t.draws();
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, fight(999, .low)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, fight(420, .low)));
    t.setActionPoints(s.p, 3);
    const poor = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoActionPoints, sim_apply.apply(&s.w, p623, fight(420, .high)));
    try testing.expectEqualSlices(u8, &poor, &t.buildingsAndCharsBytes());
    t.setActionPoints(s.p, 5);
    try testing.expectEqualSlices(u8, &chars, &t.buildingsAndCharsBytes());
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    try testing.expectEqual(draws, t.draws());
    s.fire.endNow(clock);
    const ended = t.eventsBytes();
    try testing.expectError(error.NoFire, sim_apply.apply(&s.w, p623, fight(420, .low)));
    try testing.expectEqualSlices(u8, &ended, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = burningWorld(&t);
    seedFor(&t, Effort.mid.chance(), false);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = fight(420, .mid).fire_fight;
    try f.writeApplied(p623, try f.apply(&s.w, s.p), &out);
    const want = "pcmd: fire fight by 623 building 420 mid: fire 57 burns on, action points 5 -> 3";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: fire fight by 624 building 420 mid refused: NotOwner", out.buffered());
}
