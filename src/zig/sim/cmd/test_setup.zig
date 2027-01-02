//! The scripted test player's setups (src/zig/testplay.zig: LEVEL, POINTS, SPOUSE, SICK, OFFICE, ROOM, CONDITION,
//! PIECE, HISTORY, PEACE, MONEY, MISSION, SLOTS, HOSTAGE, BLAZE, SKILLS): they put the issuing player into the preconditions of
//! the dialogs whose waits for an own message the test player runs (docs/network.md, waits for an own message), or the
//! game into states the start game cannot reach, on every machine at the same message, as every command. No window
//! issues them, only testplay.c.
//! Refused unless the game runs with its setups on (World.testSetups: the game flag of TESTSETUP on the host's command
//! line, which the session hands to every machine, so that all apply or all refuse).
//!
//! level: the title level as the title ceremony sets it (he_RunTitleCeremony's field delta of AICHAR.titleLevel), at
//! once instead of the citizenship and one rank a day by the worth (gv_CheckRankUp). action_points:
//! AICHAR.actionPoints, as cm_ExApDelta keeps it. spouse: the partner married as the courtship's stage 1 links the two
//! (World.marry); refused while the player has a living spouse, for a partner that is gone, dead, human or married, and
//! of the player's sex.
//! sickness: the disease 2 at its least severity (Player.catchDisease), refused while sick. office: the first record of
//! the kind held by the player (World.giveOffice), refused when it is the player's. home_room: the room built into
//! the player's residence (Player.home) as the room upgrade adds it (World.addRoom), at once instead of the upgrade's
//! price and hours; refused for a residence the player does not own or that has the room. building_condition: the
//! condition (AIBLD.condition) of a building of any owner, so that its owner's master renovates it at the round's end
//! (main.c main_EndRound), which the scripted run's two years do not bring.
//! piece: an upgrade's piece (World.addPiece) in a building of any owner whose class holds it, as the upgrade adds
//! it: the thieves' guild's prison a kidnapping needs, the graveyard's pieces its owner's haunting, decay and pact
//! need, the inn's dark corner its robbery needs, which a computer buys at random over years; refused for another
//! class's building and one that has it.
//! history: the yearly history's text command (World.runHistory), which a run's history texts may never hold; its
//! events (the conversion 0x81, the delay 0x80, the exam offer 0x7f, the donation 0x54, the investment 0x55, the
//! robber knights 0x51, the plague 0x59, the uprising 0x7d) are shared kinds.
//! peace: the player's quarrels end (World.endQuarrels), so that a computer's insult the run may bring before the
//! player's own insult does not take its order from the panel (ord.c ord_BlackmailContactOrder: not in a quarrel).
//! money: the player's money (World.money), the difference entering or leaving the game (World.moveMoney), so that a
//! window's money check fails, which the start money of MO_MONEY never lets it.
//! mission: the player's running mission (its record, else the one a new mission takes: World.missionSlot) of the type
//! and done, the player the mission partner and the mission mode its kind, as the mission check finds a mission done
//! (he_b.c he_RunMissionCheck), so that the game asks for the next (the player command mission_end), which no start
//! game without a mission mode asks; refused for a type the table lacks and while another player's choice is awaited.
//! store_slots: the level of the first row of slots of a store of any owner (Object.slotLevel), so that the store
//! window offers two slots of the row, the second joining the first's running order, which the start game's stores at
//! or one below their limits never do; refused for an object that is no store.
//! hostage: the player held the rounds by a thieves' guild of any owner, as a kidnapping's success holds a character
//! (he_c.c he_RunKidnap): the guild's hostage, the held rounds and, unless the guild has one of the player, its ransom
//! (World.startRansom), so that the kidnapping room offers the escape, which no start game's guild brings about;
//! 0 rounds leave a ransom whose character is held no more. Refused for an ownerless guild and while it holds another.
//! fire: a building of any owner on fire for the burning time (World.startFire), as a cannon ball's fire, so that its
//! owner's window offers the fire fighting; refused while it burns.
//! skills: the player's five stored skills, so that the chances they make (the escape's) reach their highest, which a
//! start game's character never has.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const TestSetup = @This();

setup: Setup,

pub const What = enum(i32) {
    level = 1,
    action_points,
    spouse,
    sickness,
    office,
    home_room,
    building_condition,
    piece,
    history,
    peace,
    money,
    mission,
    store_slots,
    hostage,
    fire,
    skills,
};

pub const Setup = union(What) {
    level: world.TitleLevel,
    action_points: world.ActionPoints,
    spouse: world.NetId,
    sickness,
    office: world.OfficeKind,
    home_room: world.HomeRoom,
    building_condition: BuildingCondition,
    piece: Piece,
    history: world.HistoryCommand,
    peace,
    money: world.Money,
    mission: world.MissionType,
    store_slots: StoreSlots,
    hostage: Hostage,
    fire: Fire,
    skills: u8,
};

pub const BuildingCondition = struct { building: world.BuildingId, condition: world.BuildingCondition };
pub const Piece = struct { building: world.BuildingId, piece: world.BuildingPiece };
pub const StoreSlots = struct { store: world.ObjectId, level: u8 };
pub const Hostage = struct { guild: world.BuildingId, rounds: u8 };
pub const Fire = struct { building: world.BuildingId, duration: u8 };

