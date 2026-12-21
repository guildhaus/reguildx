//! Starts a network game on this PC without the menus, the "netsim" step:
//! `zig build netsim -- [--players N] [--minutes M] [--timeout S] [--ignore name,...] [--record] [--seed N] [--testplayer K=FILE]
//! [game arguments...]`
//!
//! The host is started with HOST=<players> (a new game in the city of game.INI, no menu), then, once its lobby is
//! open, the other players with IP=127.0.0.1; all with DIRECTWINDOW MINIMIZED MULTI AUTOPLAY NETSUMDETAIL NETTRACE, so
//! that the game needs no clicks (the lobby, the pages of a day) and every machine writes its checksum log (include/netsum.h). Further
//! arguments are passed to every game. MINIMIZED: the windows start minimised and do not take the focus, so that
//! they do not cover the user's windows.
//!
//! --minutes M ends the game once every machine's log has M game minutes; without it the games run until their
//! windows are closed. --timeout S ends them after S seconds. Then the logs are compared (tools/netsum_diff.zig;
//! --ignore is passed on): netsum-diff's exit code 0 the logs agree, 1 they differ, 2 an error.
//!
//! --record makes every game record the messages it receives (NETRECORD, include/netrec.h) to netrec-p<k>.rec in the
//! run directory, for a replay: `zig build netreplay -- netrec-p<k>.rec` (tools/netreplay.zig). A recorded game is
//! seeded, so that it can be run again alike: player k gets SEED=<N+k> (--seed N, default 1; the host's is the
//! game's seed, every copy's the seed of its own rand(), include/netrec.h). --seed seeds a game without --record
//! too; a SEED= among the game arguments is passed to every game instead.
//!
//! --testplayer K=FILE gives player k (0 the host) the scripted test player with the script FILE (TESTPLAYER=, a path
//! from the run directory without blanks; include/testplay.h, src/zig/testplay.zig has the format); repeatable.
//!
//! --profession K=N chooses player k's profession in the lobby: Beruf=N in its options file, a title number, of whose
//! group the lobby gives the first title (lobby.c, as its profession chooser); repeatable. Without it the run's
//! game.ini's Beruf holds; 0 is none, and then no workshop or bank is open to the player (f3gmt.c gm_MayTakeJob).
//!
//! The server applies the player commands too (src/zig/sim/sim_srv.zig): after the logs, the outcomes of the
//! commands in the server's trace (nettrace-server-<host pid>.log) are compared with every player's (its "pcmd:"
//! lines).
//!
//! The messages the server's copy of the state refused are listed by type (src/server_main.c srv_TraceRefused): those
//! it relayed all the same ("relays:", the players decided them), and those no player applied ("refuses:"). The run
//! fails when the server dropped a message or refused one of a type B1 relays (checkRefusals).
//!
//! Then each test player's script is checked (tools/testplay_check.zig): every line's outcome as its `expect` says,
//! on the issuing machine and, for a player command that arrived, the same on every other machine. A line whose time
//! the run did not reach is listed, not a failure. The exit code is the worst of the checks.
//!
//! --timescale N runs the game N times faster (TIMESCALE=N: the server's clock gives a minute every 770 / N ms and
//! every game's time base ticks N times as often, so the game takes the same steps per game minute, in less wall
//! time) and leaves out the drawing (NODRAW, include/netrec.h: one frame every 2 s, so that the frames are not held
//! to the display's refresh). --nodraw L sets the drawing's level (0 draws every frame). The wall time and the game
//! minutes per real minute are printed at the end.
//!
//! Each game gets its own options file, netsim-p<k>.ini (INI=, copied from the run's game.ini at each start, the
//! player named "Spieler<k+1>"): two copies writing game.ini at the same moment damaged it. The run directory's old
//! logs (netsum-p*.log / .detail, nettrace-*.log, netrec-p*.rec) are deleted first.

const std = @import("std");
const testplay = @import("testplay");
const check = @import("testplay_check.zig");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;
const HANDLE = std.os.windows.HANDLE;

extern "kernel32" fn WaitForSingleObject(h: HANDLE, ms: u32) callconv(.winapi) u32;
extern "kernel32" fn GetProcessId(h: HANDLE) callconv(.winapi) u32;

// include/main.h MAIN_NET_PLAYERS_MIN / _MAX (the tools do not see the C headers)
const min_players = 2;
const max_players = 8;

