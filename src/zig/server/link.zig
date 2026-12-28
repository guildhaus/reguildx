//! The game stream's reliable link over datagrams (docs/network.md, the transport): one connection's two byte
//! streams, ordered and complete, as deterministic lockstep over UDP sends its inputs
//! (https://gafferongames.com/post/deterministic_lockstep/): while the unacknowledged bytes fit one packet (the game's
//! messages), each byte goes in its packet and the next `copies - 1` (a tick apart at most), so a lost packet is
//! covered by the next one within a tick; all of them go again only when an ack is overdue. A backlog beyond one
//! packet (a city's fan-out) goes in packets of fixed offsets, as many in flight as the congestion window allows,
//! each again only when its ack is overdue by the measured round trip; the receiver keeps those that come after a
//! lost one. No sockets and no clock: the shell (shell.zig) and the game's side
//! (client.zig) feed it the datagrams and the ms, and send the packets `poll` makes.
//!
//! A packet: `Head` (head_len bytes, little-endian), then `len` bytes of the sender's stream from offset `seq`.
//! Offsets count from the connection's start in each direction and wrap at 2^32; `ack` is the count of the
//! receiver's stream bytes the sender holds; `stamp` and `echo` measure the round trip. A connection is its peer's
//! address and port and the `nonce` its connecting side drew: a packet of another nonce is not this connection's.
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
pub const version: u8 = 2;

pub const Kind = enum(u8) { connect = 1, data = 2, close = 3, query = 4, info = 5, _ };

/// a packet's bytes at most: below IPv6's minimum MTU (1280) less its and UDP's heads, so that no path fragments it
pub const packet_max = 1200;
pub const head_len = 28;
pub const data_max = packet_max - head_len;

/// each stream's buffer on either side: what is written and not yet acknowledged, what is received and not yet read
pub const capacity = 1 << 18;
/// the packets in flight at most, 1.5 MB/s at a round trip of 100 ms: a backlog beyond them (a city's fan-out) goes as
/// the acks come. Within them the congestion window (`Link.cwnd`) sets how many go
pub const window_packets = 128;
pub const window = window_packets * data_max;
/// the congestion window's first and least size, 190 KB/s at a round trip of 100 ms: a share of a home upload, which
/// a path's queue takes without a loss. A loss halves the window down to it, not below: the losses a path has at this
/// rate (a wireless hop, netsim's --loss) are no full queue, and a smaller window would cost the start its speed
pub const cwnd_min = 16;
/// a backlog's packets in one ms at most: a window that goes at once arrives at once, more than the peer's socket
/// buffer holds (Windows' 64 KB, 54 packets) between two pumps, and those past it are lost
pub const burst_packets = 16;

