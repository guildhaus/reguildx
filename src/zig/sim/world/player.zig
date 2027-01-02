//! A player character and the people of the game by their handles: titles, offices, professions, action points.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

const Building = @import("building.zig").Building;
const BuildingRef = @import("building.zig").BuildingRef;
const CharId = @import("values.zig").CharId;
const CharKind = @import("values.zig").CharKind;
const Crest = @import("values.zig").Crest;
const NetId = @import("values.zig").NetId;
const Spending = @import("values.zig").Spending;
const Spent = @import("values.zig").Spent;
const TestWorld = @import("test_world.zig").TestWorld;
const Title = @import("values.zig").Title;
const World = @import("seam.zig").World;
const cField = @import("c_fields.zig").cField;
const group_a = @import("test_world.zig").group_a;
const group_b = @import("test_world.zig").group_b;
const job_a = @import("test_world.zig").job_a;
const job_a2 = @import("test_world.zig").job_a2;
const job_b = @import("test_world.zig").job_b;

/// A profession the profession window offers: a title group (lcamt.c ai_ChangeProfessionWindow).
pub const Profession = struct {
    group: u8,

    pub const first = c.AI_PROFESSION_FIRST;
    pub const last = c.AI_PROFESSIONS;
    /// the action points a change costs: to a group whose title the character holds, to another (ai_ProfessionCost)
    pub const cost_held = c.AI_PROFESSION_COST_HELD;
    pub const cost_new = c.AI_PROFESSION_COST_NEW;

    pub fn fromInt(v: i32) ?Profession {
        if (v < first or v > last) return null;
        return .{ .group = @intCast(v) };
    }
};

/// A character's action points (AICHAR.actionPoints).
pub const ActionPoints = struct {
    points: u8,

    pub const max = c.AI_ACTION_POINTS_MAX;

    pub fn clamp(v: i32) ActionPoints {
        return .{ .points = @intCast(std.math.clamp(v, 0, max)) };
    }
};

/// A player's record of the round's figures (the_world.PlayerRecord), which every machine clears at the day end (main.c
/// main_CloseRoundFigures).
pub const RoundFigures = struct {
    raw: *the_world.PlayerRecord,

    pub fn spent(r: RoundFigures, kind: Spending) i32 {
        return r.line(kind).*;
    }

    /// added as the original's += did, which wrapped in the image
    pub fn book(r: RoundFigures, kind: Spending, amount: Spent) void {
        const l = r.line(kind);
        l.* +%= amount.units;
    }

    fn line(r: RoundFigures, kind: Spending) *i32 {
        return switch (kind) {
            .upgrade => &r.raw.upgrade_spent,
            .renovation => &r.raw.renovation_spent,
            .repaid => &r.raw.loans_repaid,
            .dark => &r.raw.spy_paid,
            .other => &r.raw.cart_spent,
        };
    }
};

/// A character's skill, the index of AICHAR.skills.
pub const Skill = enum(c_int) {
    negotiation = c.AI_SKILL_NEGOTIATION,
    craft = c.AI_SKILL_CRAFT,
    stealth = c.AI_SKILL_STEALTH,
    combat = c.AI_SKILL_COMBAT,
    rhetoric = c.AI_SKILL_RHETORIC,

    /// a stored point's share of the skill, as f3gmt.c gm_GetSkill scales it (1 / 252)
    pub const per_point: f32 = 0.003968254;
};

