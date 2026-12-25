//! The game stream's reliable link over datagrams (docs/lockstep.md, the transport): one connection's two byte
//! streams, ordered and complete, as deterministic lockstep over UDP sends its inputs
//! (https://gafferongames.com/post/deterministic_lockstep/): every packet carries the bytes the peer has not
//! acknowledged yet and the count of bytes received, so a lost packet is covered by the next one and no packet waits
//! for a timer of its own. No sockets and no clock: the shell (shell.zig) and the game's side (client.zig) feed it
//! the datagrams and the ms, and send the packets `poll` makes.
//!
//! A packet: `Head` (head_len bytes, little-endian), then `len` bytes of the sender's stream from offset `seq`.
//! Offsets count from the connection's start in each direction and wrap at 2^32; `ack` is the count of the
//! receiver's stream bytes the sender holds. A connection is its peer's address and port and the `nonce` its
//! connecting side drew: a packet of another nonce is not this connection's.
//!
//!   connect  the connecting side, until the first packet of its nonce answers
//!   data     bytes and the ack, or the ack alone (an answer, a keepalive)
//!   close    no more bytes come from the sender; a peer that does not know the nonce answers with one
//!   query    no connection: a joining game asks the server for its game record (a join by address, which hears no
//!            LAN announcement)
//!   info     the server's answer to a query of that nonce: the record, as the announcement carries it

const std = @import("std");
const frame = @import("frame.zig");

/// "RGXL", the protocol: a datagram without it is not a packet of this link (the LAN announcements, strangers)
pub const magic: u32 = 0x4c584752;
/// the packet format's version; a packet of another is not this link's
pub const version: u8 = 1;

pub const Kind = enum(u8) { connect = 1, data = 2, close = 3, query = 4, info = 5, _ };

/// a packet's bytes at most: below IPv6's minimum MTU (1280) less its and UDP's heads, so that no path fragments it
pub const packet_max = 1200;
pub const head_len = 20;
pub const data_max = packet_max - head_len;

/// each stream's buffer on either side: what is written and not yet acknowledged, what is received and not yet read
pub const capacity = 1 << 16;
/// the unacknowledged bytes in flight at most: a backlog beyond it (a save's fan-out) goes as the acks come
pub const window = 16 * data_max;

/// the unacknowledged bytes go again after this long without an ack: a tick, so a loss costs a tick, not a round
/// trip, where the round trip is longer
pub const resend_ms = frame.tick_ms;
/// a packet goes at least this often while nothing else does, so that the peer knows the connection lives
pub const keepalive_ms = 100;
/// a connection that has heard nothing for this long is lost, as a closed one: a crashed or unplugged peer sends no
/// close
pub const timeout_ms = 5000;

pub const Head = struct {
    kind: Kind,
    len: u16 = 0,
    nonce: u32,
    ack: u32 = 0,
    seq: u32 = 0,

    pub fn encode(h: Head, out: *[head_len]u8) void {
        std.mem.writeInt(u32, out[0..4], magic, .little);
        out[4] = version;
        out[5] = @backingInt(h.kind);
        std.mem.writeInt(u16, out[6..8], h.len, .little);
        std.mem.writeInt(u32, out[8..12], h.nonce, .little);
        std.mem.writeInt(u32, out[12..16], h.ack, .little);
        std.mem.writeInt(u32, out[16..20], h.seq, .little);
    }

    /// The head of the datagram b, null when b is not a packet of this link (or its length is not the head's).
    pub fn decode(b: []const u8) ?Head {
        if (b.len < head_len or b.len > packet_max) return null;
        if (std.mem.readInt(u32, b[0..4], .little) != magic or b[4] != version) return null;
        const h: Head = .{
            .kind = @fromBackingInt(@intCast(b[5])),
            .len = std.mem.readInt(u16, b[6..8], .little),
            .nonce = std.mem.readInt(u32, b[8..12], .little),
            .ack = std.mem.readInt(u32, b[12..16], .little),
            .seq = std.mem.readInt(u32, b[16..20], .little),
        };
        return if (h.len == b.len - head_len) h else null;
    }

    /// The packet of kind and nonce with the bytes data (at most data_max) in out.
    pub fn with(kind: Kind, nonce: u32, data: []const u8, out: *[packet_max]u8) []const u8 {
        std.debug.assert(data.len <= data_max);
        (Head{ .kind = kind, .nonce = nonce, .len = @intCast(data.len) }).encode(out[0..head_len]);
        @memcpy(out[head_len..][0..data.len], data);
        return out[0 .. head_len + data.len];
    }

    /// The packet of this head alone (len 0) in out.
    pub fn alone(h: Head, out: *[packet_max]u8) []const u8 {
        var only = h;
        only.len = 0;
        only.encode(out[0..head_len]);
        return out[0..head_len];
    }
};