// ---- the wire: [0] what, [1] its value (sickness, peace: none, 0), [2] the building of building_condition, piece,
// hostage and fire, the store of store_slots (the others: 0) ---------------------------------------------------------

pub const arg_count = 3;

pub fn encode(ts: TestSetup, args: *[arg_count]i32) void {
    args[0] = @backingInt(ts.setup);
    args[1] = ts.value();
    args[2] = switch (ts.setup) {
        .building_condition => |v| @backingInt(v.building),
        .piece => |v| @backingInt(v.building),
        .store_slots => |v| @backingInt(v.store),
        .hostage => |v| @backingInt(v.guild),
        .fire => |v| @backingInt(v.building),
        else => 0,
    };
}

fn value(ts: TestSetup) i32 {
    return switch (ts.setup) {
        .level => |v| v.level,
        .action_points => |v| v.points,
        .spouse => |v| @bitCast(@backingInt(v)),
        .sickness => 0,
        .office => |v| v.kind,
        .home_room => |v| @backingInt(v),
        .building_condition => |v| v.condition.condition,
        .piece => |v| @backingInt(v.piece),
        .history => |v| @backingInt(v),
        .peace => 0,
        .money => |v| v.units,
        .mission => |v| @backingInt(v),
        .store_slots => |v| v.level,
        .hostage => |v| v.rounds,
        .fire => |v| v.duration,
        .skills => |v| v,
    };
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!TestSetup {
    const what = std.enums.fromInt(What, args[0]) orelse return error.BadValue;
    const v = args[1];
    return .{ .setup = switch (what) {
        .level => .{ .level = world.TitleLevel.fromInt(v) orelse return error.BadValue },
        .action_points => .{ .action_points = .clamp(v) },
        .spouse => .{ .spouse = @fromBackingInt(@as(u32, @bitCast(v))) },
        .sickness => if (v == 0) .sickness else return error.BadValue,
        .office => .{ .office = world.OfficeKind.fromInt(v) orelse return error.BadValue },
        .home_room => .{ .home_room = std.enums.fromInt(world.HomeRoom, v) orelse return error.BadValue },
        .building_condition => .{ .building_condition = .{
            .building = @fromBackingInt(args[2]),
            .condition = world.BuildingCondition.fromInt(v) orelse return error.BadValue,
        } },
        .piece => .{ .piece = .{
            .building = @fromBackingInt(args[2]),
            .piece = std.enums.fromInt(world.BuildingPiece, v) orelse return error.BadValue,
        } },
        .history => .{ .history = std.enums.fromInt(world.HistoryCommand, v) orelse return error.BadValue },
        .peace => if (v == 0) .peace else return error.BadValue,
        .money => .{ .money = world.Money.fromInt(v) orelse return error.BadValue },
        .mission => .{ .mission = @fromBackingInt(std.math.cast(u8, v) orelse return error.BadValue) },
        .store_slots => .{ .store_slots = .{
            .store = @fromBackingInt(args[2]),
            .level = std.math.cast(u8, v) orelse return error.BadValue,
        } },
        .hostage => .{ .hostage = .{
            .guild = @fromBackingInt(args[2]),
            .rounds = std.math.cast(u8, v) orelse return error.BadValue,
        } },
        .skills => .{ .skills = std.math.cast(u8, v) orelse return error.BadValue },
        .fire => .{ .fire = .{
            .building = @fromBackingInt(args[2]),
            .duration = std.math.cast(u8, v) orelse return error.BadValue,
        } },
    } };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{
    NotTesting,
    Married,
    NoPartner,
    PartnerMarried,
    SameSex,
    Sick,
    NoOffice,
    OwnOffice,
    NoHome,
    HasRoom,
    NoBuilding,
    OtherClass,
    HasPiece,
    NoMissionType,
    MissionsFull,
    PartnerWaits,
    NoStore,
    NotGuild,
    NoOwner,
    HasHostage,
    Burning,
} || world.World.ObjectError || world.World.MoneyError;

pub const Effect = struct {
    player: world.Player,
    /// what the setup changed, as it was (spouse, owner: a netId, -1 none); home_room: the residence's id; history:
    /// none, 0; peace: the insults ended
    before: i32,
    office: ?world.Office = null,
    /// home_room's room, piece's piece, store_slots' store
    room: ?world.Object = null,
    /// money's money after it
    money: i32 = 0,
    building: ?world.Building = null,
    mission: ?world.Mission = null,
    /// mission's place in the table
    slot: usize = 0,
    /// hostage's ransom, fire's fire
    event: ?world.Event = null,
};

pub fn apply(ts: TestSetup, w: *const world.World, p: world.Player) ApplyError!Effect {
    if (!w.testSetups()) return error.NotTesting;
    switch (ts.setup) {
        .level => |v| {
            const effect: Effect = .{ .player = p, .before = p.level() };
            p.setLevel(v);
            return effect;
        },
        .action_points => |v| {
            const effect: Effect = .{ .player = p, .before = p.actionPoints() };
            p.setActionPoints(v);
            return effect;
        },
        .spouse => |id| {
            const me = p.person();
            if (w.isMarried(me)) return error.Married;
            const q = w.person(id) orelse return error.NoPartner;
            if (q.isHuman() or !q.isAlive()) return error.NoPartner;
            if (w.isMarried(q)) return error.PartnerMarried;
            if (q.sex() == me.sex()) return error.SameSex;
            const effect: Effect = .{ .player = p, .before = netIdOrNone(me.spouse()) };
            w.marry(p, q);
            return effect;
        },
        .sickness => {
            if (p.hasDisease()) return error.Sick;
            const effect: Effect = .{ .player = p, .before = @bitCast(p.ailments()) };
            p.catchDisease();
            return effect;
        },
        .office => |k| {
            const o = w.firstOffice(k) orelse return error.NoOffice;
            if (o.owner() == p.netId()) return error.OwnOffice;
            const effect: Effect = .{ .player = p, .before = netIdOrNone(o.owner()), .office = o };
            w.giveOffice(o, p);
            return effect;
        },
        .home_room => |r| {
            const home = p.home(w.*) orelse return error.NoHome;
            if (!home.isOwnedBy(p)) return error.NoHome;
            if (w.hasRoom(home, r)) return error.HasRoom;
            return .{ .player = p, .before = @backingInt(home.id()), .room = try w.addRoom(home, r) };
        },
        .building_condition => |v| {
            const b = w.building(v.building) orelse return error.NoBuilding;
            const effect: Effect = .{ .player = p, .before = b.condition(), .building = b };
            b.setCondition(v.condition);
            return effect;
        },
        .piece => |v| {
            const b = w.building(v.building) orelse return error.NoBuilding;
            if (!w.takesPiece(b, v.piece)) return error.OtherClass;
            if (w.hasPiece(b, v.piece)) return error.HasPiece;
            return .{ .player = p, .before = @backingInt(b.id()), .room = try w.addPiece(b, v.piece), .building = b };
        },
        .history => |k| {
            w.runHistory(k);
            return .{ .player = p, .before = 0 };
        },
        .peace => return .{ .player = p, .before = w.endQuarrels(p) },
        .money => |v| {
            const holder: world.MoneyHolder = .{ .player = p };
            const before = w.money(holder);
            if (v.units < before) {
                try w.moveMoney(holder, null, .{ .units = @intCast(before - v.units) });
            } else if (v.units > before) {
                try w.moveMoney(null, holder, .{ .units = @intCast(v.units - before) });
            }
            return .{ .player = p, .before = before, .money = w.money(holder) };
        },
        .mission => |t| {
            const k = w.missionKind(t) orelse return error.NoMissionType;
            if (w.missionPartner()) |q| if (q != p.netId()) return error.PartnerWaits;
            const running = w.runningMission(p);
            const m = running orelse w.missionSlot(null, k) orelse return error.MissionsFull;
            const before: i32 = if (m.missionType()) |v| @backingInt(v) else 0;
            const effect: Effect = .{ .player = p, .before = before, .mission = m, .slot = m.index(w.*) };
            m.give(p.netId(), t);
            m.setDone();
            w.setMissionMode(k);
            w.setMissionPartner(p.netId());
            return effect;
        },
        .store_slots => |v| {
            const o = w.object(v.store) orelse return error.NoStore;
            if (o.storeKind() == null) return error.NoStore;
            const effect: Effect = .{ .player = p, .before = o.slotLevel(.first), .room = o };
            o.setSlotLevel(.first, v.level);
            return effect;
        },
        .hostage => |v| {
            const b = w.building(v.guild) orelse return error.NoBuilding;
            if (!w.isThievesGuild(b)) return error.NotGuild;
            if (b.owner() == null) return error.NoOwner;
            if (b.hostage()) |h| if (h != p.netId()) return error.HasHostage;
            const q = p.person();
            var effect: Effect = .{ .player = p, .before = q.heldRounds(), .building = b };
            b.setHostage(p.netId());
            q.setHeldRounds(v.rounds);
            if (w.ransomOf(b, p.netId()) == null) w.startRansom(b, q);
            effect.event = w.ransomOf(b, p.netId());
            return effect;
        },
        .fire => |v| {
            const b = w.building(v.building) orelse return error.NoBuilding;
            if (w.buildingFire(b)) |e| if (!e.isEnded()) return error.Burning;
            w.startFire(b, v.duration);
            return .{ .player = p, .before = 0, .building = b, .event = w.buildingFire(b) };
        },
        .skills => |v| {
            const effect: Effect = .{ .player = p, .before = p.skillPoints(.stealth) };
            for (std.enums.values(world.Skill)) |k| p.setSkillPoints(k, v);
            return effect;
        },
    }
}

/// AICHAR.relatives' and AMTOFFICE.holder's none
const none: i32 = -1;

fn netIdOrNone(id: ?world.NetId) i32 {
    return if (id) |v| @bitCast(@backingInt(v)) else none;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(ts: TestSetup, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: test setup by {d} {s} {d} refused: {s}", .{
        @backingInt(issuer), @tagName(ts.setup), ts.value(), @errorName(err),
    });
}

pub fn writeApplied(ts: TestSetup, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const p = e.player;
    try out.print("pcmd: test setup by {d} (character {d}) ", .{ @backingInt(issuer), @backingInt(p.id()) });
    switch (ts.setup) {
        .level => try out.print("level {d} -> {d}", .{ e.before, p.level() }),
        .action_points => try out.print("action points {d} -> {d}", .{ e.before, p.actionPoints() }),
        .spouse => try out.print("spouse {d} -> {d}", .{ e.before, netIdOrNone(p.person().spouse()) }),
        .sickness => try out.print("ailments 0x{x} -> 0x{x}", .{ @as(u32, @bitCast(e.before)), p.ailments() }),
        .office => |k| try out.print("office {d} of kind {d}: owner {d} -> {d}, office kind {d}", .{
            e.office.?.index(), k.kind, e.before, netIdOrNone(e.office.?.owner()), p.officeKind(),
        }),
        .home_room => |r| try out.print("room {d} in building {d}: object {d}", .{
            @backingInt(r), e.before, @backingInt(e.room.?.id()),
        }),
        .building_condition => |v| try out.print("condition of building {d} {d} -> {d}", .{
            @backingInt(v.building), e.before, e.building.?.condition(),
        }),
        .piece => |v| try out.print("piece {d} in building {d}: object {d}", .{
            @backingInt(v.piece), e.before, @backingInt(e.room.?.id()),
        }),
        .history => |k| try out.print("history command {d}", .{@backingInt(k)}),
        .peace => try out.print("quarrels ended: {d}", .{e.before}),
        .money => try out.print("money {d} -> {d}", .{ e.before, e.money }),
        .mission => |t| try out.print("mission in slot {d}: type {d} -> {d}, done, the partner", .{
            e.slot, e.before, @backingInt(t),
        }),
        .store_slots => |v| try out.print("first slots of store {d} {d} -> {d}", .{
            @backingInt(v.store), e.before, e.room.?.slotLevel(.first),
        }),
        .hostage => |v| try out.print("hostage of guild {d}: held rounds {d} -> {d}, ransom {d}", .{
            @backingInt(v.guild), e.before, p.person().heldRounds(), eventId(e.event),
        }),
        .fire => |v| try out.print("fire in building {d} for {d}: event {d}", .{
            @backingInt(v.building), v.duration, eventId(e.event),
        }),
        .skills => try out.print("skills {d} -> {d}", .{ e.before, p.skillPoints(.stealth) }),
    }
}

/// an event's id, -1 none (a record the start found no room for)
fn eventId(e: ?world.Event) i32 {
    return if (e) |x| @backingInt(x.id()) else none;
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.test_setup);

fn setupCmd(s: Setup) command.Command {
    return .{ .test_setup = .{ .setup = s } };
}

fn message(s: Setup) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = setupCmd(s) };
}

