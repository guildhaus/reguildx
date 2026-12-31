//! The town's history: the historical persons and events of the history file that are in play and come next
//! (src/hmt.c), whether the year's history texts show (src/hst.c), and the lists of the characters and buildings their
//! text commands picked, which the texts' replacement tokens name again.

pub const list_count = 4;
pub const slots_per_list = 8;

/// A pick of a history text's command or token.
pub const Slot = extern struct {
    pub const c_name = "HSTSLOT";

    /// the netId of the character picked (a building's id for hst.c's building tokens), -1 none
    id: i32,
    /// the replacement token (an index of hst_TokenNames) that took the slot with "_NEWn", 0xffff none
    token: i32,
};

/// One list of picks: a history text's [_SET_n command clears it, its tokens and commands fill and read its slots.
pub const List = extern struct {
    pub const c_name = "HSTLIST";

    /// nonzero while the list holds picks: a [_SET_ / [_USE_ command needs it
    in_use: i32,
    slots: [slots_per_list]Slot,
};
