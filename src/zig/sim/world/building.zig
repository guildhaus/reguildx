//! A building of the game by its handle, its master, and the settings its owner makes: wages, fees, production, carts.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

const BuildingCondition = @import("player.zig").BuildingCondition;
const BuildingId = @import("values.zig").BuildingId;
const BuildingType = @import("values.zig").BuildingType;
const CharId = @import("values.zig").CharId;
const Money = @import("values.zig").Money;
const NetId = @import("values.zig").NetId;
const Player = @import("player.zig").Player;
const TestWorld = @import("test_world.zig").TestWorld;
const WorkOrder = @import("values.zig").WorkOrder;
const World = @import("seam.zig").World;
const building_types = @import("values.zig").building_types;
const cField = @import("c_fields.zig").cField;
const group_a = @import("test_world.zig").group_a;
const group_b = @import("test_world.zig").group_b;
const job_a = @import("test_world.zig").job_a;
const job_a2 = @import("test_world.zig").job_a2;
const job_b = @import("test_world.zig").job_b;

pub const Wage = struct {
    percent: u8,

    pub const min: Wage = .{ .percent = c.AI_WAGE_RATE_MIN };
    pub const max: Wage = .{ .percent = c.AI_WAGE_RATE_MAX };

    pub fn fromInt(v: i32) ?Wage {
        if (v < min.percent or v > max.percent) return null;
        return .{ .percent = @intCast(v) };
    }

    pub fn clamp(v: i32) Wage {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const Treatment = enum(u3) {
    very_lax = 0,
    lax,
    normal,
    strict,
    inhuman,

    pub fn clamp(v: i32) Treatment {
        const first = @backingInt(Treatment.very_lax);
        const last = @backingInt(Treatment.inhuman);
        return @fromBackingInt(@as(u3, @intCast(std.math.clamp(v, first, last))));
    }
};

pub const BankFee = struct {
    percent: u8,

    pub const min: BankFee = .{ .percent = c.AI_BANK_FEE_MIN };
    pub const max: BankFee = .{ .percent = c.AI_BANK_FEE_MAX };

    pub fn clamp(v: i32) BankFee {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const BankInterest = struct {
    percent: u8,

    pub const min: BankInterest = .{ .percent = c.AI_BANK_INTEREST_MIN };
    pub const max: BankInterest = .{ .percent = c.AI_BANK_INTEREST_MAX };

    pub fn clamp(v: i32) BankInterest {
        return .{ .percent = @intCast(std.math.clamp(v, min.percent, max.percent)) };
    }
};

pub const CartEscort = struct {
    kind: u8,

    pub const count = c.AI_CART_ESCORTS;

    pub fn fromInt(v: i32) ?CartEscort {
        if (v < 0 or v >= count) return null;
        return .{ .kind = @intCast(v) };
    }
};

pub const CartPatrolLevel = struct {
    level: u8,

    pub const count = c.AI_CART_PATROL_LEVELS;

    pub fn fromInt(v: i32) ?CartPatrolLevel {
        if (v < 0 or v >= count) return null;
        return .{ .level = @intCast(v) };
    }
};

pub const CartPatrol = enum(u1) {
    off = c.AI_CART_PATROL_OFF,
    on = c.AI_CART_PATROL_ON,
};

pub const GoodsReserve = struct {
    quarters: u8,

    pub const max = c.AI_GOODS_RESERVE_QUARTERS;

    pub fn fromInt(v: i32) ?GoodsReserve {
        if (v < 0 or v > max) return null;
        return .{ .quarters = @intCast(v) };
    }
};

/// The goods places of a production setting (ProductionSetting).
pub const setting_slots = c.AI_SETTING_SLOTS;

/// A goods weight of a production setting in percent: the master letter's goods sliders.
pub const SettingWeight = struct {
    percent: u8,

    pub const max = c.AI_SETTING_WEIGHT_TOTAL;

    pub fn clamp(v: i32) SettingWeight {
        return .{ .percent = @intCast(std.math.clamp(v, 0, max)) };
    }
};

pub const SettingWeights = [setting_slots]SettingWeight;

/// The goods places whose weight a spread leaves as it is (the master letter's goods pictures).
pub const SettingLocks = std.bit_set.Integer(setting_slots);

/// The place a production setting's next spread starts at (lcmap.c ai_SetSettingWeight).
pub const SettingSlot = struct {
    index: std.math.IntFittingRange(0, setting_slots - 1),

    pub fn fromInt(v: i32) ?SettingSlot {
        if (v < 0 or v >= setting_slots) return null;
        return .{ .index = @intCast(v) };
    }
};

pub const hire_rows = c.HE_HIRE_ROWS;

/// A row of the personnel book that a worker hire asks for (HEEVENT.workerHire.requests).
pub const HireRow = struct {
    index: std.math.IntFittingRange(0, hire_rows - 1),

    pub fn fromInt(v: i32) ?HireRow {
        if (v < 0 or v >= hire_rows) return null;
        return .{ .index = @intCast(v) };
    }
};

/// The book a worker is hired from: the personnel book hires the building type's apprentices, the mercenary book
/// mercenaries (lcdom.c ai_PersonnelBook, ai_MercenaryBook).
pub const HireStaff = enum(u1) {
    apprentice = c.HE_HIRE_APPRENTICE,
    mercenary = c.HE_HIRE_MERCENARY,

    /// the hire message's flag (AIMSG.hireFlag) each book sent
    pub fn flag(k: HireStaff) u8 {
        return switch (k) {
            .apprentice => 1,
            .mercenary => 0,
        };
    }
};

/// A production setting's sales factor in percent: the master letter's slider.
pub const SettingFactor = struct {
    percent: u8,

    pub const min = c.AI_SETTING_FACTOR_MIN;
    pub const max = c.AI_SETTING_FACTOR_MAX;

    pub fn clamp(v: i32) SettingFactor {
        return .{ .percent = @intCast(std.math.clamp(v, min, max)) };
    }
};

/// A building's production setting (lcmap.c, the pool ai_Settings): the goods its master draws his next product by
/// (ai_DrawSettingGood) and the factor he sells at (ai.c ai_SettingFactor).
pub const ProductionSetting = struct {
    raw: *the_world.setting.ProductionSetting,

    /// 0: an empty place
    pub fn good(s: ProductionSetting, i: usize) i32 {
        return s.raw.slots[i].good;
    }

    pub fn weight(s: ProductionSetting, i: usize) u8 {
        return s.raw.slots[i].weight;
    }

    pub fn weights(s: ProductionSetting) SettingWeights {
        var out: SettingWeights = undefined;
        for (&out, 0..) |*x, i| x.* = .{ .percent = s.weight(i) };
        return out;
    }

    /// Of the used places: what a spread moves keeps it.
    pub fn weightSum(s: ProductionSetting) u32 {
        var sum: u32 = 0;
        for (s.raw.slots) |slot| {
            if (slot.good != 0) sum += slot.weight;
        }
        return sum;
    }

    pub fn locks(s: ProductionSetting) SettingLocks {
        var out: SettingLocks = .empty;
        for (s.raw.slots, 0..) |slot, i| out.setValue(i, slot.lock != 0);
        return out;
    }

    pub fn rotate(s: ProductionSetting) u8 {
        return s.raw.rotate;
    }

    /// As the master letter's slider shows it (lcamt.c ai_ShowWorkSettingsPage).
    pub fn factorPercent(s: ProductionSetting) i32 {
        return @intFromFloat(s.raw.factor * 100.0);
    }

    pub fn set(s: ProductionSetting, w: SettingWeights, l: SettingLocks, r: SettingSlot) void {
        for (&s.raw.slots, w, 0..) |*slot, x, i| {
            slot.weight = x.percent;
            slot.lock = @intFromBool(l.isSet(i));
        }
        s.raw.rotate = r.index;
    }

    /// As the master letter's slider set it (lcamt.c ai_MasterLetterSettings: the percent times 0.01f).
    pub fn setFactor(s: ProductionSetting, f: SettingFactor) void {
        s.raw.factor = @as(f32, @floatFromInt(f.percent)) * 0.01;
    }
};

pub const BuildingName = struct {
    bytes: [stored_name_len]u8,
    len: u8,

    pub const max_len = c.AI_BUILDING_NAME_MAX;

    comptime {
        std.debug.assert(max_len < stored_name_len);
    }

    pub fn fromBytes(s: []const u8) ?BuildingName {
        if (s.len > max_len) return null;
        for (s) |ch| if (!isAllowed(ch)) return null;
        var n: BuildingName = .{ .bytes = @splat(0), .len = @intCast(s.len) };
        @memcpy(n.bytes[0..s.len], s);
        return n;
    }

    pub fn slice(n: *const BuildingName) []const u8 {
        return n.bytes[0..n.len];
    }

    fn isAllowed(ch: u8) bool {
        return ch >= 32 and ch != 127;
    }
};

pub const stored_name_len = @typeInfo(@FieldType(the_world.Building, "name")).array.len;

pub const Building = struct {
    raw: *the_world.Building,

    pub fn id(b: Building) BuildingId {
        return @fromBackingInt(@intCast(b.raw.id));
    }

    pub fn buildingType(b: Building) ?BuildingType {
        return std.enums.fromInt(BuildingType, b.raw.type);
    }

    pub fn owner(b: Building) ?CharId {
        return CharId.of(b.raw.owner);
    }

    pub fn isOwnedBy(b: Building, p: Player) bool {
        return b.owner() == p.id();
    }

    pub fn master(b: Building) ?CharId {
        return CharId.of(b.raw.master_id);
    }

    pub fn isMasteredBy(b: Building, p: Player) bool {
        return b.master() == p.id();
    }

    pub fn name(b: Building) BuildingName {
        const len = std.mem.indexOfScalar(u8, b.nameBytes(), 0) orelse stored_name_len;
        return .{ .bytes = b.nameBytes().*, .len = @intCast(len) };
    }

    pub fn setName(b: Building, n: BuildingName) void {
        b.nameBytes().* = @splat(0);
        @memcpy(b.nameBytes()[0..n.len], n.slice());
    }

    pub fn nameBytes(b: Building) *[stored_name_len]u8 {
        return @ptrCast(&b.raw.name);
    }

    pub fn wageRate(b: Building) i32 {
        return b.raw.wage_rate;
    }

    pub fn setWageRate(b: Building, v: Wage) void {
        b.raw.wage_rate = v.percent;
    }

    pub fn treatment(b: Building) i32 {
        return b.raw.treatment;
    }

    pub fn setTreatment(b: Building, v: Treatment) void {
        b.raw.treatment = @backingInt(v);
    }

    pub fn messengerFee(b: Building) i32 {
        return (&b.raw.data.bank.messenger_fee).*;
    }

    pub fn setMessengerFee(b: Building, v: BankFee) void {
        (&b.raw.data.bank.messenger_fee).* = v.percent;
    }

    pub fn exchangeFee(b: Building) i32 {
        return (&b.raw.data.bank.exchange_fee).*;
    }

    pub fn setExchangeFee(b: Building, v: BankFee) void {
        (&b.raw.data.bank.exchange_fee).* = v.percent;
    }

    pub fn interest(b: Building) i32 {
        return (&b.raw.data.bank.interest).*;
    }

    pub fn setInterest(b: Building, v: BankInterest) void {
        (&b.raw.data.bank.interest).* = v.percent;
    }

    pub fn workOrder(b: Building, o: WorkOrder) bool {
        return (&b.raw.work_set.flags).* & o.flag() != 0;
    }

    pub fn setWorkOrder(b: Building, o: WorkOrder, on: bool) void {
        setFlag((&b.raw.work_set.flags), o.flag(), on);
    }

    pub fn budget(b: Building) i32 {
        return b.raw.budget;
    }

    pub fn condition(b: Building) i32 {
        return b.raw.condition;
    }

    pub fn setCondition(b: Building, v: BuildingCondition) void {
        b.raw.condition = @intCast(v.condition);
    }

    pub fn setBudget(b: Building, v: Money) void {
        b.raw.budget = v.units;
    }

    /// Of a forest, quarry or mine (World.isResource) the value its lease is priced by with daySum; other classes
    /// hold other fields in these bytes.
    pub fn earnings(b: Building) i32 {
        return (&b.raw.data.income.earnings).*;
    }

    pub fn addEarnings(b: Building, v: Money) void {
        (&b.raw.data.income.earnings).* +%= v.units;
    }

    /// Of a forest, quarry or mine, as earnings.
    pub fn daySum(b: Building) i32 {
        return (&b.raw.data.income.day_sum).*;
    }

    /// whether the building is being torn down (AIBLD_FL_DEMOLISH), which closes its windows
    pub fn isDemolishing(b: Building) bool {
        return b.raw.marks & c.AIBLD_FL_DEMOLISH != 0;
    }

    /// Of a thieves' guild, the character it holds; null: none.
    pub fn hostage(b: Building) ?NetId {
        const v = (&b.raw.data.thieves.hostage).*;
        return if (v == no_hostage) null else @fromBackingInt(@as(u32, @bitCast(v)));
    }

    pub fn setHostage(b: Building, v: ?NetId) void {
        (&b.raw.data.thieves.hostage).* = if (v) |netid| @bitCast(@backingInt(netid)) else no_hostage;
    }

    const no_hostage: i32 = -1;
};

/// The character that runs a building for its owner (World.buildingMaster).
pub const Master = struct {
    raw: *the_world.Character,

    pub fn id(m: Master) CharId {
        return @fromBackingInt(@intCast(m.raw.id));
    }

    pub fn workOrder(m: Master, o: WorkOrder) bool {
        return m.raw.work_set.flags & o.flag() != 0;
    }

    /// Only the flag: the other bits of AICHAR.workSet.flags are the marks of the master's AI.
    pub fn setWorkOrder(m: Master, o: WorkOrder, on: bool) void {
        setFlag(&m.raw.work_set.flags, o.flag(), on);
    }

    pub fn budget(m: Master) i32 {
        return m.raw.work_set.budget;
    }

    /// Any change: the master's AI takes its spending off the budget unchecked (ai.c).
    pub fn addBudget(m: Master, by: i32) void {
        m.raw.work_set.budget +%= by;
    }
};

/// a building as C's records name it (AICHAR.workplace, residence)
pub const BuildingRef = the_world.Ref(the_world.Building);

/// a building as C's functions take it, whose translation for Zig knows only its tag
pub fn toC(b: *the_world.Building) *c.AIBLD {
    return @ptrCast(b);
}

fn setFlag(flags: *align(1) u32, flag: u32, on: bool) void {
    if (on) flags.* |= flag else flags.* &= ~flag;
}

test "buildingMaster: a hired master, a human with a job there; not a worker, the jobless, a free record" {
    var t: TestWorld = .{};
    const b = t.addBuilding(0, 420, null, 100, 2);
    const other = t.addBuilding(1, 428, null, 100, 2);
    const w = t.world();
    try std.testing.expectEqual(null, w.buildingMaster(b));
    const m = t.addMaster(1, b);
    try std.testing.expectEqual(m.raw, w.buildingMaster(b).?.raw);
    try std.testing.expectEqual(null, w.buildingMaster(other));
    t.makeWorker(m);
    try std.testing.expectEqual(null, w.buildingMaster(b));
    const p = t.addPlayer(2, 623);
    p.raw.profession_title = job_a;
    p.raw.workplace = BuildingRef.of(&t.buildings, b.raw);
    try std.testing.expectEqual(p.raw, w.buildingMaster(b).?.raw);
    const m2 = t.addMaster(3, b);
    t.freeChar(Master{ .raw = p.raw });
    try std.testing.expectEqual(m2.raw, w.buildingMaster(b).?.raw);
    t.dropJob(m2);
    try std.testing.expectEqual(null, w.buildingMaster(b));
}

test "Wage: only AI_WAGE_RATE_MIN .. AI_WAGE_RATE_MAX" {
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(c.AI_WAGE_RATE_MIN - 1));
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(c.AI_WAGE_RATE_MAX + 1));
    try std.testing.expectEqual(@as(?Wage, null), Wage.fromInt(-1));
    try std.testing.expectEqual(@as(u8, c.AI_WAGE_RATE_MIN), Wage.fromInt(c.AI_WAGE_RATE_MIN).?.percent);
    try std.testing.expectEqual(@as(u8, c.AI_WAGE_RATE_MAX), Wage.fromInt(c.AI_WAGE_RATE_MAX).?.percent);
    try std.testing.expectEqual(Wage.min, Wage.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(Wage.min, Wage.clamp(0));
    try std.testing.expectEqual(@as(u8, 120), Wage.clamp(120).percent);
    try std.testing.expectEqual(Wage.max, Wage.clamp(c.AI_WAGE_RATE_MAX + 1));
    try std.testing.expectEqual(Wage.max, Wage.clamp(std.math.maxInt(i32)));
}

test "BankFee: clamp into AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX" {
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MIN), BankFee.min.percent);
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MAX), BankFee.max.percent);
    try std.testing.expectEqual(BankFee.min, BankFee.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(BankFee.min, BankFee.clamp(c.AI_BANK_FEE_MIN - 1));
    try std.testing.expectEqual(@as(u8, c.AI_BANK_FEE_MIN + 1), BankFee.clamp(c.AI_BANK_FEE_MIN + 1).percent);
    try std.testing.expectEqual(BankFee.max, BankFee.clamp(c.AI_BANK_FEE_MAX + 1));
    try std.testing.expectEqual(BankFee.max, BankFee.clamp(std.math.maxInt(i32)));
}

