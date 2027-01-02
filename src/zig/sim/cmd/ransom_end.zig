//! The kidnapping room's kidnap button (crimewin.c ai_KidnapStart): before it offers a new kidnapping it ends the
//! guild's ransoms whose characters are held no more or gone, so that their runs at the day's end release and free
//! them (he_c.c he_RunRansom). The rule is the window's: only who works the guild clicks it, not while its master
//! runs it (sv_CheckCharacterFlag) nor while the guild's kidnapping runs. The ransoms go in the table's order, and
//! one whose character is held yet stops it: those before it are ended, as the window ended them before it showed its
//! refusal, and the effect names the character held.
//!
//! The original sent each ransom's record whole as at the click (cm_SendExSetHE), which could undo what its run
//! changed meanwhile; of each only the stage and the end change, and a ransom already ended is left as it is.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const RansomEnd = @This();

guild: world.BuildingId,

// ---- the wire: [0] the guild ------------------------------------------------------------------------------------

pub const arg_count = 1;

pub fn encode(f: RansomEnd, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.guild);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!RansomEnd {
    return .{ .guild = @fromBackingInt(args[0]) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotGuild, NotWorker, MasterRuns, Kidnapping, NoRansom };

pub const Effect = struct {
    /// the first ransom ended; null: none
    first: ?world.Event,
    ended: u32,
    /// the character held yet whose ransom stopped it; null: none
    held: ?world.NetId,
};

pub fn apply(f: RansomEnd, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.guild) orelse return error.NoBuilding;
    if (!w.isThievesGuild(b)) return error.NotGuild;
    if (!w.worksBuilding(b, p)) return error.NotWorker;
    if (w.buildingMaster(b)) |m| {
        if (m.workOrder(.active)) return error.MasterRuns;
    }
    if (w.guildKidnap(b) != null) return error.Kidnapping;
    if (!hasWork(w, b)) return error.NoRansom;
    var effect: Effect = .{ .first = null, .ended = 0, .held = null };
    const now = w.now();
    var it = w.guildRansoms(b);
    while (it.next()) |e| {
        if (heldVictim(w, e)) |q| {
            effect.held = q;
            break;
        }
        if (e.isEnded()) continue;
        e.endNow(now);
        if (effect.first == null) effect.first = e;
        effect.ended += 1;
    }
    return effect;
}

/// the ransom's character when it is held yet
fn heldVictim(w: *const world.World, e: world.Event) ?world.NetId {
    const q = w.person(e.ransomVictim()) orelse return null;
    return if (q.heldRounds() > 0) q.netId() else null;
}

/// whether a ransom to end or one of a character held yet is the guild's
fn hasWork(w: *const world.World, b: world.Building) bool {
    var it = w.guildRansoms(b);
    while (it.next()) |e| {
        if (heldVictim(w, e) != null or !e.isEnded()) return true;
    }
    return false;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(
    f: RansomEnd,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: ransom end by {d} guild {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.guild), @errorName(err),
    });
}

pub fn writeApplied(f: RansomEnd, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: ransom end by {d} guild {d}: {d} ended", .{
        @backingInt(issuer), @backingInt(f.guild), e.ended,
    });
    if (e.first) |x| try out.print(", the first {d}", .{@backingInt(x.id())});
    if (e.held) |q| try out.print(", stopped by {d} held", .{@backingInt(q)});
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.ransom_end);

fn endAt(guild: i32) command.Command {
    return .{ .ransom_end = .{ .guild = @fromBackingInt(guild) } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = endAt(430) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 430 }, w[0..3]);
    for (w[3..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = endAt(430) };
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses a short message" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623 }));
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 2, .hour = 9, .min = 30, .sec = 0 };

const Guild = struct {
    w: world.World,
    guild: world.Building,
    free: world.Event,
    held: world.Event,
    gone: world.Event,
};

