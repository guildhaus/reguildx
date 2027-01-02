//! A body's animation clock (body.zig AnimClock) stepped by one tick, as the engine steps a slot of a model
//! (d3_anim.c d3anim_Step): the weight's fade, the frames' walk with its loops, reversals and end, and the test that
//! stops a walk's animation at its place. The step calls motion's functions where the engine's step moves the
//! object's root:
//! - `rootMotion(c, from, to)`: the move from key frame from to to (a wrap or an end of an animation not relative);
//! - `rootPosAt(c, frame, sub) Vector`: the root's place at frame and sub;
//! - `motionTo(c, sub, frame)`: a relative animation's move from c's last place to frame and sub, which it sets as
//!   the last place.
//!
//! shape is the animation's data: `first`, `last` and `nframes` (i32), `relative` (bool) and `count(i32) i32`, a
//! frame's ticks; for the root motion also `move(i32) Vector` and `turn(i32) Vector`, a frame's root place and angles.
//!
//! The root motion (`onto`, `rootMotion`, `rootPosAt`, `motionTo`) moves a body's place as the engine moves an
//! object's, in its float order. place is the body's: `pos` and `rot` (*Vector), `matrix() Matrix`, the rotation of
//! its angles as the engine builds it, and `moved()` and `turned()`, which the engine's object follows to draw it.
//!
//! stepTurn steps a turn's path clock (body.zig TurnClock) as the engine steps an object's path (d3anim_StepPath),
//! after the engine placed the object by the clock. keys is the path's data: `count() i32`, its keys, and `time(i32)
//! i32`, a key's ticks; `endTangents()` and `tangents()` smooth the last and the first key's tangents, which the
//! path's keys hold.

const std = @import("std");
const body = @import("body.zig");
pub const Vector = @import("vector.zig").Vector;

const AnimClock = body.AnimClock;

/// what a step leaves the animation at
pub const Outcome = enum(c_int) {
    playing = 0,
    /// at its end: the engine moves the root to the end frame (end_frame) and frees the slot
    released = 1,
    /// at its end, kept in its slot with its finished bit
    held = 2,
};

fn byte(word: u32, comptime k: u5) u8 {
    return @truncate(word >> (8 * k));
}

fn setByte(word: *u32, comptime k: u5, v: u8) void {
    word.* = (word.* & ~(@as(u32, 0xff) << (8 * k))) | (@as(u32, v) << (8 * k));
}

/// the loop bits of the flags' second byte
const reverse = 2;
const ping_pong = 1;
const hold = 8;
const once = 0x10;
const finished = 0x20;
/// the play bits of the third word's first byte
const plays = 2;
const stop_at_place = 4;
const stopped = 8;
const started = 0x10;

/// the frame after frame (the engine's d3anim_NextFrame), a to b the animation's range, c its frames
pub fn nextFrame(flags: u32, frame: i32, a: i32, b: i32, c: i32) i32 {
    const f = byte(flags, 1);
    if (f & reverse != 0) {
        if (frame > a) return frame -% 1;
        return a +% 1;
    }
    if (frame >= b) {
        if (f & once != 0) {
            if (frame +% 1 <= c -% 1) return frame +% 1;
            return c -% 1;
        }
        if (f & ping_pong != 0) return frame -% 1;
        return a;
    }
    return frame +% 1;
}

/// one loop done: the count in the flags' first byte down, and at the last loop the animation plays once
fn loopDone(c: anytype) void {
    const loops = byte(c.flags, 0);
    if (loops > 0) {
        setByte(&c.flags, 0, loops - 1);
        if (loops - 1 == 1) setByte(&c.flags, 1, byte(c.flags, 1) | once);
    }
}

/// c's frames at the start of its animation, by the flags it starts with (the engine's d3anim_StartAnimAt)
pub fn start(c: *AnimClock, shape: anytype) void {
    c.last_sub = 0;
    c.last_frame = if (shape.relative) 0 else shape.first;
    if (byte(c.flags, 1) & reverse != 0) {
        c.frame = shape.nframes -% 1;
        c.sub_frame = shape.count(c.frame) -% 1;
        c.next_frame = nextFrame(c.flags, c.frame, shape.first, shape.last, shape.nframes);
    } else {
        c.sub_frame = 0;
        c.frame = 0;
        c.next_frame = 1;
    }
}

