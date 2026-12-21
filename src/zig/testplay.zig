//! The scripted test player, the port's test hook (include/testplay.h, src/testplay.c). Off unless the command line
//! asks:
//!
//!   TESTPLAYER=<file>    this copy's player issues the script's commands at its game times, through the functions
//!                        the interface calls (include/pcmd.h), so that a network test (tools/netsim.zig
//!                        --testplayer) exercises the player's commands, which AUTOPLAY games never do
//!
//! (a file name without blanks: the command line ends an argument at a blank). The format is meant to be written
//! by a recorder of a game played by hand as well (`format` writes a line): semantic commands at game times, things
//! named by stable identifiers.
//!
//! The script: a text file, one command a line; blank lines and lines starting with '#' are left out.
//!
//!   year <year> <hh>:<mm> <COMMAND> <arguments>
//!
//! The time is the game clock (ai_Time_rec, as the checksum log prints it): a command is issued at the first clock
//! minute at or after it. The commands are semantic, the player's intent, never raw messages, and name things by what
//! stays the same between runs and builds: a building as `<type>.<n>`, the player's own n-th building (from 0, in the
//! building table's order) of the building type <type> (AIBLD.type), not by its id; where a command says "of any
//! owner", the n-th of all buildings of the type, so that a script can try what the game offers its owner only.
//! Names match in any case.
//!
//!   WAGE <type>.<n> <percent>      the wage of the building, 50 .. 150 (the personnel book's slider)
//!   TREATMENT <type>.<n> <value>   its workers' treatment, 0 very lax .. 4 inhuman (the personnel book's list)
//!   NAME <type>.<n> "<text>"       the building's name (the building window's input)
//!   CREST <n>                      the player's crest, 0 .. AI_CRESTS - 1 (the picture AI_CREST_PICTURE + n)
//!   FEES <type>.<n> <messenger> <exchange>  the bank's fees in percent, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX (the
//!                                  money lender's fees window)
//!   INTEREST <type>.<n> <percent>  the bank's interest rate, AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX (the money
//!                                  lender's credit release window)
//!   ESCORT <type>.<n> <k> <kind>   the escort kind of the building's k-th cart (from 0, in its object list's order),
//!                                  0 .. AI_CART_ESCORTS - 1 (the transport window's escort picture)
//!   PATROL <type>.<n> <k> <level>  the patrol level of the k-th cart of the building of any owner, 0 ..
//!                                  AI_CART_PATROL_LEVELS - 1 (the route settings' slider)
//!   PATROLON <type>.<n> <k> <on>   whether the patrol of the k-th cart of the building of any owner runs,
//!                                  AI_CART_PATROL_OFF or AI_CART_PATROL_ON (the route settings' toggle)
//!   RESERVE <type>.<n> <k> <quarters>  the reserve of the k-th goods (in its list's order) of the store of the
//!                                  building of any owner, 0 .. AI_GOODS_RESERVE_QUARTERS (the store window's
//!                                  reserve button)
//!   PROFESSION <group>             the player's profession, the title group AI_PROFESSION_FIRST ..
//!                                  AI_PROFESSIONS, for its action points (the privileges panel's "Eure Berufe")
//!   BUILD <kind> <site>            a new building of the building type <kind> on the <site>-th (from 0) free site
//!                                  of the type, in ai_FindBauplaetze's order (the construction window), for its
//!                                  price
//!
//! A text is written in double quotes, as the game's bytes: \" a quote, \\ a backslash, \xHH any other byte (two
//! hex digits, not 00); a byte from space to '~' but the two stands for itself. The game's text is Windows-1252, so
//! an umlaut is a byte such as \xfc (u umlaut). A text has at most max_text bytes.
//!
//! Example:
//!   year 0 07:00 WAGE 4.0 120
//!   year 0 09:30 TREATMENT 4.0 4
//!   year 0 10:00 NAME 4.0 "Haus M\xfcller"
//!   year 0 13:00 CREST 5
//!   year 0 14:00 FEES 15.0 5 10
//!   year 0 14:30 INTEREST 15.0 12
//!   year 0 15:00 ESCORT 41.0 0 2
//!   year 0 15:30 PATROL 41.0 0 4
//!   year 0 15:45 PATROLON 41.0 0 1
//!   year 0 16:00 RESERVE 41.0 0 2
//!   year 1 06:20 PROFESSION 9
//!   year 1 06:30 BUILD 14 0
//!
//! A played-back game does not develop as the recorded one did (the AI, the network's timing), so a command may not
//! fit when it is due (no such building any more): the test player then skips it and traces why. A line that does not
//! parse (another build's command, a typo) is skipped as well, and counted.
//!
//! A new command: its name and argument kinds in `commands` (its number is the index + 1), its case in testplay.c.

