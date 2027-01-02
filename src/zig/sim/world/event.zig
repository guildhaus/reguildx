//! An event of the game (a job, a watch, a question, a courtship) by its handle, and the clock its times run on.

const std = @import("std");
const c = @import("game_c");
const aishared = @import("aishared");
const the_world = @import("world");

const BuildingId = @import("values.zig").BuildingId;
const HireRow = @import("building.zig").HireRow;
const NetId = @import("values.zig").NetId;
const SlotRow = @import("values.zig").SlotRow;
const TestWorld = @import("test_world.zig").TestWorld;
const World = @import("seam.zig").World;

pub const EventId = enum(i32) { _ };

/// A reading of the game clock (the_world.Clock).
pub const Time = struct {
    year: i32,
    hour: u16,
    min: i32,
    sec: i32,

    pub const per_minute = 60;
    pub const per_hour = 60;
    pub const per_day = 24;

    /// hour:mm:ss, for the trace
    pub fn format(t: Time, out: *std.Io.Writer) std.Io.Writer.Error!void {
        const clock = .{ t.hour, @as(u32, @bitCast(t.min)), @as(u32, @bitCast(t.sec)) };
        try out.print("{d}:{d:0>2}:{d:0>2}", clock);
    }

    /// t a Clock, or C's AITIME in a record that is not yet the World's
    pub fn of(t: anytype) Time {
        return .{ .year = t.year, .hour = t.hour, .min = t.min, .sec = t.sec };
    }

    /// t later by the minutes and seconds, carried into the hour and the day as f3gmt.c gm_AddTime carries them
    pub fn later(t: Time, minutes: u8, seconds: u8) Time {
        var r = t;
        r.sec += seconds;
        r.min += @divTrunc(r.sec, per_minute);
        r.sec = @rem(r.sec, per_minute);
        r.min += minutes;
        var h: i32 = r.hour + @divTrunc(r.min, per_hour);
        r.min = @rem(r.min, per_hour);
        while (h >= per_day) : (h -= per_day) r.year += 1;
        r.hour = @intCast(h);
        return r;
    }
};

/// the minutes a claimed watch stays bound before its run looks again (he_c.c he_DetectAttack)
pub const watch_bind_minutes = c.HE_WATCH_BIND_MINUTES;

/// A stage a watch's step sets (he_person.c he_RunPatrol).
pub const PatrolStage = enum(i32) {
    ended = c.HE_STAGE_ENDED,
    target = c.HE_PATROL_TARGET,
    home = c.HE_PATROL_HOME,
    walking = c.HE_PATROL_WALKING,
    next = c.HE_PATROL_NEXT,
};

pub const patrol_guards = @typeInfo(@FieldType(the_world.event.Patrol, "guards")).array.len;
pub const patrol_way = @typeInfo(@FieldType(the_world.event.Patrol, "way")).array.len;

/// Places of a watch's guards (the_world.event.Patrol guards), as pcmd_PatrolStep's drop names them.
pub const PatrolGuards = std.bit_set.Integer(patrol_guards);

/// A watch's way points (the_world.event.Patrol way): buildings, null none.
pub const PatrolWay = [patrol_way]?BuildingId;

/// The index of a watch's next way point (the_world.event.Patrol step): 0 .. patrol_way, past the last one at
/// patrol_way.
pub const PatrolStep = struct {
    index: u8,

    pub fn fromInt(v: i32) ?PatrolStep {
        if (v < 0 or v > patrol_way) return null;
        return .{ .index = @intCast(v) };
    }
};

/// The parts of a watch that a patrol step sets (pcmd_PatrolStep's set, the HE_PATROL_SET_* bits).
pub const PatrolSet = packed struct(u6) {
    stage: bool = false,
    end: bool = false,
    step: bool = false,
    round: bool = false,
    way: bool = false,
    release: bool = false,

    comptime {
        const bits = .{
            .{ "stage", c.HE_PATROL_SET_STAGE }, .{ "end", c.HE_PATROL_SET_END },
            .{ "step", c.HE_PATROL_SET_STEP },   .{ "round", c.HE_PATROL_SET_ROUND },
            .{ "way", c.HE_PATROL_SET_WAY },     .{ "release", c.HE_PATROL_SET_RELEASE },
        };
        for (bits) |b| std.debug.assert(1 << @bitOffsetOf(PatrolSet, b[0]) == b[1]);
    }
};