/// while the unacknowledged bytes fit one packet, a packet's new bytes go again in the next packets (`copies`), each
/// this long after the last when no other follows: a lost game message costs a tick, not a round trip. Every
/// unacknowledged byte in each packet each tick would send a message a round trip in ticks times (some 50 KB/s each
/// way at 100 ms, the game idle). In a backlog the first packet waits for its overdue ack as the others do: the
/// receiver cannot pass on the packets behind it before it comes, which then go again anyway
pub const resend_ms = frame.tick_ms;
/// while the unacknowledged bytes fit one packet, the sends of each byte: with two, a loss of both copies of a
/// game message (2% loss: one in 2500) would hold the stream a round trip and more, every message behind it too
pub const copies = 3;
/// a backlog's packets go again only when their ack is overdue: this much after their last send at least, beyond the
/// round trip's estimate (`Rtt`), so that one that arrived is not sent again
pub const overdue_margin_ms = frame.tick_ms;
/// the round trip assumed before the first measure: a long one on the internet, so that a backlog's packets do not go
/// again before their acks can be back
pub const rtt_initial_ms = 200;
/// the longest wait for an overdue ack, whatever the measures say, well within timeout_ms
pub const overdue_max_ms = 1000;
/// the sends `Link.lastSent` keeps: a round trip of 900 ms in sends a tick apart
const send_history = 64;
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
    /// the sender's ms at the send (its low 32 bits)
    stamp: u32 = 0,
    /// the stamp of the packet that last moved the sender's received stream on: its age when this packet arrives is
    /// a round trip
    echo: u32 = 0,

    pub fn encode(h: Head, out: *[head_len]u8) void {
        std.mem.writeInt(u32, out[0..4], magic, .little);
        out[4] = version;
        out[5] = @backingInt(h.kind);
        std.mem.writeInt(u16, out[6..8], h.len, .little);
        std.mem.writeInt(u32, out[8..12], h.nonce, .little);
        std.mem.writeInt(u32, out[12..16], h.ack, .little);
        std.mem.writeInt(u32, out[16..20], h.seq, .little);
        std.mem.writeInt(u32, out[20..24], h.stamp, .little);
        std.mem.writeInt(u32, out[24..28], h.echo, .little);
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
            .stamp = std.mem.readInt(u32, b[20..24], .little),
            .echo = std.mem.readInt(u32, b[24..28], .little),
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

/// The round trip's estimate (RFC 6298's smoothed mean and mean deviation) from the acks' echoes (RFC 7323's
/// timestamps): an ack that moves the stream on echoes the stamp of the copy that moved the peer's stream on, so that
/// a sample is that copy's round trip whatever went again, without Karn's ambiguity of which copy an ack answers.
pub const Rtt = struct {
    /// in 1/scale ms, so that the 1/8 and 1/4 steps do not round away a round trip's last milliseconds
    srtt: u32 = rtt_initial_ms * scale,
    rttvar: u32 = 0,
    measured: bool = false,

    const scale = 8;

    fn sample(r: *Rtt, ms: u32) void {
        const m = @as(u32, @min(ms, overdue_max_ms)) * scale;
        if (!r.measured) {
            r.measured = true;
            r.srtt = m;
            r.rttvar = m / 2;
            return;
        }
        const dev = if (m > r.srtt) m - r.srtt else r.srtt - m;
        r.rttvar = r.rttvar - r.rttvar / 4 + dev / 4;
        r.srtt = r.srtt - r.srtt / 8 + m / 8;
    }

    /// how long a packet waits for its ack after its last send while others are in flight
    pub fn overdue(r: Rtt) u64 {
        const wait = (r.srtt + @max(overdue_margin_ms * scale, 4 * r.rttvar)) / scale;
        return @min(wait, overdue_max_ms);
    }

    pub fn estimate(r: Rtt) u32 {
        return r.srtt / scale;
    }
};

/// New bytes of a send that go again: their first stream offset, and the sends they still owe.
const Owed = struct { seq: u32, left: u8 };

/// A send of stream bytes: its first offset and its ms (`Link.lastSent`).
const Send = struct { seq: u32, ms: u64 };

/// A packet kept for later: `len` 0 is a free place.
const Early = struct {
    seq: u32 = 0,
    len: u16 = 0,
    bytes: [data_max]u8 = undefined,
};

/// Datagrams and their bytes, heads included.
pub const Count = struct {
    sent: u64 = 0,
    sent_bytes: u64 = 0,
    /// of sent, the packets that went again for an overdue ack (a backlog's, or the game messages' after all their
    /// copies): each a loss, or a wait too short
    resent: u64 = 0,
    received: u64 = 0,
    received_bytes: u64 = 0,
};

/// A link as the network overview shows it (include/lnk.h LNKSTATS, include/netstats.h). The counts wrap at 2^32:
/// the overview reads their differences.
pub const Stats = extern struct {
    rtt_ms: u32,
    resent: u32,
    sent_bytes: u32,
    received_bytes: u32,
    /// since the peer's last packet: above keepalive_ms the path is stalling
    silent_ms: u32,
    window: u32,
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
    /// the stamp of the packet that last moved rx_seq on, each packet's echo
    rx_stamp: u32 = 0,
    /// packets that came past the next byte the stream needs (one before them was lost), until it comes
    early: [window_packets]Early = @splat(.{}),
    /// a packet with bytes came since the last packet went: the peer waits for the ack
    ack_owed: bool = false,
    /// the peer's close came: no bytes follow those received
    peer_closed: bool = false,
    heard_ms: u64,
    sent_ms: u64,
    /// the last send of each of the window's packets, cut at fixed stream offsets data_max apart, so that an ack
    /// within a packet leaves the bounds and send times of those behind it as they were
    sent_at: [window_packets]u64 = @splat(0),
    /// how far the first packet's cut lies before tx's first byte (its bytes acknowledged); 0 while the bytes in
    /// flight fit one packet, so that it holds them all
    cut: usize = 0,
    rtt: Rtt = .{},
    /// the congestion window in packets (RFC 5681): while the backlog fills it, each packet acknowledged adds one up to
    /// ssthresh (slow start, a doubling per round trip), then a window's packets add one; a loss halves it
    cwnd: u32 = cwnd_min,
    ssthresh: u32 = window_packets,
    /// the packets acknowledged toward congestion avoidance's next step
    grown: u32 = 0,
    /// the stream's offset past the bytes sent at the last loss: a packet before it that goes again is of that loss's
    /// window, which halves the window once
    recover: u32 = 0,
    /// while the bytes in flight fit one packet: the last sends' new bytes that go again, oldest first, each by its
    /// stream offset and the sends it still owes (each send carries them all)
    owed: [copies - 1]Owed = undefined,
    owed_n: usize = 0,
    /// while the bytes in flight fit one packet, the last sends' first stream offsets and times, newest at
    /// `sends_next - 1`: they all go again when the first one's last copy waits for its ack past `Rtt.overdue` (every
    /// copy of a packet lost)
    sends: [send_history]Send = undefined,
    sends_next: usize = 0,
    /// the ms of the last poll that sent a backlog's packets, and how many more it may send
    burst_ms: u64 = 0,
    burst_left: u32 = burst_packets,
    /// the packets since the connection began, for the trace (shell.zig): what the link costs on the network
    count: Count = .{},

    pub fn init(nonce: u32, now: u64) Link {
        return .{ .nonce = nonce, .heard_ms = now, .sent_ms = now };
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

    pub fn stats(l: *const Link, now: u64) Stats {
        return .{
            .rtt_ms = l.rtt.estimate(),
            .resent = @truncate(l.count.resent),
            .sent_bytes = @truncate(l.count.sent_bytes),
            .received_bytes = @truncate(l.count.received_bytes),
            .silent_ms = @intCast(@min(now -| l.heard_ms, std.math.maxInt(u32))),
            .window = l.cwnd,
        };
    }

    /// The peer's packet of this connection (its nonce the link's), with its data.
    pub fn receive(l: *Link, h: Head, data: []const u8, now: u64) void {
        std.debug.assert(h.nonce == l.nonce and data.len == h.len);
        l.heard_ms = now;
        l.count.received += 1;
        l.count.received_bytes += head_len + data.len;
        switch (h.kind) {
            .connect => l.ack_owed = true,
            .close => l.peer_closed = true,
            .data => {
                // an ack of bytes not yet sent, or of older ones (a late packet), says nothing new
                const acked = h.ack -% l.tx_seq;
                if (acked > 0 and acked <= l.tx_sent) l.acknowledge(acked, h.echo, now);
                if (data.len == 0) return;
                l.ack_owed = true;
                if (l.peer_closed) return;
                const before = l.rx_seq;
                l.take(h.seq, data);
                if (l.rx_seq != before) {
                    l.rx_stamp = h.stamp;
                    while (l.takeEarly()) {}
                } else if (h.seq -% l.rx_seq < window) l.keep(h.seq, data);
            },
            .query, .info, _ => {},
        }
    }

    /// The packet's bytes from the next one the stream needs, as many as rx has room for; none when it starts past
    /// it or ends before it (a duplicate).
    fn take(l: *Link, seq: u32, data: []const u8) void {
        const had = l.rx_seq -% seq;
        if (had >= data.len) return;
        const n = @min(data.len - had, l.rx.free());
        l.rx.push(data[had..][0..n]);
        l.rx_seq +%= @intCast(n);
    }

    /// A packet past the next byte into a free place (or that of a shorter copy from the same offset); none free,
    /// it is not kept.
    fn keep(l: *Link, seq: u32, data: []const u8) void {
        // at the next byte, rx had no room for it: it comes again as rx empties
        if (seq == l.rx_seq) return;
        var free: ?*Early = null;
        for (&l.early) |*e| {
            if (e.len > 0 and e.seq == seq) {
                if (e.len >= data.len) return;
                free = e;
                break;
            }
            if (e.len == 0 and free == null) free = e;
        }
        const e = free orelse return;
        e.* = .{ .seq = seq, .len = @intCast(data.len) };
        @memcpy(e.bytes[0..data.len], data);
    }

    /// The kept packets' bytes the stream now reaches; those it has passed are let go. true: the stream moved on.
    fn takeEarly(l: *Link) bool {
        var moved = false;
        for (&l.early) |*e| {
            if (e.len == 0) continue;
            const had = l.rx_seq -% e.seq;
            if (had >= window) continue;
            const before = l.rx_seq;
            l.take(e.seq, e.bytes[0..e.len]);
            if (l.rx_seq != before) moved = true;
            if (l.rx_seq -% e.seq >= e.len) e.len = 0;
        }
        return moved;
    }

    /// The peer holds the first `acked` bytes sent: they leave tx, the packets wholly acknowledged leave the window.
    fn acknowledge(l: *Link, acked: usize, echo: u32, now: u64) void {
        l.rtt.sample(@as(u32, @truncate(now)) -% echo);
        // a window the backlog does not fill says nothing of the path's room for a larger one (RFC 7661)
        const full = l.cut + l.tx.len > l.cwnd * data_max;
        const end = l.cut + acked;
        const done = end / data_max;
        if (done > 0) std.mem.copyForwards(u64, l.sent_at[0 .. l.sent_at.len - done], l.sent_at[done..]);
        l.cut = end % data_max;
        l.tx.drop(acked);
        l.tx_sent -= acked;
        l.tx_seq +%= @intCast(acked);
        if (full and done > 0) l.grow(@intCast(done));
    }

    fn grow(l: *Link, done: u32) void {
        if (l.cwnd < l.ssthresh) {
            l.cwnd = @min(l.cwnd + done, l.ssthresh);
            return;
        }
        l.grown += done;
        while (l.grown >= l.cwnd) {
            l.grown -= l.cwnd;
            l.cwnd = @min(l.cwnd + 1, window_packets);
        }
    }

    /// The backlog's packet at `start` (of tx) goes again, its ack overdue: a loss, unless an earlier loss's window
    /// holds it. true: the window is halved.
    fn lose(l: *Link, start: usize) bool {
        const before = l.recover -% (l.tx_seq +% @as(u32, @intCast(start)));
        if (before > 0 and before < 1 << 31) return false;
        l.recover = l.tx_seq +% @as(u32, @intCast(l.tx_sent));
        l.ssthresh = @max(l.cwnd / 2, cwnd_min);
        l.cwnd = l.ssthresh;
        l.grown = 0;
        return true;
    }

    /// The packets due now, each to sink.send(bytes): while the bytes in flight fit one packet, `pollMessages`; else
    /// each that holds bytes not sent before (behind the first, those alone: its others went in its last send, ahead
    /// of them on the path), within the congestion window, and each whose ack is overdue (`Rtt.overdue`), a loss
    /// (`lose`). Else the ack, when owed or for the keepalive.
    pub fn poll(l: *Link, now: u64, sink: anytype) void {
        const backlog = l.tx.len > data_max;
        if (!backlog and l.cut > 0) l.joinFirst();
        if (!backlog) {
            const quiet = !l.pollMessages(now, sink);
            if (quiet and (l.ack_owed or now -| l.sent_ms >= keepalive_ms)) l.send(now, 0, 0, sink);
            return;
        }
        var in_flight = @min(l.tx.len, l.cwnd * data_max - l.cut);
        const wait = if (backlog) l.rtt.overdue() else resend_ms;
        var sent = false;
        var start: usize = 0;
        if (now != l.burst_ms) {
            l.burst_ms = now;
            l.burst_left = burst_packets;
        }
        for (&l.sent_at, 1..) |*sent_ms, i| {
            if (start >= in_flight or (backlog and l.burst_left == 0)) break;
            const due = now -| sent_ms.* >= wait;
            // a packet not sent before (its send time of no packet, or of the one this slot held) is no loss
            const again = due and backlog and start < l.tx_sent;
            if (again and l.lose(start)) {
                in_flight = @min(in_flight, l.cwnd * data_max - l.cut);
                if (start >= in_flight) break;
            }
            const end = @min(i * data_max - l.cut, in_flight);
            const fresh = end > l.tx_sent;
            if (fresh or due) {
                const from = if (start > 0 and !due) @max(start, l.tx_sent) else start;
                l.send(now, from, end - from, sink);
                if (again) l.count.resent += 1;
                if (backlog) l.burst_left -= 1;
                sent_ms.* = now;
                sent = true;
            }
            start = end;
        }
        l.tx_sent = @max(l.tx_sent, @min(start, in_flight));
        if (!sent and (l.ack_owed or now -| l.sent_ms >= keepalive_ms)) l.send(now, 0, 0, sink);
    }

    /// The bytes in flight fit one packet (the game's messages): new bytes go with those of the last sends still owed,
    /// so that each goes `copies` times, in its send and the next ones, which come a tick later at most (resend_ms)
    /// when no new bytes come; when the last copy of the first unacknowledged byte waits for its ack past
    /// `Rtt.overdue`, all of them go, `copies` times again. true: a packet went.
    fn pollMessages(l: *Link, now: u64, sink: anytype) bool {
        const n = l.tx.len;
        if (n == 0) return false;
        const fresh = n > l.tx_sent;
        if (l.tx_sent > 0 and now -| l.lastSent(l.tx_seq) >= l.rtt.overdue()) {
            l.send(now, 0, n, sink);
            l.count.resent += 1;
            l.owed[0] = .{ .seq = l.tx_seq, .left = copies - 1 };
            l.owed_n = 1;
        } else if (fresh or (l.owed_n > 0 and now -| l.sent_at[0] >= resend_ms)) {
            var from = l.tx_sent;
            if (l.owed_n > 0) {
                const rel = l.owed[0].seq -% l.tx_seq;
                // an offset the acks have passed: every byte in flight is owed
                from = if (rel <= l.tx_sent) rel else 0;
            }
            l.send(now, from, n - from, sink);
            var kept: usize = 0;
            for (l.owed[0..l.owed_n]) |o| if (o.left > 1) {
                l.owed[kept] = .{ .seq = o.seq, .left = o.left - 1 };
                kept += 1;
            };
            l.owed_n = kept;
            if (fresh) {
                l.owed[l.owed_n] = .{ .seq = l.tx_seq +% @as(u32, @intCast(l.tx_sent)), .left = copies - 1 };
                l.owed_n += 1;
            }
        } else return false;
        l.tx_sent = n;
        // the last send of bytes, which the repeat's tick counts from: an ack alone between does not put it off
        l.sent_at[0] = now;
        return true;
    }

    /// The ms of the last send that carried the stream's byte `seq`, one sent while the bytes in flight fit one
    /// packet: its sends start at or before it from its first on (each send ends at the stream's end), so the newest
    /// that starts there. Older than the history, its oldest send's: later than the byte's, so its wait is no shorter.
    fn lastSent(l: *const Link, seq: u32) u64 {
        const n = @min(l.sends_next, send_history);
        for (0..n) |k| {
            const s = l.sends[(l.sends_next - 1 - k) % send_history];
            if (seq -% s.seq < 1 << 31) return s.ms;
        }
        return if (n > 0) l.sends[(l.sends_next - n) % send_history].ms else 0;
    }

    /// The bytes in flight fit one packet again: the first packet's cut moves to tx's first byte, so that the first
    /// packet holds them all, as a game message's loss needs (the next packet covers it).
    fn joinFirst(l: *Link) void {
        if (l.cut + l.tx_sent > data_max) l.sent_at[0] = @min(l.sent_at[0], l.sent_at[1]);
        l.cut = 0;
    }

    fn send(l: *Link, now: u64, at: usize, n: usize, sink: anytype) void {
        var buf: [packet_max]u8 = undefined;
        const h: Head = .{
            .kind = .data,
            .len = @intCast(n),
            .nonce = l.nonce,
            .ack = l.rx_seq,
            .seq = l.tx_seq +% @as(u32, @intCast(at)),
            .stamp = @truncate(now),
            .echo = l.rx_stamp,
        };
        h.encode(buf[0..head_len]);
        std.debug.assert(l.tx.copy(at, buf[head_len..][0..n]) == n);
        sink.send(buf[0 .. head_len + n]);
        if (n > 0) {
            l.sends[l.sends_next % send_history] = .{ .seq = h.seq, .ms = now };
            l.sends_next += 1;
        }
        l.count.sent += 1;
        l.count.sent_bytes += head_len + n;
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

/// A path between two links for the tests, one way: each packet arrives `delay_ms` after its send, unless it is lost
/// (`loss_pct` of all, or the first `lose_copies` of the data packets from stream offset `lose_seq`). With a rate, a
/// packet waits behind those still going; one that would wait more than queue_ms is lost (a router's full queue).
const Path = struct {
    const Packet = struct { due: u64, bytes: [packet_max]u8, len: usize };
    delay_ms: u64,
    now: u64 = 0,
    packets: std.ArrayList(Packet) = .empty,
    /// the data packets sent, every copy, and the stream bytes they carried
    data: usize = 0,
    bytes: usize = 0,
    rng: ?std.Random = null,
    loss_pct: u8 = 0,
    lose_seq: ?u32 = null,
    lose_copies: usize = 1,
    /// bytes a ms, 0: no limit
    rate: u64 = 0,
    busy: u64 = 0,
    queue_ms: u64 = 100,
    /// the packets the queue dropped
    dropped: usize = 0,

    fn send(p: *Path, b: []const u8) void {
        const h = Head.decode(b).?;
        if (h.len > 0) {
            p.data += 1;
            p.bytes += h.len;
        }
        if (p.lose_seq) |seq| if (h.len > 0 and h.seq == seq and p.lose_copies > 0) {
            p.lose_copies -= 1;
            return;
        };
        if (p.rng) |r| if (r.uintLessThan(u8, all_pct) < p.loss_pct) return;
        var due = p.now + p.delay_ms;
        if (p.rate > 0) {
            const at = @max(p.busy, p.now);
            if (at - p.now > p.queue_ms) {
                p.dropped += 1;
                return;
            }
            p.busy = at + (b.len + p.rate - 1) / p.rate;
            due = p.busy + p.delay_ms;
        }
        var k: Packet = .{ .due = due, .bytes = undefined, .len = b.len };
        @memcpy(k.bytes[0..b.len], b);
        p.packets.append(testing.allocator, k) catch unreachable;
    }

    /// The packets due by now to l, in sending order.
    fn deliver(p: *Path, l: *Link, now: u64) void {
        var i: usize = 0;
        while (i < p.packets.items.len) {
            if (p.packets.items[i].due > now) {
                i += 1;
                continue;
            }
            const k = p.packets.orderedRemove(i);
            const b = k.bytes[0..k.len];
            l.receive(Head.decode(b).?, b[head_len..], now);
        }
    }

    fn deinit(p: *Path) void {
        p.packets.deinit(testing.allocator);
    }

    const all_pct = 100;
};

/// a and b with a path each way, pumped every ms as the shell and the game's link are
const Pair = struct {
    a: *Link,
    b: *Link,
    to_b: Path,
    to_a: Path,
    now: u64 = 0,

    fn init(delay_ms: u64) !Pair {
        return .{ .a = try newLink(1), .b = try newLink(1), .to_b = .{ .delay_ms = delay_ms }, .to_a = .{
            .delay_ms = delay_ms,
        } };
    }

    fn deinit(p: *Pair) void {
        testing.allocator.destroy(p.a);
        testing.allocator.destroy(p.b);
        p.to_b.deinit();
        p.to_a.deinit();
    }

    fn step(p: *Pair) void {
        p.to_b.deliver(p.b, p.now);
        p.to_a.deliver(p.a, p.now);
        p.to_b.now = p.now;
        p.to_a.now = p.now;
        p.a.poll(p.now, &p.to_b);
        p.b.poll(p.now, &p.to_a);
        p.now += 1;
    }

    /// A game message both ways and its ack: the round trip is measured, nothing is in flight.
    fn settle(p: *Pair) !void {
        _ = try p.transfer(frame.Msg.max_len);
        while (!p.a.flushed()) p.step();
    }

    fn run(p: *Pair, ms: u64) void {
        const until = p.now + ms;
        while (p.now < until) p.step();
    }

    /// `total` bytes from a to b, written in game messages as a has room and read by b as they come; the ms it took
    fn transfer(p: *Pair, total: usize) !u64 {
        const start = p.now;
        var written: usize = 0;
        var got: usize = 0;
        while (got < total) {
            try testing.expect(p.now - start < std.time.ms_per_min);
            while (written < total) {
                var msg: [frame.Msg.max_len]u8 = undefined;
                const n = @min(msg.len, total - written);
                for (msg[0..n], written..) |*c, i| c.* = @truncate(i *% 13);
                if (!p.a.write(msg[0..n])) break;
                written += n;
            }
            p.step();
            var buf: [capacity]u8 = undefined;
            const n = p.b.read(&buf);
            for (buf[0..n], got..) |c, i| try testing.expectEqual(@as(u8, @truncate(i *% 13)), c);
            got += n;
        }
        return p.now - start;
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

test "each packet carries its new bytes and the last packets', so one that arrives covers the lost ones before it" {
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
    try testing.expectEqual(3, w.packets.items.len);
    try testing.expectEqual(head_len + "one,two,three".len, w.packets.items[2].len);
    // the first two lost
    w.deliver(b, 2, &.{2});
    try expectRead(b, "one,two,three");
}

test "a message goes copies times a tick apart, then again only when its last copy's ack is overdue" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    _ = a.write("lone");
    a.poll(0, &w);
    var t: u64 = 1;
    while (t < 1000) : (t += 1) a.poll(t, &w);
    const overdue = a.rtt.overdue();
    var data: usize = 0;
    for (w.packets.items) |k| data += @intFromBool(k.len > head_len);
    // its copies a tick apart, then after each last copy's overdue wait all of them again
    try testing.expectEqual((1000 - 1) / ((copies - 1) * resend_ms + overdue), a.count.resent);
    try testing.expectEqual(copies * (1 + a.count.resent), data);
    const h = Head.decode(w.packets.items[1].bytes[0..w.packets.items[1].len]).?;
    try testing.expectEqual(0, h.seq);
    try testing.expectEqual(4, h.len);
}

test "messages each tick: each byte goes copies times on a path without loss, all arrive, none goes for a stall" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    const sent = p.to_b.bytes;
    const resent = p.a.count.resent;
    var msg: [40]u8 = undefined;
    var written: usize = 0;
    var got: usize = 0;
    for (0..200) |k| {
        for (&msg, 0..) |*c, i| c.* = @truncate(k *% 7 +% i);
        try testing.expect(p.a.write(&msg));
        written += msg.len;
        p.run(resend_ms);
        var buf: [4096]u8 = undefined;
        got += p.b.read(&buf);
    }
    p.run(4 * delay);
    var buf: [4096]u8 = undefined;
    got += p.b.read(&buf);
    try testing.expectEqual(written, got);
    try testing.expectEqual(copies * written, p.to_b.bytes - sent);
    try testing.expectEqual(resent, p.a.count.resent);
}

test "a message whose copies are all lost goes again when its last copy's ack is overdue" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    p.to_b.lose_seq = p.a.tx_seq;
    p.to_b.lose_copies = copies;
    _ = p.a.write("all lost");
    const start = p.now;
    while (p.b.readable() == 0) {
        try testing.expect(p.now - start < 1000);
        p.step();
    }
    // its last copy ticks after the first, then a wait of overdue for its ack, and the way
    try testing.expect(p.now - start <= (copies - 1) * resend_ms + p.a.rtt.overdue() + delay + 2);
    try testing.expectEqual(1, p.a.count.resent);
    try expectRead(p.b, "all lost");
}

test "messages each tick under loss: every byte arrives in order at little more than copies times its bytes" {
    var prng: std.Random.DefaultPrng = .init(11);
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    p.to_b.rng = prng.random();
    p.to_a.rng = prng.random();
    p.to_b.loss_pct = 5;
    p.to_a.loss_pct = 5;
    try p.settle();
    const sent = p.to_b.bytes;
    var written: usize = 0;
    var got: usize = 0;
    for (0..500) |k| {
        var msg: [30]u8 = undefined;
        for (&msg, written..) |*c, i| c.* = @truncate(i *% 13);
        _ = k;
        try testing.expect(p.a.write(&msg));
        written += msg.len;
        p.run(resend_ms);
        var buf: [4096]u8 = undefined;
        const n = p.b.read(&buf);
        for (buf[0..n], got..) |c, i| try testing.expectEqual(@as(u8, @truncate(i *% 13)), c);
        got += n;
    }
    while (!p.a.flushed()) p.step();
    var buf: [4096]u8 = undefined;
    got += p.b.read(&buf);
    try testing.expectEqual(written, got);
    try testing.expect(p.to_b.bytes - sent < (2 * copies + 1) * written / 2);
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

test "a packet that starts past the stream's next byte is kept until the lost one before it comes" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    _ = a.write("ab");
    a.poll(0, &w);
    const lost = w.packets.items[0];
    // acknowledged, so the next packet starts after it; the ack's packet came, the data's was lost
    a.receive(.{ .kind = .data, .nonce = 1, .ack = 2 }, "", 0);
    w.packets.clearRetainingCapacity();
    _ = a.write("cd");
    a.poll(1, &w);
    w.deliver(b, 1, null);
    try testing.expectEqual(0, b.readable());
    w.packets.clearRetainingCapacity();
    w.send(lost.bytes[0..lost.len]);
    w.deliver(b, 2, null);
    try expectRead(b, "abcd");
}

test "a backlog beyond one packet goes in packets within the congestion window, the rest as the acks come" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    const b = try newLink(1);
    defer testing.allocator.destroy(b);
    var big: [(cwnd_min + 3) * data_max]u8 = undefined;
    for (&big, 0..) |*c, i| c.* = @truncate(i *% 31);
    try testing.expect(a.write(&big));
    a.poll(0, &w);
    try testing.expectEqual(cwnd_min, w.packets.items.len);
    for (w.packets.items) |p| try testing.expect(p.len <= packet_max);
    w.deliver(b, 0, null);
    try testing.expectEqual(cwnd_min * data_max, b.readable());
    b.poll(1, &w);
    w.deliver(a, 1, null);
    // the backlog filled the window: its acknowledged packets add as many (slow start)
    try testing.expectEqual(2 * cwnd_min, a.cwnd);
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

test "the round trip is the age of the stamp an ack echoes: the copy that arrived, not the first send" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try testing.expectEqual(rtt_initial_ms + overdue_margin_ms, p.a.rtt.overdue());
    p.to_b.lose_seq = 0;
    _ = p.a.write("lost once");
    p.run(4 * delay);
    try expectRead(p.b, "lost once");
    // the first copy lost, the repeat a tick later arrived: its round trip, not the tick more
    try testing.expectEqual(2 * delay, p.a.rtt.estimate());
    var r: Rtt = .{};
    for (0..100) |_| r.sample(2 * delay);
    try testing.expectEqual(2 * delay + overdue_margin_ms, r.overdue());
    r.sample(std.math.maxInt(u32));
    try testing.expect(r.overdue() <= overdue_max_ms);
}

test "under latency a backlog's packets go once each: none goes again before its ack can be back" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    const sent = p.to_b.data;
    const total = 40 * data_max;
    _ = try p.transfer(total);
    try testing.expectEqual(total / data_max, p.to_b.data - sent);
}

test "a backlog's first packet lost: the window goes again once its ack is overdue, about a round trip" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    var big: [cwnd_min * data_max]u8 = undefined;
    for (&big, 0..) |*c, i| c.* = @truncate(i *% 31);
    p.to_b.lose_seq = p.a.tx_seq;
    try testing.expect(p.a.write(&big));
    const sent = p.to_b.data;
    p.run(p.a.rtt.overdue());
    // the packets behind it came and are kept; none went again
    try testing.expectEqual(cwnd_min, p.to_b.data - sent);
    try testing.expectEqual(0, p.b.readable());
    p.run(2 * delay + overdue_margin_ms);
    var got: [big.len]u8 = undefined;
    try testing.expectEqual(big.len, p.b.read(&got));
    try testing.expectEqualSlices(u8, &big, &got);
    try testing.expectEqual(2 * cwnd_min, p.to_b.data - sent);
    try testing.expectEqual(cwnd_min, p.a.count.resent);
}

