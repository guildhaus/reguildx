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

/// the class of a send that names an event of the kind `kind` (-1: none), a CM_SHARED_* (aishared.sendClassOf)
export fn cm_SharedClassOf(t: u8, kind: c_int) callconv(.c) c_int {
    const k = std.math.cast(u8, kind);
    return @backingInt(aishared.sendClassOf(@fromBackingInt(@intCast(t)), k));
}

/// the class of a system message of the kind `kind`, a CM_SHARED_* (aishared.sysClass)
export fn cm_SharedSysClass(kind: u8) callconv(.c) c_int {
    return @backingInt(aishared.sysClass(kind));
}

/// whether the event kind is shared simulation (aishared.shared_kinds)
export fn he_KindShared(kind: c_int) callconv(.c) c_int {
    const k = std.math.cast(u8, kind) orelse return 0;
    return @intFromBool(aishared.kindShared(k));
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
    try std.testing.expectEqual(@backingInt(S.by_call), h.CM_SHARED_BY_CALL);
}

test "the C layer's live slot and class" {
    try std.testing.expectEqual(@as(c_int, 0), ai_LiveSlot(1, 2, 0b10));
    try std.testing.expectEqual(@as(c_int, 1), ai_LiveSlot(1, 2, 0));
    try std.testing.expectEqual(@as(c_int, 0), ai_LiveSlot(0, -1, 0));
    try std.testing.expectEqual(@as(c_int, 3), cm_SharedClass(0x1c));
    try std.testing.expectEqual(@as(c_int, 5), cm_SharedClass(0x5a));
    try std.testing.expectEqual(@as(c_int, 4), cm_SharedClass(0xff));
    try std.testing.expectEqual(@as(c_int, 0), cm_SharedClass(0x66));
    try std.testing.expectEqual(@as(c_int, 5), cm_SharedClassOf(0x1c, 0x80));
    try std.testing.expectEqual(@as(c_int, 3), cm_SharedClassOf(0x1c, 0x84));
    try std.testing.expectEqual(@as(c_int, 3), cm_SharedClassOf(0x1c, -1));
    try std.testing.expectEqual(@as(c_int, 5), cm_SharedSysClass(0x45));
    try std.testing.expectEqual(@as(c_int, 4), cm_SharedSysClass(0x0e));
    try std.testing.expectEqual(@as(c_int, 1), he_KindShared(0x81));
    try std.testing.expectEqual(@as(c_int, 0), he_KindShared(0x84));
    try std.testing.expectEqual(@as(c_int, 0), he_KindShared(0x180));
}
