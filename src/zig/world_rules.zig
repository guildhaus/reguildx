//! The World's fence in Zig, checked on the source (docs/world.md, the fence): the Zig code outside the simulation
//! (src/zig/sim/) and the World's own files (src/zig/world/) reads the World and never writes it. It reaches the
//! World's globals only by `world.read` (a *const) and the module's const values and types, never by its writable
//! pointers (`world.chars`, ...), `world.get` or another function of the module that is not a reader's, never by a
//! writable pointer to its records (`*world.Character`) or a World global's name at the link. The build lists every
//! .zig file under src/zig but those two folders (build.zig, the option view_files), so a new file is checked without
//! being named here; `writers` are the files outside them that write the World.
//!
//! Its read side: the simulation's and the World's files (the option sim_files) import only their own files and the
//! modules of `sim_modules`, never a view's, the engine's or the options', and name no symbol of the engine or the
//! view (`engine_prefixes`) beyond `sim_reads`.

const std = @import("std");
const world = @import("world");
const view_files = @import("view_files");
const sim_files = @import("sim_files");

pub const Violation = struct {
    line: usize,
    token: []const u8,
    why: []const u8,
};

/// the files outside src/zig/sim/ and src/zig/world/ that write the World, with why
pub const writers = [_]struct { []const u8, []const u8 }{
    .{ "simrng_c.zig", "the simulation's generators, which the C simulation draws from (include/simrng.h)" },
};

/// the world module's functions that only read: a file outside the simulation calls no other
const reading_fns = [_][]const u8{
    "read",           "global",      "valueCount", "putNetsumRow", "putNetsumRowAs", "putNetsumGlobal",
    "nextGeneration", "writeHeader", "Ref",
};

/// the world module's declarations a file outside the simulation may not name: its writable pointers and the
/// functions that are not a reader's
const writable_decls: []const []const u8 = blk: {
    var names: []const []const u8 = &.{};
    for (@typeInfo(world).@"struct".decl_names) |name| {
        const info = @typeInfo(@TypeOf(@field(world, name)));
        const writable = switch (info) {
            .pointer => |p| !p.attrs.@"const",
            .@"fn" => !oneOf(name, &reading_fns),
            else => false,
        };
        if (writable) names = names ++ .{name};
    }
    break :blk names;
};

const world_names: []const []const u8 = blk: {
    var names: []const []const u8 = &.{};
    for (world.globals) |g| names = names ++ .{g.c_name};
    break :blk names;
};

const Tag = std.zig.Token.Tag;

/// the modules the simulation's and the World's files import beside their own files
const sim_modules = [_][]const u8{ "std", "builtin", "world", "dmath", "aishared", "game_c", "cmd_files" };

/// the engine's and the view's names, by prefix (tools/readfence.zig fences the C units' reads of them)
const engine_prefixes = [_][]const u8{
    "d3_",  "d3anim_", "d3if_", "d3t_",      "d3sm_",     "d3path_",  "d3snd_",   "d2_",        "sv_",
    "gfx_", "snd_",    "di_",   "drawclock", "drawblend", "drawprev", "preview_", "ai_Options",
};

/// the engine's and the view's names the simulation's and the World's files name, with why
pub const sim_reads = [_]struct { []const u8, []const u8, []const u8 }{
    .{ "sim/anim_c.zig", "d3_MatFromAngles", "a matrix of the caller's angles: math" },
    .{ "sim/world/seam.zig", "sv_SetJobHere", "the job move's shared rule, which lives in sv.c" },
};