/// Steps c by dt ticks at the engine's time now (ms, the fades' clock). end_frame is the key frame an ended
/// animation's root goes to: the engine's step keeps it from one slot of a model to the next, and an end that does not
/// set it leaves it as it was.
pub fn step(c: *AnimClock, shape: anytype, now: u32, dt: u32, end_frame: *i32, motion: anytype) Outcome {
    const last = shape.first;
    var limit: i32 = undefined;
    if (byte(c.flags, 1) & once != 0) {
        limit = shape.nframes -% 1;
        if (!shape.relative) c.last_frame = 0;
    } else limit = shape.last;
    const nframes = shape.nframes;
    setByte(&c.flags, 1, byte(c.flags, 1) & ~@as(u8, finished));
    var done = false;
    if (c.fade_start != c.fade_end) {
        if (@as(u32, @bitCast(c.fade_end)) <= now) {
            c.fade_end = 0;
            c.fade_start = 0;
            c.weight = c.fade_to;
            if (c.weight == 0.0) done = true;
        } else {
            const since: f32 = @floatFromInt(now -% @as(u32, @bitCast(c.fade_start)));
            const span: f32 = @floatFromInt(@as(u32, @bitCast(c.fade_end -% c.fade_start)));
            c.weight = since / span * (c.fade_to - c.fade_from) + c.fade_from;
        }
    }
    const playing: f32 = @floatFromInt((byte(c.play_flags, 0) >> 1) & 1);
    const acc = playing * c.speed * @as(f32, @floatFromInt(dt)) + c.frame_time;
    const ticks: i32 = @intFromFloat(acc);
    if (byte(c.flags, 1) & reverse != 0)
        c.sub_frame -%= ticks
    else
        c.sub_frame +%= ticks;
    c.frame_time = acc - @as(f32, @floatFromInt(ticks));
    while (true) {
        if (byte(c.flags, 1) & reverse != 0) {
            const n = c.sub_frame;
            if (n < 0) {
                if (c.next_frame <= last) {
                    if (byte(c.flags, 1) & ping_pong != 0) {
                        setByte(&c.flags, 1, byte(c.flags, 1) & ~@as(u8, reverse));
                        setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                        c.sub_frame = -%n;
                        c.frame = last;
                        c.next_frame = nextFrame(c.flags, last, last, limit, nframes);
                        loopDone(c);
                    } else {
                        setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                        loopDone(c);
                        c.frame = limit;
                        c.sub_frame = shape.count(limit) +% n;
                        c.next_frame = nextFrame(c.flags, limit, last, limit, nframes);
                    }
                } else {
                    c.frame -%= 1;
                    c.next_frame = nextFrame(c.flags, c.frame, last, limit, nframes);
                    c.sub_frame = shape.count(c.next_frame) +% n;
                }
            }
        } else if (c.sub_frame >= shape.count(c.frame)) {
            if (c.frame +% 1 >= limit) {
                if (byte(c.flags, 1) & once != 0) {
                    done = true;
                    end_frame.* = limit;
                    c.sub_frame = shape.count(c.frame) -% 1;
                } else if (byte(c.flags, 1) & ping_pong != 0) {
                    setByte(&c.flags, 1, byte(c.flags, 1) | reverse);
                    const play: i32 = (byte(c.play_flags, 0) >> 1) & 1;
                    c.sub_frame = shape.count(c.frame) -% play -% 1;
                    c.frame = c.next_frame;
                    loopDone(c);
                } else {
                    setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                    loopDone(c);
                    c.sub_frame -%= shape.count(c.frame);
                    c.frame = last;
                    if (!shape.relative) motion.rootMotion(c, c.last_frame, limit);
                }
            } else {
                c.sub_frame -%= shape.count(c.frame);
                c.frame +%= 1;
            }
            c.next_frame = nextFrame(c.flags, c.frame, last, limit, nframes);
        }
        if (byte(c.play_flags, 0) & stop_at_place != 0) {
            const n = shape.count(c.frame);
            var half = @divTrunc(n, 2);
            if (c.sub_frame >= 0 and c.sub_frame < n) half = c.sub_frame;
            const at: Vector = motion.rootPosAt(c, c.frame, half);
            if (@abs(at.x - c.stop_pos.x) < c.stop_radius and @abs(at.z - c.stop_pos.z) < c.stop_radius) {
                c.sub_frame = half;
                setByte(&c.play_flags, 0, byte(c.play_flags, 0) | stopped);
                done = true;
            }
        }
        if (done) break;
        if (c.sub_frame < 0) continue;
        const rev = byte(c.flags, 1) & reverse != 0;
        if (c.sub_frame >= shape.count(c.frame) and !rev) continue;
        if (c.sub_frame >= shape.count(c.next_frame) and rev) continue;
        break;
    }
    if (shape.relative) motion.motionTo(c, c.sub_frame, c.frame);
    if (!done) return .playing;
    setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, plays));
    if (byte(c.flags, 1) & hold == 0) return .released;
    setByte(&c.flags, 1, byte(c.flags, 1) | finished);
    return .held;
}

