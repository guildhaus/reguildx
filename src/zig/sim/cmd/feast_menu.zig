//! The feast window's picks: the menu and the musicians of the next feast a home gives, kept in its salon's record
//! (lcdom.c ai_FeastWindow, which sent each pick as a field delta carrying the new value) and read when the feast
//! begins (he_person.c he_RunFeast). Either may stay as it is (wire.keep): the window sends each at its own click.
//! Only for a salon (World.isSalon: the same bytes of other objects are another kind's data) in a building the
//! issuing player owns, as only the owner enters a home (f3gmt.c gm_PermissionBits, lc.c ai_MayEnterBuilding); not
//! while the home's feast is planned or running (World.buildingFeast), when the window shows that feast instead of
//! the picks; musicians other than none only with a music room (World.hasRoom), the stage the window offers
//! them for.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const FeastMenu = @This();

room: world.ObjectId,
/// null: kept
menu: ?world.FeastPick,
/// null: kept
music: ?world.FeastPick,

// ---- the wire: [0] the salon, [1] the menu, [2] the musicians, each pick or wire.keep --------------------------

pub const arg_count = 3;

pub fn encode(f: FeastMenu, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.room);
    args[1] = encodePick(f.menu);
    args[2] = encodePick(f.music);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!FeastMenu {
    return .{ .room = @fromBackingInt(args[0]), .menu = try decodePick(args[1]), .music = try decodePick(args[2]) };
}

fn encodePick(v: ?world.FeastPick) i32 {
    return if (v) |p| p.rank else wire.keep;
}

fn decodePick(v: i32) wire.DecodeError!?world.FeastPick {
    if (v == wire.keep) return null;
    return world.FeastPick.fromInt(v) orelse error.BadValue;
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoObject, NoBuilding, NotOwner, NotSalon, FeastPlanned, NoMusicRoom };

pub const Effect = struct {
    room: world.Object,
    building: world.BuildingId,
    menu: u8,
    music: u8,
};

pub fn apply(f: FeastMenu, w: *const world.World, p: world.Player) ApplyError!Effect {
    const room = w.object(f.room) orelse return error.NoObject;
    const b = w.objectBuilding(room) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.isSalon(room)) return error.NotSalon;
    if (w.buildingFeast(b) != null) return error.FeastPlanned;
    if (f.music) |m| {
        if (m.rank != world.FeastPick.least.rank and !w.hasRoom(b, .music_room)) return error.NoMusicRoom;
    }
    const effect: Effect = .{ .room = room, .building = b.id(), .menu = room.feastMenu(), .music = room.feastMusic() };
    if (f.menu) |m| room.setFeastMenu(m);
    if (f.music) |m| room.setFeastMusic(m);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: FeastMenu, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: feast menu by {d} object {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.room), @errorName(err),
    });
}

pub fn writeApplied(_: FeastMenu, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const o = e.room;
    const unchanged = if (e.menu == o.feastMenu() and e.music == o.feastMusic()) " (unchanged)" else "";
    try out.print("pcmd: feast menu by {d} object {d} (building {d}): menu {d} -> {d}, music {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(o.id()), @backingInt(e.building), e.menu, o.feastMenu(), e.music,
        o.feastMusic(),      unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.feast_menu);
const best: world.FeastPick = .{ .rank = 0 };
const least = world.FeastPick.least;
const keep = wire.keep;

fn set(room: i32, menu: ?world.FeastPick, music: ?world.FeastPick) command.Command {
    return .{ .feast_menu = .{ .room = @fromBackingInt(room), .menu = menu, .music = music } };
}

fn message(room: i32, menu: ?world.FeastPick, music: ?world.FeastPick) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(room, menu, music) };
}

test "encode: the wire layout" {
    const w = command.encode(message(450, least, null));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 450, least.rank, keep }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (0..world.FeastPick.count) |v| {
        const p = world.FeastPick.fromInt(@intCast(v)).?;
        for ([_]command.Message{ message(450, p, null), message(450, null, p), message(-5, p, p) }) |m| {
            try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
        }
    }
    const m = message(450, null, null);
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 450, 0 }));
    for ([_]i32{ keep - 1, world.FeastPick.count, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 450, v, keep }));
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 450, keep, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, the salon 450 of building 428 (player 624) and its room 451, no salon; the salon 452 of building 420
/// (player 623) with the music room 453
fn feastWorld(t: *world.TestWorld) struct {
    w: world.World,
    salon: world.Object,
    staged: world.Object,
    staged_home: world.Building,
} {
    const s = sim_apply.testWorld(t);
    const salon = t.addSalon(0, 450, s.b428);
    _ = t.addCellar(1, 451, s.b428);
    const staged = t.addSalon(2, 452, s.b420);
    _ = t.addMusicRoom(3, 453, s.b420);
    return .{ .w = t.world(), .salon = salon, .staged = staged, .staged_home = s.b420 };
}

test "apply: sets the picks sent, keeps the others" {
    var t: world.TestWorld = .{};
    const s = feastWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(450, best, null));
    try testing.expectEqual(least.rank, e.feast_menu.menu);
    try testing.expectEqual(best.rank, s.salon.feastMenu());
    try testing.expectEqual(least.rank, s.salon.feastMusic());
    // without a music room only no musicians, as the window sends them
    _ = try sim_apply.apply(&s.w, p624, set(450, null, least));
    try testing.expectEqual(best.rank, s.salon.feastMenu());
    // with one, any
    _ = try sim_apply.apply(&s.w, p623, set(452, null, best));
    try testing.expectEqual(best.rank, s.staged.feastMusic());
    try testing.expectEqual(least.rank, s.staged.feastMenu());
    _ = try sim_apply.apply(&s.w, p623, set(452, best, least));
    try testing.expectEqual(best.rank, s.staged.feastMenu());
    try testing.expectEqual(least.rank, s.staged.feastMusic());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = feastWorld(&t);
    const before = t.objectsBytes();
    const nobody: world.NetId = @fromBackingInt(@intCast(999));
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, nobody, set(450, best, null)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p624, set(999, best, null)));
    // the own building's room that is no salon; another player's salon
    try testing.expectError(error.NotSalon, sim_apply.apply(&s.w, p624, set(451, best, null)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(450, best, null)));
    // musicians without a music room, also with the menu, which then stays too
    try testing.expectError(error.NoMusicRoom, sim_apply.apply(&s.w, p624, set(450, best, best)));
    // the home's feast, planned or running; another home's leaves the picks open
    _ = t.addFeast(0, 70, s.staged_home);
    try testing.expectError(error.FeastPlanned, sim_apply.apply(&s.w, p623, set(452, best, null)));
    try testing.expectEqualSlices(u8, &before, &t.objectsBytes());
    _ = try sim_apply.apply(&s.w, p624, set(450, best, null));
    try testing.expectEqual(best.rank, s.salon.feastMenu());
}

test "apply: a salon held by no building" {
    var t: world.TestWorld = .{};
    const s = feastWorld(&t);
    t.setListHolder(s.salon, 999);
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, set(450, best, null)));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = feastWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p624).?;
    const f = set(450, best, null).feast_menu;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(
        &want,
        "pcmd: feast menu by 624 object 450 (building 428): menu {d} -> {d}, music {d} -> {d}",
        .{ least.rank, best.rank, least.rank, least.rank },
    ), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), try std.fmt.bufPrint(
        &want,
        "menu {d} -> {d}, music {d} -> {d} (unchanged)",
        .{ best.rank, best.rank, least.rank, least.rank },
    ));
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: feast menu by 623 object 450 refused: NotOwner", out.buffered());
}