/// Every import of src, a file of the simulation or the World at `path` (from src/zig), outside its own files and
/// `sim_modules`, and every name of the engine or the view it names beyond `sim_reads`.
pub fn scanSim(gpa: std.mem.Allocator, path: []const u8, src: [:0]const u8) !std.ArrayList(Violation) {
    var found: std.ArrayList(Violation) = .empty;
    errdefer found.deinit(gpa);
    var tokens = std.zig.Tokenizer.init(src);
    var prev: [2]std.zig.Token = @splat(.{ .tag = .invalid, .loc = .{ .start = 0, .end = 0 } });
    while (true) {
        const t = tokens.next();
        if (t.tag == .eof) break;
        const text = src[t.loc.start..t.loc.end];
        var why: ?[]const u8 = null;
        switch (t.tag) {
            .string_literal => if (prev[0].tag == .l_paren and prev[1].tag == .builtin and
                std.mem.eql(u8, slice(src, prev[1]), "@import") and !simImport(path, unquoted(text)))
            {
                why = "an import outside the simulation and the World: they read only World, Assets and Derived";
            },
            .identifier => if (engineName(text) and !simRead(path, text)) {
                why = "the engine's or the view's: the simulation reads only World, Assets and Derived";
            },
            else => {},
        }
        if (why) |w| try found.append(gpa, .{ .line = lineOf(src, t.loc.start), .token = text, .why = w });
        prev[1] = prev[0];
        prev[0] = t;
    }
    return found;
}

fn simImport(path: []const u8, name: []const u8) bool {
    if (!std.mem.endsWith(u8, name, ".zig")) return oneOf(name, &sim_modules);
    var buf: [256]u8 = undefined;
    var fba = std.heap.FixedBufferAllocator.init(&buf);
    const dir = std.fs.path.dirnamePosix(path) orelse "";
    const full = std.fs.path.resolvePosix(fba.allocator(), &.{ dir, name }) catch return false;
    return std.mem.startsWith(u8, full, "sim/") or std.mem.startsWith(u8, full, "world/");
}

fn engineName(text: []const u8) bool {
    for (engine_prefixes) |p| if (std.mem.startsWith(u8, text, p)) return true;
    return false;
}

fn simRead(path: []const u8, name: []const u8) bool {
    for (sim_reads) |r| if (std.mem.eql(u8, r[0], path) and std.mem.eql(u8, r[1], name)) return true;
    return false;
}

/// Every use in src of what the fence forbids, in order.
pub fn scan(gpa: std.mem.Allocator, src: [:0]const u8) !std.ArrayList(Violation) {
    var found: std.ArrayList(Violation) = .empty;
    errdefer found.deinit(gpa);
    // the names bound to the world module (`const world = @import("world");` and its copies)
    var aliases: std.ArrayList([]const u8) = .empty;
    defer aliases.deinit(gpa);
    var tokens = std.zig.Tokenizer.init(src);
    // the tokens before the current one, the nearest first
    var prev: [6]std.zig.Token = @splat(.{ .tag = .invalid, .loc = .{ .start = 0, .end = 0 } });
    while (true) {
        const t = tokens.next();
        if (t.tag == .eof) break;
        const text = src[t.loc.start..t.loc.end];
        var why: ?[]const u8 = null;
        switch (t.tag) {
            .identifier => if (prev[0].tag == .period) {
                const on_world = isAlias(src, prev[1], aliases.items) or isWorldImport(src, prev[1..]);
                if (on_world and oneOf(text, writable_decls))
                    why = "the World writable: world.read"
                else if (isAlias(src, prev[1], aliases.items) and writablePointer(src, prev[2..]))
                    why = "a writable pointer to the World: *const";
            } else if (prev[0].tag == .keyword_var and prev[1].tag == .keyword_extern and oneOf(text, world_names)) {
                why = "a World global writable by the link: world.read";
            },
            .string_literal => if (prev[0].tag == .equal and prev[1].tag == .identifier and
                std.mem.eql(u8, slice(src, prev[1]), "name") and oneOf(unquoted(text), world_names))
            {
                why = "a World global by the link: world.read";
            },
            .builtin => if (std.mem.eql(u8, text, "@constCast") and aliases.items.len > 0) {
                why = "const cast off beside the World";
            },
            .semicolon => if (aliasBound(src, prev[0..], aliases.items)) |name| try aliases.append(gpa, name),
            else => {},
        }
        if (why) |w| try found.append(gpa, .{ .line = lineOf(src, t.loc.start), .token = text, .why = w });
        std.mem.copyBackwards(std.zig.Token, prev[1..], prev[0 .. prev.len - 1]);
        prev[0] = t;
    }
    return found;
}

