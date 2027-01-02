//! Finds where a recorded network game's machines parted, to the sim step or the message, the "netbisect" step:
//! `zig build netbisect -- [recording ...] [--ignore name,...] [--timeout S] [game args...]`
//!
//! The recordings are those of one game's machines (NETRECORD, include/netrec.h; `zig build netsim -- --record`
//! writes netrec-p<k>.rec in the run directory), by default every netrec-p<k>.rec there; a relative path is looked
//! up in the current directory, then in the run directory. Each one's game log, netsum-p<k>.log in the run
//! directory, names the first minute whose totals differ (tools/netsum_diff.zig), the n-th of the logs. Every
//! recording is then replayed at once, each in a copy of the game as netreplay starts it (tools/netreplay.zig), with
//! NETSUM=bisect and STEPSUM=<n> (include/netsum.h): from the minute before's hash on, each replay hashes the state
//! after every sim step and every message's handler into bisect-p<k>.steps.log and .detail, and ends after the n-th
//! minute. A replay that does not give its game's minutes up to the n-th is reported: what parted the machines is
//! then not in the messages alone (the frames, a machine's options or presentation), and the points are not
//! compared. Else the step logs are compared as netsum logs (the points in their order), and the first point whose
//! totals differ is printed with what ran before it on each machine (a step's number, a message's type, sender,
//! sequence number and first data byte), then netsum-diff's parts and fields of that point (--ignore is passed on).
//! Further arguments go to every replay (e.g. WORLDGUARD=2).
//!
//! Exit code: 0 the point was found, 1 none (the logs agree, a replay does not give its game, the points agree), 2
//! an error (a replay that crashed or ran past --timeout S, default 3600, a file that cannot be read).

const std = @import("std");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;
const HANDLE = std.os.windows.HANDLE;
const diff = @import("netsum_diff");
const replay = @import("netreplay");

extern "kernel32" fn GetExitCodeProcess(h: HANDLE, code: *u32) callconv(.winapi) i32;
extern "kernel32" fn WaitForSingleObject(h: HANDLE, ms: u32) callconv(.winapi) u32;
extern "kernel32" fn GetProcessId(h: HANDLE) callconv(.winapi) u32;

const prefix = "bisect";
const max_players = 16;

const Options = struct {
    recordings: std.ArrayList([]const u8) = .empty,
    ignore: ?[]const u8 = null,
    timeout_s: u32 = 3600,
    game_args: std.ArrayList([]const u8) = .empty,
};

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stdout().writer(io, &buf);
    const out = &fw.interface;
    if (args.len < 4) {
        try out.print("usage: netbisect <run dir> <reguildx.exe> <netsum-diff.exe> [options]\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    const cwd = Dir.cwd();
    const run_dir = try cwd.realPathFileAlloc(io, args[1], arena);
    const exe = try cwd.realPathFileAlloc(io, args[2], arena);
    const diff_exe = try cwd.realPathFileAlloc(io, args[3], arena);
    const code = run(io, arena, run_dir, exe, diff_exe, args[4..], out) catch |err| blk: {
        out.print("netbisect: {t}\n", .{err}) catch {};
        break :blk 2;
    };
    out.flush() catch {};
    std.process.exit(code);
}

fn parseOptions(arena: Allocator, args: []const []const u8) !Options {
    var o: Options = .{};
    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        const a = args[i];
        const has_value = i + 1 < args.len;
        if (std.mem.eql(u8, a, "--ignore") and has_value) {
            i += 1;
            o.ignore = args[i];
        } else if (std.mem.eql(u8, a, "--timeout") and has_value) {
            i += 1;
            o.timeout_s = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.ascii.endsWithIgnoreCase(a, ".rec")) {
            try o.recordings.append(arena, a);
        } else {
            try o.game_args.append(arena, a);
        }
    }
    return o;
}

