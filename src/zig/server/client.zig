//! The game's end of the game stream (docs/network.md, the transport; include/lnk.h): a datagram socket to the
//! server and the connection's link (link.zig). A thread of its own pumps it every pump_ms, so that the link
//! acknowledges, resends and keeps the connection alive whatever the game's thread does (a town's loading, a long
//! frame); the game's thread writes, reads and waits under the link's lock, and a write sends at once.

const std = @import("std");
const win = @import("win.zig");
const sdl = @import("sdl.zig");
const link = @import("link.zig");
const shell = @import("shell.zig");
const address = @import("address.zig");

const gpa = std.heap.page_allocator;

/// a connect goes again after this long without an answer
const connect_retry_ms = 250;
/// SDL3_net's timeout without an end: an IP literal resolves at once, a name as long as the system takes
const resolve_forever: i32 = -1;

const Client = struct {
    lock: *sdl.SDL_Mutex,
    /// the pump's word after each round: bytes came, the peer acknowledged, or the connection was lost
    pumped: *sdl.SDL_Condition,
    thread: ?*sdl.SDL_Thread = null,
    sock: *sdl.NET_DatagramSocket,
    server: *sdl.NET_Address,
    port: u16,
    link: link.Link,
    /// lnk_Close's word to the pump thread, under the lock
    quit: bool = false,

    fn now() u64 {
        return sdl.SDL_GetTicks();
    }

    fn lost(c: *const Client, t: u64) bool {
        return c.link.peer_closed or c.link.timedOut(t);
    }

    /// -1, the lost connection's answer, with SDL's error saying why (net.c net_Error logs it)
    fn lostError(c: *const Client) c_int {
        _ = sdl.SDL_SetError(if (c.link.peer_closed) "the server closed the connection" else "the server fell silent");
        return -1;
    }

    /// The datagrams that came, each of the server and this connection to the link; then the link's packets.
    fn pump(c: *Client, t: u64) void {
        _ = c.take(t);
        c.link.poll(t, c);
    }

    /// The datagrams that came, each of the server and this connection to the link. true: one of them was the
    /// connection's.
    fn take(c: *Client, t: u64) bool {
        var heard = false;
        while (true) {
            var got: ?*sdl.NET_Datagram = null;
            // a failed receive is no loss of the socket: Windows reports an earlier send's port unreachable this way;
            // a server that is gone falls silent
            if (!sdl.NET_ReceiveDatagram(c.sock, &got)) break;
            const d = got orelse break;
            defer sdl.NET_DestroyDatagram(d);
            const bytes = d.buf[0..@intCast(d.buflen)];
            const h = link.Head.decode(bytes) orelse continue;
            if (h.nonce != c.link.nonce or d.port != c.port) continue;
            if (sdl.NET_CompareAddresses(d.addr, c.server) != 0) continue;
            c.link.receive(h, bytes[link.head_len..], t);
            heard = true;
        }
        return heard;
    }

    /// link.Link.poll's sink: a packet to the server
    pub fn send(c: *Client, bytes: []const u8) void {
        _ = sdl.NET_SendDatagram(c.sock, c.server, c.port, bytes.ptr, @intCast(bytes.len));
    }

    fn tellEnd(c: *Client) void {
        var buf: [link.packet_max]u8 = undefined;
        c.send((link.Head{ .kind = .close, .nonce = c.link.nonce }).alone(&buf));
    }

    fn destroy(c: *Client) void {
        sdl.NET_DestroyDatagramSocket(c.sock);
        sdl.NET_UnrefAddress(c.server);
        sdl.SDL_DestroyCondition(c.pumped);
        sdl.SDL_DestroyMutex(c.lock);
        gpa.destroy(c);
    }
};

fn pumpThread(param: ?*anyopaque) callconv(.c) c_int {
    const c: *Client = @ptrCast(@alignCast(param.?));
    _ = sdl.SDL_SetCurrentThreadPriority(.high);
    while (true) {
        sdl.SDL_LockMutex(c.lock);
        if (c.quit) {
            sdl.SDL_UnlockMutex(c.lock);
            return 0;
        }
        c.pump(Client.now());
        sdl.SDL_BroadcastCondition(c.pumped);
        sdl.SDL_UnlockMutex(c.lock);
        sdl.SDL_DelayNS(shell.pump_ms * sdl.SDL_NS_PER_MS);
    }
}

