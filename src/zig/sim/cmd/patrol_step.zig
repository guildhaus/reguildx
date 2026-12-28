//! A watch's post (seam C, docs/simulation.md), field by field in place of the original's whole record (cm_SendExSetHE,
//! cm.c cm_ExSetHE: the times, the stage and the record's tail), which overwrote patrolWait and so could wipe a binding
//! to an attack (watch_bind's rule) made before it. Issued by the selection that takes guards out of a watch (sv.c
//! sv_SendSelectedToBuilding: drop). The watch's own run (he_person.c he_AllocPatrol: the way; he_RunPatrol: its
//! steps), which every machine makes at one point of the events' region, steps it by the same rule in place
//! (`stepHere`, sim_c.zig sim_PatrolStepHere).
//!
//! A step of the run (the stage, the end, the step, the round or the release) is computed from the watch as its
//! issuer saw it: it applies only while patrolWait is still the one it saw (wait), so that a step computed before a
//! claim arrived cannot undo the claim's end, and a release frees only the attack it saw bound. The way and the
//! dropped guards apply whatever the binding. The run's values as he_RunPatrol sets them: the end after the clock or
//! after the end by minutes and seconds, the step 0 .. the way's length, the round a byte.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const PatrolStep = @This();

watch: world.EventId,
/// the watch's patrolWait the step was computed from; null: free
wait: ?world.EventId,
stage: ?world.PatrolStage = null,
end: ?Due = null,
step: ?world.PatrolStep = null,
round: ?u8 = null,
way: ?world.PatrolWay = null,
/// patrolWait back to free
release: bool = false,
drop: world.PatrolGuards = .empty,

pub const Due = struct {
    from: From,
    minutes: u8,
    seconds: u8,

    pub const From = enum(u1) { now, end };
    /// minutes and seconds, as he_RunPatrol's gm_AddTime calls give them
    pub const max = world.Time.per_minute - 1;
};

fn runs(f: PatrolStep) bool {
    return f.stage != null or f.end != null or f.step != null or f.round != null or f.release;
}

fn sets(f: PatrolStep) world.PatrolSet {
    return .{
        .stage = f.stage != null,
        .end = f.end != null,
        .step = f.step != null,
        .round = f.round != null,
        .way = f.way != null,
        .release = f.release,
    };
}

// ---- the wire: [0] the watch, [1] wait (free_watch: none), [2] the parts set (PatrolSet), [3] the stage, [4] the
// end's base (Due.From), [5] its minutes, [6] its seconds, [7] the step, [8] the round, [9] the guard places dropped,
// [10 ..] the way (no_building: none); the words of a part not set are 0 ------------------------------------------

pub const arg_count = way_first + world.patrol_way;
const way_first = 10;

