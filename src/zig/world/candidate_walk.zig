//! The walk that picks the alchemist candidates a residence offers: each candidate the next entry of the shuffled
//! player prototypes, its names the next place on a grid of 25 first names by 25 family names, which the walk
//! crosses by fixed steps from a random start. The field order is netsum's.

pub const CandidateWalk = extern struct {
    pub const c_name = "AHMWALK";

    /// the next candidate's first name, and the step to the one after
    first_name: i32,
    first_name_step: i32,
    family_name: i32,
    family_name_step: i32,
    /// the prototype the next candidate copies, counted through the shuffled table
    next_prototype: i32,
    /// the shuffle's seed of the C runtime's rand(), drawn from the simulation's generator when the walk restarts
    seed: u16,
};