/// A byte queue of `capacity`.
const Ring = struct {
    buf: [capacity]u8 = undefined,
    start: usize = 0,
    len: usize = 0,

    fn free(r: *const Ring) usize {
        return capacity - r.len;
    }

    fn push(r: *Ring, bytes: []const u8) void {
        std.debug.assert(bytes.len <= r.free());
        var at = (r.start + r.len) % capacity;
        var rest = bytes;
        while (rest.len > 0) {
            const n = @min(rest.len, capacity - at);
            @memcpy(r.buf[at..][0..n], rest[0..n]);
            rest = rest[n..];
            at = (at + n) % capacity;
        }
        r.len += bytes.len;
    }

    /// The bytes from `offset` into out, as many as fit and are there; their count.
    fn copy(r: *const Ring, offset: usize, out: []u8) usize {
        const n = @min(out.len, r.len -| offset);
        var at = (r.start + offset) % capacity;
        var done: usize = 0;
        while (done < n) {
            const k = @min(n - done, capacity - at);
            @memcpy(out[done..][0..k], r.buf[at..][0..k]);
            done += k;
            at = (at + k) % capacity;
        }
        return n;
    }

    fn drop(r: *Ring, n: usize) void {
        std.debug.assert(n <= r.len);
        r.start = (r.start + n) % capacity;
        r.len -= n;
    }
};

