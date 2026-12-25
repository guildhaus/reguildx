//! A join address as a player types it (the search window's direct join, IP= on the command line): a host name or
//! IP, then optionally ':' and the port. An IPv6 address takes its port in brackets ("[::1]:7531"); one without
//! brackets has colons of its own and so no port.

const std = @import("std");

pub const Address = struct {
    host: []const u8,
    /// null: the game's port
    port: ?u16,
};

/// text's host and port, its spaces around them dropped; null: no host, or a port that is no number from 1 to 65535
pub fn parse(text: []const u8) ?Address {
    const t = std.mem.trim(u8, text, " \t");
    if (t.len > 0 and t[0] == '[') {
        const end = std.mem.indexOfScalar(u8, t, ']') orelse return null;
        const host = t[1..end];
        const rest = t[end + 1 ..];
        if (host.len == 0) return null;
        if (rest.len == 0) return .{ .host = host, .port = null };
        if (rest[0] != ':') return null;
        return .{ .host = host, .port = number(rest[1..]) orelse return null };
    }
    const colon = std.mem.indexOfScalar(u8, t, ':') orelse return if (t.len > 0) .{ .host = t, .port = null } else null;
    if (std.mem.indexOfScalarPos(u8, t, colon + 1, ':') != null) return .{ .host = t, .port = null };
    if (colon == 0) return null;
    return .{ .host = t[0..colon], .port = number(t[colon + 1 ..]) orelse return null };
}

fn number(s: []const u8) ?u16 {
    const n = std.fmt.parseInt(u16, s, 10) catch return null;
    return if (n == 0) null else n;
}

const testing = std.testing;

test "a host alone, with its port, an IPv6 address bare or in brackets" {
    try testing.expectEqualDeep(Address{ .host = "203.0.113.5", .port = null }, parse("203.0.113.5").?);
    try testing.expectEqualDeep(Address{ .host = "203.0.113.5", .port = 7532 }, parse(" 203.0.113.5:7532 ").?);
    try testing.expectEqualDeep(Address{ .host = "game.example.org", .port = 7531 }, parse("game.example.org:7531").?);
    try testing.expectEqualDeep(Address{ .host = "2001:db8::1", .port = null }, parse("2001:db8::1").?);
    try testing.expectEqualDeep(Address{ .host = "2001:db8::1", .port = 7531 }, parse("[2001:db8::1]:7531").?);
    try testing.expectEqualDeep(Address{ .host = "::1", .port = null }, parse("[::1]").?);
}

test "no host, or a port that is none" {
    try testing.expectEqual(null, parse(""));
    try testing.expectEqual(null, parse("   "));
    try testing.expectEqual(null, parse(":7531"));
    try testing.expectEqual(null, parse("host:"));
    try testing.expectEqual(null, parse("host:0"));
    try testing.expectEqual(null, parse("host:65536"));
    try testing.expectEqual(null, parse("host:75x"));
    try testing.expectEqual(null, parse("[]:7531"));
    try testing.expectEqual(null, parse("[::1"));
    try testing.expectEqual(null, parse("[::1]7531"));
}