/// A rotation's rows, the engine's object matrix without its translation: a place moves by v * m.
pub const Matrix = [3][3]f32;

fn rotate(d: Vector, m: Matrix) Vector {
    return .{
        .x = d.x * m[0][0] + d.y * m[1][0] + d.z * m[2][0],
        .y = d.x * m[0][1] + d.y * m[1][1] + d.z * m[2][1],
        .z = d.x * m[0][2] + d.y * m[1][2] + d.z * m[2][2],
    };
}

fn minus(a: Vector, b: Vector) Vector {
    return .{ .x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z };
}

/// the root's move of shape's frame to the next
fn frameMove(shape: anytype, i: i32) Vector {
    return minus(shape.move(i +% 1), shape.move(i));
}

/// the root flags' move and turn bits
const moves = 1;
const turns = 2;

/// The move from key frame from to to, onto place: the frames' root move by place's angles, then their turn.
pub fn rootMotion(place: anytype, shape: anytype, flags: u32, from: i32, to: i32) void {
    if (flags & moves != 0) {
        var v = rotate(minus(shape.move(to), shape.move(from)), place.matrix());
        v.x += place.pos.x;
        v.y += place.pos.y;
        v.z += place.pos.z;
        place.pos.* = v;
        place.moved();
    }
    if (flags & turns != 0) {
        var d = minus(shape.turn(to), shape.turn(from));
        d.x += place.rot.x;
        d.y += place.rot.y;
        d.z += place.rot.z;
        place.rot.* = d;
        place.turned();
    }
}

/// the frames' root move of a relative animation from key's sub0 to frame's sub
fn relativeMove(shape: anytype, key: i32, sub0: i32, n0: i32, frame: i32, sub: i32, n1: i32) Vector {
    var sum: Vector = .{ .x = 0, .y = 0, .z = 0 };
    if (key < frame) {
        const f = 1.0 - @as(f32, @floatFromInt(sub0)) / @as(f32, @floatFromInt(n0));
        const d = frameMove(shape, key);
        sum = .{ .x = d.x * f, .y = d.y * f, .z = d.z * f };
    }
    var i = key +% 1;
    while (i < frame) : (i +%= 1) {
        const d = frameMove(shape, i);
        sum.x += d.x;
        sum.y += d.y;
        sum.z += d.z;
    }
    const part: i32 = if (key == frame) sub -% sub0 else sub;
    const f = @as(f32, @floatFromInt(part)) / @as(f32, @floatFromInt(n1));
    var d = frameMove(shape, frame);
    d.x *= f;
    d.y *= f;
    d.z *= f;
    sum.x += d.x;
    sum.y += d.y;
    sum.z += d.z;
    return sum;
}

/// The root's place at frame and sub: a relative animation's from c's last place, another's between c's frame and
/// the next at c's sub-frame (a body's model has no offset to add).
pub fn rootPosAt(place: anytype, shape: anytype, c: *const AnimClock, frame: i32, sub: i32) Vector {
    if (shape.relative) {
        const n1 = shape.count(frame);
        const key = c.last_frame;
        const sub0 = c.last_sub;
        const n0 = shape.count(key);
        if (sub == sub0 and key == frame) return place.pos.*;
        const d = rotate(relativeMove(shape, key, sub0, n0, frame, sub, n1), place.matrix());
        return .{ .x = d.x + place.pos.x, .y = d.y + place.pos.y, .z = d.z + place.pos.z };
    }
    var d = shape.move(c.frame);
    const span = minus(shape.move(c.next_frame), d);
    const t = @as(f32, @floatFromInt(c.sub_frame)) / @as(f32, @floatFromInt(shape.count(c.frame)));
    d = .{ .x = span.x * t + d.x, .y = span.y * t + d.y, .z = span.z * t + d.z };
    const v = rotate(d, place.matrix());
    return .{ .x = v.x + place.pos.x, .y = v.y + place.pos.y, .z = v.z + place.pos.z };
}

/// A relative animation's move from c's last place to frame and sub, onto place; c's last place is then there.
pub fn motionTo(place: anytype, shape: anytype, c: *AnimClock, sub: i32, frame: i32) void {
    const key = c.last_frame;
    const n1 = shape.count(frame);
    const sub0 = c.last_sub;
    const n0 = shape.count(key);
    if (sub == sub0 and frame == key) return;
    if (c.root_flags & moves != 0) {
        var d = rotate(relativeMove(shape, key, sub0, n0, frame, sub, n1), place.matrix());
        d.x += place.pos.x;
        d.y += place.pos.y;
        d.z += place.pos.z;
        place.pos.* = d;
        place.moved();
    }
    c.last_frame = frame;
    c.last_sub = sub;
}