const Options = struct {
    players: u32 = min_players,
    minutes: u32 = 0,
    timeout_s: u32 = 0,
    ignore: ?[]const u8 = null,
    record: bool = false,
    seed: ?u32 = null,
    timescale: u32 = 1,
    nodraw: ?u32 = null,
    /// --testplayer K=FILE: player k's script (TESTPLAYER=, include/testplay.h)
    testplayer: [max_players]?[]const u8 = @splat(null),
    /// --profession K=N: player k's Beruf= (lobby.c)
    profession: [max_players]?u32 = @splat(null),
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
        try out.print("usage: netsim <run dir> <reguildx.exe> <netsum-diff.exe> [options]\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    // absolute, as the games and netsum-diff run in the run directory
    const cwd = Dir.cwd();
    const run_dir = try cwd.realPathFileAlloc(io, args[1], arena);
    const exe = try cwd.realPathFileAlloc(io, args[2], arena);
    const diff_exe = try cwd.realPathFileAlloc(io, args[3], arena);
    const code = run(io, init.gpa, arena, run_dir, exe, diff_exe, args[4..], out) catch |err| blk: {
        out.print("netsim: {t}\n", .{err}) catch {};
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
        if (std.mem.eql(u8, a, "--players") and has_value) {
            i += 1;
            o.players = std.math.clamp(try std.fmt.parseInt(u32, args[i], 10), min_players, max_players);
        } else if (std.mem.eql(u8, a, "--minutes") and has_value) {
            i += 1;
            o.minutes = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--timeout") and has_value) {
            i += 1;
            o.timeout_s = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--ignore") and has_value) {
            i += 1;
            o.ignore = args[i];
        } else if (std.mem.eql(u8, a, "--record")) {
            o.record = true;
        } else if (std.mem.eql(u8, a, "--timescale") and has_value) {
            i += 1;
            o.timescale = @max(1, try std.fmt.parseInt(u32, args[i], 10));
        } else if (std.mem.eql(u8, a, "--nodraw") and has_value) {
            i += 1;
            o.nodraw = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--testplayer") and has_value) {
            i += 1;
            const eq = std.mem.indexOfScalar(u8, args[i], '=') orelse return error.BadTestPlayer;
            const k = try std.fmt.parseInt(u32, args[i][0..eq], 10);
            if (k >= o.testplayer.len or eq + 1 == args[i].len) return error.BadTestPlayer;
            o.testplayer[k] = args[i][eq + 1 ..];
        } else if (std.mem.eql(u8, a, "--profession") and has_value) {
            i += 1;
            const eq = std.mem.indexOfScalar(u8, args[i], '=') orelse return error.BadProfession;
            const k = try std.fmt.parseInt(u32, args[i][0..eq], 10);
            if (k >= o.profession.len) return error.BadProfession;
            o.profession[k] = try std.fmt.parseInt(u32, args[i][eq + 1 ..], 10);
        } else if (std.mem.eql(u8, a, "--seed") and has_value) {
            i += 1;
            o.seed = try std.fmt.parseInt(u32, args[i], 0);
        } else {
            try o.game_args.append(arena, a);
        }
    }
    return o;
}

const Game = struct {
    child: std.process.Child,
    pid: u32,
    done: bool = false,

    fn running(g: *Game, io: Io) bool {
        if (g.done) return false;
        if (WaitForSingleObject(g.child.id.?, 0) != 0) return true;
        const term = g.child.wait(io) catch null;
        g.done = true;
        if (term) |t| std.debug.print("netsim: game (pid {d}) ended: {f}\n", .{ g.pid, t });
        return false;
    }

    fn stop(g: *Game, io: Io) void {
        if (g.done) return;
        g.child.kill(io);
        g.done = true;
    }
};

/// the game.ini text with the value of key in section replaced; a key the section lacks is put first in it (no such
/// section: the text as it is)
fn setIniValue(arena: Allocator, ini: []const u8, section: []const u8, key: []const u8, value: []const u8) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    var in_section = false;
    var replaced = false;
    var after_header: ?usize = null; // where the section's first line starts in out
    var cr = false; // the section header's line ends with \r
    var lines = std.mem.splitScalar(u8, ini, '\n');
    var first = true;
    while (lines.next()) |line| {
        if (!first) try out.append(arena, '\n');
        first = false;
        const t = std.mem.trim(u8, line, " \t\r");
        if (t.len > 1 and t[0] == '[') {
            in_section = std.ascii.eqlIgnoreCase(std.mem.trim(u8, t[1 .. t.len - 1], " "), section);
            if (in_section and after_header == null) {
                try out.appendSlice(arena, line);
                after_header = out.items.len + 1;
                cr = std.mem.endsWith(u8, line, "\r");
                continue;
            }
        } else if (in_section) {
            if (std.mem.indexOfScalar(u8, t, '=')) |eq| {
                if (std.ascii.eqlIgnoreCase(std.mem.trim(u8, t[0..eq], " "), key)) {
                    try out.print(arena, "{s}={s}{s}", .{ key, value, if (std.mem.endsWith(u8, line, "\r")) "\r" else "" });
                    replaced = true;
                    continue;
                }
            }
        }
        try out.appendSlice(arena, line);
    }
    if (!replaced) if (after_header) |at| {
        const add = try std.fmt.allocPrint(arena, "{s}={s}{s}\n", .{ key, value, if (cr) "\r" else "" });
        if (at > out.items.len) {
            // the header was the last line
            try out.append(arena, '\n');
            try out.appendSlice(arena, add[0 .. add.len - 1]);
        } else try out.insertSlice(arena, at, add);
    };
    return out.items;
}