fn isAlias(src: []const u8, t: std.zig.Token, aliases: []const []const u8) bool {
    return t.tag == .identifier and oneOf(slice(src, t), aliases);
}

/// whether the tokens, nearest first, end `@import("world")`
fn isWorldImport(src: []const u8, tokens: []const std.zig.Token) bool {
    return tokens.len >= 4 and tokens[0].tag == .r_paren and tokens[1].tag == .string_literal and
        std.mem.eql(u8, slice(src, tokens[1]), "\"world\"") and tokens[2].tag == .l_paren and
        tokens[3].tag == .builtin and std.mem.eql(u8, slice(src, tokens[3]), "@import");
}

/// whether the tokens, nearest first, end a pointer type's prefix without const: `*`, `[]`, `[*]`, `[*c]`
fn writablePointer(src: []const u8, tokens: []const std.zig.Token) bool {
    if (tokens.len < 1) return false;
    if (tokens[0].tag == .asterisk) return true;
    if (tokens[0].tag != .r_bracket or tokens.len < 2) return false;
    if (tokens[1].tag == .l_bracket or tokens[1].tag == .asterisk) return true;
    return tokens.len >= 3 and tokens[1].tag == .identifier and std.mem.eql(u8, slice(src, tokens[1]), "c") and
        tokens[2].tag == .asterisk;
}

/// the name a statement ending before `;` binds to the world module: `const N = @import("world")` or `const N = A`
/// of an alias A
fn aliasBound(src: []const u8, tokens: []const std.zig.Token, aliases: []const []const u8) ?[]const u8 {
    if (isWorldImport(src, tokens) and tokens.len >= 6 and tokens[4].tag == .equal and tokens[5].tag == .identifier)
        return slice(src, tokens[5]);
    if (tokens.len >= 3 and isAlias(src, tokens[0], aliases) and tokens[1].tag == .equal and
        tokens[2].tag == .identifier)
        return slice(src, tokens[2]);
    return null;
}

