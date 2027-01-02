//! An object of the game (a good, a cart, money) by its handle, and the money that moves between the lists holding it.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

const Building = @import("building.zig").Building;
const CartEscort = @import("building.zig").CartEscort;
const CartPatrol = @import("building.zig").CartPatrol;
const CartPatrolLevel = @import("building.zig").CartPatrolLevel;
const CharId = @import("values.zig").CharId;
const FeastPick = @import("values.zig").FeastPick;
const GoodsReserve = @import("building.zig").GoodsReserve;
const Money = @import("values.zig").Money;
const ObjectId = @import("values.zig").ObjectId;
const SlotRow = @import("values.zig").SlotRow;
const Player = @import("player.zig").Player;
const TestWorld = @import("test_world.zig").TestWorld;
const World = @import("seam.zig").World;
const cField = @import("c_fields.zig").cField;
const object_types = @import("values.zig").object_types;

/// r at the end of the list, as gm_CreateObject links a new object
pub fn appendTo(w: World, list: *align(1) ?*c.AIOBJ, r: *the_world.Object) void {
    if (objectOf(list.*)) |first| {
        var last = first;
        while (objectOf(w.links(last).next)) |next| last = next;
        w.links(last).next = objectToC(r);
    } else {
        list.* = objectToC(r);
    }
}

/// an object as C's lists point at it (ai_ObjectLinks, AICHAR.inventory), whose translation for Zig knows only its tag
pub fn objectOf(p: ?*c.AIOBJ) ?*the_world.Object {
    return @ptrCast(@alignCast(p));
}

fn objectToC(o: *the_world.Object) *c.AIOBJ {
    return @ptrCast(o);
}

pub const Object = struct {
    raw: *the_world.Object,

    pub fn id(o: Object) ObjectId {
        return @fromBackingInt(o.raw.obj_id);
    }

    pub fn escort(o: Object) i32 {
        return o.raw.data.cart.escort;
    }

    pub fn setEscort(o: Object, v: CartEscort) void {
        o.raw.data.cart.escort = @intCast(v.kind);
    }

    pub fn patrolLevel(o: Object) i32 {
        return o.raw.data.cart.patrol_level;
    }

    pub fn setPatrolLevel(o: Object, v: CartPatrolLevel) void {
        o.raw.data.cart.patrol_level = v.level;
    }

    pub fn patrolOn(o: Object) i32 {
        return o.raw.data.cart.patrol_on;
    }

    pub fn setPatrolOn(o: Object, v: CartPatrol) void {
        o.raw.data.cart.patrol_on = @backingInt(v);
    }

    pub fn reserve(o: Object) u32 {
        return o.raw.data.store.reserve;
    }

    pub fn setReserve(o: Object, v: GoodsReserve) void {
        o.raw.data.store.reserve = v.quarters;
    }

    /// a salon's (World.isSalon): the next feast's menu
    pub fn feastMenu(o: Object) u8 {
        return o.raw.data.feast.menu;
    }

    pub fn setFeastMenu(o: Object, v: FeastPick) void {
        o.raw.data.feast.menu = v.rank;
    }

    /// a salon's (World.isSalon): the next feast's musicians
    pub fn feastMusic(o: Object) u8 {
        return o.raw.data.feast.music;
    }

    pub fn setFeastMusic(o: Object, v: FeastPick) void {
        o.raw.data.feast.music = v.rank;
    }

    /// The kind of store o is, by its prototype as lcdom.c lc_StoreOf finds a store; null: none.
    pub fn storeKind(o: Object) ?StoreKind {
        return switch (o.raw.proto) {
            c.ob_LAGERFLAECHE => .workshop,
            c.ob_LAGERFLAECHE_ALLGEMEIN => .general,
            else => null,
        };
    }

    /// a store's: the level of the row's slots
    pub fn slotLevel(o: Object, row: SlotRow) u8 {
        return switch (row) {
            .first => o.raw.data.slots.first,
            .second => o.raw.data.slots.second,
        };
    }

    pub fn setSlotLevel(o: Object, row: SlotRow, level: u8) void {
        switch (row) {
            .first => o.raw.data.slots.first = level,
            .second => o.raw.data.slots.second = level,
        }
    }

    /// a store's: its capacity level, which the store extension raises by one a round (he_c.c he_RunStoreExtension)
    pub fn capacity(o: Object) i32 {
        return o.raw.count;
    }
};