/// netsim-p<k>.ini: the run's game.ini with the player name Spieler<k+1>, the coat of arms k and --profession's
/// Beruf. Each its own coat: the server gives a player whose coat is taken a free one, which the lobby then writes
/// back to the file, so a replay of the recording (which reads the file again) would join with another coat than the
/// recording did
fn writeIni(io: Io, arena: Allocator, dir: Dir, k: usize, profession: ?u32) ![]const u8 {
    const ini = try dir.readFileAlloc(io, "game.ini", arena, .unlimited);
    const name = try std.fmt.allocPrint(arena, "netsim-p{d}.ini", .{k});
    const named = try setIniValue(arena, ini, "Network", "Name", try std.fmt.allocPrint(arena, "Spieler{d}", .{k + 1}));
    const coat = try setIniValue(arena, named, "Network", "Wappen", try std.fmt.allocPrint(arena, "{d}", .{k}));
    const text = if (profession) |n| try setIniValue(arena, coat, "Network", "Beruf", try std.fmt.allocPrint(arena, "{d}", .{n})) else coat;
    try dir.writeFile(io, .{ .sub_path = name, .data = text });
    return name;
}

/// player k's SEED=: --seed N (default 1 with --record) plus k; none when the game arguments have their own
fn seedOf(o: *const Options, k: usize) ?u32 {
    for (o.game_args.items) |a| if (std.ascii.startsWithIgnoreCase(a, "SEED=")) return null;
    const base = o.seed orelse if (o.record) @as(u32, 1) else return null;
    return base +% @as(u32, @intCast(k));
}

