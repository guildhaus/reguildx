//! The netsim's check of how smoothly a game draws its walkers (tools/netsim.zig): a game started with DRAWLOG=<n>
//! writes drawlog-<pid>.log (include/netrec.h), a line per frame that draws the town:
//! `<wall ms> <steps> <alpha>` and, per walker, ` <name>#<birth> <tick x y z> <drawn x y z>`.
//!
//! A walker moves at a frame when its tick position at the frame's step differs from the one at the step before,
//! known when a frame of that step logged it (a frame that ran more than one step since the last has none, and is
//! not judged). Over the frames in which a walker moves, after a frame that logged it too:
//! - the share in which its drawn position changes;
//! - that the drawn position never goes back along the direction of travel (the step's tick move);
//! - that it lies on the segment from the step before's tick position to the step's;
//! - the coefficient of variation of the drawn step lengths (zeros included), per walker.
//! A jump (a step's move longer than `snap_distance`, or a tick position that changes without a step: a body
//! placed by a message) is no movement: its frame must draw the tick position exactly.

const std = @import("std");
const Allocator = std.mem.Allocator;

/// a step's move longer than this is a jump (a walk's step is a few units)
pub const snap_distance: f32 = 30;
/// the log's coordinates have three decimals
const eps: f32 = 0.01;
/// a walker's coefficient of variation counts from this many moving frames
const cv_min_frames = 20;

const Vec = [3]f32;

pub const Report = struct {
    frames: usize = 0,
    /// wall ms from the first frame to the last
    span_ms: u64 = 0,
    /// frames by the steps run since the frame before: none, one, more
    no_step: usize = 0,
    one_step: usize = 0,
    more_steps: usize = 0,
    walkers: usize = 0,
    moving: usize = 0,
    changed: usize = 0,
    backwards: usize = 0,
    off_segment: usize = 0,
    jumps: usize = 0,
    jump_misses: usize = 0,
    /// the walkers' coefficients of variation: their count, mean (weighted by moving frames), least and most
    cv_walkers: usize = 0,
    cv_mean: f64 = 0,
    cv_min: f64 = 0,
    cv_max: f64 = 0,

    pub fn failed(r: Report) bool {
        return r.backwards > 0 or r.off_segment > 0 or r.jump_misses > 0;
    }
};

const Walker = struct {
    serial: u32,
    tick: Vec,
    /// the tick position at the step before `serial`, null when no frame logged it
    before: ?Vec,
    drawn: Vec,
    frame: usize,
    n: usize = 0,
    sum: f64 = 0,
    sum_sq: f64 = 0,
};

fn sub(a: Vec, b: Vec) Vec {
    return .{ a[0] - b[0], a[1] - b[1], a[2] - b[2] };
}

