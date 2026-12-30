//! include/simrng.h: the World's generators (world/simrng.zig, simrng_Generators) for the C half, on the game
//! thread (the simulation runs there only).

const std = @import("std");
const world = @import("world");
const simrng = world.simrng;

/// the host's tests have no game to hold the World: their own records
var test_generators: simrng.Generators = .{};
var test_walk: world.CandidateWalk = std.mem.zeroes(world.CandidateWalk);
const generators = if (@import("builtin").is_test) &test_generators else world.generators;
const sim = &generators.simulation;
const walk = if (@import("builtin").is_test) &test_walk else world.get(world.global("ahm_CandidateWalk"));

/// seeds the generator (every machine with the same value: the mission mode message's seed); the AI's streams start
/// unseeded, so that they take their seeds from this sequence
export fn simrng_Seed(seed: c_uint) callconv(.c) void {
    sim.seed(seed);
    generators.aiReset();
}

/// part k's stream; null for a number that names no part
fn aiStream(k: c_int) ?*simrng.Stream {
    if (k < 0) return null;
    return generators.aiStream(@intCast(k));
}

/// the stream of the AI's part k seeded, if it is not yet, from the generator's state (read, not drawn)
export fn simrng_AiBegin(k: c_int) callconv(.c) void {
    if (k < 0 or k >= simrng.ai_parts) return;
    _ = generators.aiBegin(@intCast(k), sim.pcg);
}

/// rand() on part k's stream
export fn simrng_AiRand(k: c_int) callconv(.c) c_int {
    const s = aiStream(k) orelse return 0;
    return s.rand();
}

/// util_Random(n) on part k's stream: below n, 0 for n == 0
export fn simrng_AiRandom(k: c_int, n: c_ushort) callconv(.c) c_int {
    const s = aiStream(k) orelse return 0;
    return s.generator.random(n);
}

/// util_RandomF on part k's stream: in [0, 1)
export fn simrng_AiRandomF(k: c_int) callconv(.c) f32 {
    const s = aiStream(k) orelse return 0;
    return s.generator.randomF();
}

/// part k's stream folded to 32 bits, 0 while it is unseeded (the checksum log)
export fn simrng_AiState(k: c_int) callconv(.c) c_uint {
    const s = aiStream(k) orelse return 0;
    return if (s.seeded) s.generator.pcg.digest() else 0;
}

/// the draws of part k's stream since its seed (the checksum log)
export fn simrng_AiDraws(k: c_int) callconv(.c) c_uint {
    const s = aiStream(k) orelse return 0;
    return s.generator.draws;
}

/// part k's stream for a save game (ls.c): PCG32's state and increment, its draws, whether it is seeded
export fn simrng_AiGet(k: c_int, state: *u64, inc: *u64, draws: *c_uint, seeded: *c_uint) callconv(.c) void {
    const s = aiStream(k) orelse return;
    state.* = s.generator.pcg.state;
    inc.* = s.generator.pcg.increment;
    draws.* = s.generator.draws;
    seeded.* = @intFromBool(s.seeded);
}

/// part k's stream as a save game holds it (simrng_AiGet's)
export fn simrng_AiSet(k: c_int, state: u64, inc: u64, draws: c_uint, seeded: c_uint) callconv(.c) void {
    const s = aiStream(k) orelse return;
    s.* = .{ .generator = .{ .pcg = .{ .state = state, .increment = inc }, .draws = draws }, .seeded = seeded != 0 };
}

/// every AI stream unseeded: a save without them
export fn simrng_AiReset() callconv(.c) void {
    generators.aiReset();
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
    return sim.pcg.digest();
}

/// the draws since the seed (the checksum log)
export fn simrng_Draws() callconv(.c) c_uint {
    return sim.draws;
}

/// the candidates' walk's generator seeded from the simulation generator's state, read and not drawn: a new game's
export fn simrng_WalkBegin() callconv(.c) void {
    walk.generator = .{ .pcg = simrng.Pcg32.init(sim.pcg.state, simrng.walk_stream), .draws = 0 };
}

