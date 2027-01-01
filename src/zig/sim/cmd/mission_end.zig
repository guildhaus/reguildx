//! The choice at the end of a player's mission (mission.c ai_MissionCompleteSingle, ai_MissionCompleteDialog,
//! ai_MissionNextDialog): the mission check found it done and made him the mission partner (he_b.c
//! he_RunMissionCheck), whose machine shows him the choice while the others wait for it. Every machine frees his
//! mission, gives him the next, sets the mission mode, ends the game on quit and clears the partner.
//!
//! next with a type is the single player's choice (ai_ChooseMissionFrom): a kind above the done mission's (the lower
//! ones disabled; all without a done mission) and below the shared kind, the mission mode its kind. next without one
//! is the network's dialogs': the type drawn from the simulation's generator, in the mission mode of the shared kind
//! one of that kind (the next mission of all players), else one of the kind after the done mission's, which the dialog
//! offers below MissionKind.next_below; the mode stays. none and quit: no next mission, the mode none; quit ends the
//! game on every machine. Only the mission partner chooses, as only his machine shows the choice.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const MissionEnd = @This();

choice: world.MissionEnd,
/// next's type; null: drawn (and none, quit)
next: ?world.MissionType,

// ---- the wire: [0] the choice, [1] next's type (0: drawn; none, quit: 0) ------------------------------------------

pub const arg_count = 2;

pub fn encode(f: MissionEnd, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.choice);
    args[1] = if (f.next) |t| @backingInt(t) else drawn;
}

