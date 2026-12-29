//! A courtship round's gift: the courtship window's buttons (lcamt.c ai_CourtshipWindow), which it shows the courting
//! player while his courtship's round drew its three gifts and waits for one. A gift costs its price, paid by the
//! player to none (the original's cm_SendMoveGoods), and counts rounds by its pick above the partner's level; the gift
//! that reaches the courtship's rounds makes it due a minute on. The close button, no gift, closes the round alone.
//!
//! Compare and set: the original sent the record whole (cm_SendExSetHE), which could undo what the courtship's run
//! changed meanwhile; this sets only the round's fields, and only while the round still waits for its gift, so a
//! second click or one after the round moved on is refused on every machine alike.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const CourtshipGift = @This();

event: world.EventId,
/// null: the close button
gift: ?world.PairGift,

// ---- the wire: [0] the event, [1] the gift, -1 none ----------------------------------------------------------------

pub const arg_count = 2;

const no_gift: i32 = -1;

pub fn encode(f: CourtshipGift, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.event);
    args[1] = if (f.gift) |g| g.index else no_gift;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!CourtshipGift {
    const gift: ?world.PairGift = if (args[1] == no_gift) null else world.PairGift.fromInt(args[1]) orelse
        return error.BadValue;
    return .{ .event = @fromBackingInt(args[0]), .gift = gift };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoEvent, NotCourtship, NotCourting, Stale, NoPartner, NoInventory, BadPrice } ||
    world.World.MoneyError;

pub const Effect = struct {
    event: world.Event,
    round: i8,
    end: world.Time,
    money: Change,

    const Change = struct { before: i32, after: i32 };
};

/// The rounds a gift of the pick counts with the partner's level (lcamt.c ai_CourtshipWindow): (pick - level) / 9 *
/// 3 + 0.5, truncated, none below 0, at most courtship_gift_rounds.
pub fn giftRounds(pick: u8, level: u8) i8 {
    const left: f32 = @floatFromInt(@as(i32, pick) - level);
    const gain: i32 = @intFromFloat(@max(left * world.courtship_gift_scale, 0) * world.courtship_gift_rounds + 0.5);
    return @intCast(std.math.clamp(gain, 0, world.courtship_gift_rounds));
}

pub fn apply(f: CourtshipGift, w: *const world.World, p: world.Player) ApplyError!Effect {
    const e = w.event(f.event) orelse return error.NoEvent;
    if (!e.isCourtship()) return error.NotCourtship;
    if (e.partner1() != p.netId()) return error.NotCourting;
    if (e.stage() != world.courtship_rounds or !e.pairDrawn()) return error.Stale;
    const holder = w.inventory(p.id()) orelse return error.NoInventory;
    const effect: Effect = .{
        .event = e,
        .round = e.pairRound(),
        .end = e.end(),
        .money = .{ .before = w.money(holder), .after = w.money(holder) },
    };
    if (f.gift) |g| {
        const partner = w.person(e.partner2()) orelse return error.NoPartner;
        const price = world.Money.fromInt(e.pairPrice(g)) orelse return error.BadPrice;
        try w.moveMoney(holder, null, price);
        const round = e.pairRound() +% giftRounds(e.pairPick(g), partner.level());
        e.setPairRound(round);
        if (round >= e.pairRounds()) e.setEnd(w.now().later(world.courtship_gift_minutes, 0));
    }
    e.setPairDrawn(false);
    var out = effect;
    out.money.after = w.money(holder);
    return out;
}

// ---- the trace ------------------------------------------------------------------------------------------------

/// -1: the close button
fn giftNumber(g: ?world.PairGift) i32 {
    return if (g) |v| v.index else no_gift;
}

pub fn writeRefused(
    f: CourtshipGift,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: courtship gift by {d} event {d} gift {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.event), giftNumber(f.gift), @errorName(err),
    });
}

pub fn writeApplied(f: CourtshipGift, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const ev = e.event;
    try out.print("pcmd: courtship gift by {d} event {d} gift {d}: round {d} -> {d} of {d}, end {f} -> {f}, " ++
        "money {d} -> {d}", .{
        @backingInt(issuer), @backingInt(f.event), giftNumber(f.gift), e.round,        ev.pairRound(),
        ev.pairRounds(),     e.end,                ev.end(),           e.money.before, e.money.after,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.courtship_gift);

fn giftOf(event: i32, gift: ?u8) command.Command {
    return .{ .courtship_gift = .{
        .event = @fromBackingInt(event),
        .gift = if (gift) |g| world.PairGift.fromInt(g).? else null,
    } };
}

test "encode: the wire layout" {
    var w = command.encode(.{ .issuer = @fromBackingInt(623), .command = giftOf(57, 2) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 57, 2 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
    w = command.encode(.{ .issuer = @fromBackingInt(623), .command = giftOf(57, null) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, 57, no_gift }, w[0..4]);
}

test "encode and decode: a round trip" {
    for ([_]?u8{ 0, 1, 2, null }) |g| {
        const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = giftOf(57, g) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 57 }));
    for ([_]i32{ -2, world.PairGift.count, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 57, v }));
    }
}