pub fn encode(f: PatrolStep, args: *[arg_count]i32) void {
    args.* = @splat(0);
    args[0] = @backingInt(f.watch);
    args[1] = waitWord(f.wait);
    args[2] = @as(u6, @bitCast(f.sets()));
    if (f.stage) |v| args[3] = @backingInt(v);
    if (f.end) |d| {
        args[4] = @backingInt(d.from);
        args[5] = d.minutes;
        args[6] = d.seconds;
    }
    if (f.step) |v| args[7] = v.index;
    if (f.round) |v| args[8] = v;
    args[9] = f.drop.mask;
    if (f.way) |way| {
        for (args[way_first..], way) |*o, b| o.* = if (b) |v| @backingInt(v) else world.Event.no_building;
    }
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!PatrolStep {
    const set: world.PatrolSet = @bitCast(std.math.cast(u6, args[2]) orelse return error.BadValue);
    var f: PatrolStep = .{
        .watch = @fromBackingInt(args[0]),
        .wait = try waitOf(args[1]),
        .release = set.release,
        .drop = .{ .mask = std.math.cast(world.PatrolGuards.MaskInt, args[9]) orelse return error.BadValue },
    };
    // only a bound watch is released
    if (f.release and f.wait == null) return error.BadValue;
    if (set.stage) f.stage = std.enums.fromInt(world.PatrolStage, args[3]) orelse return error.BadValue;
    if (set.end) f.end = .{
        .from = std.enums.fromInt(Due.From, args[4]) orelse return error.BadValue,
        .minutes = try upTo(Due.max, args[5]),
        .seconds = try upTo(Due.max, args[6]),
    };
    if (set.step) f.step = world.PatrolStep.fromInt(args[7]) orelse return error.BadValue;
    if (set.round) f.round = try upTo(std.math.maxInt(u8), args[8]);
    if (set.way) {
        var way: world.PatrolWay = undefined;
        for (&way, args[way_first..]) |*o, v| {
            if (v < 0 and v != world.Event.no_building) return error.BadValue;
            o.* = if (v == world.Event.no_building) null else @fromBackingInt(v);
        }
        f.way = way;
    }
    return f;
}

/// The words after the watch and the wait.
pub const Values = [arg_count - head_words]i32;
const head_words = 2;

/// The step from the values of the C caller (sim_c.zig pcmd_PatrolStep, in the order of the words), checked as a
/// message's.
pub fn fromValues(watch: world.EventId, wait: ?world.EventId, values: Values) wire.DecodeError!PatrolStep {
    const head: [head_words]i32 = .{ @backingInt(watch), waitWord(wait) };
    return decode(&(head ++ values));
}

fn waitOf(v: i32) wire.DecodeError!?world.EventId {
    if (v == world.Event.free_watch) return null;
    if (v < 0) return error.BadValue;
    return @fromBackingInt(v);
}

fn waitWord(wait: ?world.EventId) i32 {
    return if (wait) |a| @backingInt(a) else world.Event.free_watch;
}

fn upTo(comptime max: u8, v: i32) wire.DecodeError!u8 {
    if (v < 0 or v > max) return error.BadValue;
    return @intCast(v);
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoEvent, NotWatch, Stale };

pub const Effect = struct {
    watch: world.Event,
    wait: ?world.EventId,
    stage: i32,
    end: world.Time,
    step: i32,
    round: u8,
    guards: [world.patrol_guards]i32,
    way: world.PatrolWay,
};

pub fn apply(f: PatrolStep, w: *const world.World, _: world.Player) ApplyError!Effect {
    return f.stepHere(w);
}

/// the rule, whoever asks: the command's arrival, or a watch's run in place
pub fn stepHere(f: PatrolStep, w: *const world.World) ApplyError!Effect {
    const e = w.event(f.watch) orelse return error.NoEvent;
    if (!e.isWatch()) return error.NotWatch;
    if (f.runs() and e.patrolWait() != f.wait) return error.Stale;
    const effect: Effect = .{
        .watch = e,
        .wait = e.patrolWait(),
        .stage = e.stage(),
        .end = e.end(),
        .step = e.patrolStep(),
        .round = e.patrolRound(),
        .guards = e.patrolGuards(),
        .way = e.patrolWay(),
    };
    if (f.stage) |v| e.setStage(v);
    if (f.end) |d| {
        const base = switch (d.from) {
            .now => w.now(),
            .end => e.end(),
        };
        e.setEnd(base.later(d.minutes, d.seconds));
    }
    if (f.step) |v| e.setPatrolStep(v);
    if (f.round) |v| e.setPatrolRound(v);
    if (f.way) |v| e.setPatrolWay(v);
    if (f.release) e.setPatrolWait(null);
    e.dropGuards(f.drop);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: PatrolStep, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: patrol step by {d} watch {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.watch), @errorName(err),
    });
}

pub fn writeApplied(f: PatrolStep, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: patrol step by {d} watch {d}:", .{ @backingInt(issuer), @backingInt(e.watch.id()) });
    try f.writeEffect(e, out);
}

