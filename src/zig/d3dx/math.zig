//! D3DX 8's matrix, vector and plane functions (d3dx8math.h), the ones the game calls. Direct3D's conventions: row
//! vectors multiplied from the left (v * M), the translation in the fourth row, left-handed projections. The C layer
//! (d3dx8.zig) exports them under the SDK's names; these work on the same layouts, so it passes its pointers through.

const std = @import("std");
// sin, cos and tan: the exe's own (src/zig/dmath/), as all of the game's, not whatever library the link picks
const dmath = @import("dmath");

/// D3DMATRIX: m[row][column] is the SDK's _<row+1><column+1>.
pub const Matrix = extern struct {
    m: [4][4]f32,

    pub const identity: Matrix = .{ .m = .{
        .{ 1, 0, 0, 0 },
        .{ 0, 1, 0, 0 },
        .{ 0, 0, 1, 0 },
        .{ 0, 0, 0, 1 },
    } };
};

/// D3DVECTOR / D3DXVECTOR3.
pub const Vec3 = extern struct { x: f32, y: f32, z: f32 };
/// D3DXVECTOR4.
pub const Vec4 = extern struct { x: f32, y: f32, z: f32, w: f32 };
/// D3DXPLANE: a*x + b*y + c*z + d*w = 0.
pub const Plane = extern struct { a: f32, b: f32, c: f32, d: f32 };
/// D3DVIEWPORT8.
pub const Viewport = extern struct { x: u32, y: u32, width: u32, height: u32, min_z: f32, max_z: f32 };

/// m1 * m2 (m1's transformation first).
pub fn multiply(m1: Matrix, m2: Matrix) Matrix {
    var out: Matrix = undefined;
    for (0..4) |r| for (0..4) |c| {
        out.m[r][c] = m1.m[r][0] * m2.m[0][c] + m1.m[r][1] * m2.m[1][c] + m1.m[r][2] * m2.m[2][c] + m1.m[r][3] * m2.m[3][c];
    };
    return out;
}

pub fn transpose(m: Matrix) Matrix {
    var out: Matrix = undefined;
    for (0..4) |r| for (0..4) |c| {
        out.m[r][c] = m.m[c][r];
    };
    return out;
}

pub const Inverse = struct { matrix: Matrix, determinant: f32 };

/// The inverse by cofactors, null when the determinant is 0 (D3DXMatrixInverse returns NULL then).
pub fn inverse(m: Matrix) ?Inverse {
    const a = m.m;
    // the 2x2 determinants of the lower two rows (s) and the upper two (t)
    const s0 = a[0][0] * a[1][1] - a[1][0] * a[0][1];
    const s1 = a[0][0] * a[1][2] - a[1][0] * a[0][2];
    const s2 = a[0][0] * a[1][3] - a[1][0] * a[0][3];
    const s3 = a[0][1] * a[1][2] - a[1][1] * a[0][2];
    const s4 = a[0][1] * a[1][3] - a[1][1] * a[0][3];
    const s5 = a[0][2] * a[1][3] - a[1][2] * a[0][3];
    const c5 = a[2][2] * a[3][3] - a[3][2] * a[2][3];
    const c4 = a[2][1] * a[3][3] - a[3][1] * a[2][3];
    const c3 = a[2][1] * a[3][2] - a[3][1] * a[2][2];
    const c2 = a[2][0] * a[3][3] - a[3][0] * a[2][3];
    const c1 = a[2][0] * a[3][2] - a[3][0] * a[2][2];
    const c0 = a[2][0] * a[3][1] - a[3][0] * a[2][1];
    const det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
    if (det == 0) return null;
    const k = 1 / det;
    var out: Matrix = undefined;
    out.m[0][0] = (a[1][1] * c5 - a[1][2] * c4 + a[1][3] * c3) * k;
    out.m[0][1] = (-a[0][1] * c5 + a[0][2] * c4 - a[0][3] * c3) * k;
    out.m[0][2] = (a[3][1] * s5 - a[3][2] * s4 + a[3][3] * s3) * k;
    out.m[0][3] = (-a[2][1] * s5 + a[2][2] * s4 - a[2][3] * s3) * k;
    out.m[1][0] = (-a[1][0] * c5 + a[1][2] * c2 - a[1][3] * c1) * k;
    out.m[1][1] = (a[0][0] * c5 - a[0][2] * c2 + a[0][3] * c1) * k;
    out.m[1][2] = (-a[3][0] * s5 + a[3][2] * s2 - a[3][3] * s1) * k;
    out.m[1][3] = (a[2][0] * s5 - a[2][2] * s2 + a[2][3] * s1) * k;
    out.m[2][0] = (a[1][0] * c4 - a[1][1] * c2 + a[1][3] * c0) * k;
    out.m[2][1] = (-a[0][0] * c4 + a[0][1] * c2 - a[0][3] * c0) * k;
    out.m[2][2] = (a[3][0] * s4 - a[3][1] * s2 + a[3][3] * s0) * k;
    out.m[2][3] = (-a[2][0] * s4 + a[2][1] * s2 - a[2][3] * s0) * k;
    out.m[3][0] = (-a[1][0] * c3 + a[1][1] * c1 - a[1][2] * c0) * k;
    out.m[3][1] = (a[0][0] * c3 - a[0][1] * c1 + a[0][2] * c0) * k;
    out.m[3][2] = (-a[3][0] * s3 + a[3][1] * s1 - a[3][2] * s0) * k;
    out.m[3][3] = (a[2][0] * s3 - a[2][1] * s1 + a[2][2] * s0) * k;
    return .{ .matrix = out, .determinant = det };
}

