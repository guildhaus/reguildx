//! The netsim's check of how smoothly a game draws its moving objects (tools/netsim.zig): a game started with
//! DRAWLOG=<n> writes drawlog-<pid>.log (include/netrec.h), a line per frame that draws the town or a cutscene's scene:
//! `<wall us> <steps> <alpha> <render us>` and, per object, ` <kind>:<name>#<birth> <tick x y z> <drawn x y z>`, kind w
//! a walker's body, c its cart, a an animal, and ` s <x y z>` while a shadow of it is shown: the place that shadow was
//! projected for, which must be the drawn one. The header may go on with ` v <x y z> <mode>`, the camera's place and
//! what moves it: f a flight, t the last step (a script's cut), s the scroll, e the height's easing, - nothing; then,
//! in the town, ` e <water> <particle>`, the effects: the shown water's first wave phase (`-` without water) and the
//! first particle drawn between two ticks, `<system>:<index> <tick x y z> <drawn x y z>` (`-` without one).
//!
//! An object moves at a frame when its tick place at the frame's step differs from the one at the step before,
//! known when a frame of that step logged it (a frame that ran more than one step since the last has none, and is
//! not judged). Over the frames in which an object moves, after a frame that logged it too, per kind:
//! - the share in which its drawn place changes;
//! - that the drawn place never goes back along its way: within a step, its share of the step's tick move never
//!   falls (from one step to the next the way goes on, also where it turns);
//! - that it lies on the segment from the step before's tick place to the step's;
//! - the coefficient of variation of the drawn progress' rate from frame to frame (zeros included), per object: the
//!   progress is the step plus the drawn place's share of the step's tick move, its rate that per wall time, so
//!   drawing that keeps up with the wall clock gives 0 whatever the object's speed and the frames' timing, drawing
//!   at the ticks about 1 at two frames a tick.
//! The camera, by what moves it: the share of its frames in which its place changes, its distance per wall time,
//! the median distance and wall time of a run of frames moved so (the runs at the log's ends left out; a run that
//! another move of the game's ends or prolongs does not shift the median) and how evenly
//! it moves: the mean change of its rate from one frame to the next, relative to their mean (0 even, about 2 when
//! every other frame stands). A move longer than `camera_jump` in one frame is a cut, counted apart.
//!
//! A walker may go on with ` m <anim> <frame> <next> <share>`, its main vertex animation's phase at the tick (the key
//! frames and the share of the way between them), and ` <frame> <next> <share>` as the frame drew it. Over the frames
//! of a step whose tick phase moved on from the step before's, after a frame that drew the same animation: the share
//! in which the drawn phase changes; and it fails a drawn phase that goes back within a step: a share that falls
//! within one segment, or a segment that is not the next one on.
//!
//! The effects: the share of the frames, after a frame that logged it too, in which the water's phase changes, and
//! the share in which the same particle's drawn place changes, beside that in which its tick place does.
//!
//! A jump (a step's move along the ground longer than `snap_distance`, or a tick place that changes without a step: a
//! body placed by a message) is no movement: its frame must draw the tick place exactly. A line the game did not end
//! (its log cut off at the end of the run) is left out.

const std = @import("std");
const Allocator = std.mem.Allocator;

/// a step's move along the ground (x, z) longer than this is a jump, drawn at once: src/zig/drawblend.zig max_move
pub const snap_distance: f32 = 16;
const camera_runs_max = 256;
/// a camera's move in one frame longer than this is a jump (a cut to another view), no movement
pub const camera_jump: f32 = 200;
/// the log's coordinates have three decimals
const eps: f32 = 0.01;
/// the water's phase has five decimals, a particle's coordinates four
const water_eps: f32 = 0.00002;
const particle_eps: f32 = 0.0002;
/// an object's coefficient of variation counts from this many moving frames
const cv_min_frames = 20;

const Vec = [3]f32;

pub const Kind = enum(u2) {
    walker,
    cart,
    animal,

    fn of(key: []const u8) Kind {
        if (key.len < 2 or key[1] != ':') return .walker;
        return switch (key[0]) {
            'c' => .cart,
            'a' => .animal,
            else => .walker,
        };
    }

    fn plural(k: Kind) []const u8 {
        return switch (k) {
            .walker => "walkers",
            .cart => "carts",
            .animal => "animals",
        };
    }
};

