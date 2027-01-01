//! The AI on every machine (docs/simulation.md, the shared region): what of it is plain rule, for
//! src/aishared.c and src/cm.c through aishared_c.zig (include/aishared.h).
//!
//! - The home machine's remap: a character's home is a player index (its netId share, or its human owner's); one
//!   that left the game is replaced by the first that is still in it, which every game names alike.
//! - What a send does inside a shared region (cm.c cm_QueueSend): the message classes of the plan's map. A message
//!   whose handler changes plain state, answers or presents is applied in place on every machine, a party record's
//!   changes and a graveyard's orders too (their records are alike on every machine); one that makes or changes an
//!   event or a fight, or a cutscene's own (class c), exists on one machine's word, so in a region it is refused,
//!   unless it makes or changes an event of a shared kind
//!   (`shared_kinds`), which every machine runs alike; the session's own messages have no place in the AI, but for a
//!   party's postponement. Most plain state is applied by its sender's call, which makes no message; such a type's
//!   message in a region belongs to a held group, and one outside a group is refused.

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
    /// class c: an event, a fight or a cutscene's own; refused in a region
    event = 3,
    /// the session's and the lobby's messages, the server's own and the numbers nothing sends
    session = 4,
    /// plain state its sender applies in place by a call (src/cm.c cm_CallHere): a region holds its message only in
    /// a group; outside one the message means a sender that skipped its call, and it is refused
    by_call = 5,
};

