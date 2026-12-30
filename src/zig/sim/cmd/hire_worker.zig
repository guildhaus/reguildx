//! The personnel book's and the mercenary book's hire of a worker for an applicant row (lcdom.c lc_HireWorker). The
//! building's worker hire (the event HE_ARBEITER_EINSTELLEN, a shared kind) asks for the row too, or a new one starts
//! for it, as the book's message started it: the choice is made at the arrival, from the state every machine has.
//!
//! The rule is the books': only the owner opens them (ai_PersonnelBook, ai_MercenaryBook), and the hired worker walks
//! to a room of the building, the one its panel shows, or to its main object. A running hire keeps its own target and
//! staff kind, as the original's click left them.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const HireWorker = @This();

building: world.BuildingId,
row: world.HireRow,
/// null: the building's main object
target: ?world.ObjectId,
staff: world.HireStaff,

// ---- the wire: [0] the building, [1] the row, [2] the target, no_target none, [3] the staff ------------------------

pub const arg_count = 4;

pub const no_target: i32 = -1;

pub fn encode(f: HireWorker, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = f.row.index;
    args[2] = if (f.target) |t| @backingInt(t) else no_target;
    args[3] = @backingInt(f.staff);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!HireWorker {
    if (args[2] < no_target) return error.BadValue;
    return .{
        .building = @fromBackingInt(args[0]),
        .row = world.HireRow.fromInt(args[1]) orelse return error.BadValue,
        .target = if (args[2] == no_target) null else @fromBackingInt(args[2]),
        .staff = std.enums.fromInt(world.HireStaff, args[3]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NoObject, NotInBuilding };

pub const Effect = struct {
    building: world.Building,
    /// the hire that asks for the row; null: none could be made (the event records full)
    hire: ?world.Event,
    joined: bool,
    /// whether the joined hire asked for the row before
    asked: bool,
};

pub fn apply(f: HireWorker, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    const target: ?world.Object = if (f.target) |id| blk: {
        const o = w.object(id) orelse return error.NoObject;
        const home = w.objectBuilding(o) orelse return error.NotInBuilding;
        if (home.id() != b.id()) return error.NotInBuilding;
        break :blk o;
    } else null;
    const title = w.hireTitle(b, f.staff) orelse return error.NoBuilding;
    if (w.workerHire(b)) |e| {
        const asked = e.hireAsked(f.row);
        e.askHire(f.row);
        return .{ .building = b, .hire = e, .joined = true, .asked = asked };
    }
    w.startWorkerHire(.{
        .building = b,
        .player = p,
        .row = f.row,
        .target = target,
        .staff = f.staff,
        .title = title,
    });
    return .{ .building = b, .hire = w.workerHire(b), .joined = false, .asked = false };
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: HireWorker, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try writeHead(f, issuer, out);
    try out.print(" refused: {s}", .{@errorName(err)});
}

pub fn writeApplied(f: HireWorker, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try writeHead(f, issuer, out);
    const h = e.hire orelse return out.writeAll(": no hire made");
    if (e.joined) {
        try out.print(": joined hire {d}, row asked {d} -> 1", .{ @backingInt(h.id()), @intFromBool(e.asked) });
    } else {
        try out.print(": started hire {d}", .{@backingInt(h.id())});
    }
}

fn writeHead(f: HireWorker, issuer: world.NetId, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: hire worker by {d} building {d} row {d} target ", .{
        @backingInt(issuer), @backingInt(f.building), f.row.index,
    });
    if (f.target) |t| try out.print("{d}", .{@backingInt(t)}) else try out.writeAll("main");
    try out.print(" {s}", .{@tagName(f.staff)});
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind_word = @backingInt(command.Kind.hire_worker);

fn hire(building: i32, row: i32, target: ?i32, staff: world.HireStaff) command.Command {
    return .{ .hire_worker = .{
        .building = @fromBackingInt(building),
        .row = world.HireRow.fromInt(row).?,
        .target = if (target) |t| @fromBackingInt(t) else null,
        .staff = staff,
    } };
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
/// any staff kind other than AI_STAFF_MERCENARY
const apprentice_title = 5;

const Setup = struct { w: world.World, b420: world.Building, room: world.Object };

/// building 420 (player 623's) with its room 77 and the apprentices apprentice_title; 428's room 78 (player 624's)
fn hireWorld(t: *world.TestWorld) Setup {
    const s = sim_apply.testWorld(t);
    t.setApprenticeKind(s.b420, apprentice_title);
    const room = t.addStore(0, 77, s.b420);
    _ = t.addStore(1, 78, s.b428);
    return .{ .w = t.world(), .b420 = s.b420, .room = room };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = p623, .command = hire(420, 11, 77, .mercenary) });
    try testing.expectEqualSlices(i32, &.{ kind_word, 623, 420, 11, 77, 1 }, w[0..6]);
    for (w[6..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const main = command.encode(.{ .issuer = p623, .command = hire(420, 0, null, .apprentice) });
    try testing.expectEqualSlices(i32, &.{ 0, no_target, 0 }, main[3..6]);
}

test "encode and decode: a round trip" {
    for ([_]?i32{ 77, 0, null }) |t| {
        for ([_]world.HireStaff{ .apprentice, .mercenary }) |k| {
            const m: command.Message = .{ .issuer = p623, .command = hire(-3, world.hire_rows - 1, t, k) };
            try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
        }
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind_word, 623, 420, 0, 77 }));
    const bad = [_][4]i32{
        .{ 420, -1, 77, 0 }, .{ 420, world.hire_rows, 77, 0 }, .{ 420, 0, no_target - 1, 0 },
        .{ 420, 0, 77, 2 },  .{ 420, 0, 77, -1 },              .{ 420, std.math.minInt(i32), 77, 0 },
    };
    for (bad) |a| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind_word, 623, a[0], a[1], a[2], a[3] }));
    }
}