const std = @import("std");

/// An argument kind: 'b' a building reference <type>.<n> (two values), 'a' one of any owner, 'v' an integer, 't' a
/// text (Step.text, at most one a command).
pub const Command = struct { name: []const u8, sig: []const u8 };

/// the commands; a step's cmd is the index + 1
pub const commands = [_]Command{
    .{ .name = "WAGE", .sig = "bv" },
    .{ .name = "TREATMENT", .sig = "bv" },
    .{ .name = "NAME", .sig = "bt" },
    .{ .name = "CREST", .sig = "v" },
    .{ .name = "FEES", .sig = "bvv" },
    .{ .name = "INTEREST", .sig = "bv" },
    .{ .name = "ESCORT", .sig = "bvv" },
    .{ .name = "PATROL", .sig = "avv" },
    .{ .name = "PATROLON", .sig = "avv" },
    .{ .name = "RESERVE", .sig = "avv" },
    .{ .name = "PROFESSION", .sig = "v" },
    .{ .name = "BUILD", .sig = "vv" },
};

pub const max_steps = 256;
pub const max_args = 6;
pub const max_text = 31;

/// one step (TPSTEP in include/testplay.h)
pub const Step = extern struct {
    /// the game time in minutes: year * 1440 + hour * 60 + minute
    time: c_uint,
    cmd: c_int,
    nargs: c_int,
    /// the arguments in the order of the signature, a building reference as two values (type, n)
    args: [max_args]c_int,
    /// the text argument, 0-terminated, 0 to the end
    text: [max_text + 1]u8,
};

pub fn timeKey(year: u32, hour: u32, minute: u32) u32 {
    return year * 1440 + hour * 60 + minute;
}

pub const ParseError = error{ BadTime, UnknownCommand, BadArgument, MissingArgument, ExtraArgument };