fn startGame(io: Io, arena: Allocator, dir: Dir, k: usize, run_dir: []const u8, exe: []const u8, role: []const u8, o: *const Options) !Game {
    const ini = try std.fmt.allocPrint(arena, "INI={s}", .{try writeIni(io, arena, dir, k, o.profession[k])});
    var argv: std.ArrayList([]const u8) = .empty;
    try argv.appendSlice(arena, &.{ exe, "DIRECTWINDOW", "MINIMIZED", "MULTI", "AUTOPLAY", "NETSUMDETAIL", "NETTRACE", ini, role });
    if (o.record) try argv.append(arena, try std.fmt.allocPrint(arena, "NETRECORD=netrec-p{d}.rec", .{k}));
    if (o.testplayer[k]) |script| try argv.append(arena, try std.fmt.allocPrint(arena, "TESTPLAYER={s}", .{script}));
    if (seedOf(o, k)) |s| try argv.append(arena, try std.fmt.allocPrint(arena, "SEED={d}", .{s}));
    if (o.timescale > 1) try argv.append(arena, try std.fmt.allocPrint(arena, "TIMESCALE={d}", .{o.timescale}));
    const nodraw = o.nodraw orelse if (o.timescale > 1) @as(u32, 3) else 0;
    if (nodraw != 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NODRAW={d}", .{nodraw}));
    try argv.appendSlice(arena, o.game_args.items);
    const child = try std.process.spawn(io, .{
        .argv = argv.items,
        .cwd = .{ .path = run_dir },
        // no stdio: under `zig build` the inherited handles kept the games from starting
        .stdin = .ignore,
        .stdout = .ignore,
        .stderr = .ignore,
    });
    return .{ .child = child, .pid = GetProcessId(child.id.?) };
}

fn elapsedS(io: Io, start: Io.Timestamp) i64 {
    return @divTrunc(start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds(), 1000);
}

fn sleepMs(io: Io, ms: i64) void {
    io.sleep(.fromMilliseconds(ms), .awake) catch {};
}

/// the file's contents, or null while it does not exist yet
fn readOptional(io: Io, gpa: Allocator, dir: Dir, name: []const u8) ?[]u8 {
    return dir.readFileAlloc(io, name, gpa, .unlimited) catch null;
}

fn deleteOldLogs(io: Io, dir: Dir, out: *Io.Writer) !void {
    var names: [64][256]u8 = undefined;
    var lens: [64]usize = undefined;
    var n: usize = 0;
    var it = dir.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file) continue;
        const old_sum = std.mem.startsWith(u8, e.name, "netsum-p") and
            (std.mem.endsWith(u8, e.name, ".log") or std.mem.endsWith(u8, e.name, ".detail"));
        const old_trace = std.mem.startsWith(u8, e.name, "nettrace-") and std.mem.endsWith(u8, e.name, ".log");
        const old_rec = std.ascii.startsWithIgnoreCase(e.name, "netrec-p") and std.ascii.endsWithIgnoreCase(e.name, ".rec");
        if (!(old_sum or old_trace or old_rec) or e.name.len > names[0].len or n == names.len) continue;
        @memcpy(names[n][0..e.name.len], e.name);
        lens[n] = e.name.len;
        n += 1;
    }
    for (0..n) |k| dir.deleteFile(io, names[k][0..lens[k]]) catch |err|
        try out.print("netsim: cannot delete {s}: {t}\n", .{ names[k][0..lens[k]], err });
}