const drawn = world.mission_type_drawn;

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!MissionEnd {
    const choice = std.enums.fromInt(world.MissionEnd, args[0]) orelse return error.BadValue;
    if (args[1] != drawn and choice != .next) return error.BadValue;
    const t = std.math.cast(u8, args[1]) orelse return error.BadValue;
    return .{ .choice = choice, .next = if (t == drawn) null else @fromBackingInt(t) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NotPartner, NoMission, NoMissionType, KindNotOffered, MissionsFull };

pub const Effect = struct {
    /// the done mission's type; null: none
    done: ?world.MissionType,
    /// the next mission's record, its place in the table
    next: ?world.Mission,
    slot: usize = 0,
    mode: ?world.MissionKind,
    /// the mode after it
    mode_after: ?world.MissionKind,
};

pub fn apply(f: MissionEnd, w: *const world.World, p: world.Player) ApplyError!Effect {
    if (w.missionPartner() != p.netId()) return error.NotPartner;
    const done = w.runningMission(p);
    const done_type = if (done) |m| m.missionType() else null;
    const done_kind = if (done_type) |t| w.missionKind(t) else null;
    const mode = w.missionMode();
    var mode_after: ?world.MissionKind = null;
    var next: ?world.Mission = null;
    var next_type: ?world.MissionType = null;
    if (f.choice == .next) {
        if (f.next) |t| {
            const k = w.missionKind(t) orelse return error.NoMissionType;
            const lowest: u8 = if (done_kind) |d| d.kind + 1 else 0;
            if (k.kind < lowest or k.kind >= world.MissionKind.shared.kind) return error.KindNotOffered;
            mode_after = k;
            next_type = t;
        } else mode_after = mode;
        next = w.missionSlot(done, mode_after) orelse return error.MissionsFull;
        if (f.next == null) {
            const k: world.MissionKind = if (mode != null and mode.?.kind == world.MissionKind.shared.kind)
                world.MissionKind.shared
            else k: {
                const d = done_kind orelse return error.NoMission;
                if (d.kind + 1 >= world.MissionKind.next_below) return error.KindNotOffered;
                break :k .{ .kind = d.kind + 1 };
            };
            // the last check: the draw moves the generator only when it finds a type
            next_type = w.drawMissionType(k) orelse return error.NoMissionType;
        }
    }
    const effect: Effect = .{
        .done = done_type,
        .next = next,
        .slot = if (next) |m| m.index(w.*) else 0,
        .mode = mode,
        .mode_after = mode_after,
    };
    if (done) |m| m.clear();
    if (next) |m| m.give(p.netId(), next_type.?);
    w.setMissionMode(mode_after);
    if (f.choice == .quit) w.endGame();
    w.setMissionPartner(null);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

fn writeChoice(f: MissionEnd, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("{s}", .{@tagName(f.choice)});
    if (f.choice == .next) try writeType(" type ", f.next, "drawn", out);
}

fn writeType(
    prefix: []const u8,
    t: ?world.MissionType,
    none: []const u8,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("{s}", .{prefix});
    if (t) |v| try out.print("{d}", .{@backingInt(v)}) else try out.print("{s}", .{none});
}

fn writeMode(k: ?world.MissionKind, out: *std.Io.Writer) std.Io.Writer.Error!void {
    if (k) |v| try out.print("{d}", .{v.kind}) else try out.print("none", .{});
}

pub fn writeRefused(f: MissionEnd, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: mission end by {d} ", .{@backingInt(issuer)});
    try f.writeChoice(out);
    try out.print(" refused: {s}", .{@errorName(err)});
}

pub fn writeApplied(f: MissionEnd, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: mission end by {d} ", .{@backingInt(issuer)});
    try f.writeChoice(out);
    try writeType(": mission ", e.done, "none", out);
    try writeType(" -> ", if (e.next) |m| m.missionType() else null, "none", out);
    if (e.next != null) try out.print(" in slot {d}", .{e.slot});
    try out.print(", mode ", .{});
    try writeMode(e.mode, out);
    try out.print(" -> ", .{});
    try writeMode(e.mode_after, out);
    if (f.choice == .quit) try out.print(", game over", .{});
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.mission_end);
const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);

fn endOf(choice: world.MissionEnd, next: ?u8) command.Command {
    return .{ .mission_end = .{ .choice = choice, .next = if (next) |t| @fromBackingInt(t) else null } };
}

/// the types 1 and 2 of kind 0, 5 and 6 of kind 1, 21 of kind 3, 30 of kind 4, 43 and 44 of the shared kind; player
/// 623's done mission of type 1 in record 1, player 624's of type 2 in record 2; 623 the partner, the mode 0
fn missionWorld(t: *world.TestWorld) world.World {
    _ = sim_apply.testWorld(t);
    const types = [_][2]i32{
        .{ 1, 0 }, .{ 2, 0 }, .{ 5, 1 }, .{ 6, 1 }, .{ 21, 3 }, .{ 30, 4 }, .{ 43, 5 }, .{ 44, 5 },
    };
    for (types, 0..) |v, i| t.addMissionType(i, v[0], v[1]);
    _ = t.addMission(1, 623, 1);
    _ = t.addMission(2, 624, 2);
    t.setMissionPartner(623);
    t.setMissionMode(0);
    return t.world();
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = p623, .command = endOf(.next, 5) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, @backingInt(world.MissionEnd.next), 5 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const q = command.encode(.{ .issuer = p623, .command = endOf(.quit, null) });
    try testing.expectEqualSlices(i32, &.{ kind, 623, @backingInt(world.MissionEnd.quit), 0 }, q[0..4]);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Command{ endOf(.next, 5), endOf(.next, null), endOf(.none, null), endOf(.quit, null) };
    for (cases) |cmd| {
        const m: command.Message = .{ .issuer = p623, .command = cmd };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    const next = @backingInt(world.MissionEnd.next);
    const none = @backingInt(world.MissionEnd.none);
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, next }));
    for ([_]i32{ 0, 4, -1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, v, 0 }));
    }
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, none, 5 }));
    for ([_]i32{ -1, 256, std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, next, v }));
    }
}

fn expectMission(m: world.Mission, t: ?u8, owner: ?world.NetId) !void {
    try testing.expectEqual(if (t) |v| @as(?world.MissionType, @fromBackingInt(v)) else null, m.missionType());
    if (owner) |o| try testing.expectEqual(o, m.owner());
}

fn expectMode(w: world.World, mode: ?u8) !void {
    try testing.expectEqual(if (mode) |k| @as(?world.MissionKind, .{ .kind = k }) else null, w.missionMode());
}

test "apply: the chosen next mission in the first free record, the mode its kind" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    const e = try sim_apply.apply(&w, p623, endOf(.next, 5));
    try testing.expectEqual(@as(usize, 0), e.mission_end.slot);
    try expectMission(t.missionAt(0), 5, p623);
    try expectMission(t.missionAt(1), null, null);
    try expectMission(t.missionAt(2), 2, p624);
    try expectMode(w, 1);
    try testing.expectEqual(null, w.missionPartner());
    try testing.expectEqual(@as(u32, 0), t.draws());
    try testing.expect(!w.gameEnded());
    // the partner is gone: a second choice is refused
    try testing.expectError(error.NotPartner, sim_apply.apply(&w, p623, endOf(.next, 6)));
}

