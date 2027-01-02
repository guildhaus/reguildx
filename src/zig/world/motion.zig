//! The motion table (Assets): the shape of every animation a shared body's clock plays (anim_clock.zig), read from
//! its file by one rule, whatever the engine's cache of the same name holds. The file of animation `name` of anim set
//! `set` is animations/character/<set>/<name>.baf; a walk (bewegung/gehen, bewegung/karren_ziehen) is relative to its
//! frames, any other is not. A shape is what the engine's loader makes of the file (d3_bganim.c
//! d3_LoadBinaryAnimStream): the range, each frame's ticks (3 per tick of the file), its root place and angles
//! relative to the first frame's. A blend's shape is made of the two animations it joins (`blendShape`).

const std = @import("std");
const Vector = @import("vector.zig").Vector;
const body = @import("body.zig");

pub const Frame = struct {
    /// the file's time of the frame
    time: i32,
    /// the ticks to the next frame
    count: i32,
    move: Vector,
    turn: Vector,
};

const zero: Vector = .{ .x = 0, .y = 0, .z = 0 };
/// where the engine read a frame past its data
const no_frame: Frame = .{ .time = 0, .count = 0, .move = zero, .turn = zero };

pub const Shape = struct {
    first: i32,
    last: i32,
    nframes: i32,
    relative: bool,
    frames: []const Frame,

    /// the engine read a frame out of the range from the memory beside its data; no frame stands in here
    pub fn frame(s: Shape, i: i32) Frame {
        if (i < 0 or i >= s.frames.len) return no_frame;
        return s.frames[@intCast(i)];
    }
    pub fn count(s: Shape, i: i32) i32 {
        return s.frame(i).count;
    }
    pub fn move(s: Shape, i: i32) Vector {
        return s.frame(i).move;
    }
    pub fn turn(s: Shape, i: i32) Vector {
        return s.frame(i).turn;
    }
    pub fn time(s: Shape, i: i32) i32 {
        return s.frame(i).time;
    }
};

/// the walks, whose root motion follows the frames as they play
const walks = [_][]const u8{ "bewegung/gehen", "bewegung/karren_ziehen" };

/// whether animation name of set is relative: a walk's name is "<walk>_<set>"
pub fn isRelative(set: []const u8, name: []const u8) bool {
    for (walks) |w| {
        if (name.len != w.len + 1 + set.len or name[w.len] != '_') continue;
        if (!std.ascii.eqlIgnoreCase(name[w.len + 1 ..], set)) continue;
        for (w, name[0..w.len]) |a, b| {
            const c = if (b == '\\') '/' else b;
            if (std.ascii.toLower(c) != a) break;
        } else return true;
    }
    return false;
}

/// The stream as the engine's reader takes it: a read past the end leaves its value as it was.
const Reader = struct {
    bytes: []const u8,
    pos: usize = 0,

    fn int(r: *Reader, v: *i32) void {
        if (r.bytes.len - r.pos < 4) {
            r.pos = r.bytes.len;
            return;
        }
        v.* = std.mem.readInt(i32, r.bytes[r.pos..][0..4], .little);
        r.pos += 4;
    }
    fn byte(r: *Reader, v: *i8) void {
        if (r.pos >= r.bytes.len) return;
        v.* = @bitCast(r.bytes[r.pos]);
        r.pos += 1;
    }
    fn vector(r: *Reader, v: *Vector) void {
        var w: [3]i32 = .{ @bitCast(v.x), @bitCast(v.y), @bitCast(v.z) };
        for (&w) |*x| r.int(x);
        v.* = .{ .x = @bitCast(w[0]), .y = @bitCast(w[1]), .z = @bitCast(w[2]) };
    }
    /// a chunk's tag: the end is 0x2b, an unknown one 0x27
    fn tag(r: *Reader) i32 {
        if (r.pos >= r.bytes.len) return 0x2b;
        const c: i8 = @bitCast(r.bytes[r.pos]);
        r.pos += 1;
        return if (c < 0 or c >= 0x3b) 0x27 else c;
    }
    fn skip(r: *Reader, n: i64) void {
        if (n <= 0) return;
        const left = r.bytes.len - r.pos;
        r.pos += if (n >= left) left else @intCast(n);
    }
    fn skipString(r: *Reader) void {
        while (r.pos < r.bytes.len) {
            r.pos += 1;
            if (r.bytes[r.pos - 1] == 0) return;
        }
    }
};