/// An event record (he_Evts; HEEVENT), with the fields of a watch, the patrol event HE_STREIFE.
/// The jobs the player's windows put a building's workers on (HEEVENT.kind): lc.c ai_ProductionWindow, the mining and
/// deposit windows, the thieves' guild's attack and pickpocket windows (lc.c, crimewin.c).
pub const WindowJob = enum(u8) {
    production = c.HE_PRODUKTION,
    mining = c.HE_ABBAU,
    deposits = c.HE_VORKOMMEN_SUCHEN,
    new_deposits = c.HE_NEUE_VORKOMMEN_SUCHEN,
    attack = c.HE_ANGRIFF,

    /// whether it waits for its first workers before it works (Event.startWork): all but the attack, which its
    /// message makes with its crew
    pub fn waitsForWorkers(k: WindowJob) bool {
        return k != .attack;
    }
};

/// The kinds of event that ask a human a question (include/he.h HE_QUESTION_ASKING): shared kinds
/// (src/zig/aishared.zig shared_kinds) whose window the player answers by the command event_answer.
pub const Question = enum(u8) {
    feast_invitation = c.HE_FEST_MSG,
    protection = c.HE_SCHUTZGELD_MSG,
    ransom_demand = c.HE_LOESEGELD,
    denunciation = c.HE_ANSCHWAERZEN_MSG,
    duel_challenge = c.HE_BELEIDIGUNG_MSG,
    master_exam = c.HE_MEISTER_PRUEFUNG_MSG,
    donation = c.HE_EVT_SPENDE,
    investment = c.HE_EVT_BETEILIGUNG_MSG,
    exam_offer = c.HE_MEISTER_PRUEFUNG_FRAGE,
    office_award = c.HE_REICHSAMT_VERGABE,
    plunder_offer = c.HE_PAKT_ANGEBOT,
    grave_lease = c.HE_GRABPACHT,
    building_offer = c.HE_GEB_KAUFANGEBOT,
    bribe = c.HE_KERKER_MEISTER_BESTECHEN,
    exam_passed = c.HE_MEISTER_BESTANDEN,
    title = c.HE_TITEL_VERGABE,
    skill_level = c.HE_AMT_VERGABE,

    comptime {
        // an answer moves a record that every machine runs alike only where its kind is shared
        for (std.enums.values(Question)) |q| {
            if (!aishared.kindShared(@backingInt(q)))
                @compileError("a question kind not in shared_kinds: " ++ @tagName(q));
        }
    }
};

/// A question's answer, its window's button (include/he.h HE_ANSWER_*).
pub const Answer = enum(i32) {
    yes = c.HE_ANSWER_YES,
    no = c.HE_ANSWER_NO,
    dismiss = c.HE_ANSWER_DISMISS,

    comptime {
        std.debug.assert(@typeInfo(Answer).@"enum".field_names.len == c.HE_ANSWERS);
    }
};

/// the stage in which a question waits for its answer
pub const question_asking: i32 = c.HE_QUESTION_ASKING;
/// an answered question's stage, plus the answer
pub const question_answered: i32 = c.HE_QUESTION_ANSWERED;

/// One of a courtship round's gifts (the_world.event.Courtship picks / prices), the courtship window's buttons.
pub const PairGift = struct {
    index: u8,

    pub const count = @typeInfo(@FieldType(the_world.event.Courtship, "picks")).array.len;

    pub fn fromInt(v: i32) ?PairGift {
        if (v < 0 or v >= count) return null;
        return .{ .index = @intCast(v) };
    }
};

/// A courtship's stage of its rounds, in which a gift is paid; a gift's rounds and their scale (include/he.h
/// HE_COURTSHIP_*).
pub const courtship_rounds: i32 = c.HE_COURTSHIP_ROUNDS;
pub const courtship_gift_scale: f32 = c.HE_COURTSHIP_GIFT_SCALE;
pub const courtship_gift_rounds: i8 = c.HE_COURTSHIP_GIFT_ROUNDS;
pub const courtship_gift_minutes: u8 = c.HE_COURTSHIP_GIFT_MINUTES;
/// the action points an affair against a lover costs
pub const lover_affair_cost: i32 = c.HE_LOVER_AFFAIR_COST;

/// The stages of the lover event (include/he.h HE_LOVER_*).
pub const LoverStage = enum(i32) {
    running = c.HE_LOVER_RUNNING,
    ending = c.HE_LOVER_ENDING,
    starting = c.HE_LOVER_STARTING,
    affair = c.HE_LOVER_AFFAIR,
};

