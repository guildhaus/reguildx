//! The World: the state every machine of a game computes alike (docs/world.md), as Zig records. C sees them through
//! the header the build writes from these types (c_header.zig, `world.h`), and declares none of them itself. A
//! record holds no pointer: a reference to another World record is a Ref (ref.zig), anything else a machine keeps
//! for a record lives in a table of its own outside the World.

const std = @import("std");
const c_header = @import("c_header.zig");
const layout = @import("layout.zig");
const storage = @import("storage.zig");
const ref = @import("ref.zig");
const reflect = @import("reflect.zig");
pub const save = @import("save.zig");

pub const Ref = ref.Ref;
pub const nextGeneration = ref.nextGeneration;
pub const Global = c_header.Global;

pub const Clock = @import("clock.zig").Clock;
pub const weather = @import("weather.zig");
pub const cannon = @import("cannon.zig");
pub const relation = @import("relation.zig");
pub const setting = @import("setting.zig");
pub const mission = @import("mission.zig");
pub const Ids = @import("ids.zig").Ids;
pub const CandidateWalk = @import("candidate_walk.zig").CandidateWalk;
pub const simrng = @import("simrng.zig");
pub const graveyard = @import("graveyard.zig");
pub const office = @import("office.zig");
pub const player_record = @import("player_record.zig");
pub const PlayerRecord = player_record.PlayerRecord;
pub const Office = office.Office;
pub const plant = @import("plant.zig");
pub const PlantMap = plant.PlantMap;
pub const alchemist = @import("alchemist.zig");
pub const Alchemist = alchemist.Alchemist;
pub const route = @import("route.zig");
pub const event = @import("event.zig");
pub const Event = event.Event;
pub const Route = route.Route;
pub const building = @import("building.zig");
pub const Building = building.Building;
pub const object = @import("object.zig");
pub const Object = object.Object;
pub const crime = @import("crime.zig");
pub const Crime = crime.Crime;
pub const market = @import("market.zig");
pub const Market = market.Market;
pub const party = @import("party.zig");
pub const Party = party.Party;
pub const town = @import("town.zig");
pub const Town = town.Town;
pub const history = @import("history.zig");
pub const statistics = @import("statistics.zig");
pub const proto = @import("proto.zig");
pub const action = @import("action.zig");
pub const character = @import("character.zig");
pub const Character = character.Character;
pub const Action = action.Action;
pub const fight = @import("fight.zig");
pub const body = @import("body.zig");
pub const Body = body.Body;
pub const anim_clock = @import("anim_clock.zig");
pub const motion = @import("motion.zig");
pub const ap_event = @import("ap_event.zig");
pub const site = @import("site.zig");
pub const animal = @import("animal.zig");
/// a global of the World, by its name: writable, the simulation's only (docs/world.md, the fence)
pub const get = storage.get;

/// a global of the World, read only: the code outside the simulation reads it so (src/zig/world_rules.zig)
pub fn read(comptime g: Global) *const g.T {
    return storage.get(g);
}

/// the player indexes of a network game (aishared.h AI_HOME_SLOTS)
pub const home_slots = 8;
/// the avatars, the characters the graveyard raises (gv.h GV_AVATARS)
pub const avatar_count = 0x20;
/// the laws (gv_types.h GV_DECISIONS)
pub const law_count = 0x1d;
/// the town guards (ai.h AI_GUARDS)
pub const guard_count = 8;
/// the slots of evt_Scripts (evt.c)
pub const script_count = 128;
/// a place in ai_Chars that names no character
pub const no_char: i32 = -1;
const no_guards: [guard_count]i32 = @splat(no_char);

