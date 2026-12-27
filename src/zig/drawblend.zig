//! The transform a frame draws a moving object with between its last two tick states (include/d3.h D3BLENDNODE,
//! d3_engine.c d3_DrawObjectCB). Presentation only: it reads the object's transform and its draw-only previous one
//! (drawprev.zig) and writes nothing the simulation reads.
//!
//! An object blends when the last step moved it (its stamp is that step's, not placed at once), it stayed in its
//! scene and its place moved no further than `max_move`; then its place and offset go `alpha` of the way from the
//! values before that step to the current ones, and its angles the shortest way. The world matrix is composed as
//! d3_pose.c d3_MatToWorld composes it, from the object up through its parents, each one blended or at its tick.

const std = @import("std");
const drawprev = @import("drawprev.zig");

/// The largest move of a place (pos + posOffset) along the ground (x, z) in one step that is drawn as a movement; a
/// longer one is drawn at once. Walkers go up to 2.7 units a step, animals 3.0, carts 4.5 and the builders 6.2
/// (DRAWLOG at 144 Hz over two hours of a game day, twice): somewhat more than twice as much. Height is not judged:
/// a body that climbs onto a raised floor eases up by a quarter of the height a step (ch_FollowGround), up to 66
/// units at first, and is drawn along that way.
pub const max_move: f32 = 16;

/// include/d3.h D3MATRIX: rows _11.._14 to _41.._44, a point times the matrix (D3DX's order)
pub const Mat = [4][4]f32;
pub const Vec = [3]f32;

/// include/d3.h D3BLENDNODE: one object of the chain, the drawn object first, then its parents
pub const Node = extern struct {
    prev: *const drawprev.Prev,
    pos: *const Vec,
    offset: *const Vec,
    rot: *const Vec,
    pivot: *const Vec,
    /// the object's matrix: its rotation rows are read, its translation row is not (d3_MatToWorld writes it)
    matrix: *const Mat,
    scene: ?*anyopaque,
    /// nonzero: the matrix is that of the negated angles (d3_SetObjectRot's camera, type 3)
    negated: u8,
    pad: [3]u8 = .{ 0, 0, 0 },
};

pub const Frame = struct {
    /// the step whose stamps are current (d3draw_Step)
    step: u32,
    /// the share of the way to the current tick state (tb_Alpha); 1 draws every object at its tick
    alpha: f32,
    max_move: f32 = max_move,
};

pub const Out = struct {
    world: Mat,
    /// where the object's place (pos + posOffset) is drawn: through its parents' drawn transforms, as
    /// d3_PointToWorld(obj, &obj->pos) at the tick
    point: Vec,
};

/// An affine transform: the rotation rows and the translation row.
const Affine = struct {
    r: [3]Vec,
    t: Vec,

    const identity: Affine = .{ .r = .{ .{ 1, 0, 0 }, .{ 0, 1, 0 }, .{ 0, 0, 1 } }, .t = .{ 0, 0, 0 } };

    /// a then b, a point times a, then times b
    fn mul(a: Affine, b: Affine) Affine {
        var o: Affine = undefined;
        for (0..3) |i| o.r[i] = apply(b.r, a.r[i]);
        o.t = add(apply(b.r, a.t), b.t);
        return o;
    }

    fn point(a: Affine, p: Vec) Vec {
        return add(apply(a.r, p), a.t);
    }

    fn toMat(a: Affine) Mat {
        return .{
            .{ a.r[0][0], a.r[0][1], a.r[0][2], 0 },
            .{ a.r[1][0], a.r[1][1], a.r[1][2], 0 },
            .{ a.r[2][0], a.r[2][1], a.r[2][2], 0 },
            .{ a.t[0], a.t[1], a.t[2], 1 },
        };
    }
};

fn add(a: Vec, b: Vec) Vec {
    return .{ a[0] + b[0], a[1] + b[1], a[2] + b[2] };
}

fn sub(a: Vec, b: Vec) Vec {
    return .{ a[0] - b[0], a[1] - b[1], a[2] - b[2] };
}

