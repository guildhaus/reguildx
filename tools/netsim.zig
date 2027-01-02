//! Starts a network game on this PC without the menus, the "netsim" step:
//! `zig build netsim -- [--players N] [--minutes M] [--timeout S] [--ignore name,...] [--record] [--[no-]pace]
//! [--seed N] [--solo] [--load NAME] [--testplayer K=FILE] [--profession K=N] [--ini K=Section.key=value]
//! [--frame-sleep K=MS] [--jitter K=SEED] [--fps K=HZ] [--desync-test K=N] [--desync-state K=N] [--resync] [--drop K=N]
//! [--loss PCT] [--latency MS] [--latency-spread MS] [--rate KBS] [--port N] [--join ADDRESS] [--dump-on-stall S]
//! [--netstats K] [--crash-test K=N] [--crash-stack K=N] [--anim-test K=N] [--view-chaos K=SEED] [--rejoin N]
//! [--snapshot-test K=N] [--engine-test K=NAME] [game arguments...]`
//!
//! The host is started with HOST=<players> (a new game in the city of game.INI, no menu), then, once its lobby is
//! open, the other players with IP=127.0.0.1:<port>; all with DIRECTWINDOW MINIMIZED MULTI AUTOPLAY NOSOUND
//! NETSUMDETAIL NETTRACE CACHECHECK WORLDGUARD=1, so that the game needs no clicks (the lobby, the pages of a day),
//! every machine writes its checksum log (include/netsum.h), checks its Derived caches each minute
//! (include/cachecheck.h) and stops at a write to the World outside the simulation (include/worldguard.h; a
//! WORLDGUARD= among the further arguments overrides it).
//! Further arguments are passed to every game. MINIMIZED: the windows start minimised and do not take the focus, so
//! that they do not cover the user's windows. NOSOUND: no audio device, so that a run does not depend on the PC's
//! audio (and the copies do not play over each other).
//!
//! --minutes M ends the game once every machine's log has M game minutes; without it the games run until their
//! windows are closed. --timeout S ends them after S seconds. Then the logs are compared (tools/netsum_diff.zig;
//! --ignore is passed on): netsum-diff's exit code 0 the logs agree, 1 they differ, 2 an error.
//!
//! --record makes every game record the messages it receives (NETRECORD, include/netrec.h) to netrec-p<k>.rec in the
//! run directory, for a replay: `zig build netreplay -- netrec-p<k>.rec` (tools/netreplay.zig). A recorded or
//! unpaced game is seeded, so that it can be run again alike: player k gets SEED=<N+k> (--seed N, default 1; the
//! host's is the game's seed, every copy's the seed of its own rand(), include/netrec.h). An unpaced run with the
//! same seeds and arguments is the same run, its turns and the messages in them included (docs/testing.md). --seed
//! seeds a paced game too; a SEED= among the game arguments is passed to every game instead.
//!
//! --testplayer K=FILE gives player k (0 the host) the scripted test player with the script FILE (TESTPLAYER=, a path
//! from the run directory without blanks; include/testplay.h, src/zig/testplay.zig has the format); repeatable. With
//! one, the host gets TESTSETUP, under which the test player's setups apply (they are refused elsewhere): a game flag,
//! which the session hands to every machine.
//!
//! --profession K=N chooses player k's profession in the lobby: Beruf=N in its options file, a title number, of whose
//! group the lobby gives the first title (lobby.c, as its profession chooser); repeatable. Without it the run's
//! game.ini's Beruf holds; 0 is none, and then no workshop or bank is open to the player (f3gmt.c gm_MayTakeJob).
//!
//! --ini K=Section.key=value sets the key of player k's options file, as that player's own game.ini would have it
//! (another graphics option than the others' has, e.g. --ini 1=Gfx.details=0); repeatable. Every machine computes
//! the same world whatever its own options, and the default check gives player 1 low graphics options for it. A
//! section the run's game.ini lacks is an error.
//!
//! --frame-sleep K=MS makes player k's every frame sleep MS milliseconds (FRAMESLEEP=, include/netrec.h), so that it
//! runs fewer frames than the others (paced: what a slow PC's frames do to the simulation); repeatable.
//!
//! --jitter K=SEED makes player k's frames inside the turns take 1 to TB_FRAME_TICKS ticks each, across its turns
//! (a frame waits for those it takes), by a pattern of SEED (JITTER=, include/netrec.h) where an unpaced frame takes
//! one: the machines' frames differ as at different frame rates, at unpaced speed, so the logs show a simulation that
//! follows the frames (docs/testing.md, Checking a change); repeatable, unpaced only. Each game's frames by the ticks
//! they took, and paced its waits for a turn not yet received, are printed from its trace (reportFrames).
//!
//! --fps K=HZ makes player k's minimised window draw HZ frames a second inside the turns (FPS=, include/netrec.h), as
//! a shown window on a display of HZ does, whatever ticks are due; repeatable, paced only.
//!
//! DRAWLOG=<n> among the game arguments makes every game write, for each frame that draws the town, the camera's
//! place, the water's wave phase, a particle's tick and drawn places and the first n of the town's walkers', their
//! carts' and the animals' tick and drawn places (include/netrec.h). Each game's log is then checked for how smoothly
//! it draws them, by kind (tools/drawlog_check.zig, reportDrawLogs): the frames drawn and the 3D drawing's time, the
//! share of the frames in which a moving object's drawn place changes, how even its drawn steps are, and the
//! failures: a drawn place that goes back along the object's way or leaves the segment between its last two tick
//! places, or a jump not drawn at once at its tick place; for the camera, by what moves it, the share of its frames
//! that move it, its speed and how even its steps are; and the share of the frames that move the water and a
//! particle. CAMTEST among them moves every game's camera by itself (a scroll each way and a flight
//! there and back, on the wall clock) and makes smoke and earth below it at each pause, for that check.
//!
//! --anim-test K=N makes player k's game drop the animations no body plays from its cache every N frames and load the
//! bodies' walks and turns again as a display script names them (ANIMTEST=, include/netrec.h): what its presentation
//! loads first differs from the others', and the logs still agree; repeatable.
//!
//! --engine-test K=NAME makes player k's engine differ from the others' on purpose (ENGINETEST=, include/netrec.h):
//! slot holds every body's third animation slot with an animation of its own, lod loads the town's meshes at the lower
//! detail level and shows the bodies at their low-poly ones, morph makes every blend's engine animation fail, time
//! starts its clock d3_Time ahead, purge drops the unused animations from its cache every frame. Repeatable, the names
//! of one player's add up; the logs still agree when the simulation reads none of it.
//!
//! --view-chaos K=SEED makes player k's view change by itself at its frames, by its own generator from SEED
//! (VIEWCHAOS=, include/viewchaos.h): the camera scrolls, zooms, turns and goes to a building, a building's room is
//! shown and left, the panel shows a building, a character or a cart of the player's, a read-only window of the panel's
//! opens and closes, the graphics and sound options change. The logs still agree: the View never feeds back into the
//! World (docs/lockstep.md). Each player's changes are counted by kind (reportViewChaos); one that made none, or that
//! sent a message while making one ("viewchaos: sent"), fails the run. A message a change causes later is not traced:
//! the logs' check finds what it does. A script's line not as expected is only reported (checkScripts). Repeatable.
//!
//! --snapshot-test K=N makes player k's game write its snapshot into memory at the end of every N-th game minute's
//! steps and load it in place (SNAPSHOTTEST=, include/ls.h); repeatable. Each player's snapshots are printed from its
//! trace (reportSnapshots): the size, the times and the netsum parts the load did not bring back. One that could not
//! be written or loaded, or a player that made none, fails the run. With every player's, the logs agree when the
//! load acts alike on every machine; with one player's, when it brings back every part.
//!
//! --netstats K shows player k's network overview from the start (NETSTATS, include/netstats.h), which then writes
//! its lines to the trace every 10 s; repeatable. The last of them is printed at the end (reportNetstats), and a
//! game that wrote none fails the run.
//!
//! --solo runs a single player game instead (DIRECTSTART, one copy on its in-process session; --players is 1): its
//! log has none to compare with, the other checks hold; with --record its recording replays as a network one's.
//! --load NAME starts the game from a save instead of a new one: single player DIRECTLOAD=NAME (the saves'
//! directory); a network game HOSTLOAD=NAME on the host and every client joining with its own network save
//! (Gamedata\network\NAME-P<k>.SAV, which a quicksave of an earlier network run wrote). Every network copy gets
//! SAVETAG=P<k>, so that the copies on one PC keep their own network saves (include/main.h main_NetSavePath).
//!
//! The server keeps no game and relays every message (src/zig/sim/README.md): the run fails when its trace
//! (nettrace-server-<host pid>.log) shows a message it dropped ("drops:", a type no handler knows) (checkDrops).
//!
//! The games' own desync check (src/zig/server/session.zig, `Hashes`): the run fails when the server's trace has a
//! "desync:" line or a game showed a desync (checkDesync). --desync-test K=N tests the check: player k's N-th minute's
//! state hash is sent changed (DESYNCTEST=, include/netsum.h), and the run fails unless the server reported the
//! hashes apart and every game showed it. --desync-state K=N makes it a real one: after player k's N-th minute its
//! game changes a field of its state (DESYNCSTATE=, p 0 spyPaid, which the day end clears again).
//!
//! The desync records (include/desync.h): every game writes one into desync\ of the run directory when the server
//! finds the hashes apart, and shows its box. With --desync-test or --desync-state the run fails unless every game
//! wrote one for the server's minute and showed its box; netsum-diff then compares the records' folders, and with
//! --desync-state it must name spyPaid. Without them the run fails on any record or box (checkRecords). --resync
//! gives the host RESYNC, which presses its desync box's [Abgleichen] (docs/network.md, the resync): the run fails
//! unless every game loaded the host's state at the same minute and the logs agree on every minute after it
//! (checkResync). The cost of
//! the hashes and the detail lines each game traced last is printed.
//!
//! The network saves (docs/saves.md): every machine writes the same shared part, its own view only in the local
//! trailer behind it. Each save the run wrote, <name>-P0.SAV / .SRV in Gamedata\network (main_NetSavePath), is
//! inflated with every other player's copy (a --drop game's left out), the trailers cut off, and compared: the run
//! fails when they differ (checkSaves), and both copies are kept in savediff\ of the run directory, as the next run
//! writes the saves again. Each copy must be a whole save of this build, else the run fails with exit code 6 and a
//! line naming it: not empty, a gzip stream that inflates, the build's version (include/ls.h LS_VERSION) first, more
//! than the header, and the local trailer last. A --load network game fails it so too when a game did not load the
//! save: it wrote no snapshot of the state it loaded, netsum-p<k>.load.log (checkLoads). A game that refuses the save
//! (--solo too: another version's, one that cannot be read) traces so before its box, which waits for a click: the
//! games are stopped then, and the run fails with exit code 6 and a line for each game that refused, with its reason
//! (checkRefused).
//!
//! The crash records (include/crash.h): a game that crashes writes one into crash\ of the run directory, a
//! minidump and crash.txt; its box is not shown (MINIMIZED). The run names each record this run left
//! (crashReport), and fails when a game that ended with a crash's code left none. --crash-test K=N makes player
//! k's game read through a null pointer at its N-th game minute (CRASHTEST=), --crash-stack K=N overflow its stack
//! there (CRASHSTACK=): both fail the run (checkEnds, exit code 4) and name the record, whose dump `zig build stacks`
//! reads.
//!
//! --drop K=N ends player k's game at its N-th game minute without its leave (DROP=, include/netrec.h), as a crashed
//! or unplugged machine; k above 0, the host's process holds the server. The others play on to --minutes: the run
//! fails unless the server made the dropped player's leave and every other game took it (checkDrop). The logs are
//! compared over the minutes all have, and those of the games that played on over theirs.
//!
//! --rejoin N plays a second game in the same processes (REJOIN=, include/main.h): at the first game's N-th minute
//! its host asks for the network quicksave, leaves 15 minutes later, and every game goes back to the main menu,
//! where the host loads the quicksave and the others join it again. The second game's logs are
//! netsum-p<k>-2.log; --minutes counts them, and both games' logs are compared.
//!
//! --loss PCT, --latency MS and --latency-spread MS put a network between the server and every game (NETLOSS=,
//! NETLATENCY=, NETSPREAD= on the host, whose process holds the server; src/zig/server/shell.zig `Impair`): each
//! datagram of the game stream, both ways, is lost by PCT percent, else delayed by MS and up to the spread more, so
//! that later ones can pass it. --rate KBS (NETRATE=) makes each way a path of KBS KB a second whose queue drops what
//! would wait in it more than 100 ms, as a home line's router: what the links' congestion window meets on the
//! internet. The links (src/zig/server/link.zig) must make up for it: the logs still agree.
//!
//! The game port is the run's own, so that runs from two checkouts play at once (docs/testing.md, Checking a
//! change): the first from 7531 up that no socket of this PC holds (freePort), or --port N. It goes into every
//! player's options file ([Network] Port). A host whose server cannot bind it after all (another run took it
//! meanwhile) is ended and started again on the next free one.
//!
//! The joiners join by address as a player who types it: IP=127.0.0.1:<port> (--join ADDRESS: IP=ADDRESS, e.g.
//! 127.0.0.1:7531), the game's record from the host's answer on the game port (main.c main_FindDirectGame). The host
//! gets NOUPNP, so that a run leaves the router alone (its games are killed at the end, and a forwarding would stay
//! until its lease ends; `zig build upnp` checks the router instead). Without --join every game gets LOOPBACK
//! (include/udp.h): its sockets are on 127.0.0.1, so that Windows' firewall does not ask for each new build; the host
//! announces its game to 127.0.0.1 then, where a joiner's search on this PC still finds it. With --join the games
//! bind every interface, as a player's.
//!
//! Each game's AI (src/aishared.c): its sends by part and message type, those applied in place, its executed
//! actions by id and its events' handler runs by kind, shared and local, are printed from its trace's last counts;
//! a line of the shared regions' detector ("ai: shared region: ", docs/simulation.md, the shared region) fails the run
//! (reportAi).
//!
//! Each game's polls without a frame inside the turns (a loop that waits for its own message without drawing, the
//! detector of include/netrec.h) are printed from its trace's last count; a game the detector stopped (such a loop
//! would hang there) fails the run (reportUnframed).
//!
//! Then each test player's script is checked (tools/testplay_check.zig): every line's outcome as its `expect` says,
//! on the issuing machine and, for a player command that arrived, the same on every other machine. A line whose time
//! the run did not reach is listed, not a failure. The exit code is the worst of the checks.
//!
//! --dump-on-stall S watches for a hang: once no game's log has grown for S seconds, each game is dumped
//! (tools/dump.zig) to stall-p<k>.dmp in the run directory and its main thread's stack printed by cdb
//! (tools/stacks.zig), then the games are stopped, the checks run on what the logs have, and the run ends with a
//! "netsim: stalled" line and exit code 3. 0 turns it off; the default is 120, past the longest pause of a run that
//! does not hang (printed at the end as the logs' longest pause).
//!
//! A game that ends on its own fails the run with exit code 4 (checkEnds): with a nonzero exit code (a crash's
//! NTSTATUS named), before --minutes, or short of them at --timeout. The line names the player, its pid, the game
//! minute its log reached and the code, then its trace's last line. A game the machine ended (its trace's "crash:
//! environment: " line, such as the World's guard's failed VirtualProtect at the system's commit limit) fails it
//! with exit code 5 and a line of its own: not a bug of the game, the run is to be made again. A --drop game's exit 0
//! at its minute and a game closed without --minutes are ends of their own; the games netsim stops at the end are not
//! counted.
//!
//! --timescale N runs the game N times faster (TIMESCALE=N: the server's clock gives a minute every 770 / N ms and
//! every game's time base ticks N times as often, so the game takes the same steps per game minute, in less wall
//! time) and leaves out the drawing (NODRAW, include/netrec.h: one frame every 2 s, so that the frames are not held
//! to the display's refresh). --nodraw L sets the drawing's level (0 draws every frame). The wall time and the game
//! minutes per real minute are printed at the end. The default is 20; --timescale 1 plays at normal speed, drawn.
//!
//! The games run in LOCKSTEP, every game's clock (docs/lockstep.md): the server sends turn k + 1 + L once every game
//! has used turn k, L the lookahead in turns (the host's [Network] Lookahead of its options file in ms; LOOKAHEAD=<ms>
//! among the game arguments goes before it). Paced, as played, also not before the lookahead's turns ahead of its wall
//! time; unpaced (UNPACED, the default above --timescale 1; --pace / --no-pace) a frame takes one tick, so the minutes
//! come as fast as the slowest game runs them and have the same frames whatever the PC's speed, and the games take no
//! input. The timescale still paces the lobby and the loading, whose messages the server orders by slot unpaced.
//!
//! Each game gets its own options file, netsim-p<k>.ini (INI=, copied from the run's game.ini at each start, the
//! player named "Spieler<k+1>"): two copies writing game.ini at the same moment damaged it. The run directory's old
//! logs (netsum-p*.log / .detail, nettrace-*.log, netrec-p*.rec) are deleted first.

