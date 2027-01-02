//! The World: the game's arrays as slices, the handles to their records and the changes the sim makes through them.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

const Building = @import("building.zig").Building;
const BuildingRef = @import("building.zig").BuildingRef;
const BuildingId = @import("values.zig").BuildingId;
const BuildingPiece = @import("values.zig").BuildingPiece;
const CharId = @import("values.zig").CharId;
const CharKind = @import("values.zig").CharKind;
const Crest = @import("values.zig").Crest;
const Event = @import("event.zig").Event;
const EventId = @import("event.zig").EventId;
const EventRef = @import("event.zig").EventRef;
const HireRow = @import("building.zig").HireRow;
const HireStaff = @import("building.zig").HireStaff;
const HistoryCommand = @import("values.zig").HistoryCommand;
const HomeRoom = @import("values.zig").HomeRoom;
const Master = @import("building.zig").Master;
const MasterBudget = @import("values.zig").MasterBudget;
const Mission = @import("mission.zig").Mission;
const MissionKind = @import("mission.zig").MissionKind;
const MissionType = @import("mission.zig").MissionType;
const Money = @import("values.zig").Money;
const MoneyHolder = @import("object.zig").MoneyHolder;
const NetId = @import("values.zig").NetId;
const NewsPicture = @import("notice.zig").NewsPicture;
const NoticeLog = @import("notice.zig").NoticeLog;
const NoticeText = @import("notice.zig").NoticeText;
const Object = @import("object.zig").Object;
const ObjectCounters = @import("object.zig").ObjectCounters;
const ObjectId = @import("values.zig").ObjectId;
const Office = @import("player.zig").Office;
const OfficeKind = @import("player.zig").OfficeKind;
const Person = @import("player.zig").Person;
const Player = @import("player.zig").Player;
const ProductionSetting = @import("building.zig").ProductionSetting;
const Profession = @import("player.zig").Profession;
const RoundFigures = @import("player.zig").RoundFigures;
const Skill = @import("player.zig").Skill;
const SlotRow = @import("values.zig").SlotRow;
const StoreKind = @import("object.zig").StoreKind;
const TestWorld = @import("test_world.zig").TestWorld;
const Time = @import("event.zig").Time;
const Title = @import("values.zig").Title;
const appendTo = @import("object.zig").appendTo;
const building_types = @import("values.zig").building_types;
const cField = @import("c_fields.zig").cField;
const max_buildings = @import("values.zig").max_buildings;
const max_chars = @import("values.zig").max_chars;
const max_objects = @import("values.zig").max_objects;
const newEvent = @import("c_fields.zig").newEvent;
const objectOf = @import("object.zig").objectOf;
const object_types = @import("values.zig").object_types;
const toC = @import("building.zig").toC;

