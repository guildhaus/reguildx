//! Images as D3DX 8 handled them between surfaces: the pixels of a surface in any of the game's formats read into
//! ARGB (0xAARRGGBB, D3DCOLOR), scaled, given a colour key, reduced to mip levels, and written back in the
//! destination's format. The C layer (d3dx8.zig) locks the surfaces and passes their bits and pitch.

const std = @import("std");
const dxt = @import("dxt.zig");
const Allocator = std.mem.Allocator;

/// D3DFORMAT, the values the game uses or D3DX could choose.
pub const Format = enum(u32) {
    r8g8b8 = 20,
    a8r8g8b8 = 21,
    x8r8g8b8 = 22,
    r5g6b5 = 23,
    x1r5g5b5 = 24,
    a1r5g5b5 = 25,
    a4r4g4b4 = 26,
    r3g3b2 = 27,
    a8 = 28,
    a8r3g3b2 = 29,
    x4r4g4b4 = 30,
    a2b10g10r10 = 31,
    l8 = 50,
    a8l8 = 51,
    a4l4 = 52,
    dxt1 = fourcc("DXT1"),
    dxt2 = fourcc("DXT2"),
    dxt3 = fourcc("DXT3"),
    dxt4 = fourcc("DXT4"),
    dxt5 = fourcc("DXT5"),
    _,

    pub fn block(f: Format) ?dxt.Kind {
        return switch (f) {
            .dxt1 => .dxt1,
            .dxt2, .dxt3 => .dxt3,
            .dxt4, .dxt5 => .dxt5,
            else => null,
        };
    }

    /// Bytes per pixel, 0 for the block formats and the unknown ones.
    pub fn bytes(f: Format) u32 {
        return switch (f) {
            .r3g3b2, .a8, .l8, .a4l4 => 1,
            .r5g6b5, .x1r5g5b5, .a1r5g5b5, .a4r4g4b4, .a8r3g3b2, .x4r4g4b4, .a8l8 => 2,
            .r8g8b8 => 3,
            .a8r8g8b8, .x8r8g8b8, .a2b10g10r10 => 4,
            else => 0,
        };
    }

    pub fn supported(f: Format) bool {
        return f.bytes() != 0 or f.block() != null;
    }

    pub fn hasAlpha(f: Format) bool {
        return switch (f) {
            .a8r8g8b8, .a1r5g5b5, .a4r4g4b4, .a8, .a8r3g3b2, .a2b10g10r10, .a8l8, .a4l4 => true,
            .dxt1, .dxt2, .dxt3, .dxt4, .dxt5 => true,
            else => false,
        };
    }
};

fn fourcc(comptime s: *const [4]u8) u32 {
    return std.mem.readInt(u32, s, .little);
}

/// ARGB pixels, rows top to bottom.
pub const Image = struct {
    w: u32,
    h: u32,
    px: []u32,

    pub fn init(gpa: Allocator, w: u32, h: u32) Allocator.Error!Image {
        return .{ .w = w, .h = h, .px = try gpa.alloc(u32, @as(usize, w) * h) };
    }

    pub fn deinit(img: Image, gpa: Allocator) void {
        gpa.free(img.px);
    }

    pub fn at(img: Image, x: u32, y: u32) u32 {
        return img.px[@as(usize, y) * img.w + x];
    }
};

/// A rectangle of a surface: left, top inclusive, right, bottom exclusive (RECT).
pub const Rect = struct {
    left: u32,
    top: u32,
    right: u32,
    bottom: u32,

    pub fn width(r: Rect) u32 {
        return r.right - r.left;
    }
    pub fn height(r: Rect) u32 {
        return r.bottom - r.top;
    }
};

/// A locked surface: its bits from the top left pixel (or block), the bytes between rows (of blocks).
pub const Surface = struct {
    bits: [*]u8,
    pitch: usize,
    w: u32,
    h: u32,
    format: Format,
};

// ---- one pixel ------------------------------------------------------------------------------------------------

/// n bits widened to 8 by repeating them.
fn widen(v: u32, comptime n: u5) u32 {
    if (n == 0) return 0;
    if (n >= 8) return v >> (n - 8);
    var out: u32 = 0;
    var have: u32 = 0;
    while (have < 8) : (have += n) out = out << n | v;
    return (out >> @intCast(have - 8)) & 0xff;
}