pub const Script = struct {
    steps: [max_steps]Step = undefined,
    len: usize = 0,
    /// the next step to run
    next: usize = 0,
    /// the lines skipped (not parsed, or beyond max_steps), and the first of them (1-based, 0: none)
    bad: u32 = 0,
    first_bad: u32 = 0,

    /// the script's steps in the order of their times (one time's steps in the script's order)
    pub fn parse(text: []const u8) Script {
        var s: Script = .{};
        var lines = std.mem.splitScalar(u8, text, '\n');
        var line_no: u32 = 0;
        while (lines.next()) |raw| {
            line_no += 1;
            const line = std.mem.trim(u8, raw, " \t\r");
            if (line.len == 0 or line[0] == '#') continue;
            const step = parseLine(line) catch {
                s.skip(line_no);
                continue;
            };
            if (s.len == max_steps) {
                s.skip(line_no);
                continue;
            }
            s.steps[s.len] = step;
            s.len += 1;
        }
        std.sort.insertion(Step, s.steps[0..s.len], {}, earlier);
        return s;
    }

    fn skip(s: *Script, line_no: u32) void {
        if (s.bad == 0) s.first_bad = line_no;
        s.bad += 1;
    }

    fn earlier(_: void, a: Step, b: Step) bool {
        return a.time < b.time;
    }

    pub fn parseLine(line: []const u8) ParseError!Step {
        var t = std.mem.tokenizeAny(u8, line, " \t");
        const y = t.next() orelse return error.BadTime;
        if (!std.ascii.eqlIgnoreCase(y, "year")) return error.BadTime;
        const year = std.fmt.parseInt(u32, t.next() orelse return error.BadTime, 10) catch return error.BadTime;
        const clock = t.next() orelse return error.BadTime;
        const colon = std.mem.indexOfScalar(u8, clock, ':') orelse return error.BadTime;
        const hour = std.fmt.parseInt(u32, clock[0..colon], 10) catch return error.BadTime;
        const minute = std.fmt.parseInt(u32, clock[colon + 1 ..], 10) catch return error.BadTime;
        if (hour > 23 or minute > 59 or year > 100000) return error.BadTime;
        const name = t.next() orelse return error.UnknownCommand;
        var step: Step = .{ .time = timeKey(year, hour, minute), .cmd = 0, .nargs = 0, .args = @splat(0), .text = @splat(0) };
        const cmd = for (commands, 0..) |c, i| {
            if (std.ascii.eqlIgnoreCase(c.name, name)) {
                step.cmd = @intCast(i + 1);
                break c;
            }
        } else return error.UnknownCommand;
        for (cmd.sig) |kind| {
            if (kind == 't') {
                const rest = t.rest();
                if (rest.len == 0) return error.MissingArgument;
                const n = try parseText(rest, &step.text);
                t.index = t.buffer.len - rest.len + n;
                continue;
            }
            const a = t.next() orelse return error.MissingArgument;
            switch (kind) {
                'b', 'a' => {
                    const dot = std.mem.indexOfScalar(u8, a, '.') orelse return error.BadArgument;
                    step.args[@intCast(step.nargs)] = std.fmt.parseInt(c_int, a[0..dot], 10) catch return error.BadArgument;
                    step.args[@intCast(step.nargs + 1)] = std.fmt.parseInt(c_int, a[dot + 1 ..], 10) catch return error.BadArgument;
                    step.nargs += 2;
                },
                else => {
                    step.args[@intCast(step.nargs)] = std.fmt.parseInt(c_int, a, 10) catch return error.BadArgument;
                    step.nargs += 1;
                },
            }
        }
        if (t.next() != null) return error.ExtraArgument;
        return step;
    }

    /// the quoted text at the start of s into out (0 to its end); the bytes it takes, up to a blank or the end
    fn parseText(s: []const u8, out: *[max_text + 1]u8) ParseError!usize {
        if (s[0] != '"') return error.BadArgument;
        var len: usize = 0;
        var i: usize = 1;
        while (true) {
            if (i >= s.len) return error.BadArgument;
            var ch = s[i];
            i += 1;
            switch (ch) {
                '"' => break,
                '\\' => {
                    if (i >= s.len) return error.BadArgument;
                    const e = s[i];
                    i += 1;
                    switch (e) {
                        '"', '\\' => ch = e,
                        'x' => {
                            if (i + 2 > s.len) return error.BadArgument;
                            ch = std.fmt.parseInt(u8, s[i .. i + 2], 16) catch return error.BadArgument;
                            if (ch == 0) return error.BadArgument;
                            i += 2;
                        },
                        else => return error.BadArgument,
                    }
                },
                else => if (ch < ' ') return error.BadArgument,
            }
            if (len == max_text) return error.BadArgument;
            out[len] = ch;
            len += 1;
        }
        if (i < s.len and s[i] != ' ' and s[i] != '\t') return error.BadArgument;
        return i;
    }

    /// the next step due by time (its time <= time), taken; null when none is due
    pub fn due(s: *Script, time: u32) ?Step {
        if (s.next >= s.len or s.steps[s.next].time > time) return null;
        s.next += 1;
        return s.steps[s.next - 1];
    }
};

/// the script line of a step (without the line end); error.NoSpaceLeft when buf is too short
pub fn format(buf: []u8, step: Step) ![]u8 {
    if (step.cmd < 1 or step.cmd > commands.len) return error.UnknownCommand;
    const cmd = commands[@intCast(step.cmd - 1)];
    var w: std.Io.Writer = .fixed(buf);
    try w.print("year {d} {d:0>2}:{d:0>2} {s}", .{ step.time / 1440, step.time % 1440 / 60, step.time % 60, cmd.name });
    var i: usize = 0;
    for (cmd.sig) |kind| {
        switch (kind) {
            'b', 'a' => {
                try w.print(" {d}.{d}", .{ step.args[i], step.args[i + 1] });
                i += 2;
            },
            't' => {
                try w.writeAll(" \"");
                for (std.mem.sliceTo(&step.text, 0)) |ch| switch (ch) {
                    '"', '\\' => try w.print("\\{c}", .{ch}),
                    ' '...'!', '#'...'[', ']'...'~' => try w.writeByte(ch),
                    else => try w.print("\\x{x:0>2}", .{ch}),
                };
                try w.writeByte('"');
            },
            else => {
                try w.print(" {d}", .{step.args[i]});
                i += 1;
            },
        }
    }
    return w.buffered();
}