pub const Event = struct {
    raw: *the_world.Event,

    /// null: no question
    pub fn question(e: Event) ?Question {
        return std.enums.fromInt(Question, e.raw.kind);
    }

    /// The question answered: its stage HE_QUESTION_ANSWERED + the answer, due at `now`, so that its run in the
    /// events' region acts on it.
    pub fn answer(e: Event, a: Answer, now: Time) void {
        e.raw.stage = question_answered + @backingInt(a);
        e.setEnd(now);
    }

    pub fn id(e: Event) EventId {
        return @fromBackingInt(e.raw.id);
    }

    /// the netId of the character it is for
    pub fn character(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.char_net_id)));
    }

    pub fn isWatch(e: Event) bool {
        return e.raw.kind == c.HE_STREIFE;
    }

    pub fn stage(e: Event) i32 {
        return e.raw.stage;
    }

    pub fn setStage(e: Event, v: PatrolStage) void {
        e.raw.stage = @backingInt(v);
    }

    pub fn end(e: Event) Time {
        return .of(e.raw.end);
    }

    pub fn setEnd(e: Event, t: Time) void {
        e.raw.end = .{ .year = t.year, .hour = t.hour, .min = t.min, .sec = t.sec };
    }

    /// the attack the watch is bound to; null: free
    pub fn patrolWait(e: Event) ?EventId {
        const v = e.raw.kind_data.patrol.wait;
        return if (v == free_watch) null else @fromBackingInt(v);
    }

    pub fn setPatrolWait(e: Event, attack: ?EventId) void {
        e.raw.kind_data.patrol.wait = if (attack) |a| @backingInt(a) else free_watch;
    }

    /// the wait of a watch no attack is bound to
    pub const free_watch: i32 = c.HE_WATCH_FREE;

    /// the netIds of its guards, -1 none
    pub fn patrolGuards(e: Event) [patrol_guards]i32 {
        return e.raw.kind_data.patrol.guards;
    }

    pub fn hasGuard(e: Event) bool {
        return std.mem.indexOfNone(i32, &e.patrolGuards(), &.{no_guard}) != null;
    }

    pub fn dropGuards(e: Event, places: PatrolGuards) void {
        const g = &e.raw.kind_data.patrol.guards;
        var it = places.iterator(.{});
        while (it.next()) |i| g[i] = no_guard;
    }

    /// a guard place without a guard
    pub const no_guard: i32 = -1;

    pub fn patrolStep(e: Event) i32 {
        return e.raw.kind_data.patrol.step;
    }

    pub fn setPatrolStep(e: Event, v: PatrolStep) void {
        e.raw.kind_data.patrol.step = v.index;
    }

    pub fn patrolRound(e: Event) u8 {
        return e.raw.kind_data.patrol.round;
    }

    pub fn setPatrolRound(e: Event, v: u8) void {
        e.raw.kind_data.patrol.round = v;
    }

    pub fn patrolWay(e: Event) PatrolWay {
        var out: PatrolWay = undefined;
        for (&out, e.raw.kind_data.patrol.way) |*o, v| o.* = if (v == no_building) null else @fromBackingInt(v);
        return out;
    }

    pub fn setPatrolWay(e: Event, way: PatrolWay) void {
        for (&e.raw.kind_data.patrol.way, way) |*o, v| o.* = if (v) |b| @backingInt(b) else no_building;
    }

    /// the building it belongs to (HEEVENT.from)
    pub fn from(e: Event) BuildingId {
        return @fromBackingInt(e.raw.from_id);
    }

    /// null: no job a window gives
    pub fn windowJob(e: Event) ?WindowJob {
        return std.enums.fromInt(WindowJob, e.raw.kind);
    }

    /// A job waiting for its first workers starts work (he_b.c he_RunProduktion's stage 1, which ends a job without
    /// workers); its stage before.
    pub fn startWork(e: Event) i32 {
        const before = e.raw.stage;
        if (before == c.HE_JOB_WAITING) e.raw.stage = c.HE_JOB_WORKING;
        return before;
    }

    /// a way point without a building
    pub const no_building: i32 = -1;

    /// whether a worker hire asks for the row (HEEVENT.workerHire.requests)
    pub fn hireAsked(e: Event, r: HireRow) bool {
        return e.raw.kind_data.worker_hire.requests[r.index] != 0;
    }

    /// A worker hire asks for the row too, as the personnel book's click asked a running hire (he_c.c
    /// he_RunHireWorker hires the asked rows one by one).
    pub fn askHire(e: Event, r: HireRow) void {
        e.raw.kind_data.worker_hire.requests[r.index] = 1;
    }

    /// a slot order's (World.slotOrder): the slots of the row it has yet to add
    pub fn slotsOrdered(e: Event, row: SlotRow) i32 {
        return switch (row) {
            .first => e.raw.kind_data.slot_order.first,
            .second => e.raw.kind_data.slot_order.second,
        };
    }

    /// A slot order adds one slot of the row more, as the store window's click added to the running order (he_c.c
    /// he_RunSlotOrder adds one a round, the first row's before the second's).
    pub fn orderSlot(e: Event, row: SlotRow) void {
        switch (row) {
            .first => e.raw.kind_data.slot_order.first +%= 1,
            .second => e.raw.kind_data.slot_order.second +%= 1,
        }
    }

    pub fn isCourtship(e: Event) bool {
        return e.raw.kind == c.HE_WERBUNG;
    }

    pub fn isLover(e: Event) bool {
        return e.raw.kind == c.HE_GELIEBTE;
    }

    pub fn suitor(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.kind_data.courtship.suitor)));
    }

    pub fn courted(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.kind_data.courtship.courted)));
    }

    /// the character who keeps a lover and pays her
    pub fn loverKeeper(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.kind_data.lover.keeper)));
    }

    /// a courtship's rounds held and the rounds it takes
    pub fn pairRound(e: Event) i8 {
        return e.raw.kind_data.courtship.round;
    }

    pub fn pairRounds(e: Event) i8 {
        return e.raw.kind_data.courtship.rounds;
    }

    pub fn setPairRound(e: Event, v: i8) void {
        e.raw.kind_data.courtship.round = v;
    }

    /// whether a courtship's round drew its gifts and waits for one
    pub fn pairDrawn(e: Event) bool {
        return e.raw.kind_data.courtship.drawn != 0;
    }

    pub fn setPairDrawn(e: Event, v: bool) void {
        e.raw.kind_data.courtship.drawn = @intFromBool(v);
    }

    pub fn pairPick(e: Event, g: PairGift) u8 {
        return e.raw.kind_data.courtship.picks[g.index];
    }

    pub fn pairPrice(e: Event, g: PairGift) i32 {
        return e.raw.kind_data.courtship.prices[g.index];
    }

    /// the year of a lover's last affair, -1 none
    pub fn loverAffairYear(e: Event) i32 {
        return e.raw.kind_data.lover.affair_year;
    }

    pub fn setLoverAffairYear(e: Event, year: i32) void {
        e.raw.kind_data.lover.affair_year = year;
    }

    pub fn setLoverStage(e: Event, v: LoverStage) void {
        e.raw.stage = @backingInt(v);
    }

    pub fn isEnded(e: Event) bool {
        return e.raw.stage == c.HE_STAGE_ENDED;
    }

    /// The event ended and due now, as he.c he_EndEventNow ends one: its run in the events' region then ends it.
    pub fn endNow(e: Event, now: Time) void {
        e.raw.stage = c.HE_STAGE_ENDED;
        e.setEnd(now);
    }

    /// the netId of a ransom's kidnapped character
    pub fn ransomVictim(e: Event) NetId {
        return @fromBackingInt(@as(u32, @bitCast(e.raw.kind_data.ransom.victim)));
    }
};