/// the player of a recording named netrec-p<k>.rec (any case, any folder)
pub fn recordingPlayer(path: []const u8) ?u32 {
    const name = std.fs.path.basename(path);
    const stem = "netrec-p";
    if (name.len <= stem.len + 4 or !std.ascii.startsWithIgnoreCase(name, stem)) return null;
    return std.fmt.parseInt(u32, name[stem.len .. name.len - 4], 10) catch null;
}

const Player = struct {
    k: u32,
    rec: []const u8,
    game_log: []const diff.Minute = &.{},
    child: ?std.process.Child = null,
    status: u32 = 0xFFFFFFFF,
};

fn lessByPlayer(_: void, a: Player, b: Player) bool {
    return a.k < b.k;
}

/// the note lines ("# ...") right after the summary line of the point `when` in a steps log
fn pointNotes(text: []const u8, when: []const u8) []const u8 {
    var lines = std.mem.splitScalar(u8, text, '\n');
    while (lines.next()) |line| {
        const w = diff.splitWhen(std.mem.trimEnd(u8, line, "\r")) orelse continue;
        if (!std.mem.eql(u8, w.when, when)) continue;
        const start = lines.index orelse return "";
        var end = start;
        while (lines.next()) |l| {
            if (l.len == 0 or l[0] != '#') break;
            end = lines.index orelse text.len;
        }
        return std.mem.trimEnd(u8, text[start..end], "\r\n");
    }
    return "";
}

