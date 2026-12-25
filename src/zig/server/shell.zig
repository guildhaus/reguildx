//! The server's shell (docs/lockstep.md, the server): the sockets, the clock, the waits and the trace file around the
//! session core (session.zig), on the server thread srv_c.zig starts. One iteration, in the order session.zig's doc
//! gives:
//!
//!   accept     while the core gives a slot (only its lobby does), a waiting connection into it (srv_Accept)
//!   read       each connection's bytes as they come, cut into messages by frame.Framer; a whole message to the
//!              core, the head of a size it refuses too (the core closes the connection for it); an end as a loss
//!   step       the core's iteration at the clock's ms
//!   closes     a flushed one's queue sent first (a refusal, the leaver's own LEAVE), then the socket closed
//!   announce   the core's record broadcast on UDP_PORT (the C server's udp_Announce)
//!   trace      the core's lines to nettrace-server-<pid>.log
//!   send       each queue's messages as the socket takes them, a partial send continued in the next iteration
//!   stop       on the core's end, or on srv_Stop's
//!   sleep      the core's sleep, which srv_Stop cuts short
//!
//! Where it differs from the C's transport (decision 3): a failing connection is a loss of that connection, not the
//! server's end; a listener that cannot open makes srv_Start fail, where the C's server ran on without one.

const std = @import("std");
const win = @import("win.zig");
const frame = @import("frame.zig");
const session = @import("session.zig");

const Allocator = std.mem.Allocator;
const Msg = frame.Msg;
const NetHdr = frame.NetHdr;
const Session = session.Session;
const Slot = session.Slot;

/// udp_types.h UDP_PORT: where the games look for a server's announcement
pub const udp_port = 12345;
/// srv_Open's listen backlog
const backlog = 5;
/// srv_Open's buffers of the listener, srv_Accept's of a connection
const listener_buffer = 0x20000;
const conn_buffer = 0x10000;
/// how long a flushed close may wait for its socket to take the queue (a refusal, a LEAVE: one or two messages)
const flush_timeout_ms = 1000;
const ms_per_s = 1000;
/// a waitable timer's due time counts 100 ns, negative for a relative one
const timer_units_per_ms = 10_000;

/// The port's switches on the game's command line, as the C server read them (srv_TimeScale,
/// srv_VTrace): the whole line upper-cased, searched anywhere.
pub const Options = struct {
    /// TIMESCALE=<n>: the clock and the game loop's sleep n times faster (tools/netsim.zig --timescale)
    timescale: u32 = 1,
    /// NETTRACE: the trace file
    trace: bool = false,
    /// UNPACED: the port's LOCKSTEP turn as soon as the games have acknowledged the last one, not after its wall
    /// time (tools/netsim.zig's fast runs)
    paced: bool = true,
    /// TESTSETUP: the test player's setups apply in the game (frame.game_flag.test_setups); the host's word, which
    /// the session hands to every machine
    test_setups: bool = false,

    const max_line = 0x400;

    pub fn parse(cmd_line: []const u8) Options {
        var upper: [max_line]u8 = undefined;
        const line = std.ascii.upperString(&upper, cmd_line[0..@min(cmd_line.len, max_line - 1)]);
        var o: Options = .{
            .trace = std.mem.indexOf(u8, line, "NETTRACE") != null,
            .paced = std.mem.indexOf(u8, line, "UNPACED") == null,
            // the whole line as the game read it (main.c's strstr), not the truncated copy: netsim's lines with their
            // paths can be longer
            .test_setups = std.mem.indexOf(u8, cmd_line, "TESTSETUP") != null,
        };
        const key = "TIMESCALE=";
        if (std.mem.indexOf(u8, line, key)) |at| o.timescale = @max(1, atoi(line[at + key.len ..]));
        return o;
    }

    /// the game's flags (frame.game_flag) of these options
    pub fn gameFlags(o: Options) i32 {
        return if (o.test_setups) frame.game_flag.test_setups else 0;
    }

    /// atoi's leading digits (a sign, then digits; anything else ends them), 0 without any
    fn atoi(s: []const u8) u32 {
        var i: usize = 0;
        if (i < s.len and (s[i] == '+' or s[i] == '-')) {
            if (s[i] == '-') return 0;
            i += 1;
        }
        var n: u32 = 0;
        while (i < s.len and std.ascii.isDigit(s[i])) : (i += 1) n = n *| 10 +| (s[i] - '0');
        return n;
    }
};

