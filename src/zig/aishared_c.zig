//! include/aishared.h: aishared.zig's rules for the C half (src/aishared.c, src/cm.c).

const aishared = @import("aishared.zig");

/// the player index that runs the home `slot` now (aishared.liveSlot)
export fn ai_LiveSlot(slot: c_int, players: c_int, left: c_uint) callconv(.c) c_int {
    const n = std.math.cast(u8, players) orelse return 0;
    const k = std.math.cast(u8, slot) orelse return slot;
    return aishared.liveSlot(k, n, left);
}

/// what message type `t` does in a shared region: a CM_SHARED_* (aishared.SendClass)
export fn cm_SharedClass(t: u8) callconv(.c) c_int {
    return @backingInt(aishared.sendClass(@fromBackingInt(@intCast(t))));
}

/// whether action `act`'s execute runs in the character pass's shared region on every machine (aishared.execStep)
export fn ai_ExecShared(act: c_int) callconv(.c) c_int {
    const id = std.math.cast(u8, act) orelse return 0;
    return @intFromBool(aishared.execStep(@fromBackingInt(id)) != .home);
}

const std = @import("std");

test "include/aishared.h numbers the send classes as aishared.zig" {
    const h = @import("aishared_h");
    const S = aishared.SendClass;
    try std.testing.expectEqual(@backingInt(S.in_place), h.CM_SHARED_IN_PLACE);
    try std.testing.expectEqual(@backingInt(S.group_begin), h.CM_SHARED_GROUP_BEGIN);
    try std.testing.expectEqual(@backingInt(S.group_end), h.CM_SHARED_GROUP_END);
    try std.testing.expectEqual(@backingInt(S.event), h.CM_SHARED_EVENT);
    try std.testing.expectEqual(@backingInt(S.session), h.CM_SHARED_SESSION);
}

test "the C layer's live slot and class" {
    try std.testing.expectEqual(@as(c_int, 0), ai_LiveSlot(1, 2, 0b10));
    try std.testing.expectEqual(@as(c_int, 1), ai_LiveSlot(1, 2, 0));
    try std.testing.expectEqual(@as(c_int, 0), ai_LiveSlot(0, -1, 0));
    try std.testing.expectEqual(@as(c_int, 3), cm_SharedClass(0x1c));
    try std.testing.expectEqual(@as(c_int, 0), cm_SharedClass(0x5a));
    try std.testing.expectEqual(@as(c_int, 4), cm_SharedClass(0xff));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x1a));
    try std.testing.expectEqual(@as(c_int, 0), ai_ExecShared(0x1b));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x44));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x3b));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x27));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x0f));
    try std.testing.expectEqual(@as(c_int, 0), ai_ExecShared(0x0c));
    try std.testing.expectEqual(@as(c_int, 1), ai_ExecShared(0x32));
    try std.testing.expectEqual(@as(c_int, 0), ai_ExecShared(0x35));
    try std.testing.expectEqual(@as(c_int, 0), ai_ExecShared(-1));
}
