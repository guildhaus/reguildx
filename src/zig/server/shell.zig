//! The server's shell (docs/lockstep.md, the server): the sockets (SDL3_net), the clock and the waits (SDL3) and the
//! trace file around the session core (session.zig), on the server thread srv_c.zig starts. One iteration, in the
//! order session.zig's doc gives:
//!
//!   accept     while the core gives a slot (only its lobby does), a waiting connection into it (srv_Accept)
//!   read       each connection's bytes as they come, cut into messages by frame.Framer; a whole message to the
//!              core, the head of a size it refuses too (the core closes the connection for it); an end as a loss
//!   step       the core's iteration at the clock's ms
//!   closes     a flushed one's queue sent first (a refusal, the leaver's own LEAVE), then the socket closed
//!   announce   the core's record broadcast on UDP_PORT (the C server's udp_Announce)
//!   trace      the core's lines to nettrace-server-<pid>.log
//!   send       each queue's messages while the socket takes them, the rest in a later iteration
//!   stop       on the core's end, or on srv_Stop's
//!   sleep      the core's sleep, which srv_Stop cuts short
//!
//! Where it differs from the C's transport (decision 3): a failing connection is a loss of that connection, not the
//! server's end; a listener that cannot open makes srv_Start fail, where the C's server ran on without one. On
//! SDL3_net, the listener takes IPv6 connections too, and the sockets keep the system's buffer sizes and Nagle's
//! algorithm (SDL3_net sets no socket options; the C's set TCP_NODELAY and the buffers).

const std = @import("std");
const win = @import("win.zig");
const sdl = @import("sdl.zig");
const frame = @import("frame.zig");
const session = @import("session.zig");

const Allocator = std.mem.Allocator;
const Msg = frame.Msg;
const NetHdr = frame.NetHdr;
const Session = session.Session;
const Slot = session.Slot;

/// udp_types.h UDP_PORT: where the games look for a server's announcement
pub const udp_port = 12345;
/// udp.c's UDP_BROADCAST: the limited broadcast as the C's udp_Announce sent it, on one interface. SDL3_net's own
/// broadcast goes to every interface (the loopback's too) and as IPv6 multicast, so that a game on this PC would find
/// the server once per interface.
const broadcast_ip = "255.255.255.255";
/// how long a flushed close may wait for its socket to take the queue (a refusal, a LEAVE: one or two messages)
const flush_timeout_ms = 1000;
/// the longest sleep between two looks at srv_Stop's flag: how long srv_Stop may wait for the loop to see it
const stop_check_ms = 20;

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
    pub fn init() Clock {
        return .{};
    }

    pub fn now(_: Clock) u64 {
        return sdl.SDL_GetTicks();
    }
};