/// 0..255 to n bits, rounded.
fn narrow(v: u32, comptime n: u5) u32 {
    const max = (@as(u32, 1) << n) - 1;
    return (v * max + 127) / 255;
}

fn argb(a: u32, r: u32, g: u32, b: u32) u32 {
    return a << 24 | r << 16 | g << 8 | b;
}

fn luminance(p: u32) u32 {
    const r: f32 = @floatFromInt((p >> 16) & 0xff);
    const g: f32 = @floatFromInt((p >> 8) & 0xff);
    const b: f32 = @floatFromInt(p & 0xff);
    return @intFromFloat(@min(255, @round(0.2125 * r + 0.7154 * g + 0.0721 * b)));
}

pub fn readPixel(f: Format, p: [*]const u8) u32 {
    switch (f.bytes()) {
        1 => {
            const v: u32 = p[0];
            return switch (f) {
                .r3g3b2 => argb(0xff, widen(v >> 5, 3), widen((v >> 2) & 7, 3), widen(v & 3, 2)),
                .a8 => argb(v, 0, 0, 0),
                .l8 => argb(0xff, v, v, v),
                .a4l4 => argb(widen(v >> 4, 4), widen(v & 15, 4), widen(v & 15, 4), widen(v & 15, 4)),
                else => unreachable,
            };
        },
        2 => {
            const v: u32 = std.mem.readInt(u16, p[0..2], .little);
            return switch (f) {
                .r5g6b5 => argb(0xff, widen(v >> 11, 5), widen((v >> 5) & 63, 6), widen(v & 31, 5)),
                .x1r5g5b5 => argb(0xff, widen((v >> 10) & 31, 5), widen((v >> 5) & 31, 5), widen(v & 31, 5)),
                .a1r5g5b5 => argb(if (v >> 15 != 0) 0xff else 0, widen((v >> 10) & 31, 5), widen((v >> 5) & 31, 5), widen(v & 31, 5)),
                .a4r4g4b4 => argb(widen(v >> 12, 4), widen((v >> 8) & 15, 4), widen((v >> 4) & 15, 4), widen(v & 15, 4)),
                .x4r4g4b4 => argb(0xff, widen((v >> 8) & 15, 4), widen((v >> 4) & 15, 4), widen(v & 15, 4)),
                .a8r3g3b2 => argb(v >> 8, widen((v >> 5) & 7, 3), widen((v >> 2) & 7, 3), widen(v & 3, 2)),
                .a8l8 => argb(v >> 8, v & 0xff, v & 0xff, v & 0xff),
                else => unreachable,
            };
        },
        3 => return argb(0xff, p[2], p[1], p[0]),
        4 => {
            const v = std.mem.readInt(u32, p[0..4], .little);
            return switch (f) {
                .a8r8g8b8 => v,
                .x8r8g8b8 => v | 0xff000000,
                .a2b10g10r10 => argb(widen(v >> 30, 2), widen(v & 0x3ff, 10), widen((v >> 10) & 0x3ff, 10), widen((v >> 20) & 0x3ff, 10)),
                else => unreachable,
            };
        },
        else => unreachable,
    }
}