/// The World's globals by their C names, in the header's order.
pub const globals = [_]Global{
    .{ .c_name = "ai_Clock", .T = Clock },
    .{ .c_name = "ai_Ids", .T = Ids },
    .{ .c_name = "simrng_Generators", .T = simrng.Generators },
    .{ .c_name = "ahm_CandidateWalk", .T = CandidateWalk },
    .{ .c_name = "amt_Offices", .T = [office.count]Office },
    .{ .c_name = "gv_Yards", .T = [graveyard.yard_count]graveyard.Yard },
    .{ .c_name = "gv_Entries", .T = [graveyard.yard_count * graveyard.entries_per_yard]graveyard.Entry },
    .{ .c_name = "gv_Graves", .T = [graveyard.yard_count * graveyard.graves_per_yard]graveyard.Grave },
    .{ .c_name = "gm_PlayerRecords", .T = [player_record.count]player_record.PlayerRecord },
    .{ .c_name = "gm_PlantMaps", .T = [plant.map_count]PlantMap },
    .{ .c_name = "ahm_Alchemists", .T = [alchemist.count]Alchemist },
    .{ .c_name = "rt_Routes", .T = [route.count]Route },
    .{ .c_name = "he_Evts", .T = [event.shared_count]Event },
    .{ .c_name = "ai_Chars", .T = [character.count]Character },
    .{ .c_name = "ai_Buildings", .T = [building.count]Building },
    .{ .c_name = "ai_Objects", .T = [object.count]Object },
    .{ .c_name = "ai_Crimes", .T = [crime.count]Crime },
    .{ .c_name = "ai_Evidence", .T = [crime.evidence_count]crime.Evidence },
    .{ .c_name = "gm_Markets", .T = [market.count]Market },
    .{ .c_name = "cm_Parties", .T = [party.count]Party },
    .{ .c_name = "cm_PartyRuns", .T = [party.count]party.Run },
    .{ .c_name = "cm_FightStores", .T = [fight.store_count]fight.Fight },
    .{ .c_name = "cm_FightOutcomes", .T = [party.count]fight.Outcome },
    // the slot a new fight looks for a free one from (cmfight.c cm_FightFreeSlot)
    .{ .c_name = "cm_FightNext", .T = i32 },
    // the first character the goods reserves' walk checks next (lcdom.c lc_UpdateGoodsReserves)
    .{ .c_name = "lc_ReserveCursor", .T = i32 },
    // the missions' seed, the host's (cm.c CMSYS_MISSION_SEED)
    .{ .c_name = "ai_nSeedMission", .T = u32 },
    // each player index's human character, its netId, -1 unknown (aishared.c)
    .{ .c_name = "ai_HomeChars", .T = [home_slots]i32 },
    // 1 from the round's start until the next minute makes the day's town routines (he.c he_MakeTownDay)
    .{ .c_name = "he_TownDayDue", .T = i32 },
    // the sex of the applicants' event's next new applicant, AMT_FLIP_DRAW: drawn (amt.c amt_CreateApplicant)
    .{ .c_name = "amt_Flip", .T = i32 },
    .{ .c_name = "ai_UpdateInfo", .T = character.UpdateCycle },
    // the game's ticks (tb.c tb_Run): the time stamps in the records count them
    .{ .c_name = "tb_GameTicks", .T = u32 },
    // the characters alive (gm_CreateCharacter counts them up, gm_DeleteCharacter down)
    .{ .c_name = "ai_CharCount", .T = i32 },
    // the home town's slot of ai_Towns: its currency, laws and goods; set only by a load
    .{ .c_name = "ai_TownSlot", .T = u8 },
    // the netId of the player whose mission is done and whose choice of the next the game waits for
    .{ .c_name = "ai_MissionPartner", .T = i32, .initial = &mission.no_partner },
    .{ .c_name = "he_ApEvents", .T = [ap_event.count]ap_event.ApEvent },
    .{ .c_name = "ai_BuildSiteCount", .T = i32 },
    .{ .c_name = "ai_BuildSites", .T = [site.count]site.BuildSite },
    // by the avatar's place in gv.c's gv_Avatars, 1 once a character was made from it (gv_AllocAvatar)
    .{ .c_name = "gv_AvatarsUsed", .T = [avatar_count]u8 },
    // each law's current value, by the law's place in gs.c's gv_Decisions (the laws' rules, Assets)
    .{ .c_name = "gv_LawValues", .T = [law_count]i32 },
    // the animals (anm.c): their generator, whether it was seeded, their clock (anm_Update's steps) and the clock of
    // the last spawn try, their count, the one stepped next, their records and whether those are in use (anm_Alloc
    // .. anm_Free)
    .{ .c_name = "anm_Rng", .T = u32 },
    .{ .c_name = "anm_Seeded", .T = i32 },
    .{ .c_name = "anm_Clock", .T = u32 },
    .{ .c_name = "anm_LastSpawn", .T = u32 },
    .{ .c_name = "anm_NAnimals", .T = i32 },
    .{ .c_name = "anm_NextAnimal", .T = i32 },
    .{ .c_name = "anm_Animals", .T = [animal.count]animal.Animal },
    .{ .c_name = "anm_Live", .T = i32 },
    // the town's character "STADT", the two judges and the town guards by their places in ai_Chars, no_char none: a
    // dead one keeps his place (ai.h ai_TownChar, ai_JudgeCatholic, ai_JudgeProtestant, ai_Guard)
    .{ .c_name = "ai_TownCharIndex", .T = i32, .initial = &no_char },
    .{ .c_name = "ai_JudgeCatholicIndex", .T = i32, .initial = &no_char },
    .{ .c_name = "ai_JudgeProtestantIndex", .T = i32, .initial = &no_char },
    .{ .c_name = "ai_GuardIndices", .T = [guard_count]i32, .initial = &no_guards },
    // the scripts every machine runs alike (evt.c evt_Share) by their slots of evt_Scripts, which differ between the
    // machines, each of which loads its own scripts beside them: whether the slot's script is shared, and its
    // generator; and evt_Share's calls since the game began, the salt of each seed. The save and netsum take them by
    // the scripts' ids (ls.c ls_WriteScripts, evt.c evt_SharedDigest)
    .{ .c_name = "evt_Shared", .T = [script_count]u8 },
    .{ .c_name = "evt_SharedRng", .T = [script_count]u32 },
    .{ .c_name = "evt_SharedStarts", .T = u32 },
    .{ .c_name = "ai_Towns", .T = [town.count]Town },
    .{ .c_name = "hmt_CurrentPerson", .T = i32 },
    .{ .c_name = "hmt_Person", .T = i32 },
    .{ .c_name = "hmt_CurrentEvent", .T = i32 },
    .{ .c_name = "hmt_Event", .T = i32 },
    .{ .c_name = "hmt_PendingElection", .T = i32 },
    .{ .c_name = "hst_TextsOn", .T = u8 },
    .{ .c_name = "hst_Lists", .T = [history.list_count]history.List },
    .{ .c_name = "ai_Grid", .T = [statistics.grid_size][statistics.grid_size]statistics.GridCell },
    .{ .c_name = "ai_Rating", .T = f32 },
    .{ .c_name = "ai_RatingBase", .T = f32 },
    .{ .c_name = "ord_RatingRate", .T = f32 },
    .{ .c_name = "ord_SkillAverages", .T = [statistics.rated_skills]i8 },
    .{ .c_name = "ord_StatisticsInfo", .T = statistics.Statistics },
    .{ .c_name = "ord_StatisticsClock", .T = Clock },
    .{ .c_name = "ord_StatisticsHistory", .T = [statistics.rounds]statistics.Round },
    .{ .c_name = "ord_Disasters", .T = statistics.Disasters },
    .{ .c_name = "gm_IncomeHistory", .T = [statistics.income_sums][statistics.income_row]i32 },
    .{ .c_name = "sv_WinterWeather", .T = i32 },
    .{ .c_name = "sv_Weather", .T = weather.Weather },
    .{ .c_name = "ai_Wind", .T = weather.Wind },
    .{ .c_name = "ai_CannonShot", .T = cannon.AimedShot },
    .{ .c_name = "gv_CannonSlots", .T = [cannon.slot_count]cannon.EffectSlot },
    .{ .c_name = "gv_CannonClock", .T = Clock },
    .{ .c_name = "ai_Opinions", .T = relation.Table },
    .{ .c_name = "ai_OpinionMemory", .T = relation.Table },
    .{ .c_name = "ai_Settings", .T = [setting.count]setting.ProductionSetting },
    .{ .c_name = "ai_Missions", .T = [mission.count]mission.Mission },
    .{ .c_name = "ai_MissionMode", .T = i8, .initial = &mission.unchosen },
    .{ .c_name = "ch_Bodies", .T = [body.shared_count]Body },
    .{ .c_name = "ch_Queue", .T = [action.count]Action },
    .{ .c_name = "ch_WalkPaths", .T = [action.path_count]action.WalkPath },
    // the Assets the records name by index and the prices Derived from them: beside the World, not of it
    .{ .c_name = "ai_ObjProtos", .T = [proto.object_count]proto.ObjectProto, .c_const = true },
    .{ .c_name = "ai_BldProtos", .T = [proto.building_count]proto.BuildingProto, .c_const = true },
    .{ .c_name = "ai_ObjPrices", .T = [proto.object_count]proto.ObjectPrice, .unguarded = true },
    // the events of each machine's own kinds (View), whose slots follow the shared kinds' (he_EventAt)
    .{ .c_name = "he_LocalEvts", .T = [event.local_count]Event, .unguarded = true, .continues = "he_Evts" },
    // each machine's own bodies (View), whose slots follow the shared ones' (ch_BodyAt)
    .{ .c_name = "ch_LocalBodies", .T = [body.local_count]Body, .unguarded = true, .continues = "ch_Bodies" },
    // the presentation's actions' walk paths (View), whose slots follow the shared ones' (ch_WalkPathAt)
    .{
        .c_name = "ch_LocalWalkPaths",
        .T = [action.local_path_count]action.WalkPath,
        .unguarded = true,
        .continues = "ch_WalkPaths",
    },
};