const p623: world.NetId = @fromBackingInt(@as(u32, 623));
/// a building of the test world, player 623's
const home_id: world.BuildingId = @fromBackingInt(@as(i32, 420));
const p624: world.NetId = @fromBackingInt(@as(u32, 624));
const partner_id: world.NetId = @fromBackingInt(@as(u32, 900));
const level_a = world.TitleLevel.last;
const office_kind = world.OfficeKind.fromInt(world.OfficeKind.max).?;
// the sexes: any two (AICHAR.sex: 0 / non-0)
const sex_a: u8 = 0;
const sex_b: u8 = 1;

test "encode: the wire layout" {
    const w = command.encode(message(.{ .level = .{ .level = level_a } }));
    try testing.expectEqualSlices(i32, &.{ kind, 623, @backingInt(What.level), level_a }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const s = command.encode(message(.sickness));
    try testing.expectEqualSlices(i32, &.{ kind, 623, @backingInt(What.sickness), 0 }, s[0..4]);
}

test "encode and decode: a round trip" {
    const setups = [_]Setup{
        .{ .level = .{ .level = world.TitleLevel.first } },
        .{ .level = .{ .level = level_a } },
        .{ .action_points = .clamp(world.ActionPoints.max) },
        .{ .spouse = partner_id },
        .sickness,
        .{ .office = office_kind },
        .{ .home_room = .salon },
        .{ .home_room = .music_room },
        .{ .building_condition = .{ .building = home_id, .condition = .{ .condition = 0 } } },
        .{ .building_condition = .{ .building = home_id, .condition = .{ .condition = world.BuildingCondition.max } } },
        .{ .piece = .{ .building = home_id, .piece = .prison } },
        .{ .piece = .{ .building = home_id, .piece = .ruins } },
        .{ .history = .faith_change },
        .{ .history = .break_guild_seats },
        .{ .history = .siege_start },
        .{ .history = .donation },
        .{ .history = .participation },
        .{ .history = .remote_trade_raider },
        .{ .history = .plague },
        .{ .history = .uprising },
        .peace,
        .{ .money = .{ .units = 0 } },
        .{ .money = .{ .units = std.math.maxInt(u31) } },
        .{ .mission = @fromBackingInt(1) },
        .{ .mission = @fromBackingInt(std.math.maxInt(u8)) },
        .{ .store_slots = .{ .store = @fromBackingInt(77), .level = 0 } },
        .{ .store_slots = .{ .store = @fromBackingInt(77), .level = std.math.maxInt(u8) } },
        .{ .hostage = .{ .guild = @fromBackingInt(430), .rounds = 0 } },
        .{ .hostage = .{ .guild = @fromBackingInt(430), .rounds = std.math.maxInt(u8) } },
        .{ .fire = .{ .building = home_id, .duration = 1 } },
        .{ .skills = 0 },
        .{ .skills = std.math.maxInt(u8) },
    };
    for (setups) |s| try testing.expectEqualDeep(message(s), try command.decode(&command.encode(message(s))));
}

test "decode: refuses garbage, clamps the action points" {
    const level = @backingInt(What.level);
    const office = @backingInt(What.office);
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623, level }));
    for ([_]i32{ 0, @backingInt(What.skills) + 1, -1 }) |what| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, what, 1, 0 }));
    }
    for ([_]i32{ world.TitleLevel.first - 1, world.TitleLevel.last + 1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, level, v, 0 }));
    }
    for ([_]i32{ 0, world.OfficeKind.max + 1, -1 }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, office, v, 0 }));
    }
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.sickness), 1, 0 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.peace), 1, 0 }));
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.money), -1, 0 }));
    for ([_]i32{ -1, std.math.maxInt(u8) + 1 }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.mission), v, 0 }));
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.store_slots), v, 77 }));
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.hostage), v, 430 }));
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.fire), v, 420 }));
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.skills), v, 0 }));
    }
    const no_room = @backingInt(world.HomeRoom.salon) - 1;
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.home_room), no_room, 0 }));
    // a room is no piece; the history command between the two
    const piece = @backingInt(What.piece);
    const salon = @backingInt(world.HomeRoom.salon);
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, piece, salon, 0 }));
    const between = @backingInt(world.HistoryCommand.faith_change) + 1;
    try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, @backingInt(What.history), between, 0 }));
    const bld = @backingInt(What.building_condition);
    for ([_]i32{ -1, world.BuildingCondition.max + 1 }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, bld, v, @backingInt(home_id) }));
    }
    const m = try command.decode(&.{ kind, 623, @backingInt(What.action_points), world.ActionPoints.max + 1, 0 });
    try testing.expectEqual(@as(u8, world.ActionPoints.max), m.command.test_setup.setup.action_points.points);
}