pub fn writePixel(f: Format, p: [*]u8, c: u32) void {
    const a = c >> 24;
    const r = (c >> 16) & 0xff;
    const g = (c >> 8) & 0xff;
    const b = c & 0xff;
    switch (f.bytes()) {
        1 => p[0] = @intCast(switch (f) {
            .r3g3b2 => narrow(r, 3) << 5 | narrow(g, 3) << 2 | narrow(b, 2),
            .a8 => a,
            .l8 => luminance(c),
            .a4l4 => narrow(a, 4) << 4 | narrow(luminance(c), 4),
            else => unreachable,
        }),
        2 => {
            const v: u32 = switch (f) {
                .r5g6b5 => narrow(r, 5) << 11 | narrow(g, 6) << 5 | narrow(b, 5),
                .x1r5g5b5 => 0x8000 | narrow(r, 5) << 10 | narrow(g, 5) << 5 | narrow(b, 5),
                .a1r5g5b5 => @as(u32, if (a >= 128) 0x8000 else 0) | narrow(r, 5) << 10 | narrow(g, 5) << 5 | narrow(b, 5),
                .a4r4g4b4 => narrow(a, 4) << 12 | narrow(r, 4) << 8 | narrow(g, 4) << 4 | narrow(b, 4),
                .x4r4g4b4 => 0xf000 | narrow(r, 4) << 8 | narrow(g, 4) << 4 | narrow(b, 4),
                .a8r3g3b2 => a << 8 | narrow(r, 3) << 5 | narrow(g, 3) << 2 | narrow(b, 2),
                .a8l8 => a << 8 | luminance(c),
                else => unreachable,
            };
            std.mem.writeInt(u16, p[0..2], @intCast(v), .little);
        },
        3 => {
            p[0] = @intCast(b);
            p[1] = @intCast(g);
            p[2] = @intCast(r);
        },
        4 => std.mem.writeInt(u32, p[0..4], switch (f) {
            .a8r8g8b8 => c,
            .x8r8g8b8 => c | 0xff000000,
            .a2b10g10r10 => narrow(a, 2) << 30 | narrow(b, 10) << 20 | narrow(g, 10) << 10 | narrow(r, 10),
            else => unreachable,
        }, .little),
        else => unreachable,
    }
}

// ---- surfaces -------------------------------------------------------------------------------------------------

pub const Error = error{ UnsupportedFormat, OutOfMemory };

/// The pixels of rect of s.
pub fn read(gpa: Allocator, s: Surface, rect: Rect) Error!Image {
    var img = try Image.init(gpa, rect.width(), rect.height());
    errdefer img.deinit(gpa);
    if (s.format.block()) |kind| {
        var y: u32 = 0;
        while (y < img.h) : (y += 1) {
            var x: u32 = 0;
            while (x < img.w) : (x += 1) {
                const sx = rect.left + x;
                const sy = rect.top + y;
                // decoding a block per pixel is slow but rare: block sources are only read to merge a partial block
                var blk: [16]u32 = undefined;
                const off = (sy / 4) * s.pitch + (sx / 4) * dxt.blockBytes(kind);
                dxt.decodeBlock(kind, s.bits[off..][0..dxt.blockBytes(kind)], &blk);
                img.px[@as(usize, y) * img.w + x] = blk[(sy % 4) * 4 + sx % 4];
            }
        }
        return img;
    }
    const bpp = s.format.bytes();
    if (bpp == 0) return error.UnsupportedFormat;
    for (0..img.h) |y| {
        const row = s.bits + (rect.top + y) * s.pitch + @as(usize, rect.left) * bpp;
        for (0..img.w) |x| img.px[y * img.w + x] = readPixel(s.format, row + x * bpp);
    }
    return img;
}

/// img into s at (x, y). A block format's blocks that img covers only in part keep their other pixels (decoded and
/// encoded again); the part of a block past the surface's edge (a 2 x 2 or 1 x 1 mip level) repeats img's edge, so it
/// does not pull the block's colours.
pub fn write(gpa: Allocator, s: Surface, x: u32, y: u32, img: Image) Error!void {
    if (s.format.block()) |kind| {
        const size = dxt.blockBytes(kind);
        var by = y / 4;
        while (by < (y + img.h + 3) / 4) : (by += 1) {
            var bx = x / 4;
            while (bx < (x + img.w + 3) / 4) : (bx += 1) {
                const out = s.bits[by * s.pitch + bx * size ..][0..size];
                var old: [16]u32 = undefined;
                var decoded = false;
                var blk: [16]u32 = undefined;
                for (0..4) |j| for (0..4) |i| {
                    const px = bx * 4 + @as(u32, @intCast(i));
                    const py = by * 4 + @as(u32, @intCast(j));
                    const inside_img = px >= x and py >= y and px < x + img.w and py < y + img.h;
                    if (inside_img or px >= s.w or py >= s.h) {
                        blk[j * 4 + i] = img.at(std.math.clamp(px, x, x + img.w - 1) - x, std.math.clamp(py, y, y + img.h - 1) - y);
                    } else {
                        if (!decoded) dxt.decodeBlock(kind, out, &old);
                        decoded = true;
                        blk[j * 4 + i] = old[j * 4 + i];
                    }
                };
                dxt.encodeBlock(kind, &blk, out);
            }
        }
        return;
    }
    _ = gpa;
    const bpp = s.format.bytes();
    if (bpp == 0) return error.UnsupportedFormat;
    for (0..img.h) |j| {
        const row = s.bits + (y + j) * s.pitch + @as(usize, x) * bpp;
        for (0..img.w) |i| writePixel(s.format, row + i * bpp, img.px[j * img.w + i]);
    }
}