const std = @import("std");
const testplay = @import("testplay");
const check = @import("testplay_check.zig");
const drawcheck = @import("drawlog_check.zig");
const stacks = @import("stacks");
const save_format = @import("save_format");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;
const HANDLE = std.os.windows.HANDLE;

extern "kernel32" fn WaitForSingleObject(h: HANDLE, ms: u32) callconv(.winapi) u32;
extern "kernel32" fn GetProcessId(h: HANDLE) callconv(.winapi) u32;
extern "kernel32" fn GetExitCodeProcess(h: HANDLE, code: *u32) callconv(.winapi) i32;
extern "iphlpapi" fn GetExtendedUdpTable(
    table: ?*anyopaque,
    size: *u32,
    order: i32,
    family: u32,
    class: i32,
    reserved: u32,
) callconv(.winapi) u32;

// include/main.h MAIN_NET_PLAYERS_MIN / _MAX (the tools do not see the C headers)
const min_players = 2;
const max_players = 8;

const default_timescale = 20;
const default_dump_on_stall_s = 120;
/// netsim's exit code for a hang caught by --dump-on-stall (netsum-diff's 0 to 2 for the logs)
const stalled_code = 3;
/// netsim's exit code for a game that ended on its own before its time (checkEnds)
const ended_code = 4;
/// netsim's exit code for a game the machine ended, not the game: its trace's "crash: environment: " line (checkEnds)
const environment_code = 5;
/// netsim's exit code for a network save that is no whole save of this build, or a --load game that did not load one
/// (checkSaves, checkLoads)
const bad_save_code = 6;
/// --loss's percent of every datagram
const all_lost = 100;

const Options = struct {
    players: u32 = min_players,
    minutes: u32 = 0,
    timeout_s: u32 = 0,
    ignore: ?[]const u8 = null,
    record: bool = false,
    seed: ?u32 = null,
    /// the fastest whose logs agree on the scripted run; above it local writes that race their message show
    timescale: u32 = default_timescale,
    nodraw: ?u32 = null,
    /// null: paced at --timescale 1 only (paceOf)
    pace: ?bool = null,
    /// --testplayer K=FILE: player k's script (TESTPLAYER=, include/testplay.h)
    testplayer: [max_players]?[]const u8 = @splat(null),
    /// --profession K=N: player k's Beruf= (lobby.c)
    profession: [max_players]?u32 = @splat(null),
    /// --ini K=Section.key=value: the values of the players' options files, in their order
    ini: std.ArrayList(IniValue) = .empty,
    /// --frame-sleep K=MS: player k's FRAMESLEEP= (include/netrec.h)
    frame_sleep: [max_players]?u32 = @splat(null),
    /// --jitter K=SEED: player k's JITTER= (include/netrec.h)
    jitter: [max_players]?u32 = @splat(null),
    /// --fps K=HZ: player k's FPS= (include/netrec.h)
    fps: [max_players]?u32 = @splat(null),
    /// --desync-test K=N: player k's DESYNCTEST= (include/netsum.h)
    desync_test: [max_players]?u32 = @splat(null),
    /// --desync-state K=N: player k's DESYNCSTATE= (include/netsum.h)
    desync_state: [max_players]?u32 = @splat(null),
    /// --resync: the host's RESYNC, which presses its desync box's [Abgleichen] (include/desync.h)
    resync: bool = false,
    /// --crash-test K=N: player k's CRASHTEST= (include/crash.h)
    crash_test: [max_players]?u32 = @splat(null),
    /// --crash-stack K=N: player k's CRASHSTACK= (include/crash.h)
    crash_stack: [max_players]?u32 = @splat(null),
    /// --anim-test K=N: player k's ANIMTEST= (include/netrec.h)
    anim_test: [max_players]?u32 = @splat(null),
    /// --snapshot-test K=N: player k's SNAPSHOTTEST= (include/ls.h)
    snapshot_test: [max_players]?u32 = @splat(null),
    /// --engine-test K=NAME: player k's ENGINETEST= bits (include/netrec.h NR_ENGINE_*)
    engine_test: [max_players]u32 = @splat(0),
    /// --view-chaos K=SEED: player k's VIEWCHAOS= (include/viewchaos.h)
    view_chaos: [max_players]?u32 = @splat(null),
    /// --drop K=N: player k's DROP= (include/netrec.h)
    drop: [max_players]?u32 = @splat(null),
    /// --netstats K: player k's NETSTATS (include/netstats.h)
    netstats: [max_players]bool = @splat(false),
    /// --solo: a single player game (DIRECTSTART) in place of a network game
    solo: bool = false,
    /// --load NAME: the game starts from a save (single player's DIRECTLOAD=, the network host's HOSTLOAD=)
    load: ?[]const u8 = null,
    /// --loss PCT, --latency MS, --latency-spread MS, --rate KBS: the host's NETLOSS=, NETLATENCY=, NETSPREAD=,
    /// NETRATE=
    loss_pct: u32 = 0,
    latency_ms: u32 = 0,
    latency_spread_ms: u32 = 0,
    rate_kbs: u32 = 0,
    /// --port N: the game port; null: the first free one (freePort)
    port: ?u16 = null,
    /// --join ADDRESS: the joiners' IP=; null: 127.0.0.1 on the game port
    join: ?[]const u8 = null,
    /// --dump-on-stall S: the seconds without a log's growth that are a hang; 0 none
    dump_on_stall_s: u32 = default_dump_on_stall_s,
    /// --rejoin N: every game's REJOIN= (include/main.h), a second game in the same processes
    rejoin: ?u32 = null,
    game_args: std.ArrayList([]const u8) = .empty,
};

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stdout().writer(io, &buf);
    const out = &fw.interface;
    if (args.len < 7) {
        try out.writeAll("usage: netsim <run dir> <reguildx.exe> <netsum-diff.exe> <dump.exe> <cdb.exe> " ++
            "<symbol dir> [options]\n");
        try out.flush();
        std.process.exit(2);
    }
    // absolute, as the games and netsum-diff run in the run directory
    const cwd = Dir.cwd();
    const run_dir = try cwd.realPathFileAlloc(io, args[1], arena);
    const tools: Tools = .{
        .exe = try cwd.realPathFileAlloc(io, args[2], arena),
        .diff = try cwd.realPathFileAlloc(io, args[3], arena),
        .dump = try cwd.realPathFileAlloc(io, args[4], arena),
        // cdb only when bootstrap installed it
        .cdb = args[5],
        .sym_dir = args[6],
        .env = init.environ_map,
    };
    const code = run(io, init.gpa, arena, run_dir, tools, args[7..], out) catch |err| blk: {
        out.print("netsim: {t}\n", .{err}) catch {};
        break :blk 2;
    };
    out.flush() catch {};
    std.process.exit(code);
}

/// the programs netsim runs: the game, netsum-diff, and for --dump-on-stall the dump writer, cdb and the game's symbols
const Tools = struct {
    exe: []const u8,
    diff: []const u8,
    dump: []const u8,
    cdb: []const u8,
    sym_dir: []const u8,
    env: *const std.process.Environ.Map,
};

/// --ini's value of player k's options file
const IniValue = struct { k: usize, section: []const u8, key: []const u8, value: []const u8 };