pub const KindReport = struct {
    objects: usize = 0,
    moving: usize = 0,
    changed: usize = 0,
    backwards: usize = 0,
    off_segment: usize = 0,
    jumps: usize = 0,
    jump_misses: usize = 0,
    /// the frames that show the object's shadow, and those whose shadow is not at the drawn place
    shadows: usize = 0,
    shadow_misses: usize = 0,
    /// the frames of a running vertex animation, those whose drawn phase changed and those whose went back
    anim_frames: usize = 0,
    anim_changed: usize = 0,
    anim_back: usize = 0,
    /// the longest step's tick move drawn as a movement, and the shortest jump
    longest_move: f32 = 0,
    shortest_jump: f32 = 0,
    /// the objects' coefficients of variation: their count, mean (weighted by moving frames), least and most
    cv_objects: usize = 0,
    cv_mean: f64 = 0,
    cv_min: f64 = 0,
    cv_max: f64 = 0,

    fn failed(r: KindReport) bool {
        return r.backwards > 0 or r.off_segment > 0 or r.jump_misses > 0 or r.shadow_misses > 0 or r.anim_back > 0;
    }
};

pub const CameraMode = enum(u2) {
    flight,
    scroll,
    ease,
    tick,

    fn of(c: u8) ?CameraMode {
        return switch (c) {
            'f' => .flight,
            's' => .scroll,
            'e' => .ease,
            't' => .tick,
            else => null,
        };
    }

    fn name(m: CameraMode) []const u8 {
        return switch (m) {
            .flight => "flights",
            .scroll => "scrolls",
            .ease => "height easings",
            .tick => "moves by the steps",
        };
    }
};

pub const CameraReport = struct {
    frames: usize = 0,
    changed: usize = 0,
    jumps: usize = 0,
    distance: f64 = 0,
    us: u64 = 0,
    /// the runs of frames moved so, whole ones only: their count, and the distance and wall time of the first
    /// `camera_runs_max`
    runs: usize = 0,
    run_distance: [camera_runs_max]f64 = undefined,
    run_us: [camera_runs_max]f64 = undefined,

    /// the relative changes of the rate between two frames of a run: their count and sum
    rate_changes: usize = 0,
    rate_change_sum: f64 = 0,

    fn median(c: *const CameraReport, comptime field: []const u8) f64 {
        const n = @min(c.runs, camera_runs_max);
        if (n == 0) return 0;
        var v = @field(c, field);
        std.mem.sort(f64, v[0..n], {}, std.sort.asc(f64));
        return if (n % 2 == 1) v[n / 2] else (v[n / 2 - 1] + v[n / 2]) / 2;
    }
};

pub const Report = struct {
    frames: usize = 0,
    /// wall µs from the first frame to the last
    span_us: u64 = 0,
    /// frames by the steps run since the frame before: none, one, more
    no_step: usize = 0,
    one_step: usize = 0,
    more_steps: usize = 0,
    /// the 3D drawing's wall time per frame, Âµs
    render_us_mean: f64 = 0,
    kinds: [3]KindReport = @splat(.{}),
    camera: [4]CameraReport = @splat(.{}),
    /// the frames that logged the water after a frame that did, and those whose phase changed
    water_frames: usize = 0,
    water_changed: usize = 0,
    /// the frames that logged the particle the frame before logged, those whose drawn place and tick place changed
    particle_frames: usize = 0,
    particle_changed: usize = 0,
    particle_tick_changed: usize = 0,

    pub fn failed(r: Report) bool {
        for (r.kinds) |k| if (k.failed()) return true;
        return false;
    }
};

/// a vertex animation's phase: the animation, its key frames and the share of the way between them
const Phase = struct {
    anim: u64,
    from: i32,
    to: i32,
    share: f32,

    fn same(a: Phase, b: Phase) bool {
        return a.anim == b.anim and a.from == b.from and a.to == b.to and @abs(a.share - b.share) <= anim_eps;
    }
};

/// the log's shares have four decimals
const anim_eps: f32 = 0.0002;

fn parsePhase(it: *std.mem.TokenIterator(u8, .scalar), anim: u64) ?Phase {
    const from = std.fmt.parseInt(i32, it.peek() orelse return null, 10) catch return null;
    _ = it.next();
    const to = std.fmt.parseInt(i32, it.next() orelse return null, 10) catch return null;
    const share = std.fmt.parseFloat(f32, it.next() orelse return null) catch return null;
    return .{ .anim = anim, .from = from, .to = to, .share = share };
}