/// step's motion onto place, with shape's frames
pub fn onto(place: anytype, shape: anytype) Onto(@TypeOf(place), @TypeOf(shape)) {
    return .{ .place = place, .shape = shape };
}

pub fn Onto(comptime Place: type, comptime Shape: type) type {
    return struct {
        place: Place,
        shape: Shape,

        pub fn rootMotion(o: @This(), c: *AnimClock, from: i32, to: i32) void {
            anim_root.rootMotion(o.place, o.shape, c.root_flags, from, to);
        }
        pub fn rootPosAt(o: @This(), c: *const AnimClock, frame: i32, sub: i32) Vector {
            return anim_root.rootPosAt(o.place, o.shape, c, frame, sub);
        }
        pub fn motionTo(o: @This(), c: *AnimClock, sub: i32, frame: i32) void {
            anim_root.motionTo(o.place, o.shape, c, sub, frame);
        }
    };
}

const anim_root = @This();

/// the tangent bits of a path: its keys are a spline, and the end's tangents are flattened once
const spline = 4;
const ends_flat = 0x20;

/// Steps a turn's path clock c by dt ticks (the engine's float of them).
pub fn stepTurn(c: *body.TurnClock, keys: anytype, dt: f32) Outcome {
    const nframes = keys.count();
    setByte(&c.flags, 1, byte(c.flags, 1) & ~@as(u8, finished));
    var f1 = byte(c.flags, 1);
    var done = false;
    if (f1 & spline != 0 and f1 & once != 0 and f1 & ping_pong == 0 and byte(c.play_flags, 0) & ends_flat == 0 and
        c.key < nframes -% 1)
    {
        setByte(&c.play_flags, 0, byte(c.play_flags, 0) | ends_flat);
        keys.endTangents();
    }
    const playing: f32 = @floatFromInt((byte(c.play_flags, 0) >> 1) & 1);
    const acc = playing * c.speed * dt + c.frame_time;
    const ticks: i32 = @intFromFloat(acc);
    if (byte(c.flags, 1) & reverse != 0)
        c.time -%= ticks
    else
        c.time +%= ticks;
    c.frame_time = acc - @as(f32, @floatFromInt(ticks));
    while (true) {
        f1 = byte(c.flags, 1);
        var stepped = false;
        if (f1 & reverse != 0) {
            if (c.time < 0) {
                const nk = c.next;
                if (nk <= 0) {
                    if (f1 & once != 0) {
                        c.key = 0;
                        c.time = 0;
                        done = true;
                    } else if (f1 & ping_pong != 0) {
                        c.time = -%c.time;
                        c.key = 0;
                        setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                        setByte(&c.flags, 1, f1 & ~@as(u8, reverse));
                        loopDone(c);
                    } else {
                        c.key = nframes -% 1;
                        c.time = keys.time(c.key) +% c.time;
                        setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                        loopDone(c);
                    }
                } else if (c.key -% 1 == 0 and f1 & once != 0) {
                    done = true;
                    c.key = 0;
                    c.time = 0;
                } else {
                    setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                    c.time = keys.time(nk) +% c.time;
                    c.key -%= 1;
                }
                stepped = true;
            }
        } else if (c.time >= keys.time(c.key)) {
            const at_end = c.key +% 1 >= nframes -% 1;
            if (at_end and f1 & ping_pong != 0) {
                bounce(c, keys);
            } else if (c.key < nframes -% 1 and !(at_end and f1 & once != 0 and f1 & ping_pong == 0)) {
                if (byte(c.play_flags, 0) & started != 0 and f1 & (once | ping_pong) == 0 and f1 & spline != 0) {
                    keys.tangents();
                    setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, started));
                }
                c.time -%= keys.time(c.key);
                c.key +%= 1;
            } else if (f1 & once != 0) {
                if (f1 & ping_pong != 0) {
                    bounce(c, keys);
                } else {
                    done = true;
                    c.key = keys.count() -% 1;
                    c.time = keys.time(c.key) -% 1;
                }
            } else if (f1 & ping_pong != 0) {
                bounce(c, keys);
            } else {
                c.time -%= keys.time(c.key);
                c.key = 0;
                loopDone(c);
            }
            stepped = true;
        }
        if (stepped) {
            c.next = nextFrame(c.flags, c.key, 0, nframes -% 1, nframes);
            if (done) {
                if (byte(c.flags, 1) & hold == 0) return .released;
                setByte(&c.play_flags, 0, byte(c.play_flags, 0) & ~@as(u8, plays));
                setByte(&c.flags, 1, byte(c.flags, 1) | finished);
                return .held;
            }
        }
        const rev = byte(c.flags, 1) & reverse != 0;
        if (c.time >= 0 and !(c.time >= keys.time(c.key) and !rev) and !(c.time >= keys.time(c.next) and rev))
            return .playing;
    }
}