/// "K=Section.key=value" of --ini, null when malformed or k is no player
fn parseIniValue(arg: []const u8) ?IniValue {
    const eq = std.mem.indexOfScalar(u8, arg, '=') orelse return null;
    const k = std.fmt.parseInt(usize, arg[0..eq], 10) catch return null;
    if (k >= max_players) return null;
    const rest = arg[eq + 1 ..];
    const dot = std.mem.indexOfScalar(u8, rest, '.') orelse return null;
    const eq2 = std.mem.indexOfScalarPos(u8, rest, dot, '=') orelse return null;
    if (dot == 0 or eq2 == dot + 1) return null;
    return .{ .k = k, .section = rest[0..dot], .key = rest[dot + 1 .. eq2], .value = rest[eq2 + 1 ..] };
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
        } else if (std.mem.eql(u8, a, "--pace")) {
            o.pace = true;
        } else if (std.mem.eql(u8, a, "--no-pace")) {
            o.pace = false;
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
            const v = playerNumber(args[i]) orelse return error.BadProfession;
            o.profession[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--ini") and has_value) {
            i += 1;
            try o.ini.append(arena, parseIniValue(args[i]) orelse return error.BadIni);
        } else if (std.mem.eql(u8, a, "--frame-sleep") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadFrameSleep;
            o.frame_sleep[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--jitter") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadJitter;
            o.jitter[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--fps") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadFps;
            if (v.n == 0) return error.BadFps;
            o.fps[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--desync-test") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadDesyncTest;
            o.desync_test[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--desync-state") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadDesyncTest;
            o.desync_state[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--crash-test") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadCrashTest;
            if (v.n == 0) return error.BadCrashTest;
            o.crash_test[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--crash-stack") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadCrashTest;
            if (v.n == 0) return error.BadCrashTest;
            o.crash_stack[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--anim-test") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadAnimTest;
            if (v.n == 0) return error.BadAnimTest;
            o.anim_test[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--engine-test") and has_value) {
            i += 1;
            const eq = std.mem.indexOfScalar(u8, args[i], '=') orelse return error.BadEngineTest;
            const k = std.fmt.parseInt(usize, args[i][0..eq], 10) catch return error.BadEngineTest;
            if (k >= max_players) return error.BadEngineTest;
            o.engine_test[k] |= engineTestBit(args[i][eq + 1 ..]) orelse return error.BadEngineTest;
        } else if (std.mem.eql(u8, a, "--snapshot-test") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadSnapshotTest;
            if (v.n == 0) return error.BadSnapshotTest;
            o.snapshot_test[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--drop") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadDrop;
            if (v.k == 0 or v.n == 0) return error.BadDrop;
            o.drop[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--view-chaos") and has_value) {
            i += 1;
            const v = playerNumber(args[i]) orelse return error.BadViewChaos;
            o.view_chaos[v.k] = v.n;
        } else if (std.mem.eql(u8, a, "--netstats") and has_value) {
            i += 1;
            const k = try std.fmt.parseInt(u32, args[i], 10);
            if (k >= o.netstats.len) return error.BadNetstats;
            o.netstats[k] = true;
        } else if (std.mem.eql(u8, a, "--seed") and has_value) {
            i += 1;
            o.seed = try std.fmt.parseInt(u32, args[i], 0);
        } else if (std.mem.eql(u8, a, "--loss") and has_value) {
            i += 1;
            o.loss_pct = try std.fmt.parseInt(u32, args[i], 10);
            if (o.loss_pct > all_lost) return error.BadLoss;
        } else if (std.mem.eql(u8, a, "--latency") and has_value) {
            i += 1;
            o.latency_ms = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--latency-spread") and has_value) {
            i += 1;
            o.latency_spread_ms = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--rate") and has_value) {
            i += 1;
            o.rate_kbs = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--port") and has_value) {
            i += 1;
            o.port = try std.fmt.parseInt(u16, args[i], 10);
            if (o.port == 0) return error.BadPort;
        } else if (std.mem.eql(u8, a, "--join") and has_value) {
            i += 1;
            o.join = args[i];
        } else if (std.mem.eql(u8, a, "--dump-on-stall") and has_value) {
            i += 1;
            o.dump_on_stall_s = try std.fmt.parseInt(u32, args[i], 10);
        } else if (std.mem.eql(u8, a, "--rejoin") and has_value) {
            i += 1;
            o.rejoin = try std.fmt.parseInt(u32, args[i], 10);
            if (o.rejoin == 0) return error.BadRejoin;
        } else if (std.mem.eql(u8, a, "--resync")) {
            o.resync = true;
        } else if (std.mem.eql(u8, a, "--solo")) {
            o.solo = true;
        } else if (std.mem.eql(u8, a, "--load") and has_value) {
            i += 1;
            o.load = args[i];
        } else {
            try o.game_args.append(arena, a);
        }
    }
    // a paced frame takes the timer's ticks, whatever the pattern
    if (paceOf(&o)) for (o.jitter) |j| if (j != null) return error.JitterPaced;
    // an unpaced frame takes its ticks at once, whatever the wall clock
    if (!paceOf(&o)) for (o.fps) |f| if (f != null) return error.FpsUnpaced;
    if (o.solo) o.players = 1;
    // single player has no network
    if (o.solo and (o.loss_pct > 0 or o.latency_ms > 0 or o.latency_spread_ms > 0 or o.rate_kbs > 0))
        return error.NetworkSolo;
    for (o.drop, 0..) |d, k| if (d != null and k >= o.players) return error.BadDrop;
    // the second game is a network game's, which nobody leaves on the way
    if (o.rejoin != null) for (o.drop) |d| if (o.solo or d != null) return error.BadRejoin;
    for (o.ini.items) |v| if (v.k >= o.players) return error.BadIni;
    return o;
}

/// "K=N" of a per-player option: player k and its number, null when malformed or k is no player
/// --engine-test's names by their ENGINETEST= bits (include/netrec.h NR_ENGINE_*)
const engine_tests = [_]struct { []const u8, u32 }{
    .{ "slot", 1 }, .{ "lod", 2 }, .{ "morph", 4 }, .{ "time", 8 }, .{ "purge", 16 },
};

fn engineTestBit(name: []const u8) ?u32 {
    for (engine_tests) |t| if (std.mem.eql(u8, t[0], name)) return t[1];
    return null;
}

fn playerNumber(arg: []const u8) ?struct { k: usize, n: u32 } {
    const eq = std.mem.indexOfScalar(u8, arg, '=') orelse return null;
    const k = std.fmt.parseInt(usize, arg[0..eq], 10) catch return null;
    if (k >= max_players) return null;
    return .{ .k = k, .n = std.fmt.parseInt(u32, arg[eq + 1 ..], 10) catch return null };
}

const Game = struct {
    child: std.process.Child,
    pid: u32,
    done: bool = false,
    /// the process's own exit code, null while it runs or when netsim stopped it (std's Term keeps only a byte of it,
    /// and a crash's is an NTSTATUS such as 0xC0000005)
    exit_code: ?u32 = null,

    fn running(g: *Game, io: Io) bool {
        if (g.done) return false;
        if (WaitForSingleObject(g.child.id.?, 0) != 0) return true;
        var code: u32 = 0;
        if (GetExitCodeProcess(g.child.id.?, &code) != 0) g.exit_code = code;
        _ = g.child.wait(io) catch null;
        g.done = true;
        std.debug.print("netsim: game (pid {d}) ended: exit code 0x{X}\n", .{ g.pid, code });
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

/// whether the game.ini text has the section
fn hasIniSection(ini: []const u8, section: []const u8) bool {
    var lines = std.mem.splitScalar(u8, ini, '\n');
    while (lines.next()) |line| {
        const t = std.mem.trim(u8, line, " \t\r");
        if (t.len > 1 and t[0] == '[' and std.ascii.eqlIgnoreCase(std.mem.trim(u8, t[1 .. t.len - 1], " "), section))
            return true;
    }
    return false;
}

/// netsim-p<k>.ini: the run's game.ini with the game port, the player name Spieler<k+1>, the coat of arms k,
/// --profession's Beruf and --ini's values. Each its own coat: the server gives a player whose coat is taken a free
/// one, which the lobby then writes back to the file, so a replay of the recording (which reads the file again) would
/// join with another coat than the recording did
fn writeIni(io: Io, arena: Allocator, dir: Dir, k: usize, port: u16, o: *const Options) ![]const u8 {
    const ini = try dir.readFileAlloc(io, "game.ini", arena, .unlimited);
    const name = try std.fmt.allocPrint(arena, "netsim-p{d}.ini", .{k});
    const ported = try setIniValue(arena, ini, "Network", "Port", try std.fmt.allocPrint(arena, "{d}", .{port}));
    const player_name = try std.fmt.allocPrint(arena, "Spieler{d}", .{k + 1});
    const named = try setIniValue(arena, ported, "Network", "Name", player_name);
    const coat = try setIniValue(arena, named, "Network", "Wappen", try std.fmt.allocPrint(arena, "{d}", .{k}));
    var text = coat;
    if (o.profession[k]) |n|
        text = try setIniValue(arena, text, "Network", "Beruf", try std.fmt.allocPrint(arena, "{d}", .{n}));
    for (o.ini.items) |v| if (v.k == k) {
        if (!hasIniSection(text, v.section)) return error.IniSectionMissing;
        text = try setIniValue(arena, text, v.section, v.key, v.value);
    };
    try dir.writeFile(io, .{ .sub_path = name, .data = text });
    return name;
}

fn paceOf(o: *const Options) bool {
    return o.pace orelse (o.timescale == 1);
}

/// player k's SEED=: --seed N (default 1 with --record or unpaced) plus k; none when the game arguments have their
/// own
fn seedOf(o: *const Options, k: usize) ?u32 {
    for (o.game_args.items) |a| if (std.ascii.startsWithIgnoreCase(a, "SEED=")) return null;
    const base = o.seed orelse if (o.record or !paceOf(o)) @as(u32, 1) else return null;
    return base +% @as(u32, @intCast(k));
}

fn startGame(
    io: Io,
    arena: Allocator,
    dir: Dir,
    k: usize,
    run_dir: []const u8,
    exe: []const u8,
    role: []const u8,
    port: u16,
    o: *const Options,
) !Game {
    const ini = try std.fmt.allocPrint(arena, "INI={s}", .{try writeIni(io, arena, dir, k, port, o)});
    var argv: std.ArrayList([]const u8) = .empty;
    try argv.appendSlice(arena, &.{
        exe,          "DIRECTWINDOW", "MINIMIZED", "MULTI", "AUTOPLAY", "NOSOUND", "NETSUMDETAIL", "NETTRACE",
        "CACHECHECK", "WORLDGUARD=1",
    });
    try argv.appendSlice(arena, &.{ ini, role });
    if (o.record) try argv.append(arena, try std.fmt.allocPrint(arena, "NETRECORD=netrec-p{d}.rec", .{k}));
    if (o.testplayer[k]) |script| try argv.append(arena, try std.fmt.allocPrint(arena, "TESTPLAYER={s}", .{script}));
    // the host's word is the game's, which the session hands to every machine
    if (k == 0) for (o.testplayer) |t| if (t != null) {
        try argv.append(arena, "TESTSETUP");
        break;
    };
    if (o.frame_sleep[k]) |ms| try argv.append(arena, try std.fmt.allocPrint(arena, "FRAMESLEEP={d}", .{ms}));
    if (o.jitter[k]) |seed| try argv.append(arena, try std.fmt.allocPrint(arena, "JITTER={d}", .{seed}));
    if (o.fps[k]) |hz| try argv.append(arena, try std.fmt.allocPrint(arena, "FPS={d}", .{hz}));
    if (o.desync_test[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "DESYNCTEST={d}", .{n}));
    if (o.desync_state[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "DESYNCSTATE={d}", .{n}));
    if (k == 0 and o.resync) try argv.append(arena, "RESYNC");
    if (o.drop[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "DROP={d}", .{n}));
    if (o.crash_test[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "CRASHTEST={d}", .{n}));
    if (o.crash_stack[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "CRASHSTACK={d}", .{n}));
    if (o.anim_test[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "ANIMTEST={d}", .{n}));
    if (o.snapshot_test[k]) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "SNAPSHOTTEST={d}", .{n}));
    if (o.engine_test[k] != 0)
        try argv.append(arena, try std.fmt.allocPrint(arena, "ENGINETEST={d}", .{o.engine_test[k]}));
    if (o.netstats[k]) try argv.append(arena, "NETSTATS");
    if (o.view_chaos[k]) |seed| try argv.append(arena, try std.fmt.allocPrint(arena, "VIEWCHAOS={d}", .{seed}));
    if (o.rejoin) |n| try argv.append(arena, try std.fmt.allocPrint(arena, "REJOIN={d}", .{n}));
    if (o.join == null) try argv.append(arena, "LOOPBACK");
    if (k == 0) {
        try argv.append(arena, "NOUPNP");
        if (o.loss_pct > 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NETLOSS={d}", .{o.loss_pct}));
        if (o.latency_ms > 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NETLATENCY={d}", .{o.latency_ms}));
        if (o.latency_spread_ms > 0)
            try argv.append(arena, try std.fmt.allocPrint(arena, "NETSPREAD={d}", .{o.latency_spread_ms}));
        if (o.rate_kbs > 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NETRATE={d}", .{o.rate_kbs}));
    }
    if (seedOf(o, k)) |s| try argv.append(arena, try std.fmt.allocPrint(arena, "SEED={d}", .{s}));
    if (o.timescale > 1) try argv.append(arena, try std.fmt.allocPrint(arena, "TIMESCALE={d}", .{o.timescale}));
    const nodraw = o.nodraw orelse if (o.timescale > 1) @as(u32, 3) else 0;
    if (nodraw != 0) try argv.append(arena, try std.fmt.allocPrint(arena, "NODRAW={d}", .{nodraw}));
    if (!paceOf(o)) try argv.append(arena, "UNPACED");
    // each copy its own network saves: on one PC they share the folder that each machine's own save is in
    if (!o.solo) try argv.append(arena, try std.fmt.allocPrint(arena, "SAVETAG=P{d}", .{k}));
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

/// include/net.h NET_DEFAULT_PORT, game.ini's [Network] Port when unset
const default_port = 7531;
/// the ports freePort tries, and the host's starts on a port another run took meanwhile
const port_tries = 64;

/// The first port from `from` up that no UDP socket of this PC holds on any address, IPv4 or IPv6 (the server binds
/// it without address reuse: src/zig/server/shell.zig openGameSocket). Read from the system's table, not tried by a
/// bind: a socket on 127.0.0.1 (LOOPBACK) binds a port another game holds on every interface, and would take its
/// joiners' packets; and a bind to every interface makes Windows' firewall ask.
fn freePort(from: u16) !u16 {
    var port = from;
    for (0..port_tries) |_| {
        if (try portFree(port)) return port;
        port = std.math.add(u16, port, 1) catch break;
    }
    return error.NoFreePort;
}

fn portFree(port: u16) !bool {
    const families = [_]struct { af: u32, row: usize }{
        .{ .af = std.os.windows.ws2_32.AF.INET, .row = 8 }, // MIB_UDPROW
        .{ .af = std.os.windows.ws2_32.AF.INET6, .row = 24 }, // MIB_UDP6ROW
    };
    const gpa = std.heap.page_allocator;
    for (families) |f| {
        var size: u32 = 0;
        var buf: []align(4) u8 = &.{};
        defer gpa.free(buf);
        // the table can grow between the call that gives its size and the one that reads it
        while (GetExtendedUdpTable(buf.ptr, &size, 0, f.af, udp_table_basic, 0) != 0) {
            if (size <= buf.len) return error.UdpTable;
            gpa.free(buf);
            buf = &.{};
            buf = try gpa.alignedAlloc(u8, .@"4", size);
        }
        const count = std.mem.readInt(u32, buf[0..4], .little);
        for (0..count) |i| {
            // the row's last field, dwLocalPort: the port in network order in its low 16 bits
            const at = 4 + i * f.row + f.row - 4;
            if (std.mem.readInt(u16, buf[at..][0..2], .big) == port) return false;
        }
    }
    return true;
}

/// GetExtendedUdpTable's UDP_TABLE_BASIC: the rows without their processes
const udp_table_basic = 0;

/// how long a joiner may take to find the host's announcement (UDP_SCAN_MS + 1000 in main_FindDirectGame, and the
/// start before it)
const join_wait_s = 30;

/// Waits until game g's network trace has `marker`, at most limit_s seconds; error.GameQuit when it ends first.
fn awaitTrace(io: Io, gpa: Allocator, dir: Dir, g: *Game, marker: []const u8, limit_s: i64) !void {
    var name: [64]u8 = undefined;
    const trace = try std.fmt.bufPrint(&name, "nettrace-{d}.log", .{g.pid});
    const start = Io.Timestamp.now(io, .awake);
    while (elapsedS(io, start) < limit_s) {
        if (!g.running(io)) return error.GameQuit;
        if (readOptional(io, gpa, dir, trace)) |text| {
            defer gpa.free(text);
            if (std.mem.indexOf(u8, text, marker) != null) return;
        }
        sleepMs(io, 250);
    }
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
        const old_draw = std.mem.startsWith(u8, e.name, "drawlog-") and std.mem.endsWith(u8, e.name, ".log");
        const old_dump = std.mem.startsWith(u8, e.name, "stall-p") and std.mem.endsWith(u8, e.name, ".dmp");
        const old = old_sum or old_trace or old_rec or old_draw or old_dump;
        if (!old or e.name.len > names[0].len or n == names.len) continue;
        @memcpy(names[n][0..e.name.len], e.name);
        lens[n] = e.name.len;
        n += 1;
    }
    for (0..n) |k| dir.deleteFile(io, names[k][0..lens[k]]) catch |err|
        try out.print("netsim: cannot delete {s}: {t}\n", .{ names[k][0..lens[k]], err });
    // the games' desync records (include/desync.h): a folder of the games' own, no junction into the install
    dir.deleteTree(io, records_dir) catch |err|
        try out.print("netsim: cannot delete {s}: {t}\n", .{ records_dir, err });
}

fn run(
    io: Io,
    gpa: Allocator,
    arena: Allocator,
    run_dir: []const u8,
    tools: Tools,
    args: []const []const u8,
    out: *Io.Writer,
) !u8 {
    const exe = tools.exe;
    const o = try parseOptions(arena, args);
    var dir = try Dir.cwd().openDir(io, run_dir, .{ .iterate = true });
    defer dir.close(io);
    try deleteOldLogs(io, dir, out);
    const old_crashes = try crashRecords(io, arena, dir);
    const old_saves = try saveTimes(io, arena, dir);

    var games: std.ArrayList(Game) = .empty;
    defer for (games.items) |*g| g.stop(io);
    const start = Io.Timestamp.now(io, .awake);

    var port = o.port orelse try freePort(default_port);
    if (o.solo) {
        const role = if (o.load) |name| try std.fmt.allocPrint(arena, "DIRECTLOAD={s}", .{name}) else "DIRECTSTART";
        try games.append(arena, try startGame(io, arena, dir, 0, run_dir, exe, role, port, &o));
        try out.print("netsim: single player game started (pid {d})\n", .{games.items[0].pid});
        try out.flush();
    }
    // the host, until its lobby is open (its network trace says so)
    const host_role = if (o.load) |name|
        try std.fmt.allocPrint(arena, "HOSTLOAD={s}", .{name})
    else
        try std.fmt.allocPrint(arena, "HOST={d}", .{o.players});
    var tries: u32 = 0;
    host: while (!o.solo) : (tries += 1) {
        const host = try startGame(io, arena, dir, 0, run_dir, exe, host_role, port, &o);
        if (games.items.len == 0) try games.append(arena, host) else games.items[0] = host;
        try out.print("netsim: host started (pid {d}), {d} players, game port {d}\n", .{ host.pid, o.players, port });
        try out.flush();
        const host_trace = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{host.pid});
        while (true) {
            if (!games.items[0].running(io)) {
                try out.print("netsim: the host quit before its lobby opened\n", .{});
                return 2;
            }
            if (readOptional(io, gpa, dir, host_trace)) |text| {
                defer gpa.free(text);
                if (std.mem.indexOf(u8, text, "lobby: opens") != null) break :host;
                // main.c: srv_Start's 0, its socket not bound; then a message box waits for a click
                if (std.mem.indexOf(u8, text, "host: server start 0") != null) break;
            }
            if (elapsedS(io, start) > 120) {
                try out.print("netsim: the host's lobby did not open within 120 s\n", .{});
                return 2;
            }
            sleepMs(io, 250);
        }
        games.items[0].stop(io);
        if (o.port != null or tries + 1 == port_tries) {
            try out.print("netsim: the host's server cannot bind the game port {d}\n", .{port});
            return 2;
        }
        try out.print("netsim: the game port {d} was taken meanwhile, the host starts again\n", .{port});
        port = try freePort(port + 1);
    }

    // the other players, one after the other: a joiner whose query the host does not answer listens on UDP_PORT
    // for its announcement (main_FindDirectGame), and a second one started meanwhile cannot bind it
    const join_role = if (o.join) |a|
        try std.fmt.allocPrint(arena, "IP={s}", .{a})
    else
        try std.fmt.allocPrint(arena, "IP=127.0.0.1:{d}", .{port});
    for (1..o.players) |k| {
        const g = try startGame(io, arena, dir, k, run_dir, exe, join_role, port, &o);
        try games.append(arena, g);
        try out.print("netsim: player started (pid {d})\n", .{g.pid});
        try out.flush();
        if (k + 1 < o.players) try awaitTrace(io, gpa, dir, &games.items[k], "join:", join_wait_s);
    }

    // runs until the minutes are reached, the timeout, or every window is closed
    var last_report: i64 = 0;
    var minutes = try arena.alloc(usize, o.players);
    const grown = try arena.alloc(usize, o.players);
    @memset(grown, 0);
    var grew_at = Io.Timestamp.now(io, .awake);
    var longest_pause_s: i64 = 0;
    var stalled = false;
    var timed_out = false;
    var refused = false;
    while (true) {
        var alive: usize = 0;
        var ended_early: usize = 0;
        for (games.items, 0..) |*g, k| {
            if (g.running(io)) alive += 1 else if (o.drop[k] == null) ended_early += 1;
        }
        @memset(minutes, 0);
        for (0..o.players) |k| {
            const name = try logName(arena, k, o.rejoin != null);
            if (readOptional(io, gpa, dir, name)) |text| {
                defer gpa.free(text);
                minutes[k] = std.mem.count(u8, text, "\n");
            }
        }
        if (!std.mem.eql(usize, minutes, grown)) {
            @memcpy(grown, minutes);
            grew_at = Io.Timestamp.now(io, .awake);
        }
        const pause_s = elapsedS(io, grew_at);
        longest_pause_s = @max(longest_pause_s, pause_s);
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
        for (games.items, 0..) |*g, k| {
            if (minutes[k] == 0 and hasRefused(io, gpa, dir, g.pid)) refused = true;
        }
        if (refused) break;
        if (ended_early > 0 and o.minutes != 0) {
            try out.print("netsim: a game quit early\n", .{});
            break;
        }
        const least = leastMinutes(minutes, &o);
        if (o.minutes != 0 and least >= o.minutes) {
            const ms = start.durationTo(Io.Timestamp.now(io, .awake)).toMilliseconds();
            try out.print("netsim: {d} game minutes reached after {d} s ({d} game minutes per minute)\n", .{
                o.minutes, @divTrunc(ms, 1000), @divTrunc(@as(i64, @intCast(least)) * 60000, @max(ms, 1)),
            });
            break;
        }
        if (o.timeout_s != 0 and secs >= o.timeout_s) {
            try out.print("netsim: timeout after {d} s\n", .{secs});
            timed_out = true;
            break;
        }
        if (o.dump_on_stall_s != 0 and ended_early == 0 and pause_s >= o.dump_on_stall_s) {
            try out.print("netsim: stalled: no game's log grew for {d} s, each game is dumped\n", .{pause_s});
            try dumpStalled(io, arena, run_dir, tools, games.items, out);
            stalled = true;
            break;
        }
        sleepMs(io, 1000);
    }
    for (games.items) |*g| g.stop(io);
    if (refused) return checkRefused(io, arena, dir, games.items, &o, out);
    try out.print("netsim: the logs' longest pause: {d} s\n", .{longest_pause_s});
    const end_code = try checkEnds(io, arena, dir, games.items, &o, timed_out, out);
    const crash_code = try crashReport(io, arena, dir, run_dir, old_crashes, games.items, &o, out);

    const code = if (o.solo) blk: {
        try out.print("netsim: single player: one log, none to compare it with\n", .{});
        break :blk 0;
    } else try compareAll(io, arena, run_dir, tools.diff, &o, out);
    // --desync-state parts the states for real: the logs must differ (checkRecords judges where)
    const state_test = for (o.desync_state) |d| {
        if (d != null) break true;
    } else false;
    const log_code: u8 = if (state_test and code == 1) 0 else code;
    const resync_code = try checkResync(io, arena, dir, games.items, &o, out);
    const server = try std.fmt.allocPrint(arena, "nettrace-{s}-{d}.log", .{
        if (o.solo) "solo" else "server", games.items[0].pid,
    });
    const drop_code = try checkDrops(io, arena, dir, server, out);
    const desync_code = try checkDesync(io, arena, dir, server, games.items, &o, out);
    const record_code = try checkRecords(io, arena, dir, run_dir, tools.diff, server, games.items, &o, out);
    const leave_code = try checkDrop(io, arena, dir, server, games.items, &o, out);
    const unframed_code = try reportUnframed(io, arena, dir, games.items, out);
    try reportFrames(io, arena, dir, games.items, out);
    const netstats_code = try reportNetstats(io, arena, dir, games.items, &o, out);
    const chaos_code = try reportViewChaos(io, arena, dir, games.items, &o, out);
    const snapshot_code = try reportSnapshots(io, arena, dir, games.items, &o, out);
    const draw_code = try reportDrawLogs(io, gpa, dir, games.items, out);
    const region_code = try reportAi(io, arena, dir, games.items, out);
    const script_code = try checkScripts(io, arena, dir, games.items, &o, out);
    const save_code = if (o.solo) 0 else try checkSaves(io, gpa, arena, dir, old_saves, &o, out);
    const load_code = try checkLoads(io, arena, dir, &o, out);
    if (stalled) {
        try out.print("netsim: stalled at game minutes", .{});
        for (minutes, 0..) |m, k| try out.print(" p{d}={d}", .{ k, m });
        try out.print(": the dumps are stall-p<k>.dmp in {s} (`zig build stacks -- <dump>`)\n", .{run_dir});
        return stalled_code;
    }
    const net_checks = @max(drop_code, desync_code, record_code, leave_code);
    const checks = @max(net_checks, unframed_code, netstats_code, chaos_code, draw_code, region_code, save_code);
    // a game the machine ended is to be run again, whatever else its end left
    if (end_code == environment_code) return end_code;
    return @max(log_code, checks, load_code, script_code, end_code, crash_code, snapshot_code, resync_code);
}

/// the network saves' folder in the run directory (Gamedata\network, the vfs root Resources)
const saves_dir = "Resources/gamedata/network";
/// the local trailer's end (src/ls.c ls_LocalTag): its length (u32), then a tag of this start and the version digit
const local_tag = "RGXLOCL";

const SaveTime = struct { name: []const u8, mtime: i96 };

/// the network saves there before the run, with their times: those the run did not write again are not compared
fn saveTimes(io: Io, arena: Allocator, dir: Dir) ![]const SaveTime {
    var list: std.ArrayList(SaveTime) = .empty;
    var saves = dir.openDir(io, saves_dir, .{ .iterate = true }) catch return list.items;
    defer saves.close(io);
    var it = saves.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file) continue;
        const st = saves.statFile(io, e.name, .{}) catch continue;
        try list.append(arena, .{ .name = try arena.dupe(u8, e.name), .mtime = st.mtime.nanoseconds });
    }
    return list.items;
}

fn writtenNow(io: Io, saves: Dir, old: []const SaveTime, name: []const u8) bool {
    const st = saves.statFile(io, name, .{}) catch return false;
    for (old) |s| if (std.ascii.eqlIgnoreCase(s.name, name)) return s.mtime != st.mtime.nanoseconds;
    return true;
}

/// the header's length, this version's fields (ls.c ls_WriteSaveHeader, ls_ReadSaveHeader)
const save_header_len = 4 + 1 + 0x20 + 8 + 1 + 1 + 0xe + 0x10 + 0x10 + 1 + 4 + 1 + 1 + 1 + 4 + 1 + 1 + 4 + 4 + 8 * 4 +
    0xe100 + 4 + 0x60;
/// the trailer's length (u32) and tag at the save's end
const local_foot = 4 + local_tag.len + 1;

/// a save's shared part, or what makes it no whole save of this build
const Save = union(enum) { shared: []u8, fault: []const u8 };

fn readSave(io: Io, gpa: Allocator, arena: Allocator, saves: Dir, name: []const u8) !Save {
    const raw = try saves.readFileAlloc(io, name, gpa, .unlimited);
    defer gpa.free(raw);
    return inspectSave(gpa, arena, raw, save_format.ls_version);
}

/// The file raw inflated (a gzip file, the vfs's) without the local trailer, when it is a whole save of the version.
/// A gzip stream cut short fails its inflation; the walk of the World only a load reads (checkLoads).
fn inspectSave(gpa: Allocator, arena: Allocator, raw: []const u8, version: u32) !Save {
    if (raw.len == 0) return .{ .fault = "is empty" };
    var in: Io.Reader = .fixed(raw);
    var window: [std.compress.flate.max_window_len]u8 = undefined;
    var dec: std.compress.flate.Decompress = .init(&in, .gzip, &window);
    const data = dec.reader.allocRemaining(gpa, .unlimited) catch |err| switch (err) {
        error.OutOfMemory => return err,
        else => return .{ .fault = try std.fmt.allocPrint(arena, "does not inflate: {t}", .{dec.err orelse err}) },
    };
    errdefer gpa.free(data);
    if (try sharedFault(arena, data, version)) |fault| {
        gpa.free(data);
        return .{ .fault = fault };
    }
    return .{ .shared = try gpa.realloc(data, data.len - local_foot - trailerLen(data)) };
}

fn trailerLen(data: []const u8) u32 {
    return std.mem.readInt(u32, data[data.len - local_foot ..][0..4], .little);
}

/// what makes the inflated save data no whole one of the version: its header's, a shared part longer than the
/// header, and the trailer last (every save has one, docs/saves.md)
fn sharedFault(arena: Allocator, data: []const u8, version: u32) !?[]const u8 {
    if (data.len <= save_header_len + local_foot)
        return try std.fmt.allocPrint(arena, "is no longer than its header: {d} bytes inflated", .{data.len});
    const saved = std.mem.readInt(u32, data[0..4], .little);
    if (saved != version)
        return try std.fmt.allocPrint(arena, "is of version 0x{x}, the build writes 0x{x}", .{ saved, version });
    if (!std.mem.eql(u8, data[data.len - local_tag.len - 1 ..][0..local_tag.len], local_tag))
        return "has no local trailer at its end";
    const len = trailerLen(data);
    if (len >= data.len - local_foot - save_header_len)
        return try std.fmt.allocPrint(arena, "has a trailer of {d} bytes, no room for its shared part", .{len});
    return null;
}

/// The network saves the run wrote, each player's against player 0's (the module comment): 0 alike, 1 one differs or
/// is missing, bad_save_code one is no whole save of this build (inspectSave)
fn checkSaves(
    io: Io,
    gpa: Allocator,
    arena: Allocator,
    dir: Dir,
    old: []const SaveTime,
    o: *const Options,
    out: *Io.Writer,
) !u8 {
    var saves = dir.openDir(io, saves_dir, .{ .iterate = true }) catch {
        try out.print("netsim: no network saves\n", .{});
        return 0;
    };
    defer saves.close(io);
    var code: u8 = 0;
    var compared: usize = 0;
    var it = saves.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file) continue;
        const dash = std.mem.indexOf(u8, e.name, "-P0.") orelse continue;
        if (!writtenNow(io, saves, old, e.name)) continue;
        const base = e.name[0..dash];
        const ext = e.name[dash + 4 ..];
        const first = try wholeSave(io, gpa, arena, saves, e.name, &code, out);
        defer if (first) |b| gpa.free(b);
        for (1..o.players) |k| {
            if (o.drop[k] != null) continue;
            const name = try std.fmt.allocPrint(arena, "{s}-P{d}.{s}", .{ base, k, ext });
            if (!writtenNow(io, saves, old, name)) {
                try out.print("netsim: the save {s} was not written\n", .{name});
                code = @max(code, 1);
                continue;
            }
            const other = try wholeSave(io, gpa, arena, saves, name, &code, out) orelse continue;
            defer gpa.free(other);
            const one = first orelse continue;
            compared += 1;
            if (std.mem.eql(u8, one, other)) continue;
            const at = std.mem.indexOfDiff(u8, one, other) orelse 0;
            try out.print("netsim: the saves {s} and {s} differ: {d} and {d} bytes, the first difference at {d}\n", .{
                e.name, name, one.len, other.len, at,
            });
            keepSaves(io, dir, saves, &.{ e.name, name }, out) catch |err|
                try out.print("netsim: the differing saves were not kept: {t}\n", .{err});
            code = @max(code, 1);
        }
    }
    if (code == 0) try out.print("netsim: the network saves agree ({d} compared)\n", .{compared});
    return code;
}

/// the save's shared part, null when it is no whole save (its line printed, code bad_save_code)
fn wholeSave(
    io: Io,
    gpa: Allocator,
    arena: Allocator,
    saves: Dir,
    name: []const u8,
    code: *u8,
    out: *Io.Writer,
) !?[]u8 {
    switch (try readSave(io, gpa, arena, saves, name)) {
        .shared => |b| return b,
        .fault => |f| {
            try out.print("netsim: the save {s} {s}: no whole save of this build\n", .{ name, f });
            code.* = bad_save_code;
            return null;
        },
    }
}

/// A --load network game's load (the module comment): every game wrote the snapshot of the state it loaded
/// (netsum-p<k>.load.log, ls.c ls_LoadGameFrom's last step), else bad_save_code.
fn checkLoads(io: Io, arena: Allocator, dir: Dir, o: *const Options, out: *Io.Writer) !u8 {
    if (o.load == null or o.solo) return 0;
    var code: u8 = 0;
    for (0..o.players) |k| {
        const name = try std.fmt.allocPrint(arena, "netsum-p{d}.load.log", .{k});
        if (dir.access(io, name, .{})) |_| continue else |_| {}
        try out.print("netsim: player {d} did not load the save {s}: no {s}\n", .{ k, o.load.?, name });
        code = bad_save_code;
    }
    if (code == 0) try out.print("netsim: every game loaded the save {s}\n", .{o.load.?});
    return code;
}

/// main.c main_RefuseSave's line, before its box
const refused_sign = "load: the save is refused";
/// the refusal's reasons: ls.c ls_LoadGameFrom's failed load, f3init.c init_JoinNetworkGame's own save
const refused_reasons = [_][]const u8{ "this build's", "no player of this machine's" };

/// the game pid's network trace, null while it has none
fn traceOf(io: Io, gpa: Allocator, dir: Dir, pid: u32) ?[]u8 {
    var name: [64]u8 = undefined;
    const trace = std.fmt.bufPrint(&name, "nettrace-{d}.log", .{pid}) catch return null;
    return readOptional(io, gpa, dir, trace);
}

fn hasRefused(io: Io, gpa: Allocator, dir: Dir, pid: u32) bool {
    const text = traceOf(io, gpa, dir, pid) orelse return false;
    defer gpa.free(text);
    return std.mem.indexOf(u8, text, refused_sign) != null;
}

/// The games that refused the save, each with its reason's line (the module comment): bad_save_code.
fn checkRefused(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    for (games, 0..) |g, k| {
        const text = traceOf(io, arena, dir, g.pid) orelse continue;
        const before = text[0 .. std.mem.indexOf(u8, text, refused_sign) orelse continue];
        var at: ?usize = null;
        for (refused_reasons) |r| if (std.mem.lastIndexOf(u8, before, r)) |i| {
            at = @max(at orelse 0, i);
        };
        const reason = if (at) |i| lineAround(before, i) else "no reason traced";
        try out.print("netsim: player {d} refused the save {s}: {s}\n", .{ k, o.load orelse "-", reason });
    }
    return bad_save_code;
}

/// the line of text that holds its index i, without the trace's time stamp
fn lineAround(text: []const u8, i: usize) []const u8 {
    const from = if (std.mem.lastIndexOfScalar(u8, text[0..i], '\n')) |n| n + 1 else 0;
    const line = lineAt(text[from..]);
    const stamp_end = std.mem.indexOfNone(u8, line, " 0123456789") orelse 0;
    return line[stamp_end..];
}

/// the differing saves' copies, kept for a look (savediff_dir; the next run writes the saves again)
const savediff_dir = "savediff";

fn keepSaves(io: Io, dir: Dir, saves: Dir, names: []const []const u8, out: *Io.Writer) !void {
    var keep = try dir.createDirPathOpen(io, savediff_dir, .{});
    defer keep.close(io);
    for (names) |name| try Dir.copyFile(saves, name, keep, name, io, .{});
    try out.print("netsim: kept in {s}\\\n", .{savediff_dir});
}

/// the crash records' folders in crash\ of the run directory (include/crash.h)
fn crashRecords(io: Io, arena: Allocator, dir: Dir) ![]const []const u8 {
    var names: std.ArrayList([]const u8) = .empty;
    var cd = dir.openDir(io, crash_dir, .{ .iterate = true }) catch return names.items;
    defer cd.close(io);
    var it = cd.iterate();
    while (try it.next(io)) |e| if (e.kind == .directory) try names.append(arena, try arena.dupe(u8, e.name));
    return names.items;
}

/// Names each crash record this run left (those not in old) with its dump's size, and its crash.txt's exception
/// line. A record is a network game's player's by its name's _p<k>, a single player game's has none. ended_code
/// when a game ended with a crash's code and left no record, or a record is there whose game did not crash; else 0.
fn crashReport(
    io: Io,
    arena: Allocator,
    dir: Dir,
    run_dir: []const u8,
    old: []const []const u8,
    games: []const Game,
    o: *const Options,
    out: *Io.Writer,
) !u8 {
    var code: u8 = 0;
    var found: [max_players]bool = @splat(false);
    var records: usize = 0;
    for (try crashRecords(io, arena, dir)) |name| {
        const seen = for (old) |n| {
            if (std.mem.eql(u8, n, name)) break true;
        } else false;
        if (seen) continue;
        records += 1;
        const k: usize = if (o.solo) 0 else if (std.mem.lastIndexOf(u8, name, "_p")) |at|
            std.fmt.parseInt(usize, name[at + 2 ..], 10) catch max_players
        else
            max_players;
        const crashed = k < games.len and games[k].exit_code != null and games[k].exit_code.? != 0;
        if (k < max_players) found[k] = true;
        const dump = try std.fmt.allocPrint(arena, "{s}/{s}/reguildx.dmp", .{ crash_dir, name });
        const size = if (dir.statFile(io, dump, .{})) |st| st.size else |_| 0;
        const text = try std.fmt.allocPrint(arena, "{s}/{s}/crash.txt", .{ crash_dir, name });
        const txt = readOptional(io, arena, dir, text) orelse "";
        const exc = if (std.mem.indexOf(u8, txt, "exception: ")) |at| lineAt(txt[at..]) else "no crash.txt";
        try out.print("netsim: crash record {s}\\{s}\\{s}: reguildx.dmp {d} KB, {s}\n", .{
            run_dir, crash_dir, name, size / 1024, exc,
        });
        if (!crashed) {
            code = ended_code;
            try out.print("netsim: crash record {s} without a crashed game\n", .{name});
        }
    }
    for (games, 0..) |g, k| if (g.exit_code) |c| if (crashName(c) != null and !found[k]) {
        code = ended_code;
        try out.print("netsim: player {d} (pid {d}) crashed and left no crash record\n", .{ k, g.pid });
    };
    if (records == 0 and code == 0) try out.print("netsim: no crash record\n", .{});
    return code;
}

/// the name of a crash's exit code (an NTSTATUS), null for another
fn crashName(code: u32) ?[]const u8 {
    return switch (code) {
        0xC0000005 => "access violation",
        0xC000001D => "illegal instruction",
        0xC0000094 => "integer division by zero",
        0xC00000FD => "stack overflow",
        0xC0000374 => "heap corruption",
        0xC0000409 => "fail fast (a stack buffer overrun or abort)",
        0x80000003 => "breakpoint",
        0xE0000001 => "panic or abort (include/crash.h CRASH_PANIC)",
        else => null,
    };
}

/// the last line of a log or trace, "" without one
fn lastLine(text: []const u8) []const u8 {
    const t = std.mem.trimEnd(u8, text, "\r\n");
    const at = if (std.mem.lastIndexOfScalar(u8, t, '\n')) |i| i + 1 else 0;
    return std.mem.trimEnd(u8, t[at..], "\r");
}

/// How each game ended: stopped by netsim, or on its own. A game that ended on its own fails the run with a nonzero
/// exit code (a crash's NTSTATUS named), or before --minutes (or a timeout) with 0; a --drop game ends at its minute
/// with 0, and without --minutes a game closed with 0 is the run's end. 0 when every end was one of these,
/// environment_code when a game's trace names its end the machine's (a failed VirtualProtect of the guard), ended_code
/// else.
fn checkEnds(
    io: Io,
    arena: Allocator,
    dir: Dir,
    games: []const Game,
    o: *const Options,
    timed_out: bool,
    out: *Io.Writer,
) !u8 {
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        const log = readOptional(io, arena, dir, try logName(arena, k, o.rejoin != null)) orelse "";
        const minutes = std.mem.count(u8, log, "\n");
        const last = lastLine(log);
        const stamp = "year 0 06:01".len;
        const at = if (std.mem.startsWith(u8, last, "year ")) last[0..@min(last.len, stamp)] else "its start";
        if (g.exit_code) |c| {
            const dropped = o.drop[k] != null;
            if (c == 0 and (dropped or o.minutes == 0 or minutes >= o.minutes)) continue;
            code = @max(code, ended_code);
            if (c != 0) {
                const name = crashName(c);
                try out.print("netsim: player {d} (pid {d}) ended on its own at {s} (game minute {d}) ", .{
                    k, g.pid, at, minutes,
                });
                const sep: []const u8 = if (name != null) ": " else "";
                try out.print("with exit code 0x{X:0>8}{s}{s}\n", .{ c, sep, name orelse "" });
            } else try out.print("netsim: player {d} (pid {d}) quit on its own at {s} (game minute {d} of {d})\n", .{
                k, g.pid, at, minutes, o.minutes,
            });
            const trace_name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
            const trace = readOptional(io, arena, dir, trace_name) orelse "";
            try out.print("netsim: its trace nettrace-{d}.log ends: {s}\n", .{ g.pid, lineAt(lastLine(trace)) });
            const sign = "crash: environment: ";
            if (std.mem.lastIndexOf(u8, trace, sign)) |i| {
                code = environment_code;
                try out.print("netsim: player {d} ended on an environment failure, not the game's: {s}\n", .{
                    k, lineAt(trace[i + sign.len ..]),
                });
            }
        } else if (timed_out and o.minutes != 0 and o.drop[k] == null and minutes < o.minutes) {
            code = @max(code, ended_code);
            try out.print("netsim: player {d} (pid {d}) reached only game minute {d} of {d} by the timeout\n", .{
                k, g.pid, minutes, o.minutes,
            });
        }
    }
    if (code == 0) try out.print("netsim: every game played to its end\n", .{});
    return code;
}

/// --dump-on-stall: each game dumped to stall-p<k>.dmp in the run directory, and its main thread's stack printed
fn dumpStalled(
    io: Io,
    arena: Allocator,
    run_dir: []const u8,
    tools: Tools,
    games: []const Game,
    out: *Io.Writer,
) !void {
    for (games, 0..) |g, k| {
        if (g.done) continue;
        const path = try std.fs.path.join(arena, &.{ run_dir, try std.fmt.allocPrint(arena, "stall-p{d}.dmp", .{k}) });
        try out.flush();
        if (!try stacks.dump(io, arena, tools.dump, g.pid, path, out)) continue;
        try out.print("netsim: player {d}'s main thread (pid {d}):\n", .{ k, g.pid });
        try out.flush();
        _ = try stacks.write(io, arena, tools.env, tools.cdb, tools.sym_dir, .{ .dump = path }, .main, out);
    }
}

/// player k's checksum log, the second game's with --rejoin (include/netsum.h)
fn logName(arena: Allocator, k: usize, second: bool) ![]const u8 {
    return std.fmt.allocPrint(arena, "netsum-p{d}{s}.log", .{ k, if (second) "-2" else "" });
}

/// the fewest minutes of the logs of the games that play on (a dropped game's log stops)
fn leastMinutes(minutes: []const usize, o: *const Options) usize {
    var least: ?usize = null;
    for (minutes, 0..) |m, k| {
        if (o.drop[k] == null) least = @min(least orelse m, m);
    }
    return least orelse 0;
}

/// The logs compared: every log over the minutes all have; with --drop, also those of the games that played on, over
/// theirs. The worst exit code.
fn compareAll(io: Io, arena: Allocator, run_dir: []const u8, diff_exe: []const u8, o: *const Options, out: *Io.Writer) !u8 {
    var every: std.ArrayList(usize) = .empty;
    var on: std.ArrayList(usize) = .empty;
    for (0..o.players) |k| {
        try every.append(arena, k);
        if (o.drop[k] == null) try on.append(arena, k);
    }
    if (o.rejoin != null) {
        try out.print("netsim: the first game:\n", .{});
        const first = try compareLogs(io, arena, run_dir, diff_exe, o, every.items, false, out);
        try out.print("netsim: the second game:\n", .{});
        return @max(first, try compareLogs(io, arena, run_dir, diff_exe, o, every.items, true, out));
    }
    const code = try compareLogs(io, arena, run_dir, diff_exe, o, every.items, false, out);
    if (on.items.len == every.items.len or on.items.len < 2) return code;
    try out.print("netsim: the games that played on:\n", .{});
    return @max(code, try compareLogs(io, arena, run_dir, diff_exe, o, on.items, false, out));
}

/// the server's line for a lost connection's leave (src/zig/server/session.zig announceLeave) and a game's when it
/// takes a leave (src/cm.c)
const leave_made = "lost in the game: its leave is made";
const leave_taken = "cm: player index ";
const leave_taken_tail = " left";

/// --drop: the dropped games ended at their minute, the server made each one's leave and every game that played on
/// took it. 0 when so or without --drop, 1 else, 2 the server's trace is missing.
fn checkDrop(
    io: Io,
    arena: Allocator,
    dir: Dir,
    server_name: []const u8,
    games: []const Game,
    o: *const Options,
    out: *Io.Writer,
) !u8 {
    const any = for (o.drop) |d| {
        if (d != null) break true;
    } else false;
    if (!any) return 0;
    const text = readOptional(io, arena, dir, server_name) orelse {
        try out.print("netsim: no server trace {s}\n", .{server_name});
        return 2;
    };
    var code: u8 = 0;
    for (o.drop, 0..) |d, k| {
        const n = d orelse continue;
        const made = try std.fmt.allocPrint(arena, "player index {d} {s}", .{ k, leave_made });
        const log = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{k})) orelse "";
        const lines = std.mem.count(u8, log, "\n");
        const server_made = std.mem.indexOf(u8, text, made) != null;
        try out.print("netsim: player {d} dropped at its minute {d} (its log has {d}); the server {s} its leave\n", .{
            k, n, lines, if (server_made) "made" else "did not make",
        });
        if (!server_made) code = 1;
        const taken = try std.fmt.allocPrint(arena, "{s}{d}{s}", .{ leave_taken, k, leave_taken_tail });
        for (games, 0..) |g, j| {
            if (o.drop[j] != null) continue;
            const trace = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid})) orelse "";
            if (std.mem.indexOf(u8, trace, taken) == null) {
                try out.print("netsim: player {d} did not take player {d}'s leave\n", .{ j, k });
                code = 1;
            }
        }
    }
    if (code == 0) try out.print("netsim: every game that played on took the dropped players' leaves\n", .{});
    return code;
}

/// The players' logs compared (tools/netsum_diff.zig): netsum-diff's exit code
fn compareLogs(
    io: Io,
    arena: Allocator,
    run_dir: []const u8,
    diff_exe: []const u8,
    o: *const Options,
    players: []const usize,
    second: bool,
    out: *Io.Writer,
) !u8 {
    var dargv: std.ArrayList([]const u8) = .empty;
    try dargv.append(arena, diff_exe);
    if (o.ignore) |ig| try dargv.appendSlice(arena, &.{ "--ignore", ig });
    for (players) |k| try dargv.append(arena, try logName(arena, k, second));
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
    return code;
}

/// The messages the server dropped (its "drops: " lines, src/zig/server/session.zig), counted by type. 0 it relayed every
/// message, 1 it dropped one, 2 the server's trace is missing.
fn checkDrops(io: Io, arena: Allocator, dir: Dir, server_name: []const u8, out: *Io.Writer) !u8 {
    const text = readOptional(io, arena, dir, server_name) orelse {
        try out.print("netsim: no server trace {s}\n", .{server_name});
        return 2;
    };
    const dropped = try dropCounts(arena, text);
    if (dropped.len == 0) {
        try out.print("netsim: the server relayed every message\n", .{});
        return 0;
    }
    try out.print("netsim: the server dropped {d} messages:\n", .{total(dropped)});
    for (dropped) |c| try out.print("  {d:>6} {s}\n", .{ c.count, c.what });
    return 1;
}

/// the server's trace lines the desync check writes (src/zig/server/session.zig) and a game's when it shows one
/// (src/cm.c cm_DesyncArrived)
const desync_marker = "desync: ";
const desync_apart = "the hashes differ";
const desync_shown = "desync: shown: ";
/// the server's desync lines printed at most
const desync_lines_max = 10;

/// The games' own desync check: the server's verdicts and each game's warnings, printed. Without --desync-test 0
/// when there are none, else 1; with it 0 when the server found the hashes apart and every game showed it, else 1.
/// 2 the server's trace is missing.
fn checkDesync(
    io: Io,
    arena: Allocator,
    dir: Dir,
    server_name: []const u8,
    games: []const Game,
    o: *const Options,
    out: *Io.Writer,
) !u8 {
    const text = readOptional(io, arena, dir, server_name) orelse {
        try out.print("netsim: no server trace {s}\n", .{server_name});
        return 2;
    };
    var reported: usize = 0;
    var apart: usize = 0;
    var it = std.mem.splitScalar(u8, text, '\n');
    while (it.next()) |line| {
        const at = std.mem.indexOf(u8, line, desync_marker) orelse continue;
        reported += 1;
        if (std.mem.indexOf(u8, line, desync_apart) != null) apart += 1;
        if (reported <= desync_lines_max) try out.print("netsim: server: {s}\n", .{lineAt(line[at..])});
    }
    var shown_by_all = true;
    var shown_any = false;
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const trace = readOptional(io, arena, dir, name) orelse "";
        const n = std.mem.count(u8, trace, desync_shown);
        if (n == 0) shown_by_all = false else shown_any = true;
        if (std.mem.indexOf(u8, trace, desync_shown)) |at| {
            const first = lineAt(trace[at + desync_shown.len ..]);
            try out.print("netsim: player {d} showed {d} desync line(s), the first: {s}\n", .{ k, n, first });
        }
    }
    if (desyncForced(o)) {
        const ok = apart > 0 and shown_by_all;
        try out.print("netsim: the desync test was {s}detected and shown on every game\n", .{if (ok) "" else "not "});
        return if (ok) 0 else 1;
    }
    if (reported == 0 and !shown_any) {
        try out.print("netsim: no desync reported in the games\n", .{});
        return 0;
    }
    try out.print("netsim: the server traced {d} desync line(s)\n", .{reported});
    return 1;
}

