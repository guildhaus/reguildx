//! A player's command applied to the world: what every machine runs when the command's message arrives
//! (sim_c.zig pcmd_Arrived). A function of the command and of state that is the same on every machine: no reads
//! of the interface, the selection, the scene or the local AI, and draws only from the simulation's generator.
//!
//! A command applies only to what its issuer holds; each command's file (cmd/) has its rule.

const std = @import("std");
const world = @import("world.zig");
const command = @import("command.zig");
const World = world.World;
const NetId = world.NetId;
const Command = command.Command;

const commands = @typeInfo(Command).@"union";

/// No such player, or any command's refusal.
pub const ApplyError = E: {
    var e = error{NoPlayer};
    for (commands.field_types) |T| e = e || T.ApplyError;
    break :E e;
};

/// What a command changed, by command: its Effect.
pub const Effect = E: {
    var types: [commands.field_types.len]type = undefined;
    for (commands.field_types, &types) |T, *t| t.* = T.Effect;
    break :E @Union(.auto, command.Kind, commands.field_names, &types, &@splat(.{}));
};

pub fn apply(w: *const World, issuer: NetId, cmd: Command) ApplyError!Effect {
    const p = w.player(issuer) orelse return error.NoPlayer;
    switch (cmd) {
        inline else => |c, k| return @unionInit(Effect, @tagName(k), try c.apply(w, p)),
    }
}

// ---- tests ----------------------------------------------------------------------------------------------------

/// player 623 (character 1) owns building 420, player 624 (character 2) building 428; 430 has no owner
pub fn testWorld(t: *world.TestWorld) struct { w: World, b420: world.Building, b428: world.Building } {
    _ = t.addPlayer(1, 623);
    _ = t.addPlayer(2, 624);
    const b420 = t.addBuilding(0, 420, @fromBackingInt(@intCast(1)), 100, 2);
    const b428 = t.addBuilding(1, 428, @fromBackingInt(@intCast(2)), 100, 2);
    _ = t.addBuilding(2, 430, null, 100, 2);
    return .{ .w = t.world(), .b420 = b420, .b428 = b428 };
}
