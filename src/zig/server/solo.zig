//! The port's in-process transport (docs/zig-server.md, the in-process transport): single player's game talks to a
//! session core of its own (session.zig `initSolo`) as a network game talks to the server, minus the sockets and the
//! server's thread. The game's thread drives it through net.c (include/srv.h): a send goes into the core's inbox, a
//! receive steps it when nothing is queued and takes the next message, a wait steps it until a message comes.
//! So single player runs the network game's path: the order, the turns, the hold, the day end's master role.
//!
//! The trace, with NETTRACE, is nettrace-solo-<pid>.log; the switches are the game's command line's (shell.Options).

const std = @import("std");
const win = @import("win.zig");
const frame = @import("frame.zig");
const session = @import("session.zig");
const shell = @import("shell.zig");

const Msg = frame.Msg;
const gpa = std.heap.page_allocator;

/// the connection: single player's only one, the host's slot
const slot: session.Slot = 0;
/// a waitable timer's due time counts 100 ns, negative for a relative one
const timer_units_per_ms = 10_000;

const Transport = struct {
    core: session.Session,
    clock: shell.Clock,
    trace: shell.Trace,
    timer: ?win.HANDLE,
    /// the core closed the connection or ended: the game's next send or receive finds it lost
    lost: bool = false,

    /// The core's iteration now, and its outputs: the trace, the end of the connection.
    fn step(t: *Transport) void {
        if (t.lost) return;
        const now = t.clock.now();
        t.core.step(now) catch {
            t.trace.write("fails: no memory, shuts down\n", now);
            t.lost = true;
        };
        for (t.core.out.closes.items) |c| if (c.slot == slot) {
            t.lost = true;
        };
        if (t.core.out.stop) t.lost = true;
        t.trace.write(t.core.out.trace.items, now);
        t.core.clearOutput();
    }

    /// Sleeps ms on the high-resolution timer, as the server's loop does (shell.zig Waiter)
    fn sleep(t: *const Transport, ms: u32) void {
        const timer = t.timer orelse return win.Sleep(ms);
        const due: i64 = -@as(i64, ms) * timer_units_per_ms;
        if (win.SetWaitableTimer(timer, &due, 0, null, null, 0) == 0) return win.Sleep(ms);
        _ = win.WaitForSingleObject(timer, win.INFINITE);
    }
};

/// the session of the running single player game; only the game's thread uses it
var current: ?*Transport = null;

/// Opens single player's session and connects the game to it (a session still open is closed first). 1: open, 0: not
/// (no memory).
export fn srv_SoloOpen() callconv(.c) c_int {
    srv_SoloClose();
    const options = shell.Options.parse(std.mem.span(win.GetCommandLineA()));
    const t = gpa.create(Transport) catch return 0;
    const clock = shell.Clock.init();
    var core = session.Session.initSolo(gpa, .{ .timescale = options.timescale, .paced = options.paced }) catch {
        gpa.destroy(t);
        return 0;
    };
    core.game_flags = options.gameFlags();
    const high_res = win.CREATE_WAITABLE_TIMER_HIGH_RESOLUTION;
    t.* = .{
        .core = core,
        .clock = clock,
        .trace = .open(options.trace, clock.now(), "solo"),
        .timer = win.CreateWaitableTimerExW(null, null, high_res, win.TIMER_ALL_ACCESS) orelse
            win.CreateWaitableTimerExW(null, null, 0, win.TIMER_ALL_ACCESS),
    };
    t.trace.write(t.core.out.trace.items, clock.now());
    t.core.clearOutput();
    std.debug.assert(t.core.acceptSlot() == slot);
    t.core.connect(slot);
    current = t;
    return 1;
}

/// Closes single player's session; nothing when none is open.
export fn srv_SoloClose() callconv(.c) void {
    const t = current orelse return;
    current = null;
    t.core.deinit();
    t.trace.close();
    if (t.timer) |h| _ = win.CloseHandle(h);
    gpa.destroy(t);
}

/// The game's message (its wire bytes, `len` of them) into the session. 0: taken, 1: the connection is lost. The
/// core takes it at its next step, with the frame's other sends: a TURN_DONE's next turn comes after the relays of
/// the inputs sent behind it in the same frame, which so run at that turn, as at a network server's next loop.
export fn srv_SoloSend(bytes: [*]const u8, len: c_uint) callconv(.c) c_int {
    const t = current orelse return 1;
    if (t.lost) return 1;
    const n = @min(len, Msg.max_len);
    if (n < Msg.size_head_len) return 1;
    t.core.receive(slot, bytes[0..n]) catch return 1;
    return 0;
}

/// The session's next message to the game into `out` (its wire bytes). 1: one, 0: none, -1: the connection is lost.
export fn srv_SoloRecv(out: [*]u8) callconv(.c) c_int {
    const t = current orelse return -1;
    if (t.core.conns[slot].txq.len == 0) t.step();
    const m = t.core.nextSend(slot) orelse return if (t.lost) -1 else 0;
    @memcpy(out[0..m.size], m.wire());
    return 1;
}

/// Waits up to ms for a message from the session, stepping it meanwhile. 1: one waits (or the connection is lost),
/// 0: none came.
export fn srv_SoloWait(ms: c_uint) callconv(.c) c_int {
    const t = current orelse return 1;
    const end = t.clock.now() + ms;
    while (true) {
        if (t.core.conns[slot].txq.len == 0) t.step();
        if (t.lost or t.core.conns[slot].txq.len != 0) return 1;
        const now = t.clock.now();
        if (now >= end) return 0;
        t.sleep(@intCast(@min(end - now, @max(t.core.out.sleep_ms, 1))));
    }
}