/// Each game's polls without a frame inside the turns: the last count its trace has (the game writes it once a game
/// hour and at the day end when it changed, src/netrec.c nr_ReportUnframed; a kill ends the game, so the last stands).
/// 1 when the detector stopped a game (nr_StopUnframed), else 0.
fn reportUnframed(io: Io, arena: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !u8 {
    const marker = "netrec: polls without a frame: ";
    const stop_marker = "netrec: stopped: ";
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        const text = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid})) orelse {
            try out.print("netsim: player {d} has no trace for its polls without a frame\n", .{k});
            continue;
        };
        if (std.mem.indexOf(u8, text, stop_marker)) |stop| {
            try out.print("netsim: player {d} {s}\n", .{ k, lineAt(text[stop + "netrec: ".len ..]) });
            code = 1;
        }
        const at = std.mem.lastIndexOf(u8, text, marker) orelse {
            try out.print("netsim: player {d} polled nowhere without a frame inside the turns\n", .{k});
            continue;
        };
        const counts = lineAt(text[at + marker.len ..]);
        try out.print("netsim: player {d}'s polls without a frame inside the turns: {s}\n", .{ k, counts });
    }
    return code;
}

/// a game's trace line when its window comes to count as shown (src/netrec.c nr_Shown)
const shown_marker = "netrec: the window is shown ";

