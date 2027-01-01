//! The missions (src/mission.c): the goal a player's character was given at the start, with the mission kind the
//! game was started with.

const Clock = @import("clock.zig").Clock;

pub const count = 0x80;

/// the kind of ai_MissionMode before one is chosen: a network game's machine waits while it holds it (f3init.c
/// init_StartNetworkGame)
pub const unchosen: i8 = -2;

/// ai_MissionPartner while no mission is done (mission.h AI_MISSION_PARTNER_NONE)
pub const no_partner: i32 = -1;

/// A running mission (ai_Missions).
pub const Mission = extern struct {
    pub const c_name = "MISSION";
    pub const c_by_value = true;

    /// 0: free
    type: i32,
    /// the character's netId (ai_FindOwnerMission)
    owner: i32,
    /// when it was given or restarted
    time: Clock,
    /// the events counted so far (ai_CountMissionEvent); the types 11 / 19 / 23 / 28 / 40 compare it with the type's
    /// goal
    progress: i32,
    /// 1 once its condition holds (ai_IsMissionFulfilled); the owner is then told and the record freed
    fulfilled: u8,
};
