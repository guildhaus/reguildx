//! include/animclock.h: a shared body's animation clock (world/anim_clock.zig) for ch.c, which steps it in the
//! engine's step of the body's model; the root motion it asks for is ch.c's, on the engine's object.

const world = @import("world");
const anim_clock = world.anim_clock;
const AnimClock = world.body.AnimClock;
const Vector = anim_clock.Vector;

extern fn ch_ClockRootMotion(ctx: ?*anyopaque, c: *AnimClock, from: c_int, to: c_int) callconv(.c) void;
extern fn ch_ClockRootPosAt(
    ctx: ?*anyopaque,
    c: *const AnimClock,
    frame: c_int,
    sub: c_int,
    out: *Vector,
) callconv(.c) void;
extern fn ch_ClockMotionTo(ctx: ?*anyopaque, c: *AnimClock, sub: c_int, frame: c_int) callconv(.c) void;

/// the animation's frames as the engine's data holds them
const Shape = struct {
    counts: [*]const u8,
    stride: isize,
    first: i32,
    last: i32,
    nframes: i32,
    relative: bool,

    /// a frame's ticks: the engine reads a frame out of the range where the data's does (a last of -1) alike
    pub fn count(s: Shape, i: i32) i32 {
        const at = @intFromPtr(s.counts) +% @as(usize, @bitCast(@as(isize, i) *% s.stride));
        return @as(*const i32, @ptrFromInt(at)).*;
    }
};

const Motion = struct {
    ctx: ?*anyopaque,

    pub fn rootMotion(m: Motion, c: *AnimClock, from: i32, to: i32) void {
        ch_ClockRootMotion(m.ctx, c, from, to);
    }
    pub fn rootPosAt(m: Motion, c: *const AnimClock, frame: i32, sub: i32) Vector {
        var out: Vector = undefined;
        ch_ClockRootPosAt(m.ctx, c, frame, sub, &out);
        return out;
    }
    pub fn motionTo(m: Motion, c: *AnimClock, sub: i32, frame: i32) void {
        ch_ClockMotionTo(m.ctx, c, sub, frame);
    }
};

export fn anim_StepClock(
    c: *AnimClock,
    counts: [*]const u8,
    stride: c_int,
    first: c_int,
    last: c_int,
    nframes: c_int,
    relative: c_int,
    now: c_uint,
    dt: c_uint,
    end_frame: *c_int,
    ctx: ?*anyopaque,
) callconv(.c) c_int {
    const shape: Shape = .{
        .counts = counts,
        .stride = stride,
        .first = first,
        .last = last,
        .nframes = nframes,
        .relative = relative != 0,
    };
    return @backingInt(anim_clock.step(c, shape, now, dt, end_frame, Motion{ .ctx = ctx }));
}