fn unquoted(literal: []const u8) []const u8 {
    return if (literal.len >= 2) literal[1 .. literal.len - 1] else literal;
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

fn isWriter(name: []const u8) bool {
    for (writers) |w| if (std.mem.eql(u8, w[0], name)) return true;
    return false;
}

test "src/zig: every file outside the simulation keeps to the fence" {
    var broken = false;
    inline for (view_files.names) |name| {
        if (!isWriter(name)) {
            var found = try scan(testing.allocator, @embedFile(name));
            defer found.deinit(testing.allocator);
            for (found.items) |v| {
                std.debug.print("src/zig/{s}:{d}: {s}: {s}\n", .{ name, v.line, v.token, v.why });
                broken = true;
            }
        }
    }
    if (broken) return error.WorldFenceBroken;
}

test "src/zig: the simulation's and the World's files read only their own" {
    var broken = false;
    inline for (sim_files.names) |name| {
        var found = try scanSim(testing.allocator, name, @embedFile(name));
        defer found.deinit(testing.allocator);
        for (found.items) |v| {
            std.debug.print("src/zig/{s}:{d}: {s}: {s}\n", .{ name, v.line, v.token, v.why });
            broken = true;
        }
    }
    if (broken) return error.ReadFenceBroken;
}

test "sim_reads: each a file the build lists, naming its read" {
    inline for (sim_reads) |r| {
        const listed = for (sim_files.names) |name| {
            if (std.mem.eql(u8, name, r[0])) break true;
        } else false;
        try testing.expect(listed);
        try testing.expect(std.mem.indexOf(u8, @embedFile(r[0]), r[1]) != null);
        try testing.expect(r[2].len > 0);
    }
}

test "scanSim: imports outside and the engine's names are found" {
    const src =
        \\const std = @import("std");
        \\const world = @import("world");
        \\const act = @import("../world/action.zig");
        \\const own = @import("apply.zig");
        \\const draw = @import("../../drawclock.zig");
        \\const zio = @import("zio");
        \\extern fn d3_FindAnim(name: [*:0]const u8) ?*anyopaque;
        \\extern fn d3_MatFromAngles(v: *const f32, m: *[16]f32) void;
        \\// d3_FindAnim in a comment
        \\const text = "sv_IsAtDoor";
    ;
    var found = try scanSim(testing.allocator, "sim/anim_c.zig", src);
    defer found.deinit(testing.allocator);
    const want = [_]struct { usize, []const u8 }{
        .{ 5, "\"../../drawclock.zig\"" }, .{ 6, "\"zio\"" }, .{ 7, "d3_FindAnim" },
    };
    try testing.expectEqual(want.len, found.items.len);
    for (want, found.items) |x, v| {
        try testing.expectEqual(x[0], v.line);
        try testing.expectEqualStrings(x[1], v.token);
    }
}

test "writers: each is a file the build lists, and writes the World" {
    for (writers) |w| {
        const listed = for (view_files.names) |name| {
            if (std.mem.eql(u8, name, w[0])) break true;
        } else false;
        try testing.expect(listed);
    }
    inline for (writers) |w| {
        var found = try scan(testing.allocator, @embedFile(w[0]));
        defer found.deinit(testing.allocator);
        try testing.expect(found.items.len > 0);
    }
}

test "scan: finds the World's writable ways" {
    const src =
        \\const world = @import("world");
        \\const w = world;
        \\extern var ai_Chars: [768]world.Character;
        \\fn f(c: *world.Character, s: []world.Building, p: [*c]w.Object) void {
        \\    world.chars[0].age = 1;
        \\    _ = w.get(w.global("ai_Clock"));
        \\    _ = @import("world").buildings;
        \\    _ = @extern(*u8, .{ .name = "ai_Ids" });
        \\    _ = @constCast(world.read(world.global("ai_Clock")));
        \\    world.setStarts();
        \\}
    ;
    var found = try scan(testing.allocator, src);
    defer found.deinit(testing.allocator);
    const want = [_]struct { usize, []const u8 }{
        .{ 3, "ai_Chars" }, .{ 4, "Character" }, .{ 4, "Building" },   .{ 4, "Object" },     .{ 5, "chars" },
        .{ 6, "get" },      .{ 7, "buildings" }, .{ 8, "\"ai_Ids\"" }, .{ 9, "@constCast" }, .{ 10, "setStarts" },
    };
    try testing.expectEqual(want.len, found.items.len);
    for (want, found.items) |x, v| {
        try testing.expectEqual(x[0], v.line);
        try testing.expectEqualStrings(x[1], v.token);
    }
}

test "scan: reading the World, its types and other modules are no violation" {
    const src =
        \\const world = @import("world");
        \\const simrng = @import("world").simrng;
        \\const other = @import("other");
        \\// world.chars, world.get: a comment
        \\extern var main_GamePath: [264]u8;
        \\fn f(c: *const world.Character, s: []const world.Event) void {
        \\    const clock = world.read(world.global("ai_Clock"));
        \\    world.putNetsumRow(&row, world.Event, &s[0]);
        \\    _ = other.chars;
        \\    _ = other.get();
        \\    _ = @constCast(c);
        \\    _ = .{ clock, world.event.shared_count, @sizeOf(world.Action) };
        \\}
    ;
    var found = try scan(testing.allocator, src);
    defer found.deinit(testing.allocator);
    // the @constCast on line 11 is in a file that names the World: it counts
    try testing.expectEqual(1, found.items.len);
    try testing.expectEqual(11, found.items[0].line);
}
