//! The transform an object had before the simulation step that last moved it (include/d3.h D3DRAWPREV), kept for
//! the frames that draw between two ticks (drawclock.zig). Presentation only: the simulation never reads it.
//!
//! The setters of an object's place, offset and angles (d3_SetObjectPos, d3_SetObject078, d3_SetObjectRot), a
//! direct write of them and a move to another scene first capture: inside a step (sv_SimTick) the first write of
//! that step copies the values the write is about to change; outside a step the write places the object at once
//! (snap), as do its creation and its showing.

const std = @import("std");

/// include/d3.h D3DRAWPREV
pub const Prev = extern struct {
    pos: [3]f32,
    offset: [3]f32,
    rot: [3]f32,
    scene: ?*anyopaque,
    /// the step the values were taken in, or the one the object was placed in at once
    stamp: u32,
    /// nonzero: placed at once since the last capture, drawn where it is
    snap: u8,
    pad: [3]u8 = .{ 0, 0, 0 },

    comptime {
        // include/d3.h d3_chk_drawprev_size, the game's 32-bit target
        std.debug.assert(@sizeOf(usize) != 4 or @sizeOf(Prev) == 48);
    }
};

/// The object's transform now.
pub const Now = struct {
    pos: *const [3]f32,
    offset: *const [3]f32,
    rot: *const [3]f32,
    scene: ?*anyopaque,
};

pub const Hook = struct {
    /// the steps begun so far: the serial the stamps count
    step: u32 = 0,
    in_step: bool = false,

    pub fn begin(h: *Hook) void {
        h.step +%= 1;
        h.in_step = true;
    }

    pub fn end(h: *Hook) void {
        h.in_step = false;
    }

    /// before a write of the object's transform
    pub fn capture(h: *const Hook, p: *Prev, now: Now) void {
        if (!h.in_step) return h.snap(p);
        if (p.stamp == h.step) return;
        p.pos = now.pos.*;
        p.offset = now.offset.*;
        p.rot = now.rot.*;
        p.scene = now.scene;
        p.stamp = h.step;
        p.snap = 0;
    }

    /// placed at once: created, shown, or moved outside a step. Within the step it happens in, later writes take
    /// nothing, so that the frames draw it where it ends up
    pub fn snap(h: *const Hook, p: *Prev) void {
        p.stamp = h.step;
        p.snap = 1;
    }
};

// ---- tests -----------------------------------------------------------------------------------------------------

const testing = std.testing;

const Obj = struct {
    pos: [3]f32 = .{ 0, 0, 0 },
    offset: [3]f32 = .{ 0, 0, 0 },
    rot: [3]f32 = .{ 0, 0, 0 },
    scene: ?*anyopaque = null,
    prev: Prev = undefined,

    fn now(o: *const Obj) Now {
        return .{ .pos = &o.pos, .offset = &o.offset, .rot = &o.rot, .scene = o.scene };
    }

    /// a setter: the hook, then the write
    fn setPos(o: *Obj, h: *const Hook, p: [3]f32) void {
        h.capture(&o.prev, o.now());
        o.pos = p;
    }

    fn setRot(o: *Obj, h: *const Hook, r: [3]f32) void {
        h.capture(&o.prev, o.now());
        o.rot = r;
    }

    /// d3_InitObject: snapped first, then its own setters
    fn init(o: *Obj, h: *const Hook) void {
        h.snap(&o.prev);
        o.setRot(h, .{ 0, 0, 0 });
        o.setPos(h, .{ 0, 0, 0 });
    }
};

test "the first write of a step keeps the values before it, the later ones of that step none" {
    var h: Hook = .{};
    var o: Obj = .{};
    o.init(&h);
    o.setPos(&h, .{ 1, 2, 3 });
    o.offset = .{ 0, 5, 0 };
    o.rot = .{ 0, 0.5, 0 };
    h.begin();
    o.setPos(&h, .{ 2, 2, 3 });
    o.setRot(&h, .{ 0, 1, 0 });
    o.setPos(&h, .{ 3, 2, 3 });
    h.end();
    try testing.expectEqual([3]f32{ 1, 2, 3 }, o.prev.pos);
    try testing.expectEqual([3]f32{ 0, 5, 0 }, o.prev.offset);
    try testing.expectEqual([3]f32{ 0, 0.5, 0 }, o.prev.rot);
    try testing.expectEqual(h.step, o.prev.stamp);
    try testing.expectEqual(@as(u8, 0), o.prev.snap);
    h.begin();
    o.setPos(&h, .{ 4, 2, 3 });
    h.end();
    try testing.expectEqual([3]f32{ 3, 2, 3 }, o.prev.pos);
    try testing.expectEqual([3]f32{ 0, 1, 0 }, o.prev.rot);
}

