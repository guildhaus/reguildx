//! The store window's orders (lcdom.c ai_StorageWindow): a slot of one of the store's two rows (the first button,
//! ai_NewStorageSlotWindow's choice) or a unit of its capacity (the second, confirmed). The player pays the order's
//! price to none and books it on the player's round report's other purchases; a slot joins the building's running
//! slot order of the row, or starts one, and the capacity starts a store extension. Both add to the store two hours on
//! (he_c.c he_AllocSlotOrderStore).
//!
//! The rule is the window's: only the owner opens it, not while the player's master runs the building
//! (sv_CheckCharacterFlag); a row's slots stop at the type's limit, those on order counted; a general store has only
//! the first row; the capacity stops at store_capacity_max, not while an extension runs and not in the tutorial. The
//! original added a joined slot to the running order on the issuer's machine alone; every machine adds it on arrival.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const StoreOrder = @This();

building: world.BuildingId,
store: world.ObjectId,
order: world.StoreOrder,

// ---- the wire: [0] the building, [1] the store, [2] the order ------------------------------------------------------

pub const arg_count = 3;

pub fn encode(f: StoreOrder, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = @backingInt(f.store);
    args[2] = @backingInt(f.order);
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!StoreOrder {
    return .{
        .building = @fromBackingInt(args[0]),
        .store = @fromBackingInt(args[1]),
        .order = std.enums.fromInt(world.StoreOrder, args[2]) orelse return error.BadValue,
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{
    NoBuilding,
    NotOwner,
    MasterRuns,
    NoObject,
    NotStore,
    NotInBuilding,
    NoRow,
    Full,
    Running,
    Tutorial,
    NoInventory,
} || world.World.MoneyError;

pub const Effect = struct {
    building: world.Building,
    /// the order that took it; null: none could be made (the event records full)
    order: ?world.Event,
    joined: bool,
    /// the joined order's slots of the row before
    ordered: i32,
    money: Change,

    const Change = struct { before: i32, after: i32 };
};

pub fn apply(f: StoreOrder, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (w.buildingMaster(b)) |m| {
        if (m.workOrder(.active)) return error.MasterRuns;
    }
    const store = w.object(f.store) orelse return error.NoObject;
    const kind = store.storeKind() orelse return error.NotStore;
    const home = w.objectBuilding(store) orelse return error.NotInBuilding;
    if (home.id() != b.id()) return error.NotInBuilding;
    const running: ?world.Event = if (f.order.row()) |row| blk: {
        const max = w.slotLevelMax(b, kind, row);
        if (max == 0) return error.NoRow;
        const order = w.slotOrder(b, row);
        const ordered = if (order) |o| o.slotsOrdered(row) else 0;
        if (@as(i32, store.slotLevel(row)) + ordered >= max) return error.Full;
        break :blk order;
    } else blk: {
        if (w.isTutorial()) return error.Tutorial;
        if (store.capacity() >= world.store_capacity_max) return error.Full;
        if (w.storeExtension(b) != null) return error.Running;
        break :blk null;
    };
    const holder = w.inventory(p.id()) orelse return error.NoInventory;
    const before = w.money(holder);
    const price = f.order.price();
    try w.moveMoney(holder, null, price);
    if (w.roundFigures(p)) |r| r.book(.other, .{ .units = price.units });
    var effect: Effect = .{
        .building = b,
        .order = running,
        .joined = running != null,
        .ordered = 0,
        .money = .{ .before = before, .after = w.money(holder) },
    };
    if (running) |o| {
        const row = f.order.row().?;
        effect.ordered = o.slotsOrdered(row);
        o.orderSlot(row);
    } else {
        w.startStoreOrder(.{ .building = b, .player = p, .store = store, .row = f.order.row() });
        effect.order = if (f.order.row()) |row| w.slotOrder(b, row) else w.storeExtension(b);
    }
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: StoreOrder, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try writeHead(f, issuer, out);
    try out.print(" refused: {s}", .{@errorName(err)});
}

pub fn writeApplied(f: StoreOrder, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try writeHead(f, issuer, out);
    if (e.order) |o| {
        if (e.joined) {
            const row = f.order.row().?;
            try out.print(": joined order {d}, {s} {d} -> {d}", .{
                @backingInt(o.id()), @tagName(row), e.ordered, o.slotsOrdered(row),
            });
        } else {
            try out.print(": started order {d}", .{@backingInt(o.id())});
        }
    } else {
        try out.writeAll(": no order made");
    }
    try out.print(", money {d} -> {d}", .{ e.money.before, e.money.after });
}

fn writeHead(f: StoreOrder, issuer: world.NetId, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: store order by {d} building {d} store {d} {s}", .{
        @backingInt(issuer), @backingInt(f.building), @backingInt(f.store), @tagName(f.order),
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind_word = @backingInt(command.Kind.store_order);

fn orderOf(building: i32, store: i32, order: world.StoreOrder) command.Command {
    return .{ .store_order = .{
        .building = @fromBackingInt(building),
        .store = @fromBackingInt(store),
        .order = order,
    } };
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);
const slot_price: i32 = world.StoreOrder.first_slot.price().units;
const capacity_price: i32 = world.StoreOrder.capacity.price().units;
/// more than any three orders cost
const start_money = 100000;
/// player 623's
const me: world.CharId = @fromBackingInt(1);

const Setup = struct { w: world.World, b420: world.Building, store: world.Object };

/// building 420 (player 623's, with a round report) with its store 77 at levels 1 and 0 of the limits 3 and 1,
/// capacity 1; 428 (player 624's) with its store 78; player 623's money start_money, its object 4997
fn storeWorld(t: *world.TestWorld, money: i32) Setup {
    const s = sim_apply.testWorld(t);
    t.setRecord(s.w.player(p623).?, 0);
    t.setSlotLimits(s.b420, 3, 1, 2);
    const store = t.addStore(0, 77, s.b420);
    t.setStoreLevels(store, 1, 0, 1);
    _ = t.addStore(1, 78, s.b428);
    _ = t.addMoney(2, s.w.inventory(me).?, money);
    return .{ .w = t.world(), .b420 = s.b420, .store = store };
}

fn moneyOf(s: Setup) i32 {
    return s.w.money(s.w.inventory(me).?);
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = p623, .command = orderOf(420, 77, .second_slot) });
    const second: i32 = @backingInt(world.StoreOrder.second_slot);
    try testing.expectEqualSlices(i32, &.{ kind_word, 623, 420, 77, second }, w[0..5]);
    for (w[5..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (std.enums.values(world.StoreOrder)) |o| {
        const m: command.Message = .{ .issuer = p623, .command = orderOf(-3, 77, o) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind_word, 623, 420, 77 }));
    const capacity: i32 = @backingInt(world.StoreOrder.capacity);
    for ([_]i32{ 0, capacity + 1, -1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind_word, 623, 420, 77, v }));
    }
}

test "apply: a slot starts an order, the next joins it, then the row is full" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    const started = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot))).store_order;
    try testing.expect(!started.joined);
    const e = started.order.?;
    const fields: world.TestWorld.StoreOrderFields = .{
        .extension = false,
        .store = 77,
        .counts = .{ 1, 0 },
        .for_net_id = 623,
    };
    try testing.expectEqual(fields, t.storeOrderFields(e));
    try testing.expectEqual(start_money - slot_price, moneyOf(s));
    const joined = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot))).store_order;
    try testing.expect(joined.joined);
    try testing.expectEqual(e.id(), joined.order.?.id());
    try testing.expectEqual(@as(i32, 1), joined.ordered);
    try testing.expectEqual(@as(i32, 2), e.slotsOrdered(.first));
    try testing.expectEqual(start_money - 2 * slot_price, moneyOf(s));
    const figures = s.w.roundFigures(s.w.player(p623).?).?;
    try testing.expectEqual(2 * slot_price, figures.spent(.other));
    try testing.expectError(error.Full, sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot)));
}

