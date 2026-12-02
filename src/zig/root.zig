//! The Zig half of the game: every unit moved from C is imported here.
//!
//! A unit's `export fn`s keep the C names, calling convention and types (c_int, c_ulong, [*c]T ...) so the
//! remaining C callers link to them unchanged. Declarations of C functions and data the Zig code calls go
//! next to their use (`extern fn`), or through `@cImport` of an include/ header.

comptime {
    _ = @import("adler32.zig");
    _ = @import("crc32.zig");
    _ = @import("zio.zig");
}

test {
    @import("std").testing.refAllDecls(@This());
    _ = @import("adler32.zig");
    _ = @import("crc32.zig");
    _ = @import("zio.zig");
}
