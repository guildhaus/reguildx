//! A small World of the tests' own, its records set up by value, and the title groups and jobs the tests give them.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");
const BuildingProto = the_world.proto.BuildingProto;
const ObjectProto = the_world.proto.ObjectProto;

const Building = @import("building.zig").Building;
const BuildingRef = @import("building.zig").BuildingRef;
const CartEscort = @import("building.zig").CartEscort;
const CharId = @import("values.zig").CharId;
const Crest = @import("values.zig").Crest;
const Event = @import("event.zig").Event;
const EventId = @import("event.zig").EventId;
const EventRef = @import("event.zig").EventRef;
const HistoryCommand = @import("values.zig").HistoryCommand;
const Master = @import("building.zig").Master;
const Mission = @import("mission.zig").Mission;
const MoneyHolder = @import("object.zig").MoneyHolder;
const NetId = @import("values.zig").NetId;
const NoticeLog = @import("notice.zig").NoticeLog;
const Object = @import("object.zig").Object;
const Office = @import("player.zig").Office;
const OfficeKind = @import("player.zig").OfficeKind;
const PairGift = @import("event.zig").PairGift;
const Person = @import("player.zig").Person;
const Player = @import("player.zig").Player;
const ProductionSetting = @import("building.zig").ProductionSetting;
const Question = @import("event.zig").Question;
const Time = @import("event.zig").Time;
const WindowJob = @import("event.zig").WindowJob;
const World = @import("seam.zig").World;
const appendTo = @import("object.zig").appendTo;
const building_types = @import("values.zig").building_types;
const cField = @import("c_fields.zig").cField;
const newEvent = @import("c_fields.zig").newEvent;
const no_relative = @import("player.zig").no_relative;
const objectOf = @import("object.zig").objectOf;
const object_types = @import("values.zig").object_types;
const patrol_guards = @import("event.zig").patrol_guards;
const question_asking = @import("event.zig").question_asking;
const setting_slots = @import("building.zig").setting_slots;
const stored_name_len = @import("building.zig").stored_name_len;