/// One side of a connection.
pub const Link = struct {
    nonce: u32,
    /// written, not yet acknowledged; its first byte is the stream's offset tx_seq
    tx: Ring = .{},
    tx_seq: u32 = 0,
    /// of tx, the bytes sent at least once
    tx_sent: usize = 0,
    /// received, not yet read; rx_seq is the offset of the next byte the stream needs
    rx: Ring = .{},
    rx_seq: u32 = 0,
    /// a packet with bytes came since the last packet went: the peer waits for the ack
    ack_owed: bool = false,
    /// the peer's close came: no bytes follow those received
    peer_closed: bool = false,
    heard_ms: u64,
    sent_ms: u64,
    resent_ms: u64,

    pub fn init(nonce: u32, now: u64) Link {
        return .{ .nonce = nonce, .heard_ms = now, .sent_ms = now, .resent_ms = now };
    }

    /// how many bytes `write` takes now
    pub fn room(l: *const Link) usize {
        return l.tx.free();
    }

    /// bytes into the stream, all or none; false: no room (the caller keeps them for later)
    pub fn write(l: *Link, bytes: []const u8) bool {
        if (bytes.len > l.room()) return false;
        l.tx.push(bytes);
        return true;
    }

    /// The received bytes into out, as many as fit; their count.
    pub fn read(l: *Link, out: []u8) usize {
        const n = l.rx.copy(0, out);
        l.rx.drop(n);
        return n;
    }

    pub fn readable(l: *const Link) usize {
        return l.rx.len;
    }

    /// every written byte is acknowledged
    pub fn flushed(l: *const Link) bool {
        return l.tx.len == 0;
    }

    pub fn timedOut(l: *const Link, now: u64) bool {
        return now -| l.heard_ms >= timeout_ms;
    }

    /// The peer's packet of this connection (its nonce the link's), with its data.
    pub fn receive(l: *Link, h: Head, data: []const u8, now: u64) void {
        std.debug.assert(h.nonce == l.nonce and data.len == h.len);
        l.heard_ms = now;
        switch (h.kind) {
            .connect => l.ack_owed = true,
            .close => l.peer_closed = true,
            .data => {
                // an ack of bytes not yet sent, or of older ones (a late packet), says nothing new
                const acked = h.ack -% l.tx_seq;
                if (acked <= l.tx_sent) {
                    l.tx.drop(acked);
                    l.tx_sent -= acked;
                    l.tx_seq = h.ack;
                }
                if (data.len == 0) return;
                l.ack_owed = true;
                // the packet's bytes from the next one the stream needs; one that starts past it (a packet before it
                // was lost) or ends before it (a duplicate) adds nothing, and its bytes come again
                const had = l.rx_seq -% h.seq;
                if (l.peer_closed or had >= data.len) return;
                const take = @min(data.len - had, l.rx.free());
                l.rx.push(data[had..][0..take]);
                l.rx_seq +%= @intCast(take);
            },
            .query, .info, _ => {},
        }
    }

    /// The packets due now, each to sink.send(bytes): every unacknowledged byte in the window when bytes were written
    /// since the last packets or the resend time has passed; else the ack, when owed or for the keepalive.
    pub fn poll(l: *Link, now: u64, sink: anytype) void {
        const in_flight = @min(l.tx.len, window);
        const fresh = l.tx_sent < in_flight;
        const resend = in_flight > 0 and now -| l.resent_ms >= resend_ms;
        if (fresh or resend) {
            // fresh bytes alone send the packets from the one that holds the first fresh byte, so that a burst of
            // small writes does not send the whole window for each; the resend sends all of it
            var at: usize = if (resend) 0 else l.tx_sent - l.tx_sent % data_max;
            while (at < in_flight) : (at += data_max) l.send(now, at, @min(data_max, in_flight - at), sink);
            l.tx_sent = @max(l.tx_sent, in_flight);
            if (resend) l.resent_ms = now;
        } else if (l.ack_owed or now -| l.sent_ms >= keepalive_ms) {
            l.send(now, 0, 0, sink);
        }
    }

    fn send(l: *Link, now: u64, at: usize, n: usize, sink: anytype) void {
        var buf: [packet_max]u8 = undefined;
        const h: Head = .{
            .kind = .data,
            .len = @intCast(n),
            .nonce = l.nonce,
            .ack = l.rx_seq,
            .seq = l.tx_seq +% @as(u32, @intCast(at)),
        };
        h.encode(buf[0..head_len]);
        std.debug.assert(l.tx.copy(at, buf[head_len..][0..n]) == n);
        if (l.tx_sent == 0 and n > 0) l.resent_ms = now;
        sink.send(buf[0 .. head_len + n]);
        l.sent_ms = now;
        l.ack_owed = false;
    }
};

const testing = std.testing;

/// A network between two links for the tests: what each side's poll sends, in flight until delivered
const Wire = struct {
    const Packet = struct { bytes: [packet_max]u8, len: usize };
    packets: std.ArrayList(Packet) = .empty,

    fn send(w: *Wire, bytes: []const u8) void {
        var p: Packet = .{ .bytes = undefined, .len = bytes.len };
        @memcpy(p.bytes[0..bytes.len], bytes);
        w.packets.append(testing.allocator, p) catch unreachable;
    }

    fn deinit(w: *Wire) void {
        w.packets.deinit(testing.allocator);
    }

    /// Delivers the packets in flight to l in the order `order` gives (indexes, repeats allowed), then empties the
    /// wire; without an order in sending order.
    fn deliver(w: *Wire, l: *Link, now: u64, order: ?[]const usize) void {
        if (order) |o| {
            for (o) |i| deliverOne(&w.packets.items[i], l, now);
        } else for (w.packets.items) |*p| deliverOne(p, l, now);
        w.packets.clearRetainingCapacity();
    }

    fn deliverOne(p: *const Packet, l: *Link, now: u64) void {
        const b = p.bytes[0..p.len];
        const h = Head.decode(b).?;
        if (h.nonce == l.nonce) l.receive(h, b[head_len..], now);
    }
};

fn newLink(nonce: u32) !*Link {
    const l = try testing.allocator.create(Link);
    l.* = .init(nonce, 0);
    return l;
}