/// A step in place (`stepHere`).
pub fn writeHere(f: PatrolStep, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: patrol step here watch {d}:", .{@backingInt(e.watch.id())});
    try f.writeEffect(e, out);
}

fn writeEffect(f: PatrolStep, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const x = e.watch;
    if (f.stage != null) try out.print(" stage {d} -> {d}", .{ e.stage, x.stage() });
    if (f.end != null) try out.print(" end {f} -> {f}", .{ e.end, x.end() });
    if (f.step != null) try out.print(" step {d} -> {d}", .{ e.step, x.patrolStep() });
    if (f.round != null) try out.print(" round {d} -> {d}", .{ e.round, x.patrolRound() });
    if (f.release) try out.print(" wait {d} -> free", .{@backingInt(e.wait.?)});
    if (f.drop.count() != 0) {
        try out.writeAll(" guards");
        try writeIds(&e.guards, out);
        try out.writeAll(" ->");
        try writeIds(&x.patrolGuards(), out);
    }
    if (f.way != null) {
        try out.writeAll(" way");
        for (x.patrolWay()) |b| try out.print(" {d}", .{if (b) |v| @backingInt(v) else world.Event.no_building});
    }
}

fn writeIds(ids: []const i32, out: *std.Io.Writer) std.Io.Writer.Error!void {
    for (ids) |v| try out.print(" {d}", .{v});
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.patrol_step);
const no = world.Event.no_guard;
const free = world.Event.free_watch;
const clock: world.Time = .{ .year = 1, .hour = 6, .min = 55, .sec = 10 };
const p623: world.NetId = @fromBackingInt(623);

fn cmd(f: PatrolStep) command.Command {
    return .{ .patrol_step = f };
}

fn id(v: i32) world.EventId {
    return @fromBackingInt(v);
}

fn bld(v: i32) world.BuildingId {
    return @fromBackingInt(v);
}

fn in(from: Due.From, minutes: u8) Due {
    return .{ .from = from, .minutes = minutes, .seconds = 0 };
}

fn places(comptime list: []const usize) world.PatrolGuards {
    var s: world.PatrolGuards = .empty;
    for (list) |i| s.set(i);
    return s;
}

const set_stage: i32 = @as(u6, @bitCast(world.PatrolSet{ .stage = true }));
const set_run: i32 = @as(u6, @bitCast(world.PatrolSet{ .stage = true, .end = true, .step = true, .round = true }));
const set_way: i32 = @as(u6, @bitCast(world.PatrolSet{ .way = true }));
const set_release: i32 = @as(u6, @bitCast(world.PatrolSet{ .release = true }));
const walking = @backingInt(world.PatrolStage.walking);

