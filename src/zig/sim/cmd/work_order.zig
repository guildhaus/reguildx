//! The master letter's command: one order flag of the work settings, which the building's master follows (he runs it,
//! hires its staff, buys its carts and upgrades; ai.c) and a master hired later takes over (cm.c cm_ExHire). Set,
//! not toggled: the checkbox's new value. Only for a building the issuing player owns (Building.isOwnedBy) that has
//! a master (World.buildingMaster) and whose letter shows the work settings (World.hasWorkSettings), as only then
//! lcamt.c ai_MasterLetterWindow opens ai_MasterLetterSettings. The original sent the master's whole flags to the
//! master and the building as field deltas; the port sets the one flag in both and leaves the master's other bits,
//! the marks of the AI of the machine that runs him, as they are.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const WorkOrder = @This();

building: world.BuildingId,
order: world.WorkOrder,
on: bool,

// ---- the wire: [0] the building, [1] the order flag, [2] 0 cleared or 1 set -------------------------------------

pub const arg_count = 3;

pub fn encode(f: WorkOrder, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = @backingInt(f.order);
    args[2] = @intFromBool(f.on);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!WorkOrder {
    return .{
        .building = @fromBackingInt(args[0]),
        .order = std.enums.fromInt(world.WorkOrder, args[1]) orelse return error.BadValue,
        .on = (std.math.cast(u1, args[2]) orelse return error.BadValue) != 0,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NoWorkSettings, NoMaster };

pub const Effect = struct {
    building: world.Building,
    master: world.CharId,
    order: world.WorkOrder,
    on: bool,
};

pub fn apply(f: WorkOrder, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.hasWorkSettings(b)) return error.NoWorkSettings;
    const m = w.buildingMaster(b) orelse return error.NoMaster;
    const effect: Effect = .{ .building = b, .master = m.id(), .order = f.order, .on = b.workOrder(f.order) };
    b.setWorkOrder(f.order, f.on);
    m.setWorkOrder(f.order, f.on);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: WorkOrder, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: work order by {d} building {d} refused: {s}", .{ @backingInt(issuer), @backingInt(f.building), @errorName(err) });
}

/// The building's flag before and after; the master's flag is set alike, his other bits are local (netsum.c).
pub fn writeApplied(_: WorkOrder, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const now = b.workOrder(e.order);
    const unchanged = if (e.on == now) " (unchanged)" else "";
    try out.print("pcmd: work order by {d} building {d} (master {d}): {s} {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(b.id()), @backingInt(e.master), @tagName(e.order), @intFromBool(e.on), @intFromBool(now), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.work_order);
const staff: i32 = @backingInt(world.WorkOrder.staff);

fn set(building: i32, order: world.WorkOrder, on: bool) command.Command {
    return .{ .work_order = .{ .building = @fromBackingInt(building), .order = order, .on = on } };
}

fn message(building: i32, order: world.WorkOrder, on: bool) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(building, order, on) };
}

test "encode: the wire layout" {
    const w = command.encode(message(420, .staff, true));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 420, staff, @intFromBool(true) }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    inline for (@typeInfo(world.WorkOrder).@"enum".field_names) |name| {
        for ([_]bool{ false, true }) |on| {
            const m = message(420, @field(world.WorkOrder, name), on);
            try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
        }
    }
    const m = message(-5, .active, false);
    try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: refuses garbage" {
    const on: i32 = @intFromBool(true);
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 420, staff }));
    const all: i32 = c: {
        var v: i32 = 0;
        inline for (@typeInfo(world.WorkOrder).@"enum".field_names) |name| v |= @backingInt(@field(world.WorkOrder, name));
        break :c v;
    };
    // no flag, several at once, a flag above the checkboxes'
    for ([_]i32{ 0, all, all + 1, -1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 420, v, on }));
    }
    for ([_]i32{ -1, on + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, 420, staff, v }));
    }
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

fn masterWorld(t: *world.TestWorld) struct { w: world.World, house: world.Building, master: world.Master } {
    const s = sim_apply.testWorld(t);
    const master = t.addMaster(3, s.b428);
    return .{ .w = t.world(), .house = s.b428, .master = master };
}

test "apply: sets and clears the flag in the building and its master, the master's other bits stay" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    const marks = t.masterFlags(s.master);
    const flag: u32 = @intCast(staff);
    const e = try sim_apply.apply(&s.w, p624, set(428, .staff, true));
    try testing.expect(!e.work_order.on);
    try testing.expect(s.house.workOrder(.staff));
    try testing.expectEqual(marks, t.masterFlags(s.master));
    // set, not toggled: on again stays on
    _ = try sim_apply.apply(&s.w, p624, set(428, .staff, true));
    try testing.expect(s.house.workOrder(.staff));
    _ = try sim_apply.apply(&s.w, p624, set(428, .staff, false));
    try testing.expect(!s.house.workOrder(.staff));
    try testing.expectEqual(marks & ~flag, t.masterFlags(s.master));
    try testing.expect(!s.house.workOrder(.active) and !s.house.workOrder(.carts) and !s.house.workOrder(.upgrades));
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    const before = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), set(428, .staff, true)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, set(999, .staff, true)));
    // another player's building, one without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(428, .staff, true)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, set(430, .staff, true)));
    // the player's building without a master: its letter offers the hire only
    try testing.expectError(error.NoMaster, sim_apply.apply(&s.w, p623, set(420, .staff, true)));
    try testing.expectEqualSlices(u8, &before, &t.buildingsAndCharsBytes());
}

test "apply: no work settings of a bank, no master of a worker or the jobless" {
    var t: world.TestWorld = .{};
    _ = sim_apply.testWorld(&t);
    const bank = t.addBank(3, 440, @fromBackingInt(@intCast(2)), world.BankFee.min.percent, world.BankFee.min.percent);
    _ = t.addMaster(3, bank);
    const w = t.world();
    try testing.expectError(error.NoWorkSettings, sim_apply.apply(&w, p624, set(440, .active, false)));
    var t_worker: world.TestWorld = .{};
    const s = masterWorld(&t_worker);
    t_worker.makeWorker(s.master);
    try testing.expectError(error.NoMaster, sim_apply.apply(&s.w, p624, set(428, .staff, true)));
    var t_jobless: world.TestWorld = .{};
    const s_jobless = masterWorld(&t_jobless);
    t_jobless.dropJob(s_jobless.master);
    try testing.expectError(error.NoMaster, sim_apply.apply(&s_jobless.w, p624, set(428, .staff, true)));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = set(428, .staff, true).work_order;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings("pcmd: work order by 624 building 428 (master 3): staff 0 -> 1", out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: work order by 623 building 428 refused: NotOwner", out.buffered());
}
