//! Windows bitmaps (.bmp) read into ARGB, for D3DXCreateTextureFromFileInMemoryEx: the game's textures are 8-bit
//! palettized and 24-bit files. Uncompressed 1, 4, 8, 16, 24 and 32 bits per pixel (16 and 32 also with
//! BI_BITFIELDS masks), bottom-up or top-down; no RLE.

const std = @import("std");
const Image = @import("image.zig").Image;
const Allocator = std.mem.Allocator;

pub const Error = error{ InvalidData, Unsupported, OutOfMemory };

const bi_rgb = 0;
const bi_bitfields = 3;

/// The bitmap in data. Pixels without alpha (all but 32-bit with an alpha mask) are opaque.
pub fn decode(gpa: Allocator, data: []const u8) Error!Image {
    if (data.len < 26 or !std.mem.eql(u8, data[0..2], "BM")) return error.InvalidData;
    const bits_at = rd(u32, data, 10);
    const header = rd(u32, data, 14);
    var width: i32 = undefined;
    var height: i32 = undefined;
    var bpp: u16 = undefined;
    var compression: u32 = bi_rgb;
    var colours: u32 = 0;
    var entry: u32 = 4; // bytes per palette entry
    var masks = [4]u32{ 0, 0, 0, 0 }; // r, g, b, a
    if (header == 12) { // BITMAPCOREHEADER
        width = rd(u16, data, 18);
        height = rd(u16, data, 20);
        bpp = rd(u16, data, 24);
        entry = 3;
    } else if (header >= 40 and data.len >= 14 + 40) {
        width = @bitCast(rd(u32, data, 18));
        height = @bitCast(rd(u32, data, 22));
        bpp = rd(u16, data, 28);
        compression = rd(u32, data, 30);
        colours = rd(u32, data, 46);
        if (compression == bi_bitfields) {
            // in the header from V2 (52 bytes) on, else the three masks after it
            const at: usize = if (header >= 52) 14 + 40 else 14 + header;
            if (data.len < at + 12) return error.InvalidData;
            masks[0] = rd(u32, data, at);
            masks[1] = rd(u32, data, at + 4);
            masks[2] = rd(u32, data, at + 8);
            if (header >= 56) masks[3] = rd(u32, data, 14 + 52);
        }
    } else return error.InvalidData;
    if (compression != bi_rgb and compression != bi_bitfields) return error.Unsupported;
    if (width <= 0 or height == 0) return error.InvalidData;
    const w: u32 = @intCast(width);
    const h: u32 = @abs(height);
    const top_down = height < 0;

    switch (bpp) {
        16 => if (compression == bi_rgb) {
            masks = .{ 0x7c00, 0x03e0, 0x001f, 0 };
        },
        32 => if (compression == bi_rgb) {
            masks = .{ 0xff0000, 0x00ff00, 0x0000ff, 0 };
        },
        1, 4, 8, 24 => {},
        else => return error.Unsupported,
    }

    var palette: [256]u32 = @splat(0xff000000);
    if (bpp <= 8) {
        const max = @as(u32, 1) << @intCast(bpp);
        const n = if (colours == 0 or colours > max) max else colours;
        const at = 14 + header + (if (compression == bi_bitfields) @as(u32, 12) else 0);
        for (0..n) |i| {
            const p = at + i * entry;
            if (p + 3 > data.len) return error.InvalidData;
            palette[i] = 0xff000000 | @as(u32, data[p + 2]) << 16 | @as(u32, data[p + 1]) << 8 | data[p];
        }
    }

    const stride = (@as(usize, w) * bpp + 31) / 32 * 4;
    if (bits_at > data.len or data.len - bits_at < stride * h) return error.InvalidData;
    var img = try Image.init(gpa, w, h);
    errdefer img.deinit(gpa);
    for (0..h) |row| {
        const src = data[bits_at + row * stride ..][0..stride];
        const y = if (top_down) row else h - 1 - row;
        const out = img.px[y * w ..][0..w];
        for (out, 0..) |*p, x| p.* = switch (bpp) {
            1 => palette[(src[x / 8] >> @intCast(7 - x % 8)) & 1],
            4 => palette[if (x % 2 == 0) src[x / 2] >> 4 else src[x / 2] & 0xf],
            8 => palette[src[x]],
            24 => 0xff000000 | @as(u32, src[3 * x + 2]) << 16 | @as(u32, src[3 * x + 1]) << 8 | src[3 * x],
            16 => masked(rd(u16, src, 2 * x), masks),
            32 => masked(rd(u32, src, 4 * x), masks),
            else => unreachable,
        };
    }
    return img;
}

fn rd(comptime T: type, data: []const u8, at: usize) T {
    return std.mem.readInt(T, data[at..][0..@sizeOf(T)], .little);
}