/// the row vector v times the rotation rows r
fn apply(r: [3]Vec, v: Vec) Vec {
    var o: Vec = undefined;
    for (0..3) |j| o[j] = v[0] * r[0][j] + v[1] * r[1][j] + v[2] * r[2][j];
    return o;
}

fn lerp(a: Vec, b: Vec, t: f32) Vec {
    return .{ a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t };
}

/// the angle t of the way from a to b, turning the shorter way round
pub fn lerpAngle(a: f32, b: f32, t: f32) f32 {
    const tau = std.math.tau;
    var d: f64 = @as(f64, b) - a;
    d -= tau * @round(d / tau);
    return @floatCast(a + d * t);
}

/// tl/d3_mat.c d3_MatFromAngles: the rotation rows of the angles x, y, z (radians)
pub fn fromAngles(v: Vec) [3]Vec {
    const sx = @sin(@as(f64, v[0]));
    const sy = @sin(@as(f64, v[1]));
    const sz = @sin(@as(f64, v[2]));
    const cx = @cos(@as(f64, v[0]));
    const cy = @cos(@as(f64, v[1]));
    const cz = @cos(@as(f64, v[2]));
    const a = cz * sy;
    const t = sz * sy;
    return .{
        .{ @floatCast(cz * cy), @floatCast(a * sx - cx * sz), @floatCast(a * cx + sz * sx) },
        .{ @floatCast(cy * sz), @floatCast(t * sx + cx * cz), @floatCast(t * cx - cz * sx) },
        .{ @floatCast(-sy), @floatCast(cy * sx), @floatCast(cy * cx) },
    };
}

fn rows(m: *const Mat) [3]Vec {
    return .{ m[0][0..3].*, m[1][0..3].*, m[2][0..3].* };
}

fn near(a: [3]Vec, b: [3]Vec) bool {
    for (0..3) |i| for (0..3) |j| if (@abs(a[i][j] - b[i][j]) > 1e-3) return false;
    return true;
}

fn neg(v: Vec) Vec {
    return .{ -v[0], -v[1], -v[2] };
}

/// whether the node is drawn between its last two tick states
pub fn moves(n: Node, f: Frame) bool {
    const p = n.prev;
    if (p.stamp != f.step or p.snap != 0 or p.scene != n.scene) return false;
    const d = sub(add(n.pos.*, n.offset.*), add(p.pos, p.offset));
    return d[0] * d[0] + d[2] * d[2] <= f.max_move * f.max_move;
}

/// the node's own transform, d3_MatToWorld's: about its pivot, rotated, then moved to pos + offset
fn local(n: Node, blended: bool, alpha: f32) Affine {
    var r = rows(n.matrix);
    var pos = n.pos.*;
    var offset = n.offset.*;
    if (blended) {
        pos = lerp(n.prev.pos, pos, alpha);
        offset = lerp(n.prev.offset, offset, alpha);
        const now = n.rot.*;
        const before = n.prev.rot;
        // a matrix written other than from the angles (no setter) keeps its tick rotation
        if (!std.meta.eql(now, before) and near(fromAngles(if (n.negated != 0) neg(now) else now), r)) {
            var a: Vec = undefined;
            for (0..3) |i| a[i] = lerpAngle(before[i], now[i], alpha);
            r = fromAngles(if (n.negated != 0) neg(a) else a);
        }
    }
    const pivot = n.pivot.*;
    return .{ .r = r, .t = add(apply(r, pivot), add(sub(pos, pivot), offset)) };
}

/// The drawn world matrix of nodes[0] and its drawn place, when it or a parent blends in this frame; null when the
/// tick's transform is drawn (worldMatrix, d3_UpdateWorldMatrix).
pub fn blend(nodes: []const Node, f: Frame) ?Out {
    if (!(f.alpha < 1) or nodes.len == 0) return null;
    var any = false;
    var parents: Affine = .identity;
    var i = nodes.len;
    while (i > 1) {
        i -= 1;
        const b = moves(nodes[i], f);
        any = any or b;
        parents = local(nodes[i], b, f.alpha).mul(parents);
    }
    const self = nodes[0];
    const b = moves(self, f);
    if (!(any or b)) return null;
    const own = local(self, b, f.alpha);
    const place = if (b) lerp(add(self.prev.pos, self.prev.offset), add(self.pos.*, self.offset.*), f.alpha) else add(
        self.pos.*,
        self.offset.*,
    );
    return .{ .world = own.mul(parents).toMat(), .point = parents.point(place) };
}

