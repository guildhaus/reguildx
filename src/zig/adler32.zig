//! adler32.c -- compute the Adler-32 checksum of a data stream (zlib 1.1.x, Copyright (C) 1995-1998 Mark
//! Adler; for conditions of distribution and use, see the copyright notice in include/zlib.h).
//! Unit of rea 8cef7d5b (src/zlib/adler32.c); was src/adler32.c.

const std = @import("std");

/// largest prime smaller than 65536
const BASE = 65521;
/// the largest n such that 255n(n+1)/2 + (n+1)(BASE-1) <= 2^32-1: the sums cannot overflow before reducing
const NMAX = 5552;

/// 0x4616d0, computes the Adler-32 checksum of a buffer (zlib.h: uLong adler32(uLong, const Bytef *, uInt))
export fn adler32(adler: c_ulong, buf: ?[*]const u8, len: c_uint) callconv(.c) c_ulong {
    const p = buf orelse return 1;
    return update(@truncate(adler), p[0..len]);
}

fn update(adler: u32, data: []const u8) u32 {
    var s1: u32 = adler & 0xffff;
    var s2: u32 = (adler >> 16) & 0xffff;
    var rest = data;
    while (rest.len > 0) {
        const n = @min(rest.len, NMAX);
        for (rest[0..n]) |byte| {
            s1 += byte;
            s2 += s1;
        }
        rest = rest[n..];
        s1 %= BASE;
        s2 %= BASE;
    }
    return (s2 << 16) | s1;
}

test "adler32: zlib's conventions" {
    try std.testing.expectEqual(@as(c_ulong, 1), adler32(0, null, 0)); // the initial value
    try std.testing.expectEqual(@as(c_ulong, 1), adler32(1, "".ptr, 0));
    try std.testing.expectEqual(@as(c_ulong, 0x11e60398), adler32(1, "Wikipedia", 9));
}

test "adler32: matches std across NMAX blocks, chunked or whole" {
    var data: [3 * NMAX + 17]u8 = undefined;
    for (&data, 0..) |*d, i| d.* = @truncate(i *% 131 +% 0xff);
    const whole = adler32(1, &data, data.len);
    try std.testing.expectEqual(std.hash.Adler32.hash(&data), @as(u32, @intCast(whole)));
    const half = adler32(1, &data, 4000);
    try std.testing.expectEqual(whole, adler32(half, data[4000..].ptr, data.len - 4000));
    // worst case for overflow: all 0xff from a maximal start value
    @memset(&data, 0xff);
    _ = adler32(0xfff0fff0, &data, data.len);
}
