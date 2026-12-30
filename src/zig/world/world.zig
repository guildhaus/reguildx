//! The World: the state every machine of a game computes alike (docs/world.md), as Zig records. C sees them through
//! the header the build writes from these types (c_header.zig, `world.h`), and declares none of them itself. A
//! record holds no pointer: a reference to another World record is a Ref (ref.zig), anything else a machine keeps
//! for a record lives in a table of its own outside the World.

const std = @import("std");
const c_header = @import("c_header.zig");
const layout = @import("layout.zig");
const storage = @import("storage.zig");
const ref = @import("ref.zig");

pub const Ref = ref.Ref;
pub const nextGeneration = ref.nextGeneration;
pub const Global = c_header.Global;

/// The World's globals by their C names, in the header's order.
pub const globals = [_]Global{};

/// Defines the globals: once in the game, by the object that holds the World (src/zig/sim/sim_c.zig).
pub fn exportGlobals() void {
    storage.exportAll(&globals);
}

pub fn writeHeader(w: *std.Io.Writer) std.Io.Writer.Error!void {
    try c_header.write(w, "src/zig/world/", &globals);
}

comptime {
    for (globals) |g| layout.check(g.T);
}

test {
    _ = c_header;
    _ = layout;
    _ = ref;
}