test "apply: the second row starts an order of its own" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    const first = t.addSlotOrder(3, 40, s.b420, s.store, 1, 0);
    const r = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .second_slot))).store_order;
    try testing.expect(!r.joined);
    try testing.expect(r.order.?.id() != first.id());
    try testing.expectEqual(@as(i32, 1), r.order.?.slotsOrdered(.second));
    try testing.expectEqual(@as(i32, 1), first.slotsOrdered(.first));
    try testing.expectEqual(@as(i32, 0), first.slotsOrdered(.second));
}

test "apply: joins the order of the lowest id that adds the row" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    const later = t.addSlotOrder(3, 61, s.b420, s.store, 1, 0);
    const lower = t.addSlotOrder(1, 60, s.b420, s.store, 0, 1);
    const earlier = t.addSlotOrder(0, 62, s.b420, s.store, 1, 0);
    const r = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot))).store_order;
    try testing.expectEqual(later.id(), r.order.?.id());
    try testing.expectEqual(@as(i32, 2), later.slotsOrdered(.first));
    try testing.expectEqual(@as(i32, 0), lower.slotsOrdered(.first));
    try testing.expectEqual(@as(i32, 1), earlier.slotsOrdered(.first));
}

test "apply: the capacity starts an extension" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    const r = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity))).store_order;
    const want: world.TestWorld.StoreOrderFields = .{
        .extension = true,
        .store = 77,
        .counts = .{ 1, 0 },
        .for_net_id = 623,
    };
    try testing.expectEqual(want, t.storeOrderFields(r.order.?));
    try testing.expectEqual(start_money - capacity_price, moneyOf(s));
    try testing.expectError(error.Running, sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity)));
}