// ---- filtering ------------------------------------------------------------------------------------------------

/// Pixels equal to key (ARGB) become transparent black. D3DX's colour key; 0 keys nothing.
pub fn applyColourKey(img: Image, key: u32) void {
    if (key == 0) return;
    for (img.px) |*p| {
        if (p.* == key) p.* = 0;
    }
}

const Tap = struct { index: u32, weight: f32 };

/// The source taps of each destination pixel along an axis: D3DX's triangle filter, the source pixels seen as a
/// tent of one pixel's radius around each centre (bilinear) and averaged over the area the destination pixel covers.
/// Halving gives 1/16, 7/16, 7/16, 1/16 (as the SDK's library). Wraps at the edges (D3DX's addressing without
/// D3DX_FILTER_MIRROR).
fn taps(gpa: Allocator, src: u32, dst: u32) Allocator.Error![][]Tap {
    const scale = @as(f64, @floatFromInt(src)) / @as(f64, @floatFromInt(dst));
    const out = try gpa.alloc([]Tap, dst);
    var made: usize = 0;
    errdefer {
        for (out[0..made]) |t| gpa.free(t);
        gpa.free(out);
    }
    for (out, 0..) |*t, i| {
        var list: std.ArrayList(Tap) = .empty;
        errdefer list.deinit(gpa);
        const lo = @as(f64, @floatFromInt(i)) * scale;
        const hi = lo + scale;
        var k: i64 = @intFromFloat(@floor(lo - 1.5));
        const last: i64 = @intFromFloat(@ceil(hi + 0.5));
        while (k <= last) : (k += 1) {
            const centre = @as(f64, @floatFromInt(k)) + 0.5;
            const w = (tentArea(hi - centre) - tentArea(lo - centre)) / scale;
            if (w > 1e-9) try list.append(gpa, .{ .index = @intCast(@mod(k, @as(i64, src))), .weight = @floatCast(w) });
        }
        t.* = try list.toOwnedSlice(gpa);
        made += 1;
    }
    return out;
}

/// The area under the tent max(0, 1 - |x|) from -1 to u.
fn tentArea(u: f64) f64 {
    if (u <= -1) return 0;
    if (u <= 0) return (u + 1) * (u + 1) / 2;
    if (u <= 1) return 1 - (1 - u) * (1 - u) / 2;
    return 1;
}

fn freeTaps(gpa: Allocator, t: [][]Tap) void {
    for (t) |x| gpa.free(x);
    gpa.free(t);
}

/// img scaled to w x h (a copy when the size is the same).
pub fn resize(gpa: Allocator, img: Image, w: u32, h: u32) Allocator.Error!Image {
    var out = try Image.init(gpa, w, h);
    errdefer out.deinit(gpa);
    if (w == img.w and h == img.h) {
        @memcpy(out.px, img.px);
        return out;
    }
    const tx = try taps(gpa, img.w, w);
    defer freeTaps(gpa, tx);
    const ty = try taps(gpa, img.h, h);
    defer freeTaps(gpa, ty);
    // rows first into floats, then columns
    const mid = try gpa.alloc([4]f32, @as(usize, w) * img.h);
    defer gpa.free(mid);
    for (0..img.h) |y| for (0..w) |x| {
        var acc: [4]f32 = @splat(0);
        for (tx[x]) |t| addPixel(&acc, img.px[y * img.w + t.index], t.weight);
        mid[y * w + x] = acc;
    };
    for (0..h) |y| for (0..w) |x| {
        var acc: [4]f32 = @splat(0);
        for (ty[y]) |t| {
            for (0..4) |k| acc[k] += mid[@as(usize, t.index) * w + x][k] * t.weight;
        }
        out.px[y * w + x] = packPixel(acc);
    };
    return out;
}

