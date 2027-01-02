//! The kidnapping room's escape (crimewin.c ai_HostageEscape, its name plate shown to the guild's hostage while held):
//! the attempt costs twice the rounds the player is held yet in action points and succeeds below a chance of the
//! player's stealth, combat and rhetoric skills times 0.2, plus 0.15. Freed, the guild holds nobody, its ransom of the
//! player ends (he_c.c he_RunRansom then frees it), the player is held no more and walks out; the news tell the
//! player and the guild's owner either way (World.escapeHostage).
//!
//! The original drew the outcome on the issuer's machine and sent the ransom's record whole as at the click
//! (cm_SendExSetHE), which could undo what the ransom's run changed meanwhile; every machine draws it alike from the
//! simulation's generator, and of the ransom only the stage and the end change.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const HostageEscape = @This();

guild: world.BuildingId,

/// the action points an attempt costs for each round the player is held yet
pub const cost_per_round = 2;
/// the chance's share of the three skills' sum, and its base
pub const skill_share: f32 = 0.2;
pub const base_chance: f32 = 0.15;

// ---- the wire: [0] the guild ------------------------------------------------------------------------------------

pub const arg_count = 1;

pub fn encode(f: HostageEscape, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.guild);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!HostageEscape {
    return .{ .guild = @fromBackingInt(args[0]) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotGuild, NotHostage, NotHeld, NoActionPoints };

pub const Effect = struct {
    player: world.Player,
    freed: bool,
    /// the ransom ended; null: none found
    ransom: ?world.Event,
    action_points: i32,
};

pub fn apply(f: HostageEscape, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.guild) orelse return error.NoBuilding;
    if (!w.isThievesGuild(b)) return error.NotGuild;
    if (b.hostage() != p.netId()) return error.NotHostage;
    const held = p.person().heldRounds();
    if (held == 0) return error.NotHeld;
    const cost = @as(i32, held) * cost_per_round;
    if (p.actionPoints() < cost) return error.NoActionPoints;
    const sum = w.skill(p, .stealth) + (w.skill(p, .combat) + w.skill(p, .rhetoric));
    const chance = sum * skill_share + base_chance;
    var effect: Effect = .{ .player = p, .freed = false, .ransom = null, .action_points = p.actionPoints() };
    p.setActionPoints(.clamp(effect.action_points - cost));
    effect.freed = w.drawBelow(chance);
    if (effect.freed) {
        b.setHostage(null);
        effect.ransom = w.ransomOf(b, p.netId());
        if (effect.ransom) |e| e.endNow(w.now());
    }
    w.escapeHostage(.{ .guild = b, .player = p, .freed = effect.freed });
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(
    f: HostageEscape,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: hostage escape by {d} guild {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.guild), @errorName(err),
    });
}

pub fn writeApplied(f: HostageEscape, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const outcome = if (e.freed) "freed" else "held";
    try out.print("pcmd: hostage escape by {d} guild {d}: {s}, action points {d} -> {d}", .{
        @backingInt(issuer), @backingInt(f.guild), outcome, e.action_points, e.player.actionPoints(),
    });
    if (e.ransom) |r| try out.print(", ransom {d} ended", .{@backingInt(r.id())});
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.hostage_escape);

fn escapeFrom(guild: i32) command.Command {
    return .{ .hostage_escape = .{ .guild = @fromBackingInt(guild) } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = escapeFrom(430) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 430 }, w[0..3]);
    for (w[3..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = escapeFrom(430) };
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses a short message" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623 }));
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 2, .hour = 9, .min = 30, .sec = 0 };
const points = 2 * cost_per_round + 1;

const Hostage = struct { w: world.World, guild: world.Building, ransom: world.Event, p: world.Player };

/// player 623 (character 1) held 2 rounds by the guild 430 (record 2), its ransom 57 (record 0), with the attempt's
/// action points and one more; the guild's ransom 58 (record 1) of character 624
fn hostageWorld(t: *world.TestWorld) Hostage {
    _ = sim_apply.testWorld(t);
    const guild = t.addBuilding(2, 430, null, 100, 2);
    t.makeGuild(guild);
    guild.setHostage(p623);
    const ransom = t.addRansom(0, 57, guild, 623);
    _ = t.addRansom(1, 58, guild, 624);
    t.setClock(clock);
    const w = t.world();
    const p = w.player(p623).?;
    p.person().setHeldRounds(2);
    t.setActionPoints(p, points);
    return .{ .w = w, .guild = guild, .ransom = ransom, .p = p };
}