fn run(
    io: Io,
    arena: Allocator,
    run_dir: []const u8,
    exe: []const u8,
    diff_exe: []const u8,
    args: []const []const u8,
    out: *Io.Writer,
) !u8 {
    const o = try parseOptions(arena, args);
    var dir = try Dir.cwd().openDir(io, run_dir, .{ .iterate = true });
    defer dir.close(io);

    var players: std.ArrayList(Player) = .empty;
    if (o.recordings.items.len == 0) {
        var it = dir.iterate();
        while (try it.next(io)) |e| {
            if (e.kind != .file) continue;
            const k = recordingPlayer(e.name) orelse continue;
            try players.append(arena, .{ .k = k, .rec = try dir.realPathFileAlloc(io, e.name, arena) });
        }
    } else for (o.recordings.items) |r| {
        const path = Dir.cwd().realPathFileAlloc(io, r, arena) catch try dir.realPathFileAlloc(io, r, arena);
        const k = recordingPlayer(path) orelse {
            try out.print("netbisect: {s}: not named netrec-p<k>.rec, whose player it would tell\n", .{path});
            return 2;
        };
        try players.append(arena, .{ .k = k, .rec = path });
    }
    std.mem.sort(Player, players.items, {}, lessByPlayer);
    if (players.items.len < 2 or players.items.len > max_players) {
        try out.print("netbisect: {d} recordings in {s}: a game of 2 to {d} machines is needed\n", .{
            players.items.len, run_dir, max_players,
        });
        return 2;
    }

    // the first minute the game logs differ at, and its number among the minutes
    const logs = try arena.alloc([]const diff.Minute, players.items.len);
    for (players.items, logs) |*p, *l| {
        const name = try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{p.k});
        const beside = try std.fs.path.join(arena, &.{ std.fs.path.dirname(p.rec) orelse ".", name });
        const text = Dir.cwd().readFileAlloc(io, beside, arena, .unlimited) catch
            dir.readFileAlloc(io, name, arena, .unlimited) catch |err| {
            try out.print("netbisect: cannot read {s} beside {s} or in {s}: {t}\n", .{ name, p.rec, run_dir, err });
            return 2;
        };
        p.game_log = try diff.parseLog(arena, text);
        l.* = p.game_log;
    }
    var ignore: std.ArrayList([]const u8) = .empty;
    if (o.ignore) |ig| {
        var it = std.mem.tokenizeScalar(u8, ig, ',');
        while (it.next()) |name| try ignore.append(arena, name);
    }
    const opts: diff.Options = .{ .ignore = ignore.items };
    const c = diff.compare(logs, opts);
    const minute = c.first_diff orelse {
        try out.print(
            "netbisect: the game logs agree in their {d} minutes in common: nothing to bisect\n",
            .{c.common},
        );
        return 1;
    };
    const n = c.first_diff_index[0] + 1;
    if (n < 2) {
        try out.print(
            "netbisect: the logs differ at their first minute ({s}), no minute before to start from\n",
            .{minute},
        );
        return 1;
    }
    const before = logs[0][n - 2].when;
    const key = diff.whenKey(before) orelse return error.BadMinute;
    try out.print("netbisect: the game logs first differ at {s}: the replays hash the points after {s}\n", .{
        minute, before,
    });

    // every recording replayed at once, up to that minute
    try deleteOwnFiles(io, dir);
    for (players.items) |*p| {
        const data = try Dir.cwd().readFileAlloc(io, p.rec, arena, .unlimited);
        const hdr = replay.parseHeader(data) catch |err| {
            try out.print("netbisect: {s}: {t}\n", .{ p.rec, err });
            return 2;
        };
        if (std.mem.indexOfScalar(u8, p.rec, ' ') != null) {
            try out.print(
                "netbisect: the recording's path must not hold blanks (the game reads REPLAY= to a blank)\n",
                .{},
            );
            return 2;
        }
        var argv: std.ArrayList([]const u8) = .empty;
        try argv.append(arena, exe);
        var toks = std.mem.tokenizeScalar(u8, hdr.cmd, ' ');
        while (toks.next()) |t| if (replay.keepOption(t)) try argv.append(arena, t);
        try argv.appendSlice(arena, &.{
            "MULTI",
            "MINIMIZED",
            "NOSOUND",
            "LOOPBACK",
            "NETSUMDETAIL",
            "WORLDGUARD=1",
            "NODRAW=3",
            "NETSUM=" ++ prefix,
            try std.fmt.allocPrint(arena, "REPLAY={s}", .{p.rec}),
            try std.fmt.allocPrint(arena, "STEPSUM={d}:{d:0>2}:{d:0>2}", .{ key[0], key[1], key[2] }),
        });
        try argv.appendSlice(arena, o.game_args.items);
        p.child = try std.process.spawn(io, .{
            .argv = argv.items,
            .cwd = .{ .path = run_dir },
            .stdin = .ignore,
            .stdout = .ignore,
            .stderr = .ignore,
        });
        try out.print("netbisect: player {d}'s replay started (pid {d})\n", .{ p.k, GetProcessId(p.child.?.id.?) });
    }
    try out.flush();
    const start = Io.Timestamp.now(io, .awake);
    var failed = false;
    for (players.items) |*p| {
        var child = p.child.?;
        while (WaitForSingleObject(child.id.?, 1000) != 0) {
            const secs = @divTrunc(start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds(), 1000);
            if (secs >= o.timeout_s) {
                try out.print("netbisect: player {d}'s replay still runs after {d} s, stopped\n", .{ p.k, secs });
                child.kill(io);
                failed = true;
                break;
            }
        } else {
            if (GetExitCodeProcess(child.id.?, &p.status) == 0) p.status = 0xFFFFFFFF;
            _ = try child.wait(io);
            const ms: u64 = @intCast(@max(start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds(), 0));
            try out.print("netbisect: player {d}'s replay ended after {d}.{d:0>3} s: exit code 0x{X}{s}\n", .{
                p.k, ms / 1000, ms % 1000, p.status, if (p.status >= 0xC0000000) " (a crash)" else "",
            });
            if (p.status != 0 and p.status != 4) failed = true;
        }
    }
    if (failed) return 2;

    // each replay gives its game's minutes up to the first differing one
    var reproduced = true;
    for (players.items, 0..) |p, i| {
        const upto = c.first_diff_index[i] + 1;
        const name = try std.fmt.allocPrint(arena, prefix ++ "-p{d}.log", .{p.k});
        const text = dir.readFileAlloc(io, name, arena, .unlimited) catch {
            try out.print("netbisect: player {d}'s replay wrote no {s}\n", .{ p.k, name });
            return 2;
        };
        const replayed = try diff.parseLog(arena, text);
        const rc = diff.compare(&.{ p.game_log[0..upto], replayed }, opts);
        if (rc.first_diff) |w| {
            try out.print("netbisect: player {d}'s replay differs from its game at {s}\n", .{ p.k, w });
            reproduced = false;
        } else if (rc.common < upto) {
            try out.print("netbisect: player {d}'s replay ended after {d} of the log's {d} minutes to {s}\n", .{
                p.k, rc.common, upto, minute,
            });
            reproduced = false;
        }
    }
    if (!reproduced) {
        try out.print("netbisect: the replays do not give the games: what parted them is not in the messages alone " ++
            "(the frames, a machine's options or presentation)\n", .{});
        return 1;
    }
    try out.print("netbisect: every replay gives its game's minutes up to {s}\n", .{minute});

    // the points compared
    const steps = try arena.alloc([]const diff.Minute, players.items.len);
    const texts = try arena.alloc([]const u8, players.items.len);
    const paths = try arena.alloc([]const u8, players.items.len);
    for (players.items, steps, texts, paths) |p, *s, *t, *path| {
        path.* = try std.fmt.allocPrint(arena, prefix ++ "-p{d}.steps.log", .{p.k});
        t.* = dir.readFileAlloc(io, path.*, arena, .unlimited) catch {
            try out.print("netbisect: player {d}'s replay wrote no {s}\n", .{ p.k, path.* });
            return 2;
        };
        s.* = try diff.parseLog(arena, t.*);
    }
    const sc = diff.compare(steps, opts);
    const point = sc.first_diff orelse {
        try out.print("netbisect: the replays' {d} points in common agree; the minutes differ at {s} all the same\n", .{
            sc.common, minute,
        });
        return 1;
    };
    try out.print("netbisect: FIRST DIFFERING POINT {s}, after:\n", .{point});
    for (players.items, texts) |p, t| try out.print("  player {d}: {s}\n", .{ p.k, pointNotes(t, point) });
    try out.flush();

    var dargv: std.ArrayList([]const u8) = .empty;
    try dargv.append(arena, diff_exe);
    if (o.ignore) |ig| try dargv.appendSlice(arena, &.{ "--ignore", ig });
    try dargv.appendSlice(arena, paths);
    const res = try std.process.run(arena, io, .{ .argv = dargv.items, .cwd = .{ .path = run_dir } });
    try out.writeAll(res.stdout);
    try out.writeAll(res.stderr);
    return 0;
}