/// players 623 and 624 (sex_a), the partner 900 (sex_b, unmarried) and the office record 0 of office_kind, the setups
/// on
const SetupWorld = struct { w: world.World, p: world.Player, partner: world.Person, office: world.Office };

fn setupWorld(t: *world.TestWorld) SetupWorld {
    t.allowTestSetups();
    const partner = t.addPerson(3, @backingInt(partner_id), sex_b);
    const office = t.addOffice(0, 0, office_kind);
    const s = sim_apply.testWorld(t);
    const p = s.w.player(p623).?;
    t.setSpouse(p.person(), null);
    t.setSpouse(s.w.player(p624).?.person(), null);
    return .{ .w = s.w, .p = p, .partner = partner, .office = office };
}

test "apply: the level, the action points" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.{ .level = .{ .level = level_a } }));
    try testing.expectEqual(@as(u8, level_a), s.p.level());
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.{ .action_points = .clamp(world.ActionPoints.max) }));
    try testing.expectEqual(@as(i32, world.ActionPoints.max), s.p.actionPoints());
}

test "apply: married to the partner, who takes the player's family" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    // any family word
    const family = 0x8003;
    t.setFamily(s.p.person(), family);
    const e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .spouse = partner_id }));
    try testing.expectEqual(none, e.test_setup.before);
    try testing.expectEqual(partner_id, s.p.person().spouse().?);
    try testing.expectEqual(p623, s.partner.spouse().?);
    try testing.expectEqual(@as(u16, family), s.partner.family());
    try testing.expect(s.w.isMarried(s.p.person()));
}

