//! The host's port forwarding on miniupnpc (portmap.zig's steps, docs/lockstep.md): a thread of its own from the
//! server's start to its stop, as finding the router and its answers take seconds that neither the game nor the
//! server's tick may wait. Its status and its log lines are read on the game's thread (srv_c.zig), which writes the
//! lines into the game's logs.
//!
//! miniupnpc (build.zig.zon, built with the game) uses Winsock itself; SDL3_net's NET_Init, which srv_Start calls
//! before this thread starts and srv_Stop ends after it, has started it. On Windows its search sends on the
//! interface of the default route (GetBestRoute), not on the first one, which may be a virtual adapter's.

const std = @import("std");
const sdl = @import("sdl.zig");
const portmap = @import("portmap.zig");
const c = @import("miniupnpc");

/// how long the search waits for the routers' answers
const discover_ms = 2000;
/// the search's multicast hops: the router is the next one (miniupnpc's recommendation)
const discover_ttl = 2;
/// the forwarding's description in the router's list
const description = "reguildx";
const protocol = "UDP";

/// a router's description URL in place of the search: upnp_check's, for a router of its own on this PC
pub var description_url: ?[*:0]const u8 = null;

/// The router miniupnpc found: its URLs and services, and this PC's address towards it.
const Router = struct {
    urls: c.struct_UPNPUrls = std.mem.zeroes(c.struct_UPNPUrls),
    data: c.struct_IGDdatas = std.mem.zeroes(c.struct_IGDdatas),
    lan: [portmap.ip_max]u8 = @splat(0),
    found: bool = false,

    pub fn discover(r: *Router) portmap.Found {
        if (description_url) |url| {
            r.found = c.UPNP_GetIGDFromUrl(url, &r.urls, &r.data, &r.lan, r.lan.len) != 0;
            return if (r.found) .igd else .none;
        }
        var err: c_int = 0;
        const devices = c.upnpDiscover(discover_ms, null, null, c.UPNP_LOCAL_PORT_ANY, 0, discover_ttl, &err);
        if (devices == null) return .none;
        defer c.freeUPNPDevlist(devices);
        var wan: [portmap.ip_max]u8 = @splat(0);
        const kind = c.UPNP_GetValidIGD(devices, &r.urls, &r.data, &r.lan, r.lan.len, &wan, wan.len);
        if (kind == c.UPNP_NO_IGD) return .none;
        r.found = true;
        return switch (kind) {
            c.UPNP_CONNECTED_IGD, c.UPNP_DISCONNECTED_IGD => .igd,
            c.UPNP_PRIVATEIP_IGD => .private_wan,
            else => .none,
        };
    }

    pub fn externalIp(r: *Router, out: *[portmap.ip_max]u8) bool {
        out.* = @splat(0);
        return c.UPNP_GetExternalIPAddress(r.urls.controlURL, &r.data.first.servicetype, out) == 0 and out[0] != 0;
    }

    pub fn add(r: *Router, ext: u16, port: u16, lease: u32) i32 {
        var e: Num = .{};
        var p: Num = .{};
        var l: Num = .{};
        const service = &r.data.first.servicetype;
        return c.UPNP_AddPortMapping(
            r.urls.controlURL,
            service,
            e.of(ext),
            p.of(port),
            &r.lan,
            description,
            protocol,
            null,
            l.of(lease),
        );
    }

    pub fn delete(r: *Router, ext: u16) i32 {
        var e: Num = .{};
        return c.UPNP_DeletePortMapping(r.urls.controlURL, &r.data.first.servicetype, e.of(ext), protocol, null);
    }

    pub fn log(_: *Router, text: []const u8) void {
        logLine(text);
    }

    fn deinit(r: *Router) void {
        if (r.found) c.FreeUPNPUrls(&r.urls);
    }
};

/// a number as miniupnpc's arguments take it, text
const Num = struct {
    buf: [16]u8 = undefined,

    fn of(n: *Num, v: u32) [*:0]const u8 {
        return (std.fmt.bufPrintSentinel(&n.buf, "{d}", .{v}, 0) catch unreachable).ptr;
    }
};

/// the log lines the game's thread has not taken yet; older ones go when it falls behind
const log_lines = 8;
pub const line_max = 256;

