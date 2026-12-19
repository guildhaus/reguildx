//! The player's commands as inputs, the port's (include/pcmd.h, src/pcmd.c): the step towards deterministic lockstep
//! for what the player does. A command travels as one message that says what the player wants (CMSYS_PLAYER_CMD,
//! relayed unchanged by the server), and every machine works out its effect from that message and its own state, in
//! the message handler, in the server's one order of messages. Before, the issuing machine worked out the effect
//! and sent the result (a field delta against its own copy of the state, money moves, relation deltas).
//!
//! This file holds the commands' logic, apart from the game's records: it takes and gives plain values, so that it
//! can be tested here; src/pcmd.c reads the records, calls it (pcmd_c.zig) and writes the result back.
//!
//! A command's logic must be a function of the message and of state that is the same on every machine: no reads of
//! the interface, the selection, the scene or the local AI, and draws only from the simulation's generator
//! (simrng.zig). Every value of the message is checked: it comes from another machine.

const std = @import("std");

/// a requested value that leaves its setting as it is
pub const keep: i32 = -1;

/// The personnel settings of a building (AIBLD.wageRate, AIBLD.workRate), set in the personnel book
/// (lcdom.c ai_PersonnelBook): the percent of the job wages the workers get, and the working hours.
pub const Labour = extern struct {
    wage_rate: c_int,
    work_rate: c_int,

    /// the wage slider's range (ai_PersonnelBook: d2_SetObjValue(wageSlider, 0x32, 0x96, ..))
    pub const wage_min: c_int = 50;
    pub const wage_max: c_int = 150;
    /// the working hours' list, five entries (the texts 0x1a2e .. 0x1a32); a save game's value above 4 loads as 2
    pub const work_min: c_int = 0;
    pub const work_max: c_int = 4;

    /// the settings after the command "set the wage to wage, the working hours to work" (keep, or any value below
    /// 0, leaves one as it is; a value out of its range is taken to its nearest end)
    pub fn apply(cur: Labour, wage: c_int, work: c_int) Labour {
        var out = cur;
        if (wage >= 0) out.wage_rate = std.math.clamp(wage, wage_min, wage_max);
        if (work >= 0) out.work_rate = std.math.clamp(work, work_min, work_max);
        return out;
    }
};

test "labour: the requested values are set" {
    const cur: Labour = .{ .wage_rate = 100, .work_rate = 2 };
    try std.testing.expectEqual(Labour{ .wage_rate = 120, .work_rate = 3 }, cur.apply(120, 3));
    try std.testing.expectEqual(Labour{ .wage_rate = 50, .work_rate = 0 }, cur.apply(50, 0));
    try std.testing.expectEqual(Labour{ .wage_rate = 150, .work_rate = 4 }, cur.apply(150, 4));
}

test "labour: keep leaves a setting" {
    const cur: Labour = .{ .wage_rate = 80, .work_rate = 1 };
    try std.testing.expectEqual(Labour{ .wage_rate = 130, .work_rate = 1 }, cur.apply(130, keep));
    try std.testing.expectEqual(Labour{ .wage_rate = 80, .work_rate = 4 }, cur.apply(keep, 4));
    try std.testing.expectEqual(cur, cur.apply(keep, keep));
    try std.testing.expectEqual(cur, cur.apply(-1000, std.math.minInt(c_int)));
}

test "labour: values out of range are clamped" {
    const cur: Labour = .{ .wage_rate = 100, .work_rate = 2 };
    try std.testing.expectEqual(Labour{ .wage_rate = 50, .work_rate = 4 }, cur.apply(10, 9));
    try std.testing.expectEqual(Labour{ .wage_rate = 150, .work_rate = 2 }, cur.apply(std.math.maxInt(c_int), keep));
}

test "labour: the command is idempotent (a repeated or late copy does no harm)" {
    const cur: Labour = .{ .wage_rate = 100, .work_rate = 2 };
    const once = cur.apply(70, 3);
    try std.testing.expectEqual(once, once.apply(70, 3));
}
