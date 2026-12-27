//! include/drawclock.h: the frames' blend clock (drawclock.zig) for the C half (tb.c tb_FrameAlpha). One clock,
//! the game thread's.

const drawclock = @import("drawclock.zig");

var clock: drawclock.Clock = .{};

/// the alpha of a frame: the share of the way from the last step to the next it draws (drawclock.Frame names the
/// arguments); 1 when blend is 0
export fn drawclock_Alpha(
    now: u64,
    count_at: u64,
    owed: c_uint,
    since_step: c_uint,
    count_period: f64,
    counts_per_step: c_uint,
    serial: c_uint,
    blend: c_int,
) callconv(.c) f32 {
    return clock.next(.{
        .now = now,
        .count_at = count_at,
        .owed = owed,
        .since_step = since_step,
        .count_period = count_period,
        .counts_per_step = counts_per_step,
        .serial = serial,
        .blend = blend != 0,
    });
}