test "apply: a drawn next mission of the kind after the done one's, the mode kept" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    _ = t.addMission(0, 624, 30);
    _ = try sim_apply.apply(&w, p623, endOf(.next, null));
    const drawn_type = @backingInt(t.missionAt(1).missionType().?);
    try testing.expect(drawn_type == 5 or drawn_type == 6);
    try testing.expectEqual(p623, t.missionAt(1).owner());
    try expectMode(w, 0);
    try testing.expectEqual(@as(u32, 1), t.draws());
    try testing.expectEqual(null, w.missionPartner());
}

test "apply: in the shared mode the next of the shared kind, in the first record" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    t.setMissionMode(world.MissionKind.shared.kind);
    _ = t.addMission(1, 623, 0);
    _ = t.addMission(0, 623, 43);
    _ = try sim_apply.apply(&w, p623, endOf(.next, null));
    const drawn_type = @backingInt(t.missionAt(0).missionType().?);
    try testing.expect(drawn_type == 43 or drawn_type == 44);
    try testing.expectEqual(p623, t.missionAt(0).owner());
    try expectMode(w, world.MissionKind.shared.kind);
}

test "apply: none and quit free the mission, the mode none; quit ends the game" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    _ = try sim_apply.apply(&w, p623, endOf(.none, null));
    try expectMission(t.missionAt(1), null, null);
    try expectMode(w, null);
    try testing.expectEqual(null, w.missionPartner());
    try testing.expect(!w.gameEnded());
    var u: world.TestWorld = .{};
    const v = missionWorld(&u);
    _ = try sim_apply.apply(&v, p623, endOf(.quit, null));
    try expectMission(u.missionAt(1), null, null);
    try expectMode(v, null);
    try testing.expect(v.gameEnded());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    const before = t.missionState();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&w, @fromBackingInt(999), endOf(.none, null)));
    try testing.expectError(error.NotPartner, sim_apply.apply(&w, p624, endOf(.none, null)));
    try testing.expectError(error.NoMissionType, sim_apply.apply(&w, p623, endOf(.next, 99)));
    // a kind not above the done mission's, and the shared kind, which the single player's choice does not offer
    try testing.expectError(error.KindNotOffered, sim_apply.apply(&w, p623, endOf(.next, 2)));
    try testing.expectError(error.KindNotOffered, sim_apply.apply(&w, p623, endOf(.next, 43)));
    try testing.expectEqualDeep(before, t.missionState());
    // drawn after a mission of kind 3: the dialog offers no next
    _ = t.addMission(1, 623, 21);
    const late = t.missionState();
    try testing.expectError(error.KindNotOffered, sim_apply.apply(&w, p623, endOf(.next, null)));
    try testing.expectEqualDeep(late, t.missionState());
    // drawn without a done mission: no kind to follow
    _ = t.addMission(1, 623, 0);
    const gone = t.missionState();
    try testing.expectError(error.NoMission, sim_apply.apply(&w, p623, endOf(.next, null)));
    try testing.expectEqualDeep(gone, t.missionState());
    // no record free for the next
    for ([_]usize{ 0, 1, 3 }) |i| _ = t.addMission(i, 624, 30);
    const full = t.missionState();
    try testing.expectError(error.MissionsFull, sim_apply.apply(&w, p623, endOf(.next, 5)));
    try testing.expectEqualDeep(full, t.missionState());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const w = missionWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = endOf(.next, 5).mission_end;
    try f.writeApplied(p623, try f.apply(&w, w.player(p623).?), &out);
    const next = "pcmd: mission end by 623 next type 5: mission 1 -> 5 in slot 0, mode 0 -> 1";
    try testing.expectEqualStrings(next, out.buffered());
    out = .fixed(&buf);
    try f.writeRefused(p624, error.NotPartner, &out);
    try testing.expectEqualStrings("pcmd: mission end by 624 next type 5 refused: NotPartner", out.buffered());
    var u: world.TestWorld = .{};
    const v = missionWorld(&u);
    const q = endOf(.quit, null).mission_end;
    out = .fixed(&buf);
    try q.writeApplied(p623, try q.apply(&v, v.player(p623).?), &out);
    const quit = "pcmd: mission end by 623 quit: mission 1 -> none, mode 0 -> none, game over";
    try testing.expectEqualStrings(quit, out.buffered());
    out = .fixed(&buf);
    try endOf(.next, null).mission_end.writeRefused(p623, error.NoMission, &out);
    try testing.expectEqualStrings("pcmd: mission end by 623 next type drawn refused: NoMission", out.buffered());
}