/// player 623 (character 1) owns and works the guild 430 (record 2), whose ransoms are 57 (record 0) of the
/// character 900, held no more, 59 (record 1) of the character 902, held no more, and 58 (record 2) of a character
/// that is gone
fn guildWorld(t: *world.TestWorld) Guild {
    _ = sim_apply.testWorld(t);
    const guild = t.addBuilding(2, 430, @fromBackingInt(1), 100, 2);
    t.makeGuild(guild);
    _ = t.addPerson(3, 900, 0);
    _ = t.addPerson(0, 902, 0);
    const free = t.addRansom(0, 57, guild, 900);
    const held = t.addRansom(1, 59, guild, 902);
    const gone = t.addRansom(2, 58, guild, 901);
    t.setClock(clock);
    const w = t.world();
    t.giveGuildJob(w.player(p623).?);
    return .{ .w = w, .guild = guild, .free = free, .held = held, .gone = gone };
}

test "apply: the ransoms of characters held no more or gone end now" {
    var t: world.TestWorld = .{};
    const s = guildWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, endAt(430));
    for ([_]world.Event{ s.free, s.held, s.gone }) |e| {
        try testing.expect(e.isEnded());
        try testing.expectEqual(clock, e.end());
    }
}

test "apply: a character held yet stops it: the ransoms before it end, those after it stay" {
    var t: world.TestWorld = .{};
    const s = guildWorld(&t);
    const victim: world.NetId = @fromBackingInt(902);
    s.w.person(victim).?.setHeldRounds(2);
    const e = try sim_apply.apply(&s.w, p623, endAt(430));
    try testing.expect(s.free.isEnded());
    try testing.expect(!s.held.isEnded());
    try testing.expect(!s.gone.isEnded());
    try testing.expectEqual(@as(u32, 1), e.ransom_end.ended);
    try testing.expectEqual(@as(?world.NetId, victim), e.ransom_end.held);
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try endAt(430).ransom_end.writeApplied(p623, e.ransom_end, &out);
    const want = "pcmd: ransom end by 623 guild 430: 1 ended, the first 57, stopped by 902 held";
    try testing.expectEqualStrings(want, out.buffered());
    // held first: nothing ended, the outcome still the character held
    const again = try sim_apply.apply(&s.w, p623, endAt(430));
    try testing.expectEqual(@as(u32, 0), again.ransom_end.ended);
    try testing.expectEqual(@as(?world.NetId, victim), again.ransom_end.held);
    try testing.expect(!s.gone.isEnded());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = guildWorld(&t);
    _ = t.addBuilding(3, 440, @fromBackingInt(1), 100, 2);
    const events = t.eventsBytes();
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, endAt(999)));
    try testing.expectError(error.NotGuild, sim_apply.apply(&s.w, p623, endAt(440)));
    try testing.expectError(error.NotWorker, sim_apply.apply(&s.w, p624, endAt(430)));
    _ = t.addKidnap(3, 60, s.guild);
    const kidnapping = t.eventsBytes();
    try testing.expectError(error.Kidnapping, sim_apply.apply(&s.w, p623, endAt(430)));
    try testing.expectEqualSlices(u8, &kidnapping, &t.eventsBytes());
    t.freeEvent(3);
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    _ = try sim_apply.apply(&s.w, p623, endAt(430));
    const ended = t.eventsBytes();
    try testing.expectError(error.NoRansom, sim_apply.apply(&s.w, p623, endAt(430)));
    try testing.expectEqualSlices(u8, &ended, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = guildWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = endAt(430).ransom_end;
    try f.writeApplied(p623, try f.apply(&s.w, s.w.player(p623).?), &out);
    try testing.expectEqualStrings("pcmd: ransom end by 623 guild 430: 3 ended, the first 57", out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotWorker, &out);
    try testing.expectEqualStrings("pcmd: ransom end by 624 guild 430 refused: NotWorker", out.buffered());
}