/// a ping-pong path at its end turns back
fn bounce(c: *body.TurnClock, keys: anytype) void {
    setByte(&c.flags, 1, byte(c.flags, 1) | reverse);
    const play: i32 = (byte(c.play_flags, 0) >> 1) & 1;
    c.time = keys.time(c.key) -% play -% 1;
    c.key = c.next;
}

const TestShape = struct {
    first: i32 = 0,
    last: i32,
    nframes: i32,
    relative: bool = false,
    counts: []const i32,

    fn count(s: TestShape, i: i32) i32 {
        return s.counts[@intCast(i)];
    }
};

/// the root motion a test's step asks for
const TestMotion = struct {
    moves: [4][2]i32 = undefined,
    n_moves: usize = 0,
    to: u32 = 0,
    place: Vector = .{ .x = 0, .y = 0, .z = 0 },

    fn rootMotion(m: *TestMotion, _: *AnimClock, from: i32, to: i32) void {
        m.moves[m.n_moves] = .{ from, to };
        m.n_moves += 1;
    }
    fn rootPosAt(m: *TestMotion, _: *const AnimClock, frame: i32, sub: i32) Vector {
        return .{ .x = m.place.x + @as(f32, @floatFromInt(frame * 10 + sub)), .y = 0, .z = m.place.z };
    }
    fn motionTo(m: *TestMotion, c: *AnimClock, sub: i32, frame: i32) void {
        m.to += 1;
        c.last_frame = frame;
        c.last_sub = sub;
    }
};

fn testClock(flags: u32) AnimClock {
    var c = std.mem.zeroes(AnimClock);
    c.next_frame = 1;
    c.speed = 1;
    c.weight = 1;
    c.fade_from = 1;
    c.fade_to = 1;
    c.flags = flags;
    c.play_flags = plays | started;
    return c;
}

test "a start: forward at the first frame, reversed at the last, the root from the range's first or none" {
    const shape: TestShape = .{ .first = 1, .last = 2, .nframes = 4, .counts = &.{ 3, 3, 3, 6 } };
    var c = testClock(0);
    c.frame = 5;
    start(&c, shape);
    try std.testing.expectEqual(@as(i32, 0), c.frame);
    try std.testing.expectEqual(@as(i32, 1), c.next_frame);
    try std.testing.expectEqual(@as(i32, 1), c.last_frame);
    var r = testClock(@as(u32, reverse) << 8);
    start(&r, TestShape{ .first = 1, .last = 2, .nframes = 4, .relative = true, .counts = shape.counts });
    try std.testing.expectEqual(@as(i32, 3), r.frame);
    try std.testing.expectEqual(@as(i32, 5), r.sub_frame);
    try std.testing.expectEqual(@as(i32, 2), r.next_frame);
    try std.testing.expectEqual(@as(i32, 0), r.last_frame);
}

test "a step moves the sub-frame by the speed and keeps the fraction" {
    const shape: TestShape = .{ .last = 3, .nframes = 4, .counts = &.{ 3, 3, 3, 3 } };
    var c = testClock(0);
    c.speed = 0.75;
    var m: TestMotion = .{};
    var end: i32 = 0;
    try std.testing.expectEqual(Outcome.playing, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 0), c.sub_frame);
    try std.testing.expectEqual(@as(f32, 0.75), c.frame_time);
    _ = step(&c, shape, 0, 1, &end, &m);
    try std.testing.expectEqual(@as(i32, 1), c.sub_frame);
    try std.testing.expectEqual(@as(f32, 0.5), c.frame_time);
}

test "a looping animation wraps to its first frame with the root's move, counting its loops down" {
    const shape: TestShape = .{ .last = 2, .nframes = 3, .counts = &.{ 1, 1, 1 } };
    var c = testClock(3);
    c.frame = 1;
    c.next_frame = 2;
    c.last_frame = 0;
    var m: TestMotion = .{};
    var end: i32 = 0;
    try std.testing.expectEqual(Outcome.playing, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 0), c.frame);
    try std.testing.expectEqual(@as(i32, 1), c.next_frame);
    try std.testing.expectEqual(@as(usize, 1), m.n_moves);
    try std.testing.expectEqual([2]i32{ 0, 2 }, m.moves[0]);
    try std.testing.expectEqual(@as(u8, 2), byte(c.flags, 0));
    try std.testing.expectEqual(@as(u8, 0), byte(c.play_flags, 0) & started);
}

