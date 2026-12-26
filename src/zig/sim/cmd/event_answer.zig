//! A question's answer (docs/lockstep.md, the questions): a shared kind's record asks its character, a human, in a
//! window that only his machine opens (he.c he_RunQuestionWindow); its click sends this command, and every machine
//! marks the record answered and due at the arrival, so that its run handler acts on the answer in the events'
//! region (include/he.h HE_QUESTION_ASKING). The answer is the window's button: yes, no, or another click that
//! dismisses it.
//!
//! Compare and set: the record must still wait in the stage the window showed, its asking one, so a second answer or
//! one that comes after the record moved on (answered, timed out and freed) is refused on every machine alike. Only
//! the asked character's player may answer, as only his machine opens the window.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const EventAnswer = @This();

event: world.EventId,
/// the record's stage the window showed
stage: i32,
answer: world.Answer,

// ---- the wire: [0] the event, [1] the stage, [2] the answer ---------------------------------------------------

pub const arg_count = 3;

pub fn encode(f: EventAnswer, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.event);
    args[1] = f.stage;
    args[2] = @backingInt(f.answer);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!EventAnswer {
    return .{
        .event = @fromBackingInt(args[0]),
        .stage = args[1],
        .answer = std.enums.fromInt(world.Answer, args[2]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoEvent, NotQuestion, NotAsked, Stale, NotAsking };

pub const Effect = struct {
    event: world.Event,
    stage: i32,
    end: world.Time,
};

pub fn apply(f: EventAnswer, w: *const world.World, p: world.Player) ApplyError!Effect {
    const e = w.event(f.event) orelse return error.NoEvent;
    if (e.question() == null) return error.NotQuestion;
    if (e.character() != p.netId()) return error.NotAsked;
    if (e.stage() != f.stage) return error.Stale;
    if (f.stage != world.question_asking) return error.NotAsking;
    const effect: Effect = .{ .event = e, .stage = e.stage(), .end = e.end() };
    e.answer(f.answer, w.now());
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: EventAnswer, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: event answer by {d} event {d} stage {d} answer {s} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.event), f.stage, @tagName(f.answer), @errorName(err),
    });
}

pub fn writeApplied(f: EventAnswer, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: event answer by {d} event {d} stage {d} answer {s}: stage {d} -> {d}, end {f} -> {f}", .{
        @backingInt(issuer), @backingInt(f.event), f.stage, @tagName(f.answer),
        e.stage,             e.event.stage(),      e.end,   e.event.end(),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.event_answer);
const asking = world.question_asking;

fn answerOf(event: i32, stage: i32, a: world.Answer) command.Command {
    return .{ .event_answer = .{ .event = @fromBackingInt(event), .stage = stage, .answer = a } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = answerOf(57, asking, .no) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 57, asking, @backingInt(world.Answer.no) }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for ([_]world.Answer{ .yes, .no, .dismiss }) |a| {
        const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = answerOf(57, asking, a) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 57, asking }));
    for ([_]i32{ -1, 3, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 57, asking, v }));
    }
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 1, .hour = 16, .min = 2, .sec = 0 };
const later: world.Time = .{ .year = 1, .hour = 19, .min = 0, .sec = 0 };

/// the protection question 57 to player 623, record 0; the feast invitation 58 to player 624, record 1; a burglary
/// 60 of player 623, record 2
fn questionWorld(t: *world.TestWorld) struct { w: world.World, protection: world.Event, feast: world.Event } {
    _ = sim_apply.testWorld(t);
    const protection = t.addQuestion(0, 57, .protection, 623);
    const feast = t.addQuestion(1, 58, .feast_invitation, 624);
    _ = t.addAttack(2, 60, 623);
    protection.setEnd(later);
    feast.setEnd(later);
    t.setClock(clock);
    return .{ .w = t.world(), .protection = protection, .feast = feast };
}

test "apply: the asked player's answer marks the question answered, due now" {
    var t: world.TestWorld = .{};
    const s = questionWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, answerOf(57, asking, .yes));
    try testing.expectEqual(world.question_answered + @backingInt(world.Answer.yes), s.protection.stage());
    try testing.expectEqual(clock, s.protection.end());
    _ = try sim_apply.apply(&s.w, p624, answerOf(58, asking, .dismiss));
    try testing.expectEqual(world.question_answered + @backingInt(world.Answer.dismiss), s.feast.stage());
    // the first answer wins: a second one finds the question answered
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, answerOf(57, asking, .no)));
    try testing.expectEqual(world.question_answered + @backingInt(world.Answer.yes), s.protection.stage());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = questionWorld(&t);
    const before = t.eventsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(999), answerOf(57, asking, .yes)));
    try testing.expectError(error.NoEvent, sim_apply.apply(&s.w, p623, answerOf(99, asking, .yes)));
    try testing.expectError(error.NotQuestion, sim_apply.apply(&s.w, p623, answerOf(60, asking, .yes)));
    // another player's question
    try testing.expectError(error.NotAsked, sim_apply.apply(&s.w, p624, answerOf(57, asking, .yes)));
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, answerOf(57, 0, .yes)));
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    // a record in another stage than the asking one takes no answer, though the stage is the one sent
    s.protection.answer(.no, clock);
    const answered = t.eventsBytes();
    const stage = s.protection.stage();
    try testing.expectError(error.NotAsking, sim_apply.apply(&s.w, p623, answerOf(57, stage, .yes)));
    try testing.expectEqualSlices(u8, &answered, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = questionWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = answerOf(57, asking, .no).event_answer;
    const p = s.w.player(p623).?;
    try f.writeApplied(p623, try f.apply(&s.w, p), &out);
    const want = "pcmd: event answer by 623 event 57 stage 1 answer no: stage 1 -> 65, end 19:00:00 -> 16:02:00";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotAsked, &out);
    const refused = "pcmd: event answer by 624 event 57 stage 1 answer no refused: NotAsked";
    try testing.expectEqualStrings(refused, out.buffered());
}