/// A nonce no earlier connection from this machine is likely to have drawn: the counter's ticks and the process.
fn drawNonce() u32 {
    var h = std.hash.Wyhash.init(sdl.SDL_GetPerformanceCounter());
    h.update(std.mem.asBytes(&win.GetCurrentProcessId()));
    const n: u32 = @truncate(h.final());
    return if (n == 0) 1 else n;
}

/// LOOPBACK on the game's command line (shell.Options.loopback)
fn loopback() bool {
    return shell.Options.parse(std.mem.span(win.GetCommandLineA())).loopback;
}

/// Connects to the server at host:port within timeout_ms: a connect, again every connect_retry_ms, until the
/// server's first packet of the connection answers. SDL3_net runs (net.c NET_Init). The connection, or null with
/// SDL's error set.
export fn lnk_Open(host: [*:0]const u8, port: c_int, timeout_ms: c_int) callconv(.c) ?*Client {
    const c = gpa.create(Client) catch {
        _ = sdl.SDL_SetError("no memory for the connection");
        return null;
    };
    const lock = sdl.SDL_CreateMutex();
    const pumped = sdl.SDL_CreateCondition();
    const server = sdl.NET_ResolveHostname(host);
    const sock = sdl.openDatagram(loopback(), 0, sdl.no_properties);
    const resolved = server != null and sdl.NET_WaitUntilResolved(server.?, resolve_forever) == .success;
    if (lock == null or pumped == null or !resolved or sock == null) {
        sdl.NET_DestroyDatagramSocket(sock);
        sdl.NET_UnrefAddress(server);
        sdl.SDL_DestroyCondition(pumped);
        sdl.SDL_DestroyMutex(lock);
        gpa.destroy(c);
        return null;
    }
    c.* = .{
        .lock = lock.?,
        .pumped = pumped.?,
        .sock = sock.?,
        .server = server.?,
        .port = @intCast(port),
        .link = .init(drawNonce(), Client.now()),
    };
    if (!connect(c, @intCast(timeout_ms))) {
        c.destroy();
        _ = sdl.SDL_SetError("the server did not answer");
        return null;
    }
    c.thread = sdl.SDL_CreateThreadRuntime(pumpThread, "link", c, null, null) orelse {
        c.destroy();
        return null;
    };
    return c;
}

fn connect(c: *Client, timeout_ms: u32) bool {
    var buf: [link.packet_max]u8 = undefined;
    const ask = (link.Head{ .kind = .connect, .nonce = c.link.nonce }).alone(&buf);
    const start = Client.now();
    var asked: ?u64 = null;
    while (Client.now() - start < timeout_ms) {
        const t = Client.now();
        if (asked == null or t - asked.? >= connect_retry_ms) {
            c.send(ask);
            asked = t;
        }
        var socks = [_]*anyopaque{c.sock};
        _ = sdl.NET_WaitUntilInputAvailable(&socks, socks.len, connect_retry_ms);
        // no packet of the link's own before the answer: the server would answer a stranger's with a close
        if (c.take(Client.now())) return !c.link.peer_closed;
    }
    return false;
}

/// The game record of the server at host:port (a join by address): a query, again every connect_retry_ms, until
/// the server's info answers or timeout_ms has passed. Starts and ends SDL3_net itself, on the game's thread. The
/// record's byte count in out (at most size), 0 when none came.
export fn lnk_Query(host: [*:0]const u8, port: c_int, timeout_ms: c_int, out: [*]u8, size: c_int) callconv(.c) c_int {
    if (!sdl.NET_Init()) return 0;
    defer sdl.NET_Quit();
    const server = sdl.NET_ResolveHostname(host) orelse return 0;
    defer sdl.NET_UnrefAddress(server);
    if (sdl.NET_WaitUntilResolved(server, resolve_forever) != .success) return 0;
    const sock = sdl.openDatagram(loopback(), 0, sdl.no_properties) orelse return 0;
    defer sdl.NET_DestroyDatagramSocket(sock);
    const nonce = drawNonce();
    var buf: [link.packet_max]u8 = undefined;
    const ask = (link.Head{ .kind = .query, .nonce = nonce }).alone(&buf);
    const start = Client.now();
    var asked: ?u64 = null;
    while (Client.now() - start < @as(u64, @intCast(timeout_ms))) {
        const t = Client.now();
        if (asked == null or t - asked.? >= connect_retry_ms) {
            _ = sdl.NET_SendDatagram(sock, server, @intCast(port), ask.ptr, @intCast(ask.len));
            asked = t;
        }
        var socks = [_]*anyopaque{sock};
        _ = sdl.NET_WaitUntilInputAvailable(&socks, socks.len, connect_retry_ms);
        while (true) {
            var got: ?*sdl.NET_Datagram = null;
            if (!sdl.NET_ReceiveDatagram(sock, &got)) break;
            const d = got orelse break;
            defer sdl.NET_DestroyDatagram(d);
            const bytes = d.buf[0..@intCast(d.buflen)];
            const h = link.Head.decode(bytes) orelse continue;
            if (h.kind != .info or h.nonce != nonce or d.port != port) continue;
            if (sdl.NET_CompareAddresses(d.addr, server) != 0) continue;
            const n = @min(h.len, @as(usize, @intCast(size)));
            @memcpy(out[0..n], bytes[link.head_len..][0..n]);
            return @intCast(n);
        }
    }
    return 0;
}