/// A store object of a building, by the slot limits its building type gives it (AIBLDPROTO.storeLevelMax,
/// generalStoreLevelMax).
pub const StoreKind = enum { workshop, general };

/// What holds money in its object list, as the ids of cm.c's money moves name it (gm_FindById): a player's inventory,
/// a building's objects or the list an object holds (a room's).
pub const MoneyHolder = union(enum) {
    player: Player,
    building: Building,
    object: Object,

    pub fn list(h: MoneyHolder, w: World) *align(1) ?*c.AIOBJ {
        return switch (h) {
            .player => |p| w.inventoryOf(p),
            .building => |b| w.objectsOf(b),
            .object => |o| &w.links(o.raw).list,
        };
    }

    /// The id the original's message named it by, which gm_CreateObject writes as AIOBJ.heldBy: a character's
    /// netId, a building's id, an object's objId.
    pub fn id(h: MoneyHolder) i32 {
        return switch (h) {
            .player => |p| @bitCast(p.raw.net_id),
            .building => |b| b.raw.id,
            .object => |o| o.raw.obj_id,
        };
    }

    /// What gm_CreateObject writes as AIOBJ.belongsTo: the id for a character or a building, an object's own holderId
    /// (the character or building the object belongs to).
    pub fn holderId(h: MoneyHolder) i32 {
        return switch (h) {
            .player, .building => h.id(),
            .object => |o| o.raw.belongs_to,
        };
    }
};

/// The counters a money object made or removed changes: the World's next object id (the_world.Ids), which netsum.c's
/// table g holds, and f3gm_ObjectCount, the records in use that gm_FindById and gm_Query walk.
pub const ObjectCounters = struct {
    next_id: *i32,
    in_use: *c_int,
};

test "object handle: a cart's escort; isCart: the kind of its prototype" {
    var t: TestWorld = .{};
    const last = CartEscort.fromInt(c.AI_CART_ESCORTS - 1).?;
    const cart = t.addCart(0, 900, 420, last);
    const other = t.addObject(1, 901, 420);
    const w = t.world();
    try std.testing.expectEqual(@as(ObjectId, @fromBackingInt(900)), cart.id());
    try std.testing.expectEqual(@as(i32, c.AI_CART_ESCORTS - 1), cart.escort());
    cart.setEscort(CartEscort.fromInt(0).?);
    try std.testing.expectEqual(@as(i32, 0), cart.escort());
    try std.testing.expect(w.isCart(cart));
    try std.testing.expect(!w.isCart(other));
    cart.raw.proto = object_types;
    try std.testing.expect(!w.isCart(cart));
    cart.raw.proto = c.ob_KARREN;
    try std.testing.expect(!(World{
        .buildings = w.buildings,
        .building_objects = w.building_objects,
        .chars = w.chars,
    }).isCart(cart));
}

test "object handle: a cart's patrol level" {
    var t: TestWorld = .{};
    const cart = t.addCart(0, 900, 420, CartEscort.fromInt(0).?);
    cart.setPatrolLevel(CartPatrolLevel.fromInt(c.AI_CART_PATROL_LEVELS - 1).?);
    try std.testing.expectEqual(@as(i32, c.AI_CART_PATROL_LEVELS - 1), cart.patrolLevel());
    try std.testing.expectEqual(@as(i32, 0), cart.escort());
    cart.setPatrolLevel(CartPatrolLevel.fromInt(0).?);
    try std.testing.expectEqual(@as(i32, 0), cart.patrolLevel());
}

