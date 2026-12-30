//! The walk that picks the alchemist candidates a residence offers: each candidate the next player prototype in the
//! walk's order, its names the next place on a grid of 25 first names by 25 family names, which the walk crosses by
//! fixed steps from a random start. The prototypes themselves are the game's data (ahm.c ai_PlayerPrototypes); the
//! order they are offered in is the World's. The field order is netsum's.

const simrng = @import("simrng.zig");

/// alchemy.dfn holds 1 .. 100 player prototypes (ahm.c ahm_LoadDfn); the ini's are capped to as many
pub const max_prototypes = 100;
/// the round's end offers three
pub const candidate_count = 3;

/// A candidate: a copy of a player prototype with his place on the name grid.
pub const Candidate = extern struct {
    pub const c_name = "AHMCANDIDATE";

    /// the round's end offers him, a hire takes him
    offered: bool,
    /// 0 .. 252 each, as an alchemist's talents (AHMREC.talents)
    creativity: u8,
    craft: u8,
    knowledge: u8,
    reason: u8,
    /// 18 .. 30
    age: u8,
    /// the object prototype of the recipe he brings
    good: i32,
    first_name: i32,
    family_name: i32,
};

pub const CandidateWalk = extern struct {
    pub const c_name = "AHMWALK";

    /// the next candidate's first name, and the step to the one after
    first_name: i32,
    first_name_step: i32,
    family_name: i32,
    family_name_step: i32,
    /// the place in `order` of the prototype the next candidate copies
    next_prototype: i32,
    /// the prototypes' indexes as the walk takes them, shuffled each time it has taken them all
    order: [max_prototypes]u8,
    /// the shuffles' and the restarts' draws, seeded from the simulation's generator's state (read, not drawn) when
    /// the walk restarts at a new game
    generator: simrng.Generator,
    candidates: [candidate_count]Candidate,
};
