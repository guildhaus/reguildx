//! The sim's exports for the C half, the root of the game's sim object (build.zig; the game's only, the server has
//! no player commands): the player's commands (include/pcmd.h), issued by the interface and the scripted test
//! player, applied by every machine when their message arrives (cm.c cm_ExSysMessage, CMSYS_PLAYER_CMD).

const std = @import("std");
const world = @import("world.zig");
const boundary = @import("boundary.zig");
const command = @import("command.zig");
const apply = @import("apply.zig");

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

/// The handler of CMSYS_PLAYER_CMD: runs the command on this machine; the slot state for the sender
/// (CM_SLOT_DONE, CM_SLOT_REFUSED when the message is malformed or the command does not apply).
export fn pcmd_Arrived(msg: *const boundary.CSysMessage) callconv(.c) c_int {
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