test "building handle: a bank's fees; isBank: the class of its type" {
    var t: TestWorld = .{};
    const bank = t.addBank(0, 420, null, c.AI_BANK_FEE_MIN, c.AI_BANK_FEE_MAX);
    const house = t.addBuilding(1, 421, null, 100, 2);
    const w = t.world();
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MIN), bank.messengerFee());
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MAX), bank.exchangeFee());
    bank.setMessengerFee(BankFee.max);
    bank.setExchangeFee(BankFee.min);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MAX), bank.messengerFee());
    try std.testing.expectEqual(@as(i32, c.AI_BANK_FEE_MIN), bank.exchangeFee());
    try std.testing.expect(w.isBank(bank));
    try std.testing.expect(!w.isBank(house));
    bank.raw.type = building_types;
    try std.testing.expect(!w.isBank(bank));
    bank.raw.type = c.gb_GELDLEIHE;
    try std.testing.expect(!(World{
        .buildings = w.buildings,
        .building_objects = w.building_objects,
        .chars = w.chars,
    }).isBank(bank));
}

test "building handle: a mine's earnings and daySum; isResource: the class 2 kinds" {
    var t: TestWorld = .{};
    const house = t.addBuilding(0, 420, null, 100, 2);
    const mine = t.addMine(1, 421, null, 7, 3);
    const w = t.world();
    try std.testing.expect(w.isResource(mine) and !w.isResource(house));
    inline for (.{ c.gt_WALDSTUECK, c.gt_STEINBRUCH }) |kind| {
        t.building_types[c.gb_MINE].kind = kind;
        try std.testing.expect(w.isResource(mine));
    }
    try std.testing.expectEqual(@as(i32, 7), mine.earnings());
    try std.testing.expectEqual(@as(i32, 3), mine.daySum());
    mine.addEarnings(Money.fromInt(5).?);
    try std.testing.expectEqual(@as(i32, 12), mine.earnings());
}

