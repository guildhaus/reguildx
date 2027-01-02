//! The server's shell (docs/network.md, the server): the game stream's datagram socket and its links (link.zig),
//! the clock and the waits (SDL3) and the trace file around the session core (session.zig), on the server thread
//! srv_c.zig starts. One iteration, in the order session.zig's doc gives:
//!
//!   pump       the datagrams that came, each to its connection's link; a connect from a new peer into the slot the
//!              core gives (only its lobby does, srv_Accept), unanswered while it gives none
//!   read       each link's bytes, cut into messages by frame.Framer; a whole message to the core, the head of a size
//!              it refuses too (the core closes the connection for it); the peer's close or silence as a loss
//!   step       the core's iteration at the clock's ms
//!   closes     a flushed one's queue into its link, which goes on until the peer has it all, then a close packet
//!   announce   the core's record broadcast on UDP_PORT (the C server's udp_Announce), and kept as the answer to a
//!              query on the game port (a join by address)
//!   trace      the core's lines to nettrace-server-<pid>.log
//!   send       each queue's messages while the link has room, the rest in a later iteration; the links' packets
//!   stop       on the core's end, or on srv_Stop's
//!   sleep      the core's sleep, which srv_Stop cuts short; the pump runs on through it, so that the links answer
//!              and resend while the core waits
//!
//! Where it differs from the C's transport (decision 3): a failing connection is a loss of that connection, not the
//! server's end; a socket that cannot open makes srv_Start fail, where the C's server ran on without one. The stream
//! is a link over UDP on the game's port (the C's was TCP), IPv4 and IPv6.
//!
//! netsim's network (NETLOSS=, NETLATENCY=, NETSPREAD=, NETRATE=, `Impair`) loses and delays the datagrams the server
//! sends and receives, so every game's link sees it both ways.

const std = @import("std");
const win = @import("win.zig");
const sdl = @import("sdl.zig");
const frame = @import("frame.zig");
const session = @import("session.zig");
const link = @import("link.zig");

const Allocator = std.mem.Allocator;
const Msg = frame.Msg;
const NetHdr = frame.NetHdr;
const Session = session.Session;
const Slot = session.Slot;

comptime {
    // a link's buffer, filled from its queue each iteration, never waits on the fan-out's queue for blocks
    std.debug.assert(session.fanout_ahead * Msg.max_len >= link.capacity);
}

/// udp_types.h UDP_PORT: where the games look for a server's announcement
pub const udp_port = 12345;
/// udp.c's UDP_BROADCAST: the limited broadcast as the C's udp_Announce sent it, on one interface. SDL3_net's own
/// broadcast goes to every interface (the loopback's too) and as IPv6 multicast, so that a game on this PC would find
/// the server once per interface.
const broadcast_ip = "255.255.255.255";
/// how long a flushed close may wait for its peer to acknowledge the queue (a refusal, a LEAVE: one or two messages)
pub const flush_timeout_ms = 1000;
/// the longest sleep between two pumps of the links, and between two looks at srv_Stop's flag
pub const pump_ms = 1;