/// The C's GetTickCount was SDL_GetTicks (include/sdl3_time.h), the performance counter in ms; so is this one. Its
/// 1 ms resolution matters: at TIMESCALE 10 a minute is 77 ms and the loop sleeps 1 ms, where GetTickCount's own
/// 15.6 ms steps would make the minutes uneven.
pub const Clock = struct {
    freq: u64,

    pub fn init() Clock {
        var f: i64 = 0;
        _ = win.QueryPerformanceFrequency(&f);
        return .{ .freq = @intCast(@max(f, 1)) };
    }

    pub fn now(c: Clock) u64 {
        var t: i64 = 0;
        _ = win.QueryPerformanceCounter(&t);
        const ticks: u64 = @intCast(@max(t, 0));
        return ticks / c.freq * ms_per_s + ticks % c.freq * ms_per_s / c.freq;
    }
};

/// The sleeps: a high-resolution waitable timer as SDL_Delay's (the C's Sleep, include/sdl3_time.h), waited for
/// together with srv_Stop's event, so that srv_Stop does not wait out a sleep.
const Waiter = struct {
    quit: win.HANDLE,
    timer: ?win.HANDLE,

    fn init(quit: win.HANDLE) Waiter {
        const high_res = win.CREATE_WAITABLE_TIMER_HIGH_RESOLUTION;
        const timer = win.CreateWaitableTimerExW(null, null, high_res, win.TIMER_ALL_ACCESS) orelse
            win.CreateWaitableTimerExW(null, null, 0, win.TIMER_ALL_ACCESS);
        return .{ .quit = quit, .timer = timer };
    }

    fn deinit(w: *Waiter) void {
        if (w.timer) |t| _ = win.CloseHandle(t);
    }

    fn quitting(w: *const Waiter) bool {
        return win.WaitForSingleObject(w.quit, 0) == win.WAIT_OBJECT_0;
    }

    /// Sleeps ms (0: gives up the time slice, as Sleep(0)); false: srv_Stop asked to stop.
    fn sleep(w: *const Waiter, ms: u32) bool {
        if (ms == 0) {
            win.Sleep(0);
            return !w.quitting();
        }
        const t = w.timer orelse return win.WaitForSingleObject(w.quit, ms) != win.WAIT_OBJECT_0;
        const due: i64 = -@as(i64, ms) * timer_units_per_ms;
        if (win.SetWaitableTimer(t, &due, 0, null, null, 0) == 0)
            return win.WaitForSingleObject(w.quit, ms) != win.WAIT_OBJECT_0;
        const handles = [_]win.HANDLE{ w.quit, t };
        return win.WaitForMultipleObjects(handles.len, &handles, 0, win.INFINITE) != win.WAIT_OBJECT_0;
    }
};

/// nettrace-<kind>-<pid>.log (kind "server", single player's "solo"): each line after the ms since the first one,
/// "%8lu " as srv_VTrace wrote it
pub const Trace = struct {
    file: ?win.HANDLE = null,
    start: u64 = 0,

    pub fn open(on: bool, now: u64, kind: []const u8) Trace {
        if (!on) return .{};
        var name: [64]u8 = undefined;
        const pid = win.GetCurrentProcessId();
        const path = std.fmt.bufPrintSentinel(&name, "nettrace-{s}-{d}.log", .{ kind, pid }, 0) catch return .{};
        const h = win.CreateFileA(
            path,
            win.GENERIC_WRITE,
            win.FILE_SHARE_READ,
            null,
            win.CREATE_ALWAYS,
            win.FILE_ATTRIBUTE_NORMAL,
            null,
        );
        if (h == win.INVALID_HANDLE_VALUE) return .{};
        return .{ .file = h, .start = now };
    }

    pub fn close(t: *Trace) void {
        if (t.file) |h| _ = win.CloseHandle(h);
        t.file = null;
    }

    /// The core's lines, each ending in '\n'; written with "\r\n" as the C's text-mode file had them.
    pub fn write(t: *Trace, text: []const u8, now: u64) void {
        const h = t.file orelse return;
        var lines = std.mem.splitScalar(u8, text, '\n');
        while (lines.next()) |line| {
            if (line.len == 0 and lines.peek() == null) break;
            var prefix: [32]u8 = undefined;
            const p = std.fmt.bufPrint(&prefix, "{d:>8} ", .{@as(u32, @truncate(now -% t.start))}) catch unreachable;
            writeAll(h, p);
            writeAll(h, line);
            writeAll(h, "\r\n");
        }
    }

    fn writeAll(h: win.HANDLE, bytes: []const u8) void {
        var written: u32 = 0;
        _ = win.WriteFile(h, bytes.ptr, @intCast(bytes.len), &written, null);
    }
};