/// A small World of its own for tests (apply.zig's): records set up by value, no C types outside this file.
pub const TestWorld = struct {
    buildings: [4]the_world.Building = @splat(.{}),
    building_objects: [4]?*c.AIOBJ = @splat(null),
    chars: [4]the_world.Character = @splat(.{ .id = @backingInt(CharId.none) }),
    char_objects: [4]?*c.AIOBJ = @splat(null),
    building_types: [building_types]BuildingProto = @splat(std.mem.zeroes(BuildingProto)),
    objects: [8]the_world.Object = @splat(.{}),
    object_links: [8]c.AIOBJLINKS = @splat(.{}),
    object_types: [object_types]ObjectProto = @splat(std.mem.zeroes(ObjectProto)),
    player_records: [c.AI_PLAYER_RECORDS]the_world.PlayerRecord = @splat(std.mem.zeroes(the_world.PlayerRecord)),
    title_groups: [c.GM_TITLES]u8 = @splat(0),
    building_jobs: [c.GM_BUILDING_CLASSES]u8 = @splat(0),
    next_object_id: i32 = first_object_id,
    objects_in_use: c_int = 0,
    town_char: ?CharId = null,
    notices: NoticeLog = .{},
    events: [4]the_world.Event = @splat(std.mem.zeroes(the_world.Event)),
    clock: the_world.Clock = .{ .year = 0, .hour = 0, .min = 0, .sec = 0 },
    test_setups: bool = false,
    tutorial: bool = false,
    offices: [4]the_world.Office = @splat(.{
        .number = 0,
        .holder = Office.no_owner,
        .kind = 0,
        .applicant_count = 0,
        .state = .none,
        .challenger = Office.no_owner,
    }),
    settings: [2]the_world.setting.ProductionSetting = @splat(std.mem.zeroes(the_world.setting.ProductionSetting)),
    spare_setting: ?*the_world.setting.ProductionSetting = null,
    history_run: ?HistoryCommand = null,
    missions: [4]the_world.mission.Mission = @splat(std.mem.zeroes(the_world.mission.Mission)),
    mission_types: [c.AI_MISSION_TYPES]c.G13TYPE = @splat(std.mem.zeroes(c.G13TYPE)),
    mission_mode: i8 = c.AI_MISSION_MODE_NONE,
    mission_partner: c_int = c.AI_MISSION_PARTNER_NONE,
    generator: the_world.simrng.Generator = .{},
    game_over: c_int = 0,
    escape: ?World.HostageEscape = null,

    /// the currency of the test worlds, a money good of the city files
    pub const currency = c.ob_TALER;
    /// any rate above 1, so that a test sees the conversion
    pub const currency_rate = 3;
    /// any: the id the first money object made gets
    pub const first_object_id = 5000;

    /// A World of the records, ob_TALER its currency and of the goods kind money.
    pub fn world(t: *TestWorld) World {
        t.object_types[currency].type = c.AI_GOODS_MONEY;
        return .{
            .buildings = &t.buildings,
            .building_objects = &t.building_objects,
            .chars = &t.chars,
            .char_objects = &t.char_objects,
            .building_types = &t.building_types,
            .objects = &t.objects,
            .object_links = &t.object_links,
            .object_types = &t.object_types,
            .player_records = &t.player_records,
            .title_groups = &t.title_groups,
            .building_jobs = &t.building_jobs,
            .currency = currency,
            .currency_rate = currency_rate,
            .object_counters = .{ .next_id = &t.next_object_id, .in_use = &t.objects_in_use },
            .town_char = t.town_char,
            .notice_log = &t.notices,
            .events = &t.events,
            .clock = &t.clock,
            .test_setups = t.test_setups,
            .tutorial = t.tutorial,
            .offices = &t.offices,
            .settings = &t.settings,
            .spare_setting = t.spare_setting,
            .history_log = &t.history_run,
            .missions = &t.missions,
            .mission_types = &t.mission_types,
            .mission_mode = &t.mission_mode,
            .mission_partner = &t.mission_partner,
            .generator = &t.generator,
            .game_over = &t.game_over,
            .escape_log = &t.escape,
        };
    }

    /// Record i of the mission types as the type of the kind.
    pub fn addMissionType(t: *TestWorld, i: usize, @"type": i32, kind: i32) void {
        t.mission_types[i] = std.mem.zeroes(c.G13TYPE);
        t.mission_types[i].type = @"type";
        t.mission_types[i].kind = kind;
    }

    /// Record i of the missions as the running mission of the type of owner (a netId).
    pub fn addMission(t: *TestWorld, i: usize, owner: u32, @"type": i32) Mission {
        t.missions[i] = std.mem.zeroes(the_world.mission.Mission);
        t.missions[i].type = @"type";
        t.missions[i].owner = @bitCast(owner);
        return .{ .raw = &t.missions[i] };
    }

    /// the mission mode, AI_MISSION_MODE_NONE or a kind
    pub fn setMissionMode(t: *TestWorld, mode: i8) void {
        t.mission_mode = mode;
    }

    /// the mission partner, a netId or AI_MISSION_PARTNER_NONE
    pub fn setMissionPartner(t: *TestWorld, net_id: c_int) void {
        t.mission_partner = net_id;
    }

    /// What the missions' commands change: equal before and after shows that nothing wrote any of it.
    pub const MissionState = struct {
        records: [4]the_world.mission.Mission,
        mode: i8,
        partner: c_int,
        draws: u32,
        ended: c_int,
    };

    pub fn missionState(t: *const TestWorld) MissionState {
        return .{
            .records = t.missions,
            .mode = t.mission_mode,
            .partner = t.mission_partner,
            .draws = t.generator.draws,
            .ended = t.game_over,
        };
    }

    /// the draws from the simulation's generator so far
    pub fn draws(t: *const TestWorld) u32 {
        return t.generator.draws;
    }

    /// record i of the missions
    pub fn missionAt(t: *TestWorld, i: usize) Mission {
        return .{ .raw = &t.missions[i] };
    }

    /// the setups on, as TESTSETUP turns them on in a game
    pub fn allowTestSetups(t: *TestWorld) void {
        t.test_setups = true;
    }

    /// the history command World.runHistory ran last; null: none
    pub fn historyRun(t: *const TestWorld) ?HistoryCommand {
        return t.history_run;
    }

    /// Record i as an office of the kind without an owner, open for applications (amt_InitTable).
    pub fn addOffice(t: *TestWorld, i: usize, index: u8, kind: OfficeKind) Office {
        t.offices[i] = .{
            .number = index,
            .holder = Office.no_owner,
            .kind = kind.kind,
            .applicant_count = 0,
            .state = .open,
            .challenger = Office.no_owner,
        };
        return .{ .raw = &t.offices[i] };
    }

    pub fn setOfficeOwner(_: *TestWorld, o: Office, p: Player) void {
        o.raw.holder = @bitCast(p.raw.net_id);
        o.raw.state = .held;
    }

    /// All office records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn officesBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "offices"))]u8 {
        return std.mem.toBytes(t.offices);
    }

    /// Record i as a living citizen of the sex without a spouse, as a courtship's candidate; its CharId i.
    pub fn addPerson(t: *TestWorld, i: u16, net_id: u32, sex: u8) Person {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_CITIZEN, .net_id = net_id, .life_state = alive, .sex = sex };
        t.chars[i].relatives[0] = no_relative;
        return .{ .raw = &t.chars[i] };
    }

    /// any lifeState above 0
    const alive = 100;

    pub fn setSpouse(_: *TestWorld, q: Person, spouse: ?NetId) void {
        q.raw.relatives[0] = if (spouse) |s| @bitCast(@backingInt(s)) else no_relative;
    }

    pub fn setSex(_: *TestWorld, q: Person, sex: u8) void {
        q.raw.sex = sex;
    }

    pub fn kill(_: *TestWorld, q: Person) void {
        q.raw.kind = c.AICHAR_DEAD;
    }

    pub fn setFamily(_: *TestWorld, q: Person, v: u16) void {
        q.raw.family_id = v;
    }

    pub const disease2 = c.AI_AILMENT_DISEASE2;

    pub fn setAilments(_: *TestWorld, p: Player, v: u32) void {
        p.raw.ailments = v;
    }

    pub fn setClock(t: *TestWorld, v: Time) void {
        t.clock = .{ .year = v.year, .hour = v.hour, .min = v.min, .sec = v.sec };
    }

    /// Record i as a free watch (the patrol event HE_STREIFE) for the character for_net_id, with the guards (netIds,
    /// -1 none), at its first stage, its step and round 0.
    pub fn addWatch(t: *TestWorld, i: usize, id: i32, for_net_id: u32, guards: [patrol_guards]i32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_STREIFE,
            .id = id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
            .stage = c.HE_PATROL_TARGET,
        });
        const e: Event = .{ .raw = &t.events[i] };
        e.setPatrolWait(null);
        e.raw.kind_data.patrol.guards = guards;
        e.setPatrolWay(@splat(null));
        return e;
    }

    /// Record i as the feast of the building (HE_FEST), planned or running.
    pub fn addFeast(t: *TestWorld, i: usize, id: i32, b: Building) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_FEST, .id = id, .from_id = b.raw.id });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the question of the kind to the character for_net_id, waiting for the answer.
    pub fn addQuestion(t: *TestWorld, i: usize, id: i32, kind: Question, for_net_id: u32) Event {
        t.events[i] = newEvent(.{
            .kind = @backingInt(kind),
            .id = id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
            .stage = question_asking,
        });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the insult (HE_BELEIDIGUNG) of b by a (netIds) at the stage, and with challenge, record i + 1 as
    /// its duel challenge (HE_BELEIDIGUNG_MSG) asking b.
    pub fn addInsult(t: *TestWorld, i: usize, id: i32, a: u32, b: u32, stage: i32, challenge: bool) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_BELEIDIGUNG,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = stage,
        });
        t.events[i].kind_data.insult.insulter = @bitCast(a);
        t.events[i].kind_data.insult.insulted = @bitCast(b);
        if (challenge) {
            const kind = c.HE_BELEIDIGUNG_MSG;
            t.events[i + 1] = newEvent(.{
                .kind = kind,
                .id = id + 1,
                .char_net_id = @as(i32, @bitCast(b)),
                .stage = question_asking,
            });
            t.events[i + 1].kind_data.duel_challenge.insult = id;
        }
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the courtship (HE_WERBUNG) of a by b (netIds) in its rounds, held of rounds, a round's gifts drawn
    /// with the picks and prices.
    pub fn addCourtship(
        t: *TestWorld,
        i: usize,
        id: i32,
        a: u32,
        b: u32,
        held: i8,
        rounds: i8,
        picks: [PairGift.count]u8,
        prices: [PairGift.count]i32,
    ) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_WERBUNG,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = c.HE_COURTSHIP_ROUNDS,
        });
        const r = &t.events[i];
        r.kind_data.courtship.suitor = @bitCast(a);
        r.kind_data.courtship.courted = @bitCast(b);
        r.kind_data.courtship.round = held;
        r.kind_data.courtship.rounds = rounds;
        r.kind_data.courtship.drawn = 1;
        r.kind_data.courtship.picks = picks;
        r.kind_data.courtship.prices = prices;
        return .{ .raw = r };
    }

    /// Record i as the lover b (netId) that a keeps, running, without an affair yet.
    pub fn addLover(t: *TestWorld, i: usize, id: i32, a: u32, b: u32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_GELIEBTE,
            .id = id,
            .char_net_id = @as(i32, @bitCast(a)),
            .stage = c.HE_LOVER_RUNNING,
        });
        t.events[i].kind_data.lover.keeper = @bitCast(a);
        t.events[i].kind_data.lover.lover = @bitCast(b);
        t.events[i].kind_data.lover.affair_year = -1;
        return .{ .raw = &t.events[i] };
    }

    pub fn setLevel(_: *TestWorld, q: Person, v: u8) void {
        q.raw.title_level = v;
    }

    /// Record i as an event of another kind, a burglary (HE_EINBRUCH).
    pub fn addAttack(t: *TestWorld, i: usize, id: i32, for_net_id: u32) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_EINBRUCH, .id = id, .char_net_id = @as(i32, @bitCast(for_net_id)) });
        return .{ .raw = &t.events[i] };
    }

    /// HEEVENT.stage of a window's job before and after its first workers (Event.startWork)
    pub const job_waiting: i32 = c.HE_JOB_WAITING;
    pub const job_working: i32 = c.HE_JOB_WORKING;

    /// Record i as the building's job of the kind, waiting for its first workers.
    pub fn addJob(t: *TestWorld, i: usize, id: i32, kind: WindowJob, b: Building) Event {
        t.events[i] = newEvent(.{
            .kind = @backingInt(kind),
            .id = id,
            .from_id = b.raw.id,
            .stage = c.HE_JOB_WAITING,
        });
        return .{ .raw = &t.events[i] };
    }

    /// Record i as a worker of the building without a job; its CharId i.
    pub fn addWorker(t: *TestWorld, i: u16, net_id: u32, b: Building) Person {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_WORKER, .net_id = net_id, .life_state = alive };
        t.chars[i].workplace = BuildingRef.of(&t.buildings, b.raw);
        return .{ .raw = &t.chars[i] };
    }

    /// Record i as the building's worker hire, which asks for no row yet.
    pub fn addWorkerHire(t: *TestWorld, i: usize, id: i32, b: Building, for_net_id: u32) Event {
        t.events[i] = newEvent(.{
            .kind = c.HE_ARBEITER_EINSTELLEN,
            .id = id,
            .from_id = b.raw.id,
            .char_net_id = @as(i32, @bitCast(for_net_id)),
        });
        return .{ .raw = &t.events[i] };
    }

    /// Every event record used, by an attack for the player: a full table.
    pub fn fillEvents(t: *TestWorld, for_net_id: u32) void {
        for (0..t.events.len) |i| _ = t.addAttack(i, @intCast(first_filled_event + i), for_net_id);
    }

    /// any: the id of fillEvents' first record
    const first_filled_event = 50;

    pub fn setApprenticeKind(t: *TestWorld, b: Building, title: u8) void {
        t.building_types[b.raw.type].apprentice_kind = title;
    }

    pub const mercenary_title: u8 = c.AI_STAFF_MERCENARY;
    pub const hire_main_object: i32 = c.HE_HIRE_MAIN_OBJECT;

    /// What a worker hire was made with: the staff kind, the target's objId and the player's netId.
    pub const HireFields = struct { title: u8, target: i32, for_net_id: u32 };

    pub fn hireFields(_: *TestWorld, e: Event) HireFields {
        return .{
            .title = e.raw.kind_data.worker_hire.title,
            .target = e.raw.kind_data.worker_hire.target,
            .for_net_id = @bitCast(e.raw.char_net_id),
        };
    }

    /// q's job; null: none
    pub fn jobOf(t: *TestWorld, q: Person) ?EventId {
        const e = EventRef.get(q.raw.job, &t.events) orelse return null;
        return @fromBackingInt(e.id);
    }

    /// All event records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn eventsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "events"))]u8 {
        return std.mem.toBytes(t.events);
    }

    /// Record i as the town's character (World.town), its CharId i, of the kind f3init.c init_InitTown makes it.
    pub fn addTown(t: *TestWorld, i: u16, net_id: u32) CharId {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_GAMBLER, .net_id = net_id };
        t.town_char = @fromBackingInt(i);
        return t.town_char.?;
    }

    /// Record i as addBuilding's, of the type gb_MINE, the lease's values earnings and day_sum.
    pub fn addMine(t: *TestWorld, i: usize, id: i32, owner: ?CharId, earnings: i32, day_sum: i32) Building {
        const b = t.addBuilding(i, id, owner, 100, 2);
        b.raw.type = c.gb_MINE;
        t.building_types[c.gb_MINE].kind = c.gt_MINE;
        (&b.raw.data.income.earnings).* = earnings;
        (&b.raw.data.income.day_sum).* = day_sum;
        return b;
    }

    /// Record i as a currency object of the count at the end of the holder's list, counted in use; its objId from
    /// first_object_id down, apart from those World.moveMoney makes.
    pub fn addMoney(t: *TestWorld, i: usize, h: MoneyHolder, count: i32) Object {
        const r = &t.objects[i];
        r.* = .{ .proto = currency, .obj_id = first_object_id - 1 - @as(i32, @intCast(i)), .count = count };
        r.held_by = h.id();
        r.belongs_to = h.holderId();
        appendTo(t.world(), h.list(t.world()), r);
        t.objects_in_use += 1;
        return .{ .raw = r };
    }

    pub fn nextObjectId(t: *const TestWorld) i32 {
        return t.next_object_id;
    }

    /// The holder's objects in list order, as their objIds, up to out's length.
    pub fn listIds(t: *TestWorld, h: MoneyHolder, out: []i32) []i32 {
        var n: usize = 0;
        var at = objectOf(h.list(t.world()).*);
        while (at) |o| : (at = objectOf(t.world().links(o).next)) {
            if (n == out.len) break;
            out[n] = o.obj_id;
            n += 1;
        }
        return out[0..n];
    }

    /// All object records and the object counters as bytes: equal before and after shows that nothing wrote any.
    pub fn objectsAndCountersBytes(t: *const TestWorld) [objects_and_counters_size]u8 {
        return std.mem.toBytes(t.objects) ++ std.mem.toBytes(t.object_links) ++ std.mem.toBytes(t.next_object_id) ++
            std.mem.toBytes(t.objects_in_use);
    }

    const objects_and_counters_size = @sizeOf(@FieldType(TestWorld, "objects")) +
        @sizeOf(@FieldType(TestWorld, "object_links")) + 2 * @sizeOf(c_int);

    /// Record i as a used building of the type gb_HAUS, owner its master too, without a name.
    pub fn addBuilding(t: *TestWorld, i: usize, id: i32, owner: ?CharId, wage: i32, treatment: i32) Building {
        const o = if (owner) |v| @backingInt(v) else @backingInt(CharId.none);
        t.buildings[i] = .{
            .type = c.gb_HAUS,
            .id = id,
            .master_id = o,
            .owner = o,
            .wage_rate = wage,
            .treatment = treatment,
        };
        return .{ .raw = &t.buildings[i] };
    }

    pub fn addBank(t: *TestWorld, i: usize, id: i32, owner: ?CharId, messenger_fee: i32, exchange_fee: i32) Building {
        const b = t.addBuilding(i, id, owner, 100, 2);
        b.raw.type = c.gb_GELDLEIHE;
        t.building_types[c.gb_GELDLEIHE].kind = c.gt_GELDLEIHE;
        (&b.raw.data.bank.messenger_fee).* = messenger_fee;
        (&b.raw.data.bank.exchange_fee).* = exchange_fee;
        return b;
    }

    pub fn setOwner(_: *TestWorld, b: Building, owner: ?CharId) void {
        b.raw.owner = if (owner) |v| @backingInt(v) else @backingInt(CharId.none);
    }

    pub fn setMaster(_: *TestWorld, b: Building, master: ?CharId) void {
        b.raw.master_id = if (master) |v| @backingInt(v) else @backingInt(CharId.none);
    }

    /// Any bytes, as a save game may hold them.
    pub fn setStoredName(_: *TestWorld, b: Building, bytes: [stored_name_len]u8) void {
        b.nameBytes().* = bytes;
    }

    /// Record i as a human player (its CharId is i).
    pub fn addPlayer(t: *TestWorld, i: u16, net_id: u32) Player {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_HUMAN, .net_id = net_id };
        return .{ .raw = &t.chars[i] };
    }

    pub fn setHome(t: *TestWorld, p: Player, b: Building) void {
        p.raw.residence = BuildingRef.of(&t.buildings, b.raw);
    }

    pub fn addComputer(t: *TestWorld, i: u16, crest: Crest) void {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_COMPUTER, .crest_picture = crest.picture() };
    }

    pub fn setStoredCrest(_: *TestWorld, p: Player, v: i32) void {
        p.raw.crest_picture = v;
    }

    /// holder: a character's netId or a building's id (AIOBJ.belongsTo)
    pub fn addCart(t: *TestWorld, i: usize, id: i32, holder: i32, escort: CartEscort) Object {
        t.object_types[c.ob_KARREN].type = c.AI_GOODS_CART;
        t.objects[i] = .{ .proto = c.ob_KARREN, .obj_id = id, .belongs_to = holder };
        const o: Object = .{ .raw = &t.objects[i] };
        o.setEscort(escort);
        return o;
    }

    /// ob_EISEN: no cart, as addCart marks only ob_KARREN a cart in object_types
    pub fn addObject(t: *TestWorld, i: usize, id: i32, holder: i32) Object {
        t.objects[i] = .{ .proto = c.ob_EISEN, .obj_id = id, .belongs_to = holder };
        return .{ .raw = &t.objects[i] };
    }

    pub fn addStore(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        t.object_types[c.ob_LAGERFLAECHE].type = c.AI_GOODS_PRODUCTION_STORE;
        t.objects[i] = .{ .proto = c.ob_LAGERFLAECHE, .obj_id = id, .held_by = b.raw.id, .belongs_to = b.raw.id };
        return .{ .raw = &t.objects[i] };
    }

    /// A general store (ob_LAGERFLAECHE_ALLGEMEIN) of the building.
    pub fn addGeneralStore(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        t.object_types[c.ob_LAGERFLAECHE_ALLGEMEIN].type = c.AI_GOODS_STORE;
        t.objects[i] = .{
            .proto = c.ob_LAGERFLAECHE_ALLGEMEIN,
            .obj_id = id,
            .held_by = b.raw.id,
            .belongs_to = b.raw.id,
        };
        return .{ .raw = &t.objects[i] };
    }

    /// a store's slot levels and capacity
    pub fn setStoreLevels(_: *TestWorld, o: Object, first: u8, second: u8, capacity: i32) void {
        o.raw.data.slots = .{ .first = first, .second = second };
        o.raw.count = capacity;
    }

    /// the highest slot levels of the building's type: a store's two rows, a general store's
    pub fn setSlotLimits(t: *TestWorld, b: Building, first: u8, second: u8, general: u8) void {
        t.building_types[b.raw.type].store_level_max = .{ first, second };
        t.building_types[b.raw.type].general_store_level_max = general;
    }

    /// Record i as the building's slot order of the store, with the slots of the two rows yet to add.
    pub fn addSlotOrder(t: *TestWorld, i: usize, id: i32, b: Building, store: Object, first: i32, second: i32) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_LAGERSLOTS_BAUEN, .id = id, .from_id = b.raw.id });
        t.events[i].kind_data.slot_order = .{ .object = store.raw.obj_id, .first = first, .second = second };
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the building's store extension of the store, one round left.
    pub fn addStoreExtension(t: *TestWorld, i: usize, id: i32, b: Building, store: Object) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_LAGER_ERWEITERN, .id = id, .from_id = b.raw.id });
        t.events[i].kind_data.store_extension = .{ .store = store.raw.obj_id, .rounds = 1 };
        return .{ .raw = &t.events[i] };
    }

    /// b a thieves' guild that holds nobody, the job job_a of the group group_a its own (giveGuildJob).
    pub fn makeGuild(tw: *TestWorld, b: Building) void {
        tw.setClass(b, c.gb_DIEBESGILDE, c.gt_DIEBESGILDE, group_a, &.{job_a});
        b.setHostage(null);
    }

    /// p holds the job of the guilds makeGuild makes, so that an owner works them (World.worksBuilding)
    pub fn giveGuildJob(t: *TestWorld, p: Player) void {
        t.setJob(p, job_a, group_a);
    }

    /// record i free again
    pub fn freeEvent(t: *TestWorld, i: usize) void {
        t.events[i] = std.mem.zeroes(the_world.Event);
    }

    /// The simulation's generator started from the seed.
    pub fn seed(t: *TestWorld, v: u32) void {
        t.generator.seed(v);
    }

    /// whether the generator's next draw falls below the chance, the generator left as it is
    pub fn nextDrawBelow(t: *const TestWorld, chance: f32) bool {
        var g = t.generator;
        return g.randomF() < chance;
    }

    /// the last escape World.escapeHostage made; null: none
    pub fn lastEscape(t: *const TestWorld) ?World.HostageEscape {
        return t.escape;
    }

    /// Record i as the guild's kidnapping.
    pub fn addKidnap(t: *TestWorld, i: usize, id: i32, guild: Building) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_ENTFUEHREN, .id = id, .from_id = guild.raw.id });
        t.events[i].kind_data.kidnap.guild = guild.raw.id;
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the guild's ransom of the character victim.
    pub fn addRansom(t: *TestWorld, i: usize, id: i32, guild: Building, victim: u32) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_SPIELER_ENTFUEHRT, .id = id, .from_id = guild.raw.id });
        t.events[i].kind_data.ransom.victim = @bitCast(victim);
        t.events[i].kind_data.ransom.guild = guild.raw.id;
        return .{ .raw = &t.events[i] };
    }

    /// Record i as the building's fire.
    pub fn addFire(t: *TestWorld, i: usize, id: i32, b: Building) Event {
        t.events[i] = newEvent(.{ .kind = c.HE_EVT_BRAND, .id = id, .from_id = b.raw.id });
        t.events[i].kind_data.burning.building = b.raw.id;
        return .{ .raw = &t.events[i] };
    }

    /// A fire's burning time.
    pub fn fireDuration(_: *TestWorld, e: Event) i32 {
        return e.raw.kind_data.burning.duration;
    }

    /// The game is the tutorial; a World made before does not see it.
    pub fn setTutorial(t: *TestWorld) void {
        t.tutorial = true;
    }

    /// What a store order was made with: whether it is an extension, the store's objId, its two counts (a slot
    /// order's rows, an extension's rounds and 0) and the player's netId.
    pub const StoreOrderFields = struct { extension: bool, store: i32, counts: [2]i32, for_net_id: u32 };

    pub fn storeOrderFields(_: *TestWorld, e: Event) StoreOrderFields {
        const extension = e.raw.kind == c.HE_LAGER_ERWEITERN;
        const d = &e.raw.kind_data;
        return .{
            .extension = extension,
            .store = if (extension) d.store_extension.store else d.slot_order.object,
            .counts = if (extension) .{ d.store_extension.rounds, 0 } else .{ d.slot_order.first, d.slot_order.second },
            .for_net_id = @bitCast(e.raw.char_net_id),
        };
    }

    /// A wine cellar room of the building, in its object list, as gm_CreateBuilding makes a home's rooms.
    pub fn addCellar(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        return t.addRoom(i, id, c.ob_WEINKELLER, b);
    }

    /// A salon of the building, its feast's menu and musicians the least (a fresh record's 0 is the best).
    pub fn addSalon(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        const o = t.addRoom(i, id, c.ob_SALON, b);
        o.setFeastMenu(.least);
        o.setFeastMusic(.least);
        return o;
    }

    pub fn addMusicRoom(t: *TestWorld, i: usize, id: i32, b: Building) Object {
        return t.addRoom(i, id, c.ob_MUSIKZIMMER, b);
    }

    fn addRoom(t: *TestWorld, i: usize, id: i32, proto: u16, b: Building) Object {
        t.objects[i] = .{ .proto = proto, .obj_id = id, .held_by = b.raw.id, .belongs_to = b.raw.id };
        appendTo(t.world(), t.world().objectsOf(b), &t.objects[i]);
        t.objects_in_use += 1;
        return .{ .raw = &t.objects[i] };
    }

    /// holder: the id of the object, building or character whose list holds the goods (AIOBJ.heldBy)
    pub fn addGoods(t: *TestWorld, i: usize, id: i32, holder: i32) Object {
        const o = t.addObject(i, id, holder);
        o.raw.held_by = holder;
        return o;
    }

    /// holder: the id of the object, building or character whose list holds o (AIOBJ.heldBy)
    pub fn setListHolder(_: *TestWorld, o: Object, holder: i32) void {
        o.raw.held_by = holder;
    }

    /// All object records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn objectsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "objects"))]u8 {
        return std.mem.toBytes(t.objects);
    }

    /// gt_WOHNUNG for the houses addBuilding makes: a class whose owner works its buildings (World.worksBuilding)
    pub fn classifyHouses(t: *TestWorld) void {
        t.building_types[c.gb_HAUS].kind = c.gt_WOHNUNG;
    }

    /// b a graveyard, of the class whose upgrades hold the graveyard's pieces
    pub fn makeGraveyard(tw: *TestWorld, b: Building) void {
        b.raw.type = c.gb_FRIEDHOF;
        tw.building_types[c.gb_FRIEDHOF].kind = c.gt_FRIEDHOF;
    }

    pub fn setClass(tw: *TestWorld, b: Building, t: u8, class: u8, group: u8, jobs: []const u8) void {
        b.raw.type = t;
        tw.building_types[t].kind = class;
        @memcpy(tw.building_types[t].jobs[0..jobs.len], jobs);
        tw.building_jobs[class] = group;
    }

    pub fn setJob(t: *TestWorld, p: Player, job: u8, group: u8) void {
        p.raw.profession_title = job;
        t.title_groups[job] = group;
    }

    /// the title number in the group: the group's titles for World.firstTitle
    pub fn addTitle(t: *TestWorld, title: u8, group: u8) void {
        t.title_groups[title] = group;
    }

    pub fn recordJob(t: *const TestWorld, slot: u4, group: u8) u8 {
        return t.player_records[slot].job_by_group[group];
    }

    pub fn setJobDays(_: *TestWorld, p: Player, days: i32) void {
        p.raw.job_days = days;
    }

    /// as stored: any value, also out of 0 .. ActionPoints.max
    pub fn setActionPoints(_: *TestWorld, p: Player, v: i32) void {
        p.raw.action_points = v;
    }

    /// Record i as b's production setting at the chain's head, as ai_ProdSetting links one: the goods (0 an empty
    /// place)
    /// and their weights, the factor 1.0.
    pub fn addSetting(
        t: *TestWorld,
        i: usize,
        b: Building,
        goods: [setting_slots]i32,
        weights: [setting_slots]u8,
    ) ProductionSetting {
        t.fillSetting(i, goods, weights);
        t.settings[i].bld_id = b.raw.id;
        t.settings[i].used = 1;
        return .{ .raw = &t.settings[i] };
    }

    /// Record i as the setting World.makeProductionSetting links (goods and weights as addSetting's); call before
    /// world().
    pub fn spareSetting(t: *TestWorld, i: usize, goods: [setting_slots]i32, weights: [setting_slots]u8) void {
        t.fillSetting(i, goods, weights);
        t.spare_setting = &t.settings[i];
    }

    fn fillSetting(t: *TestWorld, i: usize, goods: [setting_slots]i32, weights: [setting_slots]u8) void {
        t.settings[i] = std.mem.zeroes(the_world.setting.ProductionSetting);
        t.settings[i].factor = 1.0;
        for (&t.settings[i].slots, goods, weights) |*slot, g, x| {
            slot.good = g;
            slot.weight = x;
        }
    }

    /// The setting records as bytes: equal before and after shows that nothing wrote any.
    pub fn settingsBytes(t: *const TestWorld) [settings_size]u8 {
        return std.mem.toBytes(t.settings);
    }

    const settings_size = @sizeOf(@FieldType(TestWorld, "settings"));

    /// All character and player record bytes: equal before and after shows that nothing wrote any of them.
    pub fn charsAndRecordsBytes(t: *const TestWorld) [chars_and_records_size]u8 {
        return std.mem.toBytes(t.chars) ++ std.mem.toBytes(t.player_records);
    }

    const chars_and_records_size = @sizeOf(@FieldType(TestWorld, "chars")) +
        @sizeOf(@FieldType(TestWorld, "player_records"));

    pub fn setRecord(_: *TestWorld, p: Player, slot: u4) void {
        p.raw.family_id = @as(u16, c.AI_PLAYER_RECORD) | slot;
    }

    pub fn setRecordJob(t: *TestWorld, p: Player, slot: u4, job: u8, group: u8) void {
        p.raw.family_id = @as(u16, c.AI_PLAYER_RECORD) | slot;
        t.player_records[slot].job_by_group[group] = job;
        t.title_groups[job] = group;
    }

    /// Record i as a hired master (AICHAR_FOREMAN, as he_c.c he_RunHireMaster hires) with a job at b, and with every
    /// bit of AICHAR.workSet.flags set, so that a test sees which of them a write touched.
    pub fn addMaster(t: *TestWorld, i: u16, b: Building) Master {
        t.chars[i] = .{ .id = i, .kind = c.AICHAR_FOREMAN, .profession_title = job_a };
        t.chars[i].workplace = BuildingRef.of(&t.buildings, b.raw);
        const m: Master = .{ .raw = &t.chars[i] };
        m.raw.work_set.flags = std.math.maxInt(u32);
        return m;
    }

    /// AICHAR_WORKER: a kind gm_FindCharacterByMaster does not take
    pub fn makeWorker(_: *TestWorld, m: Master) void {
        m.raw.kind = c.AICHAR_WORKER;
    }

    pub fn dropJob(_: *TestWorld, m: Master) void {
        m.raw.profession_title = 0;
    }

    pub fn freeChar(_: *TestWorld, m: Master) void {
        m.raw.id = @backingInt(CharId.none);
    }

    pub fn masterFlags(_: *const TestWorld, m: Master) u32 {
        return m.raw.work_set.flags;
    }

    /// All building and character records as bytes: equal before and after shows that nothing wrote any of them.
    pub fn buildingsAndCharsBytes(t: *const TestWorld) [@sizeOf(@FieldType(TestWorld, "buildings")) + @sizeOf(@FieldType(TestWorld, "chars"))]u8 {
        return std.mem.toBytes(t.buildings) ++ std.mem.toBytes(t.chars);
    }
};

// two title groups and title numbers of them: any below GM_TITLE_GROUPS and GM_TITLES
pub const group_a: u8 = c.GM_TITLE_GROUPS - 1;
pub const group_b: u8 = c.GM_TITLE_GROUPS - 2;
pub const job_a: u8 = c.GM_TITLES - 1;
pub const job_a2: u8 = c.GM_TITLES - 2;
pub const job_b: u8 = c.GM_TITLES - 3;
