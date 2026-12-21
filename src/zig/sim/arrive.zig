//! A player command's arrival, the same on the game and the server (sim_c.zig and sim_srv.zig export it as
//! pcmd_Arrived): decodes the message, applies the command to this machine's state and traces the outcome.

const std = @import("std");
const world = @import("world.zig");
const boundary = @import("boundary.zig");
const command = @import("command.zig");
const apply = @import("apply.zig");

/// The slot state for the sender: CM_SLOT_DONE, CM_SLOT_REFUSED when the message is malformed or the command does not
/// apply.
pub fn arrived(msg: *const boundary.CSysMessage) c_int {
    const words = boundary.messageWords(msg);
    const m = command.decode(&words) catch |err| {
        const h = command.header(&words);
        boundary.trace("pcmd: command %d by %u refused: %s", @as(c_int, h.kind), @as(c_uint, h.issuer), @errorName(err).ptr);
        return boundary.slot_refused;
    };
    const w = world.World.game();
    const effect = apply.apply(&w, m.issuer, m.command) catch |err| {
        switch (m.command) {
            inline else => |c| traceLine(c, "writeRefused", .{ m.issuer, err }),
        }
        return boundary.slot_refused;
    };
    switch (m.command) {
        inline else => |c, k| traceLine(c, "writeApplied", .{ m.issuer, @field(effect, @tagName(k)) }),
    }
    return boundary.slot_done;
}

/// The command's trace line (its function write, with args after the command), cut at the buffer's end.
fn traceLine(c: anytype, comptime write: []const u8, args: anytype) void {
    var buf: [512]u8 = undefined;
    var out: std.Io.Writer = .fixed(buf[0 .. buf.len - 1]);
    @call(.auto, @field(@TypeOf(c), write), .{c} ++ args ++ .{&out}) catch {};
    buf[out.end] = 0;
    boundary.trace("%s", &buf);
}