/// The thread's state, under `lock`.
var lock: ?*sdl.SDL_Mutex = null;
var wake: ?*sdl.SDL_Condition = null;
var thread: ?*sdl.SDL_Thread = null;
var quit = false;
var status: portmap.Status = .{};
/// counts the status's changes, so that the game redraws only then
var changes: u32 = 0;
var lines: [log_lines][line_max]u8 = undefined;
var lines_head: usize = 0;
var lines_len: usize = 0;
var game_port: u16 = 0;

/// Starts the forwarding of the game port port_to_forward; the status is `searching` until the router has answered.
/// SDL3_net runs. false: no thread (the status stays off).
pub fn start(port_to_forward: u16) bool {
    stop();
    if (lock != null) release();
    lock = sdl.SDL_CreateMutex() orelse return false;
    wake = sdl.SDL_CreateCondition() orelse {
        release();
        return false;
    };
    quit = false;
    game_port = port_to_forward;
    lines_len = 0;
    setStatus(.{ .state = .searching });
    thread = sdl.SDL_CreateThreadRuntime(run, "upnp", null, null, null) orelse {
        setStatus(.{});
        release();
        return false;
    };
    return true;
}

/// Ends the forwarding and waits for the thread (at most the router's answer to the removal, or the search under
/// way). Nothing when none runs.
pub fn stop() void {
    const t = thread orelse return;
    sdl.SDL_LockMutex(lock.?);
    quit = true;
    sdl.SDL_BroadcastCondition(wake.?);
    sdl.SDL_UnlockMutex(lock.?);
    sdl.SDL_WaitThread(t, null);
    thread = null;
}

/// The status and its change count.
pub fn read(out: *portmap.Status) u32 {
    const l = lock orelse {
        out.* = status;
        return changes;
    };
    sdl.SDL_LockMutex(l);
    defer sdl.SDL_UnlockMutex(l);
    out.* = status;
    return changes;
}

/// The oldest log line not yet taken into out (its 0 included); false: none.
pub fn takeLine(out: *[line_max]u8) bool {
    const l = lock orelse return false;
    sdl.SDL_LockMutex(l);
    defer sdl.SDL_UnlockMutex(l);
    if (lines_len == 0) return false;
    out.* = lines[lines_head];
    lines_head = (lines_head + 1) % log_lines;
    lines_len -= 1;
    return true;
}

/// The lock and condition freed, once the game's thread has taken the last lines (srv_Stop).
pub fn release() void {
    std.debug.assert(thread == null);
    sdl.SDL_DestroyCondition(wake);
    sdl.SDL_DestroyMutex(lock);
    wake = null;
    lock = null;
}

fn setStatus(s: portmap.Status) void {
    if (lock) |l| sdl.SDL_LockMutex(l);
    defer if (lock) |l| sdl.SDL_UnlockMutex(l);
    status = s;
    changes +%= 1;
}

fn logLine(text: []const u8) void {
    sdl.SDL_LockMutex(lock.?);
    defer sdl.SDL_UnlockMutex(lock.?);
    if (lines_len == log_lines) {
        lines_head = (lines_head + 1) % log_lines;
        lines_len -= 1;
    }
    const at = &lines[(lines_head + lines_len) % log_lines];
    const n = @min(text.len, line_max - 1);
    @memcpy(at[0..n], text[0..n]);
    at[n] = 0;
    lines_len += 1;
}

/// true: stop asked
fn waitQuit(ms: ?u64) bool {
    sdl.SDL_LockMutex(lock.?);
    defer sdl.SDL_UnlockMutex(lock.?);
    if (!quit) {
        const timeout: i32 = if (ms) |m| @intCast(@min(m, std.math.maxInt(i32))) else wait_forever;
        _ = sdl.SDL_WaitConditionTimeout(wake.?, lock.?, timeout);
    }
    return quit;
}

const wait_forever: i32 = -1;

fn run(_: ?*anyopaque) callconv(.c) c_int {
    var router: Router = .{};
    defer router.deinit();
    var m = portmap.Mapper(Router).init(&router, game_port);
    m.start();
    setStatus(m.status);
    while (!waitQuit(m.renewMs())) {
        m.renew();
        setStatus(m.status);
    }
    m.stop();
    setStatus(m.status);
    return 0;
}
