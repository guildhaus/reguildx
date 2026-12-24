//! include/testplay.h: the scripted test player's script (testplay.zig) for the C half (src/testplay.c).

const std = @import("std");
const testplay = @import("testplay.zig");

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

/// whether the command cmd (a step's) runs at a frame (testplay.Command.frame), 1 or 0
export fn testplay_AtFrame(cmd: c_int) callconv(.c) c_int {
    if (cmd < 1 or cmd > testplay.commands.len) return 0;
    return @intFromBool(testplay.commands[@intCast(cmd - 1)].frame);
}

/// the game time key of a clock (year * 1440 + hour * 60 + minute)
export fn testplay_TimeKey(year: c_int, hour: c_int, minute: c_int) callconv(.c) c_uint {
    if (year < 0 or hour < 0 or minute < 0) return 0;
    return testplay.timeKey(@intCast(year), @intCast(hour), @intCast(minute));
}

test "the C layer loads a script, gives its steps and formats them" {
    const text = "year 0 07:00 WAGE 4.0 120\nbad line\nyear 0 08:00 TREATMENT 4.0 3\n";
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
    try std.testing.expectEqual(@as(c_int, 0), testplay_AtFrame(st.cmd));
    const quicksave = for (testplay.commands, 1..) |c, k| {
        if (std.mem.eql(u8, c.name, "QUICKSAVE")) break k;
    } else unreachable;
    try std.testing.expectEqual(@as(c_int, 1), testplay_AtFrame(@intCast(quicksave)));
    try std.testing.expectEqual(@as(c_int, 0), testplay_AtFrame(testplay.commands.len + 1));
}

test "include/testplay.h agrees with testplay.zig: TP_<name> is its command's index + 1, the sizes are its" {
    const h = @import("testplay_h");
    // a command without its TP_ value fails to compile
    inline for (testplay.commands, 1..) |cmd, n| {
        const v = @field(h, "TP_" ++ cmd.name);
        if (v != n) {
            std.debug.print("TP_{s} is {d}, its command's index + 1 {d}\n", .{ cmd.name, v, n });
            return error.TestUnexpectedResult;
        }
    }
    const sizes = [_][]const u8{ "TP_MAX_ARGS", "TP_MAX_TEXT", "TP_LINE_SIZE" };
    names: for (std.meta.declarations(h)) |name| {
        if (!std.mem.startsWith(u8, name, "TP_")) continue;
        for (sizes) |size| if (std.mem.eql(u8, size, name)) continue :names;
        for (testplay.commands) |cmd| if (std.mem.eql(u8, cmd.name, name["TP_".len..])) continue :names;
        std.debug.print("{s}: no command of testplay.zig\n", .{name});
        return error.TestUnexpectedResult;
    }
    try std.testing.expectEqual(testplay.max_args, h.TP_MAX_ARGS);
    try std.testing.expectEqual(testplay.max_text, h.TP_MAX_TEXT);
    try std.testing.expectEqual(testplay.line_size, h.TP_LINE_SIZE);
    try std.testing.expectEqual(@sizeOf(testplay.Step), @sizeOf(h.TPSTEP));
}