fn addPixel(acc: *[4]f32, p: u32, w: f32) void {
    acc[0] += @as(f32, @floatFromInt(p >> 24)) * w;
    acc[1] += @as(f32, @floatFromInt((p >> 16) & 0xff)) * w;
    acc[2] += @as(f32, @floatFromInt((p >> 8) & 0xff)) * w;
    acc[3] += @as(f32, @floatFromInt(p & 0xff)) * w;
}

fn packPixel(acc: [4]f32) u32 {
    var out: u32 = 0;
    for (acc) |v| out = out << 8 | @as(u32, @intFromFloat(std.math.clamp(@round(v), 0, 255)));
    return out;
}

/// The next mip level: each pixel the average of the 2 x 2 above it (a side of 1 stays 1). D3DX_FILTER_BOX.
pub fn halve(gpa: Allocator, img: Image) Allocator.Error!Image {
    const w = @max(img.w / 2, 1);
    const h = @max(img.h / 2, 1);
    var out = try Image.init(gpa, w, h);
    for (0..h) |y| for (0..w) |x| {
        const x0: u32 = @intCast(@min(2 * x, img.w - 1));
        const x1: u32 = @intCast(@min(2 * x + 1, img.w - 1));
        const y0: u32 = @intCast(@min(2 * y, img.h - 1));
        const y1: u32 = @intCast(@min(2 * y + 1, img.h - 1));
        var acc: [4]f32 = @splat(0);
        for ([_]u32{ img.at(x0, y0), img.at(x1, y0), img.at(x0, y1), img.at(x1, y1) }) |p| addPixel(&acc, p, 0.25);
        out.px[y * w + x] = packPixel(acc);
    };
    return out;
}

// ---- tests ---------------------------------------------------------------------------------------------------

const testing = std.testing;

test "every pixel format keeps its colours through ARGB" {
    const cases = [_]struct { f: Format, c: u32 }{
        .{ .f = .a8r8g8b8, .c = 0x80123456 },
        .{ .f = .x8r8g8b8, .c = 0xff123456 },
        .{ .f = .r8g8b8, .c = 0xff123456 },
        .{ .f = .r5g6b5, .c = 0xff_ff_00_ff },
        .{ .f = .a1r5g5b5, .c = 0x00_ff_ff_ff },
        .{ .f = .a1r5g5b5, .c = 0xff_00_ff_00 },
        .{ .f = .x1r5g5b5, .c = 0xff_ff_ff_ff },
        .{ .f = .a4r4g4b4, .c = 0x88_ff_00_ff },
        .{ .f = .x4r4g4b4, .c = 0xff_00_ff_00 },
        .{ .f = .a8r3g3b2, .c = 0x42_ff_00_ff },
        .{ .f = .r3g3b2, .c = 0xff_ff_00_ff },
        .{ .f = .a8, .c = 0x7f_00_00_00 },
        .{ .f = .l8, .c = 0xff_40_40_40 },
        .{ .f = .a8l8, .c = 0x33_99_99_99 },
        .{ .f = .a2b10g10r10, .c = 0xff_12_34_56 },
    };
    for (cases) |t| {
        var buf: [4]u8 = undefined;
        writePixel(t.f, &buf, t.c);
        testing.expectEqual(t.c, readPixel(t.f, &buf)) catch |err| {
            std.debug.print("{t}\n", .{t.f});
            return err;
        };
    }
    // 565 rounds to its nearest step
    var buf: [2]u8 = undefined;
    writePixel(.r5g6b5, &buf, 0xff_10_20_30);
    const back = readPixel(.r5g6b5, &buf);
    try testing.expect(@abs(@as(i32, @intCast((back >> 16) & 0xff)) - 0x10) <= 4);
}