test "a lost packet behind the first goes again about a round trip after it; the stream waits for it alone" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    var big: [cwnd_min * data_max]u8 = undefined;
    for (&big, 0..) |*c, i| c.* = @truncate(i *% 31);
    const lost = 5;
    p.to_b.lose_seq = p.a.tx_seq +% lost * data_max;
    try testing.expect(p.a.write(&big));
    p.run(2 * delay);
    try testing.expectEqual(lost * data_max, p.b.readable());
    p.run(p.a.rtt.overdue() + delay);
    try testing.expectEqual(big.len, p.b.readable());
    var got: [big.len]u8 = undefined;
    _ = p.b.read(&got);
    try testing.expectEqualSlices(u8, &big, &got);
}

test "under latency and loss every byte arrives in order, at a cost of the lost packets, not of the round trip" {
    var prng: std.Random.DefaultPrng = .init(7);
    const delay = 50;
    const loss_pct = 5;
    var p = try Pair.init(delay);
    defer p.deinit();
    p.to_b.rng = prng.random();
    p.to_a.rng = prng.random();
    p.to_b.loss_pct = loss_pct;
    p.to_a.loss_pct = loss_pct;
    const total = 200 * data_max;
    _ = try p.transfer(total);
    // the old rule's every unacknowledged byte each tick sent each one about a round trip in ticks times
    try testing.expect(p.to_b.bytes < 2 * total);
}

