//! The budget a building's master may spend: the master letter's budget counter (lcamt.c ai_MasterLetterSettings, sent
//! at the letter's exit) and the masters page of the statistics (lcdom.c ai_PlayerStatsPanel). The player enters it
//! in his currency; it is set in money (World.budgetMoney) into the building, and the master's budget changes by the
//! difference to the building's before, as both windows sent it (the building's as a value, the master's as a
//! delta). Only for a building the issuing player owns (Building.isOwnedBy) that has a master
//! (World.buildingMaster), as only then either window offers the budget (the letter's settings need the master,
//! the page lists the player's buildings with one). Both budgets are read by the AI of the machine that runs the
//! master only (ai.c ai_IsLocalJob: the owner's); a human's building has its budget from messages alone (f3gmt.c
//! gm_CreateBuilding, f3init.c init_GiveFirstPlayerBuildings, this command), main_EndRound spreads only the
//! computers'.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const MasterBudget = @This();

building: world.BuildingId,
budget: world.MasterBudget,

// ---- the wire: [0] the building, [1] the budget in the player's currency ----------------------------------------

pub const arg_count = 2;

pub fn encode(f: MasterBudget, args: *[arg_count]i32) void {
    args[0] = @backingInt(f.building);
    args[1] = f.budget.units;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!MasterBudget {
    return .{ .building = @fromBackingInt(args[0]), .budget = world.MasterBudget.clamp(args[1]) };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoBuilding, NotOwner, NoMaster, NoCurrency };

pub const Effect = struct {
    building: world.Building,
    master: world.CharId,
    budget: i32,
};

pub fn apply(f: MasterBudget, w: *const world.World, p: world.Player) ApplyError!Effect {
    const b = w.building(f.building) orelse return error.NoBuilding;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    const m = w.buildingMaster(b) orelse return error.NoMaster;
    const money = w.budgetMoney(f.budget) orelse return error.NoCurrency;
    const effect: Effect = .{ .building = b, .master = m.id(), .budget = b.budget() };
    b.setBudget(money);
    m.addBudget(money.units -% effect.budget);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: MasterBudget, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: master budget by {d} building {d} refused: {s}", .{
        @backingInt(issuer), @backingInt(f.building), @errorName(err),
    });
}

/// The building's budget before and after; the master's own budget is local (netsum.c), only its change is shown.
pub fn writeApplied(_: MasterBudget, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const b = e.building;
    const now = b.budget();
    const unchanged = if (e.budget == now) " (unchanged)" else "";
    try out.print("pcmd: master budget by {d} building {d} (master {d}): budget {d} -> {d}{s}, master's by {d}", .{
        @backingInt(issuer), @backingInt(b.id()), @backingInt(e.master), e.budget, now, unchanged, now -% e.budget,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.master_budget);
const min = world.MasterBudget.min;
const max = world.MasterBudget.max;

/// the budget in money as the world converts it
fn inMoney(w: *const world.World, units: i32) i32 {
    return w.budgetMoney(world.MasterBudget.clamp(units)).?.units;
}

fn set(building: i32, budget: i32) command.Command {
    return .{ .master_budget = .{ .building = @fromBackingInt(building), .budget = world.MasterBudget.clamp(budget) } };
}

fn message(building: i32, budget: i32) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = set(building, budget) };
}

test "encode: the wire layout" {
    const w = command.encode(message(428, max));
    try testing.expectEqualSlices(i32, &.{ kind, 623, 428, max }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    const cases = [_]command.Message{ message(428, min), message(-5, max), message(1, min + 1) };
    for (cases) |m| try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
}

test "decode: an out-of-range budget is taken to its nearest end" {
    try testing.expectEqualDeep(message(4, min), try command.decode(&.{ kind, 623, 4, min - 1 }));
    try testing.expectEqualDeep(message(4, max), try command.decode(&.{ kind, 623, 4, max + 1 }));
    try testing.expectEqualDeep(message(4, min), try command.decode(&.{ kind, 623, 4, std.math.minInt(i32) }));
    try testing.expectEqualDeep(message(4, max), try command.decode(&.{ kind, 623, 4, std.math.maxInt(i32) }));
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, 4 }));
}

const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

/// testWorld's, the building 428 of player 624 with the master 3, both budgets the lowest the player enters; the
/// lowest and the highest in money
fn masterWorld(t: *world.TestWorld) struct {
    w: world.World,
    house: world.Building,
    master: world.Master,
    least: i32,
    most: i32,
} {
    const s = sim_apply.testWorld(t);
    const master = t.addMaster(3, s.b428);
    const w = t.world();
    const least = inMoney(&w, min);
    s.b428.setBudget(world.Money.fromInt(least).?);
    master.addBudget(least);
    return .{ .w = w, .house = s.b428, .master = master, .least = least, .most = inMoney(&w, max) };
}

test "apply: sets the building's budget in money, the master's changes by the difference" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    const e = try sim_apply.apply(&s.w, p624, set(428, max));
    try testing.expectEqual(s.least, e.master_budget.budget);
    try testing.expectEqual(s.most, s.house.budget());
    try testing.expectEqual(s.most, s.master.budget());
    // set, not added: the same budget again changes neither
    _ = try sim_apply.apply(&s.w, p624, set(428, max));
    try testing.expectEqual(s.most, s.house.budget());
    try testing.expectEqual(s.most, s.master.budget());
    // the master's budget keeps what his AI spent: only the difference
    s.master.addBudget(-1);
    _ = try sim_apply.apply(&s.w, p624, set(428, min));
    try testing.expectEqual(s.least, s.house.budget());
    try testing.expectEqual(s.least - 1, s.master.budget());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    const before = t.buildingsAndCharsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), set(428, max)));
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p624, set(999, max)));
    // another player's building, one without owner
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, set(428, max)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p624, set(430, max)));
    // the player's building without a master
    try testing.expectError(error.NoMaster, sim_apply.apply(&s.w, p623, set(420, max)));
    try testing.expectEqualSlices(u8, &before, &t.buildingsAndCharsBytes());
}

test "apply: a bank's master too, whose letter is a notice but whose row the masters page has" {
    var t: world.TestWorld = .{};
    _ = sim_apply.testWorld(&t);
    const bank = t.addBank(3, 440, @fromBackingInt(@intCast(2)), world.BankFee.min.percent, world.BankFee.min.percent);
    _ = t.addMaster(3, bank);
    const w = t.world();
    _ = try sim_apply.apply(&w, p624, set(440, min));
    try testing.expectEqual(inMoney(&w, min), bank.budget());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = masterWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const f = set(428, max).master_budget;
    const p = s.w.player(p624).?;
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(
        &want,
        "pcmd: master budget by 624 building 428 (master 3): budget {d} -> {d}, master's by {d}",
        .{ s.least, s.most, s.most - s.least },
    ), out.buffered());
    out = .fixed(&buf);
    try f.writeApplied(p624, try f.apply(&s.w, p), &out);
    try testing.expectStringEndsWith(out.buffered(), " (unchanged), master's by 0");
    out = .fixed(&buf);
    try f.writeRefused(p623, error.NotOwner, &out);
    try testing.expectEqualStrings("pcmd: master budget by 623 building 428 refused: NotOwner", out.buffered());
}