test "apply: sick, then an office held" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.sickness));
    try testing.expect(s.p.hasDisease());
    const e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .office = office_kind }));
    try testing.expectEqual(none, e.test_setup.before);
    try testing.expectEqual(p623, s.office.owner().?);
    try testing.expectEqual(office_kind.kind, s.p.officeKind());
    // another player's office passes to the player
    _ = try sim_apply.apply(&s.w, p624, setupCmd(.{ .office = office_kind }));
    try testing.expectEqual(p624, s.office.owner().?);
}

/// the command refused with err, no character, player record or office changed
fn expectRefused(
    t: *world.TestWorld,
    w: *const world.World,
    issuer: world.NetId,
    c: command.Command,
    err: anyerror,
) !void {
    const chars = t.charsAndRecordsBytes();
    const offices = t.officesBytes();
    try testing.expectError(err, sim_apply.apply(w, issuer, c));
    try testing.expectEqualSlices(u8, &chars, &t.charsAndRecordsBytes());
    try testing.expectEqualSlices(u8, &offices, &t.officesBytes());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    try expectRefused(&t, &s.w, @fromBackingInt(@as(u32, 999)), setupCmd(.sickness), error.NoPlayer);
    // a partner gone, human (the other player, the player), of the player's sex, married, dead
    const gone: world.NetId = @fromBackingInt(@as(u32, 901));
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = gone }), error.NoPartner);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = p624 }), error.NoPartner);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = p623 }), error.NoPartner);
    t.setSex(s.partner, sex_a);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = partner_id }), error.SameSex);
    t.setSex(s.partner, sex_b);
    const living = t.addPerson(0, 902, sex_a);
    t.setSpouse(s.partner, living.netId());
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = partner_id }), error.PartnerMarried);
    t.setSpouse(s.partner, null);
    t.setSpouse(s.p.person(), living.netId());
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = partner_id }), error.Married);
    t.setSpouse(s.p.person(), null);
    t.kill(s.partner);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .spouse = partner_id }), error.NoPartner);
    // already sick; no record of the kind; the player's own office
    t.setAilments(s.p, world.TestWorld.disease2);
    try expectRefused(&t, &s.w, p623, setupCmd(.sickness), error.Sick);
    const unheld = world.OfficeKind.fromInt(world.OfficeKind.max - 1).?;
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .office = unheld }), error.NoOffice);
    t.setOfficeOwner(s.office, s.p);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .office = office_kind }), error.OwnOffice);
}

