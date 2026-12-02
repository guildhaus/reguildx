const std = @import("std");

export fn crc32(crc: c_ulong, buf: ?[*]const u8, len: c_uint) callconv(.c) c_ulong {
    const p = buf orelse return 0;
    // the running value is kept inverted between calls: undo the final xor to continue
    var c: std.hash.Crc32 = .{ .crc = ~@as(u32, @truncate(crc)) };
    c.update(p[0..len]);
    return c.final();
}

test "crc32: zlib's conventions" {
    try std.testing.expectEqual(@as(c_ulong, 0), crc32(0, null, 0)); // the initial value
    try std.testing.expectEqual(@as(c_ulong, 0), crc32(0, "".ptr, 0));
    try std.testing.expectEqual(@as(c_ulong, 0xcbf43926), crc32(0, "123456789", 9)); // the check value
}

test "crc32: chunked equals whole, and matches std" {
    var data: [1000]u8 = undefined;
    for (&data, 0..) |*d, i| d.* = @truncate(i *% 131 +% 0xff);
    const whole = crc32(0, &data, data.len);
    try std.testing.expectEqual(std.hash.Crc32.hash(&data), @as(u32, @intCast(whole)));
    var running = crc32(0, null, 0);
    var rest: []const u8 = &data;
    for ([_]usize{ 1, 7, 8, 9, 300 }) |n| { // around the C's 8-byte unrolling
        running = crc32(running, rest.ptr, @intCast(n));
        rest = rest[n..];
    }
    try std.testing.expectEqual(whole, crc32(running, rest.ptr, @intCast(rest.len)));
}