/// The event kinds (include/ai_types.h HE_*) whose records are shared simulation (docs/events.md, the shared
/// events): every machine makes them from their message without copy marks and runs their handlers in the events'
/// region (he.c he_RunEvents, in the order of their ids), and their messages apply in place there. A kind joins by
/// its line here once its handlers read and write only what every machine has alike.
pub const shared_kinds = [_]u8{
    0x80, // HE_VERZOEGERUNG, the delay of the town offices' recalculation (he_person.c he_RunDelay)
    0x81, // HE_BEKEHRUNG, the conversion (he_person.c he_RunConversion)
    0x36, // HE_FEST_MSG, the feast invitation, a question (he_person.c he_RunFeastInvitation)
    0x63, // HE_SCHUTZGELD_MSG, the protection money's question (he_person.c he_RunProtectionAsk)
    0x66, // HE_SIM_UNFALL, the town's accident simulation (he_person.c he_RunAccidentSim)
    0x70, // HE_SIM_KRANKHEITEN, the town's disease simulation (he_person.c he_RunDiseaseSim)
    0x68, // HE_SIM_WIRTSHAUS, the town's inn simulation (he_person.c he_RunInnSim)
    0x71, // HE_DIE_PLAYER, a worker's death by accident or illness (he_c.c he_RunDiePlayer)
    0x72, // HE_KILL_PLAYER, a character's death (he_c.c he_RunKillPlayer)
    // a human's own events, one per human (he.c he_MakeHumanEvents)
    0x7c, // HE_TITEL_FRIST, the title period's check (he_c.c he_RunTitleDue)
    0x25, // HE_MEISTER_PRUEFUNG_MSG, the master exam's announcement, a question (he_c.c he_RunMasterExamNotice)
    0x42, // HE_RANDOM_EVENT, a random message of the day (he_person.c he_RunRandomMessage)
    0x4a, // HE_RANDOM_GESELLE, a random journeyman a random message sends (he_person.c he_RunGeselle)
    0x4c, // HE_MISSION_SUPERVISOR, the mission check (he_b.c he_RunMissionCheck)
    // the town's routines, one each for the town (he.c he_MakeTownDay)
    0x6d, // HE_SIM_EINWANDERUNG, the population (he_person.c he_RunPopulation)
    0x6b, // HE_BARDE, the bard (he_person.c he_RunBard)
    0x7a, // HE_SPAZIERGANG, the walks through town (he_person.c he_RunWalk)
    0x3a, // HE_SIM_PERSONAL, the daily routine (he_c.c he_RunRoutine)
    0x3b, // HE_MARKT_SUPERVISOR, the market supervisor (he_c.c he_RunMarketSupervisor)
    0xa6, // HE_STADTWACHE_STREIFE, the guard patrol of the town's carts (he_c.c he_RunPatrolEvent)
    0x73, // HE_NACHTWAECHTER, the night watchman (he_c.c he_RunNightWatch)
    // the town's and the history's events (the day's disaster, f3gm.c ord_UpdateMessageEvent; the yearly history's
    // text commands, hst.c)
    0x4e, // HE_EVT_GROSS_BRAND, the fire (he_c.c he_RunFire)
    0x4f, // HE_EVT_BRAND, a building's burning (he_c.c he_RunBurn)
    0x50, // HE_EVT_WIRBELSTURM, the storm (he_c.c he_RunStormEvent)
    0x51, // HE_EVT_RAUBRITTER, the robber knights' countdown (he_person.c he_RunRobberKnights)
    0x52, // HE_EVT_KOMMENTARE, the history's comment (he_person.c he_RunComment)
    0x53, // HE_EVT_STADTFEST, the town festival (he_person.c he_RunTownFestival)
    0x54, // HE_EVT_SPENDE, the donation, a question (he_person.c he_RunDonation)
    0x55, // HE_EVT_BETEILIGUNG_MSG, the investment offer, a question (he_person.c he_RunInvestmentOffer)
    0x56, // HE_EVT_BETEILIGUNG, the investment's return (he_person.c he_RunInvestmentReturn)
    0x57, // HE_EVT_SOELDNER_PLUENDERN, the mercenaries' plunder (he_person.c he_RunMercenaryPlunder)
    0x58, // HE_EVT_SOELDNER_MARODIEREN, the mercenaries' marauding (he_person.c he_RunMercenaryMarauding)
    0x59, // HE_EVT_PEST, the plague (he_person.c he_RunPlague)
    0x7d, // HE_AUFRUHR, the riot or uprising (he_person.c he_RunSixGroupEvent)
    0x7f, // HE_MEISTER_PRUEFUNG_ANGEBOT, the siege's exam offer (he_person.c he_RunExamOffer)
    0x7e, // HE_MEISTER_PRUEFUNG_FRAGE, the exam offer's question (he_person.c he_RunExamQuestion)
    // the town's daily affairs, posted in the day's turn (he.c he_DailyEventChecks)
    0x2b, // HE_GOTTESDIENST, a church's service (he_person.c he_RunChurchService)
    0x86, // HE_BEWERBER, the applicants for an office (he_person.c he_RunApplicants)
    0xa2, // HE_HANSE_POLITIK, the council's year: the history's figures and the elections (he_council.c he_RunCouncil)
    0xa5, // HE_REICHSAMT_VERGABE, an election's award, a question (he_person.c he_RunOfficeAward)
    0x98, // HE_ALCHIMIST_LABOR, an alchemist's laboratory day (he_recipe.c he_RunAlchemistDay)
    0x67, // HE_PACHT, the lease auction of a forest, quarry or mine (he_person.c he_RunLeaseAuction)
    // a business's errands: the work orders, its repairs, trade watches, hires and building work (he_errand.h)
    0x02, // HE_UPGRADE_DUMMY, an item's sale into a building (he_c.c he_RunObjectUpgrade)
    0x03, // HE_ABBAU, the mining (he_b.c he_RunExtraction)
    0x04, // HE_PRODUKTION, the production (he_b.c he_RunProduktion)
    0x06, // HE_ARBEITER_EINSTELLEN, the worker hire (he_c.c he_RunHireWorker)
    0x08, // HE_VORKOMMEN_SUCHEN, a deposit search (he_b.c he_RunDepositSearch)
    0x09, // HE_NEUE_VORKOMMEN_SUCHEN, a new deposit search (he_b.c he_RunNewDepositSearch)
    0x0b, // HE_AI_WATCH_TRANSPORT, a trade watch of a cart (he_b.c he_RunTrade)
    0x10, // HE_REPARATUR, a cart's repair (he_c.c he_RunCartRepair)
    0x12, // HE_LAGERSLOTS_BAUEN, the storage slots (he_c.c he_RunSlotOrder)
    0x13, // HE_LAGER_ERWEITERN, the storage capacity (he_c.c he_RunStoreExtension)
    0x14, // HE_KRAEUTER_SAMMELN, the herb gathering (he_c.c he_RunHerbGathering)
    0x15, // HE_GETIER_FANGEN, the animal hunt (he_c.c he_RunAnimalHunt)
    0x1c, // HE_GEB_RENOVIEREN, a building's renovation (he_c.c he_RunRepair)
    0x1e, // HE_GEB_UPGRADEN, a building's upgrade (he_c.c he_RunUpgrade)
    0x28, // HE_ERNTEN, a harvest (he_c.c he_RunHarvest)
    // the crime masters' errands and the town guard's audit (he_errand.h)
    0x3c, // HE_ENTFUEHREN, a kidnap (he_c.c he_RunKidnap)
    0x3f, // HE_EINBRUCH, a burglary (he_c.c he_RunBurglary)
    0x40, // HE_GEB_SPIONAGE, a building's spying (he_c.c he_RunBuildingSpying)
    0x49, // HE_ANGRIFF, an attack on a building (he_c.c he_RunAttack)
    0x61, // HE_TASCHENDIEB, the pickpockets (he_person.c he_RunGang)
    0x64, // HE_BETRIEBS_PRUEFUNG, the town guard's audit (he_person.c he_RunAudit)
    // the crime masters' crew events: the watches, the town guard's raid and patrol of the surroundings, the
    // robbers' ambush, robbery and protection money (he_errand.h)
    0x43, // HE_STREIFE, a watch (he_person.c he_RunPatrol)
    0x44, // HE_RAZZIA, a raid on a building (he_person.c he_RunRaid)
    0x48, // HE_UEBERFALL, an ambush of transports (he_c.c he_RunAmbush)
    0x65, // HE_UMLAND_PATROL, a patrol of the surroundings (he_person.c he_RunCountryPatrol)
    0x75, // HE_RAUBZUG, a robbers' camp's robbery of a building (he_c.c he_RunRobbery)
    0x62, // HE_SCHUTZGELD, a robbers' camp's protection money (he_person.c he_RunProtection)
    // the kidnapping's ransom and the trial's sentences
    0x3d, // HE_SPIELER_ENTFUEHRT, a kidnapped character's ransom, run at the day's end (he_c.c he_RunRansom)
    0x3e, // HE_LOESEGELD, the ransom demand, a question (he_c.c he_RunRansomDemand)
    0x5b, // HE_GELDSTRAFE, the fine (he_person.c he_RunFinePayment)
    0x5c, // HE_PRANGER, the pillory (he_person.c he_RunPilloryPunishment)
    // the dark deeds, each done by a figure spawned for it
    0x18, // HE_SPIONAGE, the spying on a character (he_c.c he_RunSpying)
    0x19, // HE_SABOTAGE, a building's sabotage (he_c.c he_RunSabotage)
    0x1a, // HE_PRUEGEL, a character's beating (he_c.c he_RunBrawl)
    0x74, // HE_DUNKLE_ECKE, an inn's dark corner (he_person.c he_RunDarkCorner)
    // the quarrels and deeds between two characters
    0x2e, // HE_DROHEN, a threat letter (he_person.c he_RunThreat)
    0x2f, // HE_ANSCHWAERZEN_MSG, a denunciation, a question to its judge (he_person.c he_RunDenounceMsg)
    0x35, // HE_PAMPHLET, a pamphlet (he_person.c he_RunPamphlet)
    0x41, // HE_WERBUNG, a courtship (he_person.c he_RunCourtship)
    0x45, // HE_ERPRESSUNG, a blackmail (he_person.c he_RunBlackmail)
    0x46, // HE_BELEIDIGUNG_MSG, an insult's duel challenge, a question (he_person.c he_RunDuelChallenge)
    0x47, // HE_BELEIDIGUNG, an insult (he_person.c he_RunInsult)
    0x4b, // HE_FURCHT_EINFLOESSEN, an intimidation (he_person.c he_RunIntimidate)
    0x6f, // HE_GELIEBTE, a lover (he_person.c he_RunLover)
    // the education, the feasts, the trials and the meetings
    0x5e, // HE_BERUFSAUSBILDUNG, a child's apprenticeship, run by the round (he_person.c he_RunApprenticeship)
    0x5f, // HE_UNI, a child's university, run by the round (he_person.c he_RunUniversity)
    0x37, // HE_FEST, a home's feast (he_person.c he_RunFeast)
    0x38, // HE_GELAGE, a kontor's carousal (he_c.c he_RunCarousal)
    0x2c, // HE_PROZESS, a trial (he_person.c he_RunTrial)
    0xa0, // HE_THEATERSTUECK, the circus tent's play (he_gypsy.c he_RunTheaterPlay)
    0x2a, // HE_STAMMTISCH, an inn's regulars' table (he_person.c he_RunStammtisch)
    // the trainings, a graveyard's or gypsy camp's errands and a computer's master exam (he_errand.h)
    0x16, // HE_SPIELER_TRAINIEREN, a crime master's training (he_c.c he_RunStudy)
    0x60, // HE_TALENT_SPIELER, a character's skill training (he_person.c he_RunTraining)
    0x8f, // HE_FRIEDHOF_TRAINIEREN, a graveyard's training (he_grave.c he_RunGraveTraining)
    0x8c, // HE_MEISTER_PRODUKTION, the master's own production (he_grave.c he_RunMasterWork)
    0x8d, // HE_GRABPFLEGE, the grave care (he_grave.c he_RunGraveCare)
    0x89, // HE_HAUCH_DES_VERFALLS, the graveyard owner's decay (he_grave.c he_RunDecay)
    0x8a, // HE_PAKT_MIT_DEM_TOD, the graveyard owner's plunder (he_grave.c he_RunPlunder)
    0x88, // HE_SPUK, the graveyard owner's haunting (he_grave.c he_RunHaunting)
    0x24, // HE_MEISTER_PRUEFUNG, a computer's master exam (he_c.c he_RunMasterExam)
    0x6c, // HE_HEILEN, a character's healing in a building (he_c.c he_RunHealing)
    0xa1, // HE_GAUKLER_VORSTELLUNG, a gypsy camp's show of up to four figures (he_gypsy.c he_RunCircusShow)
    // the gypsy's curses, the secret room's deeds and the used goods' events
    0x9d, // HE_ZIGEUNER_BESUCH, the gypsy's approach of a curse (he_gypsy.c he_RunGypsyApproach)
    0x9e, // HE_ZIGEUNER_FLUCH, the gypsy's curse that takes money twice (he_gypsy.c he_RunGypsyCurse)
    0x9f, // HE_ZIGEUNER_TRAEGHEIT, a day of slower workshops (he_gypsy.c he_RunGypsySlowdown)
    0x99, // HE_GEHEIMRAUM, the secret room's agent and deed (he_secret.c he_RunSecretRoom)
    0x9b, // HE_DOMIZIL, the domicile deed's two days (he_secret.c he_RunDomizilEvent)
    0xa3, // HE_KLEINER_VERLUST, a petty loss of money (he_gypsy.c he_RunPettyLoss)
    0xa4, // HE_EREIGNIS_WARE, the event good's outcome (he_gypsy.c he_RunEventGood)
    0x77, // HE_HEIMSCHICKEN, a building's people sent home (he_person.c he_RunSendHomeEvent)
    0x82, // HE_TALENT_BONUS, a skill bonus for a time (he_person.c he_RunSkillBonus)
    0x76, // HE_EFFEKT, a building's effect, its emitter each machine's display (he_person.c he_RunEffectEvent)
    // the graveyards' events
    0x93, // HE_FRIEDHOF_ARBEITER, the graveyards' workers, one for the town (he_grave.c he_RunGraveyardWorkers)
    0x94, // HE_FRIEDHOF_DIEBSTAHL, a graveyard worker's theft (he_grave.c he_RunGraveyardTheft)
    0x90, // HE_TREFFEN, a meeting, the fog (he_grave.c he_RunMeeting)
    0x91, // HE_TREFFEN_SZENE, the meeting's fog script (he_grave.c he_RunMeetingScene)
    0x8e, // HE_PAKT_FRIST, the seance's pact due (he_grave.c he_RunPactDue)
    0x8b, // HE_PAKT_ANGEBOT, the plunder's offer, a question (he_grave.c he_RunPlunderOffer)
    0x92, // HE_GRABPACHT, the grave lease offer, a question (he_grave.c he_RunGraveLease)
    // the transports, the construction, the research and a building's sale, room upgrade and demolition
    0x0f, // HE_TRANSPORT, a cart's transport (he_c.c he_RunTransport)
    0x0d, // HE_GEBAEUDE_BAUEN, a building's construction (he_b.c he_RunConstruction)
    0x0c, // HE_OBJEKT_BAUEN, a research's object (he_b.c he_RunBuildObject)
    0x1b, // HE_GEB_VERKAUFEN, a building's sale (he_c.c he_RunBuildingSale)
    0x6e, // HE_INIT_BETRIEB, the bought building's new master (he_c.c he_RunInitBusiness)
    0x1f, // HE_GEB_RAUM_UPGRADEN, a room upgrade (he_c.c he_RunRoomUpgrade)
    0x20, // HE_GEB_ABREISSEN, a building's demolition (he_c.c he_RunDemolish)
    // the credits, the staff's events and the alchemist's research
    0x23, // HE_KREDIT, a credit, its interest and payback run by the round (he_c.c he_RunKredit)
    0x27, // HE_GELDBOTE, a money messenger's payment (he_c.c he_RunMoneyMessenger)
    0x07, // HE_MEISTER_EINSTELLEN, a master's hire (he_c.c he_RunHireMaster)
    0x31, // HE_ENTLASSEN, a dismissal (he_c.c he_RunDismissal)
    0x32, // HE_BEFOERDERN, a promotion (he_c.c he_RunPromotion)
    0x33, // HE_PERSONAL_KUENDIGEN, a worker who quits (he_c.c he_RunWorkerQuits)
    0x34, // HE_PERSONAL_STEHLEN, a worker who steals (he_c.c he_RunWorkerTheft)
    0x95, // HE_ALCHIMIST_NEUES_REZEPT, the alchemist's new recipe (he_recipe.c he_RunRecipeResearch)
    0x96, // HE_ALCHIMIST_REZEPT_VERBESSERN, the alchemist's research of a place (he_recipe.c he_RunResearchRecipe)
    0x97, // HE_ALCHIMIST_TRAINIEREN, the alchemist's training of a share (he_recipe.c he_RunTrainShare)
    // the offers and ceremonies, questions to a human
    0x21, // HE_GEB_KAUFANGEBOT, an offer for a building to its master (he_c.c he_RunBuyBuilding)
    0x39, // HE_KERKER_MEISTER_BESTECHEN, a held character's bribe to the jailer (he_c.c he_RunBribeJailer)
    0x26, // HE_MEISTER_BESTANDEN, the passed master exam's ceremony (he_c.c he_RunMasterExamPassed)
    0x69, // HE_TITEL_VERGABE, a title's ceremony (he_person.c he_RunTitleCeremony)
    0x6a, // HE_AMT_VERGABE, a skill's new level (he_person.c he_RunSkillUp)
};

