//! The netsim's check of the test player's scripts (tools/netsim.zig): each script line's outcome, as its `expect`
//! says (src/zig/testplay.zig), against the network traces.
//!
//! On the issuing machine, its trace has the test player's line for every step it reached (`testplayer: "<line>"
//! (...)` or `testplayer: skipped "<line>": ...`), in the order it issues them. A player command follows as
//! `pcmd: issue ...`, then at once `pcmd: ... not issued: ...`, or, once it arrived, its outcome `pcmd: <command> by
//! <issuer> ...` among everybody's. One player's commands arrive in the order it sent them, so its n-th outcome is
//! that of its n-th command sent; the issuer is its net id, which the test player traces (`testplayer: net id`).
//! Every other machine applies the same commands in the same order: the issuer's n-th outcome in its trace must be
//! the same line. A dialog's command (testplay.Command.frame) is issued once its waits ended with the answer done:
//! `testplayer: answered "<line>": done` follows its line.

const std = @import("std");
const testplay = @import("testplay");
const Outcome = testplay.Outcome;
const Allocator = std.mem.Allocator;

pub const Line = struct {
    /// in the script file, from 1
    number: u32,
    /// as written, without its expectation
    command: []const u8,
    expect: ?Outcome,
    /// null: the game skips the line at load
    step: ?testplay.Step,
    /// the step as the test player traces it (testplay.format)
    formatted: []const u8,
};

/// the script's lines in the order the test player issues them (Script.parse), those the game skips last
pub fn scriptLines(arena: Allocator, text: []const u8) ![]Line {
    var lines: std.ArrayList(Line) = .empty;
    var parsed: usize = 0;
    var it = std.mem.splitScalar(u8, text, '\n');
    var number: u32 = 0;
    while (it.next()) |raw| {
        number += 1;
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        const e = testplay.splitExpect(line);
        var l: Line = .{ .number = number, .command = e.command, .expect = e.outcome, .step = null, .formatted = "" };
        if (parsed < testplay.max_steps) {
            if (testplay.Script.parseLine(e.command)) |step| {
                var buf: [testplay.line_size]u8 = undefined;
                l.step = step;
                l.formatted = try arena.dupe(u8, try testplay.format(&buf, step));
                parsed += 1;
            } else |_| {}
        }
        try lines.append(arena, l);
    }
    std.sort.insertion(Line, lines.items, {}, issuedEarlier);
    return lines.items;
}

fn issuedEarlier(_: void, a: Line, b: Line) bool {
    const never = std.math.maxInt(u32);
    return (if (a.step) |s| s.time else never) < (if (b.step) |s| s.time else never);
}

/// what a line came to
pub const Got = union(enum) {
    /// the outcome line, from "pcmd: "
    applied: []const u8,
    refused: []const u8,
    /// the trace line
    not_issued: []const u8,
    skipped: []const u8,
    issued,
    unparsed,
    /// the run ended before its time
    not_reached,
    /// its time passed, yet the test player never traced it
    missing,
    /// a dialog's: its time passed, and the test player traced that it waited for the game screen's frame (a
    /// screen above it, as the player's own duel) until the run ended: the trace line
    waiting: []const u8,
    /// sent, but its outcome had not arrived when the run ended (a dialog's: its waits had not ended)
    pending,
    /// a dialog's waits ended with another answer than done: the trace line
    unanswered: []const u8,
};

pub const Result = struct {
    got: Got,
    /// the n-th (from 0) outcome of the issuer's commands, for the other machines'
    outcome: ?usize = null,
};

pub const Match = struct {
    results: []Result,
    net_id: ?u32,
    /// a trace whose test player lines are not the script's
    problem: ?[]const u8 = null,
};

