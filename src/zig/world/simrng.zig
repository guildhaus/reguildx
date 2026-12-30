//! The simulation's random generator, the port's own: part of the simulation state, so that every machine of a
//! network game draws the same numbers in the same order. The game's other generator, the C runtime's rand()
//! (src/rng.c, util_Random), stays for everything else: presentation (sounds, animations, the 3D scene, the
//! interface) and the decisions one machine makes alone.
//!
//! The rule for a draw (a call site of util_Random / util_RandomF / rand): it takes this generator when every
//! machine makes it, in the same order, from state that is the same everywhere, and its result changes the
//! simulation state: in the message handlers (cm_Handlers, run by every machine on the server's one order of
//! messages) and in what they run, but only on paths that every machine takes. It stays on rand() when one machine
//! makes it alone, or on a path chosen by state that differs between machines:
//!   - what one machine decides alone for its player (his windows): its results travel as messages;
//!   - the events (he_Evts) of the kinds that are not shared (he.h he_KindShared): each machine's display (the news
//!     boxes, the plague's reaper), made where their human plays (cm_ExLongMessage); a shared kind's records run in
//!     the events' region and draw from its stream;
//!   - presentation of any kind (the 3D scene and its models, sounds, the interface).
//! A draw that one machine makes alone must never take this generator: the others would not advance it, and every
//! later draw would differ (the checksum log's rng.simulation.* show it at once).
//!
//! A handler that seeds rand() from its message (util_Seed(m->seed): the creation of characters, crimes), and the
//! day's weather seeded from this generator's state (main.c main_EndRound), already draw the same numbers everywhere,
//! as long as nothing local draws in between; those stay.
//!
//! The seed: the same on every machine of a game. Every machine starts a network game from seed 0 (the city's
//! buildings draw their names while it loads); the host draws the game's seed (ai_nSeedMission, from the clock,
//! or the command line's SEED=<n>) and sends it with the mission mode (CMSYS_MISSION_MODE), whose handler seeds
//! this generator on every machine, the host's too; a replay (include/netrec.h) gets it from the recording. A
//! saved game takes the generator's state from the save (ls.c's state block; a save of the original's format or
//! of a build before it: seed 0). A new single player game sends its seed through its session as CMSYS_GAME_SEED
//! (from the clock, or SEED=; init_SetupNewGame), so that a recording holds it.
//!
//! The AI's streams (Generators, below) are generators of this kind of their own, one per part of the AI that runs
//! on every machine; inside such a part rand() and util_Random draw from its stream (src/rng.c).
//!
//! The generator: PCG32 (O'Neill, PCG-XSH-RR 64/32), a 64-bit LCG with a permuted 32-bit output: small, fast,
//! well defined on every platform, and its state is two integers that a save game or a checksum can take.

const std = @import("std");

/// PCG32: the reference generator of pcg-random.org (pcg32_srandom_r / pcg32_random_r).
pub const Pcg32 = extern struct {
    pub const c_name = "SIMPCG32";

    state: u64,
    increment: u64,

    const multiplier: u64 = 6364136223846793005;

    /// the generator of the reference's pcg32_srandom_r(seed, seq): seq picks one of 2^63 streams
    pub fn init(seed: u64, seq: u64) Pcg32 {
        var g: Pcg32 = .{ .state = 0, .increment = (seq << 1) | 1 };
        _ = g.next();
        g.state +%= seed;
        _ = g.next();
        return g;
    }

    pub fn next(g: *Pcg32) u32 {
        const old = g.state;
        g.state = old *% multiplier +% g.increment;
        const xorshifted: u32 = @truncate(((old >> 18) ^ old) >> 27);
        const rot: u5 = @intCast(old >> 59);
        return std.math.rotr(u32, xorshifted, rot);
    }

    /// a number below n, 0 for n == 0 (util_Random's contract), by multiply and shift (Lemire): no division and
    /// a bias below n / 2^32
    pub fn below(g: *Pcg32, n: u32) u32 {
        return @intCast((@as(u64, g.next()) * n) >> 32);
    }

    /// a float in [0, 1): 24 random bits, exactly representable
    pub fn float01(g: *Pcg32) f32 {
        return @as(f32, @floatFromInt(g.next() >> 8)) * (1.0 / 16777216.0);
    }

    /// the state folded to 32 bits, for the checksum log
    pub fn digest(g: Pcg32) u32 {
        const h = g.state ^ (g.increment *% 0x9e3779b97f4a7c15);
        return @truncate(h ^ (h >> 32));
    }
};