test "apply: a salon, then a music room built into the player's residence" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const home = s.w.building(@fromBackingInt(@as(i32, 420))).?;
    t.setHome(s.p, home);
    const e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .home_room = .salon }));
    try testing.expectEqual(@backingInt(home.id()), e.test_setup.before);
    const salon = e.test_setup.room.?;
    try testing.expect(s.w.isSalon(salon));
    try testing.expectEqual(home.id(), s.w.objectBuilding(salon).?.id());
    try testing.expectEqual(@as(i32, world.TestWorld.first_object_id), @backingInt(salon.id()));
    try testing.expect(!s.w.hasRoom(home, .music_room));
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.{ .home_room = .music_room }));
    try testing.expect(s.w.hasRoom(home, .music_room));
    // the room built: once
    const objects = t.objectsAndCountersBytes();
    try testing.expectError(error.HasRoom, sim_apply.apply(&s.w, p623, setupCmd(.{ .home_room = .salon })));
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
}

test "apply: no room without an own residence" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const objects = t.objectsAndCountersBytes();
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .home_room = .salon }), error.NoHome);
    // another player's building as the home
    t.setHome(s.p, s.w.building(@fromBackingInt(@as(i32, 428))).?);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .home_room = .salon }), error.NoHome);
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
}

test "apply: a building's condition, of any building; refused for one that is gone" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const b = s.w.building(home_id).?;
    const low: world.BuildingCondition = .{ .condition = 10 };
    const cmd = setupCmd(.{ .building_condition = .{ .building = home_id, .condition = low } });
    const e = try sim_apply.apply(&s.w, p623, cmd);
    try testing.expectEqual(@as(i32, low.condition), b.condition());
    try testing.expectEqual(home_id, e.test_setup.building.?.id());
    // another player's building
    const other: world.BuildingId = @fromBackingInt(@as(i32, 428));
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.{ .building_condition = .{ .building = other, .condition = low } }));
    try testing.expectEqual(@as(i32, low.condition), s.w.building(other).?.condition());
    const gone: world.BuildingId = @fromBackingInt(@as(i32, 999));
    const no_building = setupCmd(.{ .building_condition = .{ .building = gone, .condition = low } });
    try expectRefused(&t, &s.w, p623, no_building, error.NoBuilding);
}

test "apply: a store's first slots, of any owner; refused for an object that is no store" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const store = t.addStore(0, 77, s.w.building(@fromBackingInt(@as(i32, 428))).?);
    t.setStoreLevels(store, 3, 2, 1);
    const cmd = setupCmd(.{ .store_slots = .{ .store = @fromBackingInt(77), .level = 1 } });
    const e = try sim_apply.apply(&s.w, p623, cmd);
    try testing.expectEqual(@as(u8, 1), store.slotLevel(.first));
    try testing.expectEqual(@as(u8, 2), store.slotLevel(.second));
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try cmd.test_setup.writeApplied(p623, e.test_setup, &out);
    const line = "pcmd: test setup by 623 (character 1) first slots of store 77 3 -> 1";
    try testing.expectEqualStrings(line, out.buffered());
    _ = t.addObject(1, 78, 428);
    const goods = setupCmd(.{ .store_slots = .{ .store = @fromBackingInt(78), .level = 1 } });
    try expectRefused(&t, &s.w, p623, goods, error.NoStore);
    const gone = setupCmd(.{ .store_slots = .{ .store = @fromBackingInt(79), .level = 1 } });
    try expectRefused(&t, &s.w, p623, gone, error.NoStore);
}

test "apply: the player held by a guild of any owner, its ransom made once; refused for another's hostage" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const guild = s.w.building(@fromBackingInt(@as(i32, 428))).?;
    t.makeGuild(guild);
    const cmd = setupCmd(.{ .hostage = .{ .guild = @fromBackingInt(428), .rounds = 2 } });
    const e = try sim_apply.apply(&s.w, p623, cmd);
    try testing.expectEqual(@as(?world.NetId, p623), guild.hostage());
    try testing.expectEqual(@as(u8, 2), s.p.person().heldRounds());
    const ransom = s.w.ransomOf(guild, p623).?;
    try testing.expectEqual(ransom.id(), e.test_setup.event.?.id());
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try cmd.test_setup.writeApplied(p623, e.test_setup, &out);
    const line = "pcmd: test setup by 623 (character 1) hostage of guild 428: held rounds 0 -> 2, ransom {d}";
    var want: [128]u8 = undefined;
    const ransom_id = @backingInt(ransom.id());
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, line, .{ransom_id}), out.buffered());
    const again = setupCmd(.{ .hostage = .{ .guild = @fromBackingInt(428), .rounds = 0 } });
    _ = try sim_apply.apply(&s.w, p623, again);
    try testing.expectEqual(@as(u8, 0), s.p.person().heldRounds());
    try testing.expectEqual(ransom.id(), s.w.ransomOf(guild, p623).?.id());
    const events = t.eventsBytes();
    try expectRefused(&t, &s.w, p624, cmd, error.HasHostage);
    const house = setupCmd(.{ .hostage = .{ .guild = home_id, .rounds = 1 } });
    try expectRefused(&t, &s.w, p623, house, error.NotGuild);
    const nobodys = s.w.building(@fromBackingInt(@as(i32, 430))).?;
    t.makeGuild(nobodys);
    const ownerless = setupCmd(.{ .hostage = .{ .guild = @fromBackingInt(430), .rounds = 1 } });
    try expectRefused(&t, &s.w, p623, ownerless, error.NoOwner);
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
}