pub fn translation(x: f32, y: f32, z: f32) Matrix {
    var out = Matrix.identity;
    out.m[3] = .{ x, y, z, 1 };
    return out;
}

/// A rotation about the x axis by angle (radians), clockwise looking along the axis towards the origin.
pub fn rotationX(angle: f32) Matrix {
    const s = dmath.sinf(angle);
    const c = dmath.cosf(angle);
    var out = Matrix.identity;
    out.m[1][1] = c;
    out.m[1][2] = s;
    out.m[2][1] = -s;
    out.m[2][2] = c;
    return out;
}

/// A left-handed perspective projection: fovy the vertical field of view (radians), z mapped to 0 at zn, 1 at zf.
pub fn perspectiveFovLH(fovy: f32, aspect: f32, zn: f32, zf: f32) Matrix {
    const y_scale = 1 / dmath.tanf(fovy / 2);
    var out: Matrix = .{ .m = @splat(@splat(0)) };
    out.m[0][0] = y_scale / aspect;
    out.m[1][1] = y_scale;
    out.m[2][2] = zf / (zf - zn);
    out.m[2][3] = 1;
    out.m[3][2] = -zn * zf / (zf - zn);
    return out;
}

/// A left-handed orthographic projection of the box l..r, b..t, zn..zf onto -1..1, -1..1, 0..1.
pub fn orthoOffCenterLH(l: f32, r: f32, b: f32, t: f32, zn: f32, zf: f32) Matrix {
    var out = Matrix.identity;
    out.m[0][0] = 2 / (r - l);
    out.m[1][1] = 2 / (t - b);
    out.m[2][2] = 1 / (zf - zn);
    out.m[3][0] = (l + r) / (l - r);
    out.m[3][1] = (t + b) / (b - t);
    out.m[3][2] = zn / (zn - zf);
    return out;
}

/// The matrix that flattens geometry onto plane, as a light at light casts it (w 0: a directional light along
/// x, y, z; w 1: a point light at x, y, z).
pub fn shadow(light: Vec4, plane: Plane) Matrix {
    const p = planeNormalize(plane);
    const pv = [4]f32{ p.a, p.b, p.c, p.d };
    const lv = [4]f32{ light.x, light.y, light.z, light.w };
    const dot = p.a * light.x + p.b * light.y + p.c * light.z + p.d * light.w;
    var out: Matrix = undefined;
    for (0..4) |r| for (0..4) |c| {
        out.m[r][c] = (if (r == c) dot else 0) - pv[r] * lv[c];
    };
    return out;
}

/// The mirroring through plane.
pub fn reflect(plane: Plane) Matrix {
    const p = planeNormalize(plane);
    const pv = [4]f32{ p.a, p.b, p.c, p.d };
    var out = Matrix.identity;
    for (0..4) |r| for (0..3) |c| {
        out.m[r][c] -= 2 * pv[r] * pv[c];
    };
    return out;
}

/// (v, 1) * m, divided by its w.
pub fn vec3TransformCoord(v: Vec3, m: Matrix) Vec3 {
    const a = m.m;
    const w = v.x * a[0][3] + v.y * a[1][3] + v.z * a[2][3] + a[3][3];
    return .{
        .x = (v.x * a[0][0] + v.y * a[1][0] + v.z * a[2][0] + a[3][0]) / w,
        .y = (v.x * a[0][1] + v.y * a[1][1] + v.z * a[2][1] + a[3][1]) / w,
        .z = (v.x * a[0][2] + v.y * a[1][2] + v.z * a[2][2] + a[3][2]) / w,
    };
}

