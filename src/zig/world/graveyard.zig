//! The graveyards: a graveyard building's record (AIBLD.yard), its entries (the plots a family leases, of four sizes)
//! and their graves (src/grave.c). Each pool slot of a yard owns the same slots of the entries and the graves, the
//! most a yard of the highest level holds.

const Ref = @import("ref.zig").Ref;

/// Every building can be a graveyard (AI_MAX_BUILDINGS), and one that grows keeps its old record until the new one
/// is filled (gv_GrowGraveyard).
pub const yard_count = 256 + 1;
/// a yard of level 3: 16 / 8 / 4 / 2 entries of the sizes 0 .. 3
pub const entries_per_yard = 30;
/// an entry of size s holds 2^s graves: 16 + 16 + 16 + 16 at level 3
pub const graves_per_yard = 64;

pub const Yard = extern struct {
    pub const c_name = "GVYARD";

    generation: u16,
    /// the building's id
    building_id: i32,
    /// 1 .. 3, the building type's level it was made for; 0 a free slot
    level: i32,
    /// the sizes 0 .. 3 offered (0 from the start, the others by the owner's expansion)
    open: [4]u8,
};

pub const Entry = extern struct {
    pub const c_name = "GVENTRY";

    /// 0 .. 3: the list it belongs to, which holds 2^size graves
    size: i32,
    /// the leaseholder's netId (a new dead of the town's: its grave's id), -1 free
    id: i32,
    /// the leaseholder's AICHAR.familyId, 0xffff free, 0x7fff the town's dead
    family_id: u16,
    /// the year the lease runs out (a Clock year)
    lease_end: u16,
    /// 0 .. 255, the care the plot has had; 0xff for a new dead person
    care: u8,
    /// the first of its 2^size graves
    grave: Ref(Grave),
};

/// netsum hashes a yard's graves as their bytes but their generation: the field order and the padding are the hash's.
pub const Grave = extern struct {
    pub const c_name = "GVGRAVE";

    /// the dead person's netId (a new dead of the town's: an object id), -1 free
    id: i32,
    first_name: [16]c_char,
    family_name: [16]c_char,
    /// the dead person's skills (AICHAR.skills)
    traits: [5]u8,
    generation: u16,
    /// the dead person's office kind (AICHAR.prevOffice)
    office: i32,
    title_level: i32,
    /// 1 .. 0x5e, its gm_NameRecord
    name_id: i32,
    /// 0 male, 1 female
    sex: i32,
    /// the portrait, 0xff none
    icon: i32,
    burial_year: i32,
};
