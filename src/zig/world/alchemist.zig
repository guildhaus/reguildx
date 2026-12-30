//! The alchemists: a residence (DOMIZIL, BURG, SCHLOSS) keeps the record of the alchemist it may house, his talents
//! and the recipes he researches (src/ahm.c, ahm_net.c).

/// Every residence has one, and each is a building record: the game's data bounds them by its building table only
/// (AI_MAX_BUILDINGS).
pub const count = 256;
pub const recipe_count = 6;

pub const Recipe = extern struct {
    pub const c_name = "AHMRECIPE";

    /// the good's object prototype, 0 for a free slot
    good: i32,
    /// 0 .. 1, researched at 1 (ahm_ResearchProgress)
    progress: f32,
};

pub const Alchemist = extern struct {
    pub const c_name = "AHMREC";

    /// the alchemist's netId; -1 or 0 none
    alchemist: i32,
    /// 0 .. 1: starts from his reason, the bonus raises it (ahm_AddContentment), a lab incident's roll must beat it
    /// (he_recipe.c)
    contentment: f32,
    /// 0 .. 252 each: creativity, craft, knowledge, reason (TXT_AHM_ATTRIBNAME)
    talents: [4]u8,
    recipes: [recipe_count]Recipe,
    /// held by a residence; a free record is no state
    used: bool,
    generation: u16,

    /// a slot's generation counts its reuses in this process, which a load does not set back
    pub const netsum_local = .{"generation"};

    pub fn netsumUsed(r: *const Alchemist) bool {
        return r.used;
    }
};