/// The issuer's outcome of each line (lines in scriptLines' order) from its trace; end: the last game time of its
/// checksum log, null when unknown
pub fn matchIssuer(arena: Allocator, lines: []const Line, trace: []const u8, end: ?u32) !Match {
    const results = try arena.alloc(Result, lines.len);
    var m: Match = .{ .results = results, .net_id = null };
    var next: usize = 0;
    var current: ?usize = null;
    // the lines sent and not yet arrived, in their order; null a command the test player did not send
    var sent: std.ArrayList(?usize) = .empty;
    var arrived: usize = 0;
    // the dialogs' lines whose waits run: a frame command's dialog may still run when the next one starts
    var answering: std.ArrayList(usize) = .empty;
    // the test player's line that the next line waits for the game screen
    var waiting: ?[]const u8 = null;
    var it = std.mem.splitScalar(u8, trace, '\n');
    while (it.next()) |raw| {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (std.mem.indexOf(u8, line, tp_prefix)) |at| {
            const rest = line[at + tp_prefix.len ..];
            if (std.mem.startsWith(u8, rest, net_id_prefix)) {
                m.net_id = std.fmt.parseInt(u32, rest[net_id_prefix.len..], 10) catch null;
                continue;
            }
            if (std.mem.startsWith(u8, rest, answered_prefix)) {
                for (answering.items, 0..) |k, i| {
                    const state = answerOf(rest[answered_prefix.len..], lines[k].formatted) orelse continue;
                    const done = std.mem.eql(u8, state, "done");
                    // a player command's dialog waits for its arrival: its outcome came first and stands
                    switch (results[k].got) {
                        .applied, .refused => {},
                        else => results[k] = .{ .got = if (done) .issued else .{ .unanswered = line[at..] } },
                    }
                    _ = answering.orderedRemove(i);
                    break;
                }
                continue;
            }
            if (std.mem.startsWith(u8, rest, waits_prefix)) {
                const quoted = rest[waits_prefix.len..];
                if (next < lines.len and lines[next].step != null and
                    std.mem.eql(u8, std.mem.trim(u8, quoted, "\""), lines[next].formatted))
                    waiting = line[at..];
                continue;
            }
            const skipped = std.mem.startsWith(u8, rest, skipped_prefix);
            const quoted = if (skipped) rest[skipped_prefix.len..] else rest;
            if (quoted.len == 0 or quoted[0] != '"') continue;
            if (next == lines.len or lines[next].step == null or !tracesLine(quoted, lines[next].formatted, skipped)) {
                m.problem = try std.fmt.allocPrint(arena, "the trace's \"{s}\" is not the script's next line ({s})", .{
                    line[at..], if (next < lines.len and lines[next].step != null) lines[next].formatted else "none",
                });
                break;
            }
            const cmd = testplay.commands[@intCast(lines[next].step.?.cmd - 1)];
            const got: Got = if (skipped) .{ .skipped = line[at..] } else if (cmd.frame) .pending else .issued;
            results[next] = .{ .got = got };
            if (!skipped and cmd.frame) try answering.append(arena, next);
            // a line that issues no player command leaves the next issue to the machine's own (a watch's patrol
            // step after a BUILD)
            current = if (skipped or !cmd.player) null else next;
            next += 1;
            waiting = null;
            continue;
        }
        const at = std.mem.indexOf(u8, line, pcmd_prefix) orelse continue;
        const p = line[at..];
        if (std.mem.startsWith(u8, p, pcmd_prefix ++ "issue ")) {
            try sent.append(arena, current);
            current = null;
        } else if (parseOutcome(p)) |o| {
            if (m.net_id == null or o.issuer != m.net_id.?) continue;
            if (sent.items.len > 0) if (sent.orderedRemove(0)) |k| {
                results[k] = .{ .got = if (o.refused != null) .{ .refused = p } else .{ .applied = p }, .outcome = arrived };
            };
            arrived += 1;
        } else if (std.mem.indexOf(u8, p, " not issued: ") != null) {
            if (sent.pop()) |last| if (last) |k| {
                results[k] = .{ .got = .{ .not_issued = p } };
            };
        }
    }
    for (sent.items) |s| if (s) |k| {
        results[k] = .{ .got = .pending };
    };
    for (lines[next..], results[next..], next..) |l, *r, k| {
        const step = l.step orelse {
            r.* = .{ .got = .unparsed };
            continue;
        };
        r.* = .{ .got = if (end == null or step.time >= end.? or m.problem != null)
            .not_reached
        else if (k == next and waiting != null)
            .{ .waiting = waiting.? }
        else
            .missing };
    }
    return m;
}

const tp_prefix = "testplayer: ";
const net_id_prefix = "net id ";
const skipped_prefix = "skipped ";
const answered_prefix = "answered ";
const waits_prefix = "waits for the game screen: ";

