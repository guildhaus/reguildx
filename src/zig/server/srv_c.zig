//! The server's exports for the game, the root of the game's server object (build.zig; docs/network.md, the
//! server): srv_Start and srv_Stop (include/srv.h), with which the network host runs the server as a thread of its
//! own process (main.c), the game's end of the game stream (client.zig, include/lnk.h), and the one message size
//! table: cm_MessageSize and the game speeds (include/cm.h) are frame.zig's, so that the game and the server cannot
//! disagree about a message's size.
//!
//! Where it differs from the original's server.dll (its Init / Exit, which the game loaded by LoadLibraryA from
//! game.ini's [Network] Server):
//! - The server is linked in: no library, no FreeLibrary under the running thread, no crash filter of its own (the
//!   C's err_Init replaced the game's process-wide one).
//! - srv_Stop stops the server in every phase and joins its thread; the C's Exit waited for a flag only its game
//!   loop cleared, and hung in the lobby, the upload and the fan-out.
//! - srv_Start opens the listener before it returns, and fails (0) when it cannot; the C's thread opened it later
//!   (the game slept 2.5 s for it) and ran on without one.
//! - srv_Start stops a server still running from an earlier start first.

const std = @import("std");
const win = @import("win.zig");
const sdl = @import("sdl.zig");
const frame = @import("frame.zig");
const shell = @import("shell.zig");
const portmap = @import("portmap.zig");
const upnp = @import("upnp.zig");

/// A panic ends in the game's crash record (include/crash.h crash_Panic): the default ends with exit code 3 and
/// leaves none.
pub const panic = if (@import("builtin").is_test)
    std.debug.FullPanic(std.debug.defaultPanic)
else
    std.debug.FullPanic(crashPanic);

fn crashPanic(msg: []const u8, _: ?usize) noreturn {
    crash_Panic(msg.ptr, @intCast(@min(msg.len, 0xffff)));
    unreachable;
}
extern fn crash_Panic(msg: [*]const u8, len: c_uint) callconv(.c) noreturn;

comptime {
    // single player's in-process transport, its exports (include/srv.h)
    _ = @import("solo.zig");
    // the game's end of the game stream, its exports (include/lnk.h)
    _ = @import("client.zig");
}

const gpa = std.heap.page_allocator;

/// the server thread of the last srv_Start; only the game's thread starts and stops it
var running: ?*sdl.SDL_Thread = null;
/// srv_Stop's word to the running server (shell.zig Waiter)
var quit: std.atomic.Value(bool) = .init(false);
/// the running server's network overview (shell.zig Overview); its lock lives from srv_Start to srv_Stop
var overview: ?shell.SharedOverview = null;

/// include/ver.h: the host's build and game data, which a joining game's must equal
extern fn ver_Get(build: *u64, data: *u64) callconv(.c) void;

/// Starts the server for the game's record hdr, and with forward nonzero and without NOUPNP the router's forwarding
/// of its port (upnp.zig). lookahead_ms: the turns in flight in ms (frame.lookahead_default_ms), negative for the
/// default; LOOKAHEAD= on the command line goes before it. exact nonzero: the game's flag
/// frame.game_flag.exact_positions, as EXACTPOS sets it. 1: started, 0: not (the game says it has no server).
/// SDL3_net is started here and ended by srv_Stop, both on the game's thread, as net.c and udp.c start and end it:
/// its count of starts does not keep an end on one thread from racing a start on another.
export fn srv_Start(hdr: *const frame.NetHdr, forward: c_int, lookahead_ms: c_int, exact: c_int) callconv(.c) c_int {
    srv_Stop();
    if (!sdl.NET_Init()) return 0;
    quit.store(false, .release);
    var options = shell.Options.parse(std.mem.span(win.GetCommandLineA()));
    if (options.lookahead_ms == null and lookahead_ms >= 0) options.lookahead_ms = @intCast(lookahead_ms);
    if (exact != 0) options.exact_positions = true;
    var build: u64 = 0;
    var data: u64 = 0;
    ver_Get(&build, &data);
    const server = shell.Shell.init(gpa, hdr.*, .{ .build = build, .data = data }, options, &quit) catch {
        sdl.NET_Quit();
        return 0;
    };
    if (sdl.SDL_CreateMutex()) |lock| {
        overview = .{ .lock = lock };
        server.overview = &overview.?;
    }
    running = sdl.SDL_CreateThreadRuntime(serverThread, "server", server, null, null) orelse {
        server.deinit();
        dropOverview();
        sdl.NET_Quit();
        return 0;
    };
    if (forward != 0 and options.upnp) _ = upnp.start(@bitCast(hdr.port));
    return 1;
}