/// Each game's frames inside the turns by the ticks they took, its steps and waits (for an own message's answer,
/// for a turn not yet received): the last count its trace has
/// (written with the detector's, src/netrec.c nr_ReportFrames); and when its window counted shown
fn reportNetstats(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    const marker = "netstats: ";
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        if (!o.netstats[k]) continue;
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const text = readOptional(io, arena, dir, name) orelse "";
        const at = std.mem.lastIndexOf(u8, text, marker) orelse {
            try out.print("netsim: player {d} wrote no network overview\n", .{k});
            code = 1;
            continue;
        };
        try out.print("netsim: player {d}'s last network overview ({d} in all): {s}\n", .{
            k, std.mem.count(u8, text, marker), lineAt(text[at + marker.len ..]),
        });
    }
    return code;
}

/// Each --snapshot-test player's snapshots, from its trace (src/ls.c ls_SnapshotMinute): 1 when one could not be
/// written or loaded, or the player made none
fn reportSnapshots(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    const marker = "snapshot: ";
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        if (o.snapshot_test[k] == null) continue;
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const text = readOptional(io, arena, dir, name) orelse "";
        var n: usize = 0;
        var at: usize = 0;
        while (std.mem.indexOfPos(u8, text, at, marker)) |m| : (at = m + marker.len) {
            const line = lineAt(text[m + marker.len ..]);
            try out.print("netsim: player {d}'s snapshot {s}\n", .{ k, line });
            if (std.mem.indexOf(u8, line, "cannot be") != null) code = 1;
            n += 1;
        }
        if (n == 0) {
            try out.print("netsim: player {d} made no snapshot\n", .{k});
            code = 1;
        }
    }
    return code;
}