const Object = struct {
    kind: Kind,
    serial: u32,
    tick: Vec,
    /// the tick place at the step before `serial`, null when no frame logged it
    before: ?Vec,
    drawn: Vec,
    frame: usize,
    /// the drawn place's share of the step's tick move at the last judged frame, that frame's step (the progress) and
    /// its wall time
    share: f32 = 0,
    share_serial: ?u32 = null,
    share_us: u64 = 0,
    n: usize = 0,
    sum: f64 = 0,
    sum_sq: f64 = 0,
    /// the vertex animation: the tick phase at anim_serial, whether it moved on from the step before's, and the
    /// last drawn phase, its frame and step
    anim_serial: ?u32 = null,
    anim_tick: ?Phase = null,
    anim_moved: bool = false,
    anim_drawn: ?Phase = null,
    anim_frame: usize = 0,
    anim_drawn_serial: u32 = 0,
};

fn judgeAnim(k: *KindReport, w: *Object, serial: u32, frame: usize, tick: ?Phase, drawn: ?Phase) void {
    const t = tick orelse {
        w.anim_tick = null;
        w.anim_drawn = null;
        return;
    };
    if (w.anim_serial != serial) {
        w.anim_moved = if (w.anim_tick) |b|
            w.anim_serial.? + 1 == serial and b.anim == t.anim and !b.same(t)
        else
            false;
        w.anim_serial = serial;
        w.anim_tick = t;
    }
    const d = drawn orelse {
        w.anim_drawn = null;
        return;
    };
    if (w.anim_drawn) |p| if (w.anim_frame + 1 == frame and p.anim == d.anim) {
        if (w.anim_moved) {
            k.anim_frames += 1;
            if (!p.same(d)) k.anim_changed += 1;
        }
        if (w.anim_drawn_serial == serial) {
            if (p.from == d.from and p.to == d.to) {
                if (d.share < p.share - anim_eps) k.anim_back += 1;
            } else if (p.to != d.from) k.anim_back += 1;
        }
    };
    w.anim_drawn = d;
    w.anim_frame = frame;
    w.anim_drawn_serial = serial;
}

fn sub(a: Vec, b: Vec) Vec {
    return .{ a[0] - b[0], a[1] - b[1], a[2] - b[2] };
}