/// Stops the server and waits until its thread has ended; nothing when none runs.
export fn srv_Stop() callconv(.c) void {
    const thread = running orelse return;
    running = null;
    quit.store(true, .release);
    sdl.SDL_WaitThread(thread, null);
    dropOverview();
    upnp.stop();
    logPortMap();
    upnp.release();
    sdl.NET_Quit();
}

fn dropOverview() void {
    if (overview) |o| sdl.SDL_DestroyMutex(o.lock);
    overview = null;
}

/// The host's network overview into out (include/netstats.h). 1: a server runs in this process, 0: none (out
/// unchanged).
export fn srv_Overview(out: *shell.Overview) callconv(.c) c_int {
    if (overview == null) return 0;
    const o = &overview.?;
    sdl.SDL_LockMutex(o.lock);
    defer sdl.SDL_UnlockMutex(o.lock);
    out.* = o.data;
    return 1;
}

/// include/srv.h SRVPORTMAP
const PortMap = extern struct {
    state: portmap.State,
    port: c_int,
    err: c_int,
    ip: [portmap.ip_max]u8,
};

/// The forwarding's status into out (state off when none runs); its change count. Writes the forwarding's log lines
/// that came since into the game's logs.
export fn srv_PortMap(out: *PortMap) callconv(.c) c_uint {
    logPortMap();
    var s: portmap.Status = .{};
    const n = upnp.read(&s);
    out.* = .{ .state = s.state, .port = s.external_port, .err = s.err, .ip = s.external_ip };
    return n;
}

/// include/netsum.h and err.h: the network trace, and net.c's error log channel
extern fn netsum_Trace(fmt: [*:0]const u8, ...) callconv(.c) void;
extern fn err_Log(file: [*:0]const u8, line: c_int, text: [*:0]const u8, channel: c_int) callconv(.c) void;
const err_channel_net = 1;

/// on the game's thread only: neither log may be written from two threads
fn logPortMap() void {
    var line: [upnp.line_max]u8 = undefined;
    while (upnp.takeLine(&line)) {
        const text: [*:0]const u8 = @ptrCast(&line);
        netsum_Trace("%s", text);
        err_Log(@src().file, @intCast(@src().line), text, err_channel_net);
    }
}

fn serverThread(param: ?*anyopaque) callconv(.c) c_int {
    const server: *shell.Shell = @ptrCast(@alignCast(param.?));
    server.run();
    server.deinit();
    return 0;
}

/// 0x4c3180, the size of the game message m by its type (frame.messageSize). The port's: a field list whose
/// records run past the record is the whole record, where the C walked on through the memory behind it; the server
/// refuses either (its walk stops at the size sent).
export fn cm_MessageSize(m: *const frame.Msg) callconv(.c) c_int {
    return @intCast(frame.messageSize(m, frame.Msg.max_len) orelse frame.Msg.max_len);
}

/// 0x5edc10, the ms of a game minute at each CMSYS_SPEED level. The original's table ends in a 0 nothing reads
/// (cm_ExSysMessage takes the level up to the last one).
export const cm_SpeedTicks: [frame.speed_ticks.len]c_int = blk: {
    var t: [frame.speed_ticks.len]c_int = undefined;
    for (frame.speed_ticks, &t) |s, *c| c.* = @intCast(s);
    break :blk t;
};

/// 0x60bd80, the ms of a game minute at the current level. The game only writes it: the server's clock reads its own.
export var cm_SpeedTick: c_int = frame.speed_ticks[frame.speed_default];