test "a script parses into steps in time order" {
    var s = Script.parse(
        \\# a test
        \\year 0 09:30 treatment 4.0 4
        \\
        \\year 0 07:00 WAGE 4.0 120
        \\Year 1 06:05 Wage 14.2 70
    );
    try std.testing.expectEqual(@as(usize, 3), s.len);
    try std.testing.expectEqual(@as(u32, 0), s.bad);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(0, 6, 59)));
    const a = s.due(timeKey(0, 7, 0)).?;
    try std.testing.expectEqual(@as(c_int, 1), a.cmd);
    try std.testing.expectEqual(@as(c_int, 3), a.nargs);
    try std.testing.expectEqual([3]c_int{ 4, 0, 120 }, a.args[0..3].*);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(0, 9, 29)));
    try std.testing.expectEqual(@as(c_int, 2), s.due(timeKey(5, 0, 0)).?.cmd);
    const c = s.due(timeKey(5, 0, 0)).?;
    try std.testing.expectEqual(timeKey(1, 6, 5), c.time);
    try std.testing.expectEqual([3]c_int{ 14, 2, 70 }, c.args[0..3].*);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(5, 0, 0)));
}

test "steps of one time keep their order" {
    var s = Script.parse("year 0 10:00 WAGE 4.0 60\nyear 0 08:00 TREATMENT 4.0 1\r\nyear 0 10:00 TREATMENT 4.0 3\n");
    const t = timeKey(0, 10, 0);
    try std.testing.expectEqual(@as(c_int, 2), s.due(t).?.cmd);
    try std.testing.expectEqual(@as(c_int, 1), s.due(t).?.cmd);
    try std.testing.expectEqual(@as(c_int, 3), s.due(t).?.args[2]);
}

test "bad lines are skipped and counted" {
    const s = Script.parse("year 0 10:00 FLY 4.0 3\nyear 0 25:00 WAGE 4.0 1\nyear 0 10:00 WAGE 4 1\n" ++
        "year 0 10:00 WAGE 4.0\nyear 0 10:00 WAGE 4.0 1 2\nyear 0 10:00 WAGE 4.0 100\n10:00 WAGE 4.0 1\n");
    try std.testing.expectEqual(@as(usize, 1), s.len);
    try std.testing.expectEqual(@as(u32, 6), s.bad);
    try std.testing.expectEqual(@as(u32, 1), s.first_bad);
}

test "a formatted step parses back to itself" {
    var buf: [128]u8 = undefined;
    const step: Step = .{ .time = timeKey(2, 7, 5), .cmd = 1, .nargs = 3, .args = .{ 4, 1, 135, 0, 0, 0 }, .text = @splat(0) };
    const line = try format(&buf, step);
    try std.testing.expectEqualStrings("year 2 07:05 WAGE 4.1 135", line);
    try std.testing.expectEqual(step, try Script.parseLine(line));
    try std.testing.expectError(error.UnknownCommand, format(&buf, .{ .time = 0, .cmd = commands.len + 1, .nargs = 0, .args = @splat(0), .text = @splat(0) }));
}

test "a building of any owner: written and read as a building" {
    var buf: [128]u8 = undefined;
    const step = try Script.parseLine("year 0 15:30 patrol 41.2 1 3");
    try std.testing.expectEqual(@as(c_int, 4), step.nargs);
    try std.testing.expectEqual([4]c_int{ 41, 2, 1, 3 }, step.args[0..4].*);
    try std.testing.expectEqualStrings("year 0 15:30 PATROL 41.2 1 3", try format(&buf, step));
    try std.testing.expectError(error.BadArgument, Script.parseLine("year 0 15:30 PATROL 41 1 3"));
}

