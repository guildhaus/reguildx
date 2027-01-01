//! The Zig half of the game: every unit moved from C is imported here.
//!
//! A unit's `export fn`s keep the C names, calling convention and types (c_int, c_ulong, [*c]T ...) so the
//! remaining C callers link to them unchanged. Where a unit has a Zig API of its own, the exports are a thin
//! layer next to it (vfs_c.zig next to vfs.zig), which goes once its C callers have moved too; Zig callers use
//! the Zig API (vfs.zig uses zio.zig). Declarations of C functions and data the Zig code calls go next to their
//! use (`extern fn`), or through `@cImport` of an include/ header.

const builtin = @import("builtin");
const std = @import("std");

/// A panic ends in the game's crash record (include/crash.h crash_Panic): the default ends with exit code 3 and
/// leaves none.
pub const panic = if (builtin.is_test)
    std.debug.FullPanic(std.debug.defaultPanic)
else
    std.debug.FullPanic(crashPanic);

fn crashPanic(msg: []const u8, _: ?usize) noreturn {
    crash_Panic(msg.ptr, @intCast(@min(msg.len, 0xffff)));
    unreachable;
}
extern fn crash_Panic(msg: [*]const u8, len: c_uint) callconv(.c) noreturn;

/// The compression (vfs.zig; tests/zio_test.zig tests it).
pub const zio = @import("zio.zig");
/// The virtual file system, and vfs_c.zig its vfs_* for the C half (include/vfs.h). It scans directories with
/// Win32, so a test run on another host leaves it out.
pub const vfs = if (builtin.os.tag == .windows) @import("vfs.zig") else struct {};
const vfs_c = if (builtin.os.tag == .windows) @import("vfs_c.zig") else struct {};
/// The .form files of the 2D GUI (tools/form.zig).
pub const form = @import("form.zig");
/// Patches to .form files (tools/form.zig).
pub const form_patch = @import("form_patch.zig");
/// Zip archives, written (the game reads them through zio.zig).
pub const zip = @import("zip.zig");
/// The archives made of assets/ (tools/form.zig), and assets_c.zig the game's own making of them where it runs from
/// the install (include/assets.h; it reads archives through vfs.zig, so Windows only, as vfs).
pub const assets = @import("assets.zig");
const assets_c = if (builtin.os.tag == .windows) @import("assets_c.zig") else struct {};
/// The simulation's random generator (world/simrng.zig), and simrng_c.zig its simrng_* for the C half
/// (include/simrng.h).
pub const simrng = @import("world").simrng;
const simrng_c = @import("simrng_c.zig");
/// The rules of the AI on every machine (the home's remap, the sends' classes in a shared region),
/// and aishared_c.zig their exports for the C half (include/aishared.h).
pub const aishared = @import("aishared.zig");
const aishared_c = @import("aishared_c.zig");
/// The scripted test player's scripts (include/testplay.h), and testplay_c.zig their C layer. The player's commands
/// are the sim's (src/zig/sim/, an object of its own).
pub const testplay = @import("testplay.zig");
const testplay_c = @import("testplay_c.zig");
/// The checksum log's rows, hashes and format (include/netsum.h), and netsum_c.zig its ns_* for src/netsum.c
/// (include/netsumfmt.h).
pub const netsum = @import("netsum.zig");
const netsum_c = @import("netsum_c.zig");
/// The hashes of the build and the game data that every game's hello carries (include/ver.h).
pub const ver = @import("ver.zig");
/// The deterministic math (src/zig/dmath/, a module of its own) for the C half (include/dmath.h).
const dmath_c = @import("dmath_c.zig");
/// The frames' blend between the last two ticks, and drawclock_c.zig its clock for the C half (include/drawclock.h).
pub const drawclock = @import("drawclock.zig");
const drawclock_c = @import("drawclock_c.zig");
/// The draw-only transform before the step that last moved an object, and drawprev_c.zig its hook for the C half
/// (include/d3.h D3DRAWPREV).
pub const drawprev = @import("drawprev.zig");
const drawprev_c = @import("drawprev_c.zig");
/// The transform a frame draws a moving object with between its last two ticks, and drawblend_c.zig its exports for
/// the C half (include/d3.h D3BLENDNODE).
pub const drawblend = @import("drawblend.zig");
const drawblend_c = @import("drawblend_c.zig");
/// A save game's preview in the header's form, and preview_c.zig its exports for the C half (include/preview.h).
pub const preview = @import("preview.zig");
const preview_c = @import("preview_c.zig");

comptime {
    _ = vfs_c;
    _ = assets_c;
    _ = simrng_c;
    _ = aishared_c;
    _ = testplay_c;
    _ = netsum_c;
    _ = ver;
    _ = dmath_c;
    _ = drawclock_c;
    _ = drawprev_c;
    _ = drawblend_c;
    _ = preview_c;
}

test {
    @import("std").testing.refAllDecls(@This());
    _ = @import("zio.zig");
    _ = vfs;
    _ = vfs_c;
    _ = @import("form.zig");
    _ = @import("form_patch.zig");
    _ = @import("zip.zig");
    _ = @import("assets.zig");
    _ = assets_c;
    _ = simrng_c;
    _ = aishared_c;
    _ = testplay_c;
    _ = netsum_c;
    _ = dmath_c;
    _ = drawclock_c;
    _ = drawprev_c;
    _ = drawblend_c;
    _ = preview_c;
    _ = @import("world_rules.zig");
}