test "the loop before the last plays once, and its end releases the slot at the last frame" {
    const shape: TestShape = .{ .last = 2, .nframes = 3, .counts = &.{ 1, 1, 1 } };
    var c = testClock(2);
    c.frame = 1;
    c.next_frame = 2;
    var m: TestMotion = .{};
    var end: i32 = 0;
    _ = step(&c, shape, 0, 1, &end, &m);
    try std.testing.expect(byte(c.flags, 1) & once != 0);
    try std.testing.expectEqual(Outcome.playing, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 1), c.frame);
    try std.testing.expectEqual(Outcome.released, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 2), end);
    try std.testing.expectEqual(@as(i32, 0), c.sub_frame);
    try std.testing.expectEqual(@as(u8, 0), byte(c.play_flags, 0) & plays);
}

test "a held animation keeps its slot with its finished bit" {
    const shape: TestShape = .{ .last = 1, .nframes = 2, .counts = &.{ 1, 1 } };
    var c = testClock(@as(u32, once | hold) << 8);
    var m: TestMotion = .{};
    var end: i32 = 7;
    try std.testing.expectEqual(Outcome.held, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 1), end);
    try std.testing.expect(byte(c.flags, 1) & finished != 0);
}

test "a ping-pong animation turns at its end and walks back" {
    const shape: TestShape = .{ .last = 2, .nframes = 3, .counts = &.{ 2, 2, 2 } };
    var c = testClock(@as(u32, ping_pong) << 8);
    c.frame = 1;
    c.next_frame = 2;
    c.sub_frame = 1;
    var m: TestMotion = .{};
    var end: i32 = 0;
    _ = step(&c, shape, 0, 1, &end, &m);
    try std.testing.expect(byte(c.flags, 1) & reverse != 0);
    try std.testing.expectEqual(@as(i32, 2), c.frame);
    try std.testing.expectEqual(@as(i32, 0), c.sub_frame);
    try std.testing.expectEqual(@as(i32, 1), c.next_frame);
    _ = step(&c, shape, 0, 1, &end, &m);
    try std.testing.expectEqual(@as(i32, 1), c.frame);
    try std.testing.expectEqual(@as(i32, 1), c.sub_frame);
    try std.testing.expectEqual(@as(i32, 0), c.next_frame);
}

test "a fade moves the weight by the time and ends the animation when it fades to nothing" {
    const shape: TestShape = .{ .last = 3, .nframes = 4, .counts = &.{ 5, 5, 5, 5 } };
    var c = testClock(0);
    c.speed = 0;
    c.fade_start = 100;
    c.fade_end = 200;
    c.fade_from = 1;
    c.fade_to = 0;
    var m: TestMotion = .{};
    var end: i32 = 0;
    try std.testing.expectEqual(Outcome.playing, step(&c, shape, 150, 1, &end, &m));
    try std.testing.expectEqual(@as(f32, 0.5), c.weight);
    try std.testing.expectEqual(Outcome.released, step(&c, shape, 200, 1, &end, &m));
    try std.testing.expectEqual(@as(f32, 0), c.weight);
    try std.testing.expectEqual(c.fade_start, c.fade_end);
    try std.testing.expectEqual(@as(i32, 0), end);
}