pub const clock = get(global("ai_Clock"));
pub const ids = get(global("ai_Ids"));
pub const generators = get(global("simrng_Generators"));
pub const offices = get(global("amt_Offices"));
pub const player_records = get(global("gm_PlayerRecords"));
pub const plant_maps = get(global("gm_PlantMaps"));
pub const alchemists = get(global("ahm_Alchemists"));
pub const routes = get(global("rt_Routes"));
pub const settings = get(global("ai_Settings"));
pub const events = get(global("he_Evts"));
pub const local_events = get(global("he_LocalEvts"));
pub const chars = get(global("ai_Chars"));
pub const buildings = get(global("ai_Buildings"));
pub const objects = get(global("ai_Objects"));
pub const crimes = get(global("ai_Crimes"));
pub const evidence = get(global("ai_Evidence"));
pub const markets = get(global("gm_Markets"));
pub const parties = get(global("cm_Parties"));
pub const towns = get(global("ai_Towns"));
pub const obj_protos = get(global("ai_ObjProtos"));
pub const bld_protos = get(global("ai_BldProtos"));
pub const actions = get(global("ch_Queue"));
pub const missions = get(global("ai_Missions"));
pub const mission_mode = get(global("ai_MissionMode"));

/// the global named c_name
pub fn global(comptime c_name: []const u8) Global {
    @setEvalBranchQuota(10 * globals.len * 100);
    for (globals) |g| if (comptime std.mem.eql(u8, g.c_name, c_name)) return g;
    @compileError("the World has no global " ++ c_name);
}