/// the stream of the simulation's generator: fixed, the seed alone makes a game's numbers
pub const stream: u64 = 0x52475853; // "RGXS"
/// the alchemist candidates' walk's (candidate_walk.zig), apart from the simulation's
pub const walk_stream: u64 = 0x52475857; // "RGXW"

/// A generator and the count of its draws (the checksum log shows both).
pub const Generator = extern struct {
    pub const c_name = "SIMGENERATOR";

    pcg: Pcg32 = Pcg32.init(0, stream),
    draws: u32 = 0,

    pub fn seed(g: *Generator, v: u32) void {
        g.pcg = Pcg32.init(v, stream);
        g.draws = 0;
    }

    pub fn random(g: *Generator, n: u16) u16 {
        g.draws +%= 1;
        return @intCast(g.pcg.below(n));
    }

    pub fn randomF(g: *Generator) f32 {
        g.draws +%= 1;
        return g.pcg.float01();
    }
};

/// rand()'s range: RAND_MAX of the C runtime is 0x7fff
const rand_bits = 15;

/// The AI's streams (docs/lockstep.md, the generators): a part of the AI that runs on every machine draws from
/// its stream (rand(), util_Random and util_RandomF inside ai_SharedBegin's region, src/rng.c), not from the
/// machine's own rand(). One per part (include/aishared.h AI_PART_*). A stream is seeded at its first use from the
/// simulation generator's state, read and not drawn (as the animals', anm.c), so that every machine seeds it alike
/// and the simulation's own draws stay as they were.
pub const ai_parts = 4;
/// the streams' PCG sequences: ai_stream_base + the part, apart from the simulation's `stream`
pub const ai_stream_base: u64 = 0x52475841; // "RGXA"

pub const Stream = extern struct {
    pub const c_name = "SIMSTREAM";

    generator: Generator = .{},
    seeded: bool = false,

    /// rand() on the stream: 15 bits, as the C runtime's
    pub fn rand(s: *Stream) u16 {
        s.generator.draws +%= 1;
        return @intCast(s.generator.pcg.next() >> (32 - rand_bits));
    }
};

/// The World's generators: the simulation's and the AI parts' streams, in the order of AI_PART_*.
pub const Generators = extern struct {
    pub const c_name = "SIMGENERATORS";

    simulation: Generator = .{},
    ai_round: Stream = .{},
    ai_characters: Stream = .{},
    ai_masters: Stream = .{},
    ai_events: Stream = .{},

    /// part k's stream; null for a number that names no part
    pub fn aiStream(g: *Generators, k: usize) ?*Stream {
        return switch (k) {
            0 => &g.ai_round,
            1 => &g.ai_characters,
            2 => &g.ai_masters,
            3 => &g.ai_events,
            else => null,
        };
    }

    /// the stream of part k, seeded from `from`'s state at its first use
    pub fn aiBegin(g: *Generators, k: usize, from: Pcg32) *Stream {
        const s = g.aiStream(k).?;
        if (!s.seeded) {
            s.generator = .{ .pcg = Pcg32.init(from.state, ai_stream_base + k), .draws = 0 };
            s.seeded = true;
        }
        return s;
    }

    /// every stream unseeded: a new sequence of the simulation's generator (a new game, an older save)
    pub fn aiReset(g: *Generators) void {
        for (0..ai_parts) |k| g.aiStream(k).?.* = .{};
    }
};

