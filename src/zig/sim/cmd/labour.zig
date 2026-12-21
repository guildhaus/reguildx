//! The personnel book's command: a building's wage and its workers' treatment, each set or kept. Only for a building
//! the issuing player owns (Building.isOwnedBy).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const Labour = @This();

building: world.BuildingId,
wage: ?world.Wage = null,
treatment: ?world.Treatment = null,

// ---- the wire: [0] the building, [1] the wage, [2] the treatment; keep for a setting that stays as it is ------

pub const arg_count = 3;

pub fn encode(l: Labour, args: *[arg_count]i32) void {
    args[0] = @backingInt(l.building);
    args[1] = if (l.wage) |v| v.percent else wire.keep;
    args[2] = if (l.treatment) |v| @backingInt(v) else wire.keep;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!Labour {
    return .{
        .building = @fromBackingInt(args[0]),
        .wage = try wire.decodeSetting(world.Wage, args[1]),
        .treatment = try wire.decodeSetting(world.Treatment, args[2]),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner };

/// The settings before, as stored.
pub const Effect = struct {
    building: world.Building,
    wage: i32,
    treatment: i32,
};

pub fn apply(l: Labour, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(l.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    const effect: Effect = .{ .building = b, .wage = b.wageRate(), .treatment = b.treatment() };
    if (l.wage) |v| b.setWageRate(v);
    if (l.treatment) |v| b.setTreatment(v);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(l: Labour, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: labour by {d} building {d} refused: {s}", .{ @backingInt(issuer), @backingInt(l.building), @errorName(err) });
}

pub fn writeApplied(_: Labour, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const owner = @backingInt(b.owner() orelse world.CharId.none);
    const btype = if (b.buildingType()) |t| @tagName(t) else "?";
    const unchanged = if (e.wage == b.wageRate() and e.treatment == b.treatment()) " (unchanged)" else "";
    try out.print("pcmd: labour by {d} building {d} ({s}, owner {d}): wage {d} -> {d}, treatment {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(b.id()), btype, owner, e.wage, b.wageRate(), e.treatment, b.treatment(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.labour);
const wage_min = world.Wage.min.percent;
const wage_max = world.Wage.max.percent;

fn labour(building: i32, wage: ?i32, treatment: ?world.Treatment) command.Command {
    return .{ .labour = .{
        .building = @fromBackingInt(building),
        .wage = if (wage) |v| world.Wage.fromInt(v).? else null,
        .treatment = treatment,
    } };
}

fn message(building: i32, wage: ?i32, treatment: ?world.Treatment) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = labour(building, wage, treatment) };
}

test "encode: the wire layout" {
    const w = command.encode(message(420, 120, null));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 420, 120, wire.keep, 0 }, w[0..6]);
    for (w[6..]) |x| try testing.expectEqual(@as(i32, 0), x);
    try testing.expectEqualSlices(i32, &.{ kind, 623, 7, wire.keep, 4 }, command.encode(message(7, null, .inhuman))[0..5]);
    try testing.expectEqualSlices(i32, &.{ kind, 623, 7, wage_min, 0 }, command.encode(message(7, wage_min, .very_lax))[0..5]);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(420, 120, .strict), message(-5, null, null), message(1, wage_min, .very_lax), message(2, wage_max, null) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    // an issuer id above i32's range survives the sign
    var m = message(1, 70, .lax);
    m.issuer = @fromBackingInt(@as(u32, 0xffff_fff0));
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: out-of-range settings are taken to their nearest end" {
    try testing.expectEqualDeep(message(4, wage_max, .inhuman), try command.decode(&.{ kind, 623, 4, 200, 9 }));
    try testing.expectEqualDeep(message(4, wage_min, .very_lax), try command.decode(&.{ kind, 623, 4, 10, 0 }));
    try testing.expectEqualDeep(message(4, wage_min, .normal), try command.decode(&.{ kind, 623, 4, 0, 2 }));
    try testing.expectEqualDeep(message(4, wage_max, null), try command.decode(&.{ kind, 623, 4, std.math.maxInt(i32), wire.keep }));
    try testing.expectEqualDeep(message(4, null, .inhuman), try command.decode(&.{ kind, 623, 4, wire.keep, std.math.maxInt(i32) }));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 4, 100 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 4, -2, 2 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 4, 100, std.math.minInt(i32) }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));

test "apply: sets the requested values" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    const e = try sim_apply.apply(&s.w, p623, labour(420, 120, .strict));
    try testing.expectEqual(@as(i32, 100), e.labour.wage);
    try testing.expectEqual(@as(i32, 2), e.labour.treatment);
    try testing.expectEqual(@as(i32, 120), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 3), s.b420.treatment());
    // the other player's building as it was
    try testing.expectEqual(@as(i32, 100), s.b428.wageRate());
}

test "apply: null keeps a setting" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, labour(420, 130, null));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 2), s.b420.treatment());
    _ = try sim_apply.apply(&s.w, p623, labour(420, null, .inhuman));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
    _ = try sim_apply.apply(&s.w, p623, labour(420, null, null));
    try testing.expectEqual(@as(i32, 130), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
}

test "apply: a decoded message's out-of-range values arrive clamped" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    const m = try command.decode(&.{ kind, 623, 420, 200, 9 });
    _ = try sim_apply.apply(&s.w, m.issuer, m.command);
    try testing.expectEqual(@as(i32, wage_max), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 4), s.b420.treatment());
}

test "apply: idempotent (a repeated or late copy does no harm)" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, labour(420, 70, .strict));
    const e = try sim_apply.apply(&s.w, p623, labour(420, 70, .strict));
    try testing.expectEqual(@as(i32, 70), e.labour.wage);
    try testing.expectEqual(@as(i32, 70), s.b420.wageRate());
    try testing.expectEqual(@as(i32, 3), s.b420.treatment());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), labour(420, 120, .strict)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, labour(999, 120, .strict)));
    // another player's building, a building without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, labour(428, 120, .strict)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, labour(430, 120, .strict)));
    for ([_]i32{ 420, 428, 430 }) |id| {
        const b = s.w.building(@fromBackingInt(@intCast(id))).?;
        try testing.expectEqual(@as(i32, 100), b.wageRate());
        try testing.expectEqual(@as(i32, 2), b.treatment());
    }
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const l = labour(420, 120, null).labour;
    const e = try l.apply(&s.w, s.w.player(p623).?);
    try l.writeApplied(p623, e, &out);
    try testing.expectStringStartsWith(out.buffered(), "pcmd: labour by 623 building 420 (");
    try testing.expectStringEndsWith(out.buffered(), ", owner 1): wage 100 -> 120, treatment 2 -> 2");
    out = .fixed(&buf);
    try l.writeApplied(p623, try l.apply(&s.w, s.w.player(p623).?), &out);
    try testing.expectStringEndsWith(out.buffered(), "treatment 2 -> 2 (unchanged)");
    out = .fixed(&buf);
    try l.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: labour by 623 building 420 refused: NotOwner", out.buffered());
}