pub const World = struct {
    buildings: []the_world.Building,
    /// the head of each building's object list, by the building's place in buildings (ai_BuildingObjects)
    building_objects: []?*c.AIOBJ,
    chars: []the_world.Character,
    /// the head of each character's inventory, by the character's place in chars (ai_CharObjects)
    char_objects: []?*c.AIOBJ = &.{},
    building_types: []const the_world.proto.BuildingProto = &.{},
    objects: []the_world.Object = &.{},
    /// each object's place among the lists, by its place in objects (ai_ObjectLinks)
    object_links: []c.AIOBJLINKS = &.{},
    object_types: []const the_world.proto.ObjectProto = &.{},
    player_records: []the_world.PlayerRecord = &.{},
    title_groups: []const u8 = &.{},
    building_jobs: []const u8 = &.{},
    /// the object prototype the money is counted in; 0: none
    currency: u16 = 0,
    /// the money one unit of the player's currency is worth (f3gmt.c gm_PlayerFactor); 0: none
    currency_rate: i32 = 0,
    /// null: no money object can be made or removed
    object_counters: ?ObjectCounters = null,
    /// the town's character (World.town); null: none
    town_char: ?CharId = null,
    events: []the_world.Event = &.{},
    /// the game clock (ai_Clock); null: none, World.now reads a zero clock
    clock: ?*const the_world.Clock = null,
    /// what World.assignBuilding runs; the tests' worlds write the two fields only
    assign_building: *const fn (Building, CharId, CharId) void = assignFields,
    /// what World.notice runs; the tests' worlds log it in notice_log
    make_notice: *const fn (World, Player, NewsPicture, NoticeText) void = logNotice,
    notice_log: ?*NoticeLog = null,
    /// whether the game is the tutorial (GAME_TUTORIAL of ai_GameFlags, a single player's game), whose windows offer
    /// less
    tutorial: bool = false,
    /// whether the test player's setups apply (testplay.h tp_SetupsOn: the game flag of the host's TESTSETUP)
    test_setups: bool = false,
    offices: []the_world.Office = &.{},
    /// what World.giveOffice runs; the tests' worlds write the record and the holder's office kind only
    give_office: *const fn (Office, Player) void = giveOfficeFields,
    /// the production settings' pool (lcmap.c ai_Settings)
    settings: []the_world.setting.ProductionSetting = &.{},
    /// what World.makeProductionSetting runs; the tests' worlds take spare_setting into use
    make_setting: *const fn (World, Building) ?*the_world.setting.ProductionSetting = useSpareSetting,
    /// what World.moveToJob runs; the tests' worlds write the job and its kind only
    move_to_job: *const fn (World, Person, ?Event) void = jobFields,
    spare_setting: ?*the_world.setting.ProductionSetting = null,
    /// what World.runHistory runs; the tests' worlds keep the command in history_log
    run_history: *const fn (World, HistoryCommand) void = logHistory,
    history_log: ?*?HistoryCommand = null,
    /// what World.startWorkerHire runs; the tests' worlds write the record's fields in a free one
    start_worker_hire: *const fn (World, WorkerHire) void = workerHireFields,
    /// what World.startStoreOrder runs; the tests' worlds write the record's fields in a free one
    start_store_order: *const fn (World, StoreOrderStart) void = storeOrderFields,
    /// what World.skill reads; the tests' worlds read the stored skill alone
    read_skill: *const fn (Player, Skill) f32 = storedSkill,
    /// what World.escapeHostage runs; the tests' worlds release the hostage and keep the escape in escape_log
    escape_hostage: *const fn (World, HostageEscape) void = escapeFields,
    escape_log: ?*?HostageEscape = null,
    /// what World.startRansom runs; the tests' worlds write the record's fields in a free one
    start_ransom: *const fn (World, Building, Person) void = ransomFields,
    /// what World.startFire runs; the tests' worlds write the record's fields in a free one
    start_fire: *const fn (World, Building, u8) void = fireFields,
    /// the running missions (ai_Missions)
    missions: []the_world.mission.Mission = &.{},
    /// the game's table of mission types (mission.c ai_MissionTypes)
    mission_types: []const c.G13TYPE = &.{},
    /// ai_MissionMode; null: none
    mission_mode: ?*i8 = null,
    /// ai_MissionPartner (AI_MISSION_PARTNER_NONE: none); null: none
    mission_partner: ?*i32 = null,
    /// the simulation's generator (simrng_Generators); null: none, nothing drawn
    generator: ?*the_world.simrng.Generator = null,
    /// ai_GameOver; null: none
    game_over: ?*c_int = null,

    pub fn game() World {
        const town_slot = the_world.get(the_world.global("ai_TownSlot")).*;
        return .{
            .buildings = the_world.buildings,
            .building_objects = &c.ai_BuildingObjects,
            .char_objects = &c.ai_CharObjects,
            .chars = the_world.chars,
            .building_types = the_world.bld_protos,
            .objects = the_world.objects,
            .object_links = &c.ai_ObjectLinks,
            .object_types = the_world.obj_protos,
            .player_records = the_world.player_records,
            .title_groups = &c.gm_TitleGroups,
            .building_jobs = &c.gm_BuildingJobs,
            // the money good of the home town's slot, as the interface pays with ai_TownSlot: the city file
            // and the saves give both, the same on every machine (netsum.c's table g holds them)
            .currency = if (town_slot < the_world.town.count) the_world.towns[town_slot].money_good else 0,
            .currency_rate = if (town_slot < the_world.town.count)
                currencyRate(the_world.towns[town_slot].money_good)
            else
                0,
            .object_counters = .{ .next_id = &the_world.ids.next_object_id, .in_use = &c.f3gm_ObjectCount },
            .town_char = townChar(the_world.get(the_world.global("ai_TownCharIndex")).*),
            .events = the_world.events[0..the_world.event.shared_count],
            .clock = the_world.clock,
            .assign_building = gameAssignBuilding,
            .make_notice = gameNotice,
            // the game flag, the host's, which the session hands to every machine alike
            .test_setups = c.tp_SetupsOn != 0,
            .tutorial = c.ai_GameFlags & c.GAME_TUTORIAL != 0,
            .offices = the_world.offices,
            .give_office = gameGiveOffice,
            .settings = the_world.settings,
            .make_setting = gameMakeSetting,
            .move_to_job = gameMoveToJob,
            .run_history = gameRunHistory,
            .start_worker_hire = gameStartWorkerHire,
            .start_store_order = gameStartStoreOrder,
            .read_skill = gameSkill,
            .escape_hostage = gameEscapeHostage,
            .start_ransom = gameStartRansom,
            .start_fire = gameStartFire,
            .missions = the_world.missions,
            .mission_types = &c.ai_MissionTypes,
            .mission_mode = the_world.mission_mode,
            .mission_partner = the_world.get(the_world.global("ai_MissionPartner")),
            .generator = &the_world.generators.simulation,
            .game_over = &c.ai_GameOver,
        };
    }

    /// The player's running mission, as mission.c ai_FindOwnerMission finds it; null: none.
    pub fn runningMission(w: World, p: Player) ?Mission {
        for (w.missions) |*r| {
            const m: Mission = .{ .raw = r };
            if (m.missionType() != null and m.owner() == p.netId()) return m;
        }
        return null;
    }

    /// The kind of the type in the game's table (mission.c ai_GetMissionType); null: not in it.
    pub fn missionKind(w: World, t: MissionType) ?MissionKind {
        for (w.mission_types) |*r| {
            if (r.type == @backingInt(t)) return MissionKind.fromInt(r.kind);
        }
        return null;
    }

    /// A type of the kind drawn from the simulation's generator: the n-th of the table's types of the kind, n drawn
    /// below their count; null, with nothing drawn: the table has none.
    pub fn drawMissionType(w: World, k: MissionKind) ?MissionType {
        var n: u16 = 0;
        for (w.mission_types) |*r| {
            if (r.kind == k.kind) n += 1;
        }
        if (n == 0) return null;
        const g = w.generator orelse return null;
        const at = g.random(n);
        var j: u16 = 0;
        for (w.mission_types) |*r| {
            if (r.kind != k.kind) continue;
            if (j == at) return @fromBackingInt(std.math.cast(u8, r.type) orelse return null);
            j += 1;
        }
        return null;
    }

    pub fn missionMode(w: World) ?MissionKind {
        const m = w.mission_mode orelse return null;
        return MissionKind.fromInt(m.*);
    }

    /// null: AI_MISSION_MODE_NONE
    pub fn setMissionMode(w: World, k: ?MissionKind) void {
        const m = w.mission_mode orelse return;
        m.* = if (k) |v| @intCast(v.kind) else c.AI_MISSION_MODE_NONE;
    }

    pub fn missionPartner(w: World) ?NetId {
        const p = w.mission_partner orelse return null;
        if (p.* == c.AI_MISSION_PARTNER_NONE) return null;
        return @fromBackingInt(@bitCast(p.*));
    }

    pub fn setMissionPartner(w: World, id: ?NetId) void {
        const p = w.mission_partner orelse return;
        p.* = if (id) |v| @bitCast(@backingInt(v)) else c.AI_MISSION_PARTNER_NONE;
    }

    /// The record a new mission takes in the mission mode, once freed is free, as mission.c ai_NewMission picks it:
    /// the first in the mode of the shared kind, else the first free one; null: none.
    pub fn missionSlot(w: World, freed: ?Mission, mode: ?MissionKind) ?Mission {
        if (w.missions.len == 0) return null;
        if (mode) |k| if (k.kind == MissionKind.shared.kind) return .{ .raw = &w.missions[0] };
        for (w.missions) |*r| {
            const m: Mission = .{ .raw = r };
            if (m.missionType() == null or (freed != null and freed.?.raw == r)) return m;
        }
        return null;
    }

    /// Ends the game, as ai_GameOver ends it at its next frame (main.c), on every machine that applies it.
    pub fn endGame(w: World) void {
        const g = w.game_over orelse return;
        g.* = 1;
    }

    pub fn gameEnded(w: World) bool {
        const g = w.game_over orelse return false;
        return g.* != 0;
    }

    /// The history's text command, as the yearly history runs it (hst.c hst_ParseCommandline_2nd_Pass), on every
    /// machine in the events' region, where the shared kinds' events it makes apply in place (testplay.c
    /// tp_RunHistory).
    pub fn runHistory(w: World, k: HistoryCommand) void {
        w.run_history(w, k);
    }

    fn gameRunHistory(_: World, k: HistoryCommand) void {
        c.tp_RunHistory(@backingInt(k));
    }

    fn logHistory(w: World, k: HistoryCommand) void {
        const l = w.history_log orelse return;
        l.* = k;
    }

    fn gameMakeSetting(w: World, b: Building) ?*the_world.setting.ProductionSetting {
        _ = c.ai_ProdSetting(toC(b.raw));
        const s = w.productionSetting(b) orelse return null;
        return s.raw;
    }

    /// spare_setting taken into use for b, as ai_ProdSetting takes a free record: for the tests, which have no C game
    fn useSpareSetting(w: World, b: Building) ?*the_world.setting.ProductionSetting {
        const s = w.spare_setting orelse return null;
        s.bld_id = b.raw.id;
        s.used = 1;
        return s;
    }

    /// As lcmap.c ai_FindSetting finds it by the building's id.
    pub fn productionSetting(w: World, b: Building) ?ProductionSetting {
        for (w.settings) |*r| {
            if (r.used != 0 and r.bld_id == b.raw.id) return .{ .raw = r };
        }
        return null;
    }

    /// A new setting of the building, as the master letter's first opening made it (lcmap.c ai_ProdSetting: the goods
    /// of its type, even weights, a seed from the masters' stream); null for a building without goods.
    pub fn makeProductionSetting(w: World, b: Building) ?ProductionSetting {
        const s = w.make_setting(w, b) orelse return null;
        return .{ .raw = s };
    }

    fn gameGiveOffice(o: Office, p: Player) void {
        _ = c.amt_GiveOffice(o.raw.number, @ptrCast(p.raw));
    }

    /// of what amt_GiveOffice does, the record's owner and state and the holder's office kind: for the tests, which
    /// have no C game
    fn giveOfficeFields(o: Office, p: Player) void {
        o.raw.holder = @bitCast(p.raw.net_id);
        o.raw.state = .held;
        p.raw.office_kind = o.raw.kind;
    }

    pub fn testSetups(w: World) bool {
        return w.test_setups;
    }

    pub fn isTutorial(w: World) bool {
        return w.tutorial;
    }

    /// The first office record of the kind, as amt.c amt_GetFirstOffice finds it; null: none.
    pub fn firstOffice(w: World, k: OfficeKind) ?Office {
        for (w.offices) |*r| if (r.kind == k.kind) return .{ .raw = r };
        return null;
    }

    /// p holds the office, as an election's owner message gives it (amt.c amt_GiveOffice): its holder before loses
    /// it, p leaves its own office of the first 30 records, the kind's rank and status bits are p's.
    pub fn giveOffice(w: World, o: Office, p: Player) void {
        w.give_office(o, p);
    }

    /// The character of the netId, of any kind, as f3gmt.c gm_FindChar.
    pub fn person(w: World, net_id: NetId) ?Person {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) != null and ch.net_id == @backingInt(net_id)) return .{ .raw = ch };
        }
        return null;
    }

    /// whether q has a living spouse, as the courtship order asks (ord.c ord_ApplyForOffice)
    pub fn isMarried(w: World, q: Person) bool {
        const s = w.person(q.spouse() orelse return false) orelse return false;
        return s.isAlive();
    }

    /// p and partner married as he_person.c he_RunCourtship's stage 1 links them: each other's relatives[0], the
    /// partner takes p's family word (familyId). The wedding party, its relations and the courting flags are left out.
    pub fn marry(_: World, p: Player, partner: Person) void {
        p.raw.relatives[0] = @bitCast(partner.raw.net_id);
        partner.raw.relatives[0] = @bitCast(p.raw.net_id);
        partner.raw.family_id = p.raw.family_id;
    }

    fn gameAssignBuilding(b: Building, master: CharId, owner: CharId) void {
        c.gm_AssignBuilding(toC(b.raw), @backingInt(master), @backingInt(owner));
    }

    /// of what gm_AssignBuilding does, only the two fields: for the tests, which have no C game
    fn assignFields(b: Building, master: CharId, owner: CharId) void {
        b.raw.master_id = @backingInt(master);
        b.raw.owner = @backingInt(owner);
    }

    /// Shows the player a news box with the text, as a command's announcement (seam A, docs/simulation.md): he.c
    /// he_Notice, run by every machine's apply alike, makes the box on the player's machine only and counts one event
    /// id on every machine, so that the counter stays shared.
    pub fn notice(w: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        w.make_notice(w, p, picture, text);
    }

    fn gameNotice(_: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        var buf: [c.HE_NEWS_TEXT_MAX]u8 = undefined;
        @memcpy(buf[0..text.bytes.len], text.bytes);
        buf[text.bytes.len] = 0;
        _ = c.he_Notice(@bitCast(p.raw.net_id), no_sender, &buf, plain_box, @backingInt(picture), null);
    }

    /// he_ShowNews' sender of a news nobody sent, as the C callers pass it
    const no_sender: c_int = -1;
    /// he_ShowNews' text flags of the plain box ("misc\EventMessagebox", he_RunMessageBox)
    const plain_box: c_int = 0;

    fn logNotice(w: World, p: Player, picture: NewsPicture, text: NoticeText) void {
        const l = w.notice_log orelse return;
        l.event_id += 1;
        l.player = p.netId();
        l.picture = picture;
        @memcpy(l.text[0..text.bytes.len], text.bytes);
        l.text_len = text.bytes.len;
    }

    /// The town's character "STADT" (ai.h ai_TownChar): no player, the owner of the town's buildings, the same on
    /// every machine.
    pub fn town(w: World) ?CharId {
        return w.town_char;
    }

    /// Gives b the master and the owner as the ownership message 0x38 does (cm.c cm_ExOwnership): f3gmt.c
    /// gm_AssignBuilding, which also hands on the production setting, the owners' homes, the carts' holder and the
    /// banners. The C function, not a copy: every other ownership change runs it too, and its scene's part is C's.
    pub fn assignBuilding(w: World, b: Building, master: CharId, owner: CharId) void {
        w.assign_building(b, master, owner);
    }

    /// Moves q into the job e or, null, out of his job, as every machine moves him at one message point: sv.c
    /// sv_SetJobHere (sv_MoveToGroup with the job kind written in place: the groups' member lists and counts, the old
    /// job's end where its last worker left). The C function: the masters' moves run it too.
    pub fn moveToJob(w: World, q: Person, e: ?Event) void {
        w.move_to_job(w, q, e);
    }

    fn gameMoveToJob(_: World, q: Person, e: ?Event) void {
        c.sv_SetJobHere(q.raw.id, if (e) |x| @ptrCast(x.raw) else null);
    }

    /// of what sv_SetJobHere does, the job and its kind: for the tests, which have no C game
    fn jobFields(w: World, q: Person, e: ?Event) void {
        q.raw.job = if (e) |x| EventRef.of(w.events, x.raw) else .none;
        q.raw.job_kind = if (e) |x| x.raw.kind else 0;
    }

    /// The worker hire of b (the event HE_ARBEITER_EINSTELLEN from it) of the lowest id; null: none.
    pub fn workerHire(w: World, b: Building) ?Event {
        // as he.c he_FindEvent finds it in a shared region, by the ids, which are the same on every machine
        var best: ?*the_world.Event = null;
        for (w.events) |*e| {
            if (e.kind != c.HE_ARBEITER_EINSTELLEN or e.from_id != b.raw.id) continue;
            if (best == null or e.id < best.?.id) best = e;
        }
        return if (best) |e| .{ .raw = e } else null;
    }

    /// A new worker hire, as the personnel book's message (he_c.c he_StartWorkerHire).
    pub const WorkerHire = struct {
        building: Building,
        /// the player it is for, who pays
        player: Player,
        row: HireRow,
        /// the object the hired worker walks to; null: the building's main object
        target: ?Object,
        staff: HireStaff,
        /// the staff kind hired (AIMSG.hireTitle)
        title: u8,
    };

    /// The staff kind the book hires for b: its type's apprenticeKind or AI_STAFF_MERCENARY; null: b has no type.
    pub fn hireTitle(w: World, b: Building, k: HireStaff) ?u8 {
        return switch (k) {
            .apprentice => if (b.raw.type < w.building_types.len)
                w.building_types[b.raw.type].apprentice_kind
            else
                null,
            .mercenary => c.AI_STAFF_MERCENARY,
        };
    }

    /// Starts a worker hire every machine makes alike: its event made in the events' region (seam A's event id,
    /// counted on every machine), which hires the row's worker when due.
    pub fn startWorkerHire(w: World, h: WorkerHire) void {
        w.start_worker_hire(w, h);
    }

    fn gameStartWorkerHire(_: World, h: WorkerHire) void {
        c.he_StartWorkerHire(
            toC(h.building.raw),
            @bitCast(h.player.raw.net_id),
            h.row.index,
            hireTarget(h.target),
            h.staff.flag(),
            h.title,
        );
    }

    fn hireTarget(o: ?Object) c_int {
        return if (o) |x| x.raw.obj_id else c.HE_HIRE_MAIN_OBJECT;
    }

    /// of what he_StartWorkerHire makes, the record's kind, id, building, player, row, target and title: for the
    /// tests, which have no C game
    fn workerHireFields(w: World, h: WorkerHire) void {
        const e = w.testRecord(c.HE_ARBEITER_EINSTELLEN, h.building) orelse return;
        e.char_net_id = @bitCast(h.player.raw.net_id);
        e.kind_data.worker_hire.title = h.title;
        e.kind_data.worker_hire.target = hireTarget(h.target);
        (Event{ .raw = e }).askHire(h.row);
    }

    /// for the tests' starts: the first free record, of the kind from b, its id above the others'; null: none free
    fn testRecord(w: World, kind: u8, b: Building) ?*the_world.Event {
        var next: i32 = 1;
        for (w.events) |e| next = @max(next, e.id + 1);
        for (w.events) |*e| {
            if (e.kind != 0) continue;
            e.* = newEvent(.{ .kind = kind, .id = next, .from_id = b.raw.id });
            return e;
        }
        return null;
    }

    /// The highest level of the row's slots of a store of the kind in b (AIBLDPROTO.storeLevelMax; a general store's
    /// generalStoreLevelMax, its second row none: 0), as the store window limits them.
    pub fn slotLevelMax(w: World, b: Building, k: StoreKind, row: SlotRow) u8 {
        if (b.raw.type >= w.building_types.len) return 0;
        const t = &w.building_types[b.raw.type];
        return switch (k) {
            .workshop => t.store_level_max[@backingInt(row)],
            .general => if (row == .first) t.general_store_level_max else 0,
        };
    }

    /// The slot order of b (the event HE_LAGERSLOTS_BAUEN from it) that adds slots of the row, of the lowest id:
    /// the one the store window counts and adds to (lcdom.c lc_StoreSlotOrder); null: none.
    pub fn slotOrder(w: World, b: Building, row: SlotRow) ?Event {
        var best: ?Event = null;
        for (w.events) |*e| {
            if (e.kind != c.HE_LAGERSLOTS_BAUEN or e.from_id != b.raw.id) continue;
            const order: Event = .{ .raw = e };
            if (order.slotsOrdered(row) == 0) continue;
            if (best == null or e.id < best.?.raw.id) best = order;
        }
        return best;
    }

    /// The store extension of b (the event HE_LAGER_ERWEITERN from it) of the lowest id; null: none.
    pub fn storeExtension(w: World, b: Building) ?Event {
        var best: ?*the_world.Event = null;
        for (w.events) |*e| {
            if (e.kind != c.HE_LAGER_ERWEITERN or e.from_id != b.raw.id) continue;
            if (best == null or e.id < best.?.id) best = e;
        }
        return if (best) |e| .{ .raw = e } else null;
    }

    /// A new store order, as the store window's message (he_c.c he_StartStoreOrder): a slot order of one slot of the
    /// row, or a store extension by one unit.
    pub const StoreOrderStart = struct {
        building: Building,
        /// the player it is for, whom its end's news tells
        player: Player,
        store: Object,
        /// null: the store extension
        row: ?SlotRow,
    };

    /// Starts a store order every machine makes alike: its event made in the events' region (seam A's event id,
    /// counted on every machine), which adds to the store when due.
    pub fn startStoreOrder(w: World, s: StoreOrderStart) void {
        w.start_store_order(w, s);
    }

    fn gameStartStoreOrder(_: World, s: StoreOrderStart) void {
        const slots = storeOrderSlots(s.row);
        c.he_StartStoreOrder(
            toC(s.building.raw),
            @bitCast(s.player.raw.net_id),
            if (s.row == null) c.HE_LAGER_ERWEITERN else c.HE_LAGERSLOTS_BAUEN,
            s.store.raw.obj_id,
            slots[0],
            slots[1],
        );
    }

    /// the message's two counts: the slot order's first and second row, the extension's rounds and 0
    fn storeOrderSlots(row: ?SlotRow) [2]c_int {
        const r = row orelse return .{ 1, 0 };
        return .{ @intFromBool(r == .first), @intFromBool(r == .second) };
    }

    /// of what he_StartStoreOrder makes, the record's kind, id, building, player, store and counts: for the tests,
    /// which have no C game
    fn storeOrderFields(w: World, s: StoreOrderStart) void {
        const slots = storeOrderSlots(s.row);
        const kind: u8 = if (s.row == null) c.HE_LAGER_ERWEITERN else c.HE_LAGERSLOTS_BAUEN;
        const e = w.testRecord(kind, s.building) orelse return;
        e.char_net_id = @bitCast(s.player.raw.net_id);
        if (s.row == null) {
            e.kind_data.store_extension = .{ .store = s.store.raw.obj_id, .rounds = slots[0] };
        } else {
            e.kind_data.slot_order = .{ .object = s.store.raw.obj_id, .first = slots[0], .second = slots[1] };
        }
    }

    pub fn isThievesGuild(w: World, b: Building) bool {
        if (b.raw.type >= w.building_types.len) return false;
        return w.building_types[b.raw.type].kind == c.gt_DIEBESGILDE;
    }

    /// The guild's running kidnapping (he_c.c he_RunKidnap), as crimewin.c ai_KidnapStart finds it: the first event of
    /// the kind HE_ENTFUEHREN from the guild; null: none.
    pub fn guildKidnap(w: World, b: Building) ?Event {
        for (w.events) |*e| {
            if (e.kind == c.HE_ENTFUEHREN and e.kind_data.kidnap.guild == b.raw.id) return .{ .raw = e };
        }
        return null;
    }

    /// The ransoms of the characters a guild holds (he_c.c he_RunRansom), in the table's order, as crimewin.c's windows
    /// go through them.
    pub const Ransoms = struct {
        events: []the_world.Event,
        guild: i32,
        at: usize = 0,

        pub fn next(r: *Ransoms) ?Event {
            while (r.at < r.events.len) {
                const e = &r.events[r.at];
                r.at += 1;
                if (e.kind == c.HE_SPIELER_ENTFUEHRT and e.kind_data.ransom.guild == r.guild) return .{ .raw = e };
            }
            return null;
        }
    };

    pub fn guildRansoms(w: World, b: Building) Ransoms {
        return .{ .events = w.events, .guild = b.raw.id };
    }

    /// The guild's first ransom of the victim, the one crimewin.c ai_HostageEscape ends; null: none.
    pub fn ransomOf(w: World, b: Building, victim: NetId) ?Event {
        var it = w.guildRansoms(b);
        while (it.next()) |e| {
            if (e.ransomVictim() == victim) return e;
        }
        return null;
    }

    /// The building's fire: the first event of the kind HE_EVT_BRAND on it, as lcdom.c ai_BuildingWindow finds it for
    /// its fire fighting button; null: none.
    pub fn buildingFire(w: World, b: Building) ?Event {
        for (w.events) |*e| {
            if (e.kind == c.HE_EVT_BRAND and e.kind_data.burning.building == b.raw.id) return .{ .raw = e };
        }
        return null;
    }

    /// The player's skill as f3gmt.c gm_GetSkill gives it, 0 .. 1: the stored one with its talents, items, ailments
    /// and offices.
    pub fn skill(w: World, p: Player, s: Skill) f32 {
        return w.read_skill(p, s);
    }

    fn gameSkill(p: Player, s: Skill) f32 {
        return c.gm_GetSkill(@ptrCast(p.raw), @backingInt(s));
    }

    /// of gm_GetSkill, the stored skill alone: for the tests, which have no C game
    fn storedSkill(p: Player, s: Skill) f32 {
        return @as(f32, @floatFromInt(p.raw.skills[@intCast(@backingInt(s))])) * Skill.per_point;
    }

    /// Whether a draw from the simulation's generator falls below the chance, as the original's draw against a chance
    /// (util_RandomF() < chance); without a generator none does and nothing is drawn.
    pub fn drawBelow(w: World, chance: f32) bool {
        const g = w.generator orelse return false;
        return g.randomF() < chance;
    }

    /// A hostage's attempt to get free and its drawn outcome (crimewin.c ai_HostageEscape).
    pub const HostageEscape = struct { guild: Building, player: Player, freed: bool };

    /// What follows an escape, every machine alike in the events' region (he_c.c he_HostageEscape): a freed hostage
    /// is held no more (cm.c cm_ExHeldRounds: the offices' challenges dropped) and walks out; the news tell the hostage
    /// and the guild's owner.
    pub fn escapeHostage(w: World, e: HostageEscape) void {
        w.escape_hostage(w, e);
    }

    fn gameEscapeHostage(_: World, e: HostageEscape) void {
        c.he_HostageEscape(toC(e.guild.raw), @bitCast(e.player.raw.net_id), @intFromBool(e.freed));
    }

    /// of what he_HostageEscape does, the held rounds: for the tests, which keep the escape in escape_log
    fn escapeFields(w: World, e: HostageEscape) void {
        if (e.freed) e.player.raw.held_rounds = 0;
        if (w.escape_log) |log| log.* = e;
    }

    /// Makes the guild's ransom of the victim, as a kidnapping's success makes it (he_c.c he_StartRansom): its event
    /// made in the events' region, every machine alike.
    pub fn startRansom(w: World, b: Building, victim: Person) void {
        w.start_ransom(w, b, victim);
    }

    fn gameStartRansom(_: World, b: Building, victim: Person) void {
        c.he_StartRansom(toC(b.raw), @bitCast(victim.raw.net_id));
    }

    /// of what he_StartRansom makes, the record's kind, id, victim and guild: for the tests, which have no C game
    fn ransomFields(w: World, b: Building, victim: Person) void {
        const e = w.testRecord(c.HE_SPIELER_ENTFUEHRT, b) orelse return;
        e.kind_data.ransom.victim = @bitCast(victim.raw.net_id);
        e.kind_data.ransom.guild = b.raw.id;
    }

    /// Sets the building on fire for the burning time, as a cannon ball's fire does (he_c.c he_StartFire): its event
    /// made in the events' region, every machine alike.
    pub fn startFire(w: World, b: Building, duration: u8) void {
        w.start_fire(w, b, duration);
    }

    fn gameStartFire(_: World, b: Building, duration: u8) void {
        c.he_StartFire(toC(b.raw), duration);
    }

    /// of what he_StartFire makes, the record's kind, id, building and burning time: for the tests
    fn fireFields(w: World, b: Building, duration: u8) void {
        const e = w.testRecord(c.HE_EVT_BRAND, b) orelse return;
        e.kind_data.burning.building = b.raw.id;
        e.kind_data.burning.duration = duration;
    }

    /// Whether b is a forest, a quarry or a mine, the class 2 of f3gmt.c gm_BuildingClass: leased, never built.
    pub fn isResource(w: World, b: Building) bool {
        if (b.raw.type >= w.building_types.len) return false;
        const kind = w.building_types[b.raw.type].kind;
        return kind == c.gt_WALDSTUECK or kind == c.gt_STEINBRUCH or kind == c.gt_MINE;
    }

    /// The inventory of the used character record id (an index of ai_Chars, as AIBLD.owner) as a money holder.
    pub fn inventory(w: World, id: CharId) ?MoneyHolder {
        const at: usize = @backingInt(id);
        if (at >= w.chars.len or CharId.of(w.chars[at].id) == null) return null;
        return .{ .player = .{ .raw = &w.chars[at] } };
    }

    fn townChar(index: i32) ?CharId {
        return if (index >= 0) CharId.of(the_world.chars[@intCast(index)].id) else null;
    }

    fn currencyRate(currency: u16) i32 {
        // as f3gmt.c gm_PlayerFactor: the table by the currency's prototype id
        const at = std.math.sub(u16, currency, c.GM_CURRENCY_FIRST) catch return 0;
        return if (at < c.gm_CurrencyRates.len) c.gm_CurrencyRates[at] else 0;
    }

    /// The budget in money, as the interface converts what the player enters (f3gmt.c gm_PlayerFactor); null without
    /// a currency.
    pub fn budgetMoney(w: World, v: MasterBudget) ?Money {
        if (w.currency_rate <= 0) return null;
        return Money.fromInt(std.math.mul(i32, w.currency_rate, v.units) catch return null);
    }

    /// The holder's money as cm.c cm_CheckMoveGoods counts it (f3gmt.c gm_SumSlotAmounts): the counts of the
    /// currency's objects in its list, not in the lists they hold.
    pub fn money(w: World, h: MoneyHolder) i32 {
        var sum: i32 = 0;
        var at = objectOf(h.list(w).*);
        while (at) |o| : (at = objectOf(w.links(o).next)) {
            if (o.proto == w.currency and w.isMoney(o)) sum +%= o.count;
        }
        return sum;
    }

    fn isMoney(w: World, o: *const the_world.Object) bool {
        return o.proto < w.object_types.len and w.object_types[o.proto].type == c.AI_GOODS_MONEY;
    }

    pub const MoneyError = error{ NoMoney, NoCurrency, ObjectsFull };

    /// Moves the amount of the currency from the payer to the payee as cm.c's message 0xf; null: none, the money
    /// leaves or enters the game. Refused when the payer has less (cm_CheckMoveGoods) or its first currency object
    /// holds less (f3gmt.c gm_TakeObjekt). The payer's object goes when it drops to 0 or below (gm_RemoveObject); the
    /// payee's first currency object takes the amount, else a new one at the end of its list (gm_AddObjekt,
    /// gm_CreateObject). The port's: a payee that needs a new object while the object table is full refuses the
    /// move before the payer pays (cm_ExMoveGoods took the money and failed on the payee).
    pub fn moveMoney(w: World, payer: ?MoneyHolder, payee: ?MoneyHolder, amount: Money) MoneyError!void {
        // gm_AddObjekt makes nothing of the prototype 0
        if (w.currency == 0) return error.NoCurrency;
        const n: i32 = amount.units;
        var paying: ?*the_world.Object = null;
        if (payer) |h| {
            if (w.money(h) < n) return error.NoMoney;
            const o = w.firstOf(h.list(w).*, w.currency) orelse return error.NoMoney;
            if (o.count < n) return error.NoMoney;
            paying = o;
        }
        const taking = if (payee) |h| w.firstOf(h.list(w).*, w.currency) else null;
        if (payee != null and taking == null) {
            const counters_ok = w.object_counters != null;
            const freed = if (paying) |o| o.count - n <= 0 else false;
            if (!counters_ok or (w.freeObject() == null and !freed)) return error.ObjectsFull;
        }
        if (paying) |o| {
            o.count -= n;
            if (o.count <= 0) w.removeObject(payer.?.list(w), o);
        }
        if (payee) |h| {
            if (taking) |o| {
                o.count +%= n;
            } else {
                // after the payer's removal, as gm_FindFreeObject runs after gm_TakeObjekt
                w.createObject(h, w.freeObject().?, w.currency, n);
            }
        }
    }

    /// the object's place among the lists, o one of objects
    pub fn links(w: World, o: *const the_world.Object) *c.AIOBJLINKS {
        return &w.object_links[(@intFromPtr(o) - @intFromPtr(w.objects.ptr)) / @sizeOf(the_world.Object)];
    }

    pub fn inventoryOf(w: World, p: Player) *?*c.AIOBJ {
        return &w.char_objects[(@intFromPtr(p.raw) - @intFromPtr(w.chars.ptr)) / @sizeOf(the_world.Character)];
    }

    pub fn objectsOf(w: World, b: Building) *?*c.AIOBJ {
        return &w.building_objects[(@intFromPtr(b.raw) - @intFromPtr(w.buildings.ptr)) / @sizeOf(the_world.Building)];
    }

    fn firstOf(w: World, head: ?*c.AIOBJ, proto: u16) ?*the_world.Object {
        // as gm_Query(list, 1, 0, proto): the list itself, not the lists its objects hold
        var at = objectOf(head);
        while (at) |o| : (at = objectOf(w.links(o).next)) {
            if (o.proto == proto) return o;
        }
        return null;
    }

    fn freeObject(w: World) ?*the_world.Object {
        // as f3gmt.c gm_FindFreeObject
        for (w.objects) |*o| {
            if (o.proto == 0) return o;
        }
        return null;
    }

    fn removeObject(w: World, list: *align(1) ?*c.AIOBJ, o: *the_world.Object) void {
        // as f3gmt.c gm_RemoveObject of o's prototype, whose first object o is; gm_FreeList unlinks a held list
        // without freeing its records, gm_FreeObjectExtra frees only a cart's route
        const l = w.links(o);
        l.list = null;
        if (objectOf(list.*) == o) {
            list.* = l.next;
        } else {
            var at = objectOf(list.*);
            while (at) |prev| : (at = objectOf(w.links(prev).next)) {
                if (objectOf(w.links(prev).next) == o) {
                    w.links(prev).next = l.next;
                    break;
                }
            }
        }
        o.proto = 0;
        o.generation = the_world.nextGeneration(o.generation);
        w.object_counters.?.in_use.* -= 1;
    }

    fn createObject(w: World, h: MoneyHolder, r: *the_world.Object, proto: u16, n: i32) void {
        // as f3gmt.c gm_CreateObject for a prototype without start values of its own
        const counters = w.object_counters.?;
        appendTo(w, h.list(w), r);
        r.proto = proto;
        r.obj_id = counters.next_id.*;
        counters.next_id.* += 1;
        r.belongs_to = h.holderId();
        r.held_by = h.id();
        r.count = n;
        r.fill = c.AI_OBJ_FULL;
        r.flags = 0;
        w.links(r).* = .{};
        counters.in_use.* += 1;
        r.data = .{ .kind_data = @splat(0) };
    }

    /// Whether o is a wine cellar, the room of a home whose list holds the owner's hidden money (lc.c
    /// ai_WineCellarWindow, opened from the room ob_WEINKELLER: ai_WineCellarContact).
    pub fn isWineCellar(_: World, o: Object) bool {
        return o.raw.proto == c.ob_WEINKELLER;
    }

    /// Whether o is a salon, the room of a home whose record holds the next feast's menu and musicians (lcdom.c
    /// ai_FeastWindow, opened from the room ob_SALON: lc.c ai_FeastContact).
    pub fn isSalon(_: World, o: Object) bool {
        return o.raw.proto == c.ob_SALON;
    }

    /// Whether the building has the room, as lcdom.c ai_FeastWindow asks for the music room, the stage it offers
    /// musicians for (gm_Query).
    pub fn hasRoom(w: World, b: Building, r: HomeRoom) bool {
        return w.firstOf(w.objectsOf(b).*, @backingInt(r)) != null;
    }

    pub const ObjectError = error{ObjectsFull};

    /// A new room at the end of the building's objects, as the room upgrade's stage 0 adds it (he_c.c
    /// he_RunRoomUpgrade, cm.c cm_ExSellObjekt: gm_AddObjekt, gm_CreateObject, whose kindData is 0 for a room); its id
    /// the next of ai_Ids.nextObjectId. Refused when the object table is full, before anything changes.
    pub fn addRoom(w: World, b: Building, r: HomeRoom) ObjectError!Object {
        return w.addUpgradeObject(b, @backingInt(r));
    }

    fn addUpgradeObject(w: World, b: Building, proto: u16) ObjectError!Object {
        if (w.object_counters == null) return error.ObjectsFull;
        const o = w.freeObject() orelse return error.ObjectsFull;
        w.createObject(.{ .building = b }, o, proto, 1);
        return .{ .raw = o };
    }

    /// Whether the building's class holds the piece among its upgrades (BuildingPiece.kind).
    pub fn takesPiece(w: World, b: Building, p: BuildingPiece) bool {
        if (b.raw.type >= w.building_types.len) return false;
        return w.building_types[b.raw.type].kind == p.kind();
    }

    /// Whether the building has the piece, as the choices ask (gm_Query of the list itself).
    pub fn hasPiece(w: World, b: Building, p: BuildingPiece) bool {
        return w.firstOf(w.objectsOf(b).*, @backingInt(p)) != null;
    }

    /// A new piece at the end of the building's objects, as addRoom adds a room: the upgrade's stage 0 (he_c.c
    /// he_RunRoomUpgrade) adds both alike.
    pub fn addPiece(w: World, b: Building, p: BuildingPiece) ObjectError!Object {
        return w.addUpgradeObject(b, @backingInt(p));
    }

    /// The building's feast, planned or running: the first event of the kind HE_FEST from it, as lcdom.c
    /// ai_FeastWindow finds it (he_FindEvent, he_NextEvent). Every machine makes and ends the feast (he_person.c).
    pub fn buildingFeast(w: World, b: Building) ?Event {
        for (w.events) |*e| {
            if (e.kind == c.HE_FEST and e.from_id == b.raw.id) return .{ .raw = e };
        }
        return null;
    }

    pub fn isBank(w: World, b: Building) bool {
        // as amr_b.c ai_DecideTakeCredit finds a bank: ai_BldProtos[type].kind
        if (b.raw.type >= w.building_types.len) return false;
        return w.building_types[b.raw.type].kind == c.gt_GELDLEIHE;
    }

    /// Whether the master letter of the building shows the work settings: not for the classes whose letter is only a
    /// notice (lcamt.c ai_MasterLetterWindow, its mode 0x40: ai_MasterLetterKindWindow).
    pub fn hasWorkSettings(w: World, b: Building) bool {
        if (b.raw.type >= w.building_types.len) return false;
        const kind = w.building_types[b.raw.type].kind;
        return kind != c.gt_GELDLEIHE and kind != c.gt_LAGERHAUS;
    }

    /// The character that runs the building for its owner: one of the kinds of a master or a human with a job there.
    pub fn buildingMaster(w: World, b: Building) ?Master {
        // as f3gmt.c gm_FindCharacterByMaster, the first in the table; that also takes a free record, which netsum.c
        // leaves out, so its stale fields may differ between machines
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) == null or ch.profession_title == 0) continue;
            if (BuildingRef.get(ch.workplace, w.buildings) != b.raw) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.mastersBuildings()) return .{ .raw = ch };
        }
        return null;
    }

    pub fn building(w: World, id: BuildingId) ?Building {
        for (w.buildings) |*b| {
            if (b.type != 0 and b.id == @backingInt(id)) return .{ .raw = b };
        }
        return null;
    }

    pub fn event(w: World, id: EventId) ?Event {
        // as he.c he_FindEvent by id finds one; a free record's kind is 0
        for (w.events) |*e| {
            if (e.kind != 0 and e.id == @backingInt(id)) return .{ .raw = e };
        }
        return null;
    }

    /// The quarrels of p end as a character's release ends them (he_c.c's events of a released character, he.c
    /// he_EndEventNow): the insults 0x47 naming p and their duel challenges 0x46, ended and due now, so that their
    /// runs in the events' region take the quarrel marks (AI_STANDING_QUARREL) and free them, the challenge's
    /// question with it. The count of the insults.
    pub fn endQuarrels(w: World, p: Player) i32 {
        const me: i32 = @bitCast(@backingInt(p.netId()));
        const t = w.now();
        var n: i32 = 0;
        for (w.events) |*e| {
            if (e.kind != c.HE_BELEIDIGUNG) continue;
            if (e.kind_data.insult.insulter != me and e.kind_data.insult.insulted != me) continue;
            for (w.events) |*q| {
                if (q.kind == c.HE_BELEIDIGUNG_MSG and q.kind_data.duel_challenge.insult == e.id) endNow(q, t);
            }
            endNow(e, t);
            n += 1;
        }
        return n;
    }

    fn endNow(e: *the_world.Event, t: Time) void {
        (Event{ .raw = e }).endNow(t);
    }

    /// The game clock, the same on every machine: a command reads it at its arrival.
    pub fn now(w: World) Time {
        return if (w.clock) |t| .of(t.*) else .{ .year = 0, .hour = 0, .min = 0, .sec = 0 };
    }

    pub fn object(w: World, id: ObjectId) ?Object {
        // as f3gmt.c gm_FindById finds an object; a free record's prototype (AIOBJ.proto) is 0
        for (w.objects) |*o| {
            if (o.proto != 0 and o.obj_id == @backingInt(id)) return .{ .raw = o };
        }
        return null;
    }

    pub fn isCart(w: World, o: Object) bool {
        // as gm_Query's criterion 4 (f3gmt.c gm_QueryNext): ai_ObjProtos[id].type
        if (o.raw.proto >= w.object_types.len) return false;
        return w.object_types[o.raw.proto].type == c.AI_GOODS_CART;
    }

    pub fn objectOwner(w: World, o: Object) ?CharId {
        // as f3gmt.c gm_ObjectOwnerNo; AIOBJ.belongsTo is a character's netId or a building's id
        const holder = o.raw.belongs_to;
        if (w.charWithNetId(holder)) |ch| return CharId.of(ch.id);
        const b = w.building(@fromBackingInt(holder)) orelse return null;
        return b.owner();
    }

    fn charWithNetId(w: World, net_id: i32) ?*const the_world.Character {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) != null and ch.net_id == @as(u32, @bitCast(net_id))) return ch;
        }
        return null;
    }

    pub fn isStore(w: World, o: Object) bool {
        // the kinds the transport window finds a room's store by (lcdom.c ai_TransportWindow, gm_Query's criterion 4)
        if (o.raw.proto >= w.object_types.len) return false;
        const kind = w.object_types[o.raw.proto].type;
        return kind == c.AI_GOODS_PRODUCTION_STORE or kind == c.AI_GOODS_STORE;
    }

    /// The object whose list holds o (AIOBJ.heldBy); null when a character or a building holds it.
    pub fn objectHolder(w: World, o: Object) ?Object {
        // f3gmt.c gm_FindById looks an id up among the characters' netIds first, then the buildings, then the objects
        const id = o.raw.held_by;
        if (w.charWithNetId(id) != null or w.building(@fromBackingInt(id)) != null) return null;
        return w.object(@fromBackingInt(id));
    }

    /// The building that holds o, through the objects holding it in turn.
    pub fn objectBuilding(w: World, o: Object) ?Building {
        // as f3gmt.c gm_ObjectBuilding; the bound only stops a list that holds itself
        var at = o;
        for (0..w.objects.len) |_| {
            const id = at.raw.held_by;
            if (w.charWithNetId(id) != null) return null;
            if (w.building(@fromBackingInt(id))) |b| return b;
            at = w.object(@fromBackingInt(id)) orelse return null;
        }
        return null;
    }

    /// Whether the player works the building: the bit GM_PERM_WORK of f3gmt.c gm_PermissionBits (svgrave.c
    /// ai_PermissionBits1d for gt_FRIEDHOF), which only an owner gets. Left out: the grant to an office holder in
    /// the classes gt_PERSONALWOHNUNG, gt_BRUNNEN, gt_RATHAUS and the guild houses, none of whose types holds a store
    /// (A_Geb.dat), and gm_AllowAll, which nothing sets.
    pub fn worksBuilding(w: World, b: Building, p: Player) bool {
        if (!b.isOwnedBy(p) or b.raw.type >= w.building_types.len) return false;
        const t = &w.building_types[b.raw.type];
        return switch (t.kind) {
            c.gt_WOHNUNG,
            c.gt_GEFAENGNIS,
            c.gt_WALDSTUECK,
            c.gt_STEINBRUCH,
            c.gt_MINE,
            c.gt_RICHTPLATZ,
            c.gt_DOMIZIL,
            c.gt_ZIGEUNERLAGER,
            c.gt_STATUE,
            => true,
            c.gt_DIEBESGILDE,
            c.gt_GELDLEIHE,
            c.gt_KIRCHE,
            c.gt_KRAEUTERLADEN,
            c.gt_LAGERHAUS,
            c.gt_PARFUMERIE,
            c.gt_RAEUBERLAGER,
            c.gt_SCHMIEDE,
            c.gt_STADTWACHE,
            c.gt_STEINMETZ,
            c.gt_TISCHLER,
            c.gt_WIRTSHAUS,
            c.gt_FRIEDHOF,
            c.gt_SCHNEIDEREI,
            => w.holdsJobOf(t, p),
            else => false,
        };
    }

    fn holdsJobOf(w: World, t: *const the_world.proto.BuildingProto, p: Player) bool {
        // gm_PermissionBits: gm_TitleJob(p, gm_BuildingJob(class)) among the type's jobs, up to the first 0
        const group = if (t.kind < w.building_jobs.len) w.building_jobs[t.kind] else 0;
        const job = w.titleJob(p, group);
        for (t.jobs) |j| {
            if (j == 0) break;
            if (j == job) return true;
        }
        return false;
    }

    /// The title p holds in the profession: its job when that is of the group, else its player record's of the group.
    pub fn heldTitle(w: World, p: Player, prof: Profession) Title {
        return @fromBackingInt(w.titleJob(p, prof.group));
    }

    fn titleJob(w: World, p: Player, group: u8) u8 {
        // as f3gmt.c gm_TitleJob: the current job when it is of the group, else the player record's of the group
        const job = p.raw.profession_title;
        if (w.titleGroup(job) == group) return job;
        const rec = w.playerRecord(p) orelse return 0;
        return if (group < rec.job_by_group.len) rec.job_by_group[group] else 0;
    }

    fn titleGroup(w: World, job: u8) u8 {
        // as f3gmt.c gm_TitleGroup
        return if (job < w.title_groups.len) w.title_groups[job] else 0;
    }

    /// The title a newcomer to the profession gets; null for a group without titles.
    pub fn firstTitle(w: World, prof: Profession) ?Title {
        // as f3gmt.c gm_TitleNumber(group, GM_TITLE_FIRST_RANK): the group's last title number, which its switch and
        // the table gm_TitleGroups (gm_jobs.c) agree on for every profession
        var n = w.title_groups.len;
        while (n > 0) {
            n -= 1;
            if (w.title_groups[n] == prof.group) return @fromBackingInt(@intCast(n));
        }
        return null;
    }

    /// Gives p the job t as f3gmt.c gm_SetJob: a new job clears the days served; a player character's record keeps the
    /// job it leaves in that job's group and takes t in t's group when the group's slot is empty or t is lower.
    pub fn setJob(w: World, p: Player, t: Title) void {
        const n = @backingInt(t);
        const old = p.raw.profession_title;
        if (n != old) p.raw.job_days = 0;
        if (w.playerRecord(p)) |rec| {
            const slots = &rec.job_by_group;
            const left = w.titleGroup(old);
            if (left < slots.len) slots[left] = old;
            const k = w.titleGroup(n);
            if (k < slots.len and (n < slots[k] or slots[k] == 0)) slots[k] = n;
        }
        p.raw.profession_title = n;
    }

    /// null: p has no player record
    pub fn roundFigures(w: World, p: Player) ?RoundFigures {
        return .{ .raw = w.playerRecord(p) orelse return null };
    }

    fn playerRecord(w: World, p: Player) ?*the_world.PlayerRecord {
        // as f3gmt.c gm_PlayerRecord
        const kind = std.enums.fromInt(CharKind, p.raw.kind) orelse return null;
        if (!kind.isPlayerCharacter() or p.raw.family_id & c.AI_PLAYER_RECORD == 0) return null;
        const slot = p.raw.family_id & @as(u16, c.AI_PLAYER_RECORD_SLOT);
        return if (slot < w.player_records.len) &w.player_records[slot] else null;
    }

    pub fn player(w: World, net_id: NetId) ?Player {
        for (w.chars) |*ch| {
            if (CharId.of(ch.id) == null or ch.net_id != @backingInt(net_id)) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.isHuman()) return .{ .raw = ch };
        }
        return null;
    }

    pub fn crestBearer(w: World, v: Crest, p: Player) ?CharId {
        // as lcdom.c ai_ChooseCoatOfArms disables a crest
        for (w.chars) |*ch| {
            const id = CharId.of(ch.id) orelse continue;
            if (id == p.id() or ch.crest_picture != v.picture()) continue;
            const kind = std.enums.fromInt(CharKind, ch.kind) orelse continue;
            if (kind.isPlayerCharacter()) return id;
        }
        return null;
    }
};