test "BankInterest: clamp into AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX" {
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MIN), BankInterest.min.percent);
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MAX), BankInterest.max.percent);
    try std.testing.expectEqual(BankInterest.min, BankInterest.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(BankInterest.min, BankInterest.clamp(c.AI_BANK_INTEREST_MIN - 1));
    try std.testing.expectEqual(@as(u8, c.AI_BANK_INTEREST_MIN + 1), BankInterest.clamp(c.AI_BANK_INTEREST_MIN + 1).percent);
    try std.testing.expectEqual(BankInterest.max, BankInterest.clamp(c.AI_BANK_INTEREST_MAX + 1));
    try std.testing.expectEqual(BankInterest.max, BankInterest.clamp(std.math.maxInt(i32)));
}

test "building handle: a bank's interest" {
    var t: TestWorld = .{};
    const bank = t.addBank(0, 420, null, c.AI_BANK_FEE_MIN, c.AI_BANK_FEE_MAX);
    bank.setInterest(BankInterest.max);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_INTEREST_MAX), bank.interest());
    bank.setInterest(BankInterest.min);
    try std.testing.expectEqual(@as(i32, c.AI_BANK_INTEREST_MIN), bank.interest());
}

test "CartEscort: only 0 .. AI_CART_ESCORTS - 1" {
    for ([_]i32{ -1, c.AI_CART_ESCORTS, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?CartEscort, null), CartEscort.fromInt(v));
    }
    for (0..c.AI_CART_ESCORTS) |v| try std.testing.expectEqual(@as(u8, @intCast(v)), CartEscort.fromInt(@intCast(v)).?.kind);
}