/// the answer's state of a test player's `answered "<line>": <state>` after its prefix, when it is of the
/// formatted line
fn answerOf(quoted: []const u8, formatted: []const u8) ?[]const u8 {
    const tail = "\": ";
    if (quoted.len < formatted.len + 1 + tail.len or quoted[0] != '"') return null;
    if (!std.mem.eql(u8, quoted[1 .. formatted.len + 1], formatted)) return null;
    if (!std.mem.startsWith(u8, quoted[formatted.len + 1 ..], tail)) return null;
    return quoted[formatted.len + 1 + tail.len ..];
}
const pcmd_prefix = "pcmd: ";

/// whether quoted, a test player's trace after its prefix, is of the formatted line (testplay.c tp_Run: `"<line>"
/// (...)`, skipped `"<line>": <why>`)
fn tracesLine(quoted: []const u8, formatted: []const u8, skipped: bool) bool {
    if (quoted.len < formatted.len + 2 or quoted[0] != '"' or !std.mem.eql(u8, quoted[1 .. formatted.len + 1], formatted)) return false;
    return std.mem.startsWith(u8, quoted[formatted.len + 1 ..], if (skipped) "\":" else "\" (");
}

pub const Arrival = struct {
    issuer: u32,
    /// the error's name; null: applied
    refused: ?[]const u8,
};

/// an outcome line, from "pcmd: " (`pcmd: <command> by <issuer> ...`, refused `... refused: <Error>`); null for
/// another pcmd: line
pub fn parseOutcome(p: []const u8) ?Arrival {
    if (!std.mem.startsWith(u8, p, pcmd_prefix)) return null;
    const rest = p[pcmd_prefix.len..];
    const by = " by ";
    const at = std.mem.indexOf(u8, rest, by) orelse return null;
    for (rest[0..at]) |ch| if (!(std.ascii.isLower(ch) or std.ascii.isDigit(ch) or ch == ' ')) return null;
    const id = rest[at + by.len ..];
    const len = std.mem.indexOfNone(u8, id, "0123456789") orelse id.len;
    if (len == 0 or (len < id.len and id[len] != ' ')) return null;
    const issuer = std.fmt.parseInt(u32, id[0..len], 10) catch return null;
    const refused = " refused: ";
    if (std.mem.lastIndexOf(u8, p, refused)) |r| {
        const name = p[r + refused.len ..];
        for (name) |ch| if (!std.ascii.isAlphanumeric(ch)) return .{ .issuer = issuer, .refused = null };
        if (name.len > 0) return .{ .issuer = issuer, .refused = name };
    }
    return .{ .issuer = issuer, .refused = null };
}

/// the outcome lines (from "pcmd: ") of the issuer's commands in a trace, in their order
pub fn outcomesOf(arena: Allocator, trace: []const u8, issuer: u32) ![][]const u8 {
    var lines: std.ArrayList([]const u8) = .empty;
    var it = std.mem.splitScalar(u8, trace, '\n');
    while (it.next()) |raw| {
        const line = std.mem.trimEnd(u8, raw, "\r");
        const at = std.mem.indexOf(u8, line, pcmd_prefix) orelse continue;
        const o = parseOutcome(line[at..]) orelse continue;
        if (o.issuer == issuer) try lines.append(arena, line[at..]);
    }
    return lines.items;
}

/// the last game time of a checksum log (netsum-p<k>.log: a line `year <y> <hh>:<mm> ...` a minute); null: none
pub fn lastLogTime(log: []const u8) ?u32 {
    var last: ?u32 = null;
    var it = std.mem.splitScalar(u8, log, '\n');
    while (it.next()) |line| {
        var t = std.mem.tokenizeAny(u8, line, " \t\r");
        last = testplay.parseTime(&t) catch continue;
    }
    return last;
}

pub const Verdict = enum { expected, not_reached, failed };

pub fn verdict(expect: ?Outcome, got: Got) Verdict {
    const e = expect orelse return .failed;
    return switch (got) {
        .not_reached, .pending => .not_reached,
        .missing, .waiting, .unanswered => .failed,
        .applied => if (e == .applied) .expected else .failed,
        .refused => |p| if (e == .refused and std.mem.eql(u8, e.refused, parseOutcome(p).?.refused.?)) .expected else .failed,
        .not_issued => if (e == .not_issued) .expected else .failed,
        .skipped => if (e == .skipped) .expected else .failed,
        .issued => if (e == .issued) .expected else .failed,
        .unparsed => if (e == .unparsed) .expected else .failed,
    };
}