/// The shape of an animation file's bytes, its frames in gpa; null when the file holds none.
pub fn parse(gpa: std.mem.Allocator, bytes: []const u8, relative: bool) !?Shape {
    var r: Reader = .{ .bytes = bytes };
    var header: i32 = 0;
    r.int(&header);
    var tag = r.tag();
    if (tag != 0x30) return null;
    var version: i32 = 0;
    r.int(&version);
    tag = r.tag();
    if (tag == 1) {
        r.int(&version);
        if (@as(u32, @bitCast(version)) > 0xabcd0001) return null;
    }
    tag = r.tag();
    var nframes: i32 = 0;
    var frames: []Frame = &.{};
    if (tag == 0x23) {
        r.int(&nframes);
        if (nframes > 0) frames = try gpa.alloc(Frame, @intCast(nframes));
        tag = r.tag();
    }
    errdefer gpa.free(frames);
    @memset(frames, no_frame);
    var first: i32 = 0;
    var last: i32 = nframes -% 1;
    var read_verts: i8 = 1;
    var read_uv: i8 = 0;
    var links: i32 = 0;
    var subs: i32 = 1;
    var ignored: i32 = 0;
    if (tag == 0x33) {
        r.byte(&read_verts);
        tag = r.tag();
    }
    if (tag == 0x24) {
        r.byte(&read_uv);
        tag = r.tag();
    }
    if (tag == 0x37) {
        r.int(&links);
        tag = r.tag();
    }
    if (tag == 0x36) {
        r.int(&subs);
        tag = r.tag();
    }
    if (tag == 0x34) {
        r.int(&ignored);
        tag = r.tag();
    }
    if (tag == 0x35) {
        r.int(&ignored);
        tag = r.tag();
    }
    if (tag == 0x29) {
        var v: i32 = -1;
        r.int(&v);
        first = v;
        tag = r.tag();
    }
    if (tag == 0x2a) {
        var v: i32 = -1;
        r.int(&v);
        last = v;
        tag = r.tag();
    }
    if (first > last) std.mem.swap(i32, &first, &last);
    var move = zero;
    var turn = zero;
    for (frames) |*f| {
        var time: i32 = -1;
        var sub: i32 = 0;
        while (sub < subs) : (sub += 1) {
            if (tag == 0x18) {
                r.int(&time);
                f.time = time;
                tag = r.tag();
            }
            var verts: i32 = 0;
            if (read_verts != 0 and tag == 0x19) {
                r.int(&verts);
                tag = r.tag();
            }
            if (tag == 0x21) {
                r.skip(@as(i64, verts) * 12);
                tag = r.tag();
                if (tag == 0x28) tag = r.tag();
            }
            if (read_uv != 0 and tag == 0x1a) {
                var uvs: i32 = 0;
                r.int(&uvs);
                tag = r.tag();
                if (tag == 0x22) {
                    r.skip(@as(i64, uvs) * 24);
                    tag = r.tag();
                }
                if (tag == 0x28) tag = r.tag();
            }
        }
        if (tag == 0x31) {
            r.vector(&move);
            r.vector(&turn);
            f.move = move;
            f.turn = turn;
            tag = r.tag();
        }
        var link: i32 = 0;
        while (link < links) : (link += 1) {
            if (tag == 0x38) {
                r.skipString();
                tag = r.tag();
            }
            if (tag == 0x39) {
                r.skip(12);
                tag = r.tag();
            }
            if (tag == 0x3a) {
                r.skip(12);
                tag = r.tag();
            }
        }
    }
    if (frames.len == 0) return null;
    first = std.math.clamp(first, 0, nframes - 1);
    last = std.math.clamp(last, 0, nframes - 1);
    for (frames[0 .. frames.len - 1], frames[1..]) |*f, next| f.count = next.time -% f.time;
    // the engine took a single frame's count from the memory before its data
    frames[frames.len - 1].count = if (frames.len > 1) frames[frames.len - 2].count else 0;
    const origin = frames[0];
    for (frames[1..]) |*f| {
        f.move = minus(f.move, origin.move);
        f.turn = minus(f.turn, origin.turn);
    }
    frames[0].move = zero;
    frames[0].turn = zero;
    for (frames) |*f| f.count *%= 3;
    return .{ .first = first, .last = last, .nframes = nframes, .relative = relative, .frames = frames };
}

fn minus(a: Vector, b: Vector) Vector {
    return .{ .x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z };
}