/// (v, 0) * m: a direction, without the translation.
pub fn vec3TransformNormal(v: Vec3, m: Matrix) Vec3 {
    const a = m.m;
    return .{
        .x = v.x * a[0][0] + v.y * a[1][0] + v.z * a[2][0],
        .y = v.x * a[0][1] + v.y * a[1][1] + v.z * a[2][1],
        .z = v.x * a[0][2] + v.y * a[1][2] + v.z * a[2][2],
    };
}

/// v from object space to the viewport: through world, view and projection (each skipped when null), then onto
/// the viewport (skipped when null: the result stays in projection space).
pub fn vec3Project(v: Vec3, viewport: ?Viewport, projection: ?Matrix, view: ?Matrix, world: ?Matrix) Vec3 {
    var m = Matrix.identity;
    if (world) |w| m = multiply(m, w);
    if (view) |w| m = multiply(m, w);
    if (projection) |w| m = multiply(m, w);
    var out = vec3TransformCoord(v, m);
    if (viewport) |vp| {
        const w: f32 = @floatFromInt(vp.width);
        const h: f32 = @floatFromInt(vp.height);
        out.x = @as(f32, @floatFromInt(vp.x)) + (1 + out.x) * w / 2;
        out.y = @as(f32, @floatFromInt(vp.y)) + (1 - out.y) * h / 2;
        out.z = vp.min_z + out.z * (vp.max_z - vp.min_z);
    }
    return out;
}

/// The plane scaled to a normal of length 1; all 0 for a plane without a normal.
pub fn planeNormalize(p: Plane) Plane {
    const len = @sqrt(p.a * p.a + p.b * p.b + p.c * p.c);
    if (len == 0) return .{ .a = 0, .b = 0, .c = 0, .d = 0 };
    return .{ .a = p.a / len, .b = p.b / len, .c = p.c / len, .d = p.d / len };
}

pub fn planeFromPointNormal(point: Vec3, normal: Vec3) Plane {
    return .{
        .a = normal.x,
        .b = normal.y,
        .c = normal.z,
        .d = -(point.x * normal.x + point.y * normal.y + point.z * normal.z),
    };
}

/// The plane through three points, its normal (of length 1) the cross product of (v2 - v1) and (v3 - v1).
pub fn planeFromPoints(v1: Vec3, v2: Vec3, v3: Vec3) Plane {
    const e1 = Vec3{ .x = v2.x - v1.x, .y = v2.y - v1.y, .z = v2.z - v1.z };
    const e2 = Vec3{ .x = v3.x - v1.x, .y = v3.y - v1.y, .z = v3.z - v1.z };
    var n = Vec3{ .x = e1.y * e2.z - e1.z * e2.y, .y = e1.z * e2.x - e1.x * e2.z, .z = e1.x * e2.y - e1.y * e2.x };
    const len = @sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len != 0) n = .{ .x = n.x / len, .y = n.y / len, .z = n.z / len };
    return planeFromPointNormal(v1, n);
}

/// (a, b, c, d) * m. Transforming a plane by a matrix takes the inverse transpose of the matrix that moves the
/// points (the caller's to make).
pub fn planeTransform(p: Plane, m: Matrix) Plane {
    const a = m.m;
    return .{
        .a = p.a * a[0][0] + p.b * a[1][0] + p.c * a[2][0] + p.d * a[3][0],
        .b = p.a * a[0][1] + p.b * a[1][1] + p.c * a[2][1] + p.d * a[3][1],
        .c = p.a * a[0][2] + p.b * a[1][2] + p.c * a[2][2] + p.d * a[3][2],
        .d = p.a * a[0][3] + p.b * a[1][3] + p.c * a[2][3] + p.d * a[3][3],
    };
}

// ---- tests ---------------------------------------------------------------------------------------------------

const testing = std.testing;
const eps = 1e-5;

fn expectMatrix(expected: Matrix, actual: Matrix) !void {
    for (0..4) |r| for (0..4) |c| {
        testing.expectApproxEqAbs(expected.m[r][c], actual.m[r][c], eps) catch |err| {
            std.debug.print("_{d}{d}\n", .{ r + 1, c + 1 });
            return err;
        };
    };
}

