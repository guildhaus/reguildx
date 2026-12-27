//! The share of the way from the last simulation step to the next that a frame draws (include/tb.h
//! tb_FrameAlpha): the frames of a display faster than the ticks draw the moving objects between their last two
//! tick states. Presentation only: it reads the wall clock, which the simulation never does.
//!
//! The timer stamps the counter at each tick it counts. The last step came at the count before the ones not taken
//! yet (owed) and those taken or dropped without a step (since_step: a paused clock, the slowed one's counts between
//! two advances, a wait for a turn), so it was due `owed + since_step` counts before the last stamp.

const std = @import("std");

/// One frame's clock, in the units of a counter (QueryPerformanceCounter's).
pub const Frame = struct {
    /// the counter now
    now: u64,
    /// the counter at the timer's last count
    count_at: u64,
    /// the counts after the last taken one
    owed: u32,
    /// the counts taken or dropped since the last that ran a step
    since_step: u32,
    /// the counter's units per count
    count_period: f64,
    /// the counts per step: 1, or 20 while the clock is slowed (tb_Slow)
    counts_per_step: u32,
    /// the steps run so far (tb_SimSteps)
    serial: u32,
    /// whether this frame may draw between two ticks; 1 otherwise
    blend: bool,
};

/// The alpha of the frames: it never goes back within one step, so a frame never draws a body behind the one
/// before it while the timer's counts jitter, the clock stands or the turns wait.
pub const Clock = struct {
    serial: u32 = 0,
    alpha: f32 = 1,

    pub fn next(self: *Clock, f: Frame) f32 {
        var a: f32 = if (f.blend) share(f) else 1;
        if (f.serial == self.serial and a < self.alpha) a = self.alpha;
        self.serial = f.serial;
        self.alpha = a;
        return a;
    }
};

/// the way from the last step to the next, 0 .. 1
pub fn share(f: Frame) f32 {
    const period = f.count_period * @as(f64, @floatFromInt(f.counts_per_step));
    if (!(period > 0)) return 1;
    const since_stamp: f64 = @floatFromInt(@as(i64, @bitCast(f.now -% f.count_at)));
    const back = @as(f64, @floatFromInt(@as(u64, f.owed) + f.since_step)) * f.count_period;
    return @floatCast(std.math.clamp((since_stamp + back) / period, 0, 1));
}

// ---- tests: a made-up timer and frames -------------------------------------------------------------------------

const testing = std.testing;
/// a counter of 10 MHz, a count every 14 ms
const unit_per_ms: f64 = 10_000;
const count_units: u64 = 140_000;
const frame_cap = 8;

const Sim = struct {
    clock: Clock = .{},
    /// counts the timer made, taken, and dropped (a carry cleared while a turn waits)
    made: u64 = 0,
    taken: u64 = 0,
    dropped: u64 = 0,
    serial: u32 = 0,
    since_step: u32 = 0,

    /// a frame at the counter value now: the due counts are taken (at most frame_cap), each running a step unless
    /// the clock is paused; while a turn waits, none is taken and the counts beyond are dropped
    fn frame(s: *Sim, now: u64, paused: bool, stalled: bool) f32 {
        s.made = now / count_units;
        var due = s.made - s.taken - s.dropped;
        if (stalled) {
            s.dropped += due;
            s.since_step += @intCast(due);
            due = 0;
        }
        const n = @min(due, frame_cap);
        s.taken += n;
        if (paused) s.since_step += @intCast(n) else if (n > 0) {
            s.serial += @intCast(n);
            s.since_step = 0;
        }
        return s.clock.next(.{
            .now = now,
            .count_at = s.made * count_units,
            .owed = @intCast(s.made - s.taken - s.dropped),
            .since_step = s.since_step,
            .count_period = @floatFromInt(count_units),
            .counts_per_step = 1,
            .serial = s.serial,
            .blend = true,
        });
    }
};