test "object handle: a cart's patrol on or off" {
    var t: TestWorld = .{};
    const cart = t.addCart(0, 900, 420, CartEscort.fromInt(0).?);
    cart.setPatrolOn(.on);
    try std.testing.expectEqual(@as(i32, @backingInt(CartPatrol.on)), cart.patrolOn());
    try std.testing.expectEqual(@as(i32, 0), cart.patrolLevel());
    cart.setPatrolOn(.off);
    try std.testing.expectEqual(@as(i32, @backingInt(CartPatrol.off)), cart.patrolOn());
}

test "object: the first used record with the objId" {
    var t: TestWorld = .{};
    const free = t.addObject(0, 7, 420);
    free.raw.proto = c.ob_NULL; // free: skipped even with the id
    const a = t.addObject(1, 5, 420);
    const b = t.addObject(2, 7, 420);
    _ = t.addObject(3, 7, 420);
    const w = t.world();
    try std.testing.expectEqual(b.raw, w.object(@fromBackingInt(7)).?.raw);
    try std.testing.expectEqual(a.raw, w.object(@fromBackingInt(5)).?.raw);
    try std.testing.expectEqual(null, w.object(@fromBackingInt(9)));
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).object(@fromBackingInt(5)));
}

test "objectOwner: the holding character, else the holding building's owner" {
    var t: TestWorld = .{};
    _ = t.addPlayer(1, 623);
    _ = t.addPlayer(2, 624);
    _ = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    _ = t.addBuilding(1, 430, null, 100, 2);
    const by_char = t.addCart(0, 900, 623, CartEscort.fromInt(0).?);
    const by_bld = t.addCart(1, 901, 420, CartEscort.fromInt(0).?);
    const no_owner = t.addCart(2, 902, 430, CartEscort.fromInt(0).?);
    const unknown = t.addCart(3, 903, 999, CartEscort.fromInt(0).?);
    const w = t.world();
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(1))), w.objectOwner(by_char));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), w.objectOwner(by_bld));
    try std.testing.expectEqual(null, w.objectOwner(no_owner));
    try std.testing.expectEqual(null, w.objectOwner(unknown));
    // a free character slot holds nothing
    t.chars[1].id = @backingInt(CharId.none);
    try std.testing.expectEqual(null, w.objectOwner(by_char));
}

test "object handle: the reserve of goods" {
    var t: TestWorld = .{};
    const goods = t.addGoods(0, 900, 800);
    goods.setReserve(GoodsReserve.fromInt(c.AI_GOODS_RESERVE_QUARTERS).?);
    try std.testing.expectEqual(@as(u32, c.AI_GOODS_RESERVE_QUARTERS), goods.reserve());
    goods.setReserve(GoodsReserve.fromInt(0).?);
    try std.testing.expectEqual(@as(u32, 0), goods.reserve());
}

test "isStore, objectHolder, objectBuilding: the store holding goods and its building" {
    var t: TestWorld = .{};
    _ = t.addPlayer(1, 623);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(1)), 100, 2);
    const store = t.addStore(0, 800, b);
    const goods = t.addGoods(1, 900, 800);
    const in_bld = t.addGoods(2, 901, 420);
    const by_char = t.addGoods(3, 902, 623);
    const inner = t.addGoods(4, 903, 900);
    const lost = t.addGoods(5, 904, 999);
    const w = t.world();
    try std.testing.expect(w.isStore(store));
    try std.testing.expect(!w.isStore(goods));
    t.object_types[c.ob_LAGERFLAECHE].type = c.AI_GOODS_STORE;
    try std.testing.expect(w.isStore(store));
    try std.testing.expectEqual(store.raw, w.objectHolder(goods).?.raw);
    try std.testing.expectEqual(goods.raw, w.objectHolder(inner).?.raw);
    try std.testing.expectEqual(null, w.objectHolder(in_bld));
    try std.testing.expectEqual(null, w.objectHolder(by_char));
    try std.testing.expectEqual(null, w.objectHolder(lost));
    try std.testing.expectEqual(b.raw, w.objectBuilding(store).?.raw);
    try std.testing.expectEqual(b.raw, w.objectBuilding(goods).?.raw);
    try std.testing.expectEqual(b.raw, w.objectBuilding(inner).?.raw);
    try std.testing.expectEqual(null, w.objectBuilding(by_char));
    try std.testing.expectEqual(null, w.objectBuilding(lost));
    // a list that holds itself: no building
    store.raw.held_by = 900;
    try std.testing.expectEqual(null, w.objectBuilding(goods));
}