pub fn writeOutcome(w: *std.Io.Writer, o: Outcome) std.Io.Writer.Error!void {
    switch (o) {
        .refused => |name| try w.print("refused {s}", .{name}),
        .not_issued => try w.writeAll("not issued"),
        else => try w.writeAll(@tagName(o)),
    }
}

pub fn writeGot(w: *std.Io.Writer, got: Got) std.Io.Writer.Error!void {
    switch (got) {
        .applied => |p| try w.print("applied ({s})", .{p}),
        .refused => |p| try w.print("refused {s} ({s})", .{ parseOutcome(p).?.refused.?, p }),
        .not_issued => |p| try w.print("not issued ({s})", .{p}),
        .skipped => |p| try w.print("skipped ({s})", .{p}),
        .issued => try w.writeAll("issued, no player command"),
        .unparsed => try w.writeAll("unparsed"),
        .not_reached => try w.writeAll("not reached"),
        .missing => try w.writeAll("missing: its time passed, the test player did not trace it"),
        .waiting => |p| try w.print("missing: its time passed, a screen above the game's held it ({s})", .{p}),
        .pending => try w.writeAll("sent, its outcome had not arrived"),
        .unanswered => |p| try w.print("issued, answered otherwise ({s})", .{p}),
    }
}

const testing = std.testing;

test "script lines: in the order they are issued, the expectation apart" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const lines = try scriptLines(arena.allocator(), "# a test\r\n" ++
        "year 0 10:30 FLY 4.0 1 expect unparsed\n" ++
        "year 0 09:00 wage 4.0 70 expect applied\n" ++
        "\n" ++
        "year 0 07:00 CREST 1 expect refused Taken\n" ++
        "year 0 09:00 TREATMENT 4.0 2\n");
    try testing.expectEqual(@as(usize, 4), lines.len);
    try testing.expectEqual(@as(u32, 5), lines[0].number);
    try testing.expectEqualStrings("year 0 07:00 CREST 1", lines[0].formatted);
    try testing.expectEqualStrings("Taken", lines[0].expect.?.refused);
    try testing.expectEqual(@as(u32, 3), lines[1].number);
    try testing.expectEqualStrings("year 0 09:00 WAGE 4.0 70", lines[1].formatted);
    try testing.expectEqual(@as(u32, 6), lines[2].number);
    try testing.expectEqual(@as(?Outcome, null), lines[2].expect);
    try testing.expectEqual(@as(u32, 2), lines[3].number);
    try testing.expectEqual(@as(?testplay.Step, null), lines[3].step);
    try testing.expectEqual(Outcome.unparsed, lines[3].expect.?);
}

test "outcome lines: the issuer and a refusal's error" {
    try testing.expectEqual(Arrival{ .issuer = 623, .refused = null }, parseOutcome("pcmd: labour by 623 building 468 (house, owner 1): wage 100 -> 120, treatment 2 -> 2").?);
    const r = parseOutcome("pcmd: cart patrol level by 624 object 759 refused: NotOwner").?;
    try testing.expectEqual(@as(u32, 624), r.issuer);
    try testing.expectEqualStrings("NotOwner", r.refused.?);
    try testing.expectEqual(@as(?[]const u8, null), parseOutcome("pcmd: rename by 623 building 468 (house, master 1): name \"a\" -> \"b refused: X\"").?.refused);
    try testing.expectEqualStrings("BadValue", parseOutcome("pcmd: command 99 by 623 refused: BadValue").?.refused.?);
    const setup = "pcmd: test setup by 623 (character 1) office 7 of kind 14: owner 900 -> 623, office kind 14";
    try testing.expectEqual(Arrival{ .issuer = 623, .refused = null }, parseOutcome(setup).?);
    const off = parseOutcome("pcmd: test setup by 624 level 5 refused: NotTesting").?;
    try testing.expectEqualStrings("NotTesting", off.refused.?);
    try testing.expectEqual(@as(?Arrival, null), parseOutcome("pcmd: issue labour building 468 wage 120 treatment -1"));
    try testing.expectEqual(@as(?Arrival, null), parseOutcome("pcmd: rename building 468 not issued: not a building name"));
    try testing.expectEqual(@as(?Arrival, null), parseOutcome("pcmd: issue rename building 468 name \"x by 3\""));
}