const shared_table: [256]bool = blk: {
    var t: [256]bool = @splat(false);
    for (shared_kinds) |k| t[k] = true;
    break :blk t;
};

pub fn kindShared(kind: u8) bool {
    return shared_table[kind];
}

/// the class of a send that names an event of the kind `kind` (null: none, or a message about no event): the
/// messages of an event (its creation, its post, a member's leave) apply by call for a shared kind, and so does the
/// leave of a character without a job, which moves nobody (src/sv.c sv_MoveToGroup)
pub fn sendClassOf(t: frame.Type, kind: ?u8) SendClass {
    const k = kind orelse return if (t == .change_player_he) .by_call else sendClass(t);
    return switch (t) {
        .long_message, .set_he, .change_player_he => if (kindShared(k)) .by_call else .event,
        else => sendClass(t),
    };
}

pub fn sendClass(t: frame.Type) SendClass {
    return switch (t) {
        .group_begin => .group_begin,
        .group_end => .group_end,
        .long_message,
        .set_he,
        .change_player_he,
        .member_state,
        .fight_order,
        .fight_order_update,
        .fight_command,
        .message_record,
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
        .take_over_character,
        .delete_object,
        .move_goods,
        .move_goods_unchecked,
        .sell_objekt,
        .make_goods,
        .move_object,
        .remove_goods,
        .field_deltas,
        .field_values,
        .desire_deltas,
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
        .cart_state,
        .clear_route,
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
        .dark_corner,
        .table_request,
        .chr_delete,
        .ap_delta,
        .held_rounds,
        .office_swap,
        .add_skill,
        .spy_report,
        .create_alchemist,
        .alchemist_order,
        // a graveyard's records (grave.c): its entries and graves, a raised dead made as a hire's character
        .grave_order,
        .grave_move,
        .raise_dead,
        // a party record's changes (cmscene.c): its id comes from every machine's counter, its seed from simrng
        .new_party,
        .leave_party,
        .cancel_party,
        .cutscene_ready,
        .master_change,
        => .by_call,
        // applied in place as a message: no sender applies them by call (the setup's and the market's, a fight's
        // walk, a cannon's effect, a cart's route) or nothing sends them
        .create_named_character,
        .create_object,
        .chr_set_pos,
        .goods_record,
        .obj_cell,
        .walk_path,
        .effect,
        .set_route,
        => .in_place,
        // nothing sends them, their handler refuses them (cm.c cm_ExRefused)
        .alloc_cutscene,
        .add_party_member,
        .damage,
        => .session,
        // no handler: the server drops it (frame.type_count)
        _ => .session,
    };
}