/// The port's switches on the game's command line, as the C server read them (srv_TimeScale,
/// srv_VTrace): the whole line upper-cased, searched anywhere.
pub const Options = struct {
    /// TIMESCALE=<n>: the clock and the game loop's sleep n times faster (tools/netsim.zig --timescale)
    timescale: u32 = 1,
    /// NETTRACE: the trace file
    trace: bool = false,
    /// UNPACED: the port's LOCKSTEP turn as soon as the games' TURN_DONEs allow, not after its wall time
    /// (tools/netsim.zig's fast runs)
    paced: bool = true,
    /// TESTSETUP: the test player's setups apply in the game (frame.game_flag.test_setups); the host's word, which
    /// the session hands to every machine
    test_setups: bool = false,
    /// EXACTPOS: netsum hashes the positions by their bits (frame.game_flag.exact_positions), the host's word too
    exact_positions: bool = false,
    /// netsim's network: NETLOSS=<percent>, NETLATENCY=<ms>, NETSPREAD=<ms>, NETRATE=<KB/s>
    impair: Impair = .{},
    /// not NOUPNP: the router is asked to forward the game port (upnp.zig); netsim's games leave the router alone
    upnp: bool = true,
    /// LOOPBACK: every socket on 127.0.0.1 instead of every interface, the announcements to it too: the players on
    /// this PC alone (tools/netsim.zig), without Windows' firewall asking for each new build
    loopback: bool = false,
    /// LOOKAHEAD=<ms>: the turns in flight (frame.lookahead_default_ms), before game.INI's [Network] Lookahead
    /// (srv_Start)
    lookahead_ms: ?u32 = null,

    const max_line = 0x400;

    pub fn parse(cmd_line: []const u8) Options {
        var upper: [max_line]u8 = undefined;
        const line = std.ascii.upperString(&upper, cmd_line[0..@min(cmd_line.len, max_line - 1)]);
        var o: Options = .{
            .trace = std.mem.indexOf(u8, line, "NETTRACE") != null,
            .paced = std.mem.indexOf(u8, line, "UNPACED") == null,
            .upnp = std.mem.indexOf(u8, line, "NOUPNP") == null,
            .loopback = std.mem.indexOf(u8, line, "LOOPBACK") != null,
            // the whole line as the game read it (main.c's strstr), not the truncated copy: netsim's lines with their
            // paths can be longer
            .test_setups = std.mem.indexOf(u8, cmd_line, "TESTSETUP") != null,
            .exact_positions = std.mem.indexOf(u8, cmd_line, "EXACTPOS") != null,
        };
        if (number(line, "TIMESCALE=")) |n| o.timescale = @max(1, n);
        if (number(line, "NETLOSS=")) |n| o.impair.loss_pct = @min(n, Impair.all);
        if (number(line, "NETLATENCY=")) |n| o.impair.latency_ms = n;
        if (number(line, "NETSPREAD=")) |n| o.impair.spread_ms = n;
        if (number(line, "NETRATE=")) |n| o.impair.rate_kbs = n;
        o.lookahead_ms = number(line, "LOOKAHEAD=");
        return o;
    }

    fn number(line: []const u8, comptime key: []const u8) ?u32 {
        const at = std.mem.indexOf(u8, line, key) orelse return null;
        return atoi(line[at + key.len ..]);
    }

    /// the game's flags (frame.game_flag) of these options
    pub fn gameFlags(o: Options) i32 {
        const setups = if (o.test_setups) frame.game_flag.test_setups else 0;
        return setups | if (o.exact_positions) frame.game_flag.exact_positions else 0;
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

/// the game's (main.c): a relative name in the folder of its records and logs
extern fn main_OwnFile(out: [*]u8, size: c_int, name: [*:0]const u8) void;

/// nettrace-<kind>-<pid>.log (kind "server", single player's "solo") in the game's folder of its records and logs:
/// each line after the ms since the first one, "%8lu " as srv_VTrace wrote it
pub const Trace = struct {
    file: ?win.HANDLE = null,
    start: u64 = 0,

    pub fn open(on: bool, now: u64, kind: []const u8) Trace {
        if (!on) return .{};
        var name: [64]u8 = undefined;
        const pid = win.GetCurrentProcessId();
        const file = std.fmt.bufPrintSentinel(&name, "nettrace-{s}-{d}.log", .{ kind, pid }, 0) catch return .{};
        var path: [260:0]u8 = undefined;
        main_OwnFile(&path, path.len, file);
        const h = win.CreateFileA(
            &path,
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

/// netsim's network between the server and the games: each datagram the server sends or receives is lost by
/// loss_pct, else delayed by latency_ms and up to spread_ms more, drawn per datagram, so that later ones can pass it.
/// With a rate, each way is a path of rate_kbs (a home line's upload): a datagram waits behind those still going, and
/// one that would wait more than queue_ms is lost, as a router's full queue drops it.
pub const Impair = struct {
    loss_pct: u32 = 0,
    latency_ms: u32 = 0,
    spread_ms: u32 = 0,
    /// KB (1000 bytes) a second each way, 0: no limit
    rate_kbs: u32 = 0,

    pub const all = 100;
    pub const queue_ms = 100;

    pub fn on(i: Impair) bool {
        return i.loss_pct > 0 or i.latency_ms > 0 or i.spread_ms > 0 or i.rate_kbs > 0;
    }

    /// a datagram's fate: null lost, else its delay in ms. `busy_us` is when its way's path is done with the
    /// datagrams before it (in µs of the clock); this one's bytes go after them.
    pub fn fate(i: Impair, r: std.Random, len: usize, now: u64, busy_us: *u64) ?u32 {
        if (r.uintLessThan(u32, all) < i.loss_pct) return null;
        var queued_ms: u32 = 0;
        if (i.rate_kbs > 0) {
            const now_us = now * std.time.us_per_ms;
            const at = @max(busy_us.*, now_us);
            if (at - now_us > queue_ms * std.time.us_per_ms) return null;
            busy_us.* = at + len * std.time.us_per_ms / i.rate_kbs;
            queued_ms = @intCast(std.math.divCeil(u64, busy_us.* - now_us, std.time.us_per_ms) catch unreachable);
        }
        return i.latency_ms + queued_ms + if (i.spread_ms > 0) r.uintAtMost(u32, i.spread_ms) else 0;
    }
};

/// netsim's network draws from a fixed seed, so that a run's losses follow the same pattern
const impair_seed = 0x4e45544c;

const Peer = struct {
    addr: *sdl.NET_Address,
    port: u16,

    fn is(p: Peer, addr: *const sdl.NET_Address, port: u16) bool {
        return p.port == port and sdl.NET_CompareAddresses(p.addr, addr) == 0;
    }
};

const Conn = struct {
    /// null: the slot is free
    peer: ?Peer = null,
    link: link.Link = undefined,
    rx: frame.Framer = .{},
    /// a loss went to the core: nothing more is read or sent until it closes the slot
    lost: bool = false,
};

/// A flushed close: its link goes on until the peer has acknowledged everything, or flush_timeout_ms has passed.
const Closing = struct {
    peer: ?Peer = null,
    link: link.Link = undefined,
    until: u64 = 0,
};

/// A datagram netsim's network holds back: inbound from or outbound to peer.
const Delayed = struct {
    due: u64,
    inbound: bool,
    peer: Peer,
    len: u16,
    bytes: [link.packet_max]u8,
};

pub const Error = error{ListenFailed} || Allocator.Error;

/// The host's network overview (include/srv.h SRVOVERVIEW, include/netstats.h): what the server knows of every
/// game's link and of the desync check, which the host's game shows. Presentation only: nothing of it goes back into
/// the session.
pub const Overview = extern struct {
    players: [session.conn_count]Player = @splat(.{}),
    /// the latest minute whose hashes the session judged (judged 1), and whether they differ from apart_since on
    judged: i32 = 0,
    year: i32 = 0,
    hour: i32 = 0,
    min: i32 = 0,
    apart: i32 = 0,

    pub const Player = extern struct {
        /// the game's player index (session.zig Conn.index), -1: no player's slot
        index: i32 = -1,
        host: i32 = 0,
        /// its connection is lost or closed
        lost: i32 = 0,
        name: [16]u8 = @splat(0),
        link: link.Stats = std.mem.zeroes(link.Stats),
    };
};

/// The server thread's copy of the overview every overview_ms, which the game's thread reads (srv_c.zig srv_Overview)
pub const SharedOverview = struct {
    lock: *sdl.SDL_Mutex,
    data: Overview = .{},
};
const overview_ms = 250;

pub const Shell = struct {
    gpa: Allocator,
    core: Session,
    clock: Clock,
    quit: *const std.atomic.Value(bool),
    trace: Trace,
    /// the game stream's socket on the game's port: every connection's packets
    sock: *sdl.NET_DatagramSocket,
    /// the announcements' socket and address; without them the server is not announced, as the C's was not when
    /// its socket failed
    announcer: ?*sdl.NET_DatagramSocket,
    broadcast: ?*sdl.NET_Address,
    conns: [session.conn_count + 1]Conn = @splat(.{}),
    closing: [session.conn_count + 1]Closing = @splat(.{}),
    impair: Impair,
    /// the last announcement's record, a query's answer while the lobby accepts
    record: ?NetHdr = null,
    rng: std.Random.DefaultPrng = .init(impair_seed),
    /// netsim's network's rate: when each way's path (outbound, inbound) is done with the datagrams it holds
    busy_us: [2]u64 = .{ 0, 0 },
    delayed: std.ArrayList(Delayed) = .empty,
    /// the core's phase at the last iteration: each change traces the links' counts, so that the trace shows what
    /// the upload and the fan-out cost on the network and how long they took
    phase: session.Phase = .lobby,
    overview: ?*SharedOverview = null,
    overview_at: u64 = 0,

    /// The C server's srv_Start / srv_Open: the socket on the game's port (decision 4: NETHDR.port), the core, the
    /// announcements' socket. The socket is opened here, on the game's thread, so that srv_Start fails when it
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
            .lookahead = frame.lookaheadTurns(options.lookahead_ms orelse frame.lookahead_default_ms),
        });
        errdefer core.deinit();
        core.version = version;
        core.game_flags = options.gameFlags();
        trace.write(core.out.trace.items, clock.now());
        core.clearOutput();
        const port: u16 = @bitCast(hdr.port);
        const sock = openGameSocket(options.loopback, port) orelse {
            var line: [64]u8 = undefined;
            const text = std.fmt.bufPrint(&line, "fails: cannot listen on port {d}\n", .{port}) catch unreachable;
            trace.write(text, clock.now());
            return error.ListenFailed;
        };
        s.* = .{
            .gpa = gpa,
            .core = core,
            .clock = clock,
            .quit = quit,
            .trace = trace,
            .sock = sock,
            .announcer = openAnnouncer(options.loopback),
            .broadcast = sdl.resolve(if (options.loopback) sdl.loopback_ip else broadcast_ip),
            .impair = options.impair,
        };
        if (s.impair.on()) {
            var line: [128]u8 = undefined;
            const text = std.fmt.bufPrint(&line, "netsim: network loses {d}%, delays {d} + up to {d} ms, {d} KB/s\n", .{
                s.impair.loss_pct, s.impair.latency_ms, s.impair.spread_ms, s.impair.rate_kbs,
            }) catch unreachable;
            s.trace.write(text, clock.now());
        }
        return s;
    }

    /// srv_Shutdown: every connection told it ends, the sockets closed, the trace ended.
    pub fn deinit(s: *Shell) void {
        for (&s.conns) |*c| if (c.peer) |p| s.tellEnd(p, c.link.nonce);
        for (&s.closing) |*c| if (c.peer) |p| s.tellEnd(p, c.link.nonce);
        for (s.delayed.items) |d| sdl.NET_UnrefAddress(d.peer.addr);
        s.delayed.deinit(s.gpa);
        sdl.NET_DestroyDatagramSocket(s.sock);
        sdl.NET_DestroyDatagramSocket(s.announcer);
        sdl.NET_UnrefAddress(s.broadcast);
        s.core.deinit();
        s.trace.close();
        s.gpa.destroy(s);
    }

    /// The server's loop until the core ends or srv_Stop sets its flag.
    pub fn run(s: *Shell) void {
        _ = sdl.SDL_SetCurrentThreadPriority(.high);
        while (!s.quitting()) {
            const stop = s.iteration() catch blk: {
                s.trace.write("fails: no memory, shuts down\n", s.clock.now());
                break :blk true;
            };
            if (stop) break;
            const sleep_ms = s.core.out.sleep_ms;
            s.core.clearOutput();
            const rested = s.rest(sleep_ms) catch blk: {
                s.trace.write("fails: no memory, shuts down\n", s.clock.now());
                break :blk false;
            };
            if (!rested) break;
        }
    }

    fn quitting(s: *const Shell) bool {
        return s.quit.load(.acquire);
    }

    /// Sleeps ms (0: one SDL_DelayNS(0), where the C's Sleep(0) gave up the time slice) on SDL's high-resolution
    /// timer, as the C's Sleep (SDL_Delay, include/sdl3_time.h), in slices of at most pump_ms, after each of which
    /// srv_Stop's flag is read and the links are pumped. The end is the clock's: the slices add no overshoot of
    /// their own. false: srv_Stop asked to stop.
    fn rest(s: *Shell, ms: u32) Allocator.Error!bool {
        const end = sdl.SDL_GetTicksNS() + @as(u64, ms) * sdl.SDL_NS_PER_MS;
        while (true) {
            sdl.SDL_DelayNS(@min(end -| sdl.SDL_GetTicksNS(), pump_ms * sdl.SDL_NS_PER_MS));
            if (s.quitting()) return false;
            try s.pump(s.clock.now());
            if (sdl.SDL_GetTicksNS() >= end) return true;
        }
    }

    /// One iteration; true: the core ended.
    fn iteration(s: *Shell) Allocator.Error!bool {
        const now = s.clock.now();
        try s.pump(now);
        try s.readAll(now);
        try s.core.step(now);
        for (s.core.out.closes.items) |c| s.close(c.slot, c.flush, now);
        if (s.core.out.announce) |h| {
            s.record = h;
            s.announce(&h);
        }
        s.trace.write(s.core.out.trace.items, now);
        if (s.core.phase != s.phase) {
            s.phase = s.core.phase;
            s.traceCounts(now);
        }
        s.sendAll(now);
        s.publish(now);
        return s.core.out.stop;
    }

    fn publish(s: *Shell, now: u64) void {
        const shared = s.overview orelse return;
        if (now -| s.overview_at < overview_ms) return;
        s.overview_at = now;
        var o: Overview = .{};
        for (s.core.conns[0..session.conn_count], s.conns[0..session.conn_count], &o.players) |*g, *c, *p| {
            if (!g.flags.used) continue;
            const index = g.index orelse continue;
            p.index = index;
            p.host = @intFromBool(g.flags.host);
            p.lost = @intFromBool(c.peer == null or c.lost);
            p.name = g.player.first_name;
            if (c.peer != null) p.link = c.link.stats(now);
        }
        if (s.core.hashes.judged) |t| {
            o.judged = 1;
            o.year = t.year;
            o.hour = t.hour;
            o.min = t.min;
            o.apart = @intFromBool(s.core.hashes.apart_since != null);
        }
        sdl.SDL_LockMutex(shared.lock);
        shared.data = o;
        sdl.SDL_UnlockMutex(shared.lock);
    }

    /// The datagrams that came (and those netsim's network releases now) to their links, then every link's packets.
    fn pump(s: *Shell, now: u64) Allocator.Error!void {
        while (true) {
            var got: ?*sdl.NET_Datagram = null;
            // a failed receive is no loss of the socket: Windows reports an earlier send's port unreachable this way
            if (!sdl.NET_ReceiveDatagram(s.sock, &got)) break;
            const d = got orelse break;
            defer sdl.NET_DestroyDatagram(d);
            const bytes = d.buf[0..@intCast(d.buflen)];
            if (link.Head.decode(bytes) == null) continue;
            if (s.impair.on()) {
                try s.hold(true, .{ .addr = d.addr, .port = d.port }, bytes, now);
            } else try s.deliver(d.addr, d.port, bytes, now);
        }
        try s.release(now);
        for (&s.conns) |*c| if (c.peer != null and !c.lost) c.link.poll(now, Sink{ .s = s, .peer = c.peer.? });
        for (&s.closing) |*c| {
            const p = c.peer orelse continue;
            c.link.poll(now, Sink{ .s = s, .peer = p });
            if (c.link.flushed() or c.link.peer_closed or c.link.timedOut(now) or now >= c.until) {
                s.tellEnd(p, c.link.nonce);
                sdl.NET_UnrefAddress(p.addr);
                c.* = .{};
            }
        }
    }

    /// A packet from addr:port to its connection; a connect from a new peer into the slot the core gives.
    fn deliver(s: *Shell, addr: *sdl.NET_Address, port: u16, bytes: []const u8, now: u64) Allocator.Error!void {
        const h = link.Head.decode(bytes).?;
        const data = bytes[link.head_len..];
        if (h.kind == .query) return s.answerQuery(.{ .addr = addr, .port = port }, h.nonce);
        if (s.find(addr, port, h.nonce)) |l| return l.receive(h, data, now);
        switch (h.kind) {
            .connect => {
                const slot = s.core.acceptSlot() orelse return;
                std.debug.assert(s.conns[slot].peer == null);
                const peer: Peer = .{ .addr = sdl.NET_RefAddress(addr), .port = port };
                s.conns[slot] = .{ .peer = peer, .link = .init(h.nonce, now) };
                s.conns[slot].link.receive(h, data, now);
                s.core.connect(slot);
            },
            // a peer of a connection that is gone (a stale packet, a timed-out game) learns it
            .data => s.tellEnd(.{ .addr = addr, .port = port }, h.nonce),
            else => {},
        }
    }

    /// A query's answer: the game's record, while the lobby takes players; none after it, as no announcement goes.
    fn answerQuery(s: *Shell, p: Peer, nonce: u32) void {
        const record = s.record orelse return;
        if (s.core.phase != .lobby) return;
        var buf: [link.packet_max]u8 = undefined;
        s.transmit(p, link.Head.with(.info, nonce, std.mem.asBytes(&record), &buf));
    }

    /// Each live link's datagrams so far, a line each.
    fn traceCounts(s: *Shell, now: u64) void {
        for (&s.conns, 0..) |*c, i| {
            if (c.peer == null or c.lost) continue;
            const n = c.link.count;
            var line: [256]u8 = undefined;
            const text = std.fmt.bufPrint(
                &line,
                "link {d} as {s} begins: sent {d} datagrams, {d} bytes, {d} again; received {d}, {d}; " ++
                    "round trip {d} ms, window {d}\n",
                .{
                    i,          @tagName(s.phase), n.sent,                n.sent_bytes, n.resent,
                    n.received, n.received_bytes,  c.link.rtt.estimate(), c.link.cwnd,
                },
            ) catch unreachable;
            s.trace.write(text, now);
        }
    }

    fn find(s: *Shell, addr: *const sdl.NET_Address, port: u16, nonce: u32) ?*link.Link {
        for (&s.conns) |*c| if (c.peer) |p| if (c.link.nonce == nonce and p.is(addr, port)) return &c.link;
        for (&s.closing) |*c| if (c.peer) |p| if (c.link.nonce == nonce and p.is(addr, port)) return &c.link;
        return null;
    }

    fn readAll(s: *Shell, now: u64) Allocator.Error!void {
        for (&s.conns, 0..) |*c, i| {
            const slot: Slot = @intCast(i);
            while (c.peer != null and !c.lost) {
                const into = c.rx.free();
                const n = c.link.read(into);
                if (n == 0) {
                    if (c.link.peer_closed) {
                        try s.lose(slot, .ended);
                    } else if (c.link.timedOut(now)) try s.lose(slot, .silent);
                    break;
                }
                switch (c.rx.received(n)) {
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

    /// Each queue's messages into its link while it has room for one, so that the rest waits in the core's queue as
    /// it waited for a full socket; then the links' packets.
    fn sendAll(s: *Shell, now: u64) void {
        for (&s.conns, 0..) |*c, i| {
            const p = c.peer orelse continue;
            if (c.lost) continue;
            while (c.link.room() >= Msg.max_len) {
                const m = s.core.nextSend(@intCast(i)) orelse break;
                std.debug.assert(c.link.write(m.wire()));
            }
            c.link.poll(now, Sink{ .s = s, .peer = p });
        }
    }

    fn lose(s: *Shell, slot: Slot, why: session.Loss) Allocator.Error!void {
        s.conns[slot].lost = true;
        try s.core.lose(slot, why);
    }

    /// srv_Close; a flushed close puts what is queued into the link, which goes on (`closing`) until the peer has
    /// acknowledged it, then ends; any other ends at once. Either way the peer is told by a close packet.
    fn close(s: *Shell, slot: Slot, flush: bool, now: u64) void {
        const c = &s.conns[slot];
        const p = c.peer orelse return;
        defer c.* = .{};
        if (flush and !c.lost) {
            while (c.link.room() >= Msg.max_len) {
                const m = s.core.nextSend(slot) orelse break;
                std.debug.assert(c.link.write(m.wire()));
            }
            for (&s.closing) |*k| if (k.peer == null) {
                k.* = .{ .peer = p, .link = c.link, .until = now + flush_timeout_ms };
                k.link.poll(now, Sink{ .s = s, .peer = p });
                return;
            };
        }
        s.tellEnd(p, c.link.nonce);
        sdl.NET_UnrefAddress(p.addr);
    }

    /// The close packet of the connection nonce to p.
    fn tellEnd(s: *Shell, p: Peer, nonce: u32) void {
        var buf: [link.packet_max]u8 = undefined;
        s.transmit(p, (link.Head{ .kind = .close, .nonce = nonce }).alone(&buf));
    }

    /// A packet to p, through netsim's network when it is on; a datagram it cannot hold for lack of memory is lost.
    fn transmit(s: *Shell, p: Peer, bytes: []const u8) void {
        if (s.impair.on()) {
            s.hold(false, p, bytes, s.clock.now()) catch {};
        } else _ = sdl.NET_SendDatagram(s.sock, p.addr, p.port, bytes.ptr, @intCast(bytes.len));
    }

    /// netsim's network: the datagram lost, or held until its delay has passed.
    fn hold(s: *Shell, inbound: bool, p: Peer, bytes: []const u8, now: u64) Allocator.Error!void {
        const delay = s.impair.fate(s.rng.random(), bytes.len, now, &s.busy_us[@intFromBool(inbound)]) orelse return;
        const d = try s.delayed.addOne(s.gpa);
        d.* = .{
            .due = now + delay,
            .inbound = inbound,
            .peer = .{ .addr = sdl.NET_RefAddress(p.addr), .port = p.port },
            .len = @intCast(bytes.len),
            .bytes = undefined,
        };
        @memcpy(d.bytes[0..bytes.len], bytes);
    }

    /// netsim's network: the datagrams whose delay has passed, in the order they were held.
    fn release(s: *Shell, now: u64) Allocator.Error!void {
        var i: usize = 0;
        while (i < s.delayed.items.len) {
            if (s.delayed.items[i].due > now) {
                i += 1;
                continue;
            }
            const d = s.delayed.orderedRemove(i);
            defer sdl.NET_UnrefAddress(d.peer.addr);
            const bytes = d.bytes[0..d.len];
            if (d.inbound) {
                try s.deliver(d.peer.addr, d.peer.port, bytes, now);
            } else _ = sdl.NET_SendDatagram(s.sock, d.peer.addr, d.peer.port, bytes.ptr, @intCast(bytes.len));
        }
    }

    /// udp_Announce: the record once to the broadcast address
    fn announce(s: *Shell, hdr: *const NetHdr) void {
        const sock = s.announcer orelse return;
        const to = s.broadcast orelse return;
        const bytes = std.mem.asBytes(hdr);
        _ = sdl.NET_SendDatagram(sock, to, udp_port, bytes, bytes.len);
    }
};

/// The links' packets to one peer (link.Link.poll's sink)
const Sink = struct {
    s: *Shell,
    peer: Peer,

    pub fn send(k: Sink, bytes: []const u8) void {
        k.s.transmit(k.peer, bytes);
    }
};

/// the game stream's socket on the game's port, every interface (or the loopback); without address reuse, so that a
/// port another server holds makes srv_Start fail
fn openGameSocket(loopback: bool, port: u16) ?*sdl.NET_DatagramSocket {
    const props = sdl.SDL_CreateProperties();
    defer sdl.SDL_DestroyProperties(props);
    _ = sdl.SDL_SetBooleanProperty(props, sdl.NET_PROP_DATAGRAM_SOCKET_REUSEADDR_BOOLEAN, false);
    return sdl.openDatagram(loopback, port, props);
}

/// the announcements' datagram socket, on any port of every interface (or the loopback), allowed to broadcast
fn openAnnouncer(loopback: bool) ?*sdl.NET_DatagramSocket {
    const props = sdl.SDL_CreateProperties();
    defer sdl.SDL_DestroyProperties(props);
    _ = sdl.SDL_SetBooleanProperty(props, sdl.NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
    return sdl.openDatagram(loopback, 0, props);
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
    try testing.expectEqual(Options{ .upnp = false }, Options.parse("x.exe noupnp"));
    try testing.expectEqual(Options{ .loopback = true }, Options.parse("x.exe Loopback"));
    try testing.expectEqual(Options{ .lookahead_ms = 0 }, Options.parse("x.exe lookahead=0"));
    const unpaced = Options.parse("x.exe LOOKAHEAD=168 UNPACED");
    try testing.expectEqual(Options{ .lookahead_ms = 168, .paced = false }, unpaced);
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
    const both = frame.game_flag.test_setups | frame.game_flag.exact_positions;
    try testing.expectEqual(both, Options.parse("x.exe TESTSETUP EXACTPOS").gameFlags());
}

test "the options: netsim's network, the loss at most all" {
    const o = Options.parse("x.exe netloss=5 NETLATENCY=40 NETSPREAD=20 NETRATE=300");
    try testing.expectEqual(Impair{ .loss_pct = 5, .latency_ms = 40, .spread_ms = 20, .rate_kbs = 300 }, o.impair);
    try testing.expectEqual(Impair.all, Options.parse("x.exe NETLOSS=250").impair.loss_pct);
    try testing.expect(!Options.parse("x.exe").impair.on());
}

test "netsim's network: none loses nothing and delays nothing; all loses everything; the delay within its spread" {
    var prng: std.Random.DefaultPrng = .init(impair_seed);
    const r = prng.random();
    var busy: u64 = 0;
    for (0..100) |_| try testing.expectEqual(0, (Impair{}).fate(r, 1, 0, &busy).?);
    for (0..100) |_| try testing.expectEqual(null, (Impair{ .loss_pct = Impair.all }).fate(r, 1, 0, &busy));
    const i: Impair = .{ .loss_pct = 20, .latency_ms = 50, .spread_ms = 10 };
    var lost: usize = 0;
    const n = 10_000;
    for (0..n) |_| if (i.fate(r, 1, 0, &busy)) |d| {
        try testing.expect(d >= 50 and d <= 60);
    } else {
        lost += 1;
    };
    try testing.expect(lost > n / 10 and lost < n * 3 / 10);
}

test "netsim's network at a rate: a datagram waits for those before it; one past the queue's wait is lost" {
    var prng: std.Random.DefaultPrng = .init(impair_seed);
    const r = prng.random();
    // 1000 bytes in 10 ms
    const i: Impair = .{ .latency_ms = 50, .rate_kbs = 100 };
    var busy: u64 = 0;
    try testing.expectEqual(60, i.fate(r, 1000, 0, &busy).?);
    try testing.expectEqual(70, i.fate(r, 1000, 0, &busy).?);
    // the path is done with both by then
    try testing.expectEqual(60, i.fate(r, 1000, 30, &busy).?);
    var sent: usize = 0;
    while (i.fate(r, 1000, 30, &busy) != null) sent += 1;
    try testing.expectEqual(Impair.queue_ms / 10, sent);
    try testing.expectEqual(60, i.fate(r, 1000, 30 + Impair.queue_ms + 10, &busy).?);
}