const Conn = struct {
    sock: win.SOCKET = win.INVALID_SOCKET,
    rx: frame.Framer = .{},
    tx: Msg = .zero,
    /// bytes of tx sent; tx_size 0: none in flight
    tx_sent: u16 = 0,
    tx_size: u16 = 0,
    /// a loss went to the core: nothing more is read or sent until it closes the slot
    lost: bool = false,
};

pub const Error = error{ WinsockFailed, ListenFailed } || Allocator.Error;

pub const Shell = struct {
    gpa: Allocator,
    core: Session,
    clock: Clock,
    waiter: Waiter,
    trace: Trace,
    listener: win.SOCKET,
    conns: [session.conn_count + 1]Conn = @splat(.{}),

    /// The C server's srv_Start / srv_Open: Winsock, the listener on the game's port (decision 4: NETHDR.port), the
    /// core. The listener is opened here, on the game's thread, so that srv_Start fails when it cannot be, and the
    /// host's connection, made right after, finds it open.
    pub fn init(gpa: Allocator, hdr: NetHdr, version: frame.Version, options: Options, quit: win.HANDLE) Error!*Shell {
        const s = try gpa.create(Shell);
        errdefer gpa.destroy(s);
        const clock = Clock.init();
        var trace = Trace.open(options.trace, clock.now(), "server");
        errdefer trace.close();
        var core = try Session.init(gpa, hdr, .{
            .timescale = options.timescale,
            .paced = options.paced,
        });
        errdefer core.deinit();
        core.version = version;
        core.game_flags = options.gameFlags();
        trace.write(core.out.trace.items, clock.now());
        core.clearOutput();
        var wsa: win.WSADATA = undefined;
        if (win.WSAStartup(win.winsock_version, &wsa) != 0) {
            trace.write("fails: Winsock does not start\n", clock.now());
            return error.WinsockFailed;
        }
        errdefer _ = win.WSACleanup();
        const port: u16 = @bitCast(hdr.port);
        const listener = openListener(port) orelse {
            var line: [64]u8 = undefined;
            const text = std.fmt.bufPrint(&line, "fails: cannot listen on port {d}\n", .{port}) catch unreachable;
            trace.write(text, clock.now());
            return error.ListenFailed;
        };
        s.* = .{
            .gpa = gpa,
            .core = core,
            .clock = clock,
            .waiter = .init(quit),
            .trace = trace,
            .listener = listener,
        };
        return s;
    }

    /// srv_Shutdown: every connection and the listener closed, Winsock and the trace ended.
    pub fn deinit(s: *Shell) void {
        for (&s.conns) |*c| if (c.sock != win.INVALID_SOCKET) {
            _ = win.shutdown(c.sock, win.SD_BOTH);
            _ = win.closesocket(c.sock);
        };
        _ = win.shutdown(s.listener, win.SD_BOTH);
        _ = win.closesocket(s.listener);
        _ = win.WSACleanup();
        s.core.deinit();
        s.waiter.deinit();
        s.trace.close();
        s.gpa.destroy(s);
    }

    /// The server's loop until the core ends or srv_Stop's event is set.
    pub fn run(s: *Shell) void {
        _ = win.SetThreadPriority(win.GetCurrentThread(), win.THREAD_PRIORITY_HIGHEST);
        while (!s.waiter.quitting()) {
            const stop = s.iteration() catch blk: {
                s.trace.write("fails: no memory, shuts down\n", s.clock.now());
                break :blk true;
            };
            if (stop) break;
            const sleep_ms = s.core.out.sleep_ms;
            s.core.clearOutput();
            if (!s.waiter.sleep(sleep_ms)) break;
        }
    }

    /// One iteration; true: the core ended.
    fn iteration(s: *Shell) Allocator.Error!bool {
        s.acceptAll();
        try s.readAll();
        const now = s.clock.now();
        try s.core.step(now);
        for (s.core.out.closes.items) |c| s.close(c.slot, c.flush);
        if (s.core.out.announce) |h| announce(&h);
        s.trace.write(s.core.out.trace.items, now);
        try s.sendAll();
        return s.core.out.stop;
    }

    fn acceptAll(s: *Shell) void {
        while (s.core.acceptSlot()) |slot| {
            const sock = win.accept(s.listener, null, null);
            if (sock == win.INVALID_SOCKET) return;
            setInt(sock, win.SOL_SOCKET, win.SO_RCVBUF, conn_buffer);
            setInt(sock, win.SOL_SOCKET, win.SO_SNDBUF, conn_buffer);
            // the messages are small and relayed one by one: Nagle's algorithm held each back until the one
            // before was acknowledged
            setInt(sock, win.IPPROTO_TCP, win.TCP_NODELAY, 1);
            // an accepted socket takes the listener's mode; set again, the reads and sends rely on it
            var nonblocking: c_ulong = 1;
            _ = win.ioctlsocket(sock, win.FIONBIO, &nonblocking);
            std.debug.assert(s.conns[slot].sock == win.INVALID_SOCKET);
            s.conns[slot] = .{ .sock = sock };
            s.core.connect(slot);
        }
    }

    fn readAll(s: *Shell) Allocator.Error!void {
        for (&s.conns, 0..) |*c, i| {
            const slot: Slot = @intCast(i);
            while (c.sock != win.INVALID_SOCKET and !c.lost) {
                const into = c.rx.free();
                const n = win.recv(c.sock, into.ptr, @intCast(into.len), 0);
                if (n == 0) {
                    try s.lose(slot, .peer_closed);
                } else if (n < 0) {
                    if (win.WSAGetLastError() == win.WSAEWOULDBLOCK) break;
                    try s.lose(slot, .failed);
                } else switch (c.rx.received(@intCast(n))) {
                    .partial => {},
                    .whole => |m| try s.core.receive(slot, m),
                    .refused => |head| {
                        try s.core.receive(slot, head);
                        c.lost = true;
                    },
                }
            }
        }
    }

    fn sendAll(s: *Shell) Allocator.Error!void {
        for (&s.conns, 0..) |*c, i| {
            const slot: Slot = @intCast(i);
            while (c.sock != win.INVALID_SOCKET and !c.lost) {
                if (c.tx_size == 0) {
                    c.tx = s.core.nextSend(slot) orelse break;
                    c.tx_size = c.tx.size;
                    c.tx_sent = 0;
                }
                const rest = c.tx.bytes()[c.tx_sent..c.tx_size];
                const n = win.send(c.sock, rest.ptr, @intCast(rest.len), 0);
                if (n <= 0) {
                    if (n < 0 and win.WSAGetLastError() == win.WSAEWOULDBLOCK) break;
                    try s.lose(slot, .failed);
                    break;
                }
                c.tx_sent += @intCast(n);
                if (c.tx_sent == c.tx_size) c.tx_size = 0;
            }
        }
    }

    fn lose(s: *Shell, slot: Slot, why: session.Loss) Allocator.Error!void {
        s.conns[slot].lost = true;
        try s.core.lose(slot, why);
    }

    /// srv_Close; a flushed close sends what is queued first, as far as the socket takes it within
    /// flush_timeout_ms, then lets the peer read it: the connection is shut for sending and what it sent is read
    /// off, as a close with unread input resets it and can lose what was sent.
    fn close(s: *Shell, slot: Slot, flush: bool) void {
        const c = &s.conns[slot];
        if (c.sock == win.INVALID_SOCKET) return;
        if (flush and !c.lost) {
            const deadline = s.clock.now() + flush_timeout_ms;
            flushing: while (true) {
                if (c.tx_size == 0) {
                    c.tx = s.core.nextSend(slot) orelse break;
                    c.tx_size = c.tx.size;
                    c.tx_sent = 0;
                }
                const rest = c.tx.bytes()[c.tx_sent..c.tx_size];
                const n = win.send(c.sock, rest.ptr, @intCast(rest.len), 0);
                if (n <= 0) {
                    if (n == 0 or win.WSAGetLastError() != win.WSAEWOULDBLOCK) break :flushing;
                    if (s.clock.now() > deadline) break :flushing;
                    win.Sleep(1);
                    continue;
                }
                c.tx_sent += @intCast(n);
                if (c.tx_sent == c.tx_size) c.tx_size = 0;
            }
            _ = win.shutdown(c.sock, win.SD_SEND);
            var scrap: [Msg.max_len]u8 = undefined;
            while (win.recv(c.sock, &scrap, scrap.len, 0) > 0) {}
        } else {
            _ = win.shutdown(c.sock, win.SD_BOTH);
        }
        _ = win.closesocket(c.sock);
        c.* = .{};
    }
};