test "CartPatrolLevel: only 0 .. AI_CART_PATROL_LEVELS - 1" {
    for ([_]i32{ -1, c.AI_CART_PATROL_LEVELS, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?CartPatrolLevel, null), CartPatrolLevel.fromInt(v));
    }
    for (0..c.AI_CART_PATROL_LEVELS) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), CartPatrolLevel.fromInt(@intCast(v)).?.level);
    }
}

test "GoodsReserve: only 0 .. AI_GOODS_RESERVE_QUARTERS" {
    for ([_]i32{ -1, c.AI_GOODS_RESERVE_QUARTERS + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?GoodsReserve, null), GoodsReserve.fromInt(v));
    }
    for (0..c.AI_GOODS_RESERVE_QUARTERS + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), GoodsReserve.fromInt(@intCast(v)).?.quarters);
    }
}

test "worksBuilding: the owner, in some classes with a job of the type" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const other = t.addPlayer(2, 624);
    const home = t.addBuilding(0, 420, p.id(), 100, 2);
    const smithy = t.addBuilding(1, 421, p.id(), 100, 2);
    const office = t.addBuilding(2, 422, p.id(), 100, 2);
    t.setClass(home, c.gb_HAUS, c.gt_WOHNUNG, 0, &.{});
    t.setClass(smithy, c.gb_SCHMIEDE, c.gt_SCHMIEDE, group_a, &.{job_a});
    t.setClass(office, c.gb_KONTOR, c.gt_KONTOR, 0, &.{});
    const w = t.world();
    try std.testing.expect(w.worksBuilding(home, p));
    try std.testing.expect(!w.worksBuilding(home, other));
    try std.testing.expect(!w.worksBuilding(office, p));
    // no job, a job of the group the type does not list, the listed one
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setJob(p, job_a2, group_a);
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setJob(p, job_a, group_a);
    try std.testing.expect(w.worksBuilding(smithy, p));
    try std.testing.expect(!w.worksBuilding(smithy, other));
    home.raw.owner = @backingInt(CharId.none);
    try std.testing.expect(!w.worksBuilding(home, p));
}