test "apply: a general store's one row" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    const general = t.addGeneralStore(0, 77, s.b420);
    t.setStoreLevels(general, 1, 0, 1);
    try testing.expectError(error.NoRow, sim_apply.apply(&s.w, p623, orderOf(420, 77, .second_slot)));
    _ = try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot));
    try testing.expectError(error.Full, sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot)));
}

test "apply: no order made where the event records are full" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    t.fillEvents(623);
    const r = (try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot))).store_order;
    try testing.expectEqual(@as(?world.Event, null), r.order);
    var buf: [160]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try orderOf(420, 77, .first_slot).store_order.writeApplied(p623, r, &out);
    const line = "pcmd: store order by 623 building 420 store 77 first_slot: no order made, money 100000 -> 92000";
    try testing.expectEqualStrings(line, out.buffered());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    _ = t.addStoreExtension(3, 59, s.b420, s.store);
    const m = t.addMaster(3, s.b420);
    m.setWorkOrder(.active, false);
    const objects = t.objectsAndCountersBytes();
    const events = t.eventsBytes();
    const records = t.charsAndRecordsBytes();
    const nobody: world.NetId = @fromBackingInt(999);
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, nobody, orderOf(420, 77, .first_slot)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, orderOf(421, 77, .first_slot)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, orderOf(420, 77, .first_slot)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, orderOf(430, 77, .first_slot)));
    try testing.expectError(error.NoObject, sim_apply.apply(&s.w, p623, orderOf(420, 99, .first_slot)));
    try testing.expectError(error.NotStore, sim_apply.apply(&s.w, p623, orderOf(420, 4997, .first_slot)));
    try testing.expectError(error.NotInBuilding, sim_apply.apply(&s.w, p623, orderOf(420, 78, .first_slot)));
    try testing.expectError(error.Running, sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity)));
    t.setStoreLevels(s.store, 1, 1, world.store_capacity_max);
    try testing.expectError(error.Full, sim_apply.apply(&s.w, p623, orderOf(420, 77, .second_slot)));
    try testing.expectError(error.Full, sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity)));
    t.setStoreLevels(s.store, 1, 0, 1);
    m.setWorkOrder(.active, true);
    try testing.expectError(error.MasterRuns, sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot)));
    m.setWorkOrder(.active, false);
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    try testing.expectEqualSlices(u8, &records, &t.charsAndRecordsBytes());
}

test "apply: refused in the tutorial and without the money" {
    var t: world.TestWorld = .{};
    var s = storeWorld(&t, slot_price);
    const objects = t.objectsAndCountersBytes();
    const records = t.charsAndRecordsBytes();
    try testing.expectError(error.NoMoney, sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity)));
    t.setTutorial();
    s.w = t.world();
    try testing.expectError(error.Tutorial, sim_apply.apply(&s.w, p623, orderOf(420, 77, .capacity)));
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
    try testing.expectEqualSlices(u8, &records, &t.charsAndRecordsBytes());
    try testing.expect(s.w.slotOrder(s.b420, .first) == null);
    _ = try sim_apply.apply(&s.w, p623, orderOf(420, 77, .first_slot));
    try testing.expectEqual(@as(i32, 0), moneyOf(s));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = storeWorld(&t, start_money);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p623).?;
    const first = orderOf(420, 77, .first_slot).store_order;
    try first.writeApplied(p623, try first.apply(&s.w, p), &out);
    const started = "pcmd: store order by 623 building 420 store 77 first_slot: started order 1, money 100000 -> 92000";
    try testing.expectEqualStrings(started, out.buffered());
    out = .fixed(&buf);
    try first.writeApplied(p623, try first.apply(&s.w, p), &out);
    const joined = "pcmd: store order by 623 building 420 store 77 first_slot: joined order 1, first 1 -> 2, " ++
        "money 92000 -> 84000";
    try testing.expectEqualStrings(joined, out.buffered());
    out = .fixed(&buf);
    try first.writeRefused(p624, error.NotOwner, &out);
    const refused = "pcmd: store order by 624 building 420 store 77 first_slot refused: NotOwner";
    try testing.expectEqualStrings(refused, out.buffered());
}
