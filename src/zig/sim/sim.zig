//! The sim: the game's state and rules in Zig, on the game's records (world.zig). Its exports for the C half are
//! sim_c.zig, the root of the game's sim object; this is the root of its tests (`zig build test`, sim_test).

pub const world = @import("world.zig");
pub const command = @import("command.zig");
pub const apply = @import("apply.zig");
pub const boundary = @import("boundary.zig");
pub const wire = @import("wire.zig");
const cmd_rules = @import("cmd_rules.zig");

comptime {
    @import("world").exportAllGlobals();
}

test {
    _ = world;
    _ = command;
    _ = apply;
    _ = boundary;
    _ = wire;
    _ = cmd_rules;
}