/// player 623 (character 1) and building 420 with no objects
fn moneyWorld(t: *TestWorld) struct { w: World, p: MoneyHolder, b: MoneyHolder } {
    const p = t.addPlayer(1, 623);
    const b = t.addBuilding(0, 420, p.id(), 100, 2);
    return .{ .w = t.world(), .p = .{ .player = p }, .b = .{ .building = b } };
}

test "money: the currency's objects of the list, not other goods, not a held list's" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    _ = t.addMoney(0, s.p, 300);
    _ = t.addMoney(1, s.p, 20);
    const other = t.addMoney(2, s.p, 4000);
    other.raw.proto = c.ob_EISEN;
    try std.testing.expectEqual(@as(i32, 320), s.w.money(s.p));
    // a currency object of a goods kind other than money, as gm_SumSlotAmounts's criterion 4 leaves it
    t.object_types[TestWorld.currency].type = c.AI_GOODS_CART;
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    _ = t.world();
    // money in the list of an object of the list
    const held = t.addMoney(3, .{ .building = s.b.building }, 1);
    t.object_links[0].list = objectToC(held.raw);
    try std.testing.expectEqual(@as(i32, 320), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 1), s.w.money(s.b));
}

test "moveMoney: a new object for a payee without one, the payer's object gone at 0" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 500);
    try s.w.moveMoney(s.p, s.b, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 300), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 200), s.w.money(s.b));
    // gm_CreateObject's record: the first free one, the next id, the building as holder and owner, full
    const made = t.objects[1];
    try std.testing.expectEqual(@as(c_ushort, TestWorld.currency), made.proto);
    try std.testing.expectEqual(@as(c_int, TestWorld.first_object_id), made.obj_id);
    try std.testing.expectEqual(@as(c_int, 420), made.held_by);
    try std.testing.expectEqual(@as(c_int, 420), made.belongs_to);
    try std.testing.expectEqual(@as(u8, c.AI_OBJ_FULL), made.fill);
    try std.testing.expectEqual(@as(i32, TestWorld.first_object_id + 1), t.next_object_id);
    try std.testing.expectEqual(@as(c_int, 2), t.objects_in_use);
    // back, all of it: the building's object goes, the player's takes it
    try s.w.moveMoney(s.b, s.p, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 500), s.w.money(s.p));
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.b));
    try std.testing.expectEqual(@as(c_ushort, 0), t.objects[1].proto);
    try std.testing.expectEqual(@as(c_int, 1), t.objects_in_use);
    var ids: [4]i32 = undefined;
    try std.testing.expectEqual(@as(usize, 0), t.listIds(s.b, &ids).len);
    try std.testing.expectEqual(@as(i32, TestWorld.first_object_id + 1), t.next_object_id);
}

test "moveMoney: the payer's object unlinked from the middle of its list, its record taken for the payee's" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    const before = t.addGoods(0, 900, 623);
    const p = s.p.player;
    s.w.inventoryOf(p).* = objectToC(before.raw);
    _ = t.addMoney(1, s.p, 70);
    const after = t.addGoods(2, 901, 623);
    t.object_links[1].next = objectToC(after.raw);
    t.objects_in_use = 3;
    // the table is full but for the record the payer frees
    for (t.objects[3..]) |*o| o.proto = c.ob_EISEN;
    try s.w.moveMoney(s.p, s.b, Money.fromInt(70).?);
    var ids: [4]i32 = undefined;
    try std.testing.expectEqualSlices(i32, &.{ 900, 901 }, t.listIds(s.p, &ids));
    try std.testing.expectEqualSlices(i32, &.{TestWorld.first_object_id}, t.listIds(s.b, &ids));
    try std.testing.expectEqual(@as(i32, 70), s.w.money(s.b));
    try std.testing.expectEqual(@as(c_int, 3), t.objects_in_use);
}