fn expectRead(l: *Link, want: []const u8) !void {
    var buf: [capacity]u8 = undefined;
    const n = l.read(&buf);
    try testing.expectEqualSlices(u8, want, buf[0..n]);
}

test "a packet's head round trips; a datagram of another protocol, version or length is none" {
    var buf: [packet_max]u8 = undefined;
    const h: Head = .{ .kind = .data, .len = 3, .nonce = 7, .ack = 0xfffffff0, .seq = 12 };
    h.encode(buf[0..head_len]);
    try testing.expectEqual(h, Head.decode(buf[0 .. head_len + 3]).?);
    try testing.expectEqual(null, Head.decode(buf[0 .. head_len + 2]));
    buf[4] = version + 1;
    try testing.expectEqual(null, Head.decode(buf[0 .. head_len + 3]));
    try testing.expectEqual(null, Head.decode("RGX"));
}

test "a query's answer carries the record whole; a link's receive passes over a query and an info" {
    var buf: [packet_max]u8 = undefined;
    const record = "a game record";
    const p = Head.with(.info, 9, record, &buf);
    const h = Head.decode(p).?;
    try testing.expectEqual(Kind.info, h.kind);
    try testing.expectEqual(9, h.nonce);
    try testing.expectEqualSlices(u8, record, p[head_len..]);
    const l = try newLink(9);
    defer testing.allocator.destroy(l);
    l.receive(h, p[head_len..], 1);
    l.receive((Head{ .kind = .query, .nonce = 9 }), "", 2);
    try testing.expectEqual(0, l.readable());
    try testing.expect(!l.ack_owed and !l.peer_closed);
}

test "bytes arrive in order and are acknowledged; the ack frees the sender's buffer" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    try testing.expect(a.write("hello "));
    a.poll(0, &w);
    try testing.expect(a.write("world"));
    a.poll(1, &w);
    try testing.expectEqual(2, w.packets.items.len);
    w.deliver(b, 1, null);
    try expectRead(b, "hello world");
    try testing.expect(b.ack_owed);
    b.poll(2, &w);
    w.deliver(a, 2, null);
    try testing.expect(a.flushed());
    // nothing owed, no keepalive due: nothing goes
    a.poll(3, &w);
    try testing.expectEqual(0, w.packets.items.len);
}

test "every packet carries all unacknowledged bytes, so one that arrives covers the lost ones before it" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    _ = a.write("one,");
    a.poll(0, &w);
    _ = a.write("two,");
    a.poll(1, &w);
    _ = a.write("three");
    a.poll(2, &w);
    // the first two lost
    w.deliver(b, 2, &.{2});
    try expectRead(b, "one,two,three");
}

test "a lost packet's bytes go again at the resend time, without an ack in between" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    _ = a.write("lost");
    a.poll(0, &w);
    w.packets.clearRetainingCapacity();
    a.poll(resend_ms - 1, &w);
    try testing.expectEqual(0, w.packets.items.len);
    a.poll(resend_ms, &w);
    w.deliver(b, resend_ms, null);
    try expectRead(b, "lost");
}

test "duplicates and reordered packets add each byte once, in order" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    _ = a.write("ab");
    a.poll(0, &w);
    _ = a.write("cd");
    a.poll(1, &w);
    _ = a.write("ef");
    a.poll(2, &w);
    // the newest first, then the older ones and copies
    w.deliver(b, 3, &.{ 2, 0, 1, 2, 0 });
    try expectRead(b, "abcdef");
    try testing.expectEqual(6, b.rx_seq);
}

test "a packet that starts past the stream's next byte waits for the lost one's resend" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    _ = a.write("ab");
    a.poll(0, &w);
    // acknowledged, so the next packet starts after it; the ack's packet came, the data's was lost
    a.receive(.{ .kind = .data, .nonce = 1, .ack = 2 }, "", 0);
    w.packets.clearRetainingCapacity();
    _ = a.write("cd");
    a.poll(1, &w);
    w.deliver(b, 1, null);
    try testing.expectEqual(0, b.readable());
}