test "game: ai_Chars, ai_Buildings and ai_Objects" {
    const w = World.game();
    try std.testing.expectEqual(@as([*]the_world.Building, the_world.buildings), w.buildings.ptr);
    try std.testing.expectEqual(@as(usize, max_buildings), w.buildings.len);
    try std.testing.expectEqual(@as([*]the_world.Character, the_world.chars), w.chars.ptr);
    try std.testing.expectEqual(@as(usize, max_chars), w.chars.len);
    try std.testing.expectEqual(@as(usize, building_types), w.building_types.len);
    try std.testing.expectEqual(@as([*]the_world.Object, the_world.objects), w.objects.ptr);
    try std.testing.expectEqual(@as(usize, max_objects), w.objects.len);
    try std.testing.expectEqual(@as([*]c.AIOBJLINKS, &c.ai_ObjectLinks), w.object_links.ptr);
    try std.testing.expectEqual(@as(usize, max_objects), w.object_links.len);
    try std.testing.expectEqual(@as(usize, object_types), w.object_types.len);
    try std.testing.expectEqual(@as(usize, c.AI_PLAYER_RECORDS), w.player_records.len);
    try std.testing.expectEqual(@as(usize, c.GM_TITLES), w.title_groups.len);
    try std.testing.expectEqual(@as(usize, c.GM_BUILDING_CLASSES), w.building_jobs.len);
}