/// srv_Open: the non-blocking TCP listener on port, null when it cannot be opened
fn openListener(port: u16) ?win.SOCKET {
    const sock = win.socket(win.AF_INET, win.SOCK_STREAM, win.IPPROTO_TCP);
    if (sock == win.INVALID_SOCKET) return null;
    var nonblocking: c_ulong = 1;
    const addr = win.sockaddr_in.of(win.INADDR_ANY, port);
    if (!setIntOk(sock, win.SOL_SOCKET, win.SO_REUSEADDR, 1) or
        !setIntOk(sock, win.SOL_SOCKET, win.SO_DONTLINGER, 1) or
        !setIntOk(sock, win.SOL_SOCKET, win.SO_RCVBUF, listener_buffer) or
        !setIntOk(sock, win.SOL_SOCKET, win.SO_SNDBUF, listener_buffer) or
        win.ioctlsocket(sock, win.FIONBIO, &nonblocking) == win.SOCKET_ERROR or
        win.bind(sock, &addr, @sizeOf(win.sockaddr_in)) == win.SOCKET_ERROR or
        win.listen(sock, backlog) == win.SOCKET_ERROR)
    {
        _ = win.shutdown(sock, win.SD_BOTH);
        _ = win.closesocket(sock);
        return null;
    }
    return sock;
}