/// frames at hz for ms: alpha rises within each step and the drawn place (the last step's tick plus alpha) follows
/// the wall clock one tick behind, so the drawn steps are as even as the frames
fn checkSteady(hz: f64) !void {
    var s: Sim = .{};
    const frame_units = unit_per_ms * 1000.0 / hz;
    var last_serial: u32 = 0;
    var last_alpha: f32 = 0;
    var k: u64 = 1;
    while (k < 2000) : (k += 1) {
        const now: u64 = @intFromFloat(@as(f64, @floatFromInt(k)) * frame_units);
        const a = s.frame(now, false, false);
        try testing.expect(a >= 0 and a <= 1);
        if (s.serial == last_serial) try testing.expect(a >= last_alpha);
        const drawn = @as(f64, @floatFromInt(s.serial)) - 1 + a;
        const wall = @as(f64, @floatFromInt(now)) / @as(f64, @floatFromInt(count_units)) - 1;
        if (s.serial > 0) try testing.expectApproxEqAbs(wall, drawn, 1e-6);
        last_serial = s.serial;
        last_alpha = a;
    }
}

test "alpha follows the wall clock at 144, 60 and 165 Hz" {
    try checkSteady(144);
    try checkSteady(60);
    try checkSteady(165);
}

test "alpha rises to 1 and holds while the clock is paused" {
    var s: Sim = .{};
    var t: u64 = 0;
    while (t < 20 * count_units) : (t += count_units / 2) _ = s.frame(t + 1, false, false);
    const serial = s.serial;
    var reached = false;
    var last: f32 = 0;
    while (t < 60 * count_units) : (t += count_units / 3) {
        const a = s.frame(t + 1, true, false);
        try testing.expectEqual(serial, s.serial);
        try testing.expect(a >= last);
        if (reached) try testing.expectEqual(@as(f32, 1), a);
        reached = reached or a == 1;
        last = a;
    }
    try testing.expect(reached);
}

test "alpha holds at 1 while a turn waits, and starts over at the next step" {
    var s: Sim = .{};
    var t: u64 = 0;
    while (t < 20 * count_units) : (t += count_units / 2) _ = s.frame(t + 1, false, false);
    var last: f32 = 0;
    const stall_end = t + 10 * count_units;
    while (t < stall_end) : (t += count_units / 4) {
        const a = s.frame(t + 1, false, true);
        try testing.expect(a >= last);
        last = a;
    }
    try testing.expectEqual(@as(f32, 1), last);
    const serial = s.serial;
    const a = s.frame(t + count_units / 4, false, false);
    try testing.expect(s.serial > serial);
    try testing.expectApproxEqAbs(@as(f32, 0.25), a, 1e-3);
}

test "a catch-up frame draws its last step whole" {
    var s: Sim = .{};
    _ = s.frame(count_units * 3 + 1, false, false);
    // 20 counts due, 8 taken: the step drawn is 12 counts behind
    try testing.expectEqual(@as(f32, 1), s.frame(count_units * 23 + count_units / 2, false, false));
    try testing.expectEqual(@as(u32, 11), s.serial);
    try testing.expectEqual(@as(f32, 1), s.frame(count_units * 23 + count_units * 3 / 4, false, false));
    _ = s.frame(count_units * 24, false, false);
    // caught up: the frame a quarter of a count after the last
    try testing.expectApproxEqAbs(@as(f32, 0.25), s.frame(count_units * 24 + count_units / 4, false, false), 1e-3);
}

test "a frame that does not blend draws 1, and alpha stays 1 for the rest of that step" {
    var c: Clock = .{};
    const f: Frame = .{
        .now = 1000,
        .count_at = 1000,
        .owed = 0,
        .since_step = 0,
        .count_period = 1000,
        .counts_per_step = 1,
        .serial = 5,
        .blend = false,
    };
    try testing.expectEqual(@as(f32, 1), c.next(f));
    var g = f;
    g.blend = true;
    g.now = 1100;
    try testing.expectEqual(@as(f32, 1), c.next(g));
    g.serial = 6;
    try testing.expectApproxEqAbs(@as(f32, 0.1), c.next(g), 1e-6);
}

test "the slowed clock spreads a step over its 20 counts" {
    const f: Frame = .{
        .now = 5000,
        .count_at = 5000,
        .owed = 1,
        .since_step = 4,
        .count_period = 1000,
        .counts_per_step = 20,
        .serial = 1,
        .blend = true,
    };
    try testing.expectApproxEqAbs(@as(f32, 0.25), share(f), 1e-6);
}