/// Defines the globals: once in the game, by the object that holds the World (src/zig/sim/sim_c.zig); the guarded
/// ones' storage is C's (src/worldguard.c).
pub fn exportGlobals() void {
    storage.exportUnguarded(&globals);
}

/// Sets the guarded globals' starts (storage.zig setStarts).
pub fn setStarts() void {
    storage.setStarts(&globals);
}

/// Defines every global: the sim's tests, which link no C storage.
pub fn exportAllGlobals() void {
    storage.exportAll(&globals);
}

/// the most values of a netsum row of a record of type T
pub const valueCount = reflect.valueCount;

/// Puts the record rec into a netsum row (reflect.zig).
pub fn putNetsumRow(row: anytype, comptime T: type, rec: *const T) void {
    reflect.putRecord(row, &globals, T, rec);
}

/// putNetsumRow with each field's name after prefix, for a record that shares its row with others
pub fn putNetsumRowAs(row: anytype, comptime T: type, rec: *const T, comptime prefix: []const u8) void {
    reflect.putRecordAs(row, &globals, T, rec, prefix);
}

/// Puts global g into a netsum row: a single record's fields by their names after prefix, another value (a number, a
/// table) by the name prefix.
pub fn putNetsumGlobal(row: anytype, comptime g: Global, comptime prefix: []const u8) void {
    if (@typeInfo(g.T) == .@"struct")
        reflect.putRecordAs(row, &globals, g.T, get(g), prefix)
    else
        reflect.putValueAs(row, &globals, g.T, get(g), prefix);
}

pub fn writeHeader(w: *std.Io.Writer) std.Io.Writer.Error!void {
    try c_header.write(w, "src/zig/world/", &globals);
}

comptime {
    for (globals) |g| layout.check(g.T);
}

test {
    _ = c_header;
    _ = layout;
    _ = ref;
    _ = reflect;
    _ = save;
    _ = simrng;
    _ = proto;
    _ = action;
    _ = body;
    _ = anim_clock;
    _ = motion;
    _ = character;
    _ = fight;
}
