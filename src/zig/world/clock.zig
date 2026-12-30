//! The game clock, and the reading of it that the jobs, the messages and the events keep (their start, their end,
//! when they are due).

/// C's records hold a Clock in its 14 bytes of pack(2) (the AI messages' size is fixed), until they are World records
/// themselves.
pub const Clock = extern struct {
    pub const c_name = "AITIME";
    pub const c_pack = 2;
    pub const c_by_value = true;

    /// the game years since the start, each a day of the clock: the calendar year is 1400 + year, its season
    /// year % 4
    year: i32 align(2),
    hour: u16,
    min: i32 align(2),
    sec: i32 align(2),
};