/// Each --view-chaos player's changes by kind, from its trace: 1 when one made none or sent a message while making one
fn reportViewChaos(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    const kinds = [_][]const u8{ "scroll", "zoom", "turn", "camera to", "panel", "visit", "left", "window", "options" };
    const sent = "viewchaos: sent";
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        if (o.view_chaos[k] == null) continue;
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const text = readOptional(io, arena, dir, name) orelse "";
        try out.print("netsim: player {d}'s view chaos:", .{k});
        var all: usize = 0;
        for (kinds) |kind| {
            const n = std.mem.count(u8, text, try std.fmt.allocPrint(arena, "viewchaos: {s}", .{kind}));
            all += n;
            try out.print(" {s} {d}", .{ kind, n });
        }
        try out.print("\n", .{});
        if (std.mem.indexOf(u8, text, sent)) |at| {
            try out.print("netsim: player {d}'s view chaos sent {d} message(s), the first: {s}\n", .{
                k, std.mem.count(u8, text, sent), lineAt(text[at..]),
            });
            code = 1;
        }
        if (all == 0) {
            try out.print("netsim: player {d}'s view chaos changed nothing\n", .{k});
            code = 1;
        }
    }
    return code;
}

fn reportFrames(io: Io, arena: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !void {
    const marker = "netrec: frames by ticks taken: ";
    for (games, 0..) |g, k| {
        const text = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid})) orelse continue;
        // a window counted shown is not held to the ticks' rate nor to FPS='s by the present: it may draw at any rate
        if (std.mem.indexOf(u8, text, shown_marker)) |first| try out.print(
            "netsim: player {d}'s window was shown {d} time(s), the first: {s}\n",
            .{ k, std.mem.count(u8, text, shown_marker), lineAt(text[first + shown_marker.len ..]) },
        );
        const at = std.mem.lastIndexOf(u8, text, marker) orelse {
            try out.print("netsim: player {d} has no count of its frames' ticks\n", .{k});
            continue;
        };
        try out.print("netsim: player {d}'s frames by ticks taken: {s}\n", .{ k, lineAt(text[at + marker.len ..]) });
    }
}