pub const Player = struct {
    raw: *the_world.Character,

    pub fn id(p: Player) CharId {
        return @fromBackingInt(@intCast(p.raw.id));
    }

    pub fn netId(p: Player) NetId {
        return @fromBackingInt(@intCast(p.raw.net_id));
    }

    pub fn crest(p: Player) i32 {
        return p.raw.crest_picture;
    }

    /// the player's own building (AICHAR.residence), the residence; null: none, or a free record
    pub fn home(p: Player, w: World) ?Building {
        const b = BuildingRef.get(p.raw.residence, w.buildings) orelse return null;
        return if (b.type != 0) .{ .raw = b } else null;
    }

    pub fn setCrest(p: Player, v: Crest) void {
        p.raw.crest_picture = v.picture();
    }

    pub fn job(p: Player) Title {
        return @fromBackingInt(p.raw.profession_title);
    }

    /// the days served in the job (World.setJob clears them for a new one)
    pub fn jobDays(p: Player) i32 {
        return p.raw.job_days;
    }

    pub fn actionPoints(p: Player) i32 {
        return p.raw.action_points;
    }

    pub fn setActionPoints(p: Player, v: ActionPoints) void {
        p.raw.action_points = v.points;
    }

    pub fn level(p: Player) u8 {
        return p.raw.title_level;
    }

    pub fn setLevel(p: Player, v: TitleLevel) void {
        p.raw.title_level = v.level;
    }

    pub fn person(p: Player) Person {
        return .{ .raw = p.raw };
    }

    pub fn ailments(p: Player) u32 {
        return p.raw.ailments;
    }

    /// sick by a disease, as ord.c ord_MedicusOrder asks
    /// the stored points of the skill (AICHAR.skills), Skill.per_point each
    pub fn skillPoints(p: Player, s: Skill) u8 {
        return p.raw.skills[@intCast(@backingInt(s))];
    }

    pub fn setSkillPoints(p: Player, s: Skill, v: u8) void {
        p.raw.skills[@intCast(@backingInt(s))] = v;
    }

    pub fn hasDisease(p: Player) bool {
        return p.raw.ailments & c.AI_AILMENTS_DISEASES != 0;
    }

    /// The disease 2 at its least severity in its field, as gm_CatchMinorDisease writes it; the health it would take
    /// is left as it is.
    pub fn catchDisease(p: Player) void {
        p.raw.ailments |= c.AI_AILMENT_DISEASE2;
    }

    pub fn officeKind(p: Player) u8 {
        return p.raw.office_kind;
    }
};

/// A title level (AICHAR.titleLevel), which the level orders test (ord.c).
pub const TitleLevel = struct {
    level: u8,

    pub const first = c.AI_LEVEL_FIRST;
    pub const last = c.AI_LEVEL_LAST;

    pub fn fromInt(v: i32) ?TitleLevel {
        if (v < first or v > last) return null;
        return .{ .level = @intCast(v) };
    }
};

/// AIBLD.condition: renovated below a roll (main.c main_EndRound), destroyed at 0
pub const BuildingCondition = struct {
    condition: u8,

    pub const max = c.AI_BLD_CONDITION_MAX;

    pub fn fromInt(v: i32) ?BuildingCondition {
        if (v < 0 or v > max) return null;
        return .{ .condition = @intCast(v) };
    }
};

/// AICHAR.relatives' none, as gm_KillSpieler and the divorce write it
pub const no_relative: i32 = -1;

/// Any character, as f3gmt.c gm_FindChar finds one by its netId (World.person).
pub const Person = struct {
    raw: *the_world.Character,

    pub fn id(q: Person) CharId {
        return @fromBackingInt(@intCast(q.raw.id));
    }

    pub fn netId(q: Person) NetId {
        return @fromBackingInt(@intCast(q.raw.net_id));
    }

    pub fn isHuman(q: Person) bool {
        const kind = std.enums.fromInt(CharKind, q.raw.kind) orelse return false;
        return kind.isHuman();
    }

    /// alive as the courtship sees a spouse (ord.c ord_ApplyForOffice): a lifeState and not AICHAR_DEAD
    pub fn isAlive(q: Person) bool {
        return q.raw.life_state != 0 and q.raw.kind != c.AICHAR_DEAD;
    }

    /// the rounds the character is held yet as a thieves' guild's hostage; 0: free
    pub fn heldRounds(q: Person) u8 {
        return q.raw.held_rounds;
    }

    pub fn setHeldRounds(q: Person, v: u8) void {
        q.raw.held_rounds = v;
    }

    pub fn sex(q: Person) u8 {
        return q.raw.sex;
    }

    pub fn level(q: Person) u8 {
        return q.raw.title_level;
    }

    /// the husband or wife (AICHAR.relatives[0]); null: none
    pub fn spouse(q: Person) ?NetId {
        const v = q.raw.relatives[0];
        return if (v == no_relative) null else @fromBackingInt(@as(u32, @bitCast(v)));
    }

    /// the family word (AICHAR.familyId), the player record's slot of a dynasty head
    pub fn family(q: Person) u16 {
        return q.raw.family_id;
    }

    /// the building the character works for (AICHAR.workplace); null: none. Its owner leads him (f3gmt.c
    /// gm_PermissionBits' 0x800, which lets a player select him)
    pub fn workplace(q: Person, w: World) ?Building {
        const r = q.raw.workplace;
        return .{ .raw = r.get(w.buildings) orelse return null };
    }

    /// the kind of his job (AICHAR.jobKind), 0: none
    pub fn jobKind(q: Person) u8 {
        return q.raw.job_kind;
    }
};

