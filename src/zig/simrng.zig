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
//!   - the AI of the characters a machine runs (ai_IsLocalJob, ai_IsLocalWorker, ai_CanAct ...) and the master
//!     machine's tasks (CM_NET_MASTER): their results travel as messages;
//!   - the events (he_Evts): an event whose message has flag 1 exists on its target's machine only (cm_ExLongMessage),
//!     so all its draws are that machine's (the accident and disease simulations, the graveyard workers, the night
//!     watch: one per player, each on its own machine); of an event on every machine, the sender's copy is active
//!     (opts 2), the others passive (opts 4), so a draw behind an opts test is the sender's alone, one without
//!     is every machine's (the transport's escort, the theft's due times);
//!   - presentation of any kind (the 3D scene and its models, sounds, the interface).
//! A draw that one machine makes alone must never take this generator: the others would not advance it, and every
//! later draw would differ (the checksum log's simRng / simDraws show it at once).
//!
//! A handler that seeds rand() from its message (util_Seed(m->seed): the creation of characters, the weather,
//! crimes) already draws the same numbers everywhere, as long as nothing local draws in between; those stay.
//!
//! The seed: the same on every machine of a game. Every machine starts a network game from seed 0 (the city's
//! buildings draw their names while it loads); the host draws the game's seed (ai_nSeedMission, from the clock,
//! or the command line's SEED=<n>) and sends it with the mission mode (CMSYS_MISSION_MODE), whose handler seeds
//! this generator on every machine, the host's too; a replay (include/netrec.h) gets it from the recording. A
//! saved game takes the generator's state from the save (ls.c's state block; a save of the original's format or
//! of a build before it: seed 0). A new single player game sends its seed through its session as CMSYS_GAME_SEED
//! (from the clock, or SEED=; init_SetupNewGame), so that a recording holds it.
//!
//! The generator: PCG32 (O'Neill, PCG-XSH-RR 64/32), a 64-bit LCG with a permuted 32-bit output: small, fast,
//! well defined on every platform, and its state is two integers that a save game or a checksum can take.

const std = @import("std");

/// PCG32: the reference generator of pcg-random.org (pcg32_srandom_r / pcg32_random_r).
pub const Pcg32 = struct {
    state: u64,
    inc: u64,

    const multiplier: u64 = 6364136223846793005;

    /// the generator of the reference's pcg32_srandom_r(seed, seq): seq picks one of 2^63 streams
    pub fn init(seed: u64, seq: u64) Pcg32 {
        var g: Pcg32 = .{ .state = 0, .inc = (seq << 1) | 1 };
        _ = g.next();
        g.state +%= seed;
        _ = g.next();
        return g;
    }

    pub fn next(g: *Pcg32) u32 {
        const old = g.state;
        g.state = old *% multiplier +% g.inc;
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
        const h = g.state ^ (g.inc *% 0x9e3779b97f4a7c15);
        return @truncate(h ^ (h >> 32));
    }
};

/// the stream of the simulation's generator: fixed, the seed alone makes a game's numbers
pub const stream: u64 = 0x52475853; // "RGXS"

/// The simulation's generator and the count of its draws (the checksum log shows both).
pub const Sim = struct {
    gen: Pcg32 = Pcg32.init(0, stream),
    draws: u32 = 0,

    pub fn seed(s: *Sim, v: u32) void {
        s.gen = Pcg32.init(v, stream);
        s.draws = 0;
    }

    pub fn random(s: *Sim, n: u16) u16 {
        s.draws +%= 1;
        return @intCast(s.gen.below(n));
    }

    pub fn randomF(s: *Sim) f32 {
        s.draws +%= 1;
        return s.gen.float01();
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
    var a: Sim = .{};
    var b: Sim = .{};
    a.seed(12345);
    b.seed(12345);
    for (0..100) |_| try std.testing.expectEqual(a.random(1000), b.random(1000));
    try std.testing.expectEqual(a.gen.digest(), b.gen.digest());
    try std.testing.expectEqual(@as(u32, 100), a.draws);
    b.seed(12346);
    var same: usize = 0;
    for (0..100) |_| {
        if (a.random(1000) == b.random(1000)) same += 1;
    }
    try std.testing.expect(same < 10);
}

test "a seed starts the sequence over" {
    var s: Sim = .{};
    s.seed(99);
    const first = [_]u16{ s.random(0xffff), s.random(0xffff), s.random(0xffff) };
    _ = s.randomF();
    s.seed(99);
    for (first) |f| try std.testing.expectEqual(f, s.random(0xffff));
    try std.testing.expectEqual(@as(u32, 3), s.draws);
}
