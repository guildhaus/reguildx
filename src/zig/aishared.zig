//! The tools of phase 3, the AI on every machine (docs/zig-server.md): what of them is plain rule, for
//! src/aishared.c and src/cm.c through aishared_c.zig (include/aishared.h).
//!
//! - The home machine's remap: a character's home is a player index (its netId share, or its human owner's); one
//!   that left the game is replaced by the first that is still in it, which every game names alike.
//! - What a send does inside a shared region (cm.c cm_QueueSend): the message classes of the plan's map. A message
//!   whose handler changes plain state, answers or presents is applied in place on every machine; one that makes or
//!   changes an event, a party or a fight (class c) exists on one machine's word until phases 4 and 5, so in a region
//!   it is refused (it must go from the home machine, cm_HomeBegin); the session's own messages have no place in the
//!   AI.
//! - Which actions are carried out in the character pass's region on every machine (phase 3d, a group of actions
//!   per step), and which still on their character's home machine.

const std = @import("std");
const frame = @import("server/frame.zig");

/// the player index that runs a home `slot` now: the slot itself while it plays, else the first index below
/// `players` that is not in `left` (bit k: player k left); the slot itself when every one left (nobody runs it)
pub fn liveSlot(slot: u8, players: u8, left: u32) u8 {
    if (players == 0) return 0;
    if (!gone(slot, left)) return slot;
    var k: u8 = 0;
    while (k < players) : (k += 1) {
        if (!gone(k, left)) return k;
    }
    return slot;
}

fn gone(k: u8, left: u32) bool {
    return k < 32 and (left >> @intCast(k)) & 1 != 0;
}

pub const SendClass = enum(c_int) {
    /// plain state, a reply or presentation: its handler runs in place, as another machine's message
    in_place = 0,
    group_begin = 1,
    group_end = 2,
    /// class c: an event, a party or a fight; refused in a region
    event = 3,
    /// the session's and the lobby's messages and the server's own
    session = 4,
};

pub fn sendClass(t: frame.Type) SendClass {
    return switch (t) {
        .group_begin => .group_begin,
        .group_end => .group_end,
        .long_message,
        .set_he,
        .change_player_he,
        .cut_info,
        .new_party,
        .alloc_cutscene,
        .add_party_member,
        .leave_party,
        .cut_entry,
        .cut_entry_update,
        .damage,
        .fight_command,
        .message_record,
        .cancel_party,
        .cutscene_ready,
        .grave_order,
        .grave_move,
        .raise_dead,
        .shots,
        => .event,
        .none,
        .group_ok,
        .refused,
        .hello,
        .netflags,
        .split,
        .load_size,
        .load_block,
        .time,
        .game_over,
        .sys,
        .chat,
        .lobby,
        => .session,
        .create_building,
        .create_character,
        .create_named_character,
        .take_over_character,
        .delete_object,
        .move_goods,
        .move_goods_unchecked,
        .sell_objekt,
        .make_goods,
        .move_object,
        .remove_goods,
        .create_object,
        .field_deltas,
        .field_values,
        .mood_deltas,
        .set_field,
        .float_delta,
        .relations,
        .kill_character,
        .add_straftat,
        .retire_crime,
        .proof_executed,
        .drop_evidence,
        .remove_owned,
        .set_plant,
        .create_sermon,
        .chr_walk_to,
        .chr_walk_to_dummy,
        .chr_move_to_universe,
        .chr_stop,
        .chr_set_pos,
        .cart_state,
        .place_on_stage,
        .chr_goto_building,
        .chr_use_gates,
        .chr_anim,
        .ownership,
        .set_home,
        .geb_upgrade,
        .building_destroyed,
        .hand_over_crimes,
        .hire,
        .char_model,
        .goods_record,
        .goods_delta,
        .load_statistics,
        .update_smoke,
        .skills_changed,
        .application,
        .office_message,
        .decision_value,
        .set_job,
        .spawn_character,
        .free_object,
        .create_geb,
        .char_halt,
        .obj_cell,
        .walk_path,
        .dark_corner,
        .table_request,
        .chr_delete,
        .money_delta,
        .held_rounds,
        .office_swap,
        .add_skill,
        .spy_report,
        .create_alchemist,
        .alchemist_order,
        .master_change,
        .effect,
        .set_route,
        .clear_route,
        => .in_place,
        // no handler: the server drops it (frame.type_count)
        _ => .session,
    };
}

