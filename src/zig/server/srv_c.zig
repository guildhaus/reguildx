//! The server's exports for the game, the root of the game's server object (build.zig; docs/zig-server.md, decision
//! 1 (b)): srv_Start and srv_Stop (include/srv.h), with which the network host runs the server as a thread of its
//! own process (main.c), and the one message size table (decision 5): cm_MessageSize and the game speeds
//! (include/cm.h) are frame.zig's, so that the game and the server cannot disagree about a message's size.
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
const frame = @import("frame.zig");
const shell = @import("shell.zig");

comptime {
    // single player's in-process transport, its exports (include/srv.h)
    _ = @import("solo.zig");
}

const gpa = std.heap.page_allocator;

const Running = struct {
    thread: win.HANDLE,
    quit: win.HANDLE,
};

/// the server thread of the last srv_Start; only the game's thread starts and stops it
var running: ?Running = null;

/// include/ver.h: the host's build and game data, which a joining game's must equal
extern fn ver_Get(build: *u64, data: *u64) callconv(.c) void;

/// Starts the server for the game's record hdr. 1: started, 0: not (the game says it has no server).
export fn srv_Start(hdr: *const frame.NetHdr) callconv(.c) c_int {
    srv_Stop();
    const quit = win.CreateEventW(null, 1, 0, null) orelse return 0;
    const options = shell.Options.parse(std.mem.span(win.GetCommandLineA()));
    var build: u64 = 0;
    var data: u64 = 0;
    ver_Get(&build, &data);
    const server = shell.Shell.init(gpa, hdr.*, .{ .build = build, .data = data }, options, quit) catch {
        _ = win.CloseHandle(quit);
        return 0;
    };
    const thread = win.CreateThread(null, 0, serverThread, server, 0, null) orelse {
        server.deinit();
        _ = win.CloseHandle(quit);
        return 0;
    };
    running = .{ .thread = thread, .quit = quit };
    return 1;
}

/// Stops the server and waits until its thread has ended; nothing when none runs.
export fn srv_Stop() callconv(.c) void {
    const r = running orelse return;
    running = null;
    _ = win.SetEvent(r.quit);
    _ = win.WaitForSingleObject(r.thread, win.INFINITE);
    _ = win.CloseHandle(r.thread);
    _ = win.CloseHandle(r.quit);
}

fn serverThread(param: ?*anyopaque) callconv(.winapi) u32 {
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