// ---- tests -----------------------------------------------------------------------------------------------------

const testing = std.testing;

const Obj = struct {
    pos: Vec = .{ 0, 0, 0 },
    offset: Vec = .{ 0, 0, 0 },
    rot: Vec = .{ 0, 0, 0 },
    pivot: Vec = .{ 0, 0, 0 },
    matrix: Mat = undefined,
    scene: ?*anyopaque = null,
    prev: drawprev.Prev = .{
        .pos = .{ 0, 0, 0 },
        .offset = .{ 0, 0, 0 },
        .rot = .{ 0, 0, 0 },
        .scene = null,
        .stamp = 0,
        .snap = 1,
    },

    /// a step's moves: the values before it kept, stamped with the step
    fn step(o: *Obj, s: u32, pos: Vec, rot: Vec) void {
        o.prev = .{ .pos = o.pos, .offset = o.offset, .rot = o.rot, .scene = o.scene, .stamp = s, .snap = 0 };
        o.pos = pos;
        o.setRot(rot);
    }

    fn setRot(o: *Obj, rot: Vec) void {
        o.rot = rot;
        const r = fromAngles(rot);
        o.matrix = .{
            .{ r[0][0], r[0][1], r[0][2], 0 },
            .{ r[1][0], r[1][1], r[1][2], 0 },
            .{ r[2][0], r[2][1], r[2][2], 0 },
            .{ 0, 0, 0, 1 },
        };
    }

    fn node(o: *const Obj) Node {
        return .{
            .prev = &o.prev,
            .pos = &o.pos,
            .offset = &o.offset,
            .rot = &o.rot,
            .pivot = &o.pivot,
            .matrix = &o.matrix,
            .scene = o.scene,
            .negated = 0,
        };
    }
};

/// d3_pose.c d3_MatToWorld from the identity, at the tick: the reference the blend must meet at alpha 1
fn tickWorld(chain: []const *const Obj) Affine {
    var w: Affine = .identity;
    for (chain) |o| {
        const r = rows(&o.matrix);
        w = w.mul(.{ .r = r, .t = add(apply(r, o.pivot), add(sub(o.pos, o.pivot), o.offset)) });
    }
    return w;
}

fn expectVec(want: Vec, got: Vec, tol: f32) !void {
    for (0..3) |i| try testing.expectApproxEqAbs(want[i], got[i], tol);
}

test "a moved object is drawn alpha of the way, and not at all at alpha 1 or with a stale stamp" {
    var o: Obj = .{};
    o.setRot(.{ 0, 0, 0 });
    o.pos = .{ 10, 0, 0 };
    o.step(7, .{ 12, 0, 4 }, .{ 0, 0, 0 });
    const n = [_]Node{o.node()};
    const out = blend(&n, .{ .step = 7, .alpha = 0.25 }).?;
    try expectVec(.{ 10.5, 0, 1 }, out.point, 1e-5);
    try expectVec(.{ 10.5, 0, 1 }, out.world[3][0..3].*, 1e-5);
    try testing.expect(blend(&n, .{ .step = 7, .alpha = 1 }) == null);
    try testing.expect(blend(&n, .{ .step = 8, .alpha = 0.25 }) == null);
}

test "a snap, a scene change and a jump are drawn at the tick" {
    var o: Obj = .{};
    o.setRot(.{ 0, 0, 0 });
    o.step(3, .{ 1, 0, 0 }, .{ 0, 0, 0 });
    var n = [_]Node{o.node()};
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) != null);
    o.prev.snap = 1;
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) == null);
    o.prev.snap = 0;
    var other: u8 = 0;
    o.prev.scene = &other;
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) == null);
    o.prev.scene = null;
    o.pos = .{ max_move + 0.5, 0, 0 };
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) == null);
    o.pos = .{ max_move - 0.5, 0, 0 };
    n[0] = o.node();
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) != null);
    // a climb is drawn along its way however high
    o.pos = .{ 0, 5 * max_move, 0 };
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) != null);
}

