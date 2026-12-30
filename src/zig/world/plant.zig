//! The forests' plants: each forest holds a map of plant places, which its woodcutters plant, grow and fell (src/rd.c,
//! the message that sets a plant, cm.c cm_ExSetPlant).

/// a map's places
pub const per_map = 64;
/// Every building record could be a forest: the town's scene and its sites decide how many are, and the game's data
/// sets no lower bound than its building table (AI_MAX_BUILDINGS).
pub const map_count = 256;

pub const Plant = extern struct {
    pub const c_name = "G15PLANT";

    /// from ai_Ids.nextPlantId; the plant's model is named by it
    id: i32,
    /// its cell on the forest's height map
    x: u8,
    z: u8,
    /// its kind, a veg_Types id; 0 when a plant was removed
    tree: u16,
    /// the cells it covers around its cell, from its kind
    size: i8,
    /// its growth, up to its kind's last; -1: the place is free
    growth: i8,
    /// the event id it was felled for (veg_SetPlant with fall), which a later message without fall and that id
    /// undoes; -1 none
    fall_id: i32,
};

/// The plant places of a forest, named by its building (AIBLD.plantMap).
pub const PlantMap = extern struct {
    pub const c_name = "G15PLANTMAP";

    plants: [per_map]Plant,
    /// held by a forest; a free map is no state
    used: bool,
    generation: u16,

    /// a slot's generation counts its reuses in this process, which a load does not set back
    pub const netsum_local = .{"generation"};

    pub fn netsumUsed(r: *const PlantMap) bool {
        return r.used;
    }
};