/// CMSYS_PARTY_POSTPONE (cm_types.h): a party's owner moves its time (cmscene.c cm_PartyPostponeArrived), made in a
/// shared region only, so the server never sees it
pub const sys_party_postpone: u8 = 0x45;

/// the class of a system message of the kind `kind`: the session's, but for a party's postponement, a change of its
/// record
pub fn sysClass(kind: u8) SendClass {
    return if (kind == sys_party_postpone) .by_call else .session;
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

test "an event's messages apply by call for a shared kind only" {
    for ([_]frame.Type{ .long_message, .set_he, .change_player_he }) |t| {
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x80));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x81));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x66));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x42));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x59));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x04));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x28));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x3c));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x49));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x60));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x8d));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x88));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x8b));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x94));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x43));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x48));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x18));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x19));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x1a));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x74));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x75));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x62));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x3d));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x5b));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x2f));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x46));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x6f));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x37));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x2c));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0xa1));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x9d));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x99));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x82));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x0f));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x0d));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x1b));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x23));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x31));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x96));
        try testing.expectEqual(SendClass.by_call, sendClassOf(t, 0x69));
        // the message box, a tip, the plague's reaper
        try testing.expectEqual(SendClass.event, sendClassOf(t, 0x11));
        try testing.expectEqual(SendClass.event, sendClassOf(t, 0x84));
        try testing.expectEqual(SendClass.event, sendClassOf(t, 0x78));
    }
    try testing.expectEqual(SendClass.event, sendClassOf(.long_message, null));
    try testing.expectEqual(SendClass.event, sendClassOf(.set_he, null));
    // the leave of a character without a job
    try testing.expectEqual(SendClass.by_call, sendClassOf(.change_player_he, null));
    // a fight's message stays class c whatever kind it names; a party's and a plain one stay in place
    try testing.expectEqual(SendClass.event, sendClassOf(.shots, 0x80));
    try testing.expectEqual(SendClass.by_call, sendClassOf(.new_party, 0x3c));
    try testing.expectEqual(SendClass.by_call, sendClassOf(.ap_delta, 0x3c));
    try testing.expectEqual(SendClass.session, sendClassOf(.sys, 0x80));
}