/// the files of an earlier bisect in the run directory
fn deleteOwnFiles(io: Io, dir: Dir) !void {
    var names: std.ArrayList([]const u8) = .empty;
    var buf: [64 * 256]u8 = undefined;
    var fba: std.heap.FixedBufferAllocator = .init(&buf);
    var it = dir.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file or !std.ascii.startsWithIgnoreCase(e.name, prefix ++ "-p")) continue;
        const a = fba.allocator();
        names.append(a, a.dupe(u8, e.name) catch continue) catch continue;
    }
    for (names.items) |name| dir.deleteFile(io, name) catch {};
}

test "recordingPlayer reads the player from the name" {
    try std.testing.expectEqual(@as(?u32, 1), recordingPlayer("C:\\run\\NETREC-P1.REC"));
    try std.testing.expectEqual(@as(?u32, 12), recordingPlayer("netrec-p12.rec"));
    try std.testing.expectEqual(@as(?u32, null), recordingPlayer("netrec-1234.rec"));
}

test "pointNotes gives the notes after a point's line" {
    const text = "# head\nyear 0 06:30.1 total=1\n# message type=0x1e\nyear 0 06:30.2 total=2\n# step 7\n";
    try std.testing.expectEqualStrings("# message type=0x1e", pointNotes(text, "year 0 06:30.1"));
    try std.testing.expectEqualStrings("# step 7", pointNotes(text, "year 0 06:30.2"));
    try std.testing.expectEqualStrings("", pointNotes(text, "year 0 06:30.3"));
}