/// the candidates' walk's generator seeded with seed: a save that holds only the original's seed word
export fn simrng_WalkSeed(seed: c_uint) callconv(.c) void {
    walk.generator = .{ .pcg = simrng.Pcg32.init(seed, simrng.walk_stream), .draws = 0 };
}

/// a number below n on the candidates' walk's generator, 0 for n == 0
export fn simrng_WalkRandom(n: c_ushort) callconv(.c) c_int {
    return walk.generator.random(n);
}

/// the whole state, for a save game (ls.c): PCG32's state and increment, and the draws
export fn simrng_Get(state: *u64, inc: *u64, draws: *c_uint) callconv(.c) void {
    state.* = sim.pcg.state;
    inc.* = sim.pcg.increment;
    draws.* = sim.draws;
}

/// the state a save game holds (simrng_Get's), in place of the seed's
export fn simrng_Set(state: u64, inc: u64, draws: c_uint) callconv(.c) void {
    sim.pcg = .{ .state = state, .increment = inc };
    sim.draws = draws;
}

test "the C layer draws from one generator" {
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

test "the AI's streams in the C layer: seeded at their begin, saved and set again, unseeded by a seed" {
    simrng_Seed(11);
    try std.testing.expectEqual(@as(c_uint, 0), simrng_AiState(1));
    simrng_AiBegin(1);
    try std.testing.expectEqual(@as(c_uint, 0), simrng_Draws());
    _ = simrng_AiRand(1);
    var state: u64 = undefined;
    var inc: u64 = undefined;
    var draws: c_uint = undefined;
    var seeded: c_uint = undefined;
    simrng_AiGet(1, &state, &inc, &draws, &seeded);
    const next = [_]c_int{ simrng_AiRandom(1, 500), simrng_AiRand(1) };
    const f = simrng_AiRandomF(1);
    simrng_AiReset();
    try std.testing.expectEqual(@as(c_uint, 0), simrng_AiDraws(1));
    simrng_AiSet(1, state, inc, draws, seeded);
    try std.testing.expectEqual(next[0], simrng_AiRandom(1, 500));
    try std.testing.expectEqual(next[1], simrng_AiRand(1));
    try std.testing.expectEqual(f, simrng_AiRandomF(1));
    try std.testing.expectEqual(@as(c_uint, 4), simrng_AiDraws(1));
    simrng_Seed(11);
    try std.testing.expectEqual(@as(c_uint, 0), simrng_AiDraws(1));
    // the same seed, the same stream
    simrng_AiBegin(1);
    _ = simrng_AiRand(1);
    try std.testing.expectEqual(next[0], simrng_AiRandom(1, 500));
    try std.testing.expectEqual(@as(c_int, 0), simrng_AiRand(simrng.ai_parts));
}

test "include/simrng.h names the AI's parts as simrng.zig counts them" {
    const h = @import("simrng_h");
    try std.testing.expectEqual(simrng.ai_parts, h.AI_PARTS);
}

test "the candidates' walk's generator: begun from the simulation's state without a draw, or seeded by a save's word" {
    simrng_Seed(21);
    simrng_WalkBegin();
    try std.testing.expectEqual(@as(c_uint, 0), simrng_Draws());
    const a = [_]c_int{ simrng_WalkRandom(100), simrng_WalkRandom(100) };
    simrng_WalkBegin();
    try std.testing.expectEqual(a[0], simrng_WalkRandom(100));
    try std.testing.expectEqual(a[1], simrng_WalkRandom(100));
    simrng_WalkSeed(7);
    const b = simrng_WalkRandom(1000);
    simrng_WalkSeed(7);
    try std.testing.expectEqual(b, simrng_WalkRandom(1000));
    try std.testing.expectEqual(@as(c_int, 0), simrng_WalkRandom(0));
}