pub const EventRef = the_world.Ref(the_world.Event);

test "Time.later: seconds into minutes, minutes into hours, hours into the next day, as gm_AddTime" {
    const t: Time = .{ .year = 3, .hour = 23, .min = 55, .sec = 30 };
    try std.testing.expectEqual(Time{ .year = 3, .hour = 23, .min = 57, .sec = 30 }, t.later(2, 0));
    try std.testing.expectEqual(Time{ .year = 3, .hour = 23, .min = 56, .sec = 0 }, t.later(0, 30));
    try std.testing.expectEqual(Time{ .year = 4, .hour = 0, .min = 3, .sec = 30 }, t.later(c.HE_WATCH_BIND_MINUTES, 0));
    try std.testing.expectEqual(Time{ .year = 4, .hour = 0, .min = 0, .sec = 29 }, t.later(4, 59));
    var buf: [16]u8 = undefined;
    const t2: Time = .{ .year = 3, .hour = 23, .min = 5, .sec = 9 };
    try std.testing.expectEqualStrings("23:05:09", try std.fmt.bufPrint(&buf, "{f}", .{t2}));
}

test "event: the first used record with the id; now: the clock" {
    var t: TestWorld = .{};
    const free = t.addAttack(0, 7, 623);
    free.raw.kind = 0; // free: skipped even with the id
    const a = t.addAttack(1, 5, 623);
    const watch = t.addWatch(2, 7, 624, .{ 1, -1, -1, -1 });
    t.setClock(.{ .year = 1, .hour = 6, .min = 12, .sec = 0 });
    const w = t.world();
    try std.testing.expectEqual(watch.raw, w.event(@fromBackingInt(7)).?.raw);
    try std.testing.expectEqual(a.raw, w.event(@fromBackingInt(5)).?.raw);
    try std.testing.expectEqual(null, w.event(@fromBackingInt(9)));
    try std.testing.expectEqual(Time{ .year = 1, .hour = 6, .min = 12, .sec = 0 }, w.now());
    try std.testing.expectEqual(null, (World{
        .buildings = &.{},
        .building_objects = &.{},
        .chars = &.{},
    }).event(@fromBackingInt(5)));
    try std.testing.expect(watch.isWatch());
    try std.testing.expect(!a.isWatch());
    try std.testing.expectEqual(@as(NetId, @fromBackingInt(624)), watch.character());
}

