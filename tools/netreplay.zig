//! Replays a recorded network game and compares its checksum log, the "netreplay" step:
//! `zig build netreplay -- <recording> [--prefix P] [--against LOG] [--ignore name,...] [--timeout S] [--nodraw L]
//! [game args...]`
//!
//! The recording is a file a game wrote with NETRECORD (include/netrec.h; `zig build netsim -- --record` gives one
//! per player, netrec-p<k>.rec in the run directory; a relative path is looked up in the current directory, then in
//! the run directory). One copy of the game is started in the run directory with REPLAY=<recording>, the recorded
//! command line's options (INI=, AUTOPLAY, DIRECTWINDOW, ...; not HOST=, IP=, PORT=, NETRECORD, NETSUM) and
//! NETSUMDETAIL NETSUM=<prefix> WORLDGUARD=1 (include/worldguard.h) MULTI MINIMIZED (its window minimised, without
//! the focus) NOSOUND (no audio device, as netsim's games) LOOPBACK (its sockets, if any, on 127.0.0.1, as netsim's
//! games' without --join, include/udp.h): it runs without a server and ends when the recording is used up (exit code
//! 0). Its log, <prefix>-p<k>.log (prefix "replay"), is then compared with --against, by default the recording run's
//! own log of that player, netsum-p<k>.log in the run directory (tools/netsum_diff.zig; --ignore is passed on).
//!
//! The replay runs as fast as the CPU allows (include/netrec.h, the fast replay): it does not sleep, and it leaves
//! out the drawing but for one frame every 2 s (NODRAW=<L>, by --nodraw L: 1 the present, 2 the 2D drawing too, 3,
//! the default, the 3D world's rendering too; 0 draws every frame). The recording's own NODRAW / TIMESCALE= /
//! FRAMESLEEP= are not passed on; UNPACED is (a replay waits for its next message where its recording did, in its
//! recording's way). Its wall time and profile are printed at the end.
//!
//! Two replays of one recording: `--prefix replay1`, then `--prefix replay2 --against replay1-p<k>.log`.
//!
//! Exit code: netsum-diff's (0 the logs agree, 1 they differ, 2 an error); 1 also when the replay's own sends or
//! clock steps differ from the recorded ones (its exit code 4, the "# replay:" notes in its log say from which poll
//! on), 2 when the replay did not end by itself (a crash, or --timeout S, default 3600).

const std = @import("std");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;
const HANDLE = std.os.windows.HANDLE;

extern "kernel32" fn GetExitCodeProcess(h: HANDLE, code: *u32) callconv(.winapi) i32;
extern "kernel32" fn WaitForSingleObject(h: HANDLE, ms: u32) callconv(.winapi) u32;
extern "kernel32" fn GetProcessId(h: HANDLE) callconv(.winapi) u32;

