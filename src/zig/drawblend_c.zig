//! include/d3.h's d3draw_Frame, d3draw_Frames and d3draw_Blend: the drawn transform between two ticks
//! (drawblend.zig) for the C half (tl/d3_engine.c d3_DrawObjectCB). One drawing at a time, the game thread's.

const drawblend = @import("drawblend.zig");
const drawprev_c = @import("drawprev_c.zig");

var alpha: f32 = 1;
var frames: u32 = 0;

export fn d3draw_Frame(a: f32) callconv(.c) void {
    alpha = a;
    frames +%= 1;
    if (frames == 0) frames = 1;
}

export fn d3draw_Frames() callconv(.c) c_uint {
    return frames;
}

export fn d3draw_Blend(
    nodes: [*]const drawblend.Node,
    n: c_int,
    world: *drawblend.Mat,
    point: *drawblend.Vec,
) callconv(.c) c_int {
    if (n <= 0) return 0;
    const out = drawblend.blend(nodes[0..@intCast(n)], .{ .step = drawprev_c.hook.step, .alpha = alpha }) orelse
        return 0;
    world.* = out.world;
    point.* = out.point;
    return 1;
}