test "apply: a building of any owner on fire; refused while it burns" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const cmd = setupCmd(.{ .fire = .{ .building = @fromBackingInt(428), .duration = 3 } });
    const e = try sim_apply.apply(&s.w, p623, cmd);
    const fire = s.w.buildingFire(s.w.building(@fromBackingInt(@as(i32, 428))).?).?;
    try testing.expectEqual(fire.id(), e.test_setup.event.?.id());
    try testing.expectEqual(@as(i32, 3), t.fireDuration(fire));
    const events = t.eventsBytes();
    try testing.expectError(error.Burning, sim_apply.apply(&s.w, p623, cmd));
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    const gone = setupCmd(.{ .fire = .{ .building = @fromBackingInt(999), .duration = 3 } });
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, gone));
}

test "apply: the player's five stored skills" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const cmd = setupCmd(.{ .skills = 252 });
    const e = try sim_apply.apply(&s.w, p623, cmd);
    for (std.enums.values(world.Skill)) |k| try testing.expectEqual(@as(u8, 252), s.p.skillPoints(k));
    var buf: [128]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    try cmd.test_setup.writeApplied(p623, e.test_setup, &out);
    try testing.expectEqualStrings("pcmd: test setup by 623 (character 1) skills 0 -> 252", out.buffered());
}

test "apply: a graveyard's pieces, of any owner; refused for another class, twice and for a building that is gone" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const yard_id: world.BuildingId = @fromBackingInt(@as(i32, 428));
    const yard = s.w.building(yard_id).?;
    t.makeGraveyard(yard);
    const gargoyle = setupCmd(.{ .piece = .{ .building = yard_id, .piece = .gargoyle_head } });
    const e = try sim_apply.apply(&s.w, p623, gargoyle);
    try testing.expectEqual(@backingInt(yard_id), e.test_setup.before);
    try testing.expectEqual(yard_id, s.w.objectBuilding(e.test_setup.room.?).?.id());
    try testing.expect(s.w.hasPiece(yard, .gargoyle_head));
    try testing.expect(!s.w.hasPiece(yard, .ruins));
    const objects = t.objectsAndCountersBytes();
    try testing.expectError(error.HasPiece, sim_apply.apply(&s.w, p623, gargoyle));
    // the prison is a thieves' guild's; the house's class holds no piece
    const prison = setupCmd(.{ .piece = .{ .building = yard_id, .piece = .prison } });
    try testing.expectError(error.OtherClass, sim_apply.apply(&s.w, p623, prison));
    const house = setupCmd(.{ .piece = .{ .building = home_id, .piece = .ruins } });
    try testing.expectError(error.OtherClass, sim_apply.apply(&s.w, p623, house));
    const gone = setupCmd(.{ .piece = .{ .building = @fromBackingInt(@as(i32, 999)), .piece = .ruins } });
    try testing.expectError(error.NoBuilding, sim_apply.apply(&s.w, p623, gone));
    try testing.expectEqualSlices(u8, &objects, &t.objectsAndCountersBytes());
}

test "apply: a history command runs, refused without the setups on" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, setupCmd(.{ .history = .break_guild_seats }));
    try testing.expectEqual(world.HistoryCommand.break_guild_seats, t.historyRun().?);
    var off: world.TestWorld = .{};
    const w = sim_apply.testWorld(&off).w;
    try expectRefused(&off, &w, p623, setupCmd(.{ .history = .faith_change }), error.NotTesting);
    try testing.expectEqual(@as(?world.HistoryCommand, null), off.historyRun());
}

test "apply: the player's insults and their duel challenges end, the others' stay" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const now: world.Time = .{ .year = 2, .hour = 8, .min = 58, .sec = 0 };
    t.setClock(now);
    // a computer's insult of the player, asking the player; the player's of the other player; one of two others
    const theirs = t.addInsult(0, 50, @backingInt(partner_id), 623, 1, true);
    const own = t.addInsult(2, 52, 623, 624, 2, false);
    const others = t.addInsult(3, 53, 624, @backingInt(partner_id), 1, false);
    const e = try sim_apply.apply(&s.w, p623, setupCmd(.peace));
    try testing.expectEqual(@as(i32, 2), e.test_setup.before);
    const challenge = s.w.event(@fromBackingInt(@as(i32, 51))).?;
    for ([_]world.Event{ theirs, challenge, own }) |q| {
        try testing.expectEqual(@backingInt(world.PatrolStage.ended), q.stage());
        try testing.expectEqual(now, q.end());
    }
    try testing.expectEqual(@as(i32, 1), others.stage());
}

