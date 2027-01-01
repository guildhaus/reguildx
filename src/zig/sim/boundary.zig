//! What the sim's exports (sim_c.zig) need of the C half besides the state: the records and messages as C passes
//! them, this machine's player, sending a player command, the slot states its handler returns and the network
//! trace. Like world.zig it
//! sees the C translation; the rules (apply.zig) and the commands (command.zig) never use it.

const std = @import("std");
const c = @import("game_c");
const world = @import("world.zig");
const command = @import("command.zig");

pub const CBuilding = @import("world").Building;
pub const CObject = @import("world").Object;
pub const CEvent = @import("world").Event;
pub const CChar = @import("world").Character;
pub const CSysMessage = c.G17SYSMSG;
pub const CSetting = @import("world").setting.ProductionSetting;

/// This machine's player, null before a game. Local: never read by a command's effect.
pub fn localPlayer() ?world.Player {
    if (c.ai_PlayerId == @backingInt(world.CharId.none)) return null;
    return .{ .raw = &@import("world").chars[c.ai_PlayerId] };
}

/// A line of the network trace (printf format).
pub const trace = c.netsum_Trace;

/// Returns the send slot.
pub fn sendCommand(words: *const command.Words) i32 {
    // the system message CMSYS_PLAYER_CMD with the words
    var copy = words.*;
    return c.cm_SendExSysMessage(c.CMSYS_PLAYER_CMD, &copy);
}

const message_arg_count = @typeInfo(@FieldType(CSysMessage, "arg")).array.len;

pub fn messageWords(m: *const CSysMessage) [message_arg_count]i32 {
    // G17SYSMSG.arg, unaligned in the message: copied word by word
    var out: [message_arg_count]i32 = undefined;
    for (&out, m.arg) |*o, a| o.* = a;
    return out;
}

/// The slot states the handler of a player command returns.
pub const slot_done: c_int = c.CM_SLOT_DONE;
pub const slot_refused: c_int = c.CM_SLOT_REFUSED;

test "messageWords: the unaligned words of a system message" {
    var m: CSysMessage = .{ .kind = c.CMSYS_PLAYER_CMD };
    m.arg[0] = 1;
    m.arg[message_arg_count - 1] = -1;
    const w = messageWords(&m);
    try std.testing.expectEqual(@as(i32, 1), w[0]);
    try std.testing.expectEqual(@as(i32, -1), w[message_arg_count - 1]);
}
