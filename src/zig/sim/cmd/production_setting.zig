//! The master letter's command: the production setting of a building, the goods weights its master draws his next
//! product by (lcmap.c ai_DrawSettingGood) and the factor he sells at (ai.c ai_SettingFactor). The letter changes its
//! own copy by the original's rules (a goods slider's weight spread over the other unlocked goods, lcmap.c
//! ai_SetSettingWeight; a goods picture's lock; the factor slider) and sends it at its exit, as the budget; the
//! original wrote the record in place on its one machine, unsent, so that the other machines had none of it. Set,
//! not changed by: every place's weight and lock, the place the next spread starts at, the factor (or kept). Only for
//! a building the issuing player owns (Building.isOwnedBy) that has a master (World.buildingMaster) and work settings
//! (World.hasWorkSettings), as only then lcamt.c ai_MasterLetterWindow opens ai_MasterLetterSettings, and goods: a
//! setting, made where it has none yet as the letter's opening made it (World.makeProductionSetting). The weights keep
//! the setting's goods and their sum, as every spread does: a weight on an empty place or another sum is refused.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const ProductionSetting = @This();

building: world.BuildingId,
weights: world.SettingWeights,
locks: world.SettingLocks,
rotate: world.SettingSlot,
/// null: kept
factor: ?world.SettingFactor,

// ---- the wire: [0] the building, then each place's weight, the locks (bit i place i), the next spread's place and
// the factor in percent (wire.keep: kept) -------------------------------------------------------------------------

const arg_building = 0;
const arg_weights = 1;
const arg_locks = arg_weights + world.setting_slots;
const arg_rotate = arg_locks + 1;
const arg_factor = arg_rotate + 1;
pub const arg_count = arg_factor + 1;

