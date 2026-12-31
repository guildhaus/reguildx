//! The town's statistics (src/ord.c, src/ordgrid.c, src/f3gm.c's ord_ functions): the grid of the crimes' guilt and
//! of the objects over the town, the day's statistics and their last rounds, the running rating the markets' demand
//! reads, the town's disasters' record and the income sums' histories. ord_ResetStatistics clears them at a game's
//! start.

/// the town's grid: grid_size x grid_size cells over the scene (ord_GetGridCell)
pub const grid_size = 8;
/// the rounds of ord_StatisticsHistory_arr, the latest last
pub const rounds = 16;
/// the five income sums of gm_IncomeHistory, a row each (gv.c)
pub const income_sums = 5;
/// a row's rounds and, behind them, the running sum
pub const income_row = 17;
/// the skills whose averages ord_AdvanceRatingBase keeps (ord_GetRatingByte)
pub const rated_skills = 5;

/// A cell of the grid (ai_Grid[x][y]).
pub const GridCell = extern struct {
    pub const c_name = "AIGRID";

    /// the guilt of the crimes in the 3 x 3 cells around it (ordgrid.c, the crimes' messages)
    near_guilt: u16,
    /// the guilt of the crimes in the cell itself
    guilt: u16,
    /// the objects the cell holds (ord.c reads it unsigned)
    objects: u8,
    pad05: [3]u8,
};

/// The day's statistics, the ten values ord_ComputeStatistics gives (out[0] .. out[9]).
pub const Statistics = extern struct {
    pub const c_name = "ORDSTATS";
    pub const c_by_value = true;

    /// out[0] the income rating, [1] the share without the first object, [2] the combined rating, [3] the share
    /// without the second object
    col: [4]f32,
    /// out[4], the characters counted
    chars: i32,
    /// out[5], the rating ai_Rating follows
    rating: f32,
    /// out[6], ai_RatingBase
    base: f32,
    /// out[7], out[8], the kind sums: he_RunPopulation rates (sumA - chars) / sumA
    sum_c: i32,
    sum_a: i32,
    /// out[9], the overall score
    score: f32,
};

/// A round of the statistics' history.
pub const Round = extern struct {
    pub const c_name = "ORDSTATROUND";

    /// out[1]: the share of the kind 0 / 1 characters without the first object
    no_first: f32,
    /// out[2]: the combined rating and grid score
    combined: f32,
    /// out[3]: the share without the second object
    no_second: f32,
    /// out[9]: the overall score the report's 0.55 / 0.45 weigh
    score: f32,
    /// ai_RatingBase of the round, truncated
    base: i32,
};

/// The town's disasters' record, which the day's turn moves (f3gm.c ord_UpdateMessageEvent) and message 0x56 carries
/// whole (ORDINITMSG).
pub const Disasters = extern struct {
    pub const c_name = "ORDMSGREC";
    pub const c_by_value = true;

    /// 1 the disasters run, 0 not yet, -1 none in this game
    enabled: i32,
    /// the disasters' messages sent so far
    count: i32,
    /// the year of the last
    time: i32,
    /// the accumulator: each idle day adds a random times scale plus base to value, a disaster comes above limit
    base: f32,
    scale: f32,
    value: f32,
    limit: f32,
    /// 0 idle, 1 / 2 / 3 a disaster running
    phase: i32,
    /// 0 .. 3, picked with every disaster
    stage: i32,
};