/// An office kind (Office.kind, AICHAR.officeKind): an index of amt_Kinds, not 0 (none).
pub const OfficeKind = struct {
    kind: u8,

    pub const max = c.AMT_KINDS - 1;

    pub fn fromInt(v: i32) ?OfficeKind {
        if (v < 1 or v > max) return null;
        return .{ .kind = @intCast(v) };
    }
};

/// An office record of amt_Offices (src/zig/world/office.zig).
pub const Office = struct {
    raw: *the_world.Office,

    pub fn index(o: Office) u8 {
        return o.raw.number;
    }

    /// the holder's netId; null: none
    pub fn owner(o: Office) ?NetId {
        return if (o.raw.holder == no_owner) null else @fromBackingInt(@as(u32, @bitCast(o.raw.holder)));
    }

    /// Office.holder's none (amt_InitTable)
    pub const no_owner: c_int = -1;
};

test "player: the first used human with the network id" {
    var chars = [_]the_world.Character{ .{}, .{}, .{}, .{} };
    chars[0] = .{ .id = @backingInt(CharId.none), .kind = c.AICHAR_HUMAN, .net_id = 3 }; // free slot
    chars[1] = .{ .id = 1, .kind = c.AICHAR_CHILD, .net_id = 3 }; // not human
    chars[2] = .{ .id = 2, .kind = c.AICHAR_HUMAN, .net_id = 3 };
    chars[3] = .{ .id = 3, .kind = c.AICHAR_HUMAN, .net_id = 4 };
    const w: World = .{ .buildings = &.{}, .building_objects = &.{}, .chars = &chars };
    try std.testing.expectEqual(&chars[2], w.player(@fromBackingInt(@intCast(3))).?.raw);
    try std.testing.expectEqual(&chars[3], w.player(@fromBackingInt(@intCast(4))).?.raw);
    try std.testing.expectEqual(null, w.player(@fromBackingInt(@intCast(5))));
}

test "player handle: crest; crestBearer: another player character" {
    const crests: [4]Crest = .{ @fromBackingInt(1), @fromBackingInt(2), @fromBackingInt(3), @fromBackingInt(4) };
    var t: TestWorld = .{};
    const p = t.addPlayer(0, 77);
    const q = t.addPlayer(1, 78);
    t.addComputer(2, crests[1]);
    t.chars[3] = .{ .id = 3, .kind = c.AICHAR_CHILD, .crest_picture = crests[2].picture() };
    const w = t.world();
    try std.testing.expectEqual(@as(i32, 0), p.crest());
    p.setCrest(crests[0]);
    try std.testing.expectEqual(crests[0].picture(), p.crest());
    try std.testing.expectEqual(null, w.crestBearer(crests[0], p));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(0))), w.crestBearer(crests[0], q));
    try std.testing.expectEqual(@as(?CharId, @fromBackingInt(@intCast(2))), w.crestBearer(crests[1], p));
    try std.testing.expectEqual(null, w.crestBearer(crests[2], p));
    try std.testing.expectEqual(null, w.crestBearer(crests[3], p));
    t.chars[2].id = @backingInt(CharId.none);
    try std.testing.expectEqual(null, w.crestBearer(crests[1], p));
}

test "Profession: only AI_PROFESSION_FIRST .. AI_PROFESSIONS" {
    for ([_]i32{ c.AI_PROFESSION_FIRST - 1, c.AI_PROFESSIONS + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?Profession, null), Profession.fromInt(v));
    }
    for (c.AI_PROFESSION_FIRST..c.AI_PROFESSIONS + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), Profession.fromInt(@intCast(v)).?.group);
    }
    // every profession is a slot of a player record
    try std.testing.expect(Profession.last < c.GM_TITLE_GROUPS);
}