fn expectVec3(expected: Vec3, actual: Vec3) !void {
    try testing.expectApproxEqAbs(expected.x, actual.x, eps);
    try testing.expectApproxEqAbs(expected.y, actual.y, eps);
    try testing.expectApproxEqAbs(expected.z, actual.z, eps);
}

fn expectPlane(expected: Plane, actual: Plane) !void {
    try testing.expectApproxEqAbs(expected.a, actual.a, eps);
    try testing.expectApproxEqAbs(expected.b, actual.b, eps);
    try testing.expectApproxEqAbs(expected.c, actual.c, eps);
    try testing.expectApproxEqAbs(expected.d, actual.d, eps);
}

const sample: Matrix = .{ .m = .{
    .{ 2, 0.5, -1, 0 },
    .{ 0.25, 3, 1.5, 0 },
    .{ -0.75, 1, 4, 0 },
    .{ 5, -2, 7, 1 },
} };

test "multiply applies the left matrix first" {
    const t = translation(1, 2, 3);
    const s: Matrix = .{ .m = .{ .{ 2, 0, 0, 0 }, .{ 0, 2, 0, 0 }, .{ 0, 0, 2, 0 }, .{ 0, 0, 0, 1 } } };
    // translate, then scale: the translation is scaled too
    try expectVec3(.{ .x = 2, .y = 4, .z = 6 }, vec3TransformCoord(.{ .x = 0, .y = 0, .z = 0 }, multiply(t, s)));
    try expectVec3(.{ .x = 1, .y = 2, .z = 3 }, vec3TransformCoord(.{ .x = 0, .y = 0, .z = 0 }, multiply(s, t)));
    try expectMatrix(sample, multiply(sample, Matrix.identity));
    try expectMatrix(sample, multiply(Matrix.identity, sample));
}

test "transpose" {
    const t = transpose(sample);
    try testing.expectEqual(sample.m[3][0], t.m[0][3]);
    try testing.expectEqual(sample.m[1][2], t.m[2][1]);
    try expectMatrix(sample, transpose(t));
}

test "inverse times the matrix is the identity; a singular matrix has none" {
    const inv = inverse(sample).?;
    try expectMatrix(Matrix.identity, multiply(sample, inv.matrix));
    try expectMatrix(Matrix.identity, multiply(inv.matrix, sample));
    // the upper 3x3's determinant, the last column being 0, 0, 0, 1
    const a = sample.m;
    const det3 = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
        a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    try testing.expectApproxEqAbs(det3, inv.determinant, eps);
    var singular = sample;
    singular.m[2] = singular.m[0];
    try testing.expect(inverse(singular) == null);
}

test "translation and rotation" {
    try expectVec3(.{ .x = 2, .y = 3, .z = 4 }, vec3TransformCoord(.{ .x = 1, .y = 1, .z = 1 }, translation(1, 2, 3)));
    // +y turns to +z by a quarter turn about x
    try expectVec3(.{ .x = 0, .y = 0, .z = 1 }, vec3TransformCoord(.{ .x = 0, .y = 1, .z = 0 }, rotationX(std.math.pi / 2.0)));
    try expectVec3(.{ .x = 0, .y = -1, .z = 0 }, vec3TransformCoord(.{ .x = 0, .y = 0, .z = 1 }, rotationX(std.math.pi / 2.0)));
}

test "perspective: zn to 0, zf to 1, the field of view's edge to 1" {
    const p = perspectiveFovLH(std.math.pi / 2.0, 2, 1, 100);
    try testing.expectApproxEqAbs(@as(f32, 0), vec3TransformCoord(.{ .x = 0, .y = 0, .z = 1 }, p).z, eps);
    try testing.expectApproxEqAbs(@as(f32, 1), vec3TransformCoord(.{ .x = 0, .y = 0, .z = 100 }, p).z, eps);
    // at 90 degrees, y = z is the top edge; x reaches the edge at x = 2z (aspect 2)
    try testing.expectApproxEqAbs(@as(f32, 1), vec3TransformCoord(.{ .x = 0, .y = 10, .z = 10 }, p).y, eps);
    try testing.expectApproxEqAbs(@as(f32, 1), vec3TransformCoord(.{ .x = 20, .y = 0, .z = 10 }, p).x, eps);
}

test "orthographic off-centre: the box onto -1..1, -1..1, 0..1" {
    const o = orthoOffCenterLH(10, 30, -5, 15, 0.5, 1.5);
    try expectVec3(.{ .x = -1, .y = -1, .z = 0 }, vec3TransformCoord(.{ .x = 10, .y = -5, .z = 0.5 }, o));
    try expectVec3(.{ .x = 1, .y = 1, .z = 1 }, vec3TransformCoord(.{ .x = 30, .y = 15, .z = 1.5 }, o));
}