test "worksBuilding: a job of another group, the player record's of the type's" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const smithy = t.addBuilding(0, 420, p.id(), 100, 2);
    t.setClass(smithy, c.gb_SCHMIEDE, c.gt_SCHMIEDE, group_a, &.{job_a});
    t.setJob(p, job_b, group_b);
    const w = t.world();
    try std.testing.expect(!w.worksBuilding(smithy, p));
    t.setRecordJob(p, c.AI_PLAYER_RECORDS - 1, job_a, group_a);
    try std.testing.expect(w.worksBuilding(smithy, p));
    // a character kind without a record
    p.raw.kind = c.AICHAR_CITIZEN;
    try std.testing.expect(!w.worksBuilding(smithy, p));
    p.raw.kind = c.AICHAR_HUMAN;
    p.raw.family_id &= ~@as(u16, c.AI_PLAYER_RECORD);
    try std.testing.expect(!w.worksBuilding(smithy, p));
    // the current job of the group is taken, not the record's
    p.raw.family_id |= @as(u16, c.AI_PLAYER_RECORD);
    t.setJob(p, job_a2, group_a);
    try std.testing.expect(!w.worksBuilding(smithy, p));
}

test "Treatment: five values, clamp to the nearest" {
    try std.testing.expectEqual(5, @typeInfo(Treatment).@"enum".field_names.len);
    try std.testing.expectEqual(@as(u3, 4), @backingInt(Treatment.inhuman));
    try std.testing.expectEqual(Treatment.very_lax, Treatment.clamp(std.math.minInt(i32)));
    try std.testing.expectEqual(Treatment.very_lax, Treatment.clamp(0));
    try std.testing.expectEqual(Treatment.strict, Treatment.clamp(3));
    try std.testing.expectEqual(Treatment.inhuman, Treatment.clamp(5));
    try std.testing.expectEqual(Treatment.inhuman, Treatment.clamp(std.math.maxInt(i32)));
    try std.testing.expectEqual(null, std.enums.fromInt(Treatment, 5));
}

