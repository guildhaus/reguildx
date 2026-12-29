//! The profession window's command: the issuing player's profession. Its job becomes the title the player holds in the
//! profession (World.heldTitle) or else the profession's first (World.firstTitle), as lcamt.c ai_ProfessionJob, for
//! the action points ai_ProfessionCost asks: Profession.cost_held for a profession whose title the player holds,
//! else Profession.cost_new. Refused for the profession whose title is the player's job, whose button
//! ai_ChangeProfessionWindow disables (so a player without a job finds every one disabled), and without the action
//! points, as sv_CheckActionPoints refuses. Not checked here: the master's exam that blocks the window (he_FindEvent of
//! HE_MEISTER_BESTANDEN), an event, and the events are no state known equal on every machine (netsum.c does not cover
//! them); the issuing machine checks it. The original sent the job (cm_SendSetJob, whose handler also chose the
//! portrait again, gm_ChooseHeadIcon, which gives a character with its own name and a picture, as a player has, that
//! picture back: its head record is its own name's, whose heads are the picture) and the action points
//! (cm_SendApDelta).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const ChangeProfession = @This();

profession: world.Profession,

// ---- the wire: [0] the profession's title group ------------------------------------------------------------------

pub const arg_count = 1;

pub fn encode(cp: ChangeProfession, args: *[arg_count]i32) void {
    args[0] = cp.profession.group;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!ChangeProfession {
    return .{ .profession = world.Profession.fromInt(args[0]) orelse return error.BadValue };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ OwnProfession, NoActionPoints, NoTitle };

pub const Effect = struct {
    player: world.Player,
    job: world.Title,
    action_points: i32,
};

pub fn apply(cp: ChangeProfession, w: *const world.World, p: world.Player) ApplyError!Effect {
    const held = w.heldTitle(p, cp.profession);
    if (held == p.job()) return error.OwnProfession;
    const cost: i32 = if (held != .none) world.Profession.cost_held else world.Profession.cost_new;
    if (p.actionPoints() < cost) return error.NoActionPoints;
    const job = if (held != .none) held else w.firstTitle(cp.profession) orelse return error.NoTitle;
    const effect: Effect = .{ .player = p, .job = p.job(), .action_points = p.actionPoints() };
    w.setJob(p, job);
    p.setActionPoints(.clamp(effect.action_points - cost));
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(cp: ChangeProfession, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: profession by {d} group {d} refused: {s}", .{
        @backingInt(issuer), cp.profession.group, @errorName(err),
    });
}

pub fn writeApplied(cp: ChangeProfession, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const p = e.player;
    try out.print("pcmd: profession by {d} (character {d}) group {d}: job {d} -> {d}, action points {d} -> {d}", .{
        @backingInt(issuer), @backingInt(p.id()), cp.profession.group, @backingInt(e.job), @backingInt(p.job()),
        e.action_points,     p.actionPoints(),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.change_profession);
const Profession = world.Profession;

fn change(group: u8) command.Command {
    return .{ .change_profession = .{ .profession = .{ .group = group } } };
}

fn message(group: u8) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = change(group) };
}