test "a backlog beyond one packet goes in fragments within the window, the rest as the acks come" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    var big: [window + 3 * data_max]u8 = undefined;
    for (&big, 0..) |*c, i| c.* = @truncate(i *% 31);
    try testing.expect(a.write(&big));
    a.poll(0, &w);
    try testing.expectEqual(window / data_max, w.packets.items.len);
    for (w.packets.items) |p| try testing.expect(p.len <= packet_max);
    w.deliver(b, 0, null);
    try testing.expectEqual(window, b.readable());
    b.poll(1, &w);
    w.deliver(a, 1, null);
    a.poll(1, &w);
    try testing.expectEqual(3, w.packets.items.len);
    w.deliver(b, 1, null);
    var got: [big.len]u8 = undefined;
    try testing.expectEqual(big.len, b.read(&got));
    try testing.expectEqualSlices(u8, &big, &got);
}

test "under heavy loss, duplication and reordering every byte arrives once, in order" {
    var prng: std.Random.DefaultPrng = .init(0x5eed);
    const r = prng.random();
    var to_b: Wire = .{};
    defer to_b.deinit();
    var to_a: Wire = .{};
    defer to_a.deinit();
    const a = try newLink(9);
    defer testing.allocator.destroy(a);
    const b = try newLink(9);
    defer testing.allocator.destroy(b);
    const total = 200_000;
    var written: usize = 0;
    var got: usize = 0;
    var order: std.ArrayList(usize) = .empty;
    defer order.deinit(testing.allocator);
    var now: u64 = 0;
    while (got < total) : (now += 1) {
        try testing.expect(now < 1_000_000);
        // messages of the game's sizes, as long as there is room
        while (written < total) {
            var msg: [frame.Msg.max_len]u8 = undefined;
            const n = @min(r.intRangeAtMost(usize, 1, msg.len), total - written);
            for (msg[0..n], written..) |*c, i| c.* = @truncate(i *% 7);
            if (!a.write(msg[0..n])) break;
            written += n;
        }
        a.poll(now, &to_b);
        b.poll(now, &to_a);
        for ([_]*Wire{ &to_b, &to_a }, [_]*Link{ b, a }) |wire, to| {
            order.clearRetainingCapacity();
            for (0..wire.packets.items.len) |i| {
                // 30% lost, 10% twice
                if (r.uintLessThan(u8, 10) < 3) continue;
                try order.append(testing.allocator, i);
                if (r.uintLessThan(u8, 10) == 0) try order.append(testing.allocator, i);
            }
            r.shuffle(usize, order.items);
            wire.deliver(to, now, order.items);
        }
        var buf: [4096]u8 = undefined;
        const n = b.read(&buf);
        for (buf[0..n], got..) |c, i| try testing.expectEqual(@as(u8, @truncate(i *% 7)), c);
        got += n;
    }
}

test "a packet of another nonce is not the link's; a close ends the peer's stream after its bytes" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const stranger = try newLink(2);
    defer testing.allocator.destroy(stranger);
    _ = a.write("x");
    a.poll(0, &w);
    w.deliver(stranger, 0, null);
    try testing.expectEqual(0, stranger.readable());
    var buf: [packet_max]u8 = undefined;
    const close = (Head{ .kind = .close, .nonce = 1 }).alone(&buf);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    b.receive(Head.decode(close).?, "", 0);
    try testing.expect(b.peer_closed);
}

test "an idle link sends a keepalive; one that hears nothing times out" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    a.poll(keepalive_ms - 1, &w);
    try testing.expectEqual(0, w.packets.items.len);
    a.poll(keepalive_ms, &w);
    try testing.expectEqual(1, w.packets.items.len);
    try testing.expectEqual(head_len, w.packets.items[0].len);
    try testing.expect(!a.timedOut(timeout_ms - 1));
    try testing.expect(a.timedOut(timeout_ms));
}

test "the stream offsets wrap at 2^32" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    a.tx_seq = std.math.maxInt(u32) - 1;
    b.rx_seq = a.tx_seq;
    _ = a.write("wrap");
    a.poll(0, &w);
    w.deliver(b, 0, null);
    try expectRead(b, "wrap");
    b.poll(0, &w);
    w.deliver(a, 0, null);
    try testing.expect(a.flushed());
    try testing.expectEqual(2, a.tx_seq);
}
