//! The sim's exports for server.dll, the root of the server's sim object (build.zig): the server applies every
//! player command to its own copy of the state before it relays the message (srv/cm.c cm_ExSysMessage), as it
//! applied the field values the commands replace, so that its own rules (a sale's reserve, srv/cm.c
//! cm_ExSellObjekt) read what the players' machines read. It issues none: nothing here reaches the local player or
//! sending (boundary.zig), which the server does not link.

const boundary = @import("boundary.zig");
const arrive = @import("arrive.zig");

/// The handler of CMSYS_PLAYER_CMD on the server.
export fn pcmd_Arrived(msg: *const boundary.CSysMessage) callconv(.c) c_int {
    return arrive.arrived(msg);
}