pub fn encode(f: ProductionSetting, args: *[arg_count]i32) void {
    args[arg_building] = @backingInt(f.building);
    for (args[arg_weights..][0..world.setting_slots], f.weights) |*a, x| a.* = x.percent;
    args[arg_locks] = f.locks.mask;
    args[arg_rotate] = f.rotate.index;
    args[arg_factor] = if (f.factor) |x| x.percent else wire.keep;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!ProductionSetting {
    var weights: world.SettingWeights = undefined;
    for (&weights, args[arg_weights..][0..world.setting_slots]) |*x, a| x.* = .clamp(a);
    const mask = std.math.cast(world.SettingLocks.MaskInt, args[arg_locks]) orelse return error.BadValue;
    return .{
        .building = @fromBackingInt(args[arg_building]),
        .weights = weights,
        .locks = .{ .mask = mask },
        .rotate = world.SettingSlot.fromInt(args[arg_rotate]) orelse return error.BadValue,
        .factor = try wire.decodeSetting(world.SettingFactor, args[arg_factor]),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NoWorkSettings, NoMaster, NoGoods, BadWeights };

pub const Effect = struct {
    building: world.Building,
    master: world.CharId,
    setting: world.ProductionSetting,
    /// made by this command
    made: bool,
    weights: world.SettingWeights,
    factor: i32,
};

pub fn apply(f: ProductionSetting, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (!w.hasWorkSettings(b)) return error.NoWorkSettings;
    const m = w.buildingMaster(b) orelse return error.NoMaster;
    const found = w.productionSetting(b);
    // made before the weights are checked against its goods, as the letter's opening made it before any slider
    const s = found orelse w.makeProductionSetting(b) orelse return error.NoGoods;
    var sum: u32 = 0;
    for (f.weights, 0..) |x, i| {
        if (s.good(i) == 0 and x.percent != 0) return error.BadWeights;
        sum += x.percent;
    }
    if (sum != s.weightSum()) return error.BadWeights;
    const effect: Effect = .{
        .building = b,
        .master = m.id(),
        .setting = s,
        .made = found == null,
        .weights = s.weights(),
        .factor = s.factorPercent(),
    };
    s.set(f.weights, f.locks, f.rotate);
    if (f.factor) |x| s.setFactor(x);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(
    f: ProductionSetting,
    issuer: world.NetId,
    err: anyerror,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    try out.print("pcmd: production setting by {d} building {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.building), @errorName(err),
    });
}

fn writeWeights(out: *std.Io.Writer, weights: world.SettingWeights) std.Io.Writer.Error!void {
    for (weights, 0..) |x, i| try out.print("{s}{d}", .{ if (i == 0) "" else ",", x.percent });
}

/// The weights and the factor before and after; the locks and the next spread's place only after.
pub fn writeApplied(
    _: ProductionSetting,
    issuer: world.NetId,
    e: Effect,
    out: *std.Io.Writer,
) std.Io.Writer.Error!void {
    const s = e.setting;
    const now = s.weights();
    const same_weights = std.mem.eql(u8, std.mem.asBytes(&e.weights), std.mem.asBytes(&now));
    const unchanged = same_weights and e.factor == s.factorPercent();
    try out.print("pcmd: production setting by {d} building {d} (master {d}){s}: weights ", .{
        @backingInt(issuer), @backingInt(e.building.id()), @backingInt(e.master), if (e.made) " made" else "",
    });
    try writeWeights(out, e.weights);
    try out.writeAll(" -> ");
    try writeWeights(out, now);
    try out.print(" locks 0x{x} next {d}, factor {d} -> {d}{s}", .{
        s.locks().mask, s.rotate(), e.factor, s.factorPercent(), if (unchanged) " (unchanged)" else "",
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.production_setting);
const keep = wire.keep;

/// four goods of the type's group (any ids) in the first places, even weights summing to the total
const goods = [world.setting_slots]i32{ 11, 12, 13, 14, 0, 0, 0 };
const even = [world.setting_slots]u8{ 25, 25, 25, 25, 0, 0, 0 };

fn weightsOf(v: [world.setting_slots]u8) world.SettingWeights {
    var out: world.SettingWeights = undefined;
    for (&out, v) |*x, p| x.* = .clamp(p);
    return out;
}

fn locksOf(mask: world.SettingLocks.MaskInt) world.SettingLocks {
    return .{ .mask = mask };
}

const Mask = world.SettingLocks.MaskInt;

fn set(building: i32, v: [world.setting_slots]u8, mask: Mask, next: i32, factor: ?i32) command.Command {
    return .{ .production_setting = .{
        .building = @fromBackingInt(building),
        .weights = weightsOf(v),
        .locks = locksOf(mask),
        .rotate = world.SettingSlot.fromInt(next).?,
        .factor = if (factor) |x| world.SettingFactor.clamp(x) else null,
    } };
}

fn message(building: i32, v: [world.setting_slots]u8, mask: Mask, next: i32, factor: ?i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(building, v, mask, next, factor) };
}

test "encode: the wire layout" {
    const w = command.encode(message(428, .{ 40, 10, 30, 20, 0, 0, 0 }, 0b101, 3, 120));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 428, 40, 10, 30, 20, 0, 0, 0, 0b101, 3, 120 }, w[0..13]);
    for (w[13..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const k = command.encode(message(428, even, 0, 0, null));
    try testing.expectEqual(keep, k[12]);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{
        message(428, even, 0, 0, null),
        message(-5, .{ 100, 0, 0, 0, 0, 0, 0 }, 0b1111111, 6, world.SettingFactor.min),
        message(1, .{ 1, 2, 3, 4, 5, 6, 79 }, 0b1000000, 2, world.SettingFactor.max),
    };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: weights and the factor out of their range are taken to their nearest end" {
    const max = world.SettingWeight.max;
    try testing.expectEqualDeep(
        message(4, .{ max, 0, 25, 25, 0, 0, 0 }, 0, 0, world.SettingFactor.max),
        try command.decode(&.{ kind, 623, 4, max + 1, -1, 25, 25, 0, 0, 0, 0, 0, std.math.maxInt(i32) }),
    );
    try testing.expectEqualDeep(
        message(4, even, 0, 0, world.SettingFactor.min),
        try command.decode(&.{ kind, 623, 4, 25, 25, 25, 25, 0, 0, 0, 0, 0, 0 }),
    );
}

/// a message of building 4 with even weights and the given locks, next place and factor
fn evenWords(locks: i32, next: i32, factor: i32) [2 + arg_count]i32 {
    return .{ kind, 623, 4, 25, 25, 25, 25, 0, 0, 0, locks, next, factor };
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(evenWords(0, 0, keep)[0 .. 1 + arg_count]));
    const all_locks: i32 = std.math.maxInt(Mask);
    for ([_]i32{ -1, all_locks + 1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&evenWords(v, 0, keep)));
    }
    for ([_]i32{ -1, world.setting_slots, std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&evenWords(0, v, keep)));
    }
    try testing.expectError(error.BadValue, command.decode(&evenWords(0, 0, keep - 1)));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, the building 428 of player 624 with the master 3 and a setting of four goods
const SettingWorld = struct { w: world.World, house: world.Building, setting: world.ProductionSetting };

fn settingWorld(t: *world.TestWorld) SettingWorld {
    const s = sim_apply.testWorld(t);
    _ = t.addMaster(3, s.b428);
    const setting = t.addSetting(0, s.b428, goods, even);
    return .{ .w = s.w, .house = s.b428, .setting = setting };
}

test "apply: sets the weights, locks, next place and factor; a kept factor stays" {
    var t: world.TestWorld = .{};
    const s = settingWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(428, .{ 40, 10, 30, 20, 0, 0, 0 }, 0b100, 3, 125));
    try testing.expect(!e.production_setting.made);
    try testing.expectEqual(@as(i32, 100), e.production_setting.factor);
    try testing.expectEqualDeep(weightsOf(.{ 40, 10, 30, 20, 0, 0, 0 }), s.setting.weights());
    try testing.expectEqual(@as(world.SettingLocks.MaskInt, 0b100), s.setting.locks().mask);
    try testing.expectEqual(@as(u8, 3), s.setting.rotate());
    try testing.expectEqual(@as(i32, 125), s.setting.factorPercent());
    _ = try sim_apply.apply(&s.w, p624, set(428, even, 0, 0, null));
    try testing.expectEqualDeep(weightsOf(even), s.setting.weights());
    try testing.expectEqual(@as(i32, 125), s.setting.factorPercent());
    // the slider's ends, as the letter shows them again
    _ = try sim_apply.apply(&s.w, p624, set(428, even, 0, 0, world.SettingFactor.min));
    try testing.expectEqual(@as(i32, world.SettingFactor.min), s.setting.factorPercent());
    _ = try sim_apply.apply(&s.w, p624, set(428, even, 0, 0, world.SettingFactor.max));
    try testing.expectEqual(@as(i32, world.SettingFactor.max), s.setting.factorPercent());
    // 1.2f is below 1.2: the letter shows 120 set as 119 again, as the original's slider did
    _ = try sim_apply.apply(&s.w, p624, set(428, even, 0, 0, 120));
    try testing.expectEqual(@as(i32, 119), s.setting.factorPercent());
}

