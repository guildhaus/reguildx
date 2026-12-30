//! The offices: one record per seat, whose holders the elections, the depositions and the swaps change (src/amt.c).

pub const count = 42;

pub const State = enum(u8) {
    pub const c_prefix = "AMT_OFFICE_";
    none = 0,
    held = 1,
    /// a deposition waits for its vote (amt_SendOfficeCandidates)
    deposition = 2,
    /// open for applications
    open = 3,
    /// its holder gone and no applicants
    vacant = 4,
    _,
};

pub const Office = extern struct {
    pub const c_name = "AMTOFFICE";

    /// its seat in amt_Offices, which the office messages and the copies C hands around name
    number: u8,
    /// the holder's netId, -1 none
    holder: i32,
    /// an amt_Kinds index
    kind: u8,
    /// below 4: the applications taken
    applicant_count: i32,
    state: State,
    /// the netId of the challenger while a deposition waits (State.deposition), -1 none
    challenger: i32,
};