test "values only: a profession, a building's type and site" {
    var buf: [128]u8 = undefined;
    const step = try Script.parseLine("year 1 06:30 build 14 2");
    try std.testing.expectEqual(@as(c_int, 2), step.nargs);
    try std.testing.expectEqual([2]c_int{ 14, 2 }, step.args[0..2].*);
    try std.testing.expectEqualStrings("year 1 06:30 BUILD 14 2", try format(&buf, step));
    try std.testing.expectEqual(@as(c_int, 1), (try Script.parseLine("year 1 06:20 PROFESSION 9")).nargs);
    try std.testing.expectError(error.BadArgument, Script.parseLine("year 1 06:30 BUILD 14.0 2"));
}

test "a text: quoted, escaped, its bytes" {
    var s = Script.parse("year 0 10:00 NAME 4.0 \"Haus M\\xfcller\"\n" ++
        "year 0 11:00 name 4.1 \"\"   \n" ++
        "year 0 12:00 NAME 4.2 \"a \\\"b\\\" \\\\ #\"\n");
    try std.testing.expectEqual(@as(usize, 3), s.len);
    try std.testing.expectEqual(@as(u32, 0), s.bad);
    const a = s.due(timeKey(0, 10, 0)).?;
    try std.testing.expectEqual(@as(c_int, 3), a.cmd);
    try std.testing.expectEqual(@as(c_int, 2), a.nargs);
    try std.testing.expectEqualStrings("Haus M\xfcller", std.mem.sliceTo(&a.text, 0));
    try std.testing.expectEqualSlices(u8, &@as([20]u8, @splat(0)), a.text[12..]);
    try std.testing.expectEqualStrings("", std.mem.sliceTo(&s.due(timeKey(0, 11, 0)).?.text, 0));
    try std.testing.expectEqualStrings("a \"b\" \\ #", std.mem.sliceTo(&s.due(timeKey(0, 12, 0)).?.text, 0));
}

test "bad texts are skipped" {
    const s = Script.parse("year 0 10:00 NAME 4.0\n" ++ // missing
        "year 0 10:00 NAME 4.0 Haus\n" ++ // no quotes
        "year 0 10:00 NAME 4.0 \"Haus\n" ++ // no end
        "year 0 10:00 NAME 4.0 \"Haus\"x\n" ++ // no blank after it
        "year 0 10:00 NAME 4.0 \"Haus\" x\n" ++ // an extra argument
        "year 0 10:00 NAME 4.0 \"\\x00\"\n" ++ // a 0
        "year 0 10:00 NAME 4.0 \"\\xg0\"\n" ++ // not hex
        "year 0 10:00 NAME 4.0 \"\\n\"\n" ++ // an unknown escape
        "year 0 10:00 NAME 4.0 \"a\tb\"\n" ++ // a raw control character
        "year 0 10:00 NAME 4.0 \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"\n" ++ // 32 bytes
        "year 0 10:00 NAME 4.0 \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"\n"); // 31: taken
    try std.testing.expectEqual(@as(usize, 1), s.len);
    try std.testing.expectEqual(@as(u32, 10), s.bad);
}

test "a formatted text parses back to itself" {
    var buf: [256]u8 = undefined;
    var step: Step = .{ .time = timeKey(0, 8, 30), .cmd = 3, .nargs = 2, .args = .{ 4, 0, 0, 0, 0, 0 }, .text = @splat(0) };
    const texts = [_][]const u8{ "", "Haus M\xfcller", "a \"b\" \\ #~", "\x01\x7f\x80\xff", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa" };
    for (texts) |t| {
        step.text = @splat(0);
        @memcpy(step.text[0..t.len], t);
        const line = try format(&buf, step);
        try std.testing.expectEqual(step, try Script.parseLine(line));
    }
    step.text = @splat(0);
    @memcpy(step.text[0..15], "Haus M\xfcller \"1\"");
    try std.testing.expectEqualStrings("year 0 08:30 NAME 4.0 \"Haus M\\xfcller \\\"1\\\"\"", try format(&buf, step));
}