/// The shape of a blend of length ticks of the file (ch.c ch_KeepBlend, d3_anim.c d3anim_CreateMorphAnim): from
/// from's frame from_frame to to's frame to_frame, or to the model's rest with no to; its frames in frames.
pub fn blendShape(from: ?Shape, from_frame: i32, to: ?Shape, to_frame: i32, length: i32, frames: *[2]Frame) Shape {
    const at = if (from) |f| f.frame(from_frame) else no_frame;
    const end = if (to) |t| t.frame(to_frame) else no_frame;
    frames[0] = .{ .time = 0, .count = length *% 3, .move = at.move, .turn = at.turn };
    frames[1] = .{ .time = length, .count = length *% 3, .move = end.move, .turn = end.turn };
    return .{ .first = 0, .last = 0, .nframes = 2, .relative = false, .frames = frames };
}

/// The animations' shapes by set and name, each read from its file the first time it is asked for. A file that is
/// not found or holds no animation is kept as none.
pub const Table = struct {
    gpa: std.mem.Allocator,
    shapes: std.StringHashMapUnmanaged(?Shape) = .empty,

    pub fn deinit(t: *Table) void {
        var it = t.shapes.iterator();
        while (it.next()) |e| {
            t.gpa.free(e.key_ptr.*);
            if (e.value_ptr.*) |s| t.gpa.free(s.frames);
        }
        t.shapes.deinit(t.gpa);
    }

    /// the shape of animation name of set; read(path) gives the file's bytes in the table's allocator, null when it
    /// is not found
    pub fn find(t: *Table, set: []const u8, name: []const u8, read: anytype) !?Shape {
        var key_buf: [2 * @sizeOf(body.AnimName) + 1]u8 = undefined;
        if (set.len + 1 + name.len > key_buf.len) return null;
        const key = key_buf[0 .. set.len + 1 + name.len];
        @memcpy(key[0..set.len], set);
        key[set.len] = '/';
        @memcpy(key[set.len + 1 ..], name);
        for (key) |*c| c.* = if (c.* == '\\') '/' else std.ascii.toLower(c.*);
        if (t.shapes.get(key)) |s| return s;
        const owned = try t.gpa.dupe(u8, key);
        errdefer t.gpa.free(owned);
        var shape: ?Shape = null;
        if (try read.file(set, name)) |bytes| {
            defer t.gpa.free(bytes);
            shape = try parse(t.gpa, bytes, isRelative(set, name));
        }
        errdefer if (shape) |s| t.gpa.free(s.frames);
        try t.shapes.put(t.gpa, owned, shape);
        return shape;
    }
};

/// an animation file's bytes as a test writes them: the stream's chunks by their tags
const TestFile = struct {
    buf: std.ArrayList(u8) = .empty,

    fn tag(f: *TestFile, t: u8) void {
        f.buf.append(std.testing.allocator, t) catch unreachable;
    }
    fn int(f: *TestFile, t: u8, v: i32) void {
        f.tag(t);
        f.buf.appendSlice(std.testing.allocator, std.mem.asBytes(&std.mem.nativeToLittle(i32, v))) catch unreachable;
    }
    fn vec(f: *TestFile, v: [3]f32) void {
        for (v) |x| f.buf.appendSlice(std.testing.allocator, std.mem.asBytes(&x)) catch unreachable;
    }
};

fn testFile(times: []const i32, moves: []const [3]f32, first: ?i32, last: ?i32) TestFile {
    var f: TestFile = .{};
    f.buf.appendSlice(std.testing.allocator, &.{ 0, 0, 0, 0 }) catch unreachable;
    f.int(0x30, 0);
    f.int(1, 1);
    f.int(0x23, @intCast(times.len));
    f.int(0x37, 1);
    if (first) |v| f.int(0x29, v);
    if (last) |v| f.int(0x2a, v);
    for (times, moves) |t, m| {
        f.int(0x18, t);
        f.int(0x19, 2);
        f.tag(0x21);
        f.vec(.{ 1, 2, 3 });
        f.vec(.{ 4, 5, 6 });
        f.tag(0x28);
        f.tag(0x31);
        f.vec(m);
        f.vec(.{ m[2], 0, 0 });
        f.tag(0x38);
        f.buf.appendSlice(std.testing.allocator, "hand\x00") catch unreachable;
        f.tag(0x39);
        f.vec(.{ 0, 0, 0 });
        f.tag(0x3a);
        f.vec(.{ 0, 0, 0 });
    }
    f.tag(0x2f);
    return f;
}