fn run(io: Io, gpa: Allocator, arena: Allocator, run_dir: []const u8, exe: []const u8, diff_exe: []const u8, args: []const []const u8, out: *Io.Writer) !u8 {
    const o = try parseOptions(arena, args);
    var dir = try Dir.cwd().openDir(io, run_dir, .{ .iterate = true });
    defer dir.close(io);
    try deleteOldLogs(io, dir, out);

    var games: std.ArrayList(Game) = .empty;
    defer for (games.items) |*g| g.stop(io);
    const start = Io.Timestamp.now(io, .awake);

    // the host, until its lobby is open (its network trace says so)
    try games.append(arena, try startGame(io, arena, dir, 0, run_dir, exe, try std.fmt.allocPrint(arena, "HOST={d}", .{o.players}), &o));
    try out.print("netsim: host started (pid {d}), {d} players\n", .{ games.items[0].pid, o.players });
    try out.flush();
    const host_trace = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{games.items[0].pid});
    while (true) {
        if (!games.items[0].running(io)) {
            try out.print("netsim: the host quit before its lobby opened\n", .{});
            return 2;
        }
        if (readOptional(io, gpa, dir, host_trace)) |text| {
            defer gpa.free(text);
            if (std.mem.indexOf(u8, text, "lobby: opens") != null) break;
        }
        if (elapsedS(io, start) > 120) {
            try out.print("netsim: the host's lobby did not open within 120 s\n", .{});
            return 2;
        }
        sleepMs(io, 250);
    }

    // the other players
    for (1..o.players) |k| {
        const g = try startGame(io, arena, dir, k, run_dir, exe, "IP=127.0.0.1", &o);
        try games.append(arena, g);
        try out.print("netsim: player started (pid {d})\n", .{g.pid});
        try out.flush();
    }

    // runs until the minutes are reached, the timeout, or every window is closed
    var last_report: i64 = 0;
    var minutes = try arena.alloc(usize, o.players);
    while (true) {
        var alive: usize = 0;
        for (games.items) |*g| {
            if (g.running(io)) alive += 1;
        }
        @memset(minutes, 0);
        for (0..o.players) |k| {
            const name = try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{k});
            if (readOptional(io, gpa, dir, name)) |text| {
                defer gpa.free(text);
                minutes[k] = std.mem.count(u8, text, "\n");
            }
        }
        const secs = elapsedS(io, start);
        if (secs - last_report >= 15) {
            last_report = secs;
            try out.print("netsim: {d} s, game minutes:", .{secs});
            for (minutes, 0..) |m, k| try out.print(" p{d}={d}", .{ k, m });
            try out.print("\n", .{});
            try out.flush();
        }
        if (alive == 0) {
            try out.print("netsim: all games closed\n", .{});
            break;
        }
        if (alive < games.items.len and o.minutes != 0) {
            try out.print("netsim: a game quit early\n", .{});
            break;
        }
        if (o.minutes != 0 and std.mem.min(usize, minutes) >= o.minutes) {
            const ms = start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds();
            try out.print("netsim: {d} game minutes reached after {d} s ({d} game minutes per minute)\n", .{
                o.minutes, @divTrunc(ms, 1000), @divTrunc(@as(i64, @intCast(std.mem.min(usize, minutes))) * 60000, @max(ms, 1)),
            });
            break;
        }
        if (o.timeout_s != 0 and secs >= o.timeout_s) {
            try out.print("netsim: timeout after {d} s\n", .{secs});
            break;
        }
        sleepMs(io, 1000);
    }
    for (games.items) |*g| g.stop(io);

    // the comparison
    var dargv: std.ArrayList([]const u8) = .empty;
    try dargv.append(arena, diff_exe);
    if (o.ignore) |ig| try dargv.appendSlice(arena, &.{ "--ignore", ig });
    for (0..o.players) |k| try dargv.append(arena, try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{k}));
    try out.print("netsim: compares the logs in {s}\n", .{run_dir});
    try out.flush();
    // its output through ours: a child's own stdout did not reliably show under `zig build`
    const res = try std.process.run(arena, io, .{ .argv = dargv.items, .cwd = .{ .path = run_dir } });
    try out.writeAll(res.stdout);
    try out.writeAll(res.stderr);
    const code: u8 = switch (res.term) {
        .exited => |c| c,
        else => 2,
    };
    try out.print("netsim: netsum-diff: {s}\n", .{switch (code) {
        0 => "the logs agree",
        1 => "the logs differ",
        else => "error",
    }});
    const server_code = try checkServer(io, arena, dir, games.items, out);
    const refusal_code = try checkRefusals(io, arena, dir, games.items, out);
    const script_code = try checkScripts(io, arena, dir, games.items, &o, out);
    return @max(code, server_code, refusal_code, script_code);
}

/// The message types whose refusal by the server's copy still holds: no player applies such a message. B1
/// (src/zig/sim/README.md) relays every other one whatever the server's copy makes of it; these wait for the ids
/// made on every machine (B2), as server_main.c srv_KeepsRefusal says why, and this list follows it.
const kept_refusals = [_][]const u8{
    "CMMSG_CREATE_BUILDING",      "CMMSG_CREATE_CHARACTER", "CMMSG_CREATE_NAMED_CHARACTER", "CMMSG_MOVE_GOODS",
    "CMMSG_MOVE_GOODS_UNCHECKED", "CMMSG_SELL_OBJEKT",      "CMMSG_MAKE_GOODS",             "CMMSG_CREATE_OBJECT",
    "CMMSG_SET_PLANT",            "CMMSG_CREATE_SERMON",    "CMMSG_GEB_UPGRADE",            "CMMSG_HIRE",
    "CMMSG_SPAWN_CHARACTER",      "CMMSG_CREATE_GEB",       "CMMSG_SPY_REPORT",             "CMMSG_GRAVE_ORDER",
    "CMMSG_GRAVE_MOVE",           "CMMSG_RAISE_DEAD",       "CMMSG_CREATE_ALCHEMIST",       "CMMSG_ALCHEMIST_ORDER",
};