test "apply: a building without a setting gets one, then the weights" {
    var t: world.TestWorld = .{};
    t.spareSetting(1, goods, even);
    const s = sim_apply.testWorld(&t);
    _ = t.addMaster(3, s.b428);
    const e = try sim_apply.apply(&s.w, p624, set(428, .{ 70, 10, 10, 10, 0, 0, 0 }, 0, 1, null));
    try testing.expect(e.production_setting.made);
    const made = s.w.productionSetting(s.b428).?;
    try testing.expectEqualDeep(weightsOf(.{ 70, 10, 10, 10, 0, 0, 0 }), made.weights());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = settingWorld(&t);
    const before = t.buildingsAndCharsBytes() ++ t.settingsBytes();
    const nobody: world.NetId = @fromBackingInt(@intCast(999));
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, nobody, set(428, even, 0, 0, null)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, set(999, even, 0, 0, null)));
    // another player's building, one without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(428, even, 0, 0, null)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, set(430, even, 0, 0, null)));
    // the player's building without a master: its letter offers the hire only
    try testing.expectError(error.NoMaster, sim_apply.apply(&s.w, p623, set(420, even, 0, 0, null)));
    // a weight on an empty place, a sum below and above the setting's
    const bad = [_][world.setting_slots]u8{
        .{ 25, 25, 25, 20, 5, 0, 0 },
        .{ 25, 25, 25, 20, 0, 0, 0 },
        .{ 25, 25, 25, 30, 0, 0, 0 },
    };
    for (bad) |v| try testing.expectError(error.BadWeights, sim_apply.apply(&s.w, p624, set(428, v, 0, 0, null)));
    try testing.expectEqualSlices(u8, &before, &(t.buildingsAndCharsBytes() ++ t.settingsBytes()));
}

test "apply: no goods, no work settings" {
    // no setting and none to make: a building without goods
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    _ = t.addMaster(3, s.b428);
    try testing.expectError(error.NoGoods, sim_apply.apply(&s.w, p624, set(428, even, 0, 0, null)));
    var t_bank: world.TestWorld = .{};
    _ = sim_apply.testWorld(&t_bank);
    const fee = world.BankFee.min.percent;
    const bank = t_bank.addBank(3, 440, @fromBackingInt(@intCast(2)), fee, fee);
    _ = t_bank.addMaster(3, bank);
    const w = t_bank.world();
    try testing.expectError(error.NoWorkSettings, sim_apply.apply(&w, p624, set(440, even, 0, 0, null)));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = settingWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p624).?;
    const f = set(428, .{ 40, 10, 30, 20, 0, 0, 0 }, 0b100, 3, 125).production_setting;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings("pcmd: production setting by 624 building 428 (master 3): weights " ++
        "25,25,25,25,0,0,0 -> 40,10,30,20,0,0,0 locks 0x4 next 3, factor 100 -> 125", out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged)");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: production setting by 623 building 428 refused: NotOwner", out.buffered());
}