test "encode: the wire layout" {
    const w = command.encode(message(Profession.last));
    try testing.expectEqualSlices(i32, &.{ kind, 623, Profession.last }, w[0..3]);
    for (w[3..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (Profession.first..Profession.last + 1) |g| {
        const m = message(@intCast(g));
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623 }));
    for ([_]i32{ Profession.first - 1, Profession.last + 1, -1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));
const slot = world.max_player_records - 1;
// two professions and titles of them: any below Profession.last and world.titles
const prof_a: u8 = Profession.last;
const prof_b: u8 = Profession.last - 1;
const a_first: u8 = world.titles - 1;
const a_second: u8 = world.titles - 2;
const b_first: u8 = world.titles - 3;
const b_second: u8 = world.titles - 4;

/// player 623 holds the title b_second of prof_b as its job, with a record and Profession.cost_new action points
fn professionWorld(t: *world.TestWorld) struct { w: world.World, p: world.Player } {
    const s = sim_apply.testWorld(t);
    const p = s.w.player(p623).?;
    t.addTitle(a_first, prof_a);
    t.addTitle(a_second, prof_a);
    t.addTitle(b_first, prof_b);
    t.setRecordJob(p, slot, b_second, prof_b);
    t.setJob(p, b_second, prof_b);
    t.setJobDays(p, Profession.cost_new);
    t.setActionPoints(p, Profession.cost_new);
    return .{ .w = s.w, .p = p };
}

test "apply: a new profession's first title for cost_new, the job left in the record" {
    var t: world.TestWorld = .{};
    const s = professionWorld(&t);
    const e = try sim_apply.apply(&s.w, p623, change(prof_a));
    try testing.expectEqual(@as(world.Title, @fromBackingInt(b_second)), e.change_profession.job);
    try testing.expectEqual(@as(i32, Profession.cost_new), e.change_profession.action_points);
    try testing.expectEqual(@as(world.Title, @fromBackingInt(a_first)), s.p.job());
    try testing.expectEqual(@as(i32, 0), s.p.actionPoints());
    try testing.expectEqual(@as(i32, 0), s.p.jobDays());
    try testing.expectEqual(b_second, t.recordJob(slot, prof_b));
    try testing.expectEqual(a_first, t.recordJob(slot, prof_a));
}

test "apply: a profession whose title the player holds, for cost_held; the points kept in range" {
    var t: world.TestWorld = .{};
    const s = professionWorld(&t);
    t.setRecordJob(s.p, slot, a_second, prof_a);
    t.setActionPoints(s.p, world.ActionPoints.max + Profession.cost_held + 1);
    _ = try sim_apply.apply(&s.w, p623, change(prof_a));
    try testing.expectEqual(@as(world.Title, @fromBackingInt(a_second)), s.p.job());
    try testing.expectEqual(@as(i32, world.ActionPoints.max), s.p.actionPoints());
    // back to the other one, held too, for exactly its cost
    t.setActionPoints(s.p, Profession.cost_held);
    _ = try sim_apply.apply(&s.w, p623, change(prof_b));
    try testing.expectEqual(@as(world.Title, @fromBackingInt(b_second)), s.p.job());
    try testing.expectEqual(@as(i32, 0), s.p.actionPoints());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = professionWorld(&t);
    const before = t.charsAndRecordsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), change(prof_a)));
    // the own profession; a profession without a title held, as the jobless player's
    try testing.expectError(error.OwnProfession, sim_apply.apply(&s.w, p623, change(prof_b)));
    try testing.expectError(error.OwnProfession, sim_apply.apply(&s.w, p624, change(prof_a)));
    // one point short; a group without titles
    t.setActionPoints(s.p, Profession.cost_new - 1);
    const short = t.charsAndRecordsBytes();
    try testing.expectError(error.NoActionPoints, sim_apply.apply(&s.w, p623, change(prof_a)));
    try testing.expectEqualSlices(u8, &short, &t.charsAndRecordsBytes());
    t.setActionPoints(s.p, Profession.cost_new);
    try testing.expectError(error.NoTitle, sim_apply.apply(&s.w, p623, change(Profession.first)));
    try testing.expectEqualSlices(u8, &before, &t.charsAndRecordsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = professionWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const cp = change(prof_a).change_profession;
    try cp.writeApplied(p623, try cp.apply(&s.w, s.p), &out);
    const applied = "pcmd: profession by 623 (character 1) group {d}: job {d} -> {d}, action points {d} -> 0";
    const args = .{ prof_a, b_second, a_first, Profession.cost_new };
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, applied, args), out.buffered());
    out = .fixed(&buf);
    try testing.expectError(error.OwnProfession, cp.apply(&s.w, s.p));
    try cp.writeRefused(p623, error.OwnProfession, &out);
    const refused = "pcmd: profession by 623 group {d} refused: OwnProfession";
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, refused, .{prof_a}), out.buffered());
}