test "encode: the wire layout" {
    const run: PatrolStep = .{
        .watch = id(57),
        .wait = null,
        .stage = .walking,
        .end = .{ .from = .end, .minutes = 4, .seconds = 1 },
        .step = world.PatrolStep.fromInt(2).?,
        .round = 7,
        .drop = places(&.{ 0, 3 }),
    };
    const w = command.encode(.{ .issuer = p623, .command = cmd(run) });
    const want = [_]i32{ kind, 623, 57, free, set_run, walking, 1, 4, 1, 2, 7, 0b1001, 0, 0, 0, 0 };
    try testing.expectEqualSlices(i32, &want, w[0..16]);
    for (w[16..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const way: PatrolStep = .{ .watch = id(57), .wait = id(60), .way = .{ bld(420), null, bld(428), null } };
    const w2 = command.encode(.{ .issuer = p623, .command = cmd(way) });
    const want2 = [_]i32{ kind, 623, 57, 60, set_way, 0, 0, 0, 0, 0, 0, 0, 420, -1, 428, -1 };
    try testing.expectEqualSlices(i32, &want2, w2[0..16]);
}

test "encode and decode: a round trip" {
    const steps = [_]PatrolStep{
        .{ .watch = id(57), .wait = null },
        .{ .watch = id(57), .wait = id(60), .release = true, .stage = .next, .end = in(.now, 2) },
        .{
            .watch = id(-3),
            .wait = null,
            .stage = .ended,
            .step = world.PatrolStep.fromInt(0).?,
            .round = 255,
            .drop = places(&.{ 0, 1, 2, 3 }),
        },
        .{ .watch = id(57), .wait = null, .way = .{ null, null, null, bld(0) } },
    };
    for (steps) |f| {
        const m: command.Message = .{ .issuer = p623, .command = cmd(f) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    var w: [2 + arg_count]i32 = @splat(0);
    w[0] = kind;
    w[1] = 623;
    w[2] = 57;
    w[3] = free;
    _ = try command.decode(&w);
    try testing.expectError(error.Truncated, command.decode(w[0 .. w.len - 1]));
    const bad = [_]struct { at: usize, set: i32, v: i32 }{
        .{ .at = 3, .set = 0, .v = -2 }, // a wait that is neither free nor an event
        .{ .at = 4, .set = 0, .v = 1 << 6 }, // a part that is none
        .{ .at = 4, .set = 0, .v = -1 },
        .{ .at = 4, .set = 0, .v = set_release }, // released while free
        .{ .at = 5, .set = set_stage, .v = 0x400 }, // the bound stage is no stored stage
        .{ .at = 5, .set = set_stage, .v = -2 },
        .{ .at = 11, .set = 0, .v = 1 << world.patrol_guards },
        .{ .at = 11, .set = 0, .v = -1 },
        .{ .at = 12, .set = set_way, .v = -2 },
    };
    for (bad) |b| {
        var x = w;
        x[4] = b.set;
        x[b.at] = b.v;
        try testing.expectError(error.BadValue, command.decode(&x));
    }
    const set_end: i32 = @as(u6, @bitCast(world.PatrolSet{ .end = true }));
    const set_step: i32 = @as(u6, @bitCast(world.PatrolSet{ .step = true }));
    const set_round: i32 = @as(u6, @bitCast(world.PatrolSet{ .round = true }));
    for ([_][3]i32{
        .{ set_end, 6, 2 },                     .{ set_end, 7, Due.max + 1 },                .{ set_end, 8, -1 },
        .{ set_step, 9, world.patrol_way + 1 }, .{ set_round, 10, std.math.maxInt(u8) + 1 }, .{ set_round, 10, -1 },
    }) |b| {
        var x = w;
        x[4] = b[0];
        x[@intCast(b[1])] = b[2];
        try testing.expectError(error.BadValue, command.decode(&x));
    }
}

/// watch 57 of player 624, guards 900 and 902, at stage walking, step 1, round 0, its end the clock; a burglary 60
fn watchWorld(t: *world.TestWorld) struct { w: world.World, watch: world.Event } {
    _ = sim_apply.testWorld(t);
    const watch = t.addWatch(0, 57, 624, .{ 900, no, 902, no });
    watch.setStage(.walking);
    watch.setPatrolStep(world.PatrolStep.fromInt(1).?);
    _ = t.addAttack(1, 60, 623);
    t.setClock(clock);
    watch.setEnd(clock);
    return .{ .w = t.world(), .watch = watch };
}

test "apply: a run's step sets the stage, the end after the clock, the step and the round, drops guards" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    t.setClock(clock.later(1, 0));
    _ = try sim_apply.apply(&s.w, p623, cmd(.{
        .watch = id(57),
        .wait = null,
        .stage = .next,
        .end = in(.now, 2),
        .step = world.PatrolStep.fromInt(2).?,
        .round = 1,
        .drop = places(&.{2}),
    }));
    try testing.expectEqual(@as(i32, @backingInt(world.PatrolStage.next)), s.watch.stage());
    try testing.expectEqual(clock.later(3, 0), s.watch.end());
    try testing.expectEqual(@as(i32, 2), s.watch.patrolStep());
    try testing.expectEqual(@as(u8, 1), s.watch.patrolRound());
    try testing.expectEqual([world.patrol_guards]i32{ 900, no, no, no }, s.watch.patrolGuards());
}

test "apply: a bound watch's wait puts the end off from the end, its release frees it" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    s.watch.setPatrolWait(id(60));
    t.setClock(clock.later(9, 0));
    _ = try sim_apply.apply(&s.w, p623, cmd(.{ .watch = id(57), .wait = id(60), .end = in(.end, 4) }));
    try testing.expectEqual(clock.later(4, 0), s.watch.end());
    try testing.expectEqual(@as(i32, walking), s.watch.stage());
    try testing.expectEqual(@as(?world.EventId, id(60)), s.watch.patrolWait());
    _ = try sim_apply.apply(&s.w, p623, cmd(.{ .watch = id(57), .wait = id(60), .release = true, .stage = .next }));
    try testing.expectEqual(null, s.watch.patrolWait());
}

test "apply: the way and dropped guards whatever the binding" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    s.watch.setPatrolWait(id(60));
    const way: world.PatrolWay = .{ bld(420), bld(428), null, null };
    _ = try sim_apply.apply(&s.w, p623, cmd(.{ .watch = id(57), .wait = null, .way = way, .drop = places(&.{0}) }));
    try testing.expectEqual(way, s.watch.patrolWay());
    try testing.expectEqual([world.patrol_guards]i32{ no, no, 902, no }, s.watch.patrolGuards());
    try testing.expectEqual(@as(?world.EventId, id(60)), s.watch.patrolWait());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    const before = t.eventsBytes();
    const run: PatrolStep = .{ .watch = id(57), .wait = null, .stage = .next, .drop = places(&.{0}) };
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(999), cmd(run)));
    var other = run;
    other.watch = id(99);
    try testing.expectError(error.NoEvent, sim_apply.apply(&s.w, p623, cmd(other)));
    other.watch = id(60);
    try testing.expectError(error.NotWatch, sim_apply.apply(&s.w, p623, cmd(other)));
    // computed while bound, arriving free; then computed free, arriving after a claim
    other = run;
    other.wait = id(60);
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, cmd(other)));
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    s.watch.setPatrolWait(id(61));
    const bound = t.eventsBytes();
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, cmd(run)));
    const release = cmd(.{ .watch = id(57), .wait = id(60), .release = true });
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, release));
    try testing.expectEqualSlices(u8, &bound, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p623).?;
    const run = cmd(.{
        .watch = id(57),
        .wait = null,
        .stage = .next,
        .end = in(.now, 2),
        .step = world.PatrolStep.fromInt(2).?,
        .round = 1,
        .drop = places(&.{2}),
    }).patrol_step;
    try run.writeApplied(p623, try run.apply(&s.w, p), &out);
    try testing.expectEqualStrings("pcmd: patrol step by 623 watch 57: stage 2 -> 3 end 6:55:10 -> 6:57:10 " ++
        "step 1 -> 2 " ++
        "round 0 -> 1 guards 900 -1 902 -1 -> 900 -1 -1 -1", out.buffered());
    s.watch.setPatrolWait(id(60));
    out = .fixed(&buf);
    const way: world.PatrolWay = .{ bld(420), null, null, null };
    const release = cmd(.{ .watch = id(57), .wait = id(60), .release = true, .way = way }).patrol_step;
    try release.writeApplied(p623, try release.apply(&s.w, p), &out);
    const want = "pcmd: patrol step by 623 watch 57: wait 60 -> free way 420 -1 -1 -1";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try run.writeRefused(p623, error.Stale, &out);
    try testing.expectEqualStrings("pcmd: patrol step by 623 watch 57 refused: Stale", out.buffered());
}
