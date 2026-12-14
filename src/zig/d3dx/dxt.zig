//! DXT1 / DXT3 / DXT5 (S3TC, BC1-3) blocks: a 4x4 block of ARGB pixels (0xAARRGGBB, D3DCOLOR) encoded and decoded.
//! D3DX 8 compressed the game's textures on load (DXT1, DXT3 for the "_NM" ones, DXT5 for the 2D shapes).
//!
//! The encoder fits the colours along their principal axis and quantizes the alpha exactly at its ends: what a
//! block leaves transparent stays 0 and what is opaque stays 255, which the alpha test and the colour key need.

const std = @import("std");

pub const Kind = enum { dxt1, dxt3, dxt5 };

pub fn blockBytes(kind: Kind) usize {
    return if (kind == .dxt1) 8 else 16;
}

/// DXT1 keeps 1-bit alpha: a pixel below this is transparent (the colour key's black included).
pub const dxt1_alpha_threshold = 128;

pub fn encodeBlock(kind: Kind, px: *const [16]u32, out: []u8) void {
    switch (kind) {
        .dxt1 => {
            var transparent: u16 = 0;
            for (px, 0..) |p, i| {
                if (p >> 24 < dxt1_alpha_threshold) transparent |= @as(u16, 1) << @intCast(i);
            }
            encodeColour(px, transparent, out[0..8]);
        },
        .dxt3 => {
            for (0..8) |i| {
                const lo = quant(px[2 * i] >> 24, 15);
                const hi = quant(px[2 * i + 1] >> 24, 15);
                out[i] = @intCast(lo | hi << 4);
            }
            encodeColour(px, null, out[8..16]);
        },
        .dxt5 => {
            encodeAlpha5(px, out[0..8]);
            encodeColour(px, null, out[8..16]);
        },
    }
}

pub fn decodeBlock(kind: Kind, block: []const u8, px: *[16]u32) void {
    switch (kind) {
        .dxt1 => decodeColour(block[0..8], true, px),
        .dxt3 => {
            decodeColour(block[8..16], false, px);
            for (0..16) |i| {
                const a4: u32 = (block[i / 2] >> @intCast(4 * (i % 2))) & 0xf;
                px[i] = (px[i] & 0xffffff) | (a4 * 17) << 24;
            }
        },
        .dxt5 => {
            decodeColour(block[8..16], false, px);
            var alphas: [8]u32 = undefined;
            alphaPalette(block[0], block[1], &alphas);
            const bits = std.mem.readInt(u48, block[2..8], .little);
            for (0..16) |i| {
                const idx: u3 = @truncate(bits >> @intCast(3 * i));
                px[i] = (px[i] & 0xffffff) | alphas[idx] << 24;
            }
        },
    }
}

/// v (0..255) to 0..max, rounded.
fn quant(v: u32, max: u32) u32 {
    return (v * max + 127) / 255;
}

fn to565(r: f32, g: f32, b: f32) u16 {
    const ri: u16 = @intFromFloat(std.math.clamp(@round(r * 31 / 255), 0, 31));
    const gi: u16 = @intFromFloat(std.math.clamp(@round(g * 63 / 255), 0, 63));
    const bi: u16 = @intFromFloat(std.math.clamp(@round(b * 31 / 255), 0, 31));
    return ri << 11 | gi << 5 | bi;
}

fn from565(c: u16) [3]u32 {
    const r: u32 = c >> 11;
    const g: u32 = (c >> 5) & 0x3f;
    const b: u32 = c & 0x1f;
    return .{ r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2 };
}

/// The block's colours (c0, c1 and the two between them, or the one between and transparent black).
fn colourPalette(c0: u16, c1: u16, four: bool) [4][3]u32 {
    const a = from565(c0);
    const b = from565(c1);
    var p: [4][3]u32 = .{ a, b, undefined, undefined };
    for (0..3) |k| {
        if (four) {
            p[2][k] = (2 * a[k] + b[k] + 1) / 3;
            p[3][k] = (a[k] + 2 * b[k] + 1) / 3;
        } else {
            p[2][k] = (a[k] + b[k]) / 2;
            p[3][k] = 0;
        }
    }
    return p;
}