test "moveMoney: into the payee's first currency object; none: the money leaves or enters the game" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 500);
    _ = t.addMoney(1, s.b, 5);
    _ = t.addMoney(2, s.b, 7);
    try s.w.moveMoney(s.p, s.b, Money.fromInt(100).?);
    try std.testing.expectEqual(@as(c_int, 105), t.objects[1].count);
    try std.testing.expectEqual(@as(c_int, 7), t.objects[2].count);
    try s.w.moveMoney(s.p, null, Money.fromInt(400).?);
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.p));
    try s.w.moveMoney(null, s.p, Money.fromInt(9).?);
    try std.testing.expectEqual(@as(i32, 9), s.w.money(s.p));
    try std.testing.expectEqual(@as(c_int, 3), t.objects_in_use);
}

test "moveMoney: an object's list, a new object there held by the object's own holder" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    const cellar = t.addCellar(0, 430, s.b.building);
    try std.testing.expect(s.w.isWineCellar(cellar));
    try std.testing.expect(!s.w.isWineCellar(t.addGoods(1, 431, 420)));
    t.objects[1] = .{};
    const room: MoneyHolder = .{ .object = cellar };
    _ = t.addMoney(2, s.p, 500);
    try s.w.moveMoney(s.p, room, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 200), s.w.money(room));
    // not counted in the building's own list, which holds the room
    try std.testing.expectEqual(@as(i32, 0), s.w.money(s.b));
    const made = t.objects[1];
    try std.testing.expectEqual(@as(c_int, 430), made.held_by);
    try std.testing.expectEqual(@as(c_int, 420), made.belongs_to);
    try s.w.moveMoney(room, s.p, Money.fromInt(200).?);
    try std.testing.expectEqual(@as(i32, 500), s.w.money(s.p));
    var ids: [4]i32 = undefined;
    try std.testing.expectEqual(@as(usize, 0), t.listIds(room, &ids).len);
}

test "moveMoney: refusals change nothing" {
    var t: TestWorld = .{};
    const s = moneyWorld(&t);
    _ = t.addMoney(0, s.p, 50);
    _ = t.addMoney(1, s.p, 50);
    const before = t.objectsAndCountersBytes();
    // the sum covers it, the first object does not (gm_TakeObjekt)
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.p, s.b, Money.fromInt(51).?));
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.p, s.b, Money.fromInt(101).?));
    try std.testing.expectError(error.NoMoney, s.w.moveMoney(s.b, s.p, Money.fromInt(0).?));
    // a payee without a currency object and no free record
    for (t.objects[2..]) |*o| o.proto = c.ob_EISEN;
    const full = t.objectsAndCountersBytes();
    try std.testing.expectError(error.ObjectsFull, s.w.moveMoney(s.p, s.b, Money.fromInt(10).?));
    try std.testing.expectEqualSlices(u8, &full, &t.objectsAndCountersBytes());
    for (t.objects[2..]) |*o| o.proto = 0;
    try std.testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
    const no_counters: World = .{
        .buildings = &t.buildings,
        .building_objects = &t.building_objects,
        .chars = &t.chars,
        .char_objects = &t.char_objects,
        .objects = &t.objects,
        .object_links = &t.object_links,
        .object_types = &t.object_types,
        .currency = TestWorld.currency,
    };
    try std.testing.expectError(error.ObjectsFull, no_counters.moveMoney(s.p, s.b, Money.fromInt(10).?));
    const no_currency: World = .{
        .buildings = &t.buildings,
        .building_objects = &t.building_objects,
        .chars = &t.chars,
        .char_objects = &t.char_objects,
    };
    try std.testing.expectError(error.NoCurrency, no_currency.moveMoney(null, s.p, Money.fromInt(10).?));
    try std.testing.expectEqualSlices(u8, &before, &t.objectsAndCountersBytes());
}