/// The refusals of the server's copy (its "relays: " and "refuses: " lines, server_main.c srv_TraceRefused) and the
/// messages it dropped ("drops: "), counted by type. A relayed refusal only shows where the server's copy differs
/// from the players' state, which decided the message. 0 the server relayed every message B1 relays, 1 it dropped one
/// or refused one of a type not in kept_refusals outside a group's check (a group holding such a type keeps the
/// server's check of all of it), 2 the server's trace is missing.
fn checkRefusals(io: Io, arena: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !u8 {
    const server_name = try std.fmt.allocPrint(arena, "nettrace-server-{d}.log", .{games[0].pid});
    const text = readOptional(io, arena, dir, server_name) orelse return 2;
    var code: u8 = 0;
    const relayed = try refusalCounts(arena, text, "relays: ");
    try out.print("netsim: the server relayed {d} messages its copy refused{s}\n", .{ total(relayed), if (relayed.len == 0) "" else ":" });
    for (relayed) |c| try out.print("  {d:>6} {s}\n", .{ c.count, c.what });
    const refused = try refusalCounts(arena, text, "refuses: ");
    try out.print("netsim: the server refused {d} messages (no player applied them){s}\n", .{ total(refused), if (refused.len == 0) "" else ":" });
    for (refused) |c| {
        const kept = refusalKept(c.what) or c.by_group == c.count;
        if (!kept) code = 1;
        try out.print("  {d:>6} {s}{s}\n", .{ c.count, c.what, if (kept) "" else " (not expected: B1 relays this type, kept_refusals)" });
    }
    const dropped = try refusalCounts(arena, text, "drops: ");
    if (dropped.len != 0) {
        code = 1;
        try out.print("netsim: the server dropped {d} messages:\n", .{total(dropped)});
        for (dropped) |c| try out.print("  {d:>6} {s}\n", .{ c.count, c.what });
    }
    return code;
}

const RefusalCount = struct { what: []const u8, count: usize, by_group: usize };

fn total(counts: []const RefusalCount) usize {
    var n: usize = 0;
    for (counts) |c| n += c.count;
    return n;
}

/// The server trace's lines with the marker, by type (a system message with its kind, CMMSG_SYS:<kind>), in the order
/// first seen; by_group counts those its group's check refused
fn refusalCounts(arena: Allocator, text: []const u8, marker: []const u8) ![]RefusalCount {
    var counts: std.ArrayList(RefusalCount) = .empty;
    var it = std.mem.splitScalar(u8, text, '\n');
    next: while (it.next()) |line| {
        const at = std.mem.indexOf(u8, line, marker) orelse continue;
        const rest = line[at + marker.len ..];
        const what = rest[0 .. std.mem.indexOf(u8, rest, " of connection ") orelse continue];
        const by_group: usize = @intFromBool(std.mem.indexOf(u8, rest, "its group's check") != null);
        for (counts.items) |*c| if (std.mem.eql(u8, c.what, what)) {
            c.count += 1;
            c.by_group += by_group;
            continue :next;
        };
        try counts.append(arena, .{ .what = what, .count = 1, .by_group = by_group });
    }
    return counts.items;
}

fn refusalKept(what: []const u8) bool {
    for (kept_refusals) |name| if (std.mem.eql(u8, name, what)) return true;
    return false;
}

/// The server applies every player command to its own state before it relays it (src/zig/sim/sim_srv.zig): each
/// player's outcomes must be the first of the server's (it may have applied the last ones before a player was
/// stopped). The outcome lines show the state before, so a server whose state did not follow differs. 0 they agree,
/// 1 they differ, 2 a trace is missing.
fn checkServer(io: Io, arena: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !u8 {
    const server_name = try std.fmt.allocPrint(arena, "nettrace-server-{d}.log", .{games[0].pid});
    const server_text = readOptional(io, arena, dir, server_name) orelse {
        try out.print("netsim: no server trace {s}\n", .{server_name});
        return 2;
    };
    const server = try commandOutcomes(arena, server_text);
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const text = readOptional(io, arena, dir, name) orelse {
            try out.print("netsim: no trace {s} of player {d}\n", .{ name, k });
            code = @max(code, 2);
            continue;
        };
        const player = try commandOutcomes(arena, text);
        for (player, 0..) |line, i| {
            if (i < server.len and std.mem.eql(u8, line, server[i])) continue;
            try out.print("netsim: player {d}'s command outcome {d} is not the server's:\n  player: {s}\n  server: {s}\n", .{
                k, i + 1, line, if (i < server.len) server[i] else "(none)",
            });
            code = @max(code, 1);
            break;
        }
    }
    if (code == 0 and server.len == 0) try out.print("netsim: no player commands arrived\n", .{});
    if (code == 0 and server.len > 0) try out.print("netsim: the server applied the {d} player commands as every player\n", .{server.len});
    return code;
}

/// Each test player's script line against the traces (tools/testplay_check.zig). 0 as expected (some perhaps not
/// reached), 1 a line is not, 2 a script, trace or expectation is missing.
fn checkScripts(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    const traces = try arena.alloc(?[]const u8, games.len);
    for (games, 0..) |g, k| traces[k] = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid}));
    var code: u8 = 0;
    for (games, 0..) |_, k| {
        const path = o.testplayer[k] orelse continue;
        const text = readOptional(io, arena, dir, path) orelse {
            try out.print("netsim: player {d}'s script {s} cannot be read\n", .{ k, path });
            code = @max(code, 2);
            continue;
        };
        const trace = traces[k] orelse {
            try out.print("netsim: player {d} has no trace to check its script against\n", .{k});
            code = @max(code, 2);
            continue;
        };
        const log = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{k}));
        const end = if (log) |l| check.lastLogTime(l) else null;
        const lines = try check.scriptLines(arena, text);
        const m = try check.matchIssuer(arena, lines, trace, end);
        if (m.problem) |p| {
            try out.print("netsim: player {d}'s script {s}: {s}\n", .{ k, path, p });
            code = @max(code, 1);
        }
        var expected: usize = 0;
        var not_reached: usize = 0;
        var not_arrived: usize = 0;
        for (lines, m.results) |l, r| {
            if (l.expect == null) {
                try out.print("netsim: player {d}'s script line {d} has no `expect` (src/zig/testplay.zig): {s}\n", .{ k, l.number, l.command });
                code = @max(code, 2);
                continue;
            }
            switch (check.verdict(l.expect, r.got)) {
                .expected => expected += 1,
                .not_reached => {
                    not_reached += 1;
                    try out.print("netsim: player {d}'s script line {d} \"{s}\": ", .{ k, l.number, l.command });
                    try check.writeGot(out, r.got);
                    try out.writeAll(" (the run ended earlier)\n");
                },
                .failed => {
                    try out.print("netsim: player {d}'s script line {d} \"{s}\": expected ", .{ k, l.number, l.command });
                    try check.writeOutcome(out, l.expect.?);
                    try out.writeAll(", got ");
                    try check.writeGot(out, r.got);
                    try out.writeAll("\n");
                    code = @max(code, 1);
                },
            }
            const n = r.outcome orelse continue;
            const own = switch (r.got) {
                .applied, .refused => |p| p,
                else => continue,
            };
            for (traces, 0..) |other, j| {
                if (j == k) continue;
                const theirs = try check.outcomesOf(arena, other orelse continue, m.net_id.?);
                if (n >= theirs.len) {
                    not_arrived += 1;
                    try out.print("netsim: player {d}'s script line {d} \"{s}\": had not arrived at player {d} when the run ended\n", .{ k, l.number, l.command, j });
                } else if (!std.mem.eql(u8, own, theirs[n])) {
                    try out.print("netsim: player {d}'s script line {d} \"{s}\": player {d}'s outcome differs:\n  player {d}: {s}\n  player {d}: {s}\n", .{
                        k, l.number, l.command, j, k, own, j, theirs[n],
                    });
                    code = @max(code, 1);
                }
            }
        }
        try out.print("netsim: player {d}'s script {s}: {d} lines, {d} as expected, {d} not reached", .{ k, path, lines.len, expected, not_reached });
        if (end) |e| {
            try out.writeAll(" (the run ended at ");
            try testplay.writeTime(out, e);
            try out.writeAll(")");
        }
        if (not_arrived > 0) try out.print(", {d} outcomes not yet at another player", .{not_arrived});
        try out.writeAll("\n");
    }
    return code;
}