fn rgb(p: u32) [3]f32 {
    return .{ @floatFromInt((p >> 16) & 0xff), @floatFromInt((p >> 8) & 0xff), @floatFromInt(p & 0xff) };
}

/// The colour half: the end points on the principal axis of the colours (the pixels in `transparent` left out and
/// given index 3 in the three-colour mode), each pixel the nearest of the palette.
fn encodeColour(px: *const [16]u32, transparent: ?u16, out: *[8]u8) void {
    const skip: u16 = transparent orelse 0;
    var n: f32 = 0;
    var mean: [3]f32 = .{ 0, 0, 0 };
    for (px, 0..) |p, i| {
        if (skip >> @intCast(i) & 1 != 0) continue;
        const c = rgb(p);
        for (0..3) |k| mean[k] += c[k];
        n += 1;
    }
    if (n == 0) {
        // all transparent: three-colour mode, every index 3
        std.mem.writeInt(u16, out[0..2], 0, .little);
        std.mem.writeInt(u16, out[2..4], 0, .little);
        std.mem.writeInt(u32, out[4..8], 0xffffffff, .little);
        return;
    }
    for (&mean) |*m| m.* /= n;
    // the covariance, and its main axis by power iteration
    var cov: [6]f32 = @splat(0);
    for (px, 0..) |p, i| {
        if (skip >> @intCast(i) & 1 != 0) continue;
        const c = rgb(p);
        const d = [3]f32{ c[0] - mean[0], c[1] - mean[1], c[2] - mean[2] };
        cov[0] += d[0] * d[0];
        cov[1] += d[0] * d[1];
        cov[2] += d[0] * d[2];
        cov[3] += d[1] * d[1];
        cov[4] += d[1] * d[2];
        cov[5] += d[2] * d[2];
    }
    // start from the covariance's column of the channel that varies most: never orthogonal to the main axis, as a
    // fixed start can be (red against blue: (1, 1, 1) is orthogonal to their axis)
    const diag = [3]f32{ cov[0], cov[3], cov[5] };
    var axis: [3]f32 = if (diag[0] >= diag[1] and diag[0] >= diag[2])
        .{ cov[0], cov[1], cov[2] }
    else if (diag[1] >= diag[2])
        .{ cov[1], cov[3], cov[4] }
    else
        .{ cov[2], cov[4], cov[5] };
    const start = @sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    axis = if (start < 1e-6) .{ 0.577, 0.577, 0.577 } else .{ axis[0] / start, axis[1] / start, axis[2] / start };
    for (0..8) |_| {
        const v = [3]f32{
            cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2],
            cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2],
            cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2],
        };
        const len = @sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (len < 1e-6) break;
        axis = .{ v[0] / len, v[1] / len, v[2] / len };
    }
    var lo: f32 = std.math.inf(f32);
    var hi: f32 = -std.math.inf(f32);
    for (px, 0..) |p, i| {
        if (skip >> @intCast(i) & 1 != 0) continue;
        const c = rgb(p);
        const t = (c[0] - mean[0]) * axis[0] + (c[1] - mean[1]) * axis[1] + (c[2] - mean[2]) * axis[2];
        lo = @min(lo, t);
        hi = @max(hi, t);
    }
    var c0 = to565(mean[0] + axis[0] * hi, mean[1] + axis[1] * hi, mean[2] + axis[2] * hi);
    var c1 = to565(mean[0] + axis[0] * lo, mean[1] + axis[1] * lo, mean[2] + axis[2] * lo);
    // four colours need c0 > c1, three (with transparency) c0 <= c1
    const three = transparent != null and transparent.? != 0;
    if (three) {
        if (c0 > c1) std.mem.swap(u16, &c0, &c1);
    } else if (c0 < c1) {
        std.mem.swap(u16, &c0, &c1);
    }
    const four = !three and c0 != c1;
    const pal = colourPalette(c0, c1, four);
    const usable: usize = if (four) 4 else if (three) 3 else 1;
    var indices: u32 = 0;
    for (px, 0..) |p, i| {
        var best: u32 = 0;
        if (skip >> @intCast(i) & 1 != 0) {
            best = 3;
        } else {
            const c = [3]u32{ (p >> 16) & 0xff, (p >> 8) & 0xff, p & 0xff };
            var best_d: u32 = std.math.maxInt(u32);
            for (pal[0..usable], 0..) |q, k| {
                var d: u32 = 0;
                for (0..3) |j| {
                    const e = @as(i32, @intCast(c[j])) - @as(i32, @intCast(q[j]));
                    d += @intCast(e * e);
                }
                if (d < best_d) {
                    best_d = d;
                    best = @intCast(k);
                }
            }
        }
        indices |= best << @intCast(2 * i);
    }
    std.mem.writeInt(u16, out[0..2], c0, .little);
    std.mem.writeInt(u16, out[2..4], c1, .little);
    std.mem.writeInt(u32, out[4..8], indices, .little);
}

