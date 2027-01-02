//! include/animclock.h: a shared body's animation clock (world/anim_clock.zig) for ch.c, which steps it in the
//! engine's step of the body's model; the root motion it asks for moves the body, and ch.c's engine object follows.
//! A clock's animation has its shape from the motion table (world/motion.zig) by the body's anim set and the
//! animation's name, never from the engine's cache; a blend's is made of what the body's record keeps of it.

const std = @import("std");
const world = @import("world");
const anim_clock = world.anim_clock;
const motion = world.motion;
const AnimClock = world.body.AnimClock;
const Body = world.body.Body;
const Vector = anim_clock.Vector;

extern fn ch_TurnEndTangents(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_TurnTangents(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_BodyMoved(ctx: ?*anyopaque) callconv(.c) void;
extern fn ch_BodyTurned(ctx: ?*anyopaque) callconv(.c) void;
extern fn d3_MatFromAngles(v: *const Vector, m: *[16]f32) callconv(.c) void;
extern fn netsum_Trace(fmt: [*:0]const u8, ...) callconv(.c) void;

const VfsFile = opaque {};
extern var vfs_Root: ?*anyopaque;
extern fn vfs_Tfopen(name: [*:0]const u8, mode: [*:0]const u8, dir: ?*anyopaque) callconv(.c) ?*VfsFile;
extern fn vfs_fread(buf: [*]u8, size: c_int, n: c_int, f: *VfsFile) callconv(.c) c_uint;
extern fn vfs_fclose(f: *VfsFile) callconv(.c) c_int;

const gpa = std.heap.c_allocator;
var table: motion.Table = .{ .gpa = gpa };

/// the table's files, from the game's file system where the engine's loader reads them
const Files = struct {
    pub fn file(_: Files, set: []const u8, name: []const u8) !?[]u8 {
        var path_buf: [0x110]u8 = undefined;
        const path = std.mem.printSentinel(&path_buf, "animations/character/{s}/{s}.baf", .{ set, name }, 0) catch
            return null;
        const f = vfs_Tfopen(path, "rb", vfs_Root) orelse {
            netsum_Trace("motion: no file %s", path.ptr);
            return null;
        };
        defer _ = vfs_fclose(f);
        var bytes: std.ArrayList(u8) = .empty;
        errdefer bytes.deinit(gpa);
        while (true) {
            try bytes.ensureUnusedCapacity(gpa, 0x10000);
            const room = bytes.unusedCapacitySlice();
            const n = vfs_fread(room.ptr, 1, @intCast(room.len), f);
            if (n == 0) break;
            bytes.items.len += n;
        }
        return try bytes.toOwnedSlice(gpa);
    }
};

fn text(s: *const [0x40]c_char) []const u8 {
    const bytes: *const [0x40]u8 = @ptrCast(s);
    return std.mem.sliceTo(bytes, 0);
}

fn shapeOf(b: *const Body, name: []const u8) ?motion.Shape {
    return table.find(text(&b.anim_set), name, Files{}) catch null;
}

/// the shape of a clock's animation name, null the blend the record keeps, whose frames go in frames
fn clockShape(b: *const Body, name: ?[*:0]const u8, frames: *[2]motion.Frame) ?motion.Shape {
    if (name) |n| return shapeOf(b, std.mem.span(n));
    const blend = &b.anim.blend;
    const from = if (blend.from[0] != 0) shapeOf(b, text(&blend.from)) else null;
    const to = if (blend.to[0] != 0) shapeOf(b, text(&blend.to)) else null;
    return motion.blendShape(from, blend.from_frame, to, blend.to_frame, blend.length, frames);
}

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

export fn anim_StartClock(b: *Body, c: *AnimClock, name: [*:0]const u8, blend_length: c_int) callconv(.c) void {
    var frames: [2]motion.Frame = undefined;
    const shape = if (blend_length > 0)
        motion.blendShape(null, 0, null, 0, blend_length, &frames)
    else
        shapeOf(b, std.mem.span(name)) orelse return;
    anim_clock.start(c, shape);
}

export fn anim_StepClock(
    b: *Body,
    c: *AnimClock,
    name: ?[*:0]const u8,
    now: c_uint,
    dt: c_uint,
    end_frame: *c_int,
    ctx: ?*anyopaque,
) callconv(.c) c_int {
    var frames: [2]motion.Frame = undefined;
    const shape = clockShape(b, name, &frames) orelse return @backingInt(anim_clock.Outcome.released);
    return @backingInt(anim_clock.step(c, shape, now, dt, end_frame, anim_clock.onto(place(b, ctx), shape)));
}

export fn anim_EndClock(
    b: *Body,
    c: *const AnimClock,
    name: ?[*:0]const u8,
    end_frame: c_int,
    ctx: ?*anyopaque,
) callconv(.c) void {
    var frames: [2]motion.Frame = undefined;
    const shape = clockShape(b, name, &frames) orelse return;
    if (!shape.relative) anim_clock.rootMotion(place(b, ctx), shape, c.root_flags, c.last_frame, end_frame);
}

export fn anim_EndRoot(
    b: *Body,
    name: [*:0]const u8,
    root_flags: c_uint,
    frame: c_int,
    ctx: ?*anyopaque,
) callconv(.c) void {
    const shape = shapeOf(b, std.mem.span(name)) orelse return;
    if (shape.relative or root_flags & 3 == 0) return;
    anim_clock.rootMotion(place(b, ctx), shape, 3, 0, frame);
}

export fn anim_FirstFrame(b: *const Body, name: [*:0]const u8) callconv(.c) c_int {
    const shape = shapeOf(b, std.mem.span(name)) orelse return 0;
    return shape.first;
}

export fn anim_BlendLength(
    b: *const Body,
    from: [*:0]const u8,
    from_frame: c_int,
    next: [*:0]const u8,
) callconv(.c) c_int {
    const a = shapeOf(b, std.mem.span(from)) orelse return 0;
    const n = shapeOf(b, std.mem.span(next)) orelse return 0;
    const half = @divTrunc(n.time(n.first) -% a.time(from_frame) +% a.time(a.nframes -% 1), 2);
    return @intFromFloat(@as(f32, @floatFromInt(half)) + 0.5);
}

/// a table of the engine's frames, a field's value at each stride bytes
fn at(comptime T: type, base: [*]const u8, stride: isize, i: i32) T {
    const a = @intFromPtr(base) +% @as(usize, @bitCast(@as(isize, i) *% stride));
    return @as(*const T, @ptrFromInt(a)).*;
}

/// an animation as the engine's cache holds it (D3ANIMDATA)
const Cached = extern struct {
    times: [*]const u8,
    counts: [*]const u8,
    moves: [*]const u8,
    turns: [*]const u8,
    stride: c_int,
    first: c_int,
    last: c_int,
    nframes: c_int,
    relative: c_int,
};

fn bits(v: Vector) [3]u32 {
    return .{ @bitCast(v.x), @bitCast(v.y), @bitCast(v.z) };
}

var apart_msg: [300]u8 = undefined;

fn apart(name: []const u8, shape: ?motion.Shape, d: *const Cached) ?[*:0]const u8 {
    const s = shape orelse
        return (std.mem.printSentinel(&apart_msg, "{s}, none in the motion table", .{name}, 0) catch unreachable).ptr;
    if (s.nframes != d.nframes or s.first != d.first or s.last != d.last or s.relative != (d.relative != 0)) {
        const fmt = "{s}, frames {d}, {d} to {d}, relative {}; the table's {d}, {d} to {d}, {}";
        const args = .{ name, d.nframes, d.first, d.last, d.relative != 0, s.nframes, s.first, s.last, s.relative };
        return (std.mem.printSentinel(&apart_msg, fmt, args, 0) catch unreachable).ptr;
    }
    var i: i32 = 0;
    while (i < s.nframes) : (i += 1) {
        const f: motion.Frame = .{
            .time = at(i32, d.times, d.stride, i),
            .count = at(i32, d.counts, d.stride, i),
            .move = at(Vector, d.moves, d.stride, i),
            .turn = at(Vector, d.turns, d.stride, i),
        };
        const t = s.frame(i);
        if (f.time == t.time and f.count == t.count and std.mem.eql(u32, &bits(f.move), &bits(t.move)) and
            std.mem.eql(u32, &bits(f.turn), &bits(t.turn))) continue;
        const fmt = "{s}, frame {d}: time {d}, count {d}, move {any}, turn {any}; the table's {d}, {d}, {any}, {any}";
        const args = .{
            name,   i,       f.time,       f.count,      bits(f.move), bits(f.turn),
            t.time, t.count, bits(t.move), bits(t.turn),
        };
        return (std.mem.printSentinel(&apart_msg, fmt, args, 0) catch unreachable).ptr;
    }
    return null;
}

export fn anim_ShapeApart(b: *const Body, name: ?[*:0]const u8, d: *const Cached) callconv(.c) ?[*:0]const u8 {
    var frames: [2]motion.Frame = undefined;
    return apart(if (name) |n| std.mem.span(n) else "the blend", clockShape(b, name, &frames), d);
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
