//! include/animclock.h: a shared body's animation clock (world/anim_clock.zig) for ch.c, which steps it in the
//! engine's step of the body's model; the root motion it asks for moves the body, and ch.c's engine object follows.

const world = @import("world");
const anim_clock = world.anim_clock;
const AnimClock = world.body.AnimClock;
const Body = world.body.Body;
const Vector = anim_clock.Vector;

extern fn ch_TurnEndTangents(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_TurnTangents(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_BodyMoved(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_BodyTurned(ctx: ?*anyopaque) callconv(.c) void;
extern fn d3_MatFromAngles(v: *const Vector, m: *[16]f32) callconv(.c) void;

/// a table of the engine's frames, a field's value at each stride bytes
fn at(comptime T: type, base: [*]const u8, stride: isize, i: i32) T {
    const a = @intFromPtr(base) +% @as(usize, @bitCast(@as(isize, i) *% stride));
    return @as(*const T, @ptrFromInt(a)).*;
}

/// the frames' root places and angles as the engine's data holds them
const Frames = struct {
    moves: [*]const u8,
    turns: [*]const u8,
    stride: isize,

    pub fn move(f: Frames, i: i32) Vector {
        return at(Vector, f.moves, f.stride, i);
    }
    pub fn turn(f: Frames, i: i32) Vector {
        return at(Vector, f.turns, f.stride, i);
    }
};

/// the animation's frames as the engine's data holds them
const Shape = struct {
    counts: [*]const u8,
    frames: Frames,
    first: i32,
    last: i32,
    nframes: i32,
    relative: bool,

    /// a frame's ticks: the engine reads a frame out of the range where the data's does (a last of -1) alike
    pub fn count(s: Shape, i: i32) i32 {
        return at(i32, s.counts, s.frames.stride, i);
    }
    pub fn move(s: Shape, i: i32) Vector {
        return s.frames.move(i);
    }
    pub fn turn(s: Shape, i: i32) Vector {
        return s.frames.turn(i);
    }
};

/// the body's place, which its engine object follows (ch.c, by ctx)
const Place = struct {
    pos: *Vector,
    rot: *Vector,
    ctx: ?*anyopaque,

    /// the engine's builder, whose rounding the object's matrix has
    pub fn matrix(p: Place) anim_clock.Matrix {
        var m: [16]f32 = undefined;
        d3_MatFromAngles(p.rot, &m);
        return .{ .{ m[0], m[1], m[2] }, .{ m[4], m[5], m[6] }, .{ m[8], m[9], m[10] } };
    }
    pub fn moved(p: Place) void {
        ch_BodyMoved(p.ctx);
    }
    pub fn turned(p: Place) void {
        ch_BodyTurned(p.ctx);
    }
};

fn place(b: *Body, ctx: ?*anyopaque) Place {
    return .{ .pos = &b.pos, .rot = &b.rot, .ctx = ctx };
}

export fn anim_StepClock(
    b: *Body,
    c: *AnimClock,
    counts: [*]const u8,
    moves: [*]const u8,
    turns: [*]const u8,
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
        .frames = .{ .moves = moves, .turns = turns, .stride = stride },
        .first = first,
        .last = last,
        .nframes = nframes,
        .relative = relative != 0,
    };
    return @backingInt(anim_clock.step(c, shape, now, dt, end_frame, anim_clock.onto(place(b, ctx), shape)));
}

export fn anim_RootMotion(
    b: *Body,
    moves: [*]const u8,
    turns: [*]const u8,
    stride: c_int,
    flags: c_uint,
    from: c_int,
    to: c_int,
    ctx: ?*anyopaque,
) callconv(.c) void {
    const frames: Frames = .{ .moves = moves, .turns = turns, .stride = stride };
    anim_clock.rootMotion(place(b, ctx), frames, flags, from, to);
}

/// a path's keys as the engine's path holds them
const Keys = struct {
    times: [*]const u8,
    stride: isize,
    n: i32,
    ctx: ?*anyopaque,

    pub fn count(k: Keys) i32 {
        return k.n;
    }
    pub fn time(k: Keys, i: i32) i32 {
        return at(i32, k.times, k.stride, i);
    }
    pub fn endTangents(k: Keys) void {
        ch_TurnEndTangents(k.ctx);
    }
    pub fn tangents(k: Keys) void {
        ch_TurnTangents(k.ctx);
    }
};

export fn anim_StepTurn(
    t: *world.body.TurnClock,
    times: [*]const u8,
    stride: c_int,
    nkeys: c_int,
    dt: f32,
    ctx: ?*anyopaque,
) callconv(.c) c_int {
    const keys: Keys = .{ .times = times, .stride = stride, .n = nkeys, .ctx = ctx };
    return @backingInt(anim_clock.stepTurn(t, keys, dt));
}
