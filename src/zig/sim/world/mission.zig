//! The missions (mission.c): a player's running mission, the mission types of the game's table, the mission mode and
//! the mission partner, the player whose mission is done and whose choice of the next the game waits for.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

const NetId = @import("values.zig").NetId;
const TestWorld = @import("test_world.zig").TestWorld;
const World = @import("seam.zig").World;

/// A mission type as a choice names it (G13TYPE.type); World.missionKind says whether the table has it.
pub const MissionType = enum(u8) { _ };

/// the word of a next mission drawn from its kind on the wire, where a type is chosen (AI_MISSION_TYPE_DRAWN); no
/// mission type has it
pub const mission_type_drawn = c.AI_MISSION_TYPE_DRAWN;

/// A mission kind (G13TYPE.kind, the mission mode's value): 0 .. AI_MISSION_KIND_SHARED.
pub const MissionKind = struct {
    kind: u8,

    /// the network's one mission of all players
    pub const shared: MissionKind = .{ .kind = c.AI_MISSION_KIND_SHARED };
    /// the network's next mission after one of another mode is of a kind below it (mission.c ai_MissionNextDialog)
    pub const next_below = c.AI_MISSION_NEXT_BELOW;

    pub fn fromInt(v: i32) ?MissionKind {
        if (v < 0 or v > c.AI_MISSION_KIND_SHARED) return null;
        return .{ .kind = @intCast(v) };
    }
};

/// The choice at a mission's end (mission.h AI_MISSION_END_*).
pub const MissionEnd = enum(i32) {
    next = c.AI_MISSION_END_NEXT,
    none = c.AI_MISSION_END_NONE,
    quit = c.AI_MISSION_END_QUIT,
};

/// A record of ai_Missions.
pub const Mission = struct {
    raw: *the_world.mission.Mission,

    /// null: a free record
    pub fn missionType(m: Mission) ?MissionType {
        if (m.raw.type <= 0 or m.raw.type > std.math.maxInt(u8)) return null;
        return @fromBackingInt(@intCast(m.raw.type));
    }

    pub fn owner(m: Mission) NetId {
        return @fromBackingInt(@bitCast(m.raw.owner));
    }

    pub fn isDone(m: Mission) bool {
        return m.raw.fulfilled != 0;
    }

    /// what its condition holding makes of it (he_b.c he_RunMissionCheck)
    pub fn setDone(m: Mission) void {
        m.raw.fulfilled = 1;
    }

    /// free, as the mission's end clears the record (memset)
    pub fn clear(m: Mission) void {
        m.raw.* = std.mem.zeroes(the_world.mission.Mission);
    }

    /// the owner's new mission of the type, as mission.c ai_NewMission gives it: its time zero, not done; its
    /// progress is the record's
    pub fn give(m: Mission, to: NetId, t: MissionType) void {
        m.raw.type = @backingInt(t);
        m.raw.owner = @bitCast(@backingInt(to));
        m.raw.time = .{ .year = 0, .hour = 0, .min = 0, .sec = 0 };
        m.raw.fulfilled = 0;
    }

    pub fn index(m: Mission, w: World) usize {
        return (@intFromPtr(m.raw) - @intFromPtr(w.missions.ptr)) / @sizeOf(the_world.mission.Mission);
    }
};

test "MissionKind: 0 .. the shared kind" {
    try std.testing.expectEqual(@as(?MissionKind, .{ .kind = 0 }), MissionKind.fromInt(0));
    try std.testing.expectEqual(@as(?MissionKind, MissionKind.shared), MissionKind.fromInt(c.AI_MISSION_KIND_SHARED));
    try std.testing.expectEqual(null, MissionKind.fromInt(-1));
    try std.testing.expectEqual(null, MissionKind.fromInt(c.AI_MISSION_KIND_SHARED + 1));
}

test "Mission: give, done, clear" {
    var t: TestWorld = .{};
    const w = t.world();
    const m: Mission = .{ .raw = &t.missions[2] };
    t.missions[2].progress = 3;
    m.give(@fromBackingInt(623), @fromBackingInt(7));
    try std.testing.expectEqual(@as(?MissionType, @fromBackingInt(7)), m.missionType());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(623)), m.owner());
    try std.testing.expectEqual(@as(i32, 3), t.missions[2].progress);
    try std.testing.expect(!m.isDone());
    m.setDone();
    try std.testing.expect(m.isDone());
    try std.testing.expectEqual(@as(usize, 2), m.index(w));
    m.clear();
    try std.testing.expectEqual(null, m.missionType());
    try std.testing.expectEqual(@as(i32, 0), t.missions[2].progress);
}
