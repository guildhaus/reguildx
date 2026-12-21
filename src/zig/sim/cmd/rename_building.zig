//! The building window's command: a building's new name. Only for a building the issuing player is the master of
//! (Building.isMasteredBy), as the building window offers the name only to the master (lcdom.c ai_BuildingWindow).
//! Master and owner are mostly the same character.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const RenameBuilding = @This();

building: world.BuildingId,
name: world.BuildingName,

// ---- the wire: [0] the building, [1..] the name -----------------------------------------------------------------

pub const arg_count = 1 + wire.name_words;

pub fn encode(r: RenameBuilding, args: *[arg_count]i32) void {
    args[0] = @backingInt(r.building);
    wire.encodeName(r.name, args[1..]);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!RenameBuilding {
    return .{
        .building = @fromBackingInt(args[0]),
        .name = try wire.decodeName(args[1..]),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotMaster };

/// The name before, as stored.
pub const Effect = struct {
    building: world.Building,
    before: world.BuildingName,
};

pub fn apply(r: RenameBuilding, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(r.building) orelse return error.NoBuilding;
    if (!b.isMasteredBy(p)) return error.NotMaster;
    const effect: Effect = .{ .building = b, .before = b.name() };
    b.setName(r.name);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(r: RenameBuilding, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: rename by {d} building {d} refused: {s}", .{ @backingInt(issuer), @backingInt(r.building), @errorName(err) });
}

pub fn writeApplied(_: RenameBuilding, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const master = @backingInt(b.master() orelse world.CharId.none);
    const btype = if (b.buildingType()) |t| @tagName(t) else "?";
    const before = e.before.slice();
    const after = b.name();
    const unchanged = if (std.mem.eql(u8, before, after.slice())) " (unchanged)" else "";
    try out.print("pcmd: rename by {d} building {d} ({s}, master {d}): name \"{s}\" -> \"{s}\"{s}", .{
        @backingInt(issuer), @backingInt(b.id()), btype, master, before, after.slice(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.rename_building);

fn rename(building: i32, name: []const u8) command.Command {
    return .{ .rename_building = .{
        .building = @fromBackingInt(building),
        .name = world.BuildingName.fromBytes(name).?,
    } };
}

fn message(building: i32, name: []const u8) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = rename(building, name) };
}

test "encode: a name's wire layout" {
    const w = command.encode(message(420, "Haus M\xfcller"));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 420, 0x73756148, 0x6cfc4d20, 0x0072656c, 0, 0 }, w[0..8]);
    for (w[8..]) |x| try testing.expectEqual(@as(i32, 0), x);
    // 16 bytes: the terminating 0 in the fifth word
    const full = command.encode(message(7, "\xff\xff\xff\xffbbbbccccdddd"));
    try testing.expectEqualSlices(i32, &.{ -1, 0x62626262, 0x63636363, 0x64646464, 0 }, full[3..8]);
}

test "encode and decode a rename: a round trip" {
    const names = [_][]const u8{ "", "x", "Haus M\xfcller", "Gro\xdfe \xc4cker \x80", "abcdefghijklmnop", " a \"b\" ~" };
    for (names) |n| try testing.expectEqualDeep(message(420, n), try command.decode(&command.encode(message(420, n))));
    try testing.expectEqualDeep(message(-5, "\xa0\xff"), try command.decode(&command.encode(message(-5, "\xa0\xff"))));
}

test "decode: refuses a bad name" {
    const ok = command.encode(message(4, "Haus"));
    // too short for the name's words
    try testing.expectError(error.Truncated, command.decode(ok[0..7]));
    _ = try command.decode(ok[0..8]);
    // no terminating 0 in the 20 bytes
    var w = ok;
    for (w[3..8]) |*x| x.* = 0x41414141;
    try testing.expectError(error.BadName, command.decode(&w));
    // 17 bytes and the terminating 0; 16
    w[7] = 0x41;
    try testing.expectError(error.BadName, command.decode(&w));
    w[7] = 0;
    try testing.expectEqual(@as(usize, 16), (try command.decode(&w)).command.rename_building.name.len);
    // a byte after the end
    w = ok;
    w[5] = 0x100;
    try testing.expectError(error.BadName, command.decode(&w));
    w = ok;
    w[7] = std.math.minInt(i32);
    try testing.expectError(error.BadName, command.decode(&w));
    // control characters
    for ([_]i32{ 0x7375610a, 0x7375617f, 0x73756101, 0x0975611f }) |first| {
        w = ok;
        w[3] = first;
        try testing.expectError(error.BadName, command.decode(&w));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));

test "apply: renames the master's building" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    const e = try sim_apply.apply(&s.w, p623, rename(420, "Haus M\xfcller"));
    try testing.expectEqualStrings("", e.rename_building.before.slice());
    try testing.expectEqualStrings("Haus M\xfcller", s.b420.name().slice());
    const again = try sim_apply.apply(&s.w, p623, rename(420, ""));
    try testing.expectEqualStrings("Haus M\xfcller", again.rename_building.before.slice());
    try testing.expectEqualStrings("", s.b420.name().slice());
    try testing.expectEqualStrings("", s.b428.name().slice());
}

test "apply: the master renames, not the owner" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    // 623 owns 420, 624 is its master
    t.setMaster(s.b420, @fromBackingInt(@intCast(2)));
    try testing.expectError(error.NotMaster, sim_apply.apply(&s.w, p623, rename(420, "Mine")));
    _ = try sim_apply.apply(&s.w, @fromBackingInt(@intCast(624)), rename(420, "Seine"));
    try testing.expectEqualStrings("Seine", s.b420.name().slice());
    // the labour settings stay the owner's
    const labour: command.Command = .{ .labour = .{ .building = @fromBackingInt(420), .wage = world.Wage.fromInt(120).? } };
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, @fromBackingInt(@intCast(624)), labour));
    _ = try sim_apply.apply(&s.w, p623, labour);
}

test "apply: refused renames change nothing" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), rename(420, "x")));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, rename(999, "x")));
    // another player's building, a building without master
    try testing.expectError(error.NotMaster, sim_apply.apply(&s.w, p623, rename(428, "x")));
    try testing.expectError(error.NotMaster, sim_apply.apply(&s.w, p623, rename(430, "x")));
    for ([_]i32{ 420, 428, 430 }) |id| {
        try testing.expectEqualStrings("", s.w.building(@fromBackingInt(@intCast(id))).?.name().slice());
    }
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const r = rename(420, "Haus M\xfcller").rename_building;
    const e = try r.apply(&s.w, s.w.player(p623).?);
    try r.writeApplied(p623, e, &out);
    try testing.expectStringStartsWith(out.buffered(), "pcmd: rename by 623 building 420 (");
    try testing.expectStringEndsWith(out.buffered(), ", master 1): name \"\" -> \"Haus M\xfcller\"");
    out = .fixed(&buf);
    try r.writeApplied(p623, try r.apply(&s.w, s.w.player(p623).?), &out);
    try testing.expectStringEndsWith(out.buffered(), "name \"Haus M\xfcller\" -> \"Haus M\xfcller\" (unchanged)");
    out = .fixed(&buf);
    try r.writeRefused(p623, error.NotMaster, &out);
    try testing.expectEqualStrings("pcmd: rename by 623 building 420 refused: NotMaster", out.buffered());
}