/// The AI's actions by their id (ai_Actions' records: amr_b.c ai_RegisterBaseActions, aip.c, am.c, am_grave.c), the
/// original's names in the comments.
pub const Action = enum(u8) {
    dummy_health = 0x01, // DummyUnversehrtheit
    dummy_job = 0x02, // DummyBeruf
    dummy_pleasure = 0x03, // DummyVergnuegen
    train_skill = 0x04, // Bildung
    train_job_skill = 0x05, // Bildung (Beruf)
    dummy_righteousness = 0x06, // DummyRechtschaffenheit
    dummy_safety = 0x07, // DummySicherheit
    dummy_procreation = 0x08, // DummyFortpflanzung
    bribe = 0x09, // Bestechung
    apply_for_office = 0x0a, // Amtsbewerbung
    produce_good = 0x0b, // Objekt kaufen
    buy_market_object = 0x0c, // Objekt Kaufen (Markt)
    buy_object_ap = 0x0d, // Objekt kaufen (AP)
    buy_room = 0x0e, // Raum kaufen
    repair_building = 0x0f, // Repair Building
    buy_residence = 0x10, // Wohnsitz kaufen
    build_residence = 0x11, // Wohnsitz bauen
    upgrade_residence_credits = 0x12, // Wohnsitz upgraden (Credits)
    build_business = 0x13, // Betrieb bauen
    upgrade_business_ap = 0x14, // Betrieb upgraden (AP)
    upgrade_business_credits = 0x15, // Betrieb upgraden (Credits)
    visit_medicus = 0x16, // Medicus ausfsuchen
    sabotage = 0x17, // Sabotieren
    beat_up = 0x18, // Verpruegeln
    citizenship = 0x19, // Buergerrecht
    save_aps = 0x1a, // ApsSparen
    use_military_object = 0x1b, // UseObject (Military)
    use_reputation_object = 0x1c, // UseObject (Ansehen)
    use_aps_object = 0x1d, // UseObject (APS)
    use_education_object = 0x1e, // UseObject (Bildung)
    use_health_object = 0x1f, // UseObject (Unversehrtheit)
    use_dynasty_object = 0x20, // UseObject (Dynastie)
    use_mean_object = 0x21, // UseObject (Gemeinheit)
    use_safety_object = 0x22, // UseObject (Sicherheit)
    use_perfume = 0x23, // Use Parfuem
    use_potion = 0x24, // Use Trank
    spy = 0x25, // Spionage
    buy_indulgence = 0x26, // Ablass Kaufen
    use_office = 0x27, // UseAmt
    threaten = 0x28, // Drohen
    pamphlets = 0x29, // Pamphlete
    denounce = 0x2a, // Anschwaerzen
    insult = 0x2b, // Beleidigen
    blackmail = 0x2c, // Erpressen
    use_privileges = 0x2d, // UsePrivs
    mayor = 0x2e, // Buergermeister
    master_builder = 0x2f, // Baumeister
    mayor_upgrade = 0x30, // Buergermeister upgrade
    mayor_town_hall = 0x31, // Buergermeister Rathaus
    dark_corner = 0x32, // Dunkle Ecke
    take_credit = 0x33, // Kredit Nehmen
    change_profession = 0x34, // Change Profession
    stammtisch = 0x35, // Stammtisch
    price_manipulation = 0x36, // Zunft Preismanipulation
    guild_riot = 0x37, // Zunft Aufruhr
    guild_level3 = 0x38, // Zunft Level 3
    upgrade_guild = 0x39, // Upgrade Zunft
    apprenticeship = 0x3a, // Berufsausbildung
    study = 0x3b, // Studium
    mayor_prison = 0x3c, // Buergermeister Kerker
    graveyard_owner = 0x3d, // Graveyard Owner
    handle_grave = 0x3e, // Handle Grave
    seance = 0x3f, // Use Seance
    build_domicile = 0x40, // Build Domizil
    secret_room = 0x41, // UseSecretRoom
    cannon_tower = 0x42, // UseCannonTower
    build_sculpture = 0x43, // BuildSculpture
    blood_feud = 0x44, // Blutrache
    curse = 0x45, // Verfluchen
    theatre = 0x46, // Theater
    honour = 0x47, // Ehrerbietung
    alchemy_items = 0x48, // UseAlchemistryItems
    _,
};