fn dot(a: Vec, b: Vec) f32 {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

fn len(a: Vec) f32 {
    return @sqrt(dot(a, a));
}

fn ground(a: Vec) f32 {
    return @sqrt(a[0] * a[0] + a[2] * a[2]);
}

/// the share of the way from a to b nearest to p, 0 .. 1
fn segmentShare(p: Vec, a: Vec, b: Vec) f32 {
    const ab = sub(b, a);
    const l2 = dot(ab, ab);
    return if (l2 == 0) 0 else std.math.clamp(dot(sub(p, a), ab) / l2, 0, 1);
}

/// the distance of p from the segment a..b
fn segmentDistance(p: Vec, a: Vec, b: Vec) f32 {
    const ab = sub(b, a);
    const t = segmentShare(p, a, b);
    return len(sub(p, .{ a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t }));
}

fn parseVec(it: *std.mem.TokenIterator(u8, .scalar)) ?Vec {
    var v: Vec = undefined;
    for (&v) |*c| c.* = std.fmt.parseFloat(f32, it.next() orelse return null) catch return null;
    return v;
}

/// the camera's run of frames moved by one mode
const CameraRun = struct {
    mode: ?CameraMode = null,
    /// whether the run began after the log's first frame
    whole: bool = false,
    distance: f64 = 0,
    us: u64 = 0,
    rate: ?f64 = null,
};

fn endRun(r: *Report, run: CameraRun) void {
    const m = run.mode orelse return;
    if (!run.whole) return;
    const c = &r.camera[@backingInt(m)];
    if (c.runs < camera_runs_max) {
        c.run_distance[c.runs] = run.distance;
        c.run_us[c.runs] = @floatFromInt(run.us);
    }
    c.runs += 1;
}

pub fn analyze(gpa: Allocator, text: []const u8) !Report {
    var r: Report = .{};
    var camera: ?Vec = null;
    var camera_us: u64 = 0;
    var run: CameraRun = .{};
    var objects: std.StringHashMapUnmanaged(Object) = .empty;
    defer objects.deinit(gpa);
    var first_us: ?u64 = null;
    var last_serial: ?u32 = null;
    var render_sum: f64 = 0;
    var water: ?f32 = null;
    var particle_key: [32]u8 = undefined;
    var particle_key_len: usize = 0;
    var particle: ?[2]Vec = null;
    const ended = if (std.mem.lastIndexOfScalar(u8, text, '\n')) |i| text[0 .. i + 1] else "";
    var lines = std.mem.splitScalar(u8, ended, '\n');
    while (lines.next()) |raw| {
        var it = std.mem.tokenizeScalar(u8, std.mem.trimEnd(u8, raw, "\r"), ' ');
        const us = std.fmt.parseInt(u64, it.next() orelse continue, 10) catch continue;
        const serial = std.fmt.parseInt(u32, it.next() orelse continue, 10) catch continue;
        _ = it.next() orelse continue;
        const render_us = std.fmt.parseInt(u32, it.next() orelse continue, 10) catch continue;
        r.frames += 1;
        render_sum += @floatFromInt(render_us);
        const frame = r.frames;
        if (first_us == null) first_us = us;
        r.span_us = us - first_us.?;
        if (last_serial) |l| {
            if (serial == l) r.no_step += 1 else if (serial == l + 1) r.one_step += 1 else r.more_steps += 1;
        }
        last_serial = serial;
        if (it.peek()) |t| if (std.mem.eql(u8, t, "v")) {
            _ = it.next();
            const place = parseVec(&it) orelse continue;
            const mode_text: []const u8 = it.next() orelse "-";
            const mode = CameraMode.of(mode_text[0]);
            if (mode != run.mode) {
                endRun(&r, run);
                run = .{ .mode = mode, .whole = camera != null };
            }
            camera: {
                const before = camera orelse break :camera;
                const m = mode orelse break :camera;
                const c = &r.camera[@backingInt(m)];
                const d: f64 = len(sub(place, before));
                const dt = us - camera_us;
                if (d > camera_jump) {
                    c.jumps += 1;
                    run.rate = null;
                    break :camera;
                }
                c.frames += 1;
                if (d > eps) c.changed += 1;
                c.distance += d;
                c.us += dt;
                run.distance += d;
                run.us += dt;
                if (dt > 0) {
                    const rate = d / @as(f64, @floatFromInt(dt));
                    if (run.rate) |last| if (rate + last > 0) {
                        c.rate_changes += 1;
                        c.rate_change_sum += @abs(rate - last) / ((rate + last) / 2);
                    };
                    run.rate = rate;
                }
            }
            camera = place;
            camera_us = us;
        };
        if (it.peek()) |t| if (std.mem.eql(u8, t, "e")) {
            _ = it.next();
            const w = it.next() orelse continue;
            const phase: ?f32 = std.fmt.parseFloat(f32, w) catch null;
            if (phase) |now| if (water) |was| {
                r.water_frames += 1;
                if (@abs(now - was) > water_eps) r.water_changed += 1;
            };
            water = phase;
            const key = it.next() orelse continue;
            if (std.mem.eql(u8, key, "-") or key.len > particle_key.len) {
                particle = null;
            } else {
                const tick = parseVec(&it) orelse continue;
                const drawn = parseVec(&it) orelse continue;
                if (particle) |was| if (std.mem.eql(u8, key, particle_key[0..particle_key_len])) {
                    r.particle_frames += 1;
                    if (len(sub(drawn, was[1])) > particle_eps) r.particle_changed += 1;
                    if (len(sub(tick, was[0])) > particle_eps) r.particle_tick_changed += 1;
                };
                @memcpy(particle_key[0..key.len], key);
                particle_key_len = key.len;
                particle = .{ tick, drawn };
            }
        };
        while (it.next()) |key| {
            const tick = parseVec(&it) orelse break;
            const drawn = parseVec(&it) orelse break;
            const kind = Kind.of(key);
            if (it.peek()) |t| if (std.mem.eql(u8, t, "s")) {
                _ = it.next();
                const shadow = parseVec(&it) orelse break;
                r.kinds[@backingInt(kind)].shadows += 1;
                if (len(sub(shadow, drawn)) > eps) r.kinds[@backingInt(kind)].shadow_misses += 1;
            };
            var anim_tick: ?Phase = null;
            var anim_drawn: ?Phase = null;
            if (it.peek()) |t| if (std.mem.eql(u8, t, "m")) {
                _ = it.next();
                const anim = std.hash.Wyhash.hash(0, it.next() orelse break);
                anim_tick = parsePhase(&it, anim) orelse break;
                anim_drawn = parsePhase(&it, anim);
            };
            const k = &r.kinds[@backingInt(kind)];
            const e = try objects.getOrPut(gpa, key);
            if (e.found_existing) judgeAnim(k, e.value_ptr, serial, frame, anim_tick, anim_drawn);
            if (!e.found_existing) {
                k.objects += 1;
                e.value_ptr.* = .{
                    .kind = kind,
                    .serial = serial,
                    .tick = tick,
                    .before = null,
                    .drawn = drawn,
                    .frame = frame,
                };
                judgeAnim(k, e.value_ptr, serial, frame, anim_tick, anim_drawn);
                continue;
            }
            const w = e.value_ptr;
            const follows = w.frame + 1 == frame;
            var jumped = false;
            var jump_len: f32 = 0;
            if (serial != w.serial) {
                w.before = if (serial == w.serial + 1) w.tick else null;
                w.serial = serial;
                w.tick = tick;
                if (w.before) |b| {
                    jump_len = ground(sub(tick, b));
                    jumped = jump_len > snap_distance;
                }
            } else if (len(sub(tick, w.tick)) > eps) {
                jump_len = len(sub(tick, w.tick));
                w.tick = tick;
                jumped = true;
            }
            defer {
                w.drawn = drawn;
                w.frame = frame;
            }
            if (jumped) {
                // the frames of this step after the jump stand at its tick place
                w.before = tick;
                k.jumps += 1;
                if (k.jumps == 1 or jump_len < k.shortest_jump) k.shortest_jump = jump_len;
                if (len(sub(drawn, tick)) > eps) k.jump_misses += 1;
                continue;
            }
            const b = w.before orelse continue;
            const travel = sub(tick, b);
            const travel_len = len(travel);
            if (travel_len <= eps or !follows) continue;
            k.moving += 1;
            k.longest_move = @max(k.longest_move, travel_len);
            const step_len = len(sub(drawn, w.drawn));
            if (step_len > eps) k.changed += 1;
            const share = segmentShare(drawn, b, tick);
            if (w.share_serial == serial and (share - w.share) * travel_len < -eps) k.backwards += 1;
            if (segmentDistance(drawn, b, tick) > eps) k.off_segment += 1;
            if (w.share_serial) |last| if (serial - last <= 1 and us > w.share_us) {
                const progress: f64 = @as(f64, @floatFromInt(serial - last)) + share - w.share;
                const rate = progress / @as(f64, @floatFromInt(us - w.share_us));
                w.n += 1;
                w.sum += rate;
                w.sum_sq += rate * rate;
            };
            w.share = share;
            w.share_serial = serial;
            w.share_us = us;
        }
    }
    if (r.frames > 0) r.render_us_mean = render_sum / @as(f64, @floatFromInt(r.frames));
    var weighted: [3]f64 = @splat(0);
    var weights: [3]f64 = @splat(0);
    var vit = objects.valueIterator();
    while (vit.next()) |w| {
        if (w.n < cv_min_frames or w.sum == 0) continue;
        const i = @backingInt(w.kind);
        const k = &r.kinds[i];
        const n: f64 = @floatFromInt(w.n);
        const mean = w.sum / n;
        const cv = @sqrt(@max(0, w.sum_sq / n - mean * mean)) / mean;
        if (k.cv_objects == 0 or cv < k.cv_min) k.cv_min = cv;
        if (k.cv_objects == 0 or cv > k.cv_max) k.cv_max = cv;
        k.cv_objects += 1;
        weighted[i] += cv * n;
        weights[i] += n;
    }
    for (&r.kinds, 0..) |*k, i| if (weights[i] > 0) {
        k.cv_mean = weighted[i] / weights[i];
    };
    return r;
}

fn percent(part: usize, whole: usize) f64 {
    return if (whole == 0) 0 else @as(f64, @floatFromInt(part)) * 100 / @as(f64, @floatFromInt(whole));
}

/// the report's lines, each after `prefix`
pub fn write(out: *std.Io.Writer, prefix: []const u8, r: Report) !void {
    const secs = @as(f64, @floatFromInt(r.span_us)) / 1e6;
    try out.print("{s}{d} frames drawn ({d:.1} a second; after the frame before: no step {d:.1}%, one {d:.1}%, " ++
        "more {d:.1}%), the 3D drawing {d:.0} us a frame\n", .{
        prefix,
        r.frames,
        if (secs > 0) @as(f64, @floatFromInt(r.frames)) / secs else 0,
        percent(r.no_step, r.frames -| 1),
        percent(r.one_step, r.frames -| 1),
        percent(r.more_steps, r.frames -| 1),
        r.render_us_mean,
    });
    for (r.camera, 0..) |c, i| {
        if (c.frames == 0) continue;
        const us_f: f64 = @floatFromInt(c.us);
        try out.print("{s}the camera's {s}: frames {d}, its place changed in {d:.1}%, {d:.1} units a second; " ++
            "{d} whole, each {d:.1} units in {d:.0} ms; the rate's change from frame to frame {d:.3}; jumps {d}\n", .{
            prefix,
            @as(CameraMode, @fromBackingInt(@intCast(i))).name(),
            c.frames,
            percent(c.changed, c.frames),
            if (c.us > 0) c.distance / us_f * 1e6 else 0,
            c.runs,
            c.median("run_distance"),
            c.median("run_us") / 1e3,
            if (c.rate_changes > 0) c.rate_change_sum / @as(f64, @floatFromInt(c.rate_changes)) else 0,
            c.jumps,
        });
    }
    if (r.water_frames > 0 or r.particle_frames > 0) {
        try out.print("{s}the effects: the water's frames {d}, its phase changed in {d:.1}%; a particle's frames " ++
            "{d}, its drawn place changed in {d:.1}% (its tick place in {d:.1}%)\n", .{
            prefix,
            r.water_frames,
            percent(r.water_changed, r.water_frames),
            r.particle_frames,
            percent(r.particle_changed, r.particle_frames),
            percent(r.particle_tick_changed, r.particle_frames),
        });
    }
    for (r.kinds, 0..) |k, i| if (k.anim_frames > 0 or k.anim_back > 0) {
        try out.print("{s}the {s}' animations: frames of a running phase {d}, drawn phase changed in {d:.1}%, " ++
            "back within a step {d}\n", .{
            prefix,
            @as(Kind, @fromBackingInt(@intCast(i))).plural(),
            k.anim_frames,
            percent(k.anim_changed, k.anim_frames),
            k.anim_back,
        });
    };
    for (r.kinds, 0..) |k, i| {
        try out.print("{s}{d} {s}: moving frames {d}, drawn place changed in {d:.1}%, backwards {d}, off the " ++
            "segment {d}; drawn progress' rate's variation {d:.2} (least {d:.2}, most {d:.2}, {d} {s}); " ++
            "longest move " ++
            "{d:.2}; jumps {d} (shortest {d:.1}), not drawn at the tick {d}; shadows shown {d}, not at the drawn " ++
            "place {d}\n", .{
            prefix,                                           k.objects,
            @as(Kind, @fromBackingInt(@intCast(i))).plural(), k.moving,
            percent(k.changed, k.moving),                     k.backwards,
            k.off_segment,                                    k.cv_mean,
            k.cv_min,                                         k.cv_max,
            k.cv_objects,                                     @as(Kind, @fromBackingInt(@intCast(i))).plural(),
            k.longest_move,                                   k.jumps,
            k.shortest_jump,                                  k.jump_misses,
            k.shadows,                                        k.shadow_misses,
        });
    }
}

test "a walker drawn at its tick: half of the frames at twice the step rate change" {
    // two frames per step, the walker one unit a step along x
    var buf: [8192]u8 = undefined;
    var w: std.Io.Writer = .fixed(&buf);
    for (0..100) |f| {
        const s = f / 2;
        const x: f32 = @floatFromInt(s);
        try w.print("{d} {d} 1 900 w:sp_1#1 {d:.3} 0 0 {d:.3} 0 0\n", .{ f * 7000, s, x, x });
    }
    const r = try analyze(std.testing.allocator, w.buffered());
    const k = r.kinds[@backingInt(Kind.walker)];
    try std.testing.expectEqual(@as(usize, 100), r.frames);
    try std.testing.expectEqual(@as(usize, 1), k.objects);
    try std.testing.expectEqual(@as(usize, 98), k.moving);
    try std.testing.expectEqual(@as(usize, 49), k.changed);
    try std.testing.expect(!r.failed());
    try std.testing.expectApproxEqAbs(@as(f64, 1), k.cv_mean, 0.05);
    try std.testing.expectApproxEqAbs(@as(f64, 900), r.render_us_mean, 1e-9);
}

test "a drawn place behind the segment, backwards and a missed jump are found, by kind" {
    const text =
        \\0 1 1 0 c:a#1 0 0 0 0 0 0
        \\7 2 0.5 0 c:a#1 1 0 0 0.6 0 0
        \\14 2 0.7 0 c:a#1 1 0 0 0.4 0 0
        \\21 3 1 0 c:a#1 2 0 0 0.5 0 0
        \\28 4 1 0 c:a#1 100 0 0 50 0 0
        \\
    ++ "35 5 1 0 c:a#1 100 0 0 1"; // cut off at the end of the run
    const r = try analyze(std.testing.allocator, text);
    const k = r.kinds[@backingInt(Kind.cart)];
    try std.testing.expectEqual(@as(usize, 3), k.moving);
    try std.testing.expectEqual(@as(usize, 1), k.backwards);
    try std.testing.expectEqual(@as(usize, 1), k.off_segment);
    try std.testing.expectEqual(@as(usize, 1), k.jumps);
    try std.testing.expectEqual(@as(usize, 1), k.jump_misses);
    try std.testing.expectEqual(@as(usize, 0), r.kinds[@backingInt(Kind.walker)].objects);
    try std.testing.expect(r.failed());
}

test "interpolated drawing changes every frame, evenly" {
    var buf: [8192]u8 = undefined;
    var w: std.Io.Writer = .fixed(&buf);
    for (0..100) |f| {
        const s = f / 2;
        const x: f32 = @floatFromInt(s);
        const drawn = x - 0.5 + 0.5 * @as(f32, @floatFromInt(f % 2));
        try w.print("{d} {d} 0.5 0 a:b#2 {d:.3} 0 0 {d:.3} 0 0\n", .{ f * 7000, s, x, @max(0, drawn) });
    }
    const r = try analyze(std.testing.allocator, w.buffered());
    const k = r.kinds[@backingInt(Kind.animal)];
    try std.testing.expectEqual(k.moving, k.changed);
    try std.testing.expect(!r.failed());
    try std.testing.expect(k.cv_mean < 0.05);
    try std.testing.expectApproxEqAbs(@as(f32, 1), k.longest_move, 1e-6);
}

test "a shadow is judged against the drawn place" {
    const text =
        \\0 1 1 0 w:t#1 0 0 0 0 0 0 s 0 0 0
        \\7 2 0.5 0 w:t#1 2 0 0 1 0 0 s 1 0 0 w:u#2 5 0 5 5 0 5
        \\14 2 0.9 0 w:t#1 2 0 0 1.8 0 0 s 2 0 0 a:v#3 1 1 1 1 1 1 s 1 1 1
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    const k = r.kinds[@backingInt(Kind.walker)];
    try std.testing.expectEqual(@as(usize, 2), k.objects);
    try std.testing.expectEqual(@as(usize, 3), k.shadows);
    try std.testing.expectEqual(@as(usize, 1), k.shadow_misses);
    try std.testing.expectEqual(@as(usize, 1), r.kinds[@backingInt(Kind.animal)].shadows);
    try std.testing.expect(r.failed());
}

test "a drawn place that turns with its way at a step is no step back" {
    // one tick behind: the place goes on along x, then turns back along x at step 3
    const text =
        \\0 1 1 0 w:t#1 0 0 0 0 0 0
        \\7 2 0.5 0 w:t#1 2 0 0 1 0 0
        \\14 2 0.9 0 w:t#1 2 0 0 1.8 0 0
        \\21 3 0.3 0 w:t#1 0 0 0 1.4 0 0
        \\28 3 0.8 0 w:t#1 0 0 0 0.4 0 0
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    const k = r.kinds[@backingInt(Kind.walker)];
    try std.testing.expectEqual(@as(usize, 4), k.moving);
    try std.testing.expect(!r.failed());
}

test "the camera: a scroll that moves every other frame, and whole runs only" {
    const text =
        \\0 1 1 0 v 0 0 0 -
        \\7 1 1 0 v 0 0 0 s
        \\14 1 1 0 v 2 0 0 s
        \\21 1 1 0 v 2 0 0 s
        \\28 1 1 0 v 4 0 0 s
        \\35 1 1 0 v 4 0 0 -
        \\42 1 1 0 v 4 0 0 f
        \\49 1 1 0 v 900 0 0 f
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    const c = r.camera[@backingInt(CameraMode.scroll)];
    try std.testing.expectEqual(@as(usize, 4), c.frames);
    try std.testing.expectEqual(@as(usize, 2), c.changed);
    try std.testing.expectApproxEqAbs(@as(f64, 4), c.distance, 1e-9);
    try std.testing.expectEqual(@as(usize, 1), c.runs);
    try std.testing.expectApproxEqAbs(@as(f64, 28), c.median("run_us"), 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 2), c.rate_change_sum / @as(f64, @floatFromInt(c.rate_changes)), 1e-9);
    try std.testing.expectEqual(@as(usize, 0), r.camera[@backingInt(CameraMode.flight)].runs);
    try std.testing.expectEqual(@as(usize, 1), r.camera[@backingInt(CameraMode.flight)].jumps);
    try std.testing.expectEqual(@as(usize, 1), r.camera[@backingInt(CameraMode.flight)].frames);
}