/// The trace's outcomes of the player commands that arrived: its "pcmd:" lines without the time and those of the
/// issue
fn commandOutcomes(arena: Allocator, text: []const u8) ![][]const u8 {
    var lines: std.ArrayList([]const u8) = .empty;
    var it = std.mem.splitScalar(u8, text, '\n');
    while (it.next()) |raw| {
        const line = std.mem.trimEnd(u8, raw, "\r");
        const at = std.mem.indexOf(u8, line, "pcmd: ") orelse continue;
        const outcome = line[at..];
        if (std.mem.startsWith(u8, outcome, "pcmd: issue ") or std.mem.indexOf(u8, outcome, " not issued: ") != null) continue;
        try lines.append(arena, outcome);
    }
    return lines.items;
}

test {
    _ = check;
}

test "parseOptions takes the test players' scripts" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--testplayer", "1=tp.txt", "--minutes", "5" });
    try std.testing.expectEqual(@as(?[]const u8, null), o.testplayer[0]);
    try std.testing.expectEqualStrings("tp.txt", o.testplayer[1].?);
    try std.testing.expectError(error.BadTestPlayer, parseOptions(arena.allocator(), &.{ "--testplayer", "9=x" }));
    try std.testing.expectError(error.BadTestPlayer, parseOptions(arena.allocator(), &.{ "--testplayer", "x" }));
}

