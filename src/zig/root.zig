//! The Zig half of the game: every unit moved from C is imported here.
//!
//! A unit's `export fn`s keep the C names, calling convention and types (c_int, c_ulong, [*c]T ...) so the
//! remaining C callers link to them unchanged. Where a unit has a Zig API of its own, the exports are a thin
//! layer next to it (zio.zig and zio_c.zig), which goes once its C callers have moved too. Declarations of C
//! functions and data the Zig code calls go next to their use (`extern fn`), or through `@cImport` of an
//! include/ header.

/// The compression (tests/zio_test.zig uses it directly).
pub const zio = @import("zio.zig");
/// The .form files of the 2D GUI (tools/form.zig).
pub const form = @import("form.zig");
/// Patches to .form files (tools/form.zig).
pub const form_patch = @import("form_patch.zig");
/// Zip archives, written (the game reads them through zio.zig).
pub const zip = @import("zip.zig");
/// The archives made of assets/ (tools/form.zig).
pub const assets = @import("assets.zig");

comptime {
    _ = @import("zio_c.zig");
}

test {
    @import("std").testing.refAllDecls(@This());
    _ = @import("zio.zig");
    _ = @import("zio_c.zig");
    _ = @import("form.zig");
    _ = @import("form_patch.zig");
    _ = @import("zip.zig");
    _ = @import("assets.zig");
}