test "Pcg32 gives the reference's numbers" {
    // pcg32-demo of the PCG reference (pcg32_srandom_r(&rng, 42u, 54u)), its first round
    var g = Pcg32.init(42, 54);
    const want = [_]u32{ 0xa15c02b7, 0x7b47f409, 0xba1d3330, 0x83d2f293, 0xbfa4784b, 0xcbed606e };
    for (want) |w| try std.testing.expectEqual(w, g.next());
}

test "below stays below n, and 0 for n == 0" {
    var g = Pcg32.init(1, stream);
    try std.testing.expectEqual(@as(u32, 0), g.below(0));
    var seen: [7]bool = @splat(false);
    for (0..1000) |_| {
        const v = g.below(7);
        try std.testing.expect(v < 7);
        seen[v] = true;
    }
    for (seen) |s| try std.testing.expect(s);
}

test "float01 is in [0, 1)" {
    var g = Pcg32.init(7, stream);
    for (0..10000) |_| {
        const f = g.float01();
        try std.testing.expect(f >= 0.0 and f < 1.0);
    }
}

test "one seed, one sequence; another seed, another" {
    var a: Generator = .{};
    var b: Generator = .{};
    a.seed(12345);
    b.seed(12345);
    for (0..100) |_| try std.testing.expectEqual(a.random(1000), b.random(1000));
    try std.testing.expectEqual(a.pcg.digest(), b.pcg.digest());
    try std.testing.expectEqual(@as(u32, 100), a.draws);
    b.seed(12346);
    var same: usize = 0;
    for (0..100) |_| {
        if (a.random(1000) == b.random(1000)) same += 1;
    }
    try std.testing.expect(same < 10);
}

test "an AI stream is seeded at its first use from the generator's state, which it does not draw" {
    var sim: Generator = .{};
    sim.seed(77);
    var a: Generators = .{};
    var b: Generators = .{};
    const before = sim.pcg;
    const s = a.aiBegin(1, sim.pcg);
    try std.testing.expectEqual(before.state, sim.pcg.state);
    try std.testing.expectEqual(@as(u32, 0), sim.draws);
    _ = sim.random(10);
    // a later begin keeps the stream: it is seeded once
    const first = [_]u16{ s.rand(), s.rand() };
    try std.testing.expect(a.aiBegin(1, sim.pcg) == s);
    const t = b.aiBegin(1, before);
    for (first) |f| try std.testing.expectEqual(f, t.rand());
    try std.testing.expectEqual(@as(u32, 2), s.generator.draws);
    try std.testing.expect(!a.ai_round.seeded and !a.ai_masters.seeded);
}

test "the AI's streams differ from each other and from the simulation's generator" {
    var sim: Generator = .{};
    sim.seed(5);
    var a: Generators = .{};
    var copy = sim;
    var same_streams: usize = 0;
    var same_sim: usize = 0;
    for (0..100) |_| {
        const x = a.aiBegin(0, sim.pcg).generator.random(1000);
        const y = a.aiBegin(1, sim.pcg).generator.random(1000);
        if (x == y) same_streams += 1;
        if (x == copy.random(1000)) same_sim += 1;
    }
    try std.testing.expect(same_streams < 10 and same_sim < 10);
}

test "rand on a stream stays in rand()'s 15 bits, and reset unseeds every stream" {
    var a: Generators = .{};
    const s = a.aiBegin(2, Pcg32.init(3, stream));
    var high: u16 = 0;
    for (0..10000) |_| high = @max(high, s.rand());
    try std.testing.expect(high <= 0x7fff and high > 0x7000);
    a.aiReset();
    for (0..ai_parts) |k| try std.testing.expect(!a.aiStream(k).?.seeded and a.aiStream(k).?.generator.draws == 0);
}

test "a seed starts the sequence over" {
    var s: Generator = .{};
    s.seed(99);
    const first = [_]u16{ s.random(0xffff), s.random(0xffff), s.random(0xffff) };
    _ = s.randomF();
    s.seed(99);
    for (first) |f| try std.testing.expectEqual(f, s.random(0xffff));
    try std.testing.expectEqual(@as(u32, 3), s.draws);
}