/// udp_Announce: the record once to the broadcast address, from a datagram socket of its own
fn announce(hdr: *const NetHdr) void {
    const sock = win.socket(win.AF_INET, win.SOCK_DGRAM, 0);
    if (sock == win.INVALID_SOCKET) return;
    defer _ = win.closesocket(sock);
    setInt(sock, win.SOL_SOCKET, win.SO_BROADCAST, 1);
    const local = win.sockaddr_in.of(win.INADDR_ANY, 0);
    _ = win.bind(sock, &local, @sizeOf(win.sockaddr_in));
    const to = win.sockaddr_in.of(win.INADDR_BROADCAST, udp_port);
    const bytes = std.mem.asBytes(hdr);
    _ = win.sendto(sock, bytes, bytes.len, 0, &to, @sizeOf(win.sockaddr_in));
}

fn setIntOk(sock: win.SOCKET, level: c_int, name: c_int, value: c_int) bool {
    return win.setsockopt(sock, level, name, &value, @sizeOf(c_int)) != win.SOCKET_ERROR;
}

fn setInt(sock: win.SOCKET, level: c_int, name: c_int, value: c_int) void {
    _ = setIntOk(sock, level, name, value);
}

const testing = std.testing;

test "the options: TIMESCALE=, NETTRACE and UNPACED anywhere on the line, in any case, as the C read them" {
    try testing.expectEqual(Options{}, Options.parse("reguildx.exe DIRECTWINDOW"));
    const both = Options.parse("x.exe nettrace timescale=10 NODRAW=3");
    try testing.expectEqual(Options{ .timescale = 10, .trace = true }, both);
    try testing.expectEqual(Options{ .timescale = 1 }, Options.parse("x.exe TIMESCALE=0"));
    try testing.expectEqual(Options{ .timescale = 1 }, Options.parse("x.exe TIMESCALE=-4"));
    try testing.expectEqual(Options{ .timescale = 25 }, Options.parse("x.exe TIMESCALE=25x"));
    try testing.expectEqual(Options{ .trace = true }, Options.parse("x.exe NETTRACEFILE"));
    try testing.expectEqual(Options{ .timescale = 20 }, Options.parse("x.exe lockstep TIMESCALE=20"));
    try testing.expectEqual(Options{ .timescale = 20, .paced = false }, Options.parse("x.exe UNPACED TIMESCALE=20"));
}

test "the options: TESTSETUP as the game read it, the game's flag" {
    try testing.expectEqual(0, Options.parse("x.exe").gameFlags());
    // past the copy the other options are read from
    const path: [Options.max_line]u8 = @splat('p');
    const long = "x.exe INI=" ++ path ++ " TESTSETUP";
    const o = Options.parse(long);
    try testing.expect(o.test_setups);
    try testing.expectEqual(frame.game_flag.test_setups, o.gameFlags());
    try testing.expect(!Options.parse("x.exe testsetup").test_setups);
}