test "apply: peace without a quarrel changes nothing" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const e = try sim_apply.apply(&s.w, p623, setupCmd(.peace));
    try testing.expectEqual(@as(i32, 0), e.test_setup.before);
}

test "apply: the player's money down, to none and up from none" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    const holder: world.MoneyHolder = .{ .player = s.p };
    _ = t.addMoney(0, holder, 1000);
    var e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .money = .{ .units = 10 } }));
    try testing.expectEqual(@as(i32, 1000), e.test_setup.before);
    try testing.expectEqual(@as(i32, 10), s.w.money(holder));
    e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .money = .{ .units = 0 } }));
    try testing.expectEqual(@as(i32, 0), e.test_setup.money);
    e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .money = .{ .units = 500 } }));
    try testing.expectEqual(@as(i32, 0), e.test_setup.before);
    try testing.expectEqual(@as(i32, 500), s.w.money(holder));
}

test "apply: the player's mission of the type, done, the player the partner and the mode its kind" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    t.addMissionType(0, 1, 0);
    t.addMissionType(1, 5, 1);
    _ = t.addMission(0, @backingInt(p624), 1);
    var e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .mission = @fromBackingInt(5) }));
    try testing.expectEqual(@as(usize, 1), e.test_setup.slot);
    const m = s.w.runningMission(s.p).?;
    try testing.expectEqual(@as(?world.MissionType, @fromBackingInt(5)), m.missionType());
    try testing.expect(m.isDone());
    try testing.expectEqual(@as(?world.NetId, p623), s.w.missionPartner());
    try testing.expectEqual(world.MissionKind.fromInt(1), s.w.missionMode());
    // again: the same record, its type the new one
    e = try sim_apply.apply(&s.w, p623, setupCmd(.{ .mission = @fromBackingInt(1) }));
    try testing.expectEqual(@as(i32, 5), e.test_setup.before);
    try testing.expectEqual(@as(usize, 1), e.test_setup.slot);
    try testing.expectEqual(world.MissionKind.fromInt(0), s.w.missionMode());
    // another player's choice awaited; a type the table lacks
    const before = t.missionState();
    try expectRefused(&t, &s.w, p624, setupCmd(.{ .mission = @fromBackingInt(5) }), error.PartnerWaits);
    try expectRefused(&t, &s.w, p623, setupCmd(.{ .mission = @fromBackingInt(99) }), error.NoMissionType);
    try testing.expectEqualDeep(before, t.missionState());
}

test "apply: refused without the setups on" {
    var t: world.TestWorld = .{};
    const w = sim_apply.testWorld(&t).w;
    try expectRefused(&t, &w, p623, setupCmd(.{ .level = .{ .level = level_a } }), error.NotTesting);
    try expectRefused(&t, &w, p623, setupCmd(.sickness), error.NotTesting);
    try expectRefused(&t, &w, p623, setupCmd(.{ .action_points = .clamp(0) }), error.NotTesting);
    const condition0: world.BuildingCondition = .{ .condition = 0 };
    const bld = setupCmd(.{ .building_condition = .{ .building = home_id, .condition = condition0 } });
    try expectRefused(&t, &w, p623, bld, error.NotTesting);
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = setupWorld(&t);
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const level = setupCmd(.{ .level = .{ .level = level_a } }).test_setup;
    try level.writeApplied(p623, try level.apply(&s.w, s.p), &out);
    const applied = "pcmd: test setup by 623 (character 1) level 0 -> {d}";
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, applied, .{level_a}), out.buffered());
    out = .fixed(&buf);
    const office = setupCmd(.{ .office = office_kind }).test_setup;
    try office.writeApplied(p623, try office.apply(&s.w, s.p), &out);
    const held = "pcmd: test setup by 623 (character 1) office 0 of kind {d}: owner -1 -> 623, office kind {d}";
    const kinds = .{ office_kind.kind, office_kind.kind };
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, held, kinds), out.buffered());
    out = .fixed(&buf);
    const sick = setupCmd(.sickness).test_setup;
    try sick.writeApplied(p623, try sick.apply(&s.w, s.p), &out);
    const ill = "pcmd: test setup by 623 (character 1) ailments 0x0 -> 0x{x}";
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, ill, .{world.TestWorld.disease2}), out.buffered());
    out = .fixed(&buf);
    try testing.expectError(error.Sick, sick.apply(&s.w, s.p));
    try sick.writeRefused(p623, error.Sick, &out);
    try testing.expectEqualStrings("pcmd: test setup by 623 sickness 0 refused: Sick", out.buffered());
    out = .fixed(&buf);
    t.setHome(s.p, s.w.building(@fromBackingInt(@as(i32, 420))).?);
    const room = setupCmd(.{ .home_room = .salon }).test_setup;
    try room.writeApplied(p623, try room.apply(&s.w, s.p), &out);
    const built = "pcmd: test setup by 623 (character 1) room {d} in building 420: object {d}";
    const ids = .{ @backingInt(world.HomeRoom.salon), world.TestWorld.first_object_id };
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, built, ids), out.buffered());
}