/// Each game's drawing of its walkers (DRAWLOG=, tools/drawlog_check.zig), from its drawlog-<pid>.log: 1 when a
/// drawn position went back, left its segment or missed a jump's tick position, else 0 (also without the logs).
fn reportDrawLogs(io: Io, gpa: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !u8 {
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        var buf: [64]u8 = undefined;
        const name = try std.fmt.bufPrint(&buf, "drawlog-{d}.log", .{g.pid});
        const text = readOptional(io, gpa, dir, name) orelse continue;
        defer gpa.free(text);
        const r = try drawcheck.analyze(gpa, text);
        var pbuf: [48]u8 = undefined;
        try drawcheck.write(out, try std.fmt.bufPrint(&pbuf, "netsim: player {d}'s drawing: ", .{k}), r);
        if (r.failed()) code = 1;
    }
    return code;
}

/// the AI's counts and its shared regions' detector, as each game traces them (src/aishared.c)
const ai_count_markers = [_][]const u8{ "ai: sends:", "ai: applied in place:", "ai: actions:", "ai: events:" };
const ai_region_marker = "ai: shared region: ";
/// the detector's lines printed at most per game
const ai_region_lines_max = 10;

/// Each game's AI: its sends by part and message type, those applied in place in a shared region, its executed
/// actions by id and its events' handler runs by kind (shared, local), the last count its trace has (written with
/// the frames', src/netrec.c); then the detector of the shared regions (docs/simulation.md, the shared region: a class
/// c send, a session message, a group left open or too long, a wait for an answer inside a region). 1 when a game's
/// detector traced a line, else 0.
fn reportAi(io: Io, arena: Allocator, dir: Dir, games: []const Game, out: *Io.Writer) !u8 {
    var code: u8 = 0;
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const text = readOptional(io, arena, dir, name) orelse continue;
        for (ai_count_markers) |marker| {
            const at = std.mem.lastIndexOf(u8, text, marker) orelse continue;
            try out.print("netsim: player {d}'s {s}\n", .{ k, lineAt(text[at + "ai: ".len ..]) });
        }
        const n = regionLines(text);
        if (n == 0) continue;
        code = 1;
        try out.print("netsim: player {d}'s shared regions' detector traced {d} line(s):\n", .{ k, n });
        var shown: usize = 0;
        var it = std.mem.splitScalar(u8, text, '\n');
        while (it.next()) |line| {
            const at = std.mem.indexOf(u8, line, ai_region_marker) orelse continue;
            try out.print("  {s}\n", .{lineAt(line[at..])});
            shown += 1;
            if (shown == ai_region_lines_max) break;
        }
    }
    if (code == 0) try out.print("netsim: no shared region's detector line in the games\n", .{});
    return code;
}

/// the detector's lines in a game's trace
fn regionLines(text: []const u8) usize {
    return std.mem.count(u8, text, ai_region_marker);
}

/// a desync test (--desync-test or --desync-state) was asked for
fn desyncForced(o: *const Options) bool {
    for (o.desync_test, o.desync_state) |t, st| if (t != null or st != null) return true;
    return false;
}

/// the games' desync records' folder in the run directory (include/desync.h)
const records_dir = "desync";
/// the crash records' folder in the run directory (include/crash.h)
const crash_dir = "crash";
/// a game's trace line when it opens its desync box (src/desync.c)
const box_shown = "desync: box shown";
/// a game's trace line of the time its hashes and detail lines took (src/netsum.c netsum_Cost)
const cost_line = "netsum: cost over ";

/// The games' desync records and boxes (include/desync.h), and the netsum cost each game traced last. With a desync
/// test every game must have written a record for the server's first minute apart and shown its box; netsum-diff
/// compares the first two players' records, and with --desync-state it must name the changed field. Without one
/// there must be neither. 0 that holds, else 1.
fn checkRecords(
    io: Io,
    arena: Allocator,
    dir: Dir,
    run_dir: []const u8,
    diff_exe: []const u8,
    server_name: []const u8,
    games: []const Game,
    o: *const Options,
    out: *Io.Writer,
) !u8 {
    var ok = true;
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const trace = readOptional(io, arena, dir, name) orelse "";
        var last: ?[]const u8 = null;
        var from: usize = 0;
        while (std.mem.indexOfPos(u8, trace, from, cost_line)) |at| : (from = at + 1) last = lineAt(trace[at..]);
        if (last) |l| try out.print("netsim: player {d}'s {s}\n", .{ k, l });
    }
    // the server's first minute apart: "desync: year 0 06:22 the hashes differ"
    const server = readOptional(io, arena, dir, server_name) orelse "";
    var verdict: ?[]const u8 = null;
    if (std.mem.indexOf(u8, server, desync_apart)) |end| {
        const start = std.mem.lastIndexOf(u8, server[0..end], desync_marker).? + desync_marker.len;
        verdict = std.mem.trim(u8, server[start..end], " ");
    }
    // the records by player: the folder names end in _p<k>
    var folders: [max_players]?[]const u8 = @splat(null);
    var minutes: [max_players]?[]const u8 = @splat(null);
    var count: usize = 0;
    if (dir.openDir(io, records_dir, .{ .iterate = true })) |rd_const| {
        var rd = rd_const;
        defer rd.close(io);
        var it = rd.iterate();
        while (try it.next(io)) |e| {
            if (e.kind != .directory) continue;
            count += 1;
            const p = std.mem.lastIndexOf(u8, e.name, "_p") orelse continue;
            const k = std.fmt.parseInt(usize, e.name[p + 2 ..], 10) catch continue;
            if (k >= max_players or folders[k] != null) continue;
            folders[k] = try std.fmt.allocPrint(arena, "{s}/{s}", .{ records_dir, e.name });
            const info = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "{s}/info.txt", .{folders[k].?}));
            const key = "first differing minute: ";
            if (info) |t| if (std.mem.indexOf(u8, t, key)) |at| {
                minutes[k] = lineAt(t[at + key.len ..]);
            };
        }
    } else |_| {}
    var boxes: usize = 0;
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const trace = readOptional(io, arena, dir, name) orelse "";
        const shown = std.mem.indexOf(u8, trace, box_shown) != null;
        if (shown) boxes += 1;
        if (!desyncForced(o)) continue;
        const f = folders[k] orelse "none";
        const m = minutes[k] orelse "none";
        const right = verdict != null and std.mem.eql(u8, m, verdict.?);
        try out.print("netsim: player {d}'s desync record {s}, minute {s}{s}, box {s}\n", .{
            k, f, m, if (right) "" else " (not the server's)", if (shown) "shown" else "not shown",
        });
        if (!right or !shown) ok = false;
    }
    if (!desyncForced(o)) {
        if (count == 0 and boxes == 0) {
            try out.print("netsim: no desync record and no desync box\n", .{});
            return 0;
        }
        try out.print("netsim: {d} desync record(s) and {d} desync box(es) in a run without a desync test\n", .{
            count, boxes,
        });
        return 1;
    }
    // the tested player's record against another one's: the others' records agree with each other
    const tested = for (o.desync_test, o.desync_state, 0..) |t, st, k| {
        if (t != null or st != null) break k;
    } else 0;
    const other: usize = if (tested == 0) 1 else 0;
    if (folders[tested] == null or folders[other] == null) return 1;
    const res = try std.process.run(arena, io, .{
        .argv = &.{ diff_exe, folders[other].?, folders[tested].? },
        .cwd = .{ .path = run_dir },
    });
    try out.print("netsim: netsum-diff of the records:\n", .{});
    try out.writeAll(res.stdout);
    try out.writeAll(res.stderr);
    const code: u8 = switch (res.term) {
        .exited => |c| c,
        else => 2,
    };
    const state = for (o.desync_state) |d| {
        if (d != null) break true;
    } else false;
    // the hash test changes no state: the records agree; the state test's field is named
    const named = std.mem.indexOf(u8, res.stdout, "spyPaid") != null;
    const right = if (state) code == 1 and named else code == 0;
    try out.print("netsim: the records {s}\n", .{if (right) "name what the test changed" else "do not show the test"});
    return if (ok and right) 0 else 1;
}

/// a game's trace line when it loaded the host's state in a resync (src/desync.c desync_ResyncWait)
const resync_loaded = "resync: year ";

/// --resync: every game loaded the host's state at the same minute, and their logs agree on every minute after it
/// (their totals, as netsum-diff compares them). 0 when so or without --resync, else 1.
fn checkResync(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    if (!o.resync) return 0;
    var minute: ?[]const u8 = null;
    var logs: [max_players][]const u8 = @splat("");
    for (games, 0..) |g, k| {
        const name = try std.fmt.allocPrint(arena, "nettrace-{d}.log", .{g.pid});
        const trace = readOptional(io, arena, dir, name) orelse "";
        const at = std.mem.indexOf(u8, trace, resync_loaded) orelse {
            try out.print("netsim: player {d} did not resync\n", .{k});
            return 1;
        };
        const line = lineAt(trace[at..]);
        try out.print("netsim: player {d}: {s}\n", .{ k, line });
        if (std.mem.indexOf(u8, line, " loaded") == null) return 1;
        // "resync: year 1 07:12: ..." -> "year 1 07:12"
        const when = line["resync: ".len .. std.mem.indexOfPos(u8, line, "resync: ".len, ": ") orelse return 1];
        if (minute) |m| if (!std.mem.eql(u8, m, when)) {
            try out.print("netsim: the games resynced at different minutes\n", .{});
            return 1;
        };
        minute = when;
        const log = readOptional(io, arena, dir, try std.fmt.allocPrint(arena, "netsum-p{d}.log", .{k})) orelse "";
        const from = std.mem.indexOf(u8, log, try std.fmt.allocPrint(arena, "\n{s} ", .{when})) orelse {
            try out.print("netsim: player {d}'s log has no minute {s}\n", .{ k, when });
            return 1;
        };
        const next = std.mem.indexOfScalarPos(u8, log, from + 1, '\n') orelse log.len;
        logs[k] = log[@min(next + 1, log.len)..];
    }
    var lines: usize = 0;
    var its: [max_players]std.mem.SplitIterator(u8, .scalar) = undefined;
    for (0..games.len) |k| its[k] = std.mem.splitScalar(u8, logs[k], '\n');
    // up to the shorter log's end: a game may have ended a minute before the other
    done: while (true) {
        const a = nextMinute(&its[0]) orelse break;
        for (1..games.len) |k| {
            const b = nextMinute(&its[k]) orelse break :done;
            if (!sameTotal(a, b)) {
                try out.print("netsim: after the resync the logs differ: {s}\n", .{lineAt(a)});
                return 1;
            }
        }
        lines += 1;
    }
    try out.print("netsim: every game resynced at {s}, the {d} minutes after agree\n", .{ minute.?, lines });
    return if (lines > 0) 0 else 1;
}

/// a log's next minute line: its notes (# ...) aside, null at its end
fn nextMinute(it: *std.mem.SplitIterator(u8, .scalar)) ?[]const u8 {
    while (it.next()) |line| {
        if (line.len == 0) return null;
        if (line[0] != '#') return line;
    }
    return null;
}

/// two log lines of the same minute and shared total (total=, what the server's hashes compare)
fn sameTotal(a: []const u8, b: []const u8) bool {
    const key = " total=";
    const x = std.mem.indexOf(u8, a, key) orelse return false;
    const y = std.mem.indexOf(u8, b, key) orelse return false;
    const xe = std.mem.indexOfScalarPos(u8, a, x + 1, ' ') orelse a.len;
    const ye = std.mem.indexOfScalarPos(u8, b, y + 1, ' ') orelse b.len;
    return std.mem.eql(u8, a[0..xe], b[0..ye]);
}

/// text's first line, without its line end
fn lineAt(text: []const u8) []const u8 {
    return std.mem.trimEnd(u8, text[0 .. std.mem.indexOfScalar(u8, text, '\n') orelse text.len], "\r");
}

const DropCount = struct { what: []const u8, count: usize };

fn total(counts: []const DropCount) usize {
    var n: usize = 0;
    for (counts) |c| n += c.count;
    return n;
}

/// The server trace's drops by type, in the order first seen
fn dropCounts(arena: Allocator, text: []const u8) ![]DropCount {
    const marker = "drops: ";
    var counts: std.ArrayList(DropCount) = .empty;
    var it = std.mem.splitScalar(u8, text, '\n');
    next: while (it.next()) |line| {
        const at = std.mem.indexOf(u8, line, marker) orelse continue;
        const rest = line[at + marker.len ..];
        const what = rest[0 .. std.mem.indexOf(u8, rest, " of connection ") orelse continue];
        for (counts.items) |*c| if (std.mem.eql(u8, c.what, what)) {
            c.count += 1;
            continue :next;
        };
        try counts.append(arena, .{ .what = what, .count = 1 });
    }
    return counts.items;
}

/// Each test player's script line against the traces (tools/testplay_check.zig). 0 as expected (some perhaps not
/// reached), 1 a line is not, 2 a script, trace or expectation is missing. In a --view-chaos run a line not as
/// expected is only reported: what a player's view shows moves the times its steps are issued at (a step waits for
/// the game screen, a shown fight before its answer), as it would a player's clicks, and the World alike on every
/// machine with them; the players' outcomes must still agree.
fn checkScripts(io: Io, arena: Allocator, dir: Dir, games: []const Game, o: *const Options, out: *Io.Writer) !u8 {
    const chaos = for (o.view_chaos) |c| {
        if (c != null) break true;
    } else false;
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
        const log = readOptional(io, arena, dir, try logName(arena, k, o.rejoin != null));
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
                    if (chaos) {
                        try out.writeAll(" (a view chaos run: reported only)\n");
                    } else {
                        try out.writeAll("\n");
                        code = @max(code, 1);
                    }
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

test {
    _ = check;
    _ = drawcheck;
    _ = stacks;
}

test "parseOptions takes the game port" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    try std.testing.expectEqual(@as(?u16, null), (try parseOptions(arena.allocator(), &.{})).port);
    try std.testing.expectEqual(@as(?u16, 47531), (try parseOptions(arena.allocator(), &.{ "--port", "47531" })).port);
    try std.testing.expectError(error.BadPort, parseOptions(arena.allocator(), &.{ "--port", "0" }));
}