test "the angles turn the shorter way across a whole turn" {
    // 6.2 to 0.1 is 0.1832 forward through a whole turn, not 6.1 back
    try testing.expectApproxEqAbs(@as(f32, 6.2916), lerpAngle(6.2, 0.1, 0.5), 1e-3);
    try testing.expectApproxEqAbs(@as(f32, 0.0084), lerpAngle(0.1, 6.2, 0.5), 1e-3);
    try testing.expectApproxEqAbs(@as(f32, 6.2916), lerpAngle(6.2, 0.1 + std.math.tau, 0.5), 1e-3);
    try testing.expectApproxEqAbs(@as(f32, 1.5), lerpAngle(1, 2, 0.5), 1e-6);
}

test "a blended rotation is the matrix of the angles between" {
    var o: Obj = .{};
    o.setRot(.{ 0, 0.2, 0 });
    o.step(1, .{ 0, 0, 0 }, .{ 0, 0.6, 0 });
    const n = [_]Node{o.node()};
    const out = blend(&n, .{ .step = 1, .alpha = 0.5 }).?;
    const want = fromAngles(.{ 0, 0.4, 0 });
    for (0..3) |i| try expectVec(want[i], out.world[i][0..3].*, 1e-5);
}

test "a matrix not made from the angles keeps its rotation" {
    var o: Obj = .{};
    o.setRot(.{ 0, 0.2, 0 });
    o.step(1, .{ 1, 0, 0 }, .{ 0, 0.6, 0 });
    o.matrix[0][0] = -1;
    const n = [_]Node{o.node()};
    const out = blend(&n, .{ .step = 1, .alpha = 0.5 }).?;
    try testing.expectEqual(@as(f32, -1), out.world[0][0]);
}

test "a child is drawn through its blended parent, and at alpha 1 both are their ticks" {
    var parent: Obj = .{ .pivot = .{ 0, 1, 0 } };
    parent.setRot(.{ 0, 0, 0 });
    parent.pos = .{ 0, 0, 0 };
    parent.step(4, .{ 8, 0, 0 }, .{ 0, 1, 0 });
    var child: Obj = .{ .offset = .{ 0, 2, 0 }, .pivot = .{ 1, 0, 0 } };
    child.setRot(.{ 0.3, 0, 0 });
    child.pos = .{ 0, 0, 5 };
    child.prev.stamp = 1;
    const n = [_]Node{ child.node(), parent.node() };
    const out = blend(&n, .{ .step = 4, .alpha = 0.5 }).?;
    // the parent halfway: at (4, 0, 0), turned 0.5
    var mid: Obj = parent;
    mid.pos = .{ 4, 0, 0 };
    mid.setRot(.{ 0, 0.5, 0 });
    const want = tickWorld(&.{ &child, &mid });
    for (0..3) |i| try expectVec(want.r[i], out.world[i][0..3].*, 1e-5);
    try expectVec(want.t, out.world[3][0..3].*, 1e-5);
    const p = tickWorld(&.{&mid}).point(add(child.pos, child.offset));
    try expectVec(p, out.point, 1e-5);
    // nearly at the tick: the drawn transform meets d3_MatToWorld's
    const end = blend(&n, .{ .step = 4, .alpha = 0.999999 }).?;
    const tick = tickWorld(&.{ &child, &parent });
    try expectVec(tick.t, end.world[3][0..3].*, 1e-3);
}

test "an object that did not move, under a parent that did not, is drawn at its tick" {
    var parent: Obj = .{};
    parent.setRot(.{ 0, 0, 0 });
    parent.prev.stamp = 2;
    var child: Obj = .{};
    child.setRot(.{ 0, 0, 0 });
    child.prev.stamp = 2;
    child.prev.snap = 0;
    const n = [_]Node{ child.node(), parent.node() };
    try testing.expect(blend(&n, .{ .step = 3, .alpha = 0.5 }) == null);
}