/// a trace of player 0 (net id 623) with player 1's (624) commands among its own
const issuer_trace =
    \\       0 testplayer: script P0.TXT: 6 steps, 1 lines skipped (the first: line 2)
    \\   27000 testplayer: net id 623
    \\   27664 testplayer: skipped "year 0 06:30 PROFESSION 9": 4 action points
    \\   28429 testplayer: "year 0 06:40 PATROL 14.0 0 4" (building 14 of 48, object 728, level 2, on 0)
    \\   28429 pcmd: issue cart patrol level object 728 level 4
    \\   28440 pcmd: cart patrol level by 624 object 759 refused: NotOwner
    \\   28459 pcmd: cart patrol level by 623 object 728 refused: NotOwner
    \\   29197 testplayer: "year 0 06:50 PATROL 14.0 0 5" (building 14 of 48, object 728, level 2, on 0)
    \\   29197 pcmd: issue cart patrol level object 728 level 5
    \\   29197 pcmd: cart patrol level object 728 not issued: not a patrol level
    \\   29964 testplayer: "year 0 07:00 WAGE 4.0 120" (building 468)
    \\   29964 pcmd: issue labour building 468 wage 120 treatment -1
    \\   29970 testplayer: "year 0 07:00 BUILD 14 0" (cost 123200 of 15852125 money)
    \\   29994 pcmd: labour by 623 building 468 (house, owner 1): wage 100 -> 120, treatment 2 -> 2
    \\   30000 testplayer: "year 0 08:00 CREST 1" (crest 1434)
    \\   30000 pcmd: issue crest 1435
    \\
;

const issuer_script =
    \\year 0 06:30 PROFESSION 9 expect skipped
    \\year 0 06:35 FLY 4.0 1 expect unparsed
    \\year 0 06:40 PATROL 14.0 0 4 expect refused NotOwner
    \\year 0 06:50 PATROL 14.0 0 5 expect not issued
    \\year 0 07:00 WAGE 4.0 120 expect applied
    \\year 0 07:00 BUILD 14 0 expect issued
    \\year 0 08:00 CREST 1 expect refused Taken
    \\year 0 09:00 CREST 2 expect applied
    \\year 9 09:00 CREST 3 expect applied
;

test "the issuer's outcome of each line, among the other player's" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const lines = try scriptLines(a, issuer_script);
    const m = try matchIssuer(a, lines, issuer_trace, testplay.timeKey(1, 0, 0));
    try testing.expectEqual(@as(?u32, 623), m.net_id);
    try testing.expectEqual(@as(?[]const u8, null), m.problem);
    const want = [_]std.meta.Tag(Got){ .skipped, .refused, .not_issued, .applied, .issued, .pending, .missing, .not_reached, .unparsed };
    for (want, m.results) |w, r| try testing.expectEqual(w, std.meta.activeTag(r.got));
    try testing.expectEqualStrings("pcmd: cart patrol level by 623 object 728 refused: NotOwner", m.results[1].got.refused);
    try testing.expectEqual(@as(?usize, 0), m.results[1].outcome);
    try testing.expectEqual(@as(?usize, 1), m.results[3].outcome);
    const v = [_]Verdict{ .expected, .expected, .expected, .expected, .expected, .not_reached, .failed, .not_reached, .expected };
    for (v, lines, m.results) |want_v, l, r| try testing.expectEqual(want_v, verdict(l.expect, r.got));
}

