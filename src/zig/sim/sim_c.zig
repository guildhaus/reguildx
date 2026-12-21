//! The sim's exports for the game, the root of the game's sim object (build.zig): the player's commands
//! (include/pcmd.h), issued by the interface and the scripted test player, and applied by every machine when their
//! message arrives (cm.c cm_ExSysMessage, CMSYS_PLAYER_CMD; arrive.zig). The server applies them as well, through
//! its own root sim_srv.zig: it issues none.

const std = @import("std");
const world = @import("world.zig");
const boundary = @import("boundary.zig");
const command = @import("command.zig");
const arrive = @import("arrive.zig");

export fn pcmd_SetLabour(bld: ?*boundary.CBuilding, wage: c_int, treatment: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue labour building %d wage %d treatment %d", @as(c_int, id), wage, treatment);
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .labour = .{
        .building = b.id(),
        .wage = requested(world.Wage, wage),
        .treatment = requested(world.Treatment, treatment),
    } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_RenameBuilding(bld: ?*boundary.CBuilding, name: [*:0]const u8) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue rename building %d name \"%s\"", @as(c_int, id), name);
    const n = world.BuildingName.fromBytes(std.mem.span(name)) orelse {
        boundary.trace("pcmd: rename building %d not issued: not a building name", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .rename_building = .{ .building = b.id(), .name = n } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_ChooseCrest(crest: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue crest %d", crest);
    const v = world.Crest.fromPicture(crest) orelse {
        boundary.trace("pcmd: crest %d not issued: not a crest", crest);
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .choose_crest = .{ .crest = v } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetBankFees(bld: ?*boundary.CBuilding, messenger_fee: c_int, exchange_fee: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue bank fees building %d messenger fee %d exchange fee %d", @as(c_int, id), messenger_fee, exchange_fee);
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .bank_fees = .{
        .building = b.id(),
        .messenger_fee = world.BankFee.clamp(messenger_fee),
        .exchange_fee = world.BankFee.clamp(exchange_fee),
    } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetBankInterest(bld: ?*boundary.CBuilding, interest: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue bank interest building %d interest %d", @as(c_int, id), interest);
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .bank_interest = .{
        .building = b.id(),
        .interest = world.BankInterest.clamp(interest),
    } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetCartEscort(cart: ?*boundary.CObject, escort: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart escort object %d escort %d", @as(c_int, id), escort);
    const v = world.CartEscort.fromInt(escort) orelse {
        boundary.trace("pcmd: cart escort object %d not issued: not an escort kind", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .cart_escort = .{ .object = o.id(), .escort = v } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetCartPatrolLevel(cart: ?*boundary.CObject, level: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart patrol level object %d level %d", @as(c_int, id), level);
    const v = world.CartPatrolLevel.fromInt(level) orelse {
        boundary.trace("pcmd: cart patrol level object %d not issued: not a patrol level", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .cart_patrol_level = .{ .object = o.id(), .level = v } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetCartPatrolOn(cart: ?*boundary.CObject, on: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart patrol on object %d on %d", @as(c_int, id), on);
    const v = std.enums.fromInt(world.CartPatrol, on) orelse {
        boundary.trace("pcmd: cart patrol on object %d not issued: neither off nor on", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .cart_patrol_on = .{ .object = o.id(), .patrol = v } } };
    return boundary.sendCommand(&command.encode(m));
}

export fn pcmd_SetGoodsReserve(goods: ?*boundary.CObject, reserve: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = goods orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue goods reserve object %d reserve %d", @as(c_int, id), reserve);
    const v = world.GoodsReserve.fromInt(reserve) orelse {
        boundary.trace("pcmd: goods reserve object %d not issued: not a reserve", @as(c_int, id));
        return -1;
    };
    const me = boundary.localPlayer() orelse return -1;
    const m: command.Message = .{ .issuer = me.netId(), .command = .{ .goods_reserve = .{ .object = o.id(), .reserve = v } } };
    return boundary.sendCommand(&command.encode(m));
}

/// below 0: unchanged; the rest taken into the range
fn requested(comptime T: type, v: c_int) ?T {
    return if (v < 0) null else T.clamp(v);
}

/// The handler of CMSYS_PLAYER_CMD (cm.c cm_ExSysMessage).
export fn pcmd_Arrived(msg: *const boundary.CSysMessage) callconv(.c) c_int {
    return arrive.arrived(msg);
}
