//! include/d3.h's d3draw_*: the hook of the draw-only previous transform (drawprev.zig) for the C half. One hook,
//! the game thread's.

const drawprev = @import("drawprev.zig");

pub var hook: drawprev.Hook = .{};

/// sv_SimTick: a step begins
export fn d3draw_BeginStep() callconv(.c) void {
    hook.begin();
}

/// sv_SimTick: the step ends
export fn d3draw_EndStep() callconv(.c) void {
    hook.end();
}

/// the steps begun so far, the serial of D3DRAWPREV.stamp
export fn d3draw_Step() callconv(.c) c_uint {
    return hook.step;
}

/// before a write of the object's place (pos), offset or angles (rot), or of its scene
export fn d3draw_Capture(
    prev: *drawprev.Prev,
    pos: *const [3]f32,
    offset: *const [3]f32,
    rot: *const [3]f32,
    scene: ?*anyopaque,
) callconv(.c) void {
    hook.capture(prev, .{ .pos = pos, .offset = offset, .rot = rot, .scene = scene });
}

/// the object is placed at once (created, shown)
export fn d3draw_Snap(prev: *drawprev.Prev) callconv(.c) void {
    hook.snap(prev);
}
