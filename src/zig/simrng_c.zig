//! include/simrng.h: the simulation's random generator (simrng.zig) for the C half. One generator, the game
//! thread's (the simulation runs there only).

const simrng = @import("simrng.zig");

var sim: simrng.Sim = .{};

/// seeds the generator (every machine with the same value: the mission mode message's seed)
export fn simrng_Seed(seed: c_uint) callconv(.c) void {
    sim.seed(seed);
}

/// a number below n, 0 for n == 0: util_Random's contract on the simulation's generator
export fn simrng_Random(n: c_ushort) callconv(.c) c_int {
    return sim.random(n);
}

/// a float in [0, 1): util_RandomF's use on the simulation's generator (util_RandomF reaches 1.0 itself)
export fn simrng_RandomF() callconv(.c) f32 {
    return sim.randomF();
}

/// the state folded to 32 bits (the checksum log)
export fn simrng_State() callconv(.c) c_uint {
    return sim.gen.digest();
}

/// the draws since the seed (the checksum log)
export fn simrng_Draws() callconv(.c) c_uint {
    return sim.draws;
}

/// the whole state, for a save game (ls.c): PCG32's state and increment, and the draws
export fn simrng_Get(state: *u64, inc: *u64, draws: *c_uint) callconv(.c) void {
    state.* = sim.gen.state;
    inc.* = sim.gen.inc;
    draws.* = sim.draws;
}

/// the state a save game holds (simrng_Get's), in place of the seed's
export fn simrng_Set(state: u64, inc: u64, draws: c_uint) callconv(.c) void {
    sim.gen = .{ .state = state, .inc = inc };
    sim.draws = draws;
}

test "the C layer draws from one generator" {
    const std = @import("std");
    simrng_Seed(5);
    const a = simrng_Random(100);
    const f = simrng_RandomF();
    simrng_Seed(5);
    try std.testing.expectEqual(a, simrng_Random(100));
    try std.testing.expectEqual(f, simrng_RandomF());
    try std.testing.expectEqual(@as(c_uint, 2), simrng_Draws());
    try std.testing.expectEqual(@as(c_int, 0), simrng_Random(0));
}

test "a saved state goes on as the generator did" {
    const std = @import("std");
    simrng_Seed(9);
    _ = simrng_Random(50);
    var state: u64 = undefined;
    var inc: u64 = undefined;
    var draws: c_uint = undefined;
    simrng_Get(&state, &inc, &draws);
    const next = [_]c_int{ simrng_Random(1000), simrng_Random(1000) };
    simrng_Seed(1);
    simrng_Set(state, inc, draws);
    try std.testing.expectEqual(next[0], simrng_Random(1000));
    try std.testing.expectEqual(next[1], simrng_Random(1000));
    try std.testing.expectEqual(@as(c_uint, 3), simrng_Draws());
}
