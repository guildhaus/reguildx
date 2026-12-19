//! include/pcmd.h and include/testplay.h: the player's commands (pcmd.zig) and the scripted test player's script
//! (testplay.zig) for the C half.

const std = @import("std");
const pcmd = @import("pcmd.zig");
const testplay = @import("testplay.zig");

/// the labour command's settings (PCMDLABOUR): *out = cur with the requested wage / working hours (pcmd.zig
/// Labour.apply); returns the settings changed, 1 the wage, 2 the working hours
export fn pcmd_ApplyLabour(cur: *const pcmd.Labour, wage: c_int, work: c_int, out: *pcmd.Labour) callconv(.c) c_int {
    const r = cur.apply(wage, work);
    out.* = r;
    var changed: c_int = 0;
    if (r.wage_rate != cur.wage_rate) changed |= 1;
    if (r.work_rate != cur.work_rate) changed |= 2;
    return changed;
}

/// the test player's script, the game thread's
var script: testplay.Script = .{};

/// takes the script's text (the file of TESTPLAYER=, len bytes); returns its number of steps, *bad the lines
/// skipped and *first_bad the first of them (1-based, 0: none)
export fn testplay_Load(text: [*]const u8, len: c_uint, bad: *c_uint, first_bad: *c_uint) callconv(.c) c_int {
    script = testplay.Script.parse(text[0..len]);
    bad.* = script.bad;
    first_bad.* = script.first_bad;
    return @intCast(script.len);
}

/// the next step due by the game time `time` (testplay.timeKey) into *out, 1; 0 when none is due
export fn testplay_Next(time: c_uint, out: *testplay.Step) callconv(.c) c_int {
    const s = script.due(time) orelse return 0;
    out.* = s;
    return 1;
}

/// the script line of *step into buf (size bytes, 0-terminated, no line end); its length, -1 when it does not fit or
/// the command is unknown
export fn testplay_Format(step: *const testplay.Step, buf: [*]u8, size: c_uint) callconv(.c) c_int {
    if (size == 0) return -1;
    const line = testplay.format(buf[0 .. size - 1], step.*) catch return -1;
    buf[line.len] = 0;
    return @intCast(line.len);
}

/// the game time key of a clock (year * 1440 + hour * 60 + minute)
export fn testplay_TimeKey(year: c_int, hour: c_int, minute: c_int) callconv(.c) c_uint {
    if (year < 0 or hour < 0 or minute < 0) return 0;
    return testplay.timeKey(@intCast(year), @intCast(hour), @intCast(minute));
}

test "the C layer applies labour and reports the changes" {
    const cur: pcmd.Labour = .{ .wage_rate = 100, .work_rate = 2 };
    var out: pcmd.Labour = undefined;
    try std.testing.expectEqual(@as(c_int, 1), pcmd_ApplyLabour(&cur, 120, 2, &out));
    try std.testing.expectEqual(@as(c_int, 120), out.wage_rate);
    try std.testing.expectEqual(@as(c_int, 3), pcmd_ApplyLabour(&cur, 60, 0, &out));
    try std.testing.expectEqual(@as(c_int, 0), pcmd_ApplyLabour(&cur, pcmd.keep, pcmd.keep, &out));
}

test "the C layer loads a script, gives its steps and formats them" {
    const text = "year 0 07:00 WAGE 4.0 120\nbad line\nyear 0 08:00 HOURS 4.0 3\n";
    var bad: c_uint = 0;
    var first: c_uint = 0;
    try std.testing.expectEqual(@as(c_int, 2), testplay_Load(text, text.len, &bad, &first));
    try std.testing.expectEqual(@as(c_uint, 1), bad);
    try std.testing.expectEqual(@as(c_uint, 2), first);
    var st: testplay.Step = undefined;
    try std.testing.expectEqual(@as(c_int, 0), testplay_Next(testplay_TimeKey(0, 6, 59), &st));
    try std.testing.expectEqual(@as(c_int, 1), testplay_Next(testplay_TimeKey(0, 7, 0), &st));
    var buf: [64]u8 = undefined;
    const n = testplay_Format(&st, &buf, buf.len);
    try std.testing.expectEqualStrings("year 0 07:00 WAGE 4.0 120", buf[0..@intCast(n)]);
    try std.testing.expectEqual(@as(c_int, -1), testplay_Format(&st, &buf, 8));
    try std.testing.expectEqual(@as(c_int, 1), testplay_Next(testplay_TimeKey(1, 0, 0), &st));
    try std.testing.expectEqual(@as(c_int, 0), testplay_Next(testplay_TimeKey(1, 0, 0), &st));
}