/// A pixel through the four masks, each widened to 8 bits; no alpha mask is opaque.
fn masked(v: u32, masks: [4]u32) u32 {
    var out: u32 = 0;
    for (masks, 0..) |m, i| {
        const c: u32 = if (m == 0) (if (i == 3) 0xff else 0) else blk: {
            const shift: u5 = @intCast(@ctz(m));
            const bits: u5 = @intCast(@popCount(m));
            const raw = (v & m) >> shift;
            const max = (@as(u64, 1) << bits) - 1;
            break :blk @intCast((@as(u64, raw) * 255 + max / 2) / max);
        };
        out |= c << @intCast(if (i == 3) 24 else 16 - 8 * i);
    }
    return out;
}

// ---- tests ---------------------------------------------------------------------------------------------------

const testing = std.testing;

/// A BITMAPINFOHEADER bitmap: the headers, palette and rows (already padded).
fn build(buf: []u8, w: i32, h: i32, bpp: u16, palette: []const [4]u8, rows: []const u8) []u8 {
    const bits_at: u32 = @intCast(14 + 40 + palette.len * 4);
    @memset(buf, 0);
    @memcpy(buf[0..2], "BM");
    std.mem.writeInt(u32, buf[2..6], bits_at + @as(u32, @intCast(rows.len)), .little);
    std.mem.writeInt(u32, buf[10..14], bits_at, .little);
    std.mem.writeInt(u32, buf[14..18], 40, .little);
    std.mem.writeInt(i32, buf[18..22], w, .little);
    std.mem.writeInt(i32, buf[22..26], h, .little);
    std.mem.writeInt(u16, buf[26..28], 1, .little);
    std.mem.writeInt(u16, buf[28..30], bpp, .little);
    std.mem.writeInt(u32, buf[46..50], @intCast(palette.len), .little);
    for (palette, 0..) |p, i| @memcpy(buf[54 + 4 * i ..][0..4], &p);
    @memcpy(buf[bits_at..][0..rows.len], rows);
    return buf[0 .. bits_at + rows.len];
}

test "8-bit palettized, bottom-up" {
    var buf: [256]u8 = undefined;
    // 3 x 2: the rows padded to 4 bytes, the bottom row first
    const file = build(&buf, 3, 2, 8, &.{ .{ 0, 0, 0xff, 0 }, .{ 0xff, 0, 0, 0 }, .{ 0, 0xff, 0, 0 } }, &.{
        2, 2, 2, 0,
        0, 1, 2, 0,
    });
    const img = try decode(testing.allocator, file);
    defer img.deinit(testing.allocator);
    try testing.expectEqual(@as(u32, 3), img.w);
    try testing.expectEqual(@as(u32, 2), img.h);
    try testing.expectEqualSlices(u32, &.{ 0xffff0000, 0xff0000ff, 0xff00ff00, 0xff00ff00, 0xff00ff00, 0xff00ff00 }, img.px);
}

test "24-bit, top-down" {
    var buf: [128]u8 = undefined;
    const file = build(&buf, 2, -2, 24, &.{}, &.{
        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0, 0,
        0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0, 0,
    });
    const img = try decode(testing.allocator, file);
    defer img.deinit(testing.allocator);
    try testing.expectEqualSlices(u32, &.{ 0xff030201, 0xff060504, 0xff090807, 0xff0c0b0a }, img.px);
}

test "16-bit 555 and 4-bit" {
    var buf: [128]u8 = undefined;
    const file = build(&buf, 2, 1, 16, &.{}, &.{ 0x00, 0x7c, 0x1f, 0x00 });
    const img = try decode(testing.allocator, file);
    defer img.deinit(testing.allocator);
    try testing.expectEqualSlices(u32, &.{ 0xffff0000, 0xff0000ff }, img.px);

    var buf4: [128]u8 = undefined;
    const file4 = build(&buf4, 3, 1, 4, &.{ .{ 0, 0, 0, 0 }, .{ 0xff, 0xff, 0xff, 0 } }, &.{ 0x10, 0x10, 0, 0 });
    const img4 = try decode(testing.allocator, file4);
    defer img4.deinit(testing.allocator);
    try testing.expectEqualSlices(u32, &.{ 0xffffffff, 0xff000000, 0xffffffff }, img4.px);
}

test "truncated and foreign data are refused" {
    try testing.expectError(error.InvalidData, decode(testing.allocator, "BM"));
    try testing.expectError(error.InvalidData, decode(testing.allocator, "PNG............................................................"));
    var buf: [128]u8 = undefined;
    const file = build(&buf, 4, 4, 24, &.{}, &.{ 1, 2, 3 });
    try testing.expectError(error.InvalidData, decode(testing.allocator, file));
}