/// Where an action is carried out (amr_b.c ai_ExecuteAction, after the choice in ai.c ai_MasterUpdate): on its
/// character's home machine, on rand() and sending, or, from the step of phase 3d that moved it, in the character
/// pass's shared region on every machine.
pub const ExecStep = enum(u8) {
    home,
    /// 3d.1: the executes with no effect of their own, so only ai_ExecuteAction's need block and partner field
    needs,
    /// 3d.2: the social and family actions: the visits (courting, accusing, intimidating, blackmailing, insulting) and
    /// the gypsy camp's (blood feud, curse, theatre, homage); their events go from the home machine
    social,
    /// 3d.3: the careers: the skills' training, the citizenship, the change of profession, the apprenticeship and the
    /// study; their events (the training, the title news, the construction, the course) go from the home machine
    careers,
    /// 3d.4: the offices: the application, the office privileges (laws, dismissals, the seat swap, the hearings and
    /// interrogations, the miracle, ...) and the guild house's powers; their events go from the home machine
    offices,
    /// 3d.5: buildings and money: buying, building and upgrading residences, businesses and the town's buildings
    /// (the mayor's, the master builder's, the guild house's), the rooms and goods a building buys, the repair, the
    /// credit; a group that holds an event (an upgrade, a renovation, a construction, a sale, a credit) goes whole
    /// from the home machine
    buildings,
    /// 3d.6: crime: the bribe, sabotage, beating, spying, threats, pamphlets, denouncing and the dark corner; their
    /// events (and a group that holds one whole) go from the home machine
    crime,
};

pub fn execStep(a: Action) ExecStep {
    return switch (a) {
        .dummy_health,
        .dummy_job,
        .dummy_pleasure,
        .dummy_righteousness,
        .dummy_safety,
        .dummy_procreation,
        .save_aps,
        // a computer's visit is a query of its sickness (ord.c ord_MedicusOrder, kind 1): the cure is the player's
        // window alone
        .visit_medicus,
        // their execute returns 0 (the original's links them to one function that does, sv_ReturnZero), so the
        // tail sends the partner field's failure only
        .upgrade_residence_credits,
        .upgrade_business_credits,
        .mayor_upgrade,
        => .needs,
        // the visits (aip.c ai_CheckVisitAction: a computer's order handler of ord.c, kind 3, posts the visit's event
        // or pays): 0x2d's courting, accusing and intimidating, 0x2c's blackmail, 0x2b's insult. 0x27, the office
        // privileges of the same file's leisure table, is the offices' (3d.4)
        .insult,
        .blackmail,
        .use_privileges,
        // the gypsy camp's (aip.c ai_RegisterSocialActions)
        .blood_feud,
        .curse,
        .theatre,
        .honour,
        => .social,
        .train_skill,
        .train_job_skill,
        .citizenship,
        .change_profession,
        .apprenticeship,
        .study,
        => .careers,
        // an application is a group of one message, checked and applied in place (amt.c amt_ApplyForOffice)
        .apply_for_office,
        // the office privileges of aip.c's leisure table: a computer's order handler of ord.c, kind 3 or 4
        // (ai_CheckLeisureAction)
        .use_office,
        // the guild house's powers (amt.c amt_ExecutePriceMessage, ShareMessage, MayorPowerMessage): the riot is
        // the share message's, so it is here and not with the crimes (3d.6)
        .price_manipulation,
        .guild_riot,
        .guild_level3,
        => .offices,
        // a building's goods and rooms, the upgrades' sub-actions (ai_ChooseSubAction), applied in place (cm.c
        // cm_ExSellObjekt)
        .produce_good,
        .buy_room,
        .repair_building,
        .buy_residence,
        .build_residence,
        .build_business,
        .mayor,
        .master_builder,
        .mayor_town_hall,
        .take_credit,
        .upgrade_guild,
        .mayor_prison,
        .build_domicile,
        .build_sculpture,
        // their decide and execute return 0 (the original's links both to sv_ReturnZero)
        .buy_object_ap,
        .upgrade_business_ap,
        => .buildings,
        .bribe,
        .sabotage,
        .beat_up,
        .spy,
        .threaten,
        .pamphlets,
        .denounce,
        .dark_corner,
        => .crime,
        .buy_market_object,
        .use_military_object,
        .use_reputation_object,
        .use_aps_object,
        .use_education_object,
        .use_health_object,
        .use_dynasty_object,
        .use_mean_object,
        .use_safety_object,
        .use_perfume,
        .use_potion,
        .buy_indulgence,
        // the regulars' table goes with 3d.7 (decided)
        .stammtisch,
        .graveyard_owner,
        .handle_grave,
        .seance,
        .secret_room,
        .cannon_tower,
        .alchemy_items,
        => .home,
        // no action has the id: ai_ExecuteAction finds no execute
        _ => .home,
    };
}