test "parseOptions takes the players' professions" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--profession", "1=69", "MO_MONEY" });
    try std.testing.expectEqual(@as(?u32, null), o.profession[0]);
    try std.testing.expectEqual(@as(?u32, 69), o.profession[1]);
    try std.testing.expectEqualStrings("MO_MONEY", o.game_args.items[0]);
    try std.testing.expectError(error.BadProfession, parseOptions(arena.allocator(), &.{ "--profession", "9=51" }));
    try std.testing.expectError(error.BadProfession, parseOptions(arena.allocator(), &.{ "--profession", "51" }));
}

test "commandOutcomes leaves out the time and the issue" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const text = "   10 pcmd: issue goods reserve object 668 reserve 2\r\n   12 recv type=0x20\n" ++
        "   40 pcmd: goods reserve by 623 object 668 (building 84): reserve 4 -> 2\n" ++
        "   41 pcmd: goods reserve object 668 not issued: not a reserve\n";
    const lines = try commandOutcomes(arena.allocator(), text);
    try std.testing.expectEqual(@as(usize, 1), lines.len);
    try std.testing.expectEqualStrings("pcmd: goods reserve by 623 object 668 (building 84): reserve 4 -> 2", lines[0]);
}

test "refusalCounts counts the server's refusals by type and marker" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const text = "   10 relays: CMMSG_REMOVE_GOODS of connection 0, its handler returned 1\r\n" ++
        "   12 pcmd: goods reserve by 623 object 668 (building 84): reserve 4 -> 2\n" ++
        "   13 refuses: CMMSG_SYS:14 of connection 1, its handler returned 2\n" ++
        "   14 refuses: CMMSG_OFFICE_MESSAGE of connection 1, its group's check returned 1\n" ++
        "   15 relays: CMMSG_REMOVE_GOODS of connection 1, its group's check returned 1\n";
    const relayed = try refusalCounts(arena.allocator(), text, "relays: ");
    try std.testing.expectEqual(@as(usize, 1), relayed.len);
    try std.testing.expectEqualStrings("CMMSG_REMOVE_GOODS", relayed[0].what);
    try std.testing.expectEqual(@as(usize, 2), relayed[0].count);
    try std.testing.expectEqual(@as(usize, 1), relayed[0].by_group);
    const refused = try refusalCounts(arena.allocator(), text, "refuses: ");
    try std.testing.expectEqual(@as(usize, 2), refused.len);
    try std.testing.expectEqualStrings("CMMSG_SYS:14", refused[0].what);
    try std.testing.expectEqual(@as(usize, 0), refused[0].by_group);
    try std.testing.expectEqual(@as(usize, 1), refused[1].by_group);
    try std.testing.expect(refusalKept("CMMSG_SELL_OBJEKT"));
    try std.testing.expect(!refusalKept("CMMSG_REMOVE_GOODS"));
}

test "setIniValue replaces the key of its section only" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const ini = "[General]\r\nName=a\r\n[Network]\r\nServer=x\r\nname=Mortymus\r\n";
    try std.testing.expectEqualStrings("[General]\r\nName=a\r\n[Network]\r\nServer=x\r\nName=Spieler2\r\n", try setIniValue(arena.allocator(), ini, "Network", "Name", "Spieler2"));
}

test "setIniValue puts a missing key first in its section" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    try std.testing.expectEqualStrings("[General]\r\nName=a\r\n[Network]\r\nWappen=1\r\nServer=x\r\n", try setIniValue(a, "[General]\r\nName=a\r\n[Network]\r\nServer=x\r\n", "Network", "Wappen", "1"));
    try std.testing.expectEqualStrings("[Network]\nWappen=1", try setIniValue(a, "[Network]", "Network", "Wappen", "1"));
    try std.testing.expectEqualStrings("[Other]\nx=1\n", try setIniValue(a, "[Other]\nx=1\n", "Network", "Wappen", "1"));
}