/// The join address text (address.zig): its host into host (at most size - 1 bytes and the 0), its port into port
/// when it names one. 1: an address, 0: none (host and port unchanged).
export fn lnk_ParseAddress(text: [*:0]const u8, host: [*]u8, size: c_int, port: *c_int) callconv(.c) c_int {
    const a = address.parse(std.mem.span(text)) orelse return 0;
    if (a.host.len + 1 > size) return 0;
    @memcpy(host[0..a.host.len], a.host);
    host[a.host.len] = 0;
    if (a.port) |p| port.* = p;
    return 1;
}

/// Closes the connection: the bytes written so far go first (the leaver's LEAVE), within shell.flush_timeout_ms,
/// then the server is told; the thread ends, the socket closes.
export fn lnk_Close(c: *Client) callconv(.c) void {
    sdl.SDL_LockMutex(c.lock);
    const until = Client.now() + shell.flush_timeout_ms;
    while (!c.link.flushed() and !c.lost(Client.now()) and Client.now() < until)
        _ = sdl.SDL_WaitConditionTimeout(c.pumped, c.lock, shell.flush_timeout_ms);
    c.quit = true;
    sdl.SDL_UnlockMutex(c.lock);
    if (c.thread) |t| sdl.SDL_WaitThread(t, null);
    c.tellEnd();
    c.destroy();
}

/// The len bytes into the stream, all or none, sent at once. 1: taken, 0: no room yet, -1: the connection is lost.
export fn lnk_Write(c: *Client, bytes: [*]const u8, len: c_int) callconv(.c) c_int {
    sdl.SDL_LockMutex(c.lock);
    defer sdl.SDL_UnlockMutex(c.lock);
    const t = Client.now();
    if (c.lost(t)) return c.lostError();
    if (!c.link.write(bytes[0..@intCast(len)])) return 0;
    c.link.poll(t, c);
    return 1;
}

/// The received bytes into out, at most len: their count, 0 none yet, -1 the connection is lost (after its bytes).
export fn lnk_Read(c: *Client, out: [*]u8, len: c_int) callconv(.c) c_int {
    sdl.SDL_LockMutex(c.lock);
    defer sdl.SDL_UnlockMutex(c.lock);
    const n = c.link.read(out[0..@intCast(len)]);
    if (n == 0 and c.lost(Client.now())) return c.lostError();
    return @intCast(n);
}

/// The link's figures for the network overview (include/netstats.h). 1: connected, 0: the connection is lost.
export fn lnk_Stats(c: *Client, out: *link.Stats) callconv(.c) c_int {
    sdl.SDL_LockMutex(c.lock);
    defer sdl.SDL_UnlockMutex(c.lock);
    const t = Client.now();
    out.* = c.link.stats(t);
    return @intFromBool(!c.lost(t));
}

/// Waits up to ms for bytes to read. Nonzero: they are there, or the connection is lost (the next read tells).
export fn lnk_Wait(c: *Client, ms: c_uint) callconv(.c) c_int {
    sdl.SDL_LockMutex(c.lock);
    defer sdl.SDL_UnlockMutex(c.lock);
    const until = Client.now() + ms;
    while (c.link.readable() == 0 and !c.lost(Client.now())) {
        const t = Client.now();
        if (t >= until) return 0;
        _ = sdl.SDL_WaitConditionTimeout(c.pumped, c.lock, @intCast(until - t));
    }
    return 1;
}
