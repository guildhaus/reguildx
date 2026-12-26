//! A player's spending, booked on its line of his round report (RoundFigures): the upgrades (lc.c's upgrade
//! window), renovations (lcdom.c ai_RenovationWindow), loans repaid (lc.c ai_RepayLoan), the dark deeds (the
//! cabinet's spies, lcdom.c's bribe) and the other purchases (lcdom.c's new cart and store orders). The original
//! added the sum in place on the player's machine alone, which cleared it at its own round report; every machine
//! books it on arrival and clears it at the day end (main.c main_CloseRoundFigures), so the lines are shared
//! state. Only the issuer's own record: each window booked the player's. The windows book it whether or not their
//! payment then goes through, as the original's did (only the store order waits for its payment first).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const RoundSpending = @This();

line: world.Spending,
amount: world.Spent,

// ---- the wire: [0] the line, [1] the sum ---------------------------------------------------------------------

pub const arg_count = 2;

pub fn encode(f: RoundSpending, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.line);
    args[1] = f.amount.units;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!RoundSpending {
    return .{
        .line = std.enums.fromInt(world.Spending, args[0]) orelse return error.BadValue,
        .amount = world.Spent.fromInt(args[1]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{NoRecord};

pub const Effect = struct {
    figures: world.RoundFigures,
    line: world.Spending,
    before: i32,
};

pub fn apply(f: RoundSpending, w: *const world.World, p: world.Player) ApplyError!Effect {
    const r = w.roundFigures(p) orelse return error.NoRecord;
    const effect: Effect = .{ .figures = r, .line = f.line, .before = r.spent(f.line) };
    r.book(f.line, f.amount);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(
    f: RoundSpending,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: round spending by {d} {s} {d} refused: {s}", .{
        @backingInt(issuer), @tagName(f.line), f.amount.units, @errorName(err),
    });
}

/// The line before and after.
pub fn writeApplied(_: RoundSpending, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: round spending by {d} {s} {d} -> {d}", .{
        @backingInt(issuer), @tagName(e.line), e.before, e.figures.spent(e.line),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.round_spending);
const upgrade: i32 = @backingInt(world.Spending.upgrade);
const other: i32 = @backingInt(world.Spending.other);

fn book(line: world.Spending, amount: i32) command.Command {
    return .{ .round_spending = .{ .line = line, .amount = world.Spent.fromInt(amount).? } };
}

fn message(line: world.Spending, amount: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = book(line, amount) };
}

test "the lines: AI_SPENT_KINDS of them" {
    try testing.expectEqual(world.Spending.count, @typeInfo(world.Spending).@"enum".field_names.len);
}

test "encode: the wire layout" {
    const w = command.encode(message(.other, 1200));
    try testing.expectEqualSlices(i32, &.{ kind, 623, other, 1200 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{
        message(.upgrade, 1), message(.renovation, 40),              message(.repaid, 5000),
        message(.dark, 77),   message(.other, std.math.maxInt(i32)),
    };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, upgrade }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, world.Spending.count, 10 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, -1, 10 }));
    // a sum is above 0
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, upgrade, 0 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, upgrade, -5 }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, player 624 with the record 3; player 623 without one
fn recordWorld(t: *world.TestWorld) world.World {
    const s = sim_apply.testWorld(t);
    t.setRecord(s.w.player(p624).?, 3);
    return t.world();
}

test "apply: adds the sum to the issuer's line, the other lines unchanged" {
    var t: world.TestWorld = .{};
    const w = recordWorld(&t);
    const r = w.roundFigures(w.player(p624).?).?;
    const e = try sim_apply.apply(&w, p624, book(.renovation, 40));
    try testing.expectEqual(0, e.round_spending.before);
    _ = try sim_apply.apply(&w, p624, book(.renovation, 2));
    try testing.expectEqual(42, r.spent(.renovation));
    inline for (.{ .upgrade, .repaid, .dark, .other }) |l| try testing.expectEqual(0, r.spent(l));
    _ = try sim_apply.apply(&w, p624, book(.other, 7));
    try testing.expectEqual(7, r.spent(.other));
}

test "apply: wraps as the original's int did" {
    var t: world.TestWorld = .{};
    const w = recordWorld(&t);
    _ = try sim_apply.apply(&w, p624, book(.dark, std.math.maxInt(i32)));
    _ = try sim_apply.apply(&w, p624, book(.dark, 1));
    try testing.expectEqual(std.math.minInt(i32), w.roundFigures(w.player(p624).?).?.spent(.dark));
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const w = recordWorld(&t);
    const before = t.charsAndRecordsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&w, @fromBackingInt(@intCast(999)), book(.upgrade, 5)));
    try testing.expectError(error.NoRecord, sim_apply.apply(&w, p623, book(.upgrade, 5)));
    try testing.expectEqualSlices(u8, &before, &t.charsAndRecordsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const w = recordWorld(&t);
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = book(.upgrade, 300).round_spending;
    try f.writeApplied(p624, try f.apply(&w, w.player(p624).?), &out);
    try testing.expectEqualStrings("pcmd: round spending by 624 upgrade 0 -> 300", out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NoRecord, &out);
    try testing.expectEqualStrings("pcmd: round spending by 623 upgrade 300 refused: NoRecord", out.buffered());
}