test "a machine's own command after a line that issues none is not the line's" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const script =
        \\year 1 06:45 BUILD 14 0 expect issued
        \\year 1 08:00 WAGE 4.0 150 expect applied
    ;
    const lines = try scriptLines(a, script);
    const trace =
        \\   27000 testplayer: net id 623
        \\   32849 testplayer: "year 1 06:45 BUILD 14 0" (cost 110880 of 15904072 money)
        \\   33231 pcmd: issue patrol step watch 543 set 0x10 stage 0 end 0+0:0 step 0 round 0 drop 0x0
        \\   33236 pcmd: patrol step by 623 watch 543: way 380 -1 -1 -1
        \\   34808 testplayer: "year 1 08:00 WAGE 4.0 150" (building 468)
        \\   34808 pcmd: issue labour building 468 wage 150 treatment -1
        \\   34817 pcmd: labour by 623 building 468 (house, owner 1): wage 70 -> 150, treatment 0 -> 0
        \\
    ;
    const m = try matchIssuer(a, lines, trace, null);
    try testing.expectEqual(Got.issued, m.results[0].got);
    const outcome = "pcmd: labour by 623 building 468 (house, owner 1): wage 70 -> 150, treatment 0 -> 0";
    try testing.expectEqualStrings(outcome, m.results[1].got.applied);
    try testing.expectEqual(@as(?usize, 1), m.results[1].outcome);
}

test "a dialog's line is issued once its waits ended with the answer done, a player command's by its outcome" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const script =
        \\year 2 15:40 QUICKSAVE expect issued
        \\year 2 15:45 STORESLOT 50.0 1 expect applied
        \\year 2 15:46 STORESLOT 50.0 1 expect skipped
        \\year 2 15:50 STORECAP 50.0 expect refused Running
        \\year 2 15:55 QUICKSAVE expect issued
        \\year 2 16:00 COURT 0 expect issued
        \\year 2 16:05 WAGE 4.0 90 expect applied
    ;
    const lines = try scriptLines(a, script);
    const trace =
        \\   27000 testplayer: net id 624
        \\   60000 testplayer: "year 2 15:40 QUICKSAVE" (the network's quicksave)
        \\   60010 testplayer: answered "year 2 15:40 QUICKSAVE": done
        \\   60300 testplayer: "year 2 15:45 STORESLOT 50.0 1" (building 124, store 900, levels 3 2, capacity 1)
        \\   60300 pcmd: issue store order building 124 store 900 order 1
        \\   60310 pcmd: store order by 624 building 124 store 900 first_slot: started order 7, money 9000 -> 1000
        \\   60320 testplayer: answered "year 2 15:45 STORESLOT 50.0 1": done
        \\   60330 testplayer: skipped "year 2 15:46 STORESLOT 50.0 1": the window does not offer it
        \\   60600 testplayer: "year 2 15:50 STORECAP 50.0" (building 124, store 900, levels 4 2, capacity 1)
        \\   60600 pcmd: issue store order building 124 store 900 order 3
        \\   60610 pcmd: store order by 624 building 124 store 900 capacity refused: Running
        \\   60620 testplayer: answered "year 2 15:50 STORECAP 50.0": refused
        \\   60800 testplayer: "year 2 15:55 QUICKSAVE" (the network's quicksave)
        \\   60810 testplayer: answered "year 2 15:55 QUICKSAVE": refused
        \\   61000 testplayer: "year 2 16:00 COURT 0" (character 700 of 9 candidates)
        \\   61100 testplayer: "year 2 16:05 WAGE 4.0 90" (building 420)
        \\   61100 pcmd: issue labour building 420 wage 90 treatment -1
        \\   61110 pcmd: labour by 624 building 420 (house, owner 2): wage 70 -> 90, treatment 0 -> 0
        \\
    ;
    const m = try matchIssuer(a, lines, trace, null);
    try testing.expectEqual(@as(?[]const u8, null), m.problem);
    try testing.expectEqual(Got.issued, m.results[0].got);
    try testing.expectEqual(std.meta.Tag(Got).applied, std.meta.activeTag(m.results[1].got));
    try testing.expectEqual(std.meta.Tag(Got).skipped, std.meta.activeTag(m.results[2].got));
    try testing.expectEqual(std.meta.Tag(Got).refused, std.meta.activeTag(m.results[3].got));
    const refused = "testplayer: answered \"year 2 15:55 QUICKSAVE\": refused";
    try testing.expectEqualStrings(refused, m.results[4].got.unanswered);
    try testing.expectEqual(Got.pending, m.results[5].got);
    try testing.expectEqual(std.meta.Tag(Got).applied, std.meta.activeTag(m.results[6].got));
    const v = [_]Verdict{ .expected, .expected, .expected, .expected, .failed, .not_reached, .expected };
    for (v, lines, m.results) |want, l, r| try testing.expectEqual(want, verdict(l.expect, r.got));
}

test "a dialog's line that ends after the next dialog's started is still its own" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const script =
        \\year 1 11:40 VISIT 50.1 75 expect issued
        \\year 1 13:00 ALCHEMIST 0 expect issued
    ;
    const lines = try scriptLines(a, script);
    const trace =
        \\   27000 testplayer: net id 623
        \\   43848 testplayer: "year 1 11:40 VISIT 50.1 75" (building 138 of 56, room 145)
        \\   48385 testplayer: "year 1 13:00 ALCHEMIST 0" (building 1404, price 32480 of 13600692 money)
        \\   48430 testplayer: answered "year 1 13:00 ALCHEMIST 0": done
        \\   48447 testplayer: answered "year 1 11:40 VISIT 50.1 75": done
        \\
    ;
    const m = try matchIssuer(a, lines, trace, null);
    try testing.expectEqual(@as(?[]const u8, null), m.problem);
    try testing.expectEqual(Got.issued, m.results[0].got);
    try testing.expectEqual(Got.issued, m.results[1].got);
}

