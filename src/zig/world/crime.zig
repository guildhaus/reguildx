//! The crimes reported and the evidence of them the characters hold (src/gs.c). A crime's message carries its record
//! whole (cm_SendCrime), so C holds the record by value too.

const Clock = @import("clock.zig").Clock;

pub const count = 0x200;
pub const evidence_count = 0x800;

pub const Crime = extern struct {
    pub const c_name = "CRIME";
    pub const c_pack = 1;
    pub const c_by_value = true;

    /// the crime id the record was made with (ai_Ids), -1 free
    id: i32 align(1),
    /// when it was committed
    time: Clock align(1),
    /// the victim's netId
    victim: i32 align(1),
    /// the culprit's netId, -1 free
    culprit: i32 align(1),
    /// counts down to the record's retirement (gv_RetireCrime)
    count: i16 align(1),
    /// the law broken, a record of the laws' table (gv_GetTableRecord)
    law: u8,
    /// the deed's value the law's rule was compared with (gv_Accuse)
    value: i32 align(1),
    /// the object id of the scene, -1 none
    place: i32 align(1),
    /// 0 free, 1 open, above it handed over: the id of the job that took it
    state: u32 align(1),
    /// the seed of the scene's place when it has none (cm_ExAddStraftat)
    seed: i32 align(1),
};

/// A character holds evidence of a crime; a free record has both -1.
pub const Evidence = extern struct {
    pub const c_name = "EVIDENCE";

    /// the holder's netId
    holder: i32,
    /// the crime's id
    crime: i32,
};