test "parse: the frames' ticks, the root relative to the first frame, the range" {
    var f = testFile(&.{ 0, 10, 30 }, &.{ .{ 1, 1, 1 }, .{ 2, 1, 0.5 }, .{ 4, 1, 3 } }, 2, 1);
    defer f.buf.deinit(std.testing.allocator);
    const s = (try parse(std.testing.allocator, f.buf.items, true)).?;
    defer std.testing.allocator.free(s.frames);
    try std.testing.expectEqual(@as(i32, 3), s.nframes);
    try std.testing.expectEqual(@as(i32, 1), s.first);
    try std.testing.expectEqual(@as(i32, 2), s.last);
    try std.testing.expect(s.relative);
    try std.testing.expectEqual(@as(i32, 30), s.count(0));
    try std.testing.expectEqual(@as(i32, 60), s.count(1));
    try std.testing.expectEqual(@as(i32, 60), s.count(2));
    try std.testing.expectEqual(@as(i32, 30), s.time(2));
    try std.testing.expectEqual(Vector{ .x = 0, .y = 0, .z = 0 }, s.move(0));
    try std.testing.expectEqual(Vector{ .x = 3, .y = 0, .z = 2 }, s.move(2));
    try std.testing.expectEqual(Vector{ .x = 2, .y = 0, .z = 0 }, s.turn(2));
    try std.testing.expectEqual(no_frame, s.frame(3));
}

test "parse: no range in the file is the whole; a file without frames holds none" {
    var f = testFile(&.{ 0, 5 }, &.{ .{ 0, 0, 0 }, .{ 1, 0, 0 } }, null, null);
    defer f.buf.deinit(std.testing.allocator);
    const s = (try parse(std.testing.allocator, f.buf.items, false)).?;
    defer std.testing.allocator.free(s.frames);
    try std.testing.expectEqual(@as(i32, 0), s.first);
    try std.testing.expectEqual(@as(i32, 1), s.last);
    var g = testFile(&.{}, &.{}, null, null);
    defer g.buf.deinit(std.testing.allocator);
    try std.testing.expectEqual(@as(?Shape, null), try parse(std.testing.allocator, g.buf.items, false));
}

test "isRelative: the walks of the set, by the engine's name" {
    try std.testing.expect(isRelative("MANN2", "bewegung/gehen_MANN2"));
    try std.testing.expect(isRelative("MANN2", "Bewegung\\Karren_Ziehen_MANN2"));
    try std.testing.expect(!isRelative("MANN2", "bewegung/gehen_FRAU"));
    try std.testing.expect(!isRelative("MANN2", "bewegung/rennen_MANN2"));
}

test "blendShape: from the one frame to the other over the length" {
    var frames: [3]Frame = .{
        .{ .time = 0, .count = 3, .move = zero, .turn = zero },
        .{ .time = 1, .count = 3, .move = .{ .x = 1, .y = 2, .z = 3 }, .turn = .{ .x = 0, .y = 1, .z = 0 } },
        no_frame,
    };
    const from: Shape = .{ .first = 0, .last = 2, .nframes = 3, .relative = false, .frames = &frames };
    var out: [2]Frame = undefined;
    const b = blendShape(from, 1, null, 0, 4, &out);
    try std.testing.expectEqual(@as(i32, 12), b.count(0));
    try std.testing.expectEqual(@as(i32, 4), b.time(1));
    try std.testing.expectEqual(frames[1].move, b.move(0));
    try std.testing.expectEqual(zero, b.move(1));
    const c = blendShape(from, 0, from, 1, 4, &out);
    try std.testing.expectEqual(frames[1].turn, c.turn(1));
}

test "Table: read once, none kept for a missing file" {
    const Files = struct {
        reads: usize = 0,
        fn file(fs: *@This(), _: []const u8, name: []const u8) !?[]u8 {
            fs.reads += 1;
            if (std.mem.eql(u8, name, "missing_M")) return null;
            var f = testFile(&.{ 0, 5 }, &.{ .{ 0, 0, 0 }, .{ 1, 0, 0 } }, null, null);
            return try f.buf.toOwnedSlice(std.testing.allocator);
        }
    };
    var fs: Files = .{};
    var t: Table = .{ .gpa = std.testing.allocator };
    defer t.deinit();
    const a = (try t.find("M", "bewegung/gehen_M", &fs)).?;
    try std.testing.expect(a.relative);
    _ = try t.find("m", "Bewegung\\Gehen_M", &fs);
    try std.testing.expectEqual(@as(usize, 1), fs.reads);
    try std.testing.expectEqual(@as(?Shape, null), try t.find("M", "missing_M", &fs));
    try std.testing.expectEqual(@as(?Shape, null), try t.find("M", "missing_M", &fs));
    try std.testing.expectEqual(@as(usize, 2), fs.reads);
}