fn dot(a: Vec, b: Vec) f32 {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

fn len(a: Vec) f32 {
    return @sqrt(dot(a, a));
}

/// the distance of p from the segment a..b
fn segmentDistance(p: Vec, a: Vec, b: Vec) f32 {
    const ab = sub(b, a);
    const l2 = dot(ab, ab);
    const t = if (l2 == 0) 0 else std.math.clamp(dot(sub(p, a), ab) / l2, 0, 1);
    return len(sub(p, .{ a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t }));
}

fn parseVec(it: *std.mem.TokenIterator(u8, .scalar)) ?Vec {
    var v: Vec = undefined;
    for (&v) |*c| c.* = std.fmt.parseFloat(f32, it.next() orelse return null) catch return null;
    return v;
}

pub fn analyze(gpa: Allocator, text: []const u8) !Report {
    var r: Report = .{};
    var walkers: std.StringHashMapUnmanaged(Walker) = .empty;
    defer walkers.deinit(gpa);
    var first_ms: ?u64 = null;
    var last_serial: ?u32 = null;
    var lines = std.mem.splitScalar(u8, text, '\n');
    while (lines.next()) |raw| {
        var it = std.mem.tokenizeScalar(u8, std.mem.trimEnd(u8, raw, "\r"), ' ');
        const ms = std.fmt.parseInt(u64, it.next() orelse continue, 10) catch continue;
        const serial = std.fmt.parseInt(u32, it.next() orelse continue, 10) catch continue;
        _ = it.next() orelse continue;
        r.frames += 1;
        const frame = r.frames;
        if (first_ms == null) first_ms = ms;
        r.span_ms = ms - first_ms.?;
        if (last_serial) |l| {
            if (serial == l) r.no_step += 1 else if (serial == l + 1) r.one_step += 1 else r.more_steps += 1;
        }
        last_serial = serial;
        while (it.next()) |key| {
            const tick = parseVec(&it) orelse break;
            const drawn = parseVec(&it) orelse break;
            const e = try walkers.getOrPut(gpa, key);
            if (!e.found_existing) {
                r.walkers += 1;
                e.value_ptr.* = .{ .serial = serial, .tick = tick, .before = null, .drawn = drawn, .frame = frame };
                continue;
            }
            const w = e.value_ptr;
            const follows = w.frame + 1 == frame;
            var jumped = false;
            if (serial != w.serial) {
                w.before = if (serial == w.serial + 1) w.tick else null;
                w.serial = serial;
                w.tick = tick;
                if (w.before) |b| jumped = len(sub(tick, b)) > snap_distance;
            } else if (len(sub(tick, w.tick)) > eps) {
                w.tick = tick;
                jumped = true;
            }
            defer {
                w.drawn = drawn;
                w.frame = frame;
            }
            if (jumped) {
                // the frames of this step after the jump stand at its tick position
                w.before = tick;
                r.jumps += 1;
                if (len(sub(drawn, tick)) > eps) r.jump_misses += 1;
                continue;
            }
            const b = w.before orelse continue;
            const travel = sub(tick, b);
            const travel_len = len(travel);
            if (travel_len <= eps or !follows) continue;
            r.moving += 1;
            const step = sub(drawn, w.drawn);
            const step_len = len(step);
            if (step_len > eps) r.changed += 1;
            if (dot(step, travel) / travel_len < -eps) r.backwards += 1;
            if (segmentDistance(drawn, b, tick) > eps) r.off_segment += 1;
            w.n += 1;
            w.sum += step_len;
            w.sum_sq += @as(f64, step_len) * step_len;
        }
    }
    var weighted: f64 = 0;
    var weights: f64 = 0;
    var vit = walkers.valueIterator();
    while (vit.next()) |w| {
        if (w.n < cv_min_frames or w.sum == 0) continue;
        const n: f64 = @floatFromInt(w.n);
        const mean = w.sum / n;
        const cv = @sqrt(@max(0, w.sum_sq / n - mean * mean)) / mean;
        if (r.cv_walkers == 0 or cv < r.cv_min) r.cv_min = cv;
        if (r.cv_walkers == 0 or cv > r.cv_max) r.cv_max = cv;
        r.cv_walkers += 1;
        weighted += cv * n;
        weights += n;
    }
    if (weights > 0) r.cv_mean = weighted / weights;
    return r;
}

fn percent(part: usize, whole: usize) f64 {
    return if (whole == 0) 0 else @as(f64, @floatFromInt(part)) * 100 / @as(f64, @floatFromInt(whole));
}

pub fn write(out: *std.Io.Writer, r: Report) !void {
    const secs = @as(f64, @floatFromInt(r.span_ms)) / 1000;
    try out.print("{d} frames drawn ({d:.1} a second; after the frame before: no step {d:.1}%, one {d:.1}%, more " ++
        "{d:.1}%), {d} walkers; moving frames {d}, drawn position changed in {d:.1}%, backwards {d}, off the " ++
        "segment {d}; step lengths' variation {d:.2} (least {d:.2}, most {d:.2}, {d} walkers); jumps {d}, not " ++
        "drawn at the tick {d}", .{
        r.frames,                             if (secs > 0) @as(f64, @floatFromInt(r.frames)) / secs else 0,
        percent(r.no_step, r.frames -| 1),    percent(r.one_step, r.frames -| 1),
        percent(r.more_steps, r.frames -| 1), r.walkers,
        r.moving,                             percent(r.changed, r.moving),
        r.backwards,                          r.off_segment,
        r.cv_mean,                            r.cv_min,
        r.cv_max,                             r.cv_walkers,
        r.jumps,                              r.jump_misses,
    });
}

test "a walker drawn at its tick: half of the frames at twice the step rate change" {
    // two frames per step, the walker one unit a step along x
    var buf: [4096]u8 = undefined;
    var w: std.Io.Writer = .fixed(&buf);
    for (0..100) |f| {
        const s = f / 2;
        const x: f32 = @floatFromInt(s);
        try w.print("{d} {d} 1 sp_1#1 {d:.3} 0 0 {d:.3} 0 0\n", .{ f * 7, s, x, x });
    }
    const r = try analyze(std.testing.allocator, w.buffered());
    try std.testing.expectEqual(@as(usize, 100), r.frames);
    try std.testing.expectEqual(@as(usize, 1), r.walkers);
    try std.testing.expectEqual(@as(usize, 98), r.moving);
    try std.testing.expectEqual(@as(usize, 49), r.changed);
    try std.testing.expect(!r.failed());
    try std.testing.expectApproxEqAbs(@as(f64, 1), r.cv_mean, 0.05);
}

test "a drawn position behind the segment, backwards and a missed jump are found" {
    const text =
        \\0 1 1 a#1 0 0 0 0 0 0
        \\7 2 1 a#1 1 0 0 1 0 0
        \\14 3 1 a#1 2 0 0 0.5 0 0
        \\21 4 1 a#1 100 0 0 50 0 0
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    try std.testing.expectEqual(@as(usize, 2), r.moving);
    try std.testing.expectEqual(@as(usize, 1), r.backwards);
    try std.testing.expectEqual(@as(usize, 1), r.off_segment);
    try std.testing.expectEqual(@as(usize, 1), r.jumps);
    try std.testing.expectEqual(@as(usize, 1), r.jump_misses);
    try std.testing.expect(r.failed());
}

test "interpolated drawing changes every frame, evenly" {
    var buf: [8192]u8 = undefined;
    var w: std.Io.Writer = .fixed(&buf);
    for (0..100) |f| {
        const s = f / 2;
        const x: f32 = @floatFromInt(s);
        const drawn = x - 0.5 + 0.5 * @as(f32, @floatFromInt(f % 2));
        try w.print("{d} {d} 0.5 b#2 {d:.3} 0 0 {d:.3} 0 0\n", .{ f * 7, s, x, @max(0, drawn) });
    }
    const r = try analyze(std.testing.allocator, w.buffered());
    try std.testing.expectEqual(r.moving, r.changed);
    try std.testing.expect(!r.failed());
    try std.testing.expect(r.cv_mean < 0.05);
}
