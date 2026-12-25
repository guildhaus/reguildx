//! `zig build upnp -- [PORT [URL]]`: checks this PC's router with the host's port forwarding (upnp.zig) as the game
//! runs it: forwards UDP PORT (default check_port, not the game's, so that a game on this PC is not disturbed),
//! confirms the router lists it, removes it and confirms it is gone. URL: the description of a router to take in
//! place of the search's (a test router on this PC). Exit code 0: the router forwarded and removed, or no router or
//! a refusal (said why); 1: the forwarding is still listed after its removal; 2: an error.

const std = @import("std");
const sdl = @import("sdl.zig");
const portmap = @import("portmap.zig");
const upnp = @import("upnp.zig");
const c = @import("miniupnpc");

const check_port = 47531;
/// the router's answer to the search and the forwarding take seconds; beyond this it is stuck
const answer_timeout_ms = 20_000;
const poll_ms = 100;
/// the router's answer for a forwarding it does not list (NoSuchEntryInArray)
const err_no_such_entry = 714;
const discover_ms = 2000;
const discover_ttl = 2;

pub fn main(init: std.process.Init) !u8 {
    const args = try init.minimal.args.toSlice(init.arena.allocator());
    const port: u16 = if (args.len > 1) try std.fmt.parseInt(u16, args[1], 10) else check_port;
    if (args.len > 2) upnp.description_url = args[2];
    if (!sdl.NET_Init()) {
        std.debug.print("upnp: SDL3_net does not start\n", .{});
        return 2;
    }
    defer sdl.NET_Quit();
    if (!upnp.start(port)) {
        std.debug.print("upnp: no thread\n", .{});
        return 2;
    }
    var s: portmap.Status = .{};
    const start = sdl.SDL_GetTicks();
    while (true) {
        _ = upnp.read(&s);
        printLines();
        if (s.state != .searching or sdl.SDL_GetTicks() - start > answer_timeout_ms) break;
        sdl.SDL_DelayNS(poll_ms * sdl.SDL_NS_PER_MS);
    }
    std.debug.print("upnp: state {t}, internet address {s}, external port {d}, error {d}\n", .{
        s.state, s.ip(), s.external_port, s.err,
    });
    const listed_before = if (s.state == .open) list(s.external_port) else null;
    upnp.stop();
    printLines();
    upnp.release();
    if (s.state != .open) return 0;
    if (listed_before != true) std.debug.print("upnp: the router did not list the forwarding\n", .{});
    return if (list(s.external_port) == false) 0 else 1;
}

fn printLines() void {
    var line: [upnp.line_max]u8 = undefined;
    while (upnp.takeLine(&line)) std.debug.print("{s}\n", .{std.mem.sliceTo(&line, 0)});
}

/// Whether the router lists the UDP forwarding of ext (GetSpecificPortMappingEntry); null: no answer.
fn list(ext: u16) ?bool {
    var urls = std.mem.zeroes(c.struct_UPNPUrls);
    var data = std.mem.zeroes(c.struct_IGDdatas);
    var lan: [portmap.ip_max]u8 = @splat(0);
    var wan: [portmap.ip_max]u8 = @splat(0);
    if (upnp.description_url) |url| {
        if (c.UPNP_GetIGDFromUrl(url, &urls, &data, &lan, lan.len) == 0) return null;
    } else {
        var err: c_int = 0;
        const devices = c.upnpDiscover(discover_ms, null, null, c.UPNP_LOCAL_PORT_ANY, 0, discover_ttl, &err) orelse
            return null;
        defer c.freeUPNPDevlist(devices);
        if (c.UPNP_GetValidIGD(devices, &urls, &data, &lan, lan.len, &wan, wan.len) == c.UPNP_NO_IGD) return null;
    }
    defer c.FreeUPNPUrls(&urls);
    var ext_text: [8]u8 = undefined;
    const e = std.fmt.bufPrintSentinel(&ext_text, "{d}", .{ext}, 0) catch unreachable;
    var client: [64]u8 = @splat(0);
    var port: [8]u8 = @splat(0);
    var desc: [96]u8 = @splat(0);
    var enabled: [8]u8 = @splat(0);
    var lease: [16]u8 = @splat(0);
    const service = &data.first.servicetype;
    const code = c.UPNP_GetSpecificPortMappingEntry(
        urls.controlURL,
        service,
        e.ptr,
        "UDP",
        null,
        &client,
        &port,
        &desc,
        &enabled,
        &lease,
    );
    if (code == 0) {
        std.debug.print("upnp: the router lists UDP {d} -> {s}:{s} \"{s}\", enabled {s}, lease {s} s\n", .{
            ext,
            std.mem.sliceTo(&client, 0),
            std.mem.sliceTo(&port, 0),
            std.mem.sliceTo(&desc, 0),
            std.mem.sliceTo(&enabled, 0),
            std.mem.sliceTo(&lease, 0),
        });
        return true;
    }
    const why = c.strupnperror(code);
    const text = if (why != null) std.mem.span(why) else "";
    std.debug.print("upnp: the router lists no UDP {d} ({d} {s})\n", .{ ext, code, text });
    return if (code == err_no_such_entry) false else null;
}
