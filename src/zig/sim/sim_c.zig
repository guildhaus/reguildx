//! The sim's exports for the C half, the root of the game's sim object (build.zig; the game's only, the server has
//! no player commands): the player's commands (include/pcmd.h), issued by the interface and the scripted test
//! player, applied by every machine when their message arrives (cm.c cm_ExSysMessage, CMSYS_PLAYER_CMD).

const std = @import("std");
const world = @import("world.zig");
const boundary = @import("boundary.zig");
const command = @import("command.zig");
const apply = @import("apply.zig");

/// src/netsum.c: a line of the network trace (printf format)
extern fn netsum_Trace(fmt: [*:0]const u8, ...) callconv(.c) void;

/// The personnel book's command: the wage and the workers' treatment of bld (below 0: unchanged; taken into their ranges).
/// The send slot, -1: none (no building, no game).
export fn pcmd_SetLabour(bld: ?*boundary.CBuilding, wage: c_int, treatment: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    netsum_Trace("pcmd: issue labour building %d wage %d treatment %d", @as(c_int, id), wage, treatment);
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .labour = .{
        .building = b.id(),
        .wage = requested(world.Wage, wage),
        .treatment = requested(world.Treatment, treatment),
    } } };
    return boundary.sendCommand(&command.encode(m));
}

/// The building window's command: bld's new name (a world.BuildingName: at most 16 bytes, no control characters).
/// The send slot, -1: none (no building, no game, not such a name).
export fn pcmd_RenameBuilding(bld: ?*boundary.CBuilding, name: [*:0]const u8) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    netsum_Trace("pcmd: issue rename building %d name \"%s\"", @as(c_int, id), name);
    const n = world.BuildingName.fromBytes(std.mem.span(name)) orelse {
        netsum_Trace("pcmd: rename building %d not issued: not a building name", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .rename_building = .{ .building = b.id(), .name = n } } };
    return boundary.sendCommand(&command.encode(m));
}

/// below 0: unchanged; the rest taken into the range
fn requested(comptime T: type, v: c_int) ?T {
    return if (v < 0) null else T.clamp(v);
}

/// The handler of CMSYS_PLAYER_CMD: runs the command on this machine; the slot state for the sender
/// (CM_SLOT_DONE, CM_SLOT_REFUSED when the message is malformed or the command does not apply).
export fn pcmd_Arrived(msg: *const boundary.CSysMessage) callconv(.c) c_int {
    const words = boundary.messageWords(msg);
    const m = command.decode(&words) catch |err| {
        const h = command.header(&words);
        netsum_Trace("pcmd: command %d by %u refused: %s", @as(c_int, h.kind), @as(c_uint, h.issuer), @errorName(err).ptr);
        return boundary.slot_refused;
    };
    const issuer: c_uint = @backingInt(m.issuer);
    const w = world.World.game();
    const effect = apply.apply(&w, m.issuer, m.command) catch |err| {
        switch (m.command) {
            .labour => |l| netsum_Trace("pcmd: labour by %u building %d refused: %s", issuer, @as(c_int, @backingInt(l.building)), @errorName(err).ptr),
            .rename_building => |r| netsum_Trace("pcmd: rename by %u building %d refused: %s", issuer, @as(c_int, @backingInt(r.building)), @errorName(err).ptr),
        }
        return boundary.slot_refused;
    };
    switch (effect) {
        .labour => |e| {
            const b = e.building;
            const owner: c_uint = if (b.owner()) |o| @backingInt(o) else 0xffff;
            const btype: [*:0]const u8 = if (b.buildingType()) |t| @tagName(t) else "?";
            const changed = e.wage != b.wageRate() or e.treatment != b.treatment();
            netsum_Trace("pcmd: labour by %u building %d (%s, owner %u): wage %d -> %d, treatment %d -> %d%s", issuer, @as(c_int, @backingInt(b.id())), btype, owner, @as(c_int, e.wage), @as(c_int, b.wageRate()), @as(c_int, e.treatment), @as(c_int, b.treatment()), @as([*:0]const u8, if (changed) "" else " (unchanged)"));
        },
        .rename_building => |e| {
            const b = e.building;
            const master: c_uint = if (b.master()) |o| @backingInt(o) else 0xffff;
            const btype: [*:0]const u8 = if (b.buildingType()) |t| @tagName(t) else "?";
            const before = e.before.slice();
            const after = b.name();
            const changed = !std.mem.eql(u8, before, after.slice());
            netsum_Trace("pcmd: rename by %u building %d (%s, master %u): name \"%.*s\" -> \"%.*s\"%s", issuer, @as(c_int, @backingInt(b.id())), btype, master, @as(c_int, @intCast(before.len)), before.ptr, @as(c_int, @intCast(after.len)), after.slice().ptr, @as([*:0]const u8, if (changed) "" else " (unchanged)"));
        },
    }
    return boundary.slot_done;
}