const Options = struct {
    recording: ?[]const u8 = null,
    prefix: []const u8 = "replay",
    against: ?[]const u8 = null,
    ignore: ?[]const u8 = null,
    timeout_s: u32 = 3600,
    nodraw: u32 = 3,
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
        try out.print("usage: netreplay <run dir> <reguildx.exe> <netsum-diff.exe> <recording> [options]\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    const cwd = Dir.cwd();
    const run_dir = try cwd.realPathFileAlloc(io, args[1], arena);
    const exe = try cwd.realPathFileAlloc(io, args[2], arena);
    const diff_exe = try cwd.realPathFileAlloc(io, args[3], arena);
    const code = run(io, arena, run_dir, exe, diff_exe, args[4..], out) catch |err| blk: {
        out.print("netreplay: {t}\n", .{err}) catch {};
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
        if (std.mem.eql(u8, a, "--prefix") and has_value) {
            i += 1;
            o.prefix = args[i];
        } else if (std.mem.eql(u8, a, "--against") and has_value) {
            i += 1;
            o.against = args[i];
        } else if (std.mem.eql(u8, a, "--ignore") and has_value) {
            i += 1;
            o.ignore = args[i];
        } else if (std.mem.eql(u8, a, "--timeout") and has_value) {
            i += 1;
            o.timeout_s = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--nodraw") and has_value) {
            i += 1;
            o.nodraw = try std.fmt.parseInt(u32, args[i], 10);
        } else if (o.recording == null and !std.mem.startsWith(u8, a, "--")) {
            o.recording = a;
        } else {
            try o.game_args.append(arena, a);
        }
    }
    return o;
}

/// NR_VERSION, src/netrec.c
const recording_version = 3;
/// GAME_NETWORK and GAME_HOST of ai_GameFlags (include/f3gm.h)
const game_network = 0x04;
const game_host = 0x10;

/// a recording's header (include/netrec.h)
pub const Header = struct {
    game_flags: u32,
    players: u32,
    cmd: []const u8,
};

pub fn parseHeader(data: []const u8) !Header {
    if (data.len < 28 or !std.mem.eql(u8, data[0..8], "RGXNREC1")) return error.NotARecording;
    const u32At = struct {
        fn f(d: []const u8, at: usize) u32 {
            return std.mem.readInt(u32, d[at..][0..4], .little);
        }
    }.f;
    if (u32At(data, 8) != recording_version) return error.UnknownVersion;
    const net_size = u32At(data, 20);
    const cmd_at = 24 + @as(usize, net_size);
    if (cmd_at + 4 > data.len) return error.HeaderCutOff;
    const cmd_len = u32At(data, cmd_at);
    if (cmd_at + 4 + cmd_len > data.len) return error.HeaderCutOff;
    return .{ .game_flags = u32At(data, 12), .players = u32At(data, 16), .cmd = data[cmd_at + 4 ..][0..cmd_len] };
}

/// the recorded command line's options a replay keeps: not the network's (HOST=, IP=, PORT=), not the record's and
/// the log's (the replay sets its own), nor NOSOUND and LOOPBACK (always set), nor FRAMESLEEP= (a replay runs as fast
/// as it can), nor a quoted one (its blanks could not be passed on)
pub fn keepOption(tok: []const u8) bool {
    const dropped = [_][]const u8{
        "HOST=",    "IP=",         "PORT=", "NETRECORD", "NETSUM", "REPLAY=", "NODRAW", "TIMESCALE=", "NOSOUND",
        "LOOPBACK", "FRAMESLEEP=",
    };
    for (dropped) |d| if (std.ascii.startsWithIgnoreCase(tok, d)) return false;
    return std.mem.indexOfScalar(u8, tok, '"') == null;
}

fn deleteOldLogs(io: Io, dir: Dir, prefix: []const u8) !void {
    var names: [64][256]u8 = undefined;
    var lens: [64]usize = undefined;
    var n: usize = 0;
    var it = dir.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file or e.name.len > 256 or n == names.len) continue;
        if (!isPlayerLog(e.name, prefix) and !isPlayerFile(e.name, prefix, ".detail")) continue;
        @memcpy(names[n][0..e.name.len], e.name);
        lens[n] = e.name.len;
        n += 1;
    }
    for (0..n) |k| dir.deleteFile(io, names[k][0..lens[k]]) catch {};
}

/// <prefix>-p<k><ext>, in any case (the game upper-cases its command line, so the prefix too)
fn isPlayerFile(name: []const u8, prefix: []const u8, ext: []const u8) bool {
    if (name.len < prefix.len + 3 + ext.len) return false;
    if (!std.ascii.startsWithIgnoreCase(name, prefix) or !std.ascii.endsWithIgnoreCase(name, ext)) return false;
    if (!std.ascii.startsWithIgnoreCase(name[prefix.len..], "-p")) return false;
    const num = name[prefix.len + 2 .. name.len - ext.len];
    _ = std.fmt.parseInt(u32, num, 10) catch return false;
    return true;
}

fn isPlayerLog(name: []const u8, prefix: []const u8) bool {
    return isPlayerFile(name, prefix, ".log");
}

