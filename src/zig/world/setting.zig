//! The production settings (src/lcmap.c): for a player's building, the goods its master draws his next product by and
//! the factor he sells at. A building has one at most; one is made when a player gets the building or opens its
//! master letter, and freed when the building is freed or changes owner.

/// the pool's records: one per building at most
pub const count = 256;
/// a setting's good slots (AI_SETTING_SLOTS)
pub const slots = 7;

/// A good slot of a setting.
pub const Slot = extern struct {
    pub const c_name = "AIPRODSLOT";
    pub const c_by_value = true;

    /// 0: an empty place
    good: i32,
    /// in percent: the used slots' sum to 100 (ai_FillSettingWeights)
    weight: u8,
    /// 1 when the master letter locked its row
    lock: u8,
    pad06: [2]u8,
};

/// A building's production setting (ai_Settings).
pub const ProductionSetting = extern struct {
    pub const c_name = "AIPRODSETTING";
    pub const c_by_value = true;

    /// the building's id, the key
    bld_id: i32,
    /// the LCG state of the master's draws from it (ai_DrawSettingGood)
    seed: i32,
    /// the slot the next spread of weights starts at (ai_SpreadSettingWeight)
    rotate: u8,
    /// nonzero while the record is in use
    used: u8,
    pad0a: [2]u8,
    slots: [slots]Slot,
    /// the factor the master sells at, 1.0 at the start (ai_SettingFactor)
    factor: f32,
};