fn decodeColour(block: *const [8]u8, dxt1: bool, px: *[16]u32) void {
    const c0 = std.mem.readInt(u16, block[0..2], .little);
    const c1 = std.mem.readInt(u16, block[2..4], .little);
    const indices = std.mem.readInt(u32, block[4..8], .little);
    // DXT3 / DXT5 always use four colours
    const four = !dxt1 or c0 > c1;
    const pal = colourPalette(c0, c1, four);
    for (0..16) |i| {
        const k: usize = (indices >> @intCast(2 * i)) & 3;
        const a: u32 = if (!four and k == 3) 0 else 0xff;
        px[i] = a << 24 | pal[k][0] << 16 | pal[k][1] << 8 | pal[k][2];
    }
}

fn alphaPalette(a0: u8, a1: u8, out: *[8]u32) void {
    const x: u32 = a0;
    const y: u32 = a1;
    out[0] = x;
    out[1] = y;
    if (a0 > a1) {
        for (1..7) |i| out[i + 1] = ((7 - @as(u32, @intCast(i))) * x + @as(u32, @intCast(i)) * y + 3) / 7;
    } else {
        for (1..5) |i| out[i + 1] = ((5 - @as(u32, @intCast(i))) * x + @as(u32, @intCast(i)) * y + 2) / 5;
        out[6] = 0;
        out[7] = 255;
    }
}

/// DXT5's alpha: the eight-value mode between the block's largest and smallest alpha, or the six-value mode when the
/// block has 0 or 255 besides other values (those two are exact in it), whichever fits closer.
fn encodeAlpha5(px: *const [16]u32, out: *[8]u8) void {
    var lo: u8 = 255;
    var hi: u8 = 0;
    var lo6: u8 = 255; // without 0 and 255
    var hi6: u8 = 0;
    for (px) |p| {
        const a: u8 = @intCast(p >> 24);
        lo = @min(lo, a);
        hi = @max(hi, a);
        if (a != 0 and a != 255) {
            lo6 = @min(lo6, a);
            hi6 = @max(hi6, a);
        }
    }
    var best_err: u32 = std.math.maxInt(u32);
    var best: [8]u8 = undefined;
    // eight values between the ends (a0 == a1 is the six-value mode, with 0 and 255 too)
    tryAlpha(px, hi, lo, &best, &best_err);
    if (lo6 <= hi6) tryAlpha(px, lo6, hi6, &best, &best_err) else tryAlpha(px, 0, 0, &best, &best_err);
    out.* = best;
}

fn tryAlpha(px: *const [16]u32, a0: u8, a1: u8, best: *[8]u8, best_err: *u32) void {
    var pal: [8]u32 = undefined;
    alphaPalette(a0, a1, &pal);
    var bits: u48 = 0;
    var err: u32 = 0;
    for (px, 0..) |p, i| {
        const a = p >> 24;
        var bi: u48 = 0;
        var bd: u32 = std.math.maxInt(u32);
        for (pal, 0..) |q, k| {
            const d = if (a > q) a - q else q - a;
            if (d < bd) {
                bd = d;
                bi = @intCast(k);
            }
        }
        err += bd * bd;
        bits |= bi << @intCast(3 * i);
    }
    if (err < best_err.*) {
        best_err.* = err;
        best[0] = a0;
        best[1] = a1;
        std.mem.writeInt(u48, best[2..8], bits, .little);
    }
}

// ---- tests ---------------------------------------------------------------------------------------------------

const testing = std.testing;

