//! The mistress window's buttons (lc.c ai_MistressAffairWindow), which it shows the lover's keeper: the end of the
//! affair, the event's stage ending and due now (he_person.c he_RunLover then clears her mark and the relation
//! falls), and once a year an affair against her, for the action points it costs: the stage affair, whose run at her
//! next due time pays her day again at once, and the year stamped. The relation the affair lowers is the window's
//! message once this one is done.
//!
//! Compare and set: the original sent the record whole (cm_SendExSetHE), which could undo the day's pay or rounds the
//! lover's run had counted meanwhile; this sets only the stage, the end, the year and the action points, and only
//! while the affair runs (the end also after an affair against her), so a second click is refused on every machine
//! alike.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const Lover = @This();

event: world.EventId,
action: Action,

pub const Action = enum(i32) { end, affair };

// ---- the wire: [0] the event, [1] the action --------------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: Lover, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.event);
    args[1] = @backingInt(f.action);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!Lover {
    return .{
        .event = @fromBackingInt(args[0]),
        .action = std.enums.fromInt(Action, args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoEvent, NotLover, NotKeeper, Stale, AffairThisYear, NoActionPoints };

pub const Effect = struct {
    event: world.Event,
    player: world.Player,
    stage: i32,
    end: world.Time,
    year: i32,
    action_points: i32,
};

pub fn apply(f: Lover, w: *const world.World, p: world.Player) ApplyError!Effect {
    const e = w.event(f.event) orelse return error.NoEvent;
    if (!e.isLover()) return error.NotLover;
    if (e.loverKeeper() != p.netId()) return error.NotKeeper;
    const now = w.now();
    const effect: Effect = .{
        .event = e,
        .player = p,
        .stage = e.stage(),
        .end = e.end(),
        .year = e.loverAffairYear(),
        .action_points = p.actionPoints(),
    };
    switch (f.action) {
        .end => {
            const running = @backingInt(world.LoverStage.running);
            if (e.stage() != running and e.stage() != @backingInt(world.LoverStage.affair)) return error.Stale;
            e.setLoverStage(.ending);
            e.setEnd(now);
        },
        .affair => {
            if (e.stage() != @backingInt(world.LoverStage.running)) return error.Stale;
            if (e.loverAffairYear() >= now.year) return error.AffairThisYear;
            if (p.actionPoints() < world.lover_affair_cost) return error.NoActionPoints;
            e.setLoverStage(.affair);
            p.setActionPoints(.clamp(effect.action_points - world.lover_affair_cost));
        },
    }
    e.setLoverAffairYear(now.year);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: Lover, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: lover by {d} event {d} {s} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.event), @tagName(f.action), @errorName(err),
    });
}

pub fn writeApplied(f: Lover, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const ev = e.event;
    try out.print("pcmd: lover by {d} event {d} {s}: stage {d} -> {d}, end {f} -> {f}, year {d} -> {d}, " ++
        "action points {d} -> {d}", .{
        @backingInt(issuer),  @backingInt(f.event), @tagName(f.action),      e.stage,
        ev.stage(),           e.end,                ev.end(),                e.year,
        ev.loverAffairYear(), e.action_points,      e.player.actionPoints(),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.lover);

fn loverOf(event: i32, action: Action) command.Command {
    return .{ .lover = .{ .event = @fromBackingInt(event), .action = action } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = loverOf(57, .affair) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 57, @backingInt(Action.affair) }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for ([_]Action{ .end, .affair }) |a| {
        const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = loverOf(57, a) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 57 }));
    for ([_]i32{ -1, 2, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 57, v }));
    }
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 2, .hour = 9, .min = 30, .sec = 0 };
const due: world.Time = .{ .year = 3, .hour = 9, .min = 0, .sec = 0 };

/// player 623 (character 1) keeps the lover 625 in the event 57, record 0, running, due tomorrow; he has the
/// affair's action points
fn loverWorld(t: *world.TestWorld) struct { w: world.World, e: world.Event, p: world.Player } {
    _ = sim_apply.testWorld(t);
    const e = t.addLover(0, 57, 623, 625);
    e.setEnd(due);
    t.setClock(clock);
    const w = t.world();
    const p = w.player(p623).?;
    t.setActionPoints(p, world.lover_affair_cost);
    return .{ .w = w, .e = e, .p = p };
}

test "apply: the end makes the affair end now" {
    var t: world.TestWorld = .{};
    const s = loverWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, loverOf(57, .end));
    try testing.expectEqual(@backingInt(world.LoverStage.ending), s.e.stage());
    try testing.expectEqual(clock, s.e.end());
    try testing.expectEqual(clock.year, s.e.loverAffairYear());
    try testing.expectEqual(world.lover_affair_cost, s.p.actionPoints());
}

test "apply: an affair once a year, for its action points; the end still ends it" {
    var t: world.TestWorld = .{};
    const s = loverWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, loverOf(57, .affair));
    try testing.expectEqual(@backingInt(world.LoverStage.affair), s.e.stage());
    try testing.expectEqual(due, s.e.end());
    try testing.expectEqual(clock.year, s.e.loverAffairYear());
    try testing.expectEqual(@as(i32, 0), s.p.actionPoints());
    _ = try sim_apply.apply(&s.w, p623, loverOf(57, .end));
    try testing.expectEqual(@backingInt(world.LoverStage.ending), s.e.stage());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = loverWorld(&t);
    _ = t.addAttack(1, 60, 623);
    const before = t.eventsBytes();
    const chars = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoEvent, sim_apply.apply(&s.w, p623, loverOf(99, .end)));
    try testing.expectError(error.NotLover, sim_apply.apply(&s.w, p623, loverOf(60, .end)));
    try testing.expectError(error.NotKeeper, sim_apply.apply(&s.w, p624, loverOf(57, .end)));
    s.e.setLoverAffairYear(clock.year);
    const stamped = t.eventsBytes();
    try testing.expectError(error.AffairThisYear, sim_apply.apply(&s.w, p623, loverOf(57, .affair)));
    try testing.expectEqualSlices(u8, &stamped, &t.eventsBytes());
    s.e.setLoverAffairYear(-1);
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    t.setActionPoints(s.p, world.lover_affair_cost - 1);
    const poor = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoActionPoints, sim_apply.apply(&s.w, p623, loverOf(57, .affair)));
    try testing.expectEqualSlices(u8, &poor, &t.buildingsAndCharsBytes());
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    t.setActionPoints(s.p, world.lover_affair_cost);
    try testing.expectEqualSlices(u8, &chars, &t.buildingsAndCharsBytes());
    // ended: a second end or an affair finds it moved on
    _ = try sim_apply.apply(&s.w, p623, loverOf(57, .end));
    const ended = t.eventsBytes();
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, loverOf(57, .end)));
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, loverOf(57, .affair)));
    try testing.expectEqualSlices(u8, &ended, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = loverWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = loverOf(57, .affair).lover;
    try f.writeApplied(p623, try f.apply(&s.w, s.p), &out);
    const want = "pcmd: lover by 623 event 57 affair: stage 0 -> 3, end 9:00:00 -> 9:00:00, year -1 -> 2, " ++
        "action points 2 -> 0";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotKeeper, &out);
    try testing.expectEqualStrings("pcmd: lover by 624 event 57 affair refused: NotKeeper", out.buffered());
}