test "a walk's animation stops where its root reaches the stop place" {
    const shape: TestShape = .{ .last = 3, .nframes = 4, .counts = &.{ 4, 4, 4, 4 } };
    var c = testClock(0);
    c.play_flags |= stop_at_place;
    c.frame = 1;
    c.next_frame = 2;
    c.stop_pos = .{ .x = 12, .y = 0, .z = 0 };
    c.stop_radius = 0.5;
    var m: TestMotion = .{};
    var end: i32 = 0;
    try std.testing.expectEqual(Outcome.playing, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(Outcome.released, step(&c, shape, 0, 1, &end, &m));
    try std.testing.expectEqual(@as(i32, 2), c.sub_frame);
    try std.testing.expect(byte(c.play_flags, 0) & stopped != 0);
}

test "a relative animation moves its root to each step's place" {
    const shape: TestShape = .{ .last = 3, .nframes = 4, .relative = true, .counts = &.{ 2, 2, 2, 2 } };
    var c = testClock(0);
    c.flags |= @as(u32, once) << 8;
    c.last_frame = 5;
    var m: TestMotion = .{};
    var end: i32 = 0;
    _ = step(&c, shape, 0, 1, &end, &m);
    try std.testing.expectEqual(@as(u32, 1), m.to);
    try std.testing.expectEqual(@as(i32, 0), c.last_frame);
    try std.testing.expectEqual(@as(i32, 1), c.last_sub);
}

/// frames whose root moves along x by 2 a frame and turns by 0.5 a frame
const TestFrames = struct {
    relative: bool = true,
    counts: []const i32 = &.{ 4, 4, 4, 4 },

    fn count(f: TestFrames, i: i32) i32 {
        return f.counts[@intCast(i)];
    }
    fn move(_: TestFrames, i: i32) Vector {
        return .{ .x = 2 * @as(f32, @floatFromInt(i)), .y = 0, .z = 0 };
    }
    fn turn(_: TestFrames, i: i32) Vector {
        return .{ .x = 0, .y = 0.5 * @as(f32, @floatFromInt(i)), .z = 0 };
    }
};

/// a place turned a quarter round: its x is the world's z
const TestPlace = struct {
    pos: *Vector,
    rot: *Vector,
    moved_n: *u32,
    turned_n: *u32,

    fn matrix(_: TestPlace) Matrix {
        return .{ .{ 0, 0, 1 }, .{ 0, 1, 0 }, .{ -1, 0, 0 } };
    }
    fn moved(p: TestPlace) void {
        p.moved_n.* += 1;
    }
    fn turned(p: TestPlace) void {
        p.turned_n.* += 1;
    }
};

test "the root motion moves the place by the frames' move in its angles and turns it" {
    var pos: Vector = .{ .x = 10, .y = 0, .z = 20 };
    var rot: Vector = .{ .x = 0, .y = 1, .z = 0 };
    var moved: u32 = 0;
    var turned: u32 = 0;
    const place: TestPlace = .{ .pos = &pos, .rot = &rot, .moved_n = &moved, .turned_n = &turned };
    rootMotion(place, TestFrames{}, moves, 0, 2);
    try std.testing.expectEqual(Vector{ .x = 10, .y = 0, .z = 24 }, pos);
    try std.testing.expectEqual(@as(u32, 1), moved);
    try std.testing.expectEqual(@as(u32, 0), turned);
    rootMotion(place, TestFrames{}, moves | turns, 1, 2);
    try std.testing.expectEqual(Vector{ .x = 10, .y = 0, .z = 26 }, pos);
    try std.testing.expectEqual(@as(f32, 1.5), rot.y);
    try std.testing.expectEqual(@as(u32, 1), turned);
}

test "a relative animation's motion goes from its last place to the frame and sub-frame" {
    var pos: Vector = .{ .x = 0, .y = 0, .z = 0 };
    var rot: Vector = .{ .x = 0, .y = 0, .z = 0 };
    var moved: u32 = 0;
    var turned: u32 = 0;
    const place: TestPlace = .{ .pos = &pos, .rot = &rot, .moved_n = &moved, .turned_n = &turned };
    var c = testClock(0);
    c.root_flags = moves;
    c.last_frame = 0;
    c.last_sub = 2;
    try std.testing.expectEqual(Vector{ .x = 0, .y = 0, .z = 2 }, rootPosAt(place, TestFrames{}, &c, 1, 2));
    motionTo(place, TestFrames{}, &c, 2, 1);
    try std.testing.expectEqual(Vector{ .x = 0, .y = 0, .z = 2 }, pos);
    try std.testing.expectEqual(@as(i32, 1), c.last_frame);
    try std.testing.expectEqual(@as(i32, 2), c.last_sub);
    motionTo(place, TestFrames{}, &c, 2, 1);
    try std.testing.expectEqual(@as(u32, 1), moved);
    try std.testing.expectEqual(pos, rootPosAt(place, TestFrames{}, &c, 1, 2));
}

test "a relative animation's place later in the frame it was last at is the move from its last sub-frame" {
    var pos: Vector = .{ .x = 5, .y = 0, .z = 7 };
    var rot: Vector = .{ .x = 0, .y = 0, .z = 0 };
    var moved: u32 = 0;
    var turned: u32 = 0;
    const place: TestPlace = .{ .pos = &pos, .rot = &rot, .moved_n = &moved, .turned_n = &turned };
    var c = testClock(0);
    c.root_flags = moves;
    c.last_frame = 1;
    c.last_sub = 1;
    // a frame's move of 2 over its 4 ticks, 2 of them taken: 1, along the place's x, which is the world's z
    const at = rootPosAt(place, TestFrames{}, &c, 1, 3);
    try std.testing.expectEqual(Vector{ .x = 5, .y = 0, .z = 8 }, at);
    motionTo(place, TestFrames{}, &c, 3, 1);
    try std.testing.expectEqual(at, pos);
}

test "an animation's root place is between its frame and the next at its sub-frame" {
    var pos: Vector = .{ .x = 1, .y = 0, .z = 0 };
    var rot: Vector = .{ .x = 0, .y = 0, .z = 0 };
    var moved: u32 = 0;
    var turned: u32 = 0;
    const place: TestPlace = .{ .pos = &pos, .rot = &rot, .moved_n = &moved, .turned_n = &turned };
    var c = testClock(0);
    c.frame = 1;
    c.next_frame = 2;
    c.sub_frame = 1;
    const at = rootPosAt(place, TestFrames{ .relative = false }, &c, 0, 0);
    try std.testing.expectEqual(Vector{ .x = 1, .y = 0, .z = 2.5 }, at);
}

const TestKeys = struct {
    times: []const i32,
    ends: *u32,
    smooths: *u32,

    fn count(k: TestKeys) i32 {
        return @intCast(k.times.len);
    }
    fn time(k: TestKeys, i: i32) i32 {
        return k.times[@intCast(i)];
    }
    fn endTangents(k: TestKeys) void {
        k.ends.* += 1;
    }
    fn tangents(k: TestKeys) void {
        k.smooths.* += 1;
    }
};

fn testTurn(flags: u32) body.TurnClock {
    return .{ .key = 0, .next = 1, .time = 0, .frame_time = 0, .speed = 1, .flags = flags, .play_flags = plays };
}

test "a turn moves its time by the speed and walks its keys" {
    var ends: u32 = 0;
    var smooths: u32 = 0;
    const keys: TestKeys = .{ .times = &.{ 2, 2, 2, 2 }, .ends = &ends, .smooths = &smooths };
    var t = testTurn(0);
    t.speed = 1.5;
    try std.testing.expectEqual(Outcome.playing, stepTurn(&t, keys, 1));
    try std.testing.expectEqual(@as(i32, 1), t.time);
    try std.testing.expectEqual(@as(f32, 0.5), t.frame_time);
    _ = stepTurn(&t, keys, 1);
    try std.testing.expectEqual(@as(i32, 1), t.key);
    try std.testing.expectEqual(@as(i32, 1), t.time);
    try std.testing.expectEqual(@as(i32, 2), t.next);
}

test "a turn that plays once flattens its end and ends at its last key" {
    var ends: u32 = 0;
    var smooths: u32 = 0;
    const keys: TestKeys = .{ .times = &.{ 1, 1 }, .ends = &ends, .smooths = &smooths };
    var t = testTurn(@as(u32, spline | once) << 8);
    try std.testing.expectEqual(Outcome.released, stepTurn(&t, keys, 1));
    try std.testing.expectEqual(@as(u32, 1), ends);
    try std.testing.expectEqual(@as(i32, 1), t.key);
    try std.testing.expectEqual(@as(i32, 0), t.time);
    var held = testTurn(@as(u32, once | hold) << 8);
    try std.testing.expectEqual(Outcome.held, stepTurn(&held, keys, 1));
    try std.testing.expect(byte(held.flags, 1) & finished != 0);
    try std.testing.expectEqual(@as(u8, 0), byte(held.play_flags, 0) & plays);
}

test "a looping turn starts its keys again, smoothing the first key's tangents" {
    var ends: u32 = 0;
    var smooths: u32 = 0;
    const keys: TestKeys = .{ .times = &.{ 1, 1, 1 }, .ends = &ends, .smooths = &smooths };
    var t = testTurn(3 | @as(u32, spline) << 8);
    t.play_flags |= started;
    _ = stepTurn(&t, keys, 1);
    try std.testing.expectEqual(@as(u32, 1), smooths);
    try std.testing.expectEqual(@as(i32, 1), t.key);
    _ = stepTurn(&t, keys, 1);
    try std.testing.expectEqual(@as(i32, 2), t.key);
    _ = stepTurn(&t, keys, 1);
    try std.testing.expectEqual(@as(i32, 0), t.key);
    try std.testing.expectEqual(@as(i32, 1), t.next);
    try std.testing.expectEqual(@as(u8, 2), byte(t.flags, 0));
    try std.testing.expectEqual(@as(u32, 1), smooths);
}

test "a ping-pong turn turns back at its end" {
    var ends: u32 = 0;
    var smooths: u32 = 0;
    const keys: TestKeys = .{ .times = &.{ 2, 2, 2 }, .ends = &ends, .smooths = &smooths };
    var t = testTurn(@as(u32, ping_pong) << 8);
    t.key = 1;
    t.next = 2;
    t.time = 1;
    _ = stepTurn(&t, keys, 1);
    try std.testing.expect(byte(t.flags, 1) & reverse != 0);
    try std.testing.expectEqual(@as(i32, 2), t.key);
    try std.testing.expectEqual(@as(i32, 0), t.time);
    try std.testing.expectEqual(@as(i32, 1), t.next);
}
