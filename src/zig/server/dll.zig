//! server.dll in Zig (docs/zig-server.md, decision 1 (a)): the exports the game calls, Init and Exit, with the C's
//! names and ordinals (src/server.def). The game loads the library by game.ini's [Network] Server and calls Init with
//! its network game record (main.c); Init starts the server thread (shell.zig) and returns.
//!
//! Where it differs from the C's (server_main.c Init / Exit):
//! - Exit stops the server in every phase and joins its thread; the C's waited for a flag only its game loop
//!   cleared, and hung in the lobby, the upload and the fan-out.
//! - Init fails (0) when the listener cannot open; the C's started a server without one.
//! - Init stops a server still running from an earlier Init of this process first.
//! - The thread holds a reference on the library and drops it as it ends (FreeLibraryAndExitThread): the game's
//!   FreeLibrary after a cancelled lobby (main.c) does not unload the code under the running thread.
//! - No crash filter: the C's err_Init replaced the game's process-wide one.

const std = @import("std");
const win = @import("win.zig");
const frame = @import("frame.zig");
const shell = @import("shell.zig");

const gpa = std.heap.page_allocator;

const Running = struct {
    thread: win.HANDLE,
    quit: win.HANDLE,
};

/// the server thread of the last Init; only the game's thread calls Init and Exit
var running: ?Running = null;

const Start = struct {
    server: *shell.Shell,
    module: win.HMODULE,
};

/// Starts the server for the game's record hdr. 1: started, 0: not (the game says it has no server).
export fn Init(hdr: *const frame.NetHdr) callconv(.c) c_int {
    Exit();
    const quit = win.CreateEventW(null, 1, 0, null) orelse return 0;
    var module: ?win.HMODULE = null;
    if (win.GetModuleHandleExW(win.GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, @ptrCast(&Init), &module) == 0) {
        _ = win.CloseHandle(quit);
        return 0;
    }
    const options = shell.Options.parse(std.mem.span(win.GetCommandLineA()));
    const server = shell.Shell.init(gpa, hdr.*, options, quit) catch {
        _ = win.FreeLibrary(module.?);
        _ = win.CloseHandle(quit);
        return 0;
    };
    const start = gpa.create(Start) catch {
        server.deinit();
        _ = win.FreeLibrary(module.?);
        _ = win.CloseHandle(quit);
        return 0;
    };
    start.* = .{ .server = server, .module = module.? };
    const thread = win.CreateThread(null, 0, serverThread, start, 0, null) orelse {
        gpa.destroy(start);
        server.deinit();
        _ = win.FreeLibrary(module.?);
        _ = win.CloseHandle(quit);
        return 0;
    };
    running = .{ .thread = thread, .quit = quit };
    return 1;
}

/// Stops the server and waits until its thread has ended; nothing when none runs.
export fn Exit() callconv(.c) void {
    const r = running orelse return;
    running = null;
    _ = win.SetEvent(r.quit);
    _ = win.WaitForSingleObject(r.thread, win.INFINITE);
    _ = win.CloseHandle(r.thread);
    _ = win.CloseHandle(r.quit);
}

fn serverThread(param: ?*anyopaque) callconv(.winapi) u32 {
    const start: *Start = @ptrCast(@alignCast(param.?));
    const module = start.module;
    start.server.run();
    start.server.deinit();
    gpa.destroy(start);
    win.FreeLibraryAndExitThread(module, 0);
}
