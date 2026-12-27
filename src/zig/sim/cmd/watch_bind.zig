//! The watch's claim of an attack (seam C, docs/lockstep.md): he_c.c he_DetectAttack picks the watch from the
//! attacker's machine's view of the guards (a guard nearer to the attacked building than the attack's range), which
//! stays local like a click, and claims it with this command instead of writing the watch's patrolWait and end and
//! posting its whole record. Compare and set: the first claim in the server's order binds the watch, a later one
//! finds it bound and is refused on every machine alike; the losing attack sends nothing.
//!
//! The rule is the shared part of the original's choice: a watch (the patrol event HE_STREIFE), not bound to an attack
//! yet (patrolWait HE_WATCH_FREE), not of the attacker's character (the event's netId) and with a guard, as
//! he_DetectAttack skips the others. Bound, it is due HE_WATCH_BIND_MINUTES from the arrival, when its run
//! (he_person.c he_RunPatrol) waits for its guards and frees it again (patrol_step's release). Any player may issue it:
//! the attack event, flag 1, lives on the attacker's machine only, so no other machine can check it. An attack of a
//! shared kind, which every machine runs at one point, binds by the same rule in place (`bindHere`, sim_c.zig
//! sim_BindWatchHere).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const WatchBind = @This();

watch: world.EventId,
attack: world.EventId,
/// the netId of the attack event's character
attacker: world.NetId,

// ---- the wire: [0] the watch, [1] the attack, [2] the attacker -------------------------------------------------

pub const arg_count = 3;

pub fn encode(f: WatchBind, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.watch);
    args[1] = @backingInt(f.attack);
    args[2] = @bitCast(@backingInt(f.attacker));
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!WatchBind {
    // below 0 no attack: HE_WATCH_FREE marks a free watch
    if (args[1] < 0) return error.BadValue;
    return .{
        .watch = @fromBackingInt(args[0]),
        .attack = @fromBackingInt(args[1]),
        .attacker = @fromBackingInt(@as(u32, @bitCast(args[2]))),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoEvent, NotWatch, OwnWatch, Bound, NoGuard };

pub const Effect = struct {
    watch: world.Event,
    end: world.Time,
};

/// the minutes the original bound a watch for
pub const bind_minutes = world.watch_bind_minutes;

pub fn apply(f: WatchBind, w: *const world.World, _: world.Player) ApplyError!Effect {
    return f.bindHere(w);
}

/// the rule, whoever asks: the command's arrival, or a shared attack's run in place
pub fn bindHere(f: WatchBind, w: *const world.World) ApplyError!Effect {
    const e = w.event(f.watch) orelse return error.NoEvent;
    if (!e.isWatch()) return error.NotWatch;
    if (e.character() == f.attacker) return error.OwnWatch;
    if (e.patrolWait() != null) return error.Bound;
    if (!e.hasGuard()) return error.NoGuard;
    const effect: Effect = .{ .watch = e, .end = e.end() };
    e.setPatrolWait(f.attack);
    e.setEnd(w.now().later(bind_minutes, 0));
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: WatchBind, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: watch bind by {d} watch {d} attack {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.watch), @backingInt(f.attack), @errorName(err),
    });
}

pub fn writeApplied(f: WatchBind, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: watch bind by {d} watch {d} attack {d}: end {f} -> {f}", .{
        @backingInt(issuer), @backingInt(f.watch), @backingInt(f.attack), e.end, e.watch.end(),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.watch_bind);

fn bind(watch: i32, attack: i32, attacker: u32) command.Command {
    return .{ .watch_bind = .{
        .watch = @fromBackingInt(watch),
        .attack = @fromBackingInt(attack),
        .attacker = @fromBackingInt(attacker),
    } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = bind(57, 60, 623) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 57, 60, 623 }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = bind(57, 0, 0xffff_ffff) };
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 57, 60 }));
    for ([_]i32{ -1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 57, v, 623 }));
    }
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const no = world.Event.no_guard;
const clock: world.Time = .{ .year = 1, .hour = 6, .min = 55, .sec = 10 };

/// watch 57 of player 624 with a guard, its record 0; burglary 60 of player 623, record 1; a watch 58 of 623, record 2
fn watchWorld(t: *world.TestWorld) struct { w: world.World, watch: world.Event } {
    _ = sim_apply.testWorld(t);
    const watch = t.addWatch(0, 57, 624, .{ no, 900, no, no });
    _ = t.addAttack(1, 60, 623);
    _ = t.addWatch(2, 58, 623, .{ 901, no, no, no });
    t.setClock(clock);
    return .{ .w = t.world(), .watch = watch };
}

test "apply: binds a free watch to the attack, due bind_minutes from now" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, bind(57, 60, 623));
    try testing.expectEqual(@as(?world.EventId, @fromBackingInt(60)), s.watch.patrolWait());
    try testing.expectEqual(clock.later(bind_minutes, 0), s.watch.end());
    // the first claim wins: a second one, even of the same attack, finds the watch bound
    try testing.expectError(error.Bound, sim_apply.apply(&s.w, p624, bind(57, 61, 625)));
    try testing.expectError(error.Bound, sim_apply.apply(&s.w, p623, bind(57, 60, 623)));
    try testing.expectEqual(@as(?world.EventId, @fromBackingInt(60)), s.watch.patrolWait());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    const unguarded = t.addWatch(3, 59, 624, .{ no, no, no, no });
    const before = t.eventsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(999), bind(57, 60, 623)));
    try testing.expectError(error.NoEvent, sim_apply.apply(&s.w, p623, bind(99, 60, 623)));
    try testing.expectError(error.NotWatch, sim_apply.apply(&s.w, p623, bind(60, 60, 623)));
    // the attacker's own watch does not catch it
    try testing.expectError(error.OwnWatch, sim_apply.apply(&s.w, p623, bind(58, 60, 623)));
    try testing.expectError(error.NoGuard, sim_apply.apply(&s.w, p623, bind(59, 60, 623)));
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    unguarded.setPatrolWait(@fromBackingInt(70));
    const bound = t.eventsBytes();
    try testing.expectError(error.Bound, sim_apply.apply(&s.w, p623, bind(59, 60, 623)));
    try testing.expectEqualSlices(u8, &bound, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = watchWorld(&t);
    s.watch.setEnd(clock);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = bind(57, 60, 623).watch_bind;
    const p = s.w.player(p623).?;
    try f.writeApplied(p623, try f.apply(&s.w, p), &out);
    const want = "pcmd: watch bind by 623 watch 57 attack 60: end 6:55:10 -> 7:03:10";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.Bound, &out);
    try testing.expectEqualStrings("pcmd: watch bind by 624 watch 57 attack 60 refused: Bound", out.buffered());
}