test "building: the first used record with the id" {
    var blds = [_]the_world.Building{ .{}, .{}, .{}, .{} };
    blds[0] = .{ .type = 0, .id = 7 }; // free: skipped even with the id
    blds[1] = .{ .type = 3, .id = 5 };
    blds[2] = .{ .type = 4, .id = 7 };
    blds[3] = .{ .type = 5, .id = 7 };
    var heads: [4]?*c.AIOBJ = @splat(null);
    const w: World = .{ .buildings = &blds, .building_objects = &heads, .chars = &.{} };
    try std.testing.expectEqual(&blds[2], w.building(@fromBackingInt(@intCast(7))).?.raw);
    try std.testing.expectEqual(&blds[1], w.building(@fromBackingInt(@intCast(5))).?.raw);
    try std.testing.expectEqual(null, w.building(@fromBackingInt(@intCast(9))));
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).building(@fromBackingInt(@intCast(5))));
}

test "building handle: id, owner, labour" {
    var t: TestWorld = .{};
    const p = t.addPlayer(2, 77);
    const q = t.addPlayer(3, 78);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    const free = t.addBuilding(1, 421, null, 100, 2);
    try std.testing.expectEqual(@as(BuildingId, @fromBackingInt(@intCast(420))), b.id());
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), b.owner());
    try std.testing.expect(b.isOwnedBy(p));
    try std.testing.expect(!b.isOwnedBy(q));
    try std.testing.expectEqual(null, free.owner());
    try std.testing.expect(!free.isOwnedBy(p));
    b.setWageRate(Wage.fromInt(120).?);
    b.setTreatment(.inhuman);
    try std.testing.expectEqual(@as(i32, 120), b.wageRate());
    try std.testing.expectEqual(@as(i32, 4), b.treatment());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(@intCast(77))), p.netId());
}