test "read and write a rectangle, and a block format's partial blocks" {
    const gpa = testing.allocator;
    var bits: [8 * 8 * 4]u8 = @splat(0);
    const s = Surface{ .bits = &bits, .pitch = 8 * 4, .w = 8, .h = 8, .format = .a8r8g8b8 };
    var img = try Image.init(gpa, 3, 2);
    defer img.deinit(gpa);
    for (img.px, 0..) |*p, i| p.* = 0xff000000 | @as(u32, @intCast(i));
    try write(gpa, s, 4, 5, img);
    const back = try read(gpa, s, .{ .left = 4, .top = 5, .right = 7, .bottom = 7 });
    defer back.deinit(gpa);
    try testing.expectEqualSlices(u32, img.px, back.px);
    try testing.expectEqual(@as(u32, 0), readPixel(.a8r8g8b8, bits[(5 * 8 + 3) * 4 ..].ptr));

    // DXT5, 8 x 8: a white square into a black surface's middle
    var blocks: [4 * 16]u8 = undefined;
    const d = Surface{ .bits = &blocks, .pitch = 2 * 16, .w = 8, .h = 8, .format = .dxt5 };
    var black = try Image.init(gpa, 8, 8);
    defer black.deinit(gpa);
    @memset(black.px, 0xff000000);
    try write(gpa, d, 0, 0, black);
    var white = try Image.init(gpa, 4, 4);
    defer white.deinit(gpa);
    @memset(white.px, 0xffffffff);
    try write(gpa, d, 2, 2, white);
    const all = try read(gpa, d, .{ .left = 0, .top = 0, .right = 8, .bottom = 8 });
    defer all.deinit(gpa);
    try testing.expectEqual(@as(u32, 0xff000000), all.at(1, 1));
    try testing.expectEqual(@as(u32, 0xffffffff), all.at(2, 2));
    try testing.expectEqual(@as(u32, 0xffffffff), all.at(5, 5));
    try testing.expectEqual(@as(u32, 0xff000000), all.at(6, 6));
}

test "colour key" {
    var px = [_]u32{ 0xff000000, 0xff000001, 0x00000000, 0xff000000 };
    applyColourKey(.{ .w = 2, .h = 2, .px = &px }, 0xff000000);
    try testing.expectEqualSlices(u32, &.{ 0, 0xff000001, 0, 0 }, &px);
}

test "resize: same size copies, halving averages, a flat image stays flat" {
    const gpa = testing.allocator;
    var img = try Image.init(gpa, 4, 4);
    defer img.deinit(gpa);
    for (img.px, 0..) |*p, i| p.* = if (i % 2 == 0) 0xff000000 else 0xffffffff;
    const same = try resize(gpa, img, 4, 4);
    defer same.deinit(gpa);
    try testing.expectEqualSlices(u32, img.px, same.px);
    const half = try halve(gpa, img);
    defer half.deinit(gpa);
    for (half.px) |p| try testing.expectEqual(@as(u32, 0xff808080), p);

    @memset(img.px, 0x80402010);
    for ([_][2]u32{ .{ 2, 2 }, .{ 7, 3 }, .{ 1, 1 }, .{ 16, 16 } }) |size| {
        const r = try resize(gpa, img, size[0], size[1]);
        defer r.deinit(gpa);
        for (r.px) |p| try testing.expectEqual(@as(u32, 0x80402010), p);
    }
}

test "resize: halving weighs 1/16, 7/16, 7/16, 1/16, wrapping" {
    const gpa = testing.allocator;
    var img = try Image.init(gpa, 4, 1);
    defer img.deinit(gpa);
    @memcpy(img.px, &[_]u32{ 0xff000000, 0xff0000f0, 0xff000010, 0xff000020 });
    const half = try resize(gpa, img, 2, 1);
    defer half.deinit(gpa);
    // (0x20 + 7 * 0 + 7 * 0xf0 + 0x10) / 16 = 0x6c, (0xf0 + 7 * 0x10 + 7 * 0x20 + 0) / 16 = 0x24
    try testing.expectEqualSlices(u32, &.{ 0xff00006c, 0xff000024 }, half.px);
}

test "halve: odd and 1-pixel sides" {
    const gpa = testing.allocator;
    var img = try Image.init(gpa, 1, 4);
    defer img.deinit(gpa);
    img.px[0] = 0xff000000;
    img.px[1] = 0xff000000;
    img.px[2] = 0xffffffff;
    img.px[3] = 0xffffffff;
    const h = try halve(gpa, img);
    defer h.deinit(gpa);
    try testing.expectEqual(@as(u32, 1), h.w);
    try testing.expectEqual(@as(u32, 2), h.h);
    try testing.expectEqualSlices(u32, &.{ 0xff000000, 0xffffffff }, h.px);
}