test "a wrong expectation fails" {
    try testing.expectEqual(Verdict.failed, verdict(.applied, .{ .refused = "pcmd: crest by 623 crest 1435 refused: Taken" }));
    try testing.expectEqual(Verdict.failed, verdict(.{ .refused = "NotOwner" }, .{ .refused = "pcmd: crest by 623 crest 1435 refused: Taken" }));
    try testing.expectEqual(Verdict.expected, verdict(.{ .refused = "Taken" }, .{ .refused = "pcmd: crest by 623 crest 1435 refused: Taken" }));
    try testing.expectEqual(Verdict.failed, verdict(.skipped, .issued));
    try testing.expectEqual(Verdict.failed, verdict(null, .issued));
}

test "the issuer's outcomes on another machine, in their order" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const other =
        \\   25425 pcmd: cart patrol level by 623 object 728 refused: NotOwner
        \\   25780 pcmd: issue cart patrol level object 759 level 2
        \\   25809 pcmd: cart patrol level by 624 object 759 refused: NotOwner
        \\   26960 pcmd: labour by 623 building 468 (house, owner 1): wage 100 -> 120, treatment 2 -> 2
    ;
    const o = try outcomesOf(arena.allocator(), other, 623);
    try testing.expectEqual(@as(usize, 2), o.len);
    try testing.expectEqualStrings("pcmd: labour by 623 building 468 (house, owner 1): wage 100 -> 120, treatment 2 -> 2", o[1]);
}

test "a dialog's line that waited for the game screen until the run ended" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const lines = try scriptLines(
        a,
        "year 2 20:01 MARKETBUY 1 0 1 expect issued\nyear 2 20:02 COURT 0 expect issued\n",
    );
    const trace = "  1 testplayer: waits for the game screen: \"year 2 20:01 MARKETBUY 1 0 1\"\n";
    const m = try matchIssuer(a, lines, trace, testplay.timeKey(2, 20, 30));
    try testing.expectEqualStrings(trace[4 .. trace.len - 1], m.results[0].got.waiting);
    try testing.expectEqual(Got.missing, m.results[1].got);
    try testing.expectEqual(Verdict.failed, verdict(lines[0].expect, m.results[0].got));
}

test "a trace whose test player lines are not the script's" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const lines = try scriptLines(a, "year 0 07:00 WAGE 4.0 120 expect applied\nyear 0 08:00 WAGE 4.0 90 expect applied\n");
    const m = try matchIssuer(a, lines, "  1 testplayer: \"year 0 08:00 WAGE 4.0 90\" (building 468)\n", null);
    try testing.expect(m.problem != null);
    try testing.expectEqual(Got.not_reached, m.results[0].got);
}

test "the last time of a checksum log" {
    try testing.expectEqual(testplay.timeKey(2, 19, 27), lastLogTime("# reguildx netsum 1, player 0 of 2\nyear 0 06:01 total=ce\r\nyear 2 19:27 total=9e\n").?);
    try testing.expectEqual(@as(?u32, null), lastLogTime("# reguildx netsum 1\n"));
}