fn run(io: Io, arena: Allocator, run_dir: []const u8, exe: []const u8, diff_exe: []const u8, args: []const []const u8, out: *Io.Writer) !u8 {
    const o = try parseOptions(arena, args);
    const rec_arg = o.recording orelse {
        try out.print("netreplay: no recording given\n", .{});
        return 2;
    };
    var dir = try Dir.cwd().openDir(io, run_dir, .{ .iterate = true });
    defer dir.close(io);
    // the recording: from the current directory, else the run directory's
    const rec_path = Dir.cwd().realPathFileAlloc(io, rec_arg, arena) catch
        try dir.realPathFileAlloc(io, rec_arg, arena);
    const data = try Dir.cwd().readFileAlloc(io, rec_path, arena, .unlimited);
    const hdr = parseHeader(data) catch |err| {
        try out.print("netreplay: {s}: {t}\n", .{ rec_path, err });
        return 2;
    };
    const role = if (hdr.game_flags & game_network == 0)
        "single player"
    else if (hdr.game_flags & game_host != 0) "host" else "client";
    try out.print("netreplay: {s}: the {s} of a {d}-player game, recorded with: {s}\n", .{
        rec_path, role, hdr.players, hdr.cmd,
    });
    if (std.mem.indexOfScalar(u8, rec_path, ' ') != null) {
        try out.print("netreplay: the recording's path must not hold blanks (the game reads REPLAY= to a blank)\n", .{});
        return 2;
    }
    try deleteOldLogs(io, dir, o.prefix);

    var argv: std.ArrayList([]const u8) = .empty;
    try argv.append(arena, exe);
    var toks = std.mem.tokenizeScalar(u8, hdr.cmd, ' ');
    while (toks.next()) |t| if (keepOption(t)) try argv.append(arena, t);
    try argv.appendSlice(arena, &.{
        "MULTI",
        "MINIMIZED",
        "NOSOUND",
        "LOOPBACK",
        "NETSUMDETAIL",
        "WORLDGUARD=1",
        try std.fmt.allocPrint(arena, "NETSUM={s}", .{o.prefix}),
        try std.fmt.allocPrint(arena, "REPLAY={s}", .{rec_path}),
    });
    if (o.nodraw != 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NODRAW={d}", .{o.nodraw}));
    try argv.appendSlice(arena, o.game_args.items);
    var child = try std.process.spawn(io, .{
        .argv = argv.items,
        .cwd = .{ .path = run_dir },
        .stdin = .ignore,
        .stdout = .ignore,
        .stderr = .ignore,
    });
    try out.print("netreplay: replay started (pid {d})\n", .{GetProcessId(child.id.?)});
    try out.flush();
    const start = Io.Timestamp.now(io, .awake);
    var ended = false;
    var unfaithful = false;
    while (true) {
        if (WaitForSingleObject(child.id.?, 1000) == 0) {
            // the whole code: std's Term keeps only its low byte, and a crash's is an NTSTATUS (0xC0000005)
            var status: u32 = 0;
            if (GetExitCodeProcess(child.id.?, &status) == 0) status = 0xFFFFFFFF;
            _ = try child.wait(io);
            const ms = start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds();
            const ums: u64 = @intCast(@max(ms, 0));
            try out.print("netreplay: the replay ended after {d}.{d:0>3} s: exit code 0x{X}{s}\n", .{
                ums / 1000, ums % 1000, status, if (status >= 0xC0000000) " (a crash)" else "",
            });
            ended = status == 0 or status == 4;
            unfaithful = status == 4;
            if (unfaithful)
                try out.print("netreplay: the replay's own sends or clock steps differ from the recording\n", .{});
            if (status == 3)
                try out.print("netreplay: it could not read the recording\n", .{});
            break;
        }
        const secs = @divTrunc(start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds(), 1000);
        if (secs >= o.timeout_s) {
            try out.print("netreplay: timeout after {d} s, stopped\n", .{secs});
            child.kill(io);
            break;
        }
    }

    // the replay's log, and the one to compare it with
    var log_name: ?[]const u8 = null;
    var it = dir.iterate();
    while (try it.next(io)) |e| {
        if (e.kind == .file and isPlayerLog(e.name, o.prefix)) log_name = try arena.dupe(u8, e.name);
    }
    const replay_log = log_name orelse {
        try out.print("netreplay: the replay wrote no {s}-p<k>.log\n", .{o.prefix});
        return 2;
    };
    // the replay's speed (its "# replay: profile" note)
    if (dir.readFileAlloc(io, replay_log, arena, .unlimited)) |log| {
        var lines = std.mem.splitScalar(u8, log, '\n');
        while (lines.next()) |l| if (std.mem.indexOf(u8, l, "replay: profile:") != null)
            try out.print("netreplay: {s}\n", .{std.mem.trimEnd(u8, l, "\r")});
    } else |_| {}
    const against = o.against orelse try std.fmt.allocPrint(arena, "netsum-p{s}.log", .{replay_log[o.prefix.len + 2 .. replay_log.len - 4]});
    var dargv: std.ArrayList([]const u8) = .empty;
    try dargv.append(arena, diff_exe);
    if (o.ignore) |ig| try dargv.appendSlice(arena, &.{ "--ignore", ig });
    try dargv.appendSlice(arena, &.{ against, replay_log });
    try out.print("netreplay: compares {s} with {s} in {s}\n", .{ against, replay_log, run_dir });
    try out.flush();
    const res = try std.process.run(arena, io, .{ .argv = dargv.items, .cwd = .{ .path = run_dir } });
    try out.writeAll(res.stdout);
    try out.writeAll(res.stderr);
    const code: u8 = switch (res.term) {
        .exited => |c| c,
        else => 2,
    };
    try out.print("netreplay: netsum-diff: {s}\n", .{switch (code) {
        0 => "the logs agree",
        1 => "the logs differ",
        else => "error",
    }});
    if (!ended and code == 0) return 2;
    return if (unfaithful and code == 0) 1 else code;
}

test "parseHeader reads the recorded command line" {
    var d: [24 + 4 + 4 + 9]u8 = undefined;
    @memcpy(d[0..8], "RGXNREC1");
    std.mem.writeInt(u32, d[8..12], recording_version, .little);
    std.mem.writeInt(u32, d[12..16], 0x15, .little);
    std.mem.writeInt(u32, d[16..20], 2, .little);
    std.mem.writeInt(u32, d[20..24], 4, .little);
    @memset(d[24..28], 0);
    std.mem.writeInt(u32, d[28..32], 9, .little);
    @memcpy(d[32..41], "HOST=2 AB");
    const h = try parseHeader(&d);
    try std.testing.expectEqual(@as(u32, 2), h.players);
    try std.testing.expectEqual(@as(u32, 0x15), h.game_flags);
    try std.testing.expectEqualStrings("HOST=2 AB", h.cmd);
    try std.testing.expectError(error.HeaderCutOff, parseHeader(d[0..35]));
}

test "keepOption drops the network's and the log's options" {
    try std.testing.expect(keepOption("INI=NETSIM-P1.INI"));
    try std.testing.expect(keepOption("AUTOPLAY"));
    try std.testing.expect(!keepOption("IP=127.0.0.1"));
    try std.testing.expect(!keepOption("NETRECORD=NETREC-P1.REC"));
    try std.testing.expect(!keepOption("NETSUMDETAIL"));
    try std.testing.expect(!keepOption("NODRAW=3"));
    try std.testing.expect(!keepOption("TIMESCALE=10"));
    try std.testing.expect(keepOption("UNPACED"));
    try std.testing.expect(!keepOption("NOSOUND"));
    try std.testing.expect(!keepOption("LOOPBACK"));
    try std.testing.expect(!keepOption("FRAMESLEEP=30"));
    try std.testing.expect(!keepOption("STADT=\"BAD"));
}

test "isPlayerFile matches <prefix>-p<k><ext> in any case" {
    try std.testing.expect(isPlayerLog("REPLAY-p1.log", "replay"));
    try std.testing.expect(!isPlayerLog("replay1-p1.log", "replay"));
    try std.testing.expect(isPlayerFile("replay-p12.detail", "replay", ".detail"));
}