test "event handle: a watch's binding, guards, stage, end, step, round and way" {
    var t: TestWorld = .{};
    const e = t.addWatch(0, 7, 624, .{ 1, -1, 3, -1 });
    try std.testing.expectEqual(null, e.patrolWait());
    e.setPatrolWait(@fromBackingInt(12));
    try std.testing.expectEqual(@as(?EventId, @fromBackingInt(12)), e.patrolWait());
    e.setPatrolWait(null);
    try std.testing.expectEqual(@as(i32, c.HE_WATCH_FREE), e.raw.kind_data.patrol.wait);
    try std.testing.expect(e.hasGuard());
    var places: PatrolGuards = .empty;
    places.set(0);
    e.dropGuards(places);
    try std.testing.expectEqual([patrol_guards]i32{ -1, -1, 3, -1 }, e.patrolGuards());
    places.set(2);
    e.dropGuards(places);
    try std.testing.expect(!e.hasGuard());
    e.setStage(.ended);
    try std.testing.expectEqual(@as(i32, c.HE_STAGE_ENDED), e.stage());
    e.setEnd(.{ .year = 2, .hour = 7, .min = 1, .sec = 2 });
    try std.testing.expectEqual(Time{ .year = 2, .hour = 7, .min = 1, .sec = 2 }, e.end());
    e.setPatrolStep(PatrolStep.fromInt(patrol_way).?);
    try std.testing.expectEqual(@as(i32, patrol_way), e.patrolStep());
    e.setPatrolRound(std.math.maxInt(u8));
    try std.testing.expectEqual(@as(u8, std.math.maxInt(u8)), e.patrolRound());
    const way: PatrolWay = .{ @fromBackingInt(420), null, @fromBackingInt(428), null };
    e.setPatrolWay(way);
    try std.testing.expectEqual(way, e.patrolWay());
    try std.testing.expectEqual(@as(i32, -1), e.raw.kind_data.patrol.way[1]);
}

test "event handle: a question's kind and its answer" {
    var t: TestWorld = .{};
    const q = t.addQuestion(0, 7, .protection, 624);
    const watch = t.addWatch(1, 8, 624, .{ 1, -1, -1, -1 });
    try std.testing.expectEqual(@as(?Question, .protection), q.question());
    try std.testing.expectEqual(null, watch.question());
    const now: Time = .{ .year = 1, .hour = 9, .min = 30, .sec = 0 };
    q.answer(.no, now);
    try std.testing.expectEqual(@as(i32, c.HE_QUESTION_ANSWERED + c.HE_ANSWER_NO), q.stage());
    try std.testing.expectEqual(now, q.end());
}

test "PatrolStep: only 0 .. the way's length" {
    for ([_]i32{ -1, patrol_way + 1, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try std.testing.expectEqual(@as(?PatrolStep, null), PatrolStep.fromInt(v));
    }
    for (0..patrol_way + 1) |v| {
        try std.testing.expectEqual(@as(u8, @intCast(v)), PatrolStep.fromInt(@intCast(v)).?.index);
    }
}