test "inventory: a used character's of any kind; town; assignBuilding" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 77);
    try std.testing.expectEqual(null, t.world().town());
    const town = t.addTown(2, 78);
    const w = t.world();
    try std.testing.expectEqual(@as(?CharId, town), w.town());
    try std.testing.expectEqual(p.raw, w.inventory(p.id()).?.player.raw);
    try std.testing.expectEqual(&t.chars[2], w.inventory(town).?.player.raw);
    try std.testing.expectEqual(null, w.inventory(@fromBackingInt(@intCast(3))));
    try std.testing.expectEqual(null, w.inventory(.none));
    const b = t.addBuilding(0, 420, p.id(), 100, 2);
    w.assignBuilding(b, town, town);
    try std.testing.expectEqual(@as(?CharId, town), b.owner());
    try std.testing.expectEqual(@as(?CharId, town), b.master());
}

test "budgetMoney: the budget times the currency's rate, none without a rate" {
    var t: TestWorld = .{};
    var w = t.world();
    const most = MasterBudget.clamp(std.math.maxInt(i32));
    try std.testing.expectEqual(@as(u16, MasterBudget.max), most.units);
    try std.testing.expectEqual(@as(u16, MasterBudget.min), MasterBudget.clamp(std.math.minInt(i32)).units);
    try std.testing.expectEqual(MasterBudget.max * TestWorld.currency_rate, w.budgetMoney(most).?.units);
    w.currency_rate = 0;
    try std.testing.expectEqual(null, w.budgetMoney(most));
}

test "currencyRate: the table's by the currency, none outside it" {
    try std.testing.expectEqual(c.gm_CurrencyRates[0], World.currencyRate(c.GM_CURRENCY_FIRST));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(c.GM_CURRENCY_FIRST - 1));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(c.GM_CURRENCY_FIRST + c.GM_CURRENCIES));
    try std.testing.expectEqual(@as(i32, 0), World.currencyRate(0));
}