/// a seed whose first draw falls below the chance (below: true) or not
fn seedFor(t: *world.TestWorld, chance: f32, below: bool) void {
    var v: u32 = 0;
    while (true) : (v += 1) {
        t.seed(v);
        if (t.nextDrawBelow(chance) == below) break;
    }
}

/// the chance of the three skills all at the stored points
fn chanceAt(stored: u8) f32 {
    const s = @as(f32, @floatFromInt(stored)) * world.Skill.per_point;
    return (s + (s + s)) * skill_share + base_chance;
}

fn setSkills(p: world.Player, stored: u8) void {
    for ([_]world.Skill{ .stealth, .combat, .rhetoric }) |k| p.setSkillPoints(k, stored);
}

test "apply: freed, the guild holds nobody and its ransom of the player ends; the action points paid" {
    var t: world.TestWorld = .{};
    const s = hostageWorld(&t);
    setSkills(s.p, 100);
    seedFor(&t, chanceAt(100), true);
    const draws = t.draws();
    _ = try sim_apply.apply(&s.w, p623, escapeFrom(430));
    try testing.expectEqual(draws + 1, t.draws());
    try testing.expectEqual(@as(?world.NetId, null), s.guild.hostage());
    try testing.expect(s.ransom.isEnded());
    try testing.expectEqual(clock, s.ransom.end());
    try testing.expect(!s.w.event(@fromBackingInt(58)).?.isEnded());
    try testing.expectEqual(@as(i32, 1), s.p.actionPoints());
    try testing.expectEqual(@as(u8, 0), s.p.person().heldRounds());
    try testing.expect(t.lastEscape().?.freed);
}

test "apply: held on, only the action points paid and the news told" {
    var t: world.TestWorld = .{};
    const s = hostageWorld(&t);
    seedFor(&t, chanceAt(0), false);
    const before = t.eventsBytes();
    _ = try sim_apply.apply(&s.w, p623, escapeFrom(430));
    try testing.expectEqual(@as(?world.NetId, p623), s.guild.hostage());
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    try testing.expectEqual(@as(i32, 1), s.p.actionPoints());
    try testing.expectEqual(@as(u8, 2), s.p.person().heldRounds());
    try testing.expect(!t.lastEscape().?.freed);
}

test "apply: refusals change nothing and draw nothing" {
    var t: world.TestWorld = .{};
    const s = hostageWorld(&t);
    _ = t.addBuilding(3, 440, null, 100, 2);
    const events = t.eventsBytes();
    const chars = t.buildingsAndCharsBytes();
    const draws = t.draws();
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, escapeFrom(999)));
    try testing.expectError(error.NotGuild, sim_apply.apply(&s.w, p623, escapeFrom(440)));
    try testing.expectError(error.NotHostage, sim_apply.apply(&s.w, p624, escapeFrom(430)));
    t.setActionPoints(s.p, 2 * cost_per_round - 1);
    const poor = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoActionPoints, sim_apply.apply(&s.w, p623, escapeFrom(430)));
    try testing.expectEqualSlices(u8, &poor, &t.buildingsAndCharsBytes());
    t.setActionPoints(s.p, points);
    s.p.person().setHeldRounds(0);
    const free = t.buildingsAndCharsBytes();
    try testing.expectError(error.NotHeld, sim_apply.apply(&s.w, p623, escapeFrom(430)));
    try testing.expectEqualSlices(u8, &free, &t.buildingsAndCharsBytes());
    s.p.person().setHeldRounds(2);
    try testing.expectEqualSlices(u8, &chars, &t.buildingsAndCharsBytes());
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    try testing.expectEqual(draws, t.draws());
    try testing.expectEqual(@as(?world.World.HostageEscape, null), t.lastEscape());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = hostageWorld(&t);
    setSkills(s.p, 100);
    seedFor(&t, chanceAt(100), true);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = escapeFrom(430).hostage_escape;
    try f.writeApplied(p623, try f.apply(&s.w, s.p), &out);
    const want = "pcmd: hostage escape by 623 guild 430: freed, action points 5 -> 1, ransom 57 ended";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotHostage, &out);
    try testing.expectEqualStrings("pcmd: hostage escape by 624 guild 430 refused: NotHostage", out.buffered());
}
