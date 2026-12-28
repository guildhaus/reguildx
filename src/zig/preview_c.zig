//! include/preview.h's preview_ToRGB and preview_FromRGB: a save game's preview and its header form (preview.zig)
//! for the C half (ls.c, options.c).

const preview = @import("preview.zig");

export fn preview_ToRGB(img: *const preview.Image, rgb: *preview.Rgb) callconv(.c) void {
    preview.toRgb(img, rgb);
}

export fn preview_FromRGB(rgb: *const preview.Rgb, img: *preview.Image) callconv(.c) void {
    preview.fromRgb(rgb, img);
}
