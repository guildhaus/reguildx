//! A player's command applied to the world: what every machine runs when the command's message arrives
//! (sim_c.zig pcmd_Arrived). A function of the command and of state that is the same on every machine: no reads
//! of the interface, the selection, the scene or the local AI, and draws only from the simulation's generator.
//!
//! A command applies only to what its issuer holds: a building's labour settings to a building the issuing player
//! owns (Building.isOwnedBy), its name to one the player is the master of (Building.isMasteredBy), as the building
//! window offers the name only to the master (lcdom.c ai_BuildingWindow). Master and owner are mostly the same
//! character.

const std = @import("std");
const world = @import("world.zig");
const command = @import("command.zig");
const World = world.World;
const NetId = world.NetId;
const Command = command.Command;

pub const ApplyError = error{
    /// no human player with the issuer's network id
    NoPlayer,
    /// no used building with the id
    NoBuilding,
    /// the building is not the issuer's
    NotOwner,
    /// the issuer is not the building's master
    NotMaster,
};

/// What a command changed, for the trace.
pub const Effect = union(enum) {
    labour: struct {
        building: world.Building,
        /// the settings before (as stored)
        wage: i32,
        treatment: i32,
    },
    rename_building: struct {
        building: world.Building,
        before: world.BuildingName,
    },
};

pub fn apply(w: *const World, issuer: NetId, cmd: Command) ApplyError!Effect {
    const p = w.player(issuer) orelse return error.NoPlayer;
    switch (cmd) {
        .labour => |l| {
            const b = w.building(l.building) orelse return error.NoBuilding;
            if (!b.isOwnedBy(p)) return error.NotOwner;
            const effect: Effect = .{ .labour = .{ .building = b, .wage = b.wageRate(), .treatment = b.treatment() } };
            if (l.wage) |v| b.setWageRate(v);
            if (l.treatment) |v| b.setTreatment(v);
            return effect;
        },
        .rename_building => |r| {
            const b = w.building(r.building) orelse return error.NoBuilding;
            if (!b.isMasteredBy(p)) return error.NotMaster;
            const effect: Effect = .{ .rename_building = .{ .building = b, .before = b.name() } };
            b.setName(r.name);
            return effect;
        },
    }
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;

fn labour(building: i32, wage: ?i32, treatment: ?world.Treatment) Command {
    return .{ .labour = .{
        .building = @fromBackingInt(@intCast(building)),
        .wage = if (wage) |v| world.Wage.fromInt(v).? else null,
        .treatment = treatment,
    } };
}

/// player 623 (character 1) owns building 420, player 624 (character 2) building 428; 430 has no owner
fn testWorld(t: *world.TestWorld) struct { w: World, b420: world.Building, b428: world.Building } {
    _ = t.addPlayer(1, 623);
    _ = t.addPlayer(2, 624);
    const b420 = t.addBuilding(0, 420, @fromBackingInt(@intCast(1)), 100, 2);
    const b428 = t.addBuilding(1, 428, @fromBackingInt(@intCast(2)), 100, 2);
    _ = t.addBuilding(2, 430, null, 100, 2);
    return .{ .w = t.world(), .b420 = b420, .b428 = b428 };
}

const p623: NetId = @fromBackingInt(@intCast(623));

test "apply: sets the requested values" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    const e = try apply(&s.w, p623, labour(420, 120, .strict));
    try testing.expectEqual(@as(i32, 100), e.labour.wage);
    try testing.expectEqual(@as(i32, 2), e.labour.treatment);
    try testing.expectEqual(@as(i32, 120), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 3), s.b420.treatment());
    // the other player's building as it was
    try testing.expectEqual(@as(i32, 100), s.b428.wageRate());
}

test "apply: null keeps a setting" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    _ = try apply(&s.w, p623, labour(420, 130, null));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 2), s.b420.treatment());
    _ = try apply(&s.w, p623, labour(420, null, .inhuman));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
    _ = try apply(&s.w, p623, labour(420, null, null));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
}

test "apply: a decoded message's out-of-range values arrive clamped" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    const m = try command.decode(&.{ 1, 623, 420, 200, 9 });
    _ = try apply(&s.w, m.issuer, m.command);
    try testing.expectEqual(@as(i32, 150), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
}

test "apply: idempotent (a repeated or late copy does no harm)" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    _ = try apply(&s.w, p623, labour(420, 70, .strict));
    const e = try apply(&s.w, p623, labour(420, 70, .strict));
    try testing.expectEqual(@as(i32, 70), e.labour.wage);
    try testing.expectEqual(@as(i32, 70), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 3), s.b420.treatment());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    try testing.expectError(error.NoPlayer, apply(&s.w, @fromBackingInt(@intCast(999)), labour(420, 120, .strict)));
    try testing.expectError(error.NoBuilding, apply(&s.w, p623, labour(999, 120, .strict)));
    // another player's building, a building without owner
    try testing.expectError(error.NotOwner, apply(&s.w, p623, labour(428, 120, .strict)));
    try testing.expectError(error.NotOwner, apply(&s.w, p623, labour(430, 120, .strict)));
    for ([_]i32{ 420, 428, 430 }) |id| {
        const b = s.w.building(@fromBackingInt(@intCast(id))).?;
        try testing.expectEqual(@as(i32, 100), b.wageRate());
        try testing.expectEqual(@as(i32, 2), b.treatment());
    }
}

fn rename(building: i32, name: []const u8) Command {
    return .{ .rename_building = .{
        .building = @fromBackingInt(@intCast(building)),
        .name = world.BuildingName.fromBytes(name).?,
    } };
}

test "apply: renames the master's building" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    const e = try apply(&s.w, p623, rename(420, "Haus M\xfcller"));
    try testing.expectEqualStrings("", e.rename_building.before.slice());
    try testing.expectEqualStrings("Haus M\xfcller", s.b420.name().slice());
    const again = try apply(&s.w, p623, rename(420, ""));
    try testing.expectEqualStrings("Haus M\xfcller", again.rename_building.before.slice());
    try testing.expectEqualStrings("", s.b420.name().slice());
    try testing.expectEqualStrings("", s.b428.name().slice());
}

test "apply: the master renames, not the owner" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    // 623 owns 420, 624 is its master
    t.setMaster(s.b420, @fromBackingInt(@intCast(2)));
    try testing.expectError(error.NotMaster, apply(&s.w, p623, rename(420, "Mine")));
    _ = try apply(&s.w, @fromBackingInt(@intCast(624)), rename(420, "Seine"));
    try testing.expectEqualStrings("Seine", s.b420.name().slice());
    // the labour settings stay the owner's
    try testing.expectError(error.NotOwner, apply(&s.w, @fromBackingInt(@intCast(624)), labour(420, 120, null)));
    _ = try apply(&s.w, p623, labour(420, 120, null));
}

test "apply: refused renames change nothing" {
    var t: world.TestWorld = .{};
    const s = testWorld(&t);
    try testing.expectError(error.NoPlayer, apply(&s.w, @fromBackingInt(@intCast(999)), rename(420, "x")));
    try testing.expectError(error.NoBuilding, apply(&s.w, p623, rename(999, "x")));
    // another player's building, a building without master
    try testing.expectError(error.NotMaster, apply(&s.w, p623, rename(428, "x")));
    try testing.expectError(error.NotMaster, apply(&s.w, p623, rename(430, "x")));
    for ([_]i32{ 420, 428, 430 }) |id| {
        try testing.expectEqualStrings("", s.w.building(@fromBackingInt(@intCast(id))).?.name().slice());
    }
}