test "ActionPoints: clamp into 0 .. AI_ACTION_POINTS_MAX" {
    try std.testing.expectEqual(@as(u8, 0), ActionPoints.clamp(std.math.minInt(i32)).points);
    try std.testing.expectEqual(@as(u8, 0), ActionPoints.clamp(-1).points);
    const below = c.AI_ACTION_POINTS_MAX - 1;
    try std.testing.expectEqual(@as(u8, below), ActionPoints.clamp(below).points);
    try std.testing.expectEqual(@as(u8, c.AI_ACTION_POINTS_MAX), ActionPoints.clamp(c.AI_ACTION_POINTS_MAX + 1).points);
    try std.testing.expectEqual(@as(u8, c.AI_ACTION_POINTS_MAX), ActionPoints.clamp(std.math.maxInt(i32)).points);
}

test "player handle: action points, job, the days served" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    try std.testing.expectEqual(Title.none, p.job());
    t.setActionPoints(p, c.AI_ACTION_POINTS_MAX + 1);
    try std.testing.expectEqual(@as(i32, c.AI_ACTION_POINTS_MAX + 1), p.actionPoints());
    p.setActionPoints(ActionPoints.clamp(0));
    try std.testing.expectEqual(@as(i32, 0), p.actionPoints());
    t.setJobDays(p, c.AI_ACTION_POINTS_MAX);
    try std.testing.expectEqual(@as(i32, c.AI_ACTION_POINTS_MAX), p.jobDays());
}

const profession_a: Profession = .{ .group = Profession.last };

test "firstTitle: the group's last title number; heldTitle: the job of the group, else the record's" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    const w = t.world();
    try std.testing.expectEqual(null, w.firstTitle(profession_a));
    t.addTitle(job_b, profession_a.group);
    t.addTitle(job_a2, profession_a.group);
    try std.testing.expectEqual(@as(?Title, @fromBackingInt(job_a2)), w.firstTitle(profession_a));
    try std.testing.expectEqual(Title.none, w.heldTitle(p, profession_a));
    t.setJob(p, job_b, profession_a.group);
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), w.heldTitle(p, profession_a));
    t.setRecordJob(p, c.AI_PLAYER_RECORDS - 1, job_a2, profession_a.group);
    t.setJob(p, job_a, group_a);
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_a2)), w.heldTitle(p, profession_a));
}

test "setJob: gm_SetJob's days and player record" {
    const slot = c.AI_PLAYER_RECORDS - 1;
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 623);
    t.setRecordJob(p, slot, job_a, group_a);
    t.addTitle(job_a2, group_a);
    t.addTitle(job_b, group_b);
    t.setJobDays(p, 1);
    const w = t.world();
    // the job left stays in its group's slot; an empty slot takes the new job
    w.setJob(p, @fromBackingInt(job_b));
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), p.job());
    try std.testing.expectEqual(@as(i32, 0), p.jobDays());
    try std.testing.expectEqual(job_a, t.recordJob(slot, group_a));
    try std.testing.expectEqual(job_b, t.recordJob(slot, group_b));
    // a lower title replaces a group's slot, a higher one does not
    w.setJob(p, @fromBackingInt(job_a2));
    try std.testing.expectEqual(job_a2, t.recordJob(slot, group_a));
    t.setJobDays(p, 1);
    w.setJob(p, @fromBackingInt(job_a2));
    try std.testing.expectEqual(@as(i32, 1), p.jobDays());
    t.setRecordJob(p, slot, job_a2, group_a);
    w.setJob(p, @fromBackingInt(job_a));
    try std.testing.expectEqual(job_a2, t.recordJob(slot, group_a));
    // a character without a record: the job only
    p.raw.family_id = 0;
    const before = t.player_records;
    w.setJob(p, @fromBackingInt(job_b));
    try std.testing.expectEqual(@as(Title, @fromBackingInt(job_b)), p.job());
    try std.testing.expectEqualSlices(u8, std.mem.asBytes(&before), std.mem.asBytes(&t.player_records));
}
