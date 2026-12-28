//! Prints a game's threads' stacks, the "stacks" step: `zig build stacks -- <dump file or pid>`.
//!
//! cdb (.toolchain/cdb, tools/bootstrap.cmd) reads a minidump, or attaches to a running game without stopping it
//! for good (noninvasive: its threads are suspended while cdb reads them, then resumed), in batch mode: every
//! thread's stack with its source lines from reguildx.pdb, then the locals of the main thread's (thread 0's) top
//! frames in the game. netsim's --dump-on-stall prints the main thread's part of each game's dump through `write`.

const std = @import("std");
const Io = std.Io;
const Allocator = std.mem.Allocator;

/// the main thread's frames in the game whose locals are printed
const local_frames = 3;
/// the main thread's frames searched for them: a stalled game waits a few system frames deep
const searched_frames = 16;
/// a cdb run on a dump takes about a second
const cdb_timeout_s = 120;

pub const Scope = enum { all, main };

/// what cdb reads: a dump file, or a running game's process
pub const Target = union(enum) { dump: []const u8, pid: u32 };

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stdout().writer(io, &buf);
    const out = &fw.interface;
    if (args.len != 4) {
        try out.print("usage: stacks <cdb.exe> <symbol dir> <dump file or pid>\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    const target: Target = if (std.fmt.parseInt(u32, args[3], 10)) |pid| .{ .pid = pid } else |_| .{ .dump = args[3] };
    const ok = write(io, arena, init.environ_map, args[1], args[2], target, .all, out) catch |err| blk: {
        out.print("stacks: {t}\n", .{err}) catch {};
        break :blk false;
    };
    out.flush() catch {};
    std.process.exit(if (ok) 0 else 1);
}

/// Writes a full minidump of process pid to path with the 32-bit writer (tools/dump.zig); false when it failed (its
/// message printed).
pub fn dump(io: Io, arena: Allocator, dump_exe: []const u8, pid: u32, path: []const u8, out: *Io.Writer) !bool {
    const pid_text = try std.fmt.allocPrint(arena, "{d}", .{pid});
    const res = try std.process.run(arena, io, .{ .argv = &.{ dump_exe, pid_text, path } });
    try out.writeAll(res.stdout);
    try out.writeAll(res.stderr);
    return res.term == .exited and res.term.exited == 0;
}

// cdb's output between these lines is kept: before them it greets, after them it unloads
const mark_exception = "@@exception";
const mark_stacks = "@@stacks";
const mark_locals = "@@locals";
const mark_end = "@@end";

/// cdb's stacks of target (every thread's, or the main thread's), then the main thread's top frames in the game
/// with their locals; symbols from sym_dir (reguildx.pdb). False when cdb is missing or failed (its message printed).
pub fn write(
    io: Io,
    arena: Allocator,
    env: *const std.process.Environ.Map,
    cdb: []const u8,
    sym_dir: []const u8,
    target: Target,
    scope: Scope,
    out: *Io.Writer,
) !bool {
    Io.Dir.cwd().access(io, cdb, .{}) catch {
        try out.print("stacks: no cdb at {s}: tools\\bootstrap.cmd installs it\n", .{cdb});
        return false;
    };
    var cmds: std.ArrayList(u8) = .empty;
    // a crash record's dump (include/crash.h) holds the exception: its record and the crashed thread's stack as the
    // exception left it (the thread itself now waits in the handler); another dump has none, and .ecxr fails
    try cmds.print(arena, ".echo {s}; .exr -1; .ecxr; kn 64; .echo {s}; {s}; .echo {s}; ~0s; .ecxr", .{
        mark_exception, mark_stacks, if (scope == .all) "~*kn" else "~0kn", mark_locals,
    });
    for (0..searched_frames) |k| try cmds.print(arena, "; .frame 0x{x}; dv /t", .{k});
    // a noninvasive attach ends with a detach, which resumes the game
    try cmds.print(arena, "; .echo {s}; {s}", .{ mark_end, if (target == .pid) "qd" else "q" });

    var argv: std.ArrayList([]const u8) = .empty;
    try argv.append(arena, cdb);
    switch (target) {
        .dump => |path| try argv.appendSlice(arena, &.{ "-z", path }),
        .pid => |pid| try argv.appendSlice(arena, &.{ "-pv", "-p", try std.fmt.allocPrint(arena, "{d}", .{pid}) }),
    }
    // a dump's own folder first: a release's crash record goes with that release's reguildx.pdb (zig build dist)
    const sym_path = switch (target) {
        .dump => |path| if (std.fs.path.dirname(path)) |d|
            try std.fmt.allocPrint(arena, "{s};{s}", .{ d, sym_dir })
        else
            sym_dir,
        .pid => sym_dir,
    };
    try argv.appendSlice(arena, &.{ "-y", sym_path, "-lines", "-noshell", "-c", cmds.items });

    var child_env = try env.clone(arena);
    // only the game's symbols: a symbol server in these would make cdb fetch the system's over the network
    _ = child_env.swapRemove("_NT_SYMBOL_PATH");
    _ = child_env.swapRemove("_NT_ALT_SYMBOL_PATH");
    // cdb keeps its extension gallery's state under %LOCALAPPDATA%\DBG: in the toolchain instead of the profile
    try child_env.put("LOCALAPPDATA", try std.fs.path.join(arena, &.{ std.fs.path.dirname(cdb) orelse ".", "home" }));
    const res = std.process.run(arena, io, .{
        .argv = argv.items,
        .environ_map = &child_env,
        .timeout = .{ .duration = .{ .raw = .fromSeconds(cdb_timeout_s), .clock = .awake } },
    }) catch |err| {
        try out.print("stacks: cdb: {t}\n", .{err});
        return false;
    };
    const text = try normalize(arena, res.stdout);
    const stacks = between(text, mark_stacks, mark_locals) orelse {
        try out.print("stacks: cdb failed ({any}):\n{s}{s}", .{ res.term, res.stdout, res.stderr });
        return false;
    };
    const exception = crashed(between(text, mark_exception, mark_stacks) orelse "");
    if (exception) |e| {
        try out.writeAll("the exception and the crashed thread's stack:\n");
        try out.writeAll(e);
        try out.writeAll("every thread's stack now:\n");
    }
    try out.writeAll(stacks);
    const frames = try gameFrames(arena, between(text, mark_locals, mark_end) orelse "", local_frames);
    if (frames.len > 0) {
        try out.print("the locals of {s}'s top {d} frames in the game:\n", .{
            if (exception != null) "the crashed thread" else "thread 0", frames.len,
        });
        for (frames) |f| try out.writeAll(f);
    }
    return true;
}

/// text without carriage returns
fn normalize(arena: Allocator, text: []const u8) ![]const u8 {
    const buf = try arena.alloc(u8, text.len);
    var n: usize = 0;
    for (text) |c| if (c != '\r') {
        buf[n] = c;
        n += 1;
    };
    return buf[0..n];
}

/// .exr's and .ecxr's output when the dump holds an exception: a frame line follows its context
fn crashed(text: []const u8) ?[]const u8 {
    if (std.mem.indexOf(u8, text, "ExceptionCode:") == null) return null;
    var lines = std.mem.splitScalar(u8, text, '\n');
    while (lines.next()) |line| if (isFrameLine(line)) return text;
    return null;
}

/// the lines after the line `from` and before the line `to` (cdb echoes them on their own lines)
fn between(text: []const u8, from: []const u8, to: []const u8) ?[]const u8 {
    const a = lineEndAfter(text, 0, from) orelse return null;
    const b = std.mem.indexOfPos(u8, text, a, to) orelse return null;
    const line_start = if (std.mem.lastIndexOfScalar(u8, text[0..b], '\n')) |nl| nl + 1 else 0;
    return text[a..@max(a, line_start)];
}

/// the position after the line holding the first `marker` at or after pos (not in the echo of the command line)
fn lineEndAfter(text: []const u8, pos: usize, marker: []const u8) ?usize {
    var at = pos;
    while (std.mem.indexOfPos(u8, text, at, marker)) |i| {
        const line_start = if (std.mem.lastIndexOfScalar(u8, text[0..i], '\n')) |nl| nl + 1 else 0;
        const line_end = std.mem.indexOfScalarPos(u8, text, i, '\n') orelse text.len;
        if (std.mem.eql(u8, std.mem.trim(u8, text[line_start..line_end], " "), marker))
            return @min(line_end + 1, text.len);
        at = i + marker.len;
    }
    return null;
}

/// The first `max` blocks of `.frame k; dv /t` output whose frame is in the game with its source line: a block
/// starts at a frame line ("0a 0342f5e4 00765ee2     reguildx!sv_RunFrame+0x530 [...\sv.c @ 7754]").
fn gameFrames(arena: Allocator, text: []const u8, max: usize) ![]const []const u8 {
    var blocks: std.ArrayList([]const u8) = .empty;
    var start: ?usize = null;
    var at: usize = 0;
    while (at <= text.len) {
        const end = if (std.mem.indexOfScalarPos(u8, text, at, '\n')) |e| e + 1 else text.len;
        if (at == text.len or isFrameLine(text[at..end])) {
            if (start) |s| {
                const block = text[s..at];
                const head = block[0 .. std.mem.indexOfScalar(u8, block, '\n') orelse block.len];
                if (std.mem.indexOf(u8, head, " reguildx!") != null and std.mem.indexOf(u8, head, " @ ") != null) {
                    try blocks.append(arena, block);
                    if (blocks.items.len == max) break;
                }
            }
            start = if (at == text.len) null else at;
        }
        if (at == text.len) break;
        at = end;
    }
    return blocks.items;
}

/// a line of `.frame`'s: two hex digits of the frame number, then a blank
fn isFrameLine(line: []const u8) bool {
    return line.len > 3 and std.ascii.isHex(line[0]) and std.ascii.isHex(line[1]) and line[2] == ' ';
}

test "the stacks and the main thread's frames in the game, from cdb's output" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const text =
        \\0:000> cdb: Reading initial command '.echo @@stacks; ~0kn; .echo @@locals; .echo @@end; q'
        \\@@stacks
        \\ # ChildEBP RetAddr
        \\00 0342ef44 0069f68e     ntdll!NtWaitForSingleObject+0xc
        \\01 0342f5e4 00765ee2     reguildx!sv_RunFrame+0x530 [C:\r\src\sv.c @ 7754]
        \\@@locals
        \\00 0342ef44 0069f68e     ntdll!NtWaitForSingleObject+0xc
        \\Unable to enumerate locals, Win32 error 0n318
        \\01 0342f5e4 00765ee2     reguildx!sv_RunFrame+0x530 [C:\r\src\sv.c @ 7754]
        \\0342f5ec          int mask = 0n425983
        \\02 0342f61c 007c6099     reguildx!ai_GameFrame+0x1a2 [C:\r\src\lc.c @ 2670]
        \\@@end
        \\quit:
        \\
    ;
    const stacks = between(text, mark_stacks, mark_locals).?;
    try std.testing.expect(std.mem.startsWith(u8, stacks, " # ChildEBP"));
    try std.testing.expect(std.mem.endsWith(u8, stacks, "sv.c @ 7754]\n"));
    const frames = try gameFrames(arena.allocator(), between(text, mark_locals, mark_end).?, 3);
    try std.testing.expectEqual(@as(usize, 2), frames.len);
    try std.testing.expect(std.mem.endsWith(u8, frames[0], "int mask = 0n425983\n"));
    try std.testing.expect(std.mem.startsWith(u8, frames[1], "02 "));
}