test "the shared kinds' table holds each listed kind and no other" {
    var n: usize = 0;
    for (0..256) |k| {
        if (kindShared(@intCast(k))) n += 1;
    }
    try testing.expectEqual(shared_kinds.len, n);
    for (shared_kinds) |k| try testing.expect(kindShared(k));
    try testing.expect(!kindShared(0));
}

test "every type with a handler has a class, the events and the session's apart from the plain state" {
    try testing.expectEqual(SendClass.event, sendClass(.long_message));
    try testing.expectEqual(SendClass.event, sendClass(.set_he));
    try testing.expectEqual(SendClass.event, sendClass(.shots));
    for ([_]frame.Type{ .grave_order, .grave_move, .raise_dead }) |t|
        try testing.expectEqual(SendClass.by_call, sendClass(t));
    try testing.expectEqual(SendClass.event, sendClass(.fight_command));
    try testing.expectEqual(SendClass.by_call, sendClass(.ap_delta));
    try testing.expectEqual(SendClass.by_call, sendClass(.field_deltas));
    try testing.expectEqual(SendClass.by_call, sendClass(.hire));
    const party = [_]frame.Type{ .new_party, .leave_party, .cancel_party, .cutscene_ready };
    for (party ++ [_]frame.Type{.master_change}) |t| try testing.expectEqual(SendClass.by_call, sendClass(t));
    // a cutscene's own messages stay class c
    for ([_]frame.Type{ .member_state, .fight_order, .fight_order_update, .fight_command }) |t|
        try testing.expectEqual(SendClass.event, sendClass(t));
    for ([_]frame.Type{ .alloc_cutscene, .add_party_member, .damage }) |t|
        try testing.expectEqual(SendClass.session, sendClass(t));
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

test "a sender's call applies the plain state; the setup's, a fight's walk, an effect and a route stay messages" {
    for ([_]frame.Type{ .remove_goods, .update_smoke, .clear_route, .set_job, .chr_delete, .table_request }) |t|
        try testing.expectEqual(SendClass.by_call, sendClass(t));
    for ([_]frame.Type{ .create_named_character, .goods_record, .obj_cell, .effect, .set_route }) |t|
        try testing.expectEqual(SendClass.in_place, sendClass(t));
    for ([_]frame.Type{ .create_object, .chr_set_pos, .walk_path }) |t|
        try testing.expectEqual(SendClass.in_place, sendClass(t));
}

test "a system message is the session's, a party's postponement plain state by call" {
    try testing.expectEqual(SendClass.by_call, sysClass(sys_party_postpone));
    try testing.expectEqual(SendClass.session, sysClass(@backingInt(frame.Sys.sync)));
    try testing.expectEqual(SendClass.session, sysClass(@backingInt(frame.Sys.day_end)));
}