test "freePort passes over a port a socket holds" {
    const io = std.testing.io;
    const held: Io.net.IpAddress = .{ .ip4 = .loopback(0) };
    const sock = try held.bind(io, .{ .mode = .dgram });
    defer sock.close(io);
    const port = sock.address.getPort();
    try std.testing.expect(!try portFree(port));
    try std.testing.expect(try freePort(port) != port);
}

test "parseOptions takes the stall's seconds, 0 none" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    try std.testing.expectEqual(default_dump_on_stall_s, (try parseOptions(arena.allocator(), &.{})).dump_on_stall_s);
    try std.testing.expectEqual(0, (try parseOptions(arena.allocator(), &.{ "--dump-on-stall", "0" })).dump_on_stall_s);
    const o = try parseOptions(arena.allocator(), &.{ "--dump-on-stall", "30" });
    try std.testing.expectEqual(30, o.dump_on_stall_s);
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

test "parseOptions takes the players' options file values" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const o = try parseOptions(a, &.{ "--ini", "1=Gfx.details=0", "--ini", "0=Game.speed=" });
    try std.testing.expectEqual(@as(usize, 2), o.ini.items.len);
    try std.testing.expectEqual(@as(usize, 1), o.ini.items[0].k);
    try std.testing.expectEqualStrings("Gfx", o.ini.items[0].section);
    try std.testing.expectEqualStrings("details", o.ini.items[0].key);
    try std.testing.expectEqualStrings("0", o.ini.items[0].value);
    try std.testing.expectEqualStrings("", o.ini.items[1].value);
    try std.testing.expectError(error.BadIni, parseOptions(a, &.{ "--ini", "2=Gfx.details=0" }));
    try std.testing.expectError(error.BadIni, parseOptions(a, &.{ "--ini", "1=details=0" }));
    try std.testing.expectError(error.BadIni, parseOptions(a, &.{ "--ini", "1=.details=0" }));
    try std.testing.expectError(error.BadIni, parseOptions(a, &.{ "--ini", "1=Gfx.=0" }));
    try std.testing.expectError(error.BadIni, parseOptions(a, &.{ "--ini", "1=Gfx.details" }));
}

test "hasIniSection finds a section in any case" {
    try std.testing.expect(hasIniSection("[General]\r\nx=1\r\n[Gfx]\r\ndetails=2\r\n", "gfx"));
    try std.testing.expect(!hasIniSection("[General]\nGfx=1\n", "Gfx"));
}

test "parseOptions takes a player's frame sleep" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--frame-sleep", "1=30" });
    try std.testing.expectEqual(@as(?u32, null), o.frame_sleep[0]);
    try std.testing.expectEqual(@as(?u32, 30), o.frame_sleep[1]);
    try std.testing.expectError(error.BadFrameSleep, parseOptions(arena.allocator(), &.{ "--frame-sleep", "9=30" }));
    try std.testing.expectError(error.BadFrameSleep, parseOptions(arena.allocator(), &.{ "--frame-sleep", "1=x" }));
}

test "parseOptions takes the network's loss, latency, spread and rate, not for single player" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(
        arena.allocator(),
        &.{ "--loss", "5", "--latency", "40", "--latency-spread", "20", "--rate", "300" },
    );
    try std.testing.expectEqual(5, o.loss_pct);
    try std.testing.expectEqual(40, o.latency_ms);
    try std.testing.expectEqual(20, o.latency_spread_ms);
    try std.testing.expectEqual(300, o.rate_kbs);
    try std.testing.expectError(error.BadLoss, parseOptions(arena.allocator(), &.{ "--loss", "101" }));
    try std.testing.expectError(error.NetworkSolo, parseOptions(arena.allocator(), &.{ "--solo", "--loss", "5" }));
}

test "parseOptions takes a player's jitter, unpaced only" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--jitter", "1=7" });
    try std.testing.expectEqual(@as(?u32, null), o.jitter[0]);
    try std.testing.expectEqual(@as(?u32, 7), o.jitter[1]);
    try std.testing.expectError(error.BadJitter, parseOptions(arena.allocator(), &.{ "--jitter", "9=7" }));
    try std.testing.expectError(error.JitterPaced, parseOptions(arena.allocator(), &.{ "--jitter", "0=7", "--pace" }));
    try std.testing.expectError(error.JitterPaced, parseOptions(arena.allocator(), &.{ "--jitter", "0=7", "--timescale", "1" }));
}

test "parseOptions takes a player's frame rate, paced only" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--fps", "0=144", "--timescale", "1" });
    try std.testing.expectEqual(@as(?u32, 144), o.fps[0]);
    try std.testing.expectEqual(@as(?u32, null), o.fps[1]);
    try std.testing.expectError(error.BadFps, parseOptions(arena.allocator(), &.{ "--fps", "0=0", "--pace" }));
    try std.testing.expectError(error.FpsUnpaced, parseOptions(arena.allocator(), &.{ "--fps", "0=144" }));
}

test "parseOptions takes a player's real desync" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--desync-state", "1=30" });
    try std.testing.expectEqual(@as(?u32, 30), o.desync_state[1]);
    try std.testing.expect(desyncForced(&o));
    try std.testing.expect(!desyncForced(&(try parseOptions(arena.allocator(), &.{}))));
}

test "parseOptions takes a player's desync test" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--desync-test", "1=200" });
    try std.testing.expectEqual(@as(?u32, null), o.desync_test[0]);
    try std.testing.expectEqual(@as(?u32, 200), o.desync_test[1]);
    try std.testing.expectError(error.BadDesyncTest, parseOptions(arena.allocator(), &.{ "--desync-test", "1" }));
}

test "parseOptions takes a player's animation test" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--anim-test", "1=50" });
    try std.testing.expectEqual(@as(?u32, null), o.anim_test[0]);
    try std.testing.expectEqual(@as(?u32, 50), o.anim_test[1]);
    try std.testing.expectError(error.BadAnimTest, parseOptions(arena.allocator(), &.{ "--anim-test", "1=0" }));
}

test "parseOptions takes a player's engine tests, by name, added up" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--engine-test", "1=slot", "--engine-test", "1=purge" });
    try std.testing.expectEqual(@as(u32, 0), o.engine_test[0]);
    try std.testing.expectEqual(@as(u32, 17), o.engine_test[1]);
    try std.testing.expectError(error.BadEngineTest, parseOptions(arena.allocator(), &.{ "--engine-test", "1=fast" }));
    try std.testing.expectError(error.BadEngineTest, parseOptions(arena.allocator(), &.{ "--engine-test", "9=lod" }));
}

test "parseOptions takes a player's snapshot test" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--snapshot-test", "1=60" });
    try std.testing.expectEqual(@as(?u32, null), o.snapshot_test[0]);
    try std.testing.expectEqual(@as(?u32, 60), o.snapshot_test[1]);
    try std.testing.expectError(error.BadSnapshotTest, parseOptions(arena.allocator(), &.{ "--snapshot-test", "1=0" }));
}

test "parseOptions takes a player's crash tests" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--crash-test", "1=30", "--crash-stack", "0=5" });
    try std.testing.expectEqual(@as(?u32, 30), o.crash_test[1]);
    try std.testing.expectEqual(@as(?u32, 5), o.crash_stack[0]);
    try std.testing.expectError(error.BadCrashTest, parseOptions(arena.allocator(), &.{ "--crash-test", "1=0" }));
}

test "parseOptions takes a player's drop, never the host's" {
    var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const o = try parseOptions(arena.allocator(), &.{ "--players", "3", "--drop", "2=300" });
    try std.testing.expectEqual(@as(?u32, null), o.drop[1]);
    try std.testing.expectEqual(@as(?u32, 300), o.drop[2]);
    try std.testing.expectEqual(@as(usize, 200), leastMinutes(&.{ 200, 250, 120 }, &o));
    try std.testing.expectError(error.BadDrop, parseOptions(arena.allocator(), &.{ "--drop", "0=300" }));
    try std.testing.expectError(error.BadDrop, parseOptions(arena.allocator(), &.{ "--drop", "1=0" }));
    try std.testing.expectError(error.BadDrop, parseOptions(arena.allocator(), &.{ "--drop", "2=300" }));
}

test "a game's trace: the AI's last counts and the shared regions' detector lines" {
    const trace =
        \\12 ai: sends: round 0x5a:2 | chars | masters 0x0f:1
        \\40 ai: shared region: a class c send refused (type 0x1c)
        \\55 ai: sends: round 0x5a:3 | chars 0x16:1 | masters 0x0f:1
        \\60 ai: shared region: a wait for an answer
        \\
    ;
    try std.testing.expectEqual(@as(usize, 2), regionLines(trace));
    const at = std.mem.lastIndexOf(u8, trace, ai_count_markers[0]).?;
    try std.testing.expectEqualStrings("ai: sends: round 0x5a:3 | chars 0x16:1 | masters 0x0f:1", lineAt(trace[at..]));
    try std.testing.expectEqual(@as(usize, 0), regionLines("ai: sends: round | chars | masters\n"));
}

test "dropCounts counts the server's drops by type" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const text = "   10 drops: type 200 of connection 0, no handler\r\n" ++
        "   12 pcmd: goods reserve by 623 object 668 (building 84): reserve 4 -> 2\n" ++
        "   13 drops: type 131 of connection 1, no handler\n" ++
        "   15 drops: type 200 of connection 1, no handler\n";
    const dropped = try dropCounts(arena.allocator(), text);
    try std.testing.expectEqual(@as(usize, 2), dropped.len);
    try std.testing.expectEqualStrings("type 200", dropped[0].what);
    try std.testing.expectEqual(@as(usize, 2), dropped[0].count);
    try std.testing.expectEqualStrings("type 131", dropped[1].what);
    try std.testing.expectEqual(@as(usize, 3), total(dropped));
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

/// data as the vfs writes a save: a gzip stream
fn testGzip(a: Allocator, data: []const u8) ![]u8 {
    var out: Io.Writer.Allocating = .init(a);
    var buf: [std.compress.flate.max_window_len]u8 = undefined;
    var raw: std.compress.flate.Compress.Raw = try .init(&out.writer, &buf, .gzip);
    try raw.writer.writeAll(data);
    try raw.finish();
    return out.toOwnedSlice();
}

/// a save of the version with shared bytes of its own after the header and a trailer of local bytes
fn testSave(a: Allocator, version: u32, shared: usize, local: u32) ![]u8 {
    const data = try a.alloc(u8, save_header_len + shared + local + local_foot);
    @memset(data, 0x5a);
    std.mem.writeInt(u32, data[0..4], version, .little);
    std.mem.writeInt(u32, data[data.len - local_foot ..][0..4], local, .little);
    @memcpy(data[data.len - local_tag.len - 1 ..][0..local_tag.len], local_tag);
    data[data.len - 1] = '3';
    return data;
}

test "inspectSave passes a whole save and names an empty, cut, foreign or headless one" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const gpa = std.testing.allocator;
    const v = save_format.ls_version;
    const whole = try testSave(a, v, 100, 20);
    switch (try inspectSave(gpa, a, try testGzip(a, whole), v)) {
        .shared => |b| {
            defer gpa.free(b);
            try std.testing.expectEqualSlices(u8, whole[0 .. save_header_len + 100], b);
        },
        .fault => |f| return std.testing.expectEqualStrings("", f),
    }
    const Case = struct { raw: []const u8, fault: []const u8 };
    const gz = try testGzip(a, whole);
    const cases = [_]Case{
        .{ .raw = "", .fault = "is empty" },
        .{ .raw = try testGzip(a, ""), .fault = "is no longer than its header: 0 bytes inflated" },
        .{ .raw = gz[0 .. gz.len / 2], .fault = "does not inflate: EndOfStream" },
        .{ .raw = gz[0 .. gz.len - 4], .fault = "does not inflate: EndOfStream" },
        .{ .raw = "not a gzip file", .fault = "does not inflate: BadGzipHeader" },
        .{
            .raw = try testGzip(a, whole[0..save_header_len]),
            .fault = "is no longer than its header: 57847 bytes inflated",
        },
        .{ .raw = try testGzip(a, try testSave(a, v - 1, 100, 20)), .fault = try std.fmt.allocPrint(
            a,
            "is of version 0x{x}, the build writes 0x{x}",
            .{ v - 1, v },
        ) },
        .{ .raw = try testGzip(a, whole[0 .. whole.len - 1]), .fault = "has no local trailer at its end" },
        .{
            .raw = try testGzip(a, try testSave(a, v, 0, 20)),
            .fault = "has a trailer of 20 bytes, no room for its shared part",
        },
    };
    for (cases) |c| switch (try inspectSave(gpa, a, c.raw, v)) {
        .shared => |b| {
            gpa.free(b);
            return error.TestExpectedFault;
        },
        .fault => |f| try std.testing.expectEqualStrings(c.fault, f),
    };
}

test "lineAround gives the refusal's reason without its time stamp" {
    const trace = "     496 recv type=0x03\n    1204 start: the own save's version 0x10066, this build's 0x10067\n" ++
        "    1204 load: the save is refused, its box shown\n";
    const before = trace[0..std.mem.indexOf(u8, trace, refused_sign).?];
    try std.testing.expectEqualStrings(
        "start: the own save's version 0x10066, this build's 0x10067",
        lineAround(before, std.mem.lastIndexOf(u8, before, refused_reasons[0]).?),
    );
}
