//! The host's port forwarding (docs/lockstep.md, playing over the internet): while the server runs, the router
//! forwards the game port's UDP to this PC by UPnP IGD, so that players on the internet can join by address. The
//! steps, without sockets or threads: a backend (upnp.zig on miniupnpc, a fake in the tests) talks to the router,
//! upnp.zig's thread calls `start`, `renew` and `stop`.
//!
//! The forwarding has a lease, renewed at half its time, so that a crashed game's forwarding ends by itself; a router
//! that takes only permanent ones (UPnP error 725) gets one, which only `stop` removes. The external port is the game
//! port, or the next free one when another PC holds it (718).

const std = @import("std");

/// what the host's game shows (include/srv.h SRVPORTMAP.state)
pub const State = enum(c_int) {
    /// not asked: [Network] UPnP=0 or NOUPNP
    off = 0,
    searching = 1,
    /// forwarded: others join at the external address and port
    open = 2,
    /// no UPnP router answered
    no_router = 3,
    /// the router answered and did not forward (Status.err says why)
    refused = 4,
    /// the router's own internet address is private (a second router, carrier-grade NAT): a forwarding would not
    /// reach this PC
    private_wan = 5,
};

/// the UPnP IGD errors the steps tell apart (WANIPConnection's AddPortMapping)
pub const err_conflict = 718;
pub const err_permanent_only = 725;

/// the lease asked for, in s; long enough that a renewal missed (a busy router) does not end it at once
pub const lease_s = 3600;
/// ports after the game port tried as the external one when other PCs hold it
pub const conflict_tries = 8;
/// an IP address as text with its 0, IPv6's longest included (INET6_ADDRSTRLEN)
pub const ip_max = 46;

pub const Found = enum { none, igd, private_wan };

pub const Status = struct {
    state: State = .off,
    /// the router's internet address ("" while unknown)
    external_ip: [ip_max]u8 = @splat(0),
    external_port: u16 = 0,
    /// the router's last error code (UPnP, or miniupnpc's below 0), 0 none
    err: i32 = 0,

    pub fn ip(s: *const Status) []const u8 {
        return std.mem.sliceTo(&s.external_ip, 0);
    }
};

/// The steps over a backend B with:
///   discover() Found                         the router (within its own timeout)
///   externalIp(out: *[ip_max]u8) bool        its internet address as text
///   add(ext: u16, port: u16, lease: u32) i32 forward ext's UDP to this PC's port; 0 done, else the error
///   delete(ext: u16) i32                     end the forwarding of ext
///   log(text: []const u8) void               a line for the game's logs
pub fn Mapper(comptime B: type) type {
    return struct {
        const M = @This();

        backend: *B,
        port: u16,
        lease: u32 = lease_s,
        status: Status = .{ .state = .searching },
        /// the external port the router last forwarded: renewed, and removed at the stop, even after a renewal it
        /// refused (a router that does not answer for a while)
        held: ?u16 = null,

        pub fn init(backend: *B, port: u16) M {
            return .{ .backend = backend, .port = port };
        }

        /// The router found, its address read, the forwarding made.
        pub fn start(m: *M) void {
            switch (m.backend.discover()) {
                .none => {
                    m.status.state = .no_router;
                    m.log("upnp: no router answered; forward UDP port {d} to this PC by hand", .{m.port});
                    return;
                },
                .private_wan => {
                    _ = m.backend.externalIp(&m.status.external_ip);
                    m.status.state = .private_wan;
                    m.log("upnp: the router's internet address {s} is private: no forwarding", .{m.status.ip()});
                    return;
                },
                .igd => {},
            }
            if (!m.backend.externalIp(&m.status.external_ip)) m.status.external_ip = @splat(0);
            m.map();
        }

        /// The lease renewed; a forwarding the router lost (a restart) or refused to renew is made again.
        pub fn renew(m: *M) void {
            const ext = m.held orelse return;
            if (m.status.state == .open) {
                const code = m.backend.add(ext, m.port, m.lease);
                if (code == 0) return;
                m.log("upnp: renewal of port {d} failed ({d}), forwards again", .{ ext, code });
            }
            m.map();
        }

        /// The forwarding ended.
        pub fn stop(m: *M) void {
            const ext = m.held orelse return;
            const code = m.backend.delete(ext);
            m.log("upnp: forwarding of port {d} removed ({d})", .{ ext, code });
            m.held = null;
            m.status.state = .off;
        }

        /// the renewal's period in ms; null: a permanent forwarding, or none
        pub fn renewMs(m: *const M) ?u64 {
            if (m.held == null or m.lease == 0) return null;
            return @as(u64, m.lease) * std.time.ms_per_s / 2;
        }

        fn map(m: *M) void {
            var ext = m.port;
            var tries: u32 = 0;
            while (true) {
                const code = m.backend.add(ext, m.port, m.lease);
                if (code == 0) {
                    m.status.state = .open;
                    m.status.external_port = ext;
                    m.held = ext;
                    m.status.err = 0;
                    m.log("upnp: UDP port {d} forwarded to this PC's port {d} (lease {d} s, 0 permanent), " ++
                        "internet address {s}", .{ ext, m.port, m.lease, m.status.ip() });
                    return;
                }
                if (code == err_permanent_only and m.lease != 0) {
                    m.lease = 0;
                    continue;
                }
                tries += 1;
                if (code != err_conflict or tries == conflict_tries or ext == std.math.maxInt(u16)) {
                    m.status.state = .refused;
                    m.status.err = code;
                    m.log("upnp: the router refused to forward UDP port {d} ({d}); forward it to this PC by hand", .{
                        ext, code,
                    });
                    return;
                }
                ext += 1;
            }
        }

        fn log(m: *M, comptime fmt: []const u8, args: anytype) void {
            var buf: [256]u8 = undefined;
            m.backend.log(std.fmt.bufPrint(&buf, fmt, args) catch buf[0..]);
        }
    };
}

