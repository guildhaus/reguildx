//! The commands' rule, checked on their source: a command's apply reads only state equal on every machine
//! (README.md). A file of cmd/ reaches the state only through world.zig's handles and World's lookups: never C,
//! the C records behind the handles, the local machine or a generator of its own; and its transcendental functions
//! are dmath's (src/zig/dmath/), the same bits on every machine. Its tests too, which set up a TestWorld through its
//! helpers. The build lists cmd/ (build.zig, the option cmd_files), so a new file is checked without being named
//! here.

const std = @import("std");
const world = @import("world.zig");
const cmd_files = @import("cmd_files");

pub const Violation = struct {
    line: usize,
    token: []const u8,
    why: []const u8,
};

const allowed_imports = [_][]const u8{
    "\"std\"", "\"../world.zig\"", "\"../wire.zig\"", "\"../command.zig\"", "\"../apply.zig\"", "\"dmath\"",
};

const c_builtins = [_][]const u8{ "@cImport", "@cInclude", "@extern", "@export", "@embedFile" };

// raw: a handle's C record; the fields of World and TestWorld: the C arrays and tables behind the lookups
const hidden_fields: []const []const u8 = [_][]const u8{"raw"} ++
    @typeInfo(world.World).@"struct".field_names ++
    @typeInfo(world.TestWorld).@"struct".field_names;

// std's parts that read the machine (its clock, files, environment, threads) or draw numbers of their own
const local_std = [_][]const u8{ "Random", "crypto", "time", "Thread", "process", "fs", "os", "posix", "c", "net" };
const local_io = [_][]const u8{ "Clock", "Timestamp", "Dir", "File", "net" };

// zig's transcendental builtins: a library's function by the link, which may be a C runtime DLL's that differs
// between machines
const libm_builtins = [_][]const u8{ "@sin", "@cos", "@tan", "@exp", "@exp2", "@log", "@log2", "@log10" };
// std.math's rounding functions: not pinned to a version of the code, and pow goes through @exp and @log
const std_math_rounding = [_][]const u8{
    "pow",   "acos", "asin", "atan", "atan2", "log",   "log2",  "log10", "log1p", "expm1",
    "hypot", "cbrt", "sinh", "cosh", "tanh",  "asinh", "acosh", "atanh", "gamma", "lgamma",
};

// C's rand() and std's generators by any path: a draw only the simulation's generator makes equal on every machine
const generators = [_][]const u8{ "rand", "random", "Random" };

/// Every use in src of what the rule forbids, in order.
pub fn scan(gpa: std.mem.Allocator, src: [:0]const u8) !std.ArrayList(Violation) {
    var found: std.ArrayList(Violation) = .empty;
    errdefer found.deinit(gpa);
    var tokens = std.zig.Tokenizer.init(src);
    // the tokens before the current one, the nearest first
    var prev: [4]std.zig.Token = @splat(.{ .tag = .invalid, .loc = .{ .start = 0, .end = 0 } });
    while (true) {
        const t = tokens.next();
        if (t.tag == .eof) break;
        const text = src[t.loc.start..t.loc.end];
        const why: ?[]const u8 = switch (t.tag) {
            .builtin => if (oneOf(text, &c_builtins))
                "C or a file of this machine: boundary.zig's"
            else if (oneOf(text, &libm_builtins))
                "a library's transcendental function: dmath's"
            else
                null,
            .keyword_extern, .keyword_export => "C's symbols: boundary.zig's",
            .string_literal => if (prev[1].tag == .builtin and std.mem.eql(u8, slice(src, prev[1]), "@import") and
                prev[0].tag == .l_paren and !oneOf(text, &allowed_imports))
                "cmd/ imports only std, world.zig, wire.zig, command.zig, apply.zig"
            else
                null,
            .identifier => if (prev[0].tag == .period and oneOf(text, hidden_fields))
                "past the handles to the C records: a handle's accessor, a World lookup or a TestWorld helper"
            else if (prev[0].tag == .period and isPath(src, prev[1..], &.{"std"}) and oneOf(text, &local_std))
                "this machine's state or a generator of its own"
            else if (prev[0].tag == .period and isPath(src, prev[1..], &.{ "Io", "std" }) and oneOf(text, &local_io))
                "this machine's state"
            else if (prev[0].tag == .period and isPath(src, prev[1..], &.{"math"}) and oneOf(text, &std_math_rounding))
                "std.math's rounding function: dmath's"
            else if (oneOf(text, &generators))
                "a generator other than the simulation's"
            else
                null,
            else => null,
        };
        if (why) |w| try found.append(gpa, .{ .line = lineOf(src, t.loc.start), .token = text, .why = w });
        // shifted first: an array literal of prev into prev itself would read the elements it already wrote
        std.mem.copyBackwards(std.zig.Token, prev[1..], prev[0 .. prev.len - 1]);
        prev[0] = t;
    }
    return found;
}