const testing = std.testing;

test "a home slot that plays runs itself; one that left falls to the first index still playing" {
    try testing.expectEqual(2, liveSlot(2, 3, 0));
    try testing.expectEqual(0, liveSlot(2, 3, 0b100));
    try testing.expectEqual(1, liveSlot(0, 3, 0b001));
    try testing.expectEqual(2, liveSlot(1, 3, 0b011));
    // nobody left to run it, and no players at all
    try testing.expectEqual(1, liveSlot(1, 2, 0b11));
    try testing.expectEqual(0, liveSlot(0, 0, 0));
    // a single player's game: index 0
    try testing.expectEqual(0, liveSlot(0, 1, 0));
}

test "every type with a handler has a class, the events and the session's apart from the in-place ones" {
    try testing.expectEqual(SendClass.event, sendClass(.long_message));
    try testing.expectEqual(SendClass.event, sendClass(.set_he));
    try testing.expectEqual(SendClass.event, sendClass(.grave_order));
    try testing.expectEqual(SendClass.event, sendClass(.fight_command));
    try testing.expectEqual(SendClass.in_place, sendClass(.money_delta));
    try testing.expectEqual(SendClass.in_place, sendClass(.field_deltas));
    try testing.expectEqual(SendClass.in_place, sendClass(.hire));
    try testing.expectEqual(SendClass.session, sendClass(.sys));
    try testing.expectEqual(SendClass.session, sendClass(.time));
    try testing.expectEqual(SendClass.group_begin, sendClass(.group_begin));
    try testing.expectEqual(SendClass.session, sendClass(@fromBackingInt(@intCast(frame.type_count))));
    var named: usize = 0;
    for (0..frame.type_count) |t| {
        if (std.enums.tagName(frame.Type, @fromBackingInt(@intCast(t))) != null) named += 1;
    }
    try testing.expectEqual(frame.type_count, named);
}

test "the executes of 3d.1 to 3d.6 run in the region, every other action's on its home machine" {
    const needs = [_]u8{ 0x01, 0x02, 0x03, 0x06, 0x07, 0x08, 0x12, 0x15, 0x16, 0x1a, 0x30 };
    const social = [_]u8{ 0x2b, 0x2c, 0x2d, 0x44, 0x45, 0x46, 0x47 };
    const careers = [_]u8{ 0x04, 0x05, 0x19, 0x34, 0x3a, 0x3b };
    const offices = [_]u8{ 0x0a, 0x27, 0x36, 0x37, 0x38 };
    const buildings = [_]u8{
        0x0b, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x13, 0x14,
        0x2e, 0x2f, 0x31, 0x33, 0x39, 0x3c, 0x40, 0x43,
    };
    const crime = [_]u8{ 0x09, 0x17, 0x18, 0x25, 0x28, 0x29, 0x2a, 0x32 };
    for (0..256) |id| {
        const step = execStep(@fromBackingInt(@as(u8, @intCast(id))));
        const want: ExecStep = if (std.mem.indexOfScalar(u8, &needs, @intCast(id)) != null)
            .needs
        else if (std.mem.indexOfScalar(u8, &social, @intCast(id)) != null)
            .social
        else if (std.mem.indexOfScalar(u8, &careers, @intCast(id)) != null)
            .careers
        else if (std.mem.indexOfScalar(u8, &offices, @intCast(id)) != null)
            .offices
        else if (std.mem.indexOfScalar(u8, &buildings, @intCast(id)) != null)
            .buildings
        else if (std.mem.indexOfScalar(u8, &crime, @intCast(id)) != null)
            .crime
        else
            .home;
        try testing.expectEqual(want, step);
    }
}

test "every action id from 1 to 0x48 has a name, none other" {
    for (0..256) |id| {
        const named = std.enums.tagName(Action, @fromBackingInt(@as(u8, @intCast(id)))) != null;
        try testing.expectEqual(id >= 0x01 and id <= 0x48, named);
    }
}