/// The sleeps: SDL_DelayNS, a high-resolution waitable timer as the C's Sleep (SDL_Delay, include/sdl3_time.h), in
/// slices of at most stop_check_ms, after each of which srv_Stop's flag is read, so that srv_Stop does not wait out
/// a long sleep (the start's pause). The end is the clock's: the slices add no overshoot of their own.
const Waiter = struct {
    quit: *const std.atomic.Value(bool),

    fn quitting(w: *const Waiter) bool {
        return w.quit.load(.acquire);
    }

    /// Sleeps ms (0: one SDL_DelayNS(0), where the C's Sleep(0) gave up the time slice); false: srv_Stop asked to
    /// stop.
    fn sleep(w: *const Waiter, ms: u32) bool {
        const end = sdl.SDL_GetTicksNS() + @as(u64, ms) * sdl.SDL_NS_PER_MS;
        while (true) {
            sdl.SDL_DelayNS(@min(end -| sdl.SDL_GetTicksNS(), stop_check_ms * sdl.SDL_NS_PER_MS));
            if (w.quitting()) return false;
            if (sdl.SDL_GetTicksNS() >= end) return true;
        }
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
    sock: ?*sdl.NET_StreamSocket = null,
    rx: frame.Framer = .{},
    /// a loss went to the core: nothing more is read or sent until it closes the slot
    lost: bool = false,
};

pub const Error = error{ListenFailed} || Allocator.Error;

pub const Shell = struct {
    gpa: Allocator,
    core: Session,
    clock: Clock,
    waiter: Waiter,
    trace: Trace,
    listener: *sdl.NET_Server,
    /// the announcements' socket and address; without them the server is not announced, as the C's was not when
    /// its socket failed
    announcer: ?*sdl.NET_DatagramSocket,
    broadcast: ?*sdl.NET_Address,
    conns: [session.conn_count + 1]Conn = @splat(.{}),

    /// The C server's srv_Start / srv_Open: the listener on the game's port (decision 4: NETHDR.port), the core,
    /// the announcements' socket. The listener is opened here, on the game's thread, so that srv_Start fails when it
    /// cannot be, and the host's connection, made right after, finds it open. SDL3_net runs (srv_c.zig NET_Init).
    pub fn init(
        gpa: Allocator,
        hdr: NetHdr,
        version: frame.Version,
        options: Options,
        quit: *const std.atomic.Value(bool),
    ) Error!*Shell {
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
        const port: u16 = @bitCast(hdr.port);
        const listener = sdl.NET_CreateServer(null, port, sdl.no_properties) orelse {
            var line: [64]u8 = undefined;
            const text = std.fmt.bufPrint(&line, "fails: cannot listen on port {d}\n", .{port}) catch unreachable;
            trace.write(text, clock.now());
            return error.ListenFailed;
        };
        s.* = .{
            .gpa = gpa,
            .core = core,
            .clock = clock,
            .waiter = .{ .quit = quit },
            .trace = trace,
            .listener = listener,
            .announcer = openAnnouncer(),
            .broadcast = sdl.resolve(broadcast_ip),
        };
        return s;
    }

    /// srv_Shutdown: every connection, the listener and the announcements' socket closed, the trace ended.
    pub fn deinit(s: *Shell) void {
        for (&s.conns) |*c| sdl.NET_DestroyStreamSocket(c.sock);
        sdl.NET_DestroyServer(s.listener);
        sdl.NET_DestroyDatagramSocket(s.announcer);
        sdl.NET_UnrefAddress(s.broadcast);
        s.core.deinit();
        s.trace.close();
        s.gpa.destroy(s);
    }

    /// The server's loop until the core ends or srv_Stop sets its flag.
    pub fn run(s: *Shell) void {
        _ = sdl.SDL_SetCurrentThreadPriority(.high);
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
        if (s.core.out.announce) |h| s.announce(&h);
        s.trace.write(s.core.out.trace.items, now);
        try s.sendAll();
        return s.core.out.stop;
    }

    fn acceptAll(s: *Shell) void {
        while (s.core.acceptSlot()) |slot| {
            var accepted: ?*sdl.NET_StreamSocket = null;
            if (!sdl.NET_AcceptClient(s.listener, &accepted)) return;
            const sock = accepted orelse return;
            std.debug.assert(s.conns[slot].sock == null);
            s.conns[slot] = .{ .sock = sock };
            s.core.connect(slot);
        }
    }

    fn readAll(s: *Shell) Allocator.Error!void {
        for (&s.conns, 0..) |*c, i| {
            const slot: Slot = @intCast(i);
            while (c.sock != null and !c.lost) {
                const into = c.rx.free();
                const n = sdl.NET_ReadFromStreamSocket(c.sock.?, into.ptr, @intCast(into.len));
                if (n < 0) {
                    try s.lose(slot, .ended);
                } else if (n == 0) {
                    break;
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

    /// SDL3_net takes every write and keeps what the socket does not in a buffer of its own; a message is written
    /// only while that is empty, so that the rest waits in the core's queue as it waited for a full socket.
    fn sendAll(s: *Shell) Allocator.Error!void {
        for (&s.conns, 0..) |*c, i| {
            const slot: Slot = @intCast(i);
            while (c.sock != null and !c.lost) {
                const sock = c.sock.?;
                const pending = sdl.NET_GetStreamSocketPendingWrites(sock);
                if (pending > 0) break;
                if (pending == 0) {
                    const m = s.core.nextSend(slot) orelse break;
                    if (write(sock, &m)) continue;
                }
                try s.lose(slot, .failed);
            }
        }
    }

    fn lose(s: *Shell, slot: Slot, why: session.Loss) Allocator.Error!void {
        s.conns[slot].lost = true;
        try s.core.lose(slot, why);
    }

    /// srv_Close; a flushed close sends what is queued first, as far as the socket takes it within
    /// flush_timeout_ms, then reads off what the peer sent, as a close with unread input resets the connection and can
    /// lose what was sent. (The C's shut the sending side first; SDL3_net has no half close.)
    fn close(s: *Shell, slot: Slot, flush: bool) void {
        const c = &s.conns[slot];
        const sock = c.sock orelse return;
        if (flush and !c.lost) {
            while (s.core.nextSend(slot)) |m| if (!write(sock, &m)) break;
            _ = sdl.NET_WaitUntilStreamSocketDrained(sock, flush_timeout_ms);
            var scrap: [Msg.max_len]u8 = undefined;
            while (sdl.NET_ReadFromStreamSocket(sock, &scrap, scrap.len) > 0) {}
        }
        sdl.NET_DestroyStreamSocket(sock);
        c.* = .{};
    }

    /// udp_Announce: the record once to the broadcast address
    fn announce(s: *Shell, hdr: *const NetHdr) void {
        const sock = s.announcer orelse return;
        const to = s.broadcast orelse return;
        const bytes = std.mem.asBytes(hdr);
        _ = sdl.NET_SendDatagram(sock, to, udp_port, bytes, bytes.len);
    }
};

fn write(sock: *sdl.NET_StreamSocket, m: *const Msg) bool {
    const bytes = m.wire();
    return sdl.NET_WriteToStreamSocket(sock, bytes.ptr, @intCast(bytes.len));
}

/// the announcements' datagram socket, on any port of every interface, allowed to broadcast
fn openAnnouncer() ?*sdl.NET_DatagramSocket {
    const props = sdl.SDL_CreateProperties();
    defer sdl.SDL_DestroyProperties(props);
    _ = sdl.SDL_SetBooleanProperty(props, sdl.NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
    return sdl.NET_CreateDatagramSocket(null, 0, props);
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