test "shadow: points land on the plane, along the light" {
    const ground = Plane{ .a = 0, .b = 2, .c = 0, .d = 0 }; // y = 0, not normalized
    // a directional light straight down: a point drops onto y = 0 below itself
    const down = shadow(.{ .x = 0, .y = 1, .z = 0, .w = 0 }, ground);
    try expectVec3(.{ .x = 3, .y = 0, .z = -2 }, vec3TransformCoord(.{ .x = 3, .y = 5, .z = -2 }, down));
    // a point light at (0, 10, 0): (1, 5, 0) is halfway down, its shadow twice as far out
    const lamp = shadow(.{ .x = 0, .y = 10, .z = 0, .w = 1 }, ground);
    try expectVec3(.{ .x = 2, .y = 0, .z = 0 }, vec3TransformCoord(.{ .x = 1, .y = 5, .z = 0 }, lamp));
}

test "reflect through a plane" {
    // the plane y = 1 (0, 1, 0, -1): (2, 3, 4) mirrors to (2, -1, 4)
    const r = reflect(.{ .a = 0, .b = 3, .c = 0, .d = -3 });
    try expectVec3(.{ .x = 2, .y = -1, .z = 4 }, vec3TransformCoord(.{ .x = 2, .y = 3, .z = 4 }, r));
}

test "transform a point and a normal" {
    const m = multiply(rotationX(std.math.pi / 2.0), translation(1, 2, 3));
    try expectVec3(.{ .x = 0, .y = 0, .z = 1 }, vec3TransformNormal(.{ .x = 0, .y = 1, .z = 0 }, m));
    try expectVec3(.{ .x = 1, .y = 2, .z = 4 }, vec3TransformCoord(.{ .x = 0, .y = 1, .z = 0 }, m));
    // the divide by w
    var w = Matrix.identity;
    w.m[3][3] = 2;
    try expectVec3(.{ .x = 1, .y = 2, .z = 3 }, vec3TransformCoord(.{ .x = 2, .y = 4, .z = 6 }, w));
}

test "project onto the viewport" {
    const vp = Viewport{ .x = 10, .y = 20, .width = 640, .height = 480, .min_z = 0, .max_z = 1 };
    const o = orthoOffCenterLH(-1, 1, -1, 1, 0, 1);
    // the box's centre to the viewport's, its top left corner to the viewport's
    try expectVec3(.{ .x = 330, .y = 260, .z = 0.5 }, vec3Project(.{ .x = 0, .y = 0, .z = 0.5 }, vp, o, null, null));
    try expectVec3(.{ .x = 10, .y = 20, .z = 0 }, vec3Project(.{ .x = -1, .y = 1, .z = 0 }, vp, o, null, null));
    // world, then view, then projection
    const moved = vec3Project(.{ .x = 0, .y = 0, .z = 0 }, null, o, translation(0, 0.5, 0), translation(0.5, 0, 0));
    try expectVec3(.{ .x = 0.5, .y = 0.5, .z = 0 }, moved);
}

test "planes" {
    try expectPlane(.{ .a = 0, .b = 1, .c = 0, .d = -2 }, planeNormalize(.{ .a = 0, .b = 3, .c = 0, .d = -6 }));
    try expectPlane(.{ .a = 0, .b = 0, .c = 0, .d = 0 }, planeNormalize(.{ .a = 0, .b = 0, .c = 0, .d = 5 }));
    try expectPlane(.{ .a = 0, .b = 1, .c = 0, .d = -2 }, planeFromPointNormal(.{ .x = 7, .y = 2, .z = -1 }, .{ .x = 0, .y = 1, .z = 0 }));
    // counter-clockwise seen from +y in a left-handed system: the normal is -y
    const p = planeFromPoints(.{ .x = 0, .y = 2, .z = 0 }, .{ .x = 1, .y = 2, .z = 0 }, .{ .x = 0, .y = 2, .z = 1 });
    try expectPlane(.{ .a = 0, .b = -1, .c = 0, .d = 2 }, p);
    // moved up by 3 (the inverse transpose of the translation moves the plane with the points)
    const t = transpose(inverse(translation(0, 3, 0)).?.matrix);
    try expectPlane(.{ .a = 0, .b = 1, .c = 0, .d = -5 }, planeTransform(.{ .a = 0, .b = 1, .c = 0, .d = -2 }, t));
}
