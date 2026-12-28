//! A save game's preview: the 160 x 120 image ls.c ai_ScrImage_arr in R5G6B5, the format the TL's shot
//! (tl:0x5c5270) makes and its raw objects draw at any display format, and its form in the save header, three bytes
//! r, g, b a pixel.
//!
//! The TL converts between the two with dd_SplitRGB (tl:0x419810, at tl:0x507c1e) and dd_RGB (tl:0x419760, at
//! tl:0x50b48d and tl:0x5c541f), which pack in the display's format instead: on a 32-bit display it wrote each pixel
//! as (its high byte, 0, 0) and read that back as the high byte alone, so a preview lost its blue and most of its
//! green. This converts as R5G6B5 always, which fixes the original's bug. The DirectDraw game (GildeGold.exe) kept
//! the shot in the display's 16-bit format, so its conversion matched.

const std = @import("std");

pub const pixels = 160 * 120;

pub const Image = [pixels]u16;
pub const Rgb = [pixels * 3]u8;

pub fn pack(r: u8, g: u8, b: u8) u16 {
    return @as(u16, r >> 3) << 11 | @as(u16, g >> 2) << 5 | b >> 3;
}

pub fn toRgb(img: *const Image, rgb: *Rgb) void {
    for (img, 0..) |c, i| {
        rgb[i * 3] = @truncate((c >> 11) << 3);
        rgb[i * 3 + 1] = @truncate(((c >> 5) & 0x3f) << 2);
        rgb[i * 3 + 2] = @truncate((c & 0x1f) << 3);
    }
}

/// A header the original's bug wrote (every pixel's green and blue 0) is shown as the original showed it: its low
/// bytes were never written.
pub fn fromRgb(rgb: *const Rgb, img: *Image) void {
    if (isHighBytesOnly(rgb)) {
        for (img, 0..) |*c, i| c.* = @as(u16, rgb[i * 3]) << 8;
        return;
    }
    for (img, 0..) |*c, i| c.* = pack(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
}

fn isHighBytesOnly(rgb: *const Rgb) bool {
    var i: usize = 0;
    while (i < rgb.len) : (i += 3) {
        if (rgb[i + 1] != 0 or rgb[i + 2] != 0) return false;
    }
    return true;
}

/// The TL's round trip on a 32-bit display (dd_SplitRGB's and dd_RGB's X8R8G8B8 branches, the result cut to 16 bits)
fn tlRoundTrip32(c: u16) u16 {
    const r: u8 = @truncate(@as(u32, c) >> 8);
    const g: u8 = @truncate(@as(u32, c) >> 16);
    const b: u8 = @truncate(@as(u32, c) >> 24);
    const packed_: u32 = @as(u32, b) << 24 | @as(u32, g) << 16 | @as(u32, r) << 8;
    return @truncate(packed_);
}

test "the TL's conversion on a 32-bit display keeps only the high byte" {
    const sky = pack(0x60, 0x90, 0xd8);
    try std.testing.expectEqual(@as(u16, 0x649b), sky);
    try std.testing.expectEqual(@as(u16, 0x6400), tlRoundTrip32(sky));
}

test "a preview survives the header unchanged" {
    var img: Image = undefined;
    for (&img, 0..) |*c, i| c.* = @truncate(i *% 0x9e37 +% 0x1234);
    img[0] = pack(0x60, 0x90, 0xd8);
    var rgb: Rgb = undefined;
    toRgb(&img, &rgb);
    try std.testing.expectEqualSlices(u8, &.{ 0x60, 0x90, 0xd8 }, rgb[0..3]);
    var back: Image = undefined;
    fromRgb(&rgb, &back);
    try std.testing.expectEqualSlices(u16, &img, &back);
}

test "a 24-bit picture packs into R5G6B5" {
    var rgb: Rgb = @splat(0);
    rgb[0..6].* = .{ 0xff, 0x00, 0x00, 0x08, 0x84, 0xf8 };
    var img: Image = undefined;
    fromRgb(&rgb, &img);
    try std.testing.expectEqual(@as(u16, 0xf800), img[0]);
    try std.testing.expectEqual(@as(u16, 0x0c3f), img[1]);
}

test "a header the original's bug wrote is shown as before" {
    var rgb: Rgb = @splat(0);
    rgb[0] = 0x64;
    rgb[3] = 0xe0;
    var img: Image = undefined;
    fromRgb(&rgb, &img);
    try std.testing.expectEqual(@as(u16, 0x6400), img[0]);
    try std.testing.expectEqual(@as(u16, 0xe000), img[1]);
    try std.testing.expectEqual(tlRoundTrip32(pack(0x60, 0x90, 0xd8)), img[0]);
}
