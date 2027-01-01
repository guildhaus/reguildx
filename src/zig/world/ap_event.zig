//! The AP events (he.c he_AddApEvent): what a round brings a character beside his record, whose income and cost the
//! round change sums per character.

pub const count = 0x100;

/// An AP event: free while it has no income, no cost and no name.
pub const ApEvent = extern struct {
    pub const c_name = "HEAPEVENT";

    /// counted down at each round's start (he_CountDownApEvents), 2 at the start: at 0 the event is freed
    rounds_left: i8,
    /// the ai_Chars index of its character
    char_index: i32,
    /// added to the character's AP of the round (he_SumApEvents)
    ap_income: i32,
    /// money, not AP: the round change takes it from the player in the town's currency (he_SumApEventCosts)
    cost: i32,
    name: [0x40]c_char,
};