const testing = std.testing;

/// A router for the tests: answers as set, records the forwardings
const Fake = struct {
    found: Found = .igd,
    ip: []const u8 = "203.0.113.5",
    /// external ports other PCs hold
    taken: []const u16 = &.{},
    permanent_only: bool = false,
    refuse: i32 = 0,
    /// the forwarding this PC holds: its external port and lease
    held: ?struct { ext: u16, lease: u32 } = null,
    adds: u32 = 0,
    lines: u32 = 0,

    pub fn discover(f: *Fake) Found {
        return f.found;
    }

    pub fn externalIp(f: *Fake, out: *[ip_max]u8) bool {
        out.* = @splat(0);
        @memcpy(out[0..f.ip.len], f.ip);
        return true;
    }

    pub fn add(f: *Fake, ext: u16, port: u16, lease: u32) i32 {
        _ = port;
        f.adds += 1;
        if (f.refuse != 0) return f.refuse;
        if (std.mem.indexOfScalar(u16, f.taken, ext) != null) return err_conflict;
        if (f.permanent_only and lease != 0) return err_permanent_only;
        f.held = .{ .ext = ext, .lease = lease };
        return 0;
    }

    pub fn delete(f: *Fake, ext: u16) i32 {
        const h = f.held orelse return 714;
        if (h.ext != ext) return 714;
        f.held = null;
        return 0;
    }

    pub fn log(f: *Fake, text: []const u8) void {
        std.debug.assert(text.len > 0);
        f.lines += 1;
    }
};

test "the game port forwarded with a lease, its address read; renewed; removed at the stop" {
    var f: Fake = .{};
    var m = Mapper(Fake).init(&f, 7531);
    m.start();
    try testing.expectEqual(State.open, m.status.state);
    try testing.expectEqual(7531, m.status.external_port);
    try testing.expectEqualStrings("203.0.113.5", m.status.ip());
    try testing.expectEqual(lease_s, f.held.?.lease);
    try testing.expectEqual(lease_s * std.time.ms_per_s / 2, m.renewMs().?);
    m.renew();
    try testing.expectEqual(2, f.adds);
    try testing.expectEqual(State.open, m.status.state);
    m.stop();
    try testing.expectEqual(null, f.held);
    try testing.expectEqual(State.off, m.status.state);
}

test "a port other PCs hold: the next free one; all of them held: refused" {
    var f: Fake = .{ .taken = &.{ 7531, 7532 } };
    var m = Mapper(Fake).init(&f, 7531);
    m.start();
    try testing.expectEqual(State.open, m.status.state);
    try testing.expectEqual(7533, m.status.external_port);

    const all = [_]u16{ 7531, 7532, 7533, 7534, 7535, 7536, 7537, 7538, 7539 };
    var g: Fake = .{ .taken = &all };
    var n = Mapper(Fake).init(&g, 7531);
    n.start();
    try testing.expectEqual(State.refused, n.status.state);
    try testing.expectEqual(err_conflict, n.status.err);
    try testing.expectEqual(conflict_tries, g.adds);
    n.stop();
    try testing.expectEqual(State.refused, n.status.state);
}

test "a router of permanent forwardings only: one without a lease, never renewed" {
    var f: Fake = .{ .permanent_only = true };
    var m = Mapper(Fake).init(&f, 7531);
    m.start();
    try testing.expectEqual(State.open, m.status.state);
    try testing.expectEqual(0, f.held.?.lease);
    try testing.expectEqual(null, m.renewMs());
}

test "no router, a private internet address, a refusal: no forwarding, the reason kept" {
    var none: Fake = .{ .found = .none };
    var a = Mapper(Fake).init(&none, 7531);
    a.start();
    try testing.expectEqual(State.no_router, a.status.state);
    try testing.expectEqual(0, none.adds);

    var private: Fake = .{ .found = .private_wan, .ip = "100.64.0.7" };
    var b = Mapper(Fake).init(&private, 7531);
    b.start();
    try testing.expectEqual(State.private_wan, b.status.state);
    try testing.expectEqualStrings("100.64.0.7", b.status.ip());
    try testing.expectEqual(0, private.adds);

    const not_authorized = 606;
    var refusing: Fake = .{ .refuse = not_authorized };
    var c = Mapper(Fake).init(&refusing, 7531);
    c.start();
    try testing.expectEqual(State.refused, c.status.state);
    try testing.expectEqual(not_authorized, c.status.err);
    try testing.expectEqual(null, c.renewMs());
}

test "a renewal the router refuses for a while: tried again at the next, removed at the stop meanwhile" {
    var f: Fake = .{};
    var m = Mapper(Fake).init(&f, 7531);
    m.start();
    const http_error = -3;
    f.refuse = http_error;
    m.renew();
    try testing.expectEqual(State.refused, m.status.state);
    try testing.expect(m.renewMs() != null);
    f.refuse = 0;
    m.renew();
    try testing.expectEqual(State.open, m.status.state);
    try testing.expectEqual(7531, m.status.external_port);
    f.refuse = http_error;
    m.renew();
    m.stop();
    try testing.expectEqual(null, f.held);
    try testing.expectEqual(null, m.renewMs());
}

test "a renewal the router no longer knows (a restart that gave the port away): forwarded again on the next" {
    var f: Fake = .{};
    var m = Mapper(Fake).init(&f, 7531);
    m.start();
    f.taken = &.{7531};
    f.held = null;
    m.renew();
    try testing.expectEqual(State.open, m.status.state);
    try testing.expectEqual(7532, m.status.external_port);
}
