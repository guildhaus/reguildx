//! The player records: one per player character (its AICHAR.familyId names the slot), the round's figures the round
//! report books and clears, the money statistics the missions read and the jobs a family's titles hold. The field
//! order is netsum's.

/// the slots a player character's familyId names (AI_PLAYER_RECORD set, the slot in its low bits)
pub const count = 16;

pub const PlayerRecord = extern struct {
    pub const c_name = "AIPLAYERREC";

    /// the character's AICHAR.familyId, 0xffff a free slot
    family_id: u16,
    family_name: [16]c_char,
    /// the university courses its character's children finished
    courses_finished: i32,
    /// the sentences its character passed as the judge of a trial on an office holder
    office_sentences: i32,
    /// one job per title group (gm_TitleGroup), 0 none
    job_by_group: [17]u8,
    /// the round's figures from here to loot_takings, which the round report books and clears; this one the price
    /// value of the goods its workshops made
    made_value: i32,
    upgrade_spent: i32,
    renovation_spent: i32,
    loans_repaid: i32,
    cart_spent: i32,
    build_paid: i32,
    /// the cost of its worker hires
    hire_paid: i32,
    /// paid to the cabinet's spies
    spy_paid: i32,
    burglary_takings: i32,
    gang_takings: i32,
    ransom_takings: i32,
    loot_takings: i32,
    /// the money statistics the round report rolls the round's figures into (AI_MISSION_MONEY_*), which the
    /// missions' conditions read
    mission_money: [5]i32,
};