test "a step that does not write the object leaves its stamp behind" {
    var h: Hook = .{};
    var o: Obj = .{};
    h.begin();
    o.init(&h);
    h.end();
    h.begin();
    o.setPos(&h, .{ 1, 0, 0 });
    h.end();
    const moved = h.step;
    h.begin();
    h.end();
    try testing.expectEqual(moved, o.prev.stamp);
    try testing.expect(o.prev.stamp != h.step);
}

test "a write outside a step snaps, and the next step's first write starts from there" {
    var h: Hook = .{};
    var o: Obj = .{};
    o.init(&h);
    h.begin();
    o.setPos(&h, .{ 1, 0, 0 });
    h.end();
    try testing.expectEqual(@as(u8, 0), o.prev.snap);
    o.setPos(&h, .{ 50, 0, 0 });
    try testing.expectEqual(@as(u8, 1), o.prev.snap);
    h.begin();
    o.setPos(&h, .{ 51, 0, 0 });
    h.end();
    try testing.expectEqual(@as(u8, 0), o.prev.snap);
    try testing.expectEqual([3]f32{ 50, 0, 0 }, o.prev.pos);
}

test "an object made inside a step stays snapped through that step's writes" {
    var h: Hook = .{};
    h.begin();
    h.end();
    h.begin();
    // a new object's memory: whatever was there
    const garbage: Prev = .{
        .pos = .{ 9, 9, 9 },
        .offset = .{ 9, 9, 9 },
        .rot = .{ 9, 9, 9 },
        .scene = null,
        .stamp = 1234,
        .snap = 0,
    };
    var o: Obj = .{ .prev = garbage };
    o.init(&h);
    o.setPos(&h, .{ 7, 0, 7 });
    h.end();
    try testing.expectEqual(@as(u8, 1), o.prev.snap);
    try testing.expectEqual(h.step, o.prev.stamp);
    h.begin();
    o.setPos(&h, .{ 8, 0, 7 });
    h.end();
    try testing.expectEqual(@as(u8, 0), o.prev.snap);
    try testing.expectEqual([3]f32{ 7, 0, 7 }, o.prev.pos);
}

test "a clone starts snapped whatever its source's draw fields" {
    var h: Hook = .{};
    var src: Obj = .{};
    src.init(&h);
    h.begin();
    src.setPos(&h, .{ 1, 1, 1 });
    // d3_CloneObject: d3_InitObject on the new object, then the source's fields copied without the setters
    var clone: Obj = .{ .prev = src.prev };
    clone.init(&h);
    clone.pos = src.pos;
    clone.setRot(&h, .{ 0, 2, 0 });
    h.end();
    try testing.expectEqual(@as(u8, 1), clone.prev.snap);
    try testing.expectEqual(@as(u8, 0), src.prev.snap);
}

test "showing an object or moving it to another scene inside a step" {
    var h: Hook = .{};
    var o: Obj = .{};
    o.init(&h);
    var scene_a: u8 = 0;
    var scene_b: u8 = 0;
    o.scene = &scene_a;
    h.begin();
    // a move to another scene captures before the scene changes: the frames see the scenes differ
    h.capture(&o.prev, o.now());
    o.scene = &scene_b;
    o.setPos(&h, .{ 5, 0, 5 });
    h.end();
    try testing.expectEqual(@as(?*anyopaque, &scene_a), o.prev.scene);
    h.begin();
    // shown (d3if_Show), then placed: drawn where it ends up
    h.snap(&o.prev);
    o.setPos(&h, .{ 6, 0, 5 });
    h.end();
    try testing.expectEqual(@as(u8, 1), o.prev.snap);
}