test "apply: a new hire for the row, which the next click joins" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    const started = (try sim_apply.apply(&s.w, p623, hire(420, 2, 77, .apprentice))).hire_worker;
    try testing.expect(!started.joined);
    const e = started.hire.?;
    try testing.expectEqual(e.id(), s.w.workerHire(s.b420).?.id());
    try testing.expect(e.hireAsked(world.HireRow.fromInt(2).?));
    try testing.expect(!e.hireAsked(world.HireRow.fromInt(3).?));
    const fields: world.TestWorld.HireFields = .{ .title = apprentice_title, .target = 77, .for_net_id = 623 };
    try testing.expectEqual(fields, t.hireFields(e));
    const joined = (try sim_apply.apply(&s.w, p623, hire(420, 3, null, .mercenary))).hire_worker;
    try testing.expect(joined.joined and !joined.asked);
    try testing.expectEqual(e.id(), joined.hire.?.id());
    try testing.expect(e.hireAsked(world.HireRow.fromInt(3).?));
    // the running hire keeps its target and staff kind
    try testing.expectEqual(fields, t.hireFields(e));
    const again = (try sim_apply.apply(&s.w, p623, hire(420, 3, null, .apprentice))).hire_worker;
    try testing.expect(again.joined and again.asked);
}

test "apply: a mercenary's hire to the main object" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    const e = (try sim_apply.apply(&s.w, p623, hire(420, 0, null, .mercenary))).hire_worker.hire.?;
    const want: world.TestWorld.HireFields = .{
        .title = world.TestWorld.mercenary_title,
        .target = world.TestWorld.hire_main_object,
        .for_net_id = 623,
    };
    try testing.expectEqual(want, t.hireFields(e));
}

test "apply: joins the hire of the lowest id" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    const later = t.addWorkerHire(0, 60, s.b420, 623);
    const first = t.addWorkerHire(1, 59, s.b420, 623);
    const r = (try sim_apply.apply(&s.w, p623, hire(420, 1, null, .apprentice))).hire_worker;
    try testing.expectEqual(first.id(), r.hire.?.id());
    try testing.expect(!later.hireAsked(world.HireRow.fromInt(1).?));
}

test "apply: no hire made where the event records are full" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    t.fillEvents(623);
    const r = (try sim_apply.apply(&s.w, p623, hire(420, 0, null, .apprentice))).hire_worker;
    try testing.expectEqual(@as(?world.Event, null), r.hire);
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try hire(420, 0, null, .apprentice).hire_worker.writeApplied(p623, r, &out);
    const line = "pcmd: hire worker by 623 building 420 row 0 target main apprentice: no hire made";
    try testing.expectEqualStrings(line, out.buffered());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    _ = t.addWorkerHire(0, 59, s.b420, 623);
    const events = t.eventsBytes();
    const nobody: world.NetId = @fromBackingInt(999);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, nobody, hire(420, 0, null, .apprentice)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, hire(421, 0, null, .apprentice)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, hire(420, 0, null, .apprentice)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, hire(430, 0, null, .apprentice)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p623, hire(420, 0, 99, .apprentice)));
    try testing.expectError(error.NotInBuilding, sim_apply.apply(&s.w, p623, hire(420, 0, 78, .apprentice)));
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = hireWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p623).?;
    const first = hire(420, 2, 77, .apprentice).hire_worker;
    try first.writeApplied(p623, try first.apply(&s.w, p), &out);
    const started = "pcmd: hire worker by 623 building 420 row 2 target 77 apprentice: started hire 1";
    try testing.expectEqualStrings(started, out.buffered());
    out = .fixed(&buf);
    const second = hire(420, 4, null, .mercenary).hire_worker;
    try second.writeApplied(p623, try second.apply(&s.w, p), &out);
    const joined = "pcmd: hire worker by 623 building 420 row 4 target main mercenary: joined hire 1, row asked 0 -> 1";
    try testing.expectEqualStrings(joined, out.buffered());
    out = .fixed(&buf);
    try second.writeRefused(p624, error.NotOwner, &out);
    const refused = "pcmd: hire worker by 624 building 420 row 4 target main mercenary refused: NotOwner";
    try testing.expectEqualStrings(refused, out.buffered());
}