test "slow start: the window doubles each round trip to the most while nothing is lost, each packet going once" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    const sent = p.to_b.data;
    const packets = 1000;
    const ms = try p.transfer(packets * data_max);
    try testing.expectEqual(window_packets, p.a.cwnd);
    try testing.expectEqual(packets, p.to_b.data - sent);
    try testing.expectEqual(0, p.a.count.resent);
    // a doubling each round trip from cwnd_min to the most, then the most each round trip; the first window's rate
    // would take more than six seconds
    try testing.expect(ms < (3 + packets / window_packets + 2) * 2 * delay);
}

test "game messages and a backlog within the window leave the window as it is: they say nothing of a larger one" {
    var p = try Pair.init(50);
    defer p.deinit();
    for (0..50) |_| try p.settle();
    _ = try p.transfer(cwnd_min * data_max / 2);
    try testing.expectEqual(cwnd_min, p.a.cwnd);
}

test "a loss halves the window once, though the packets behind it go again; the window halves down to its least" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    try p.settle();
    _ = try p.transfer(1000 * data_max);
    try testing.expectEqual(window_packets, p.a.cwnd);
    while (!p.a.flushed()) p.step();
    var big: [window]u8 = undefined;
    for (&big, 0..) |*c, i| c.* = @truncate(i *% 31);
    p.to_b.lose_seq = p.a.tx_seq;
    try testing.expect(p.a.write(&big));
    while (!p.a.flushed()) p.step();
    try expectRead(p.b, &big);
    try testing.expect(p.a.count.resent > 1);
    try testing.expectEqual(window_packets / 2, p.a.ssthresh);
    try testing.expect(p.a.cwnd >= window_packets / 2 and p.a.cwnd < window_packets);
    var prng: std.Random.DefaultPrng = .init(3);
    p.to_b.rng = prng.random();
    p.to_b.loss_pct = 20;
    _ = try p.transfer(500 * data_max);
    try testing.expectEqual(cwnd_min, p.a.ssthresh);
    try testing.expect(p.a.cwnd >= cwnd_min);
}