test "giftRounds: by the pick above the level, at most the most" {
    try testing.expectEqual(@as(i8, 0), giftRounds(4, 10));
    try testing.expectEqual(@as(i8, 0), giftRounds(10, 10));
    // 1 / 9 * 3 + 0.5 = 0.83
    try testing.expectEqual(@as(i8, 0), giftRounds(11, 10));
    // 2 / 9 * 3 + 0.5 = 1.17
    try testing.expectEqual(@as(i8, 1), giftRounds(12, 10));
    try testing.expectEqual(@as(i8, 2), giftRounds(16, 10));
    try testing.expectEqual(world.courtship_gift_rounds, giftRounds(255, 0));
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const clock: world.Time = .{ .year = 2, .hour = 9, .min = 30, .sec = 0 };
const due: world.Time = .{ .year = 3, .hour = 8, .min = 0, .sec = 0 };
const picks = [world.PairGift.count]u8{ 10, 16, 40 };
const prices = [world.PairGift.count]i32{ 100, 200, 300 };

/// player 623 (character 1) courts the character 625 (character 3, level 10) in the courtship 57, record 0: one round
/// of three held, the round's gifts drawn; the player has 250
fn courtWorld(t: *world.TestWorld) struct { w: world.World, e: world.Event, p: world.Player } {
    _ = sim_apply.testWorld(t);
    const partner = t.addPerson(3, 625, 1);
    t.setLevel(partner, 10);
    const e = t.addCourtship(0, 57, 623, 625, 1, 3, picks, prices);
    e.setEnd(due);
    t.setClock(clock);
    const w = t.world();
    const p = w.player(p623).?;
    _ = t.addMoney(0, .{ .player = p }, 250);
    return .{ .w = w, .e = e, .p = p };
}

test "apply: a gift pays its price and counts its rounds" {
    var t: world.TestWorld = .{};
    const s = courtWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, giftOf(57, 1));
    try testing.expectEqual(@as(i8, 3), s.e.pairRound());
    try testing.expect(!s.e.pairDrawn());
    // the rounds reached: due a minute on
    try testing.expectEqual(clock.later(world.courtship_gift_minutes, 0), s.e.end());
    try testing.expectEqual(@as(i32, 50), s.w.money(.{ .player = s.p }));
}

test "apply: a gift below the rounds keeps the end; the close button closes the round alone" {
    var t: world.TestWorld = .{};
    const s = courtWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, giftOf(57, 0));
    try testing.expectEqual(@as(i8, 1), s.e.pairRound());
    try testing.expectEqual(due, s.e.end());
    try testing.expectEqual(@as(i32, 150), s.w.money(.{ .player = s.p }));
    s.e.setPairDrawn(true);
    _ = try sim_apply.apply(&s.w, p623, giftOf(57, null));
    try testing.expect(!s.e.pairDrawn());
    try testing.expectEqual(@as(i8, 1), s.e.pairRound());
    try testing.expectEqual(@as(i32, 150), s.w.money(.{ .player = s.p }));
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = courtWorld(&t);
    _ = t.addAttack(1, 60, 623);
    const before = t.eventsBytes();
    const objects = t.objectsAndCountersBytes();
    try testing.expectError(error.NoEvent, sim_apply.apply(&s.w, p623, giftOf(99, 0)));
    try testing.expectError(error.NotCourtship, sim_apply.apply(&s.w, p623, giftOf(60, 0)));
    try testing.expectError(error.NotCourting, sim_apply.apply(&s.w, p624, giftOf(57, 0)));
    // the third gift costs more than the player has
    try testing.expectError(error.NoMoney, sim_apply.apply(&s.w, p623, giftOf(57, 2)));
    try testing.expectEqualSlices(u8, &before, &t.eventsBytes());
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
    // the round paid: a second click finds it closed
    _ = try sim_apply.apply(&s.w, p623, giftOf(57, null));
    const closed = t.eventsBytes();
    try testing.expectError(error.Stale, sim_apply.apply(&s.w, p623, giftOf(57, 0)));
    try testing.expectEqualSlices(u8, &closed, &t.eventsBytes());
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = courtWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = giftOf(57, 0).courtship_gift;
    try f.writeApplied(p623, try f.apply(&s.w, s.p), &out);
    const want = "pcmd: courtship gift by 623 event 57 gift 0: round 1 -> 1 of 3, end 8:00:00 -> 8:00:00, " ++
        "money 250 -> 150";
    try testing.expectEqualStrings(want, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotCourting, &out);
    try testing.expectEqualStrings("pcmd: courtship gift by 624 event 57 gift 0 refused: NotCourting", out.buffered());
}