/// Whether the tokens, nearest first, are the identifiers of path, nearest first, with periods between.
fn isPath(src: []const u8, tokens: []const std.zig.Token, path: []const []const u8) bool {
    for (path, 0..) |name, i| {
        const at = 2 * i;
        if (at >= tokens.len or tokens[at].tag != .identifier or !std.mem.eql(u8, slice(src, tokens[at]), name)) return false;
        if (i + 1 < path.len and (at + 1 >= tokens.len or tokens[at + 1].tag != .period)) return false;
    }
    return true;
}

fn slice(src: []const u8, t: std.zig.Token) []const u8 {
    return src[t.loc.start..t.loc.end];
}

fn oneOf(text: []const u8, list: []const []const u8) bool {
    for (list) |s| {
        if (std.mem.eql(u8, text, s)) return true;
    }
    return false;
}

fn lineOf(src: []const u8, at: usize) usize {
    return std.mem.countScalar(u8, src[0..at], '\n') + 1;
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("command.zig");

test "cmd/: every file keeps to the rule" {
    // a file of cmd/ the build missed would leave a command unchecked
    try testing.expect(cmd_files.names.len >= @typeInfo(command.Command).@"union".field_names.len);
    var broken = false;
    inline for (cmd_files.names) |name| {
        var found = try scan(testing.allocator, @embedFile("cmd/" ++ name));
        defer found.deinit(testing.allocator);
        for (found.items) |v| {
            std.debug.print("src/zig/sim/cmd/{s}:{d}: {s}: {s}\n", .{ name, v.line, v.token, v.why });
            broken = true;
        }
    }
    if (broken) return error.CommandRuleBroken;
}

test "scan: finds C, the records, the machine and generators" {
    const src =
        \\const c = @import("game_c");
        \\const boundary = @import("../boundary.zig");
        \\const h = @cImport({});
        \\extern var ai_PlayerId: c_int;
        \\fn f(w: World, o: Object) void {
        \\    _ = o.raw.ownerId;
        \\    _ = w.buildings[1];
        \\    _ = std.crypto.random.int(u8);
        \\    _ = std.Io.Clock.now;
        \\    _ = rand();
        \\    _ = @sin(1.0) + std.math.atan2(1.0, 2.0) + math.pow(f64, 2.0, 0.5);
        \\}
    ;
    var found = try scan(testing.allocator, src);
    defer found.deinit(testing.allocator);
    const want = [_]struct { usize, []const u8 }{
        .{ 1, "\"game_c\"" }, .{ 2, "\"../boundary.zig\"" }, .{ 3, "@cImport" }, .{ 4, "extern" },
        .{ 6, "raw" },        .{ 7, "buildings" },           .{ 8, "crypto" },   .{ 8, "random" },
        .{ 9, "Clock" },      .{ 10, "rand" },               .{ 11, "@sin" },    .{ 11, "atan2" },
        .{ 11, "pow" },
    };
    try testing.expectEqual(want.len, found.items.len);
    for (want, found.items) |w, v| {
        try testing.expectEqual(w[0], v.line);
        try testing.expectEqualStrings(w[1], v.token);
    }
}

test "scan: the handles, World's lookups, the trace's writer and comments are no violation" {
    const src =
        \\const std = @import("std");
        \\const world = @import("../world.zig");
        \\const dmath = @import("dmath");
        \\// o.raw, w.buildings, rand(), @sin(x): a comment
        \\/// "@import(\"game_c\")" in a doc comment
        \\pub fn apply(c: @This(), w: *const world.World, p: world.Player) !Effect {
        \\    const b = w.building(c.building) orelse return error.NoBuilding;
        \\    const s = "o.raw";
        \\    _ = dmath.sin(@sqrt(2.0)) + std.math.pi;
        \\    return .{ .player = p, .owner = b.owner(), .s = s };
        \\}
        \\fn trace(out: *std.Io.Writer) !void {}
    ;
    var found = try scan(testing.allocator, src);
    defer found.deinit(testing.allocator);
    try testing.expectEqual(0, found.items.len);
}