test "a backlog's packets go burst_packets a ms at most, the window's others in the ms after" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    a.cwnd = window_packets;
    var big: [(2 * burst_packets + 3) * data_max]u8 = @splat(7);
    try testing.expect(a.write(&big));
    a.poll(0, &w);
    a.poll(0, &w);
    try testing.expectEqual(burst_packets, w.packets.items.len);
    a.poll(1, &w);
    try testing.expectEqual(2 * burst_packets, w.packets.items.len);
    a.poll(2, &w);
    try testing.expectEqual(2 * burst_packets + 3, w.packets.items.len);
}

test "a path slower than the window: the transfer goes near its rate, its full queue's losses cost few resends" {
    const delay = 50;
    var p = try Pair.init(delay);
    defer p.deinit();
    // 500 KB/s, a third of the window's rate at this round trip, a queue of 100 ms
    const rate = 500;
    p.to_b.rate = rate;
    p.to_a.rate = rate;
    try p.settle();
    const total = 600 * data_max;
    const ms = try p.transfer(total);
    try testing.expect(p.to_b.dropped > 0);
    try testing.expect(ms < 2 * total / rate + 4 * delay);
    try testing.expect(p.to_b.bytes < total + total / 2);
}

test "fresh bytes behind the first packet go alone: its earlier bytes went in its last send" {
    var w: Wire = .{};
    defer w.deinit();
    const a = try newLink(1);
    defer testing.allocator.destroy(a);
    var big: [data_max + 10]u8 = @splat(1);
    _ = a.write(&big);
    a.poll(0, &w);
    try testing.expectEqual(2, w.packets.items.len);
    w.packets.clearRetainingCapacity();
    _ = a.write("more");
    a.poll(1, &w);
    try testing.expectEqual(1, w.packets.items.len);
    const h = Head.decode(w.packets.items[0].bytes[0..w.packets.items[0].len]).?;
    try testing.expectEqual(data_max + 10, h.seq);
    try testing.expectEqual(4, h.len);
}

test "a byte's last send is the newest send that starts at or before it; past the history, the oldest kept" {
    const l = try newLink(1);
    defer testing.allocator.destroy(l);
    try testing.expectEqual(0, l.lastSent(0));
    // sends from offsets 0, 0, 10, 10, 25 at ms 1 to 5
    for ([_]u32{ 0, 0, 10, 10, 25 }, 1..) |seq, ms| {
        l.sends[l.sends_next % send_history] = .{ .seq = seq, .ms = ms };
        l.sends_next += 1;
    }
    try testing.expectEqual(2, l.lastSent(5));
    try testing.expectEqual(4, l.lastSent(10));
    try testing.expectEqual(5, l.lastSent(30));
    for (0..send_history) |k| {
        l.sends[l.sends_next % send_history] = .{ .seq = 100, .ms = 10 + k };
        l.sends_next += 1;
    }
    try testing.expectEqual(10, l.lastSent(50));
    // the offsets wrap: one just below 2^32 is before 3
    l.sends[l.sends_next % send_history] = .{ .seq = std.math.maxInt(u32) - 1, .ms = 99 };
    l.sends_next += 1;
    try testing.expectEqual(99, l.lastSent(3));
}