fn roundTrip(kind: Kind, px: *const [16]u32) [16]u32 {
    var block: [16]u8 = undefined;
    encodeBlock(kind, px, &block);
    var out: [16]u32 = undefined;
    decodeBlock(kind, &block, &out);
    return out;
}

fn maxChannelError(a: *const [16]u32, b: *const [16]u32, alpha: bool) u32 {
    var m: u32 = 0;
    for (a, b) |x, y| {
        const channels: u32 = if (alpha) 4 else 3;
        for (0..channels) |c| {
            const s: u5 = @intCast(8 * c);
            const cx = (x >> s) & 0xff;
            const cy = (y >> s) & 0xff;
            m = @max(m, if (cx > cy) cx - cy else cy - cx);
        }
    }
    return m;
}

test "a flat block decodes to its colour (within 565)" {
    const px: [16]u32 = @splat(0xff336699);
    for ([_]Kind{ .dxt1, .dxt3, .dxt5 }) |k| {
        const out = roundTrip(k, &px);
        try testing.expect(maxChannelError(&px, &out, true) <= 4);
    }
}

test "four colours on a line are kept, a gradient within half a step" {
    var px: [16]u32 = undefined;
    for (&px, 0..) |*p, i| {
        const v: u32 = @intCast(i % 4 * 85);
        p.* = 0xff000000 | v << 16 | (255 - v) << 8 | v / 2;
    }
    try testing.expect(maxChannelError(&px, &roundTrip(.dxt1, &px), true) <= 8);
    for (&px, 0..) |*p, i| {
        const v: u32 = @intCast(i * 17);
        p.* = 0xff000000 | v << 16 | (255 - v) << 8 | v / 2;
    }
    // four colours over 0..255 are 85 apart
    try testing.expect(maxChannelError(&px, &roundTrip(.dxt1, &px), true) <= 48);
}

test "dxt1: the colour key's transparent pixels stay transparent black, the others opaque" {
    var px: [16]u32 = @splat(0xffc08040);
    px[0] = 0;
    px[5] = 0;
    px[15] = 0x10ffffff; // below the threshold
    const out = roundTrip(.dxt1, &px);
    for (out, 0..) |p, i| {
        if (i == 0 or i == 5 or i == 15) {
            try testing.expectEqual(@as(u32, 0), p);
        } else {
            try testing.expectEqual(@as(u32, 0xff), p >> 24);
        }
    }
    const all: [16]u32 = @splat(0);
    try testing.expectEqualSlices(u32, &all, &roundTrip(.dxt1, &all));
}

test "dxt3 keeps 4-bit alpha" {
    var px: [16]u32 = undefined;
    for (&px, 0..) |*p, i| p.* = @as(u32, @intCast(i * 17)) << 24 | 0x404040;
    const out = roundTrip(.dxt3, &px);
    for (px, out) |a, b| try testing.expectEqual(a >> 24, b >> 24);
}

test "dxt5: 0 and 255 stay exact, the rest close" {
    var px: [16]u32 = undefined;
    for (&px, 0..) |*p, i| p.* = @as(u32, @intCast(if (i < 4) 0 else if (i < 8) 255 else 100 + i * 5)) << 24 | 0x804020;
    const out = roundTrip(.dxt5, &px);
    for (px, out, 0..) |a, b, i| {
        if (i < 8) try testing.expectEqual(a >> 24, b >> 24);
    }
    try testing.expect(maxChannelError(&px, &out, true) <= 8);
    // a block of only 0 and 255
    for (&px, 0..) |*p, i| p.* = if (i % 3 == 0) 0 else 0xff000000;
    const bw = roundTrip(.dxt5, &px);
    for (px, bw) |a, b| try testing.expectEqual(a >> 24, b >> 24);
}

test "dxt1 four-colour blocks keep c0 > c1" {
    var px: [16]u32 = undefined;
    for (&px, 0..) |*p, i| p.* = if (i % 2 == 0) 0xff0000ff else 0xffff0000;
    var block: [8]u8 = undefined;
    encodeBlock(.dxt1, &px, &block);
    try testing.expect(std.mem.readInt(u16, block[0..2], .little) > std.mem.readInt(u16, block[2..4], .little));
    var out: [16]u32 = undefined;
    decodeBlock(.dxt1, &block, &out);
    try testing.expect(maxChannelError(&px, &out, true) <= 8);
}