test "BuildingName: up to 16 bytes, no control characters" {
    try std.testing.expectEqualStrings("", BuildingName.fromBytes("").?.slice());
    const umlauts = "M\xfcller \xc4\xd6\xdf \x80"; // Windows-1252 umlauts, sharp s, euro sign
    try std.testing.expectEqualStrings(umlauts, BuildingName.fromBytes(umlauts).?.slice());
    try std.testing.expectEqualStrings("abcdefghijklmnop", BuildingName.fromBytes("abcdefghijklmnop").?.slice());
    try std.testing.expectEqual(null, BuildingName.fromBytes("abcdefghijklmnopq"));
    inline for (.{ "a\x00b", "\t", "a\nb", "\x1f", "\x7f" }) |s|
        try std.testing.expectEqual(null, BuildingName.fromBytes(s));
    const n = BuildingName.fromBytes("Haus").?;
    try std.testing.expectEqualSlices(u8, &@as([stored_name_len - 4]u8, @splat(0)), n.bytes[4..]);
}

test "building handle: master, name" {
    var t: TestWorld = .{};
    const p = t.addPlayer(2, 77);
    const q = t.addPlayer(3, 78);
    const b = t.addBuilding(0, 420, @fromBackingInt(@intCast(2)), 100, 2);
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), b.master());
    try std.testing.expect(b.isMasteredBy(p));
    t.setMaster(b, @fromBackingInt(@intCast(3)));
    try std.testing.expect(b.isMasteredBy(q) and !b.isMasteredBy(p));
    try std.testing.expect(b.isOwnedBy(p));
    t.setMaster(b, null);
    try std.testing.expectEqual(null, b.master());
    try std.testing.expect(!b.isMasteredBy(p));

    try std.testing.expectEqualStrings("", b.name().slice());
    t.setStoredName(b, @splat('x'));
    try std.testing.expectEqual(@as(usize, 32), b.name().slice().len);
    b.setName(BuildingName.fromBytes("Gro\xdfes Haus").?);
    try std.testing.expectEqualStrings("Gro\xdfes Haus", b.name().slice());
    // the rest of the field cleared
    try std.testing.expectEqualSlices(u8, &@as([21]u8, @splat(0)), b.nameBytes()[11..]);
}

test "buildingType: null for a value that is no type" {
    var t: TestWorld = .{};
    const b = t.addBuilding(0, 420, null, 100, 2);
    try std.testing.expectEqual(BuildingType.house, b.buildingType().?);
    inline for (.{ c.gb_NULL, c.gb_MARKTFLECK + 1, 0xff }) |v| {
        b.raw.type = v;
        try std.testing.expectEqual(null, b.buildingType());
    }
}