test "the camera written by the steps: a cut is a jump, a frame of a step a frame" {
    const text =
        \\0 1 1 0 v 0 0 0 -
        \\7 2 1 0 v 900 0 0 t
        \\14 2 1 0 v 900 0 0 t
        \\21 3 1 0 v 903 0 0 t
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    const c = r.camera[@backingInt(CameraMode.tick)];
    try std.testing.expectEqual(@as(usize, 1), c.jumps);
    try std.testing.expectEqual(@as(usize, 2), c.frames);
    try std.testing.expectEqual(@as(usize, 1), c.changed);
}

test "a walker's animation phase: drawn between the ticks, and one that goes back" {
    const text =
        \\0 1 1 0 w:t#1 0 0 0 0 0 0 m a1 0 1 0.2000 0 1 0.2000
        \\7 2 0.3 0 w:t#1 0 0 0 0 0 0 m a1 0 1 0.6000 0 1 0.3200
        \\14 2 0.6 0 w:t#1 0 0 0 0 0 0 m a1 0 1 0.6000 0 1 0.4400
        \\21 3 0.2 0 w:t#1 0 0 0 0 0 0 m a1 1 2 0.1000 0 1 0.7000
        \\28 3 0.8 0 w:t#1 0 0 0 0 0 0 m a1 1 2 0.1000 1 2 0.0200
        \\35 3 0.9 0 w:t#1 0 0 0 0 0 0 m a1 1 2 0.1000 1 2 0.0100
        \\42 4 0.1 0 w:t#1 0 0 0 0 0 0 m a2 0 1 0.1000 0 1 0.1000
        \\49 4 0.5 0 w:t#1 0 0 0 0 0 0 m a2 0 1 0.1000
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    const k = r.kinds[@backingInt(Kind.walker)];
    try std.testing.expectEqual(@as(usize, 5), k.anim_frames);
    try std.testing.expectEqual(@as(usize, 5), k.anim_changed);
    try std.testing.expectEqual(@as(usize, 1), k.anim_back);
    try std.testing.expect(r.failed());
}

test "the effects: the water's phase and a particle drawn between the ticks" {
    const text =
        \\0 1 1 0 v 0 0 0 - e 0.10000 0:3 1 0 0 0.5000 0 0
        \\7 1 1 0 v 0 0 0 - e 0.10500 0:3 1 0 0 0.7500 0 0
        \\14 2 1 0 e 0.11000 0:3 2 0 0 1.2500 0 0 w:t#1 0 0 0 0 0 0
        \\21 2 1 0 e 0.11000 1:0 5 5 5 4 4 4
        \\28 3 1 0 e - -
        \\
    ;
    const r = try analyze(std.testing.allocator, text);
    try std.testing.expectEqual(@as(usize, 3), r.water_frames);
    try std.testing.expectEqual(@as(usize, 2), r.water_changed);
    try std.testing.expectEqual(@as(usize, 2), r.particle_frames);
    try std.testing.expectEqual(@as(usize, 2), r.particle_changed);
    try std.testing.expectEqual(@as(usize, 1), r.particle_tick_changed);
    try std.testing.expectEqual(@as(usize, 1), r.kinds[@backingInt(Kind.walker)].objects);
}
