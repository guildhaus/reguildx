const std = @import("std");

export fn adler32(adler: c_ulong, buf: ?[*]const u8, len: c_uint) callconv(.c) c_ulong {
    const p = buf orelse return 1;
    return std.hash.Adler32.permute(@truncate(adler), p[0..len]);
}

test "adler32: zlib's conventions" {
    try std.testing.expectEqual(@as(c_ulong, 1), adler32(0, null, 0)); // the initial value
    try std.testing.expectEqual(@as(c_ulong, 1), adler32(1, "".ptr, 0));
    try std.testing.expectEqual(@as(c_ulong, 0x11e60398), adler32(1, "Wikipedia", 9));
}

test "adler32: matches std across NMAX blocks, chunked or whole" {
    // zlib's NMAX = 5552: the bytes summed between two modulo reductions
    var data: [3 * 5552 + 17]u8 = undefined;
    for (&data, 0..) |*d, i| d.* = @truncate(i *% 131 +% 0xff);
    const whole = adler32(1, &data, data.len);
    try std.testing.expectEqual(std.hash.Adler32.hash(&data), @as(u32, @intCast(whole)));
    const half = adler32(1, &data, 4000);
    try std.testing.expectEqual(whole, adler32(half, data[4000..].ptr, data.len - 4000));
    // worst case for overflow: all 0xff from a maximal start value
    @memset(&data, 0xff);
    _ = adler32(0xfff0fff0, &data, data.len);
}
