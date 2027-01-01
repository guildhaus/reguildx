//! The events: the jobs, errands and happenings the AI messages start (he_CreateEvent), each run by its kind's
//! handlers until it frees itself. Two pools whose slots run on from one to the other: he_Evts, the shared kinds'
//! records, which every machine makes and runs alike (World), and he_LocalEvts, each machine's own (View: its
//! display, the news boxes, the reaper).

const std = @import("std");
const Clock = @import("clock.zig").Clock;

/// the shared kinds' pool (include/he.h he_KindShared), he_Evts
pub const shared_count = 0x400;
/// each machine's own kinds' pool, he_LocalEvts, its slots after the shared ones
pub const local_count = 0x400;
pub const count = shared_count + local_count;

pub const Event = extern struct {
    pub const c_name = "HEEVENT";
    pub const c_anonymous = .{ "message_words", "members", "kind_data" };
    pub const c_includes = .{"he_tail_types.h"};
    /// a record of the local pool takes a slot of each machine's own
    pub const netsum_local = .{"generation"};
    /// what netsum names a reference to it by (reflect.zig)
    pub const stable_id = "id";

    /// the message type it was made from, 0 a free record
    kind: u8,
    /// ai_Ids.next_event_id at its creation, which the messages name it by
    id: i32,
    /// the ai_Chars index of the character it is for, 0xffff none (cm_ExAddCrime: of a kind 0x18 the witness told
    /// of the crime)
    char_id: u16,
    /// that character's netId, -1 none (the message's `to`)
    char_net_id: i32,
    /// the message's fromId
    from_id: i32,
    message_words: MessageWords,
    start: Clock,
    /// the end of the kinds whose length is fixed at the start; of the others when they are due
    end: Clock,
    /// the clock the kind's work was last counted to (gm_WorkMinutesBetween counts from it): of the extraction,
    /// production, renovation, cart repair, training, grave training and market step
    work_clock: Clock,
    /// how far the kind's handlers have run it; the lc units show progress only from a kind's timed stage on
    stage: i32,
    /// the message's options (include/he.h HE_OPT_*)
    opts: u8,
    generation: u16,
    members: Members,
    kind_data: KindData,

    pub fn netsumVariant(e: *const Event, comptime field: []const u8) ?[]const u8 {
        const eql = std.mem.eql;
        if (comptime eql(u8, field, "message_words")) return "words";
        if (comptime eql(u8, field, "members")) return "ids";
        if (comptime !eql(u8, field, "kind_data")) @compileError("Event has no union " ++ field);
        return switch (e.kind) {
            kinds.extraction => "extraction",
            kinds.production => "production",
            kinds.deposit_search => "deposit_search",
            kinds.new_deposit_search => "new_deposit_search",
            kinds.occurrence_news => "occurrence_news",
            kinds.trade => "trade",
            kinds.build_object => "build_object",
            kinds.construction => "construction",
            kinds.worker_hire => "worker_hire",
            kinds.master_hire => "master_hire",
            kinds.transport => "transport",
            kinds.cart_repair => "cart_repair",
            kinds.message_box => "message_box",
            kinds.slot_order => "slot_order",
            kinds.store_extension => "store_extension",
            kinds.object_upgrade => "object_upgrade",
            kinds.building_sale => "building_sale",
            kinds.renovation => "renovation",
            kinds.building_upgrade => "building_upgrade",
            kinds.room_upgrade => "room_upgrade",
            kinds.demolition => "demolition",
            kinds.purchase_offer => "purchase_offer",
            kinds.loan => "loan",
            kinds.harvest => "harvest",
            kinds.herb_gathering => "herb_gathering",
            kinds.animal_hunt => "animal_hunt",
            kinds.study => "study",
            kinds.secret_meeting => "secret_meeting",
            kinds.spying => "spying",
            kinds.sabotage => "sabotage",
            kinds.brawl => "brawl",
            kinds.carousal => "carousal",
            kinds.bribe => "bribe",
            kinds.kidnap => "kidnap",
            kinds.ransom => "ransom",
            kinds.ransom_demand => "ransom_demand",
            kinds.burglary => "burglary",
            kinds.master_exam => "master_exam",
            kinds.exam_notice => "exam_notice",
            kinds.exam_passed => "exam_passed",
            kinds.money_messenger => "money_messenger",
            kinds.dismissal => "dismissal",
            kinds.promotion => "promotion",
            kinds.worker_quits => "worker_quits",
            kinds.worker_theft => "worker_theft",
            kinds.routine => "routine",
            kinds.building_spying => "building_spying",
            kinds.ambush => "ambush",
            kinds.attack => "attack",
            kinds.fire => "fire",
            kinds.burning => "burning",
            kinds.storm => "storm",
            kinds.healing => "healing",
            kinds.new_worker => "new_worker",
            kinds.player_death => "player_death",
            kinds.kill => "kill",
            kinds.night_watch => "night_watch",
            kinds.robbery => "robbery",
            kinds.hint => "hint",
            kinds.tip => "tip",
            kinds.haunting => "haunting",
            kinds.decay => "decay",
            kinds.plunder => "plunder",
            kinds.plunder_offer => "plunder_offer",
            kinds.masterwork => "masterwork",
            kinds.grave_care => "grave_care",
            kinds.pact_due => "pact_due",
            kinds.grave_training => "grave_training",
            kinds.meeting => "meeting",
            kinds.meeting_scene => "meeting_scene",
            kinds.grave_lease => "grave_lease",
            kinds.graveyard_theft => "graveyard_theft",
            kinds.gypsy_approach => "gypsy_approach",
            kinds.gypsy_curse => "gypsy_curse",
            kinds.theater_play => "theater_play",
            kinds.circus_show => "circus_show",
            kinds.secret_room => "secret_room",
            kinds.secret_room_block => "secret_room_block",
            kinds.domicile => "domicile",
            kinds.recipe_research => "recipe_research",
            kinds.alchemist_study => "alchemist_study",
            kinds.alchemist_training => "alchemist_study",
            kinds.alchemist_day => "alchemist_day",
            kinds.courtship => "courtship",
            kinds.blackmail => "blackmail",
            kinds.duel_challenge => "duel_challenge",
            kinds.insult => "insult",
            kinds.lover => "lover",
            kinds.threat => "threat",
            kinds.intimidation => "intimidation",
            kinds.patrol => "patrol",
            kinds.raid => "raid",
            kinds.inn_meeting => "inn_meeting",
            kinds.trial => "trial",
            kinds.denunciation => "denunciation",
            kinds.pamphlet => "pamphlet",
            kinds.feast_invitation => "feast_invitation",
            kinds.feast => "feast",
            kinds.robber_knights => "robber_knights",
            kinds.investment_offer => "investment_offer",
            kinds.investment_return => "investment_return",
            kinds.plague => "plague",
            kinds.apprenticeship => "apprenticeship",
            kinds.university => "university",
            kinds.talent_training => "talent_training",
            kinds.skill_up => "skill_up",
            kinds.bard => "bard",
            kinds.skill_bonus => "skill_bonus",
            kinds.population => "population",
            kinds.effect => "effect",
            kinds.send_home => "send_home",
            kinds.reaper => "reaper",
            kinds.walk => "walk",
            kinds.riot => "riot",
            kinds.accident_sim, kinds.inn_sim, kinds.disease_sim => "town_sim",
            kinds.audit => "audit",
            kinds.country_patrol => "country_patrol",
            kinds.lease_auction => "lease_auction",
            kinds.title_ceremony => "title_ceremony",
            kinds.exam_question => "exam_question",
            kinds.exam_offer => "exam_offer",
            kinds.delay => "delay",
            kinds.conversion => "conversion",
            kinds.applicants => "applicants",
            kinds.office_award => "office_award",
            kinds.random_message => "random_message",
            kinds.random_journeyman => "random_journeyman",
            kinds.offspring => "offspring",
            kinds.pickpocket_gang => "pickpocket_gang",
            kinds.protection => "protection",
            kinds.protection_question => "protection_question",
            kinds.dark_corner => "dark_corner",
            kinds.fine, kinds.pillory => "punishment",
            kinds.history,
            kinds.hanse_politics,
            kinds.gypsy_slowdown,
            kinds.petty_loss,
            kinds.event_good,
            kinds.graveyard_workers,
            kinds.title_due,
            kinds.town_patrol,
            kinds.market_supervisor,
            kinds.production_done_news,
            kinds.wall,
            kinds.mission_check,
            kinds.mission_done_news,
            kinds.comment,
            kinds.town_festival,
            kinds.donation,
            kinds.mercenary_plunder,
            kinds.mercenary_marauding,
            kinds.prevent_escort,
            kinds.council_session,
            kinds.inn_meeting_notice,
            kinds.church_service,
            kinds.threat_notice,
            kinds.book,
            kinds.ranking,
            kinds.dummy_7b,
            kinds.building_tour,
            kinds.tutorial_intro,
            => null,
            else => "tail",
        };
    }
};

/// the kinds whose data is a variant of KindData (include/ai_types.h HE_*)
pub const kinds = struct {
    pub const history = 0x01;
    pub const object_upgrade = 0x02;
    pub const extraction = 0x03;
    pub const production = 0x04;
    pub const production_done_news = 0x05;
    pub const worker_hire = 0x06;
    pub const master_hire = 0x07;
    pub const deposit_search = 0x08;
    pub const new_deposit_search = 0x09;
    pub const occurrence_news = 0x0a;
    pub const trade = 0x0b;
    pub const build_object = 0x0c;
    pub const construction = 0x0d;
    pub const wall = 0x0e;
    pub const transport = 0x0f;
    pub const cart_repair = 0x10;
    pub const message_box = 0x11;
    pub const slot_order = 0x12;
    pub const store_extension = 0x13;
    pub const herb_gathering = 0x14;
    pub const animal_hunt = 0x15;
    pub const study = 0x16;
    pub const secret_meeting = 0x17;
    pub const spying = 0x18;
    pub const sabotage = 0x19;
    pub const brawl = 0x1a;
    pub const building_sale = 0x1b;
    pub const renovation = 0x1c;
    pub const building_upgrade = 0x1e;
    pub const room_upgrade = 0x1f;
    pub const demolition = 0x20;
    pub const purchase_offer = 0x21;
    pub const council_session = 0x22;
    pub const loan = 0x23;
    pub const master_exam = 0x24;
    pub const exam_notice = 0x25;
    pub const exam_passed = 0x26;
    pub const money_messenger = 0x27;
    pub const harvest = 0x28;
    pub const inn_meeting_notice = 0x29;
    pub const inn_meeting = 0x2a;
    pub const church_service = 0x2b;
    pub const trial = 0x2c;
    pub const threat_notice = 0x2d;
    pub const threat = 0x2e;
    pub const denunciation = 0x2f;
    pub const book = 0x30;
    pub const dismissal = 0x31;
    pub const promotion = 0x32;
    pub const worker_quits = 0x33;
    pub const worker_theft = 0x34;
    pub const pamphlet = 0x35;
    pub const feast_invitation = 0x36;
    pub const feast = 0x37;
    pub const carousal = 0x38;
    pub const bribe = 0x39;
    pub const routine = 0x3a;
    pub const market_supervisor = 0x3b;
    pub const kidnap = 0x3c;
    pub const ransom = 0x3d;
    pub const ransom_demand = 0x3e;
    pub const burglary = 0x3f;
    pub const building_spying = 0x40;
    pub const courtship = 0x41;
    pub const random_message = 0x42;
    pub const patrol = 0x43;
    pub const raid = 0x44;
    pub const blackmail = 0x45;
    pub const duel_challenge = 0x46;
    pub const insult = 0x47;
    pub const ambush = 0x48;
    pub const attack = 0x49;
    pub const random_journeyman = 0x4a;
    pub const intimidation = 0x4b;
    pub const mission_check = 0x4c;
    pub const mission_done_news = 0x4d;
    pub const fire = 0x4e;
    pub const burning = 0x4f;
    pub const storm = 0x50;
    pub const robber_knights = 0x51;
    pub const comment = 0x52;
    pub const town_festival = 0x53;
    pub const donation = 0x54;
    pub const investment_offer = 0x55;
    pub const investment_return = 0x56;
    pub const mercenary_plunder = 0x57;
    pub const mercenary_marauding = 0x58;
    pub const plague = 0x59;
    pub const prevent_escort = 0x5a;
    pub const fine = 0x5b;
    pub const pillory = 0x5c;
    pub const offspring = 0x5d;
    pub const apprenticeship = 0x5e;
    pub const university = 0x5f;
    pub const talent_training = 0x60;
    pub const pickpocket_gang = 0x61;
    pub const protection = 0x62;
    pub const protection_question = 0x63;
    pub const audit = 0x64;
    pub const country_patrol = 0x65;
    pub const accident_sim = 0x66;
    pub const lease_auction = 0x67;
    pub const inn_sim = 0x68;
    pub const title_ceremony = 0x69;
    pub const skill_up = 0x6a;
    pub const bard = 0x6b;
    pub const healing = 0x6c;
    pub const population = 0x6d;
    pub const new_worker = 0x6e;
    pub const lover = 0x6f;
    pub const disease_sim = 0x70;
    pub const player_death = 0x71;
    pub const kill = 0x72;
    pub const night_watch = 0x73;
    pub const dark_corner = 0x74;
    pub const robbery = 0x75;
    pub const effect = 0x76;
    pub const send_home = 0x77;
    pub const reaper = 0x78;
    pub const ranking = 0x79;
    pub const walk = 0x7a;
    pub const dummy_7b = 0x7b;
    pub const title_due = 0x7c;
    pub const riot = 0x7d;
    pub const exam_question = 0x7e;
    pub const exam_offer = 0x7f;
    pub const delay = 0x80;
    pub const conversion = 0x81;
    pub const skill_bonus = 0x82;
    pub const hint = 0x83;
    pub const tip = 0x84;
    pub const building_tour = 0x85;
    pub const applicants = 0x86;
    pub const tutorial_intro = 0x87;
    pub const haunting = 0x88;
    pub const decay = 0x89;
    pub const plunder = 0x8a;
    pub const plunder_offer = 0x8b;
    pub const masterwork = 0x8c;
    pub const grave_care = 0x8d;
    pub const pact_due = 0x8e;
    pub const grave_training = 0x8f;
    pub const meeting = 0x90;
    pub const meeting_scene = 0x91;
    pub const grave_lease = 0x92;
    pub const graveyard_workers = 0x93;
    pub const graveyard_theft = 0x94;
    pub const recipe_research = 0x95;
    pub const alchemist_study = 0x96;
    pub const alchemist_training = 0x97;
    pub const alchemist_day = 0x98;
    pub const secret_room = 0x99;
    pub const secret_room_block = 0x9a;
    pub const domicile = 0x9b;
    pub const gypsy_approach = 0x9d;
    pub const gypsy_curse = 0x9e;
    pub const gypsy_slowdown = 0x9f;
    pub const theater_play = 0xa0;
    pub const circus_show = 0xa1;
    pub const hanse_politics = 0xa2;
    pub const petty_loss = 0xa3;
    pub const event_good = 0xa4;
    pub const office_award = 0xa5;
    pub const town_patrol = 0xa6;
};

/// the message's 12 words from its +0x10
pub const MessageWords = extern union {
    pub const c_anonymous = .{"group"};

    words: [12]i32,
    /// of a group job (AICHAR.job): its members counted by the title ranks of their building type
    /// (sv_CountGroupMembers)
    group: extern struct {
        rank1_count: i32,
        rank2_count: i32,
    },
};

/// the message's ids
pub const Members = extern union {
    ids: [8]i32,
    /// of a helper job 0x8c the characters on it, -1 a free place
    helpers: [4]i32,
    /// of a group job (AICHAR.job: sv_AddGroupMember) the members' netIds, -1 a free place
    group_members: [8]i32,
};

/// A kind's own data: the variants below, decoded from its message (he.c he_TakeKindData), or for the other kinds
/// the message's words from its +0x58, whose fields C names per kind (include/he_tail.h). A variant keeps the
/// offsets of those words: the save and the record's post (message 0x1d) carry the tail as it is.
pub const KindData = extern union {
    pub const c_members = "he_tail.h";

    tail: [40]i32,
    extraction: Extraction,
    production: Production,
    deposit_search: DepositSearch,
    new_deposit_search: NewDepositSearch,
    occurrence_news: OccurrenceNews,
    trade: Trade,
    build_object: BuildObject,
    construction: Construction,
    worker_hire: WorkerHire,
    master_hire: MasterHire,
    transport: Transport,
    cart_repair: CartRepair,
    message_box: MessageBox,
    slot_order: SlotOrder,
    store_extension: StoreExtension,
    object_upgrade: ObjectUpgrade,
    building_sale: BuildingSale,
    renovation: Renovation,
    building_upgrade: BuildingUpgrade,
    room_upgrade: RoomUpgrade,
    demolition: Demolition,
    purchase_offer: PurchaseOffer,
    loan: Loan,
    harvest: Harvest,
    herb_gathering: HerbGathering,
    animal_hunt: AnimalHunt,
    study: Study,
    secret_meeting: SecretMeeting,
    spying: Spying,
    sabotage: Sabotage,
    brawl: Brawl,
    carousal: Carousal,
    bribe: Bribe,
    kidnap: Kidnap,
    ransom: Ransom,
    ransom_demand: RansomDemand,
    burglary: Burglary,
    master_exam: MasterExam,
    exam_notice: ExamNotice,
    exam_passed: ExamPassed,
    money_messenger: MoneyMessenger,
    dismissal: Dismissal,
    promotion: Promotion,
    worker_quits: WorkerQuits,
    worker_theft: WorkerTheft,
    routine: Routine,
    building_spying: BuildingSpying,
    ambush: Ambush,
    attack: Attack,
    fire: Fire,
    burning: Burning,
    storm: Storm,
    healing: Healing,
    new_worker: NewWorker,
    player_death: PlayerDeath,
    kill: Kill,
    night_watch: NightWatch,
    robbery: Robbery,
    hint: Hint,
    tip: Tip,
    haunting: Haunting,
    decay: Decay,
    plunder: Plunder,
    plunder_offer: PlunderOffer,
    masterwork: Masterwork,
    grave_care: GraveCare,
    pact_due: PactDue,
    grave_training: GraveTraining,
    meeting: Meeting,
    meeting_scene: MeetingScene,
    grave_lease: GraveLease,
    graveyard_theft: GraveyardTheft,
    gypsy_approach: GypsyApproach,
    gypsy_curse: GypsyCurse,
    theater_play: TheaterPlay,
    circus_show: CircusShow,
    secret_room: SecretRoom,
    secret_room_block: SecretRoomBlock,
    domicile: Domicile,
    recipe_research: RecipeResearch,
    alchemist_study: AlchemistStudy,
    alchemist_day: AlchemistDay,
    courtship: Courtship,
    blackmail: Blackmail,
    duel_challenge: DuelChallenge,
    insult: Insult,
    lover: Lover,
    threat: Threat,
    intimidation: Intimidation,
    patrol: Patrol,
    raid: Raid,
    inn_meeting: InnMeeting,
    trial: Trial,
    denunciation: Denunciation,
    pamphlet: Pamphlet,
    feast_invitation: FeastInvitation,
    feast: Feast,
    robber_knights: RobberKnights,
    investment_offer: InvestmentOffer,
    investment_return: InvestmentReturn,
    plague: Plague,
    apprenticeship: Apprenticeship,
    university: University,
    talent_training: TalentTraining,
    skill_up: SkillUp,
    bard: Bard,
    skill_bonus: SkillBonus,
    population: Population,
    effect: Effect,
    send_home: SendHome,
    reaper: Reaper,
    walk: Walk,
    riot: Riot,
    town_sim: TownSim,
    audit: Audit,
    country_patrol: CountryPatrol,
    lease_auction: LeaseAuction,
    title_ceremony: TitleCeremony,
    exam_question: ExamQuestion,
    exam_offer: ExamOffer,
    delay: Delay,
    conversion: Conversion,
    applicants: Applicants,
    office_award: OfficeAward,
    random_message: RandomMessage,
    random_journeyman: RandomJourneyman,
    offspring: Offspring,
    pickpocket_gang: PickpocketGang,
    protection: Protection,
    protection_question: ProtectionQuestion,
    dark_corner: DarkCorner,
    punishment: Punishment,
};

/// a mine's extraction of a good from a deposit (he_b.c he_RunExtraction)
pub const Extraction = extern struct {
    good: u16,
    /// the work left on the current unit: the good's work time at the start, worn down by the work minutes times
    /// the rate
    unit_left: i32,
    /// the unit's work time (the windows' progress: 1 - left / work)
    unit_work: f32,
    /// the building whose group its workers join
    building: i32,
    /// the deposit: the object whose list the next batch is taken from
    source: i32,
    /// the object that batch goes to
    store: i32,
    /// (the workers' mean liking - 0.5) * 0.25
    rate: f32,
    /// the work minutes since the workers were last rated (every 60)
    minutes: u8,
};

/// a workshop's production of a good (he_b.c he_RunProduktion)
pub const Production = extern struct {
    good: u16,
    pad02: [6]u8,
    /// the work left on the current unit, from the good's work time (AIOBJPROTO.workTime) down by the work minutes
    unit_left: f32,
    /// the current unit's work time (the windows' progress: 1 - left / work)
    unit_work: f32,
    building: i32,
    /// the object the goods are made in (kind 0x2a / 0x116: its list holds the inputs)
    store: i32,
    /// what the last make or order did (include/he.h HE_PRODUCTION_SENT)
    slot: i32,
    /// 1 once a shortage was reported: the workshop's chimney does not smoke, the player sees the building marked
    lacking: i32,
    /// (the owner's mean liking - 0.5) * 0.25
    rate: f32,
    /// the work minutes since the workers were last rated (every 60)
    minutes: u8,
    /// the workers' mean factor (health, skill, place), 1.0 at the start
    staff: f32,
};

/// a mine's search for more of a good (he_b.c he_RunDepositSearch)
pub const DepositSearch = extern struct {
    good: u16,
    /// the building whose workers search
    building: i32,
    /// the object the found goods go to
    store: i32,
};

/// a mine's search for a new deposit (he_b.c he_RunNewDepositSearch)
pub const NewDepositSearch = extern struct {
    /// the building whose workers search
    building: i32,
    /// the object searched: its list holds the deposits (goods of type 0x17)
    source: i32,
    /// the object the found goods go to
    store: i32,
};

/// the news of a deposit found, which no sender makes (he_b.c he_RunNewOccurrenceMsg)
pub const OccurrenceNews = extern struct {
    good: i32,
};

/// a master's cart trading at the buildings of its slots (he_b.c he_RunTrade)
pub const Trade = extern struct {
    /// the cart's objId (the AI's masters skip the carts a trade runs with)
    cart: i32,
    /// the building it trades at, then the next one it goes to
    building: i32,
    /// the trading character's netId: his budget pays the buys
    trader: i32,
    /// per sell slot the building that buys its good, -1 done
    sell_building: [3]i32,
    /// per buy slot the building to buy at, -1 done
    buy_building: [3]i32,
    /// per sell slot the good, 0 none
    sell: [3]u16,
    /// per buy slot the good, 0 none
    buy: [3]u16,
    /// per buy slot the amount wanted
    buy_amount: [3]i32,
    pad3c: [8]u8,
    /// the half-hour retries left for a buy that found nothing
    tries: u8,
    /// nonzero defers the move-on message and the cart check: the AI was over its work limit
    deferred: u8,
};

/// a building's research of a good: the order of one piece, whose object is hooked into the building after a
/// countdown (he_b.c he_RunBuildObject)
pub const BuildObject = extern struct {
    /// the building the good is ordered to
    building: i32,
    pad04: [4]u8,
    good: i32,
    /// the objId of the object the order made
    object: i32,
    pad10: [4]u8,
    /// the rounds the countdown runs
    limit: i32,
    /// the rounds counted (one per minute)
    rounds: i32,
    /// the send slot of the order, -1 once its answer was taken
    slot: i32,
};

/// a building's construction on its plot (he_b.c he_RunConstruction)
pub const Construction = extern struct {
    /// the netId of the character paying for it
    payer: i32,
    /// the building type
    building_kind: i32,
    /// the price paid at the start; from the building stages on the work minutes carried to the next stage
    carry: i32,
    /// the building under construction
    building: i32,
    /// the event script playing, -1 none
    script: i32,
    /// the work minutes per construction stage
    stage_minutes: i32,
    /// the last construction stage
    stages: i32,
    /// the stage reached, -1 not started
    stage: i32,
    pad20: [4]u8,
    /// the scene objects of the plot still being placed
    placing: u8,
    /// where the building stands, the place the plots are measured from
    pos: [3]f32,
    pad34: [4]u8,
    /// its rotation
    rot: [3]f32,
    /// the path of the building's group model
    model: [0x5c]c_char,
};

/// a cart driven from one building to another (he_c.c he_RunTransport)
pub const Transport = extern struct {
    /// the cart's objId
    cart: i32,
    start: i32,
    /// the goal building (of an escorted cart bound for a kind 0xa building the nearest one)
    goal: i32,
    /// the two buildings' AIBLD.travelWeight summed
    travel: i32,
    pad10: [4]u8,
    /// the cart's walk speed after the driver's skill
    speed: f32,
    /// the building the cart is at
    at: i32,
    /// by which of start and goal are country sites: 3 neither, 2 the start, 1 the goal, 4 both
    mode: i32,
    /// the escort kind 0 .. 2
    escorts: i32,
    /// 1 once the leg's first round sent the cart off
    started: u8,
    /// the rounds the cart has been under way (a leg ends after 6 at the latest)
    rounds: i32,
    /// the cart body's position at the last round: one that did not move has arrived
    last_pos: [3]f32,
    pad38: [8]u8,
    /// the send slot of the cart's route, -1 none, -2 refused (he_c.c he_SendTransportRoute)
    route: i32,
    /// 1 once an ambush (he_RunAmbush) picked the transport
    ambushed: u8,
    /// 2: the cart slowed once more by the weather (he_SetCartSpeed)
    weather_stage: u8,
    /// nonzero: no arrival news
    quiet: u8,
    /// the trade event that ordered the transport, 0 / -1 none
    order: i32,
};

/// the repair of a cart's state (he_c.c he_RunCartRepair)
pub const CartRepair = extern struct {
    /// the cart's objId
    cart: i32,
    /// the points the cart's state (AIOBJ.fill) rises by
    points: i32,
    /// its state after the work, 100 at most
    target: i32,
    /// the minutes per point
    per: i32,
    pad10: [4]u8,
    /// the start + per * points minutes
    done: Clock,
    pad22: [10]u8,
    /// nonzero: the owner's news when done
    notify: i32,
};

/// a news box (he_c.c he_RunMessageBox); its text is the record's text (HEEVENTTEXT, after its NUL the text to
/// speak)
pub const MessageBox = extern struct {
    /// the window's picture
    picture: i32,
    /// the quick jump's building, -1 none
    building: i32,
    /// the quick jump's object in it, -1 the building
    object: i32,
    /// of a cutscene box the party it shows
    party: i32,
    /// sv_SelectPanelObject's mark, which it writes
    selected: c_char,
    pad11: [0x33]u8,
    /// 1 big, 2 quick jump, 4 cutscene, 8 activate, 0x10 speak, 0x20 history, 0x40 help (the game pauses while its
    /// window is active)
    flags: u8,
};

/// slots added to a workshop object (he_c.c he_RunSlotOrder)
pub const SlotOrder = extern struct {
    /// the workshop object's objId
    object: i32,
    /// the slots of the first kind it adds (AIOBJ.slots.first, at most AIBLDPROTO.storeLevelMax[0])
    first: i32,
    /// the slots of the second kind (AIOBJ.slots.second, at most AIBLDPROTO.storeLevelMax[1])
    second: i32,
};

/// a store's extension by capacity units (he_c.c he_RunStoreExtension)
pub const StoreExtension = extern struct {
    /// the store object's objId
    store: i32,
    /// the rounds still to run, one unit each
    rounds: i32,
};

/// the rows of a building's personnel book (include/he_tail_types.h HE_HIRE_ROWS)
pub const hire_rows = 12;

/// the hire of workers for the rows of a building's personnel book (he_c.c he_RunHireWorker); the building is the
/// record's from_id
pub const WorkerHire = extern struct {
    /// the staff kind hired (AIBLDPROTO.apprenticeKind)
    title: u8,
    /// per row the hires asked (the player command hire_worker sets 1), hired one by one; the AI counts the asked
    /// rows as staff already busy
    requests: [hire_rows]i32,
    /// the objId the hired worker walks to, -1 the building's main object
    target: i32,
    pad38: [4]u8,
    /// the netId of the worker hired last, HE_NO_HIRE none
    hired: i32,
};

/// the hire of a building's master or another of its type's jobs (he_c.c he_RunHireMaster); the building is the
/// record's from_id
pub const MasterHire = extern struct {
    /// the index of the job in the building type's jobs, 0 the master (the windows look for the running master
    /// hire by it)
    job: u8,
    /// the hires left
    left: i32,
    /// the objId the hired character walks to; 0 the building's main room, -1 its outside room
    target: i32,
    pad0c: [4]u8,
    /// the netId of the character hired, HE_NO_HIRE none
    hired: i32,
};

/// the replacement of a building's object by its upgrade (he_c.c he_RunObjectUpgrade); the building is the record's
/// from_id
pub const ObjectUpgrade = extern struct {
    /// the upgrade's object prototype, waited for its production time
    good: u16,
    /// the objId of the object upgraded
    from: i32,
    /// the objId of the upgraded object, -1 none
    made: i32,
    /// nonzero: a master's character with the work order bit gets the news (the AI's upgrades)
    notify: i32,
};

/// a building offered for sale (he_c.c he_RunBuildingSale)
pub const BuildingSale = extern struct {
    building: i32,
    /// the asking price, which the buyer's money must cover
    price: i32,
    pad08: [4]u8,
    /// the rounds run; a buyer is looked for from 2 on
    rounds: i32,
};

/// the repair of a building's state (he_c.c he_RunRepair)
pub const Renovation = extern struct {
    building: i32,
    /// the state points still to repair
    points: i32,
    pad08: [4]u8,
    /// the planned end: 10 minutes per point, less for a higher ranked character (the panel's progress)
    until: Clock,
};

/// the upgrade of a building to its type's next level (he_c.c he_RunUpgrade)
pub const BuildingUpgrade = extern struct {
    building: i32,
};

/// a room built into a building (he_c.c he_RunRoomUpgrade)
pub const RoomUpgrade = extern struct {
    building: i32,
    /// the upgrade good built in
    good: u16,
};

/// the demolition of a building (he_c.c he_RunDemolish)
pub const Demolition = extern struct {
    building: i32,
};

/// an offer to buy a building from its master (he_c.c he_RunBuyBuilding)
pub const PurchaseOffer = extern struct {
    building: i32,
    price: i32,
    /// the buyer's netId
    buyer: i32,
};

/// a loan between a bank's owner and another character (he_c.c he_RunKredit)
pub const Loan = extern struct {
    /// the bank
    building: i32,
    /// the netId of the other party, between whom and the record's character the money moves
    partner: i32,
    amount: i32,
    /// the term in days
    days: i32,
    days_left: i32,
    /// the rate, which the law against usury checks
    interest: i32,
    /// the payback date, at 8:00
    due: Clock,
};

/// a worker's harvest of a plant on a building's vegetation map (he_c.c he_RunHarvest)
pub const Harvest = extern struct {
    building: i32,
    /// the worker's netId, also the spot of its cutscene
    worker: i32,
    pad08: [4]u8,
    /// the plant's id on the map
    plant: i32,
    /// the plant's type when the harvest began: the good the character panel shows for the work
    type: u16,
};

/// the gathering of herbs by a building's workers (he_c.c he_RunHerbGathering); the gatherers are the record's ids
pub const HerbGathering = extern struct {
    /// the gatherers in ids
    count: u8,
    /// the good gathered, 0 none
    good: u16,
    /// the room of the record's building the gatherers come back to
    room: i32,
    /// the nearest field building they gather at
    field: i32,
};

/// the hunt of animals by a building's workers (he_c.c he_RunAnimalHunt); the hunters are the record's ids
pub const AnimalHunt = extern struct {
    /// the hunters in ids
    count: u8,
    /// the good caught
    good: u16,
    pad04: [4]u8,
    /// the room of each hunter's workplace it goes to
    room: i32,
};

/// a stay at a building that raises one skill of a character (he_c.c he_RunStudy)
pub const Study = extern struct {
    /// the skill raised, up to 252
    skill: u8,
    /// the character's netId
    character: i32,
    /// the objId of its room in the building, -1 none
    room: i32,
    /// the latest end: 6 units after the first due clock
    until: Clock,
};

/// a secret meeting (he_c.c he_RunSecretMeeting)
pub const SecretMeeting = extern struct {
    pad00: [8]u8,
    /// when it is due
    due: Clock,
};

/// a spy sent after a character (he_c.c he_RunSpying)
pub const Spying = extern struct {
    /// the building it starts from; none: one picked near the victim
    target: i32,
    pad04: [4]u8,
    /// the building the walk is at, -1 at the start
    at: i32,
    pad0c: [4]u8,
    /// the walk over the buildings: the index it is at, random
    cursor: i32,
    /// the walk's stride
    step: i32,
    /// the netId of the character spied on
    victim: i32,
    /// the end: 3 days and `days` from the start
    until: Clock,
    /// the netId of the spy made, -1 none
    spy: i32,
    pad30: [8]u8,
    /// the money the record's character pays for the spy
    fee: i32,
    /// the days of spying asked for
    days: i32,
};

/// a building's sabotage by a hired saboteur (he_c.c he_RunSabotage); the saboteur comes from and goes back to the
/// record's from_id
pub const Sabotage = extern struct {
    /// the building attacked
    target: i32,
    pad04: [0x12]u8,
    /// the explosions set off so far
    blasts: u8,
    /// the saboteur's netId, -1 none
    saboteur: i32,
    /// the crime the accusation made when the watch saw it, -1 none
    crime: i32,
    /// the watch event that caught the saboteur
    watch: i32,
    /// the money the record's character pays for it
    fee: i32,
};

/// a character beaten up by a hired thug (he_c.c he_RunBrawl); the thug comes from and goes back to the record's
/// from_id
pub const Brawl = extern struct {
    /// the place the accusations name, which must still exist when the watch's proof is sent
    place: i32,
    pad04: [4]u8,
    /// the netId of the character beaten up
    victim: i32,
    pad0c: [0x10]u8,
    /// the thug's netId, -1 none
    thug: i32,
    /// the crime the accusation made when the watch saw it, -1 none
    crime: i32,
    /// the building the thug goes to: the victim's home, else one of its buildings, else one near it
    meet: i32,
    /// the watch event that caught the thug
    watch: i32,
    /// the money the record's character pays for it
    fee: i32,
};

/// a carousal at the record's from_id (he_c.c he_RunCarousal)
pub const Carousal = extern struct {
    /// the money paid; the relation change is spent / 1000 * 20
    spent: i32,
};

/// a bribe offered to a jailer (he_c.c he_RunBribeJailer)
pub const Bribe = extern struct {
    /// the netId of the held character the payment frees
    held: i32,
    /// the netId of the jailer asked
    jailer: i32,
    amount: i32,
};

/// a thieves' guild's kidnap of a character (he_c.c he_RunKidnap)
pub const Kidnap = extern struct {
    /// the victim's netId
    victim: i32,
    /// the building the gang goes to for the victim
    target: i32,
    guild: i32,
};

/// a kidnapped character held by a thieves' guild (he_c.c he_RunRansom)
pub const Ransom = extern struct {
    /// the victim's netId
    victim: i32,
    guild: i32,
    /// the time of the kidnap
    since: Clock,
};

/// the ransom asked of a kidnapped character (he_c.c he_RunRansomDemand)
pub const RansomDemand = extern struct {
    /// the victim's netId, who is asked to pay
    victim: i32,
    /// the netId of the guild's master, who is paid
    master: i32,
    ransom: i32,
};

/// a thieves' guild's break-in (he_c.c he_RunBurglary); the gang is the record's ids
pub const Burglary = extern struct {
    /// the building broken into
    target: i32,
    /// the guild the gang comes from
    guild: i32,
    /// the crime the accusation made when the watch saw it, -1 none
    crime: i32,
    /// the patrol event that saw it
    watch: i32,
    /// that patrol's start building, which counts the reward
    guard_building: i32,
};

/// a character's master exam (he_c.c he_RunMasterExam)
pub const MasterExam = extern struct {
    /// the netId of the character examined
    character: i32,
    pad04: [8]u8,
    /// the runs left: counted down once per run, below 0 the event ends
    runs_left: i32,
};

/// the announcement of a master exam (he_c.c he_RunMasterExamNotice)
pub const ExamNotice = extern struct {
    /// the netId of the character asked
    character: i32,
    /// its job when asked
    job: i32,
};

/// a passed master exam (he_c.c he_RunMasterExamPassed)
pub const ExamPassed = extern struct {
    /// the netId of the character
    character: i32,
    /// the character's job when the record first ran
    job: u8,
    /// the job it gets: job - 1; 0 until the first run sets both
    new_job: u8,
};

/// a money messenger paying out a bank's money in a town (he_c.c he_RunMoneyMessenger)
pub const MoneyMessenger = extern struct {
    /// the bank the money goes out from
    building: i32,
    /// the town slot whose money it pays out
    town: u8,
    /// the amount, the messenger's fee taken
    amount: i32,
};

/// a worker's dismissal (he_c.c he_RunDismissal)
pub const Dismissal = extern struct {
    /// the worker's netId
    worker: i32,
};

/// a character's promotion (he_c.c he_RunPromotion)
pub const Promotion = extern struct {
    /// the netId of the character promoted
    character: i32,
};

/// a worker giving notice (he_c.c he_RunWorkerQuits)
pub const WorkerQuits = extern struct {
    /// the worker's netId
    character: i32,
};

/// a worker hired away by another master (he_c.c he_RunWorkerTheft)
pub const WorkerTheft = extern struct {
    /// the worker's netId
    character: i32,
};

/// the town's daily routine over the characters (he_c.c he_RunRoutine)
pub const Routine = extern struct {
    /// the ai_Chars index of the last character sent, 0 at the start
    next: i32,
};

/// spies sent to a building (he_c.c he_RunBuildingSpying); the spies are the record's ids
pub const BuildingSpying = extern struct {
    /// the building spied on
    target: i32,
    /// the spies' building, whose owner gets the report
    home: i32,
};

/// a gang lying in wait at a scene object for passing transports (he_c.c he_RunAmbush); the gang is the record's ids
pub const Ambush = extern struct {
    /// the scene object's name (one with "STADT" sets the fight's town variant)
    place: [0x20]c_char,
    /// when it gives up
    until: Clock,
    pad2e: [6]u8,
    /// the fight party's id
    party: i32,
    /// the gang's mean fighting skill
    skill: u32,
};

/// an attack of a building by another one's gang (he_c.c he_RunAttack); the gang is the record's ids
pub const Attack = extern struct {
    /// the building attacked
    target: i32,
    /// the gang's building, which it starts from and goes back to
    start: i32,
    pad08: [4]u8,
    /// the fight party's id
    party: i32,
};

/// a great fire (he_c.c he_RunFire)
pub const Fire = extern struct {
    /// [0] the burning building, [1 ..] the buildings within radius of it, -1 none
    buildings: [16]i32,
    /// the building of buildings[0]
    center: i32,
    radius: i32,
};

/// a burning building (he_c.c he_RunBurn)
pub const Burning = extern struct {
    building: i32,
    /// the burning time, scaled by the allocation
    duration: i32,
    state: u8,
    /// the characters sent to fetch water, -1 none
    helpers: [16]i32,
    /// the fire event whose message started it
    fire: i32,
    /// the last destruction voice's tick
    voice_at: u32,
    pad54: [4]u8,
    /// nonzero: the owner gets the message box
    news: u8,
};

/// a storm (he_c.c he_RunStormEvent)
pub const Storm = extern struct {
    /// the buildings it hits, [0] the target, -1 none
    buildings: [16]i32,
    /// nonzero: the next run damages the buildings once, then clears it
    due: u8,
    radius: i32,
};

/// a character's healing (he_c.c he_RunHealing)
pub const Healing = extern struct {
    /// the netId of the character healed
    character: i32,
    /// the health left to heal
    amount: u32,
    /// the next run (the panel's progress)
    end: Clock,
    /// the room object the character is sent to, -1 none
    room: i32,
};

/// a worker for a new business (he_c.c he_RunInitBusiness)
pub const NewWorker = extern struct {
    pad00: [4]u8,
    /// the netId of the worker hired, -1 none
    worker: i32,
    /// the building that gets the worker
    building: i32,
    pad0c: [4]u8,
    /// the share of the reward paid to the building's owner, 0 none
    share: i32,
};

/// a player's character dying (he_c.c he_RunDiePlayer)
pub const PlayerDeath = extern struct {
    /// the character's netId
    character: i32,
};

/// a character's death and funeral (he_c.c he_RunKillPlayer)
pub const Kill = extern struct {
    /// the netId of the character to die
    character: i32,
    /// its funeral party's id, -1 none
    party: i32,
};

/// the town's night watchman (he_c.c he_RunNightWatch)
pub const NightWatch = extern struct {
    /// the voice source of the announcements
    speaker: i32,
};

/// a gang's raid of a building (he_c.c he_RunRobbery); the gang is the record's ids
pub const Robbery = extern struct {
    /// the building raided
    target: i32,
    /// the gang's building, where it goes back to
    home: i32,
    /// the crime the accusation made when the watch saw it, -1 none
    crime: i32,
    /// the patrol event that saw it
    watch: i32,
    /// that patrol's start building, which counts the reward
    guard_building: i32,
};

/// the tutorial's hints (he_c.c he_RunHint)
pub const Hint = extern struct {
    /// the hint the run is at
    entry: i32,
};

/// the tips (he_c.c he_RunTip)
pub const Tip = extern struct {
    /// the tip the run is at
    entry: i32,
};

/// a graveyard owner's haunting of a character (he_grave.c he_RunHaunting)
pub const Haunting = extern struct {
    /// the victim's building the haunter goes to
    home: i32,
    /// the netId of the character haunted
    victim: i32,
    /// the netId of the character who haunts, -1 none
    haunter: i32,
    /// the money paid for it
    paid: i32,
};

/// a graveyard owner's "breath of decay" on a character (he_grave.c he_RunDecay)
pub const Decay = extern struct {
    /// the victim's building the agent goes to
    home: i32,
    /// the netId of the character it is against
    victim: i32,
    /// the netId of the character who goes
    agent: i32,
    /// the price
    paid: i32,
    /// 1 when the victim aged, 0 when it failed
    aged: i32,
};

/// a character's plunder round over buildings (he_grave.c he_RunPlunder)
pub const Plunder = extern struct {
    /// the netId of the character who walks the round
    agent: i32,
    /// the index of the building being plundered
    at: i32,
    /// the buildings to plunder
    buildings: [5]i32,
    /// the character picked at each building
    victims: [5]u16,
};

/// the insurance deal a plunder offers (he_grave.c he_RunPlunderOffer)
pub const PlunderOffer = extern struct {
    /// the netIds of the client, the agent and the victim, then the price (he_PlunderTakePrice's order)
    deal: [4]i32,
};

/// a master's production job at a graveyard (he_grave.c he_RunMasterWork); the workers are the record's ids, the
/// building its from_id
pub const Masterwork = extern struct {
    /// the good produced
    good: u16,
    /// the units made so far
    made: f32,
    /// the working minutes left
    left: i32,
    /// the time the last production step counted up to
    since: Clock,
};

/// a worker's care of a grave (he_grave.c he_RunGraveCare); the worker is the record's ids[0]
pub const GraveCare = extern struct {
    /// the care done so far
    done: f32,
    /// the grave's size: the list of the graveyard it is in
    size: i32,
    /// the entry in that list
    entry: u8,
    /// the working minutes left
    left: i32,
    /// the time the last care step counted up to
    since: Clock,
};

/// a death pact's due day (he_grave.c he_RunPactDue)
pub const PactDue = extern struct {
    /// the amount the character pays when it can
    price: i32,
};

/// a character's training at a graveyard (he_grave.c he_RunGraveTraining)
pub const GraveTraining = extern struct {
    /// the netId of the character trained
    trainee: i32,
    /// the skill trained
    skill: i32,
    /// the building's object it trains at, -1 none
    object: i32,
    /// the time the training ends
    until: Clock,
};

/// a meeting in a building that spreads a disease (he_grave.c he_RunMeeting)
pub const Meeting = extern struct {
    building: i32,
    /// the radius kind of the disease spread, at most 2
    radius: i32,
    /// the meeting's kind, at most 2
    kind: i32,
    /// the rounds held, up to 4
    rounds: i32,
};

/// the scene object shown for a meeting (he_grave.c he_RunMeetingScene)
pub const MeetingScene = extern struct {
    /// the meeting event it is shown for
    partner: i32,
    pad04: [4]u8,
    /// the meeting's kind: 2 / 1 / other the big / middle / small script
    kind: i32,
};

/// the offer to extend a grave's lease (he_grave.c he_RunGraveLease)
pub const GraveLease = extern struct {
    /// the graveyard
    building: i32,
    /// the grave's size, an index into the grave names
    size: i32,
    /// the grave's entry of that size
    entry: u8,
    price: i32,
    /// the years the lease is extended by
    years: u16,
};

/// a graveyard worker's theft (he_grave.c he_RunGraveyardTheft)
pub const GraveyardTheft = extern struct {
    /// the worker's netId
    worker: i32,
};

/// a gypsy's approach to a player (he_gypsy.c he_RunGypsyApproach)
pub const GypsyApproach = extern struct {
    /// the approach: 0 a disease .. 5 and above a slowdown
    approach: i32,
    /// the gypsy's netId
    figure: i32,
};

/// a gypsy's curse on a character (he_gypsy.c he_RunGypsyCurse)
pub const GypsyCurse = extern struct {
    /// the netId of the gypsy the curse pays, -1 when the cursed character is the gypsy himself
    gypsy: i32,
    /// the netId of the cursed character
    cursed: i32,
};

/// a play staged in a theatre (he_gypsy.c he_RunTheaterPlay)
pub const TheaterPlay = extern struct {
    /// the play, its title the text TXT_MN_THEATERSTUECK_HEAD + it; compared unsigned
    play: u32,
};

/// a jugglers' show touring the town's buildings (he_gypsy.c he_RunCircusShow); the figures are the record's ids
pub const CircusShow = extern struct {
    /// the takings so far
    income: i32,
    /// the show's time left, 0x78 less per round
    time_left: i32,
    pad08: [8]u8,
    /// the index into classes the room search starts at, one more per round
    start: i32,
    /// the building classes the room search looks up
    classes: [4]u16,
    /// the goods objects the show was given, 0 for a free one
    objects: [4]u16,
    /// the building the show is at, -1 none yet
    building: i32,
};

/// a secret room's deed against a character (he_secret.c he_RunSecretRoom)
pub const SecretRoom = extern struct {
    /// the building the agent goes to; of a spy hunt the spy's spied building or one picked
    target: i32,
    /// the secret room's building: the agent is spawned there and goes back to it
    home: i32,
    /// the netId of the character the deed is against
    victim: i32,
    /// the netId of the agent spawned for it
    agent: i32,
    /// 1 an attack, 2 an accusation, 3 a spy hunt, 4 the domicile deed
    way: i32,
    /// of an attack its strength
    strength: i32,
    /// of a spy hunt the spying event followed, -1 none
    spy_event: i32,
    /// of a spy hunt 1 while it follows a spy, 0 while it searches
    hunting: i32,
    pad20: [4]u8,
    /// of a spy hunt the tries at catching the spy followed
    tries: i32,
};

/// a block on a building's secret room deeds against a character (he_secret.c he_NoEvent9aFor)
pub const SecretRoomBlock = extern struct {
    building: i32,
    /// the character's netId
    character: i32,
};

/// a domicile deed's end (he_secret.c he_RunDomizilEvent)
pub const Domicile = extern struct {
    /// the victim's netId
    victim: i32,
    /// the netId of the secret room's owner
    owner: i32,
};

/// an alchemist's research of a new recipe (he_recipe.c he_RunRecipeResearch)
pub const RecipeResearch = extern struct {
    /// the researching character's netId
    alchemist: i32,
    /// the recipe found
    recipe: i32,
    /// the research minutes left
    left: i32,
    /// the research minutes at the start
    total: i32,
    /// the clock the minutes worked are counted from
    worked: Clock,
};

/// an alchemist's improving of a recipe (he_recipe.c he_RunResearchRecipe) or training of a talent
/// (he_RunTrainShare)
pub const AlchemistStudy = extern struct {
    /// the character's netId
    character: i32,
    /// the recipe or the talent
    id: i32,
    /// the progress this study makes
    progress: f32,
    /// the minutes left
    amount: i32,
    /// the minutes it started with
    start: i32,
    /// the clock the elapsed minutes are measured from
    clock: Clock,
};

/// an alchemist's day in the laboratory (he_recipe.c he_RunAlchemistDay)
pub const AlchemistDay = extern struct {
    /// nonzero: the next run adds a bonus to the alchemist's contentment instead of the roll
    bonus: i32,
};

/// a courtship (he_person.c he_RunCourtship), of two characters of different sex
pub const Courtship = extern struct {
    /// the netId of the courting character
    suitor: i32,
    /// the netId of the character courted
    courted: i32,
    pad08: [4]u8,
    /// the rounds held
    round: i8,
    /// the rounds it takes (ai_CourtshipRounds of the two)
    rounds: i8,
    /// 1 once a round drew new picks, which a gift pays for
    drawn: u8,
    /// 1 once the two are each other's relatives[0] and the wedding party is sent
    done: u8,
    /// the gifts' values: three of twelve shuffled from half the suitor's level on (he_DrawPairPicks)
    picks: [3]u8,
    pad13: u8,
    /// per pick (pick + 1) * the two's worths (gm_GetWorth, each at least 32000) / 640
    prices: [3]i32,
};

/// a blackmail, or a refused interrogation (he_person.c he_AllocBlackmail)
pub const Blackmail = extern struct {
    /// the netId of the blackmailer, of an interrogation the interrogator
    blackmailer: i32,
    /// the netId of the character blackmailed or interrogated
    victim: i32,
    /// 0 a blackmail; 1 / 2 the interrogation's variant (trialwin.c ai_SendInterrogationRefusal), its news by it
    interrogation: i32,
    /// 1 while the two's marks (AI_STANDING_BLACKMAILER / AI_STANDING_BLACKMAILED) are this record's: one refused
    /// because a partner was marked already leaves those of the other blackmail
    marks: i32,
};

/// the question to the insulted whether he challenges his insulter to a duel (he_person.c he_RunDuelChallenge)
pub const DuelChallenge = extern struct {
    /// the id of its insult event
    insult: i32,
};

/// an insult by letter (he_person.c he_AllocInsult)
pub const Insult = extern struct {
    /// the netId of the insulter
    insulter: i32,
    /// the netId of the character insulted
    insulted: i32,
    /// the letter's first text, the first value of the challenge's news
    occasion: u16,
    /// the letter's second text, the third value of that news
    text: u16,
    /// 1 while the two's quarrel marks (AI_STANDING_QUARREL) are this record's: a declined or refused insult
    /// leaves those of another quarrel
    marks: i32,
};

/// a lover kept and paid by a character (he_person.c he_RunLover)
pub const Lover = extern struct {
    /// the netId of the character who keeps the lover and pays
    keeper: i32,
    /// the netId of the lover, flagged HE_LOVER_FLAG while it lasts
    lover: i32,
    /// the days paid
    days: i32,
    /// what the keeper pays a day
    pay: i32,
    /// the year of the last affair (once a year), -1 none
    affair_year: i32,
};

/// a threatening letter (he_person.c he_AllocThreat)
pub const Threat = extern struct {
    /// the netId of the character threatened
    victim: i32,
    /// the netId of the threatener
    threatener: i32,
};

/// an intimidation (he_person.c he_AllocIntimidate)
pub const Intimidation = extern struct {
    /// the netId of the intimidator
    intimidator: i32,
    /// the netId of the character intimidated
    victim: i32,
};

/// a watch: guards walking from the target building along its way and back (he_person.c he_RunPatrol)
pub const Patrol = extern struct {
    /// the id of the building watched
    target: i32,
    /// the id of the building the guards start from and go back to
    start: i32,
    /// up to four buildings near the target, in a random order, -1 none
    way: [4]i32,
    /// the guards' netIds, -1 a free place
    guards: [4]i32,
    /// the id of the attack bound to the watch (he_c.c he_WatchCatchesHere), HE_WATCH_FREE none
    wait: i32,
    /// the index into way of the next way point
    step: i32,
    /// the rounds walked
    round: u8,
};

/// a raid on a building (he_person.c he_RunRaid); the raiders are the record's ids
pub const Raid = extern struct {
    /// the id of the building raided
    target: i32,
    /// the id of the building the raiders start from and go back to
    start: i32,
    pad08: [4]u8,
    /// the id of the raid's fight party (cm_PartyById), -1 none
    party: i32,
};

/// the meetings at an inn's regulars' table (he_person.c he_RunStammtisch)
pub const InnMeeting = extern struct {
    /// the inn building's id
    inn: i32,
    /// when the next meeting is held: a day on, at a random hour 0x13 .. 0x16
    meeting: Clock,
    pad12: [2]u8,
    /// 1 after the start, counted down and up again by the run handler
    state: i32,
};

/// a trial's kind and day; the clock follows the kind unaligned, as the original's words lie
pub const TrialAt = extern struct {
    pub const c_name = "AITRIALAT";
    pub const c_pack = 1;

    /// the trial kind compared between the pending trials (CMPARTY.offerKind of its party)
    kind: i8,
    /// now + a day at 10:00, or a day after an older pending trial of another accuser (he_person.c he_AllocTrial)
    clock: Clock align(1),
};

/// a trial (he_person.c he_RunTrial; trialwin.c ai_OpenTrial)
pub const Trial = extern struct {
    /// the netIds of the accuser, the accused, the judge, two assessors and the holder of the office 0x11, -1 none
    seats: [6]i32,
    at: TrialAt,
    pad27: u8,
    /// the answer to the crimes' hand-over (cm_SendHandOverCrimes): CM_SLOT_DONE or CM_SLOT_REFUSED
    crimes_answer: i32,
};

/// a denunciation to a judge (he_person.c he_RunDenounceMsg)
pub const Denunciation = extern struct {
    /// the netId of the character denounced
    culprit: i32,
    /// the netId of the denouncer
    denouncer: i32,
    /// the netId of the judge asked
    judge: i32,
};

/// pamphlets spread against a character (he_person.c he_RunPamphlet)
pub const Pamphlet = extern struct {
    /// the end of the spreading: a day after its start
    until: Clock,
    pad0e: [2]u8,
    /// the netId of the character the pamphlet is against
    victim: i32,
    pad14: u8,
    /// the text variant the notice board shows (0x1916 + it; ai_NoticeBoardWindow)
    text: u8,
    pad16: [2]u8,
    /// the ai_Chars index the next round starts at
    next: i32,
    /// the step from one character to the next (mod 0x300), a random ai_CharWalkSteps entry
    stride: i32,
    /// the characters left to visit
    left: i32,
    /// the event character's skill 4, mixed with each visited character's to the opinion's change
    skill: f32,
};

/// an invitation to a feast (he_person.c he_RunFeastInvitation)
pub const FeastInvitation = extern struct {
    /// the feast's time, which the invitation prints
    when: Clock,
    pad0e: [2]u8,
    /// where the guests are kept: 0 the feast table object of the building the event is from, 1 the feast event
    from: i32,
    /// of from 1 the id of that feast event
    feast: i32,
};

/// a feast (he_person.c he_RunFeast)
pub const Feast = extern struct {
    /// the guests' netIds, read when the building has no feast table object
    guests: [4]i32,
    /// the menu pick (AIGRP.essen)
    menu: u8,
    /// the musicians' pick (AIGRP.musik)
    music: u8,
    pad12: [2]u8,
    /// 1: the alloc handler sends the guests the invitation
    invite_guests: i32,
};

/// the robber knights' countdown (he_person.c he_RunRobberKnights)
pub const RobberKnights = extern struct {
    /// the runs left, counted down once per run; 0 frees the event
    runs: u8,
};

/// the offer to invest in the town (he_person.c he_RunInvestmentOffer)
pub const InvestmentOffer = extern struct {
    pad00: [4]u8,
    /// the sum the message box asks to invest (HE_INVESTMENT_SHARE of the character's worth), paid on yes
    fee: i32,
};

/// an investment's return (he_person.c he_RunInvestmentReturn)
pub const InvestmentReturn = extern struct {
    /// the runs left before it pays, counted down
    wait: u8,
    pad01: [3]u8,
    /// the sum invested: twice it or half of it is paid back
    stake: u32,
};

/// the plague, carried from building to building (he_person.c he_RunPlague)
pub const Plague = extern struct {
    /// the targets left, counted down at every infected one
    left: i32,
    /// the walk over the 0x100 buildings: the index it is at
    walk: i32,
    /// the walk's step, a random ai_RandomStrides entry
    step: i32,
    pad0c: [4]u8,
    /// the four carriers' netIds, -1 none
    carriers: [4]i32,
    /// the id of the building the carriers are sent to
    target: i32,
    /// the id of the start building, where they go back after each target
    home: i32,
};

/// a child's apprenticeship, paid by a parent (he_person.c he_RunApprenticeship)
pub const Apprenticeship = extern struct {
    /// the netId of the parent who pays; the rounds' cost goes to its AP events, the end's news to it
    parent: i32,
    /// the job the child gets at the end; its title group picks the two skills raised
    job: u8,
    pad05: [3]u8,
    /// the cost of a round
    cost: i32,
    /// the rounds held, the third moves the event to its end
    rounds: u8,
};

/// a child's university course in five steps, paid by a parent (he_person.c he_RunUniversity)
pub const University = extern struct {
    /// the netId of the parent who pays
    parent: i32,
    pad04: [4]u8,
    /// the cost of a step
    cost: i32,
    /// the two skills each step raises (ai_ApplyTrialStep's index 0 .. 4)
    skills: [2]u8,
    /// the steps taken, 5 end it
    steps: u8,
};

/// a character's training of a talent (he_person.c he_RunTraining)
pub const TalentTraining = extern struct {
    /// the most the skill rises
    base: u8,
    /// the random amount taken off base, larger the higher the skill
    range: u8,
    /// the skill trained (AICHAR.skills index)
    skill: u8,
};

/// a human's skill reaching a new level, asked as a question (he_person.c he_RunSkillUp)
pub const SkillUp = extern struct {
    /// the skill (AICHAR.skills index)
    skill: u8,
    pad01: [3]u8,
    /// its new level: below 6 its level's news, else the skill's master news
    level: i32,
    /// one of six texts per skill
    variant: i32,
};

/// the bard's song in the town (he_person.c he_RunBard; lcdom.c ai_BardWindow sells it)
pub const Bard = extern struct {
    /// the hmt record the song is about (hmt_GetSong); the record count before the first draw
    song: u16,
    /// its text offset (hmt_SongTextId)
    text_offset: u16,
    pad04: [4]u8,
    /// the id of the bard's script (barde_create.esc), -1 none
    script: i32,
};

/// a bonus or malus on two skills for a time (he_person.c he_RunSkillBonus; f3gmt.c gm_GetSkill adds it)
pub const SkillBonus = extern struct {
    skill1: u8,
    skill2: u8,
    pad02: [2]u8,
    /// the bonus on skill1, negative a malus
    add1: f32,
    /// the bonus on skill2
    add2: f32,
    /// the hours it lasts
    hours: i32,
};

/// the town's daily round over its characters: the accidents 0x66, the inn's guests 0x68, the diseases 0x70
/// (he_person.c he_RunAccidentSim, he_RunInnSim, he_RunDiseaseSim)
pub const TownSim = extern struct {
    /// the ai_Chars index the next run starts at
    cursor: i32,
    /// the stride through ai_Chars, one of 16 numbers prime to 0x300; 0: not started, the next run picks one and a
    /// random cursor
    step: i32,
    /// the characters visited this round
    done: i32,
};

/// the town's newcomers and dead of a round (he_person.c he_RunPopulation)
pub const Population = extern struct {
    /// the newcomers and the dead of this round
    count: i32,
    /// the chance of the next newcomer or death
    chance: f32,
    /// what each failed draw takes off the chance
    step: f32,
    /// the netId of the newcomer created, -1 none
    newcomer: i32,
};

/// a Domizil good's effect shown on a building (he_person.c he_RunEffectEvent)
pub const Effect = extern struct {
    /// the id of the building
    building: i32,
    pad04: [4]u8,
    /// now + the good's duration
    end: Clock,
    /// the Domizil good (G9DOMIZIL.id)
    good: u16,
};

/// a building's characters sent home (he_person.c he_RunSendHomeEvent)
pub const SendHome = extern struct {
    /// the id of the building
    building: i32,
    /// now + the duration of the good that sends them
    until: Clock,
};

pub const Vector = @import("vector.zig").Vector;

/// the plague's reaper, flying from building to building, each human's display (he_person.c he_RunReaper)
pub const Reaper = extern struct {
    /// the id of the building it flies back to once left has run out
    home: i32,
    /// the id of the building it starts from
    from: i32,
    /// the id of the building it flies to
    to: i32,
    /// the ai_Buildings index the search for the next target starts at
    next: i32,
    /// the search's step (mod 0x100)
    step: i32,
    /// the targets left to visit
    left: i32,
    /// 1 once its object was created: pos and rot hold where
    placed: i32,
    pad1c: [8]u8,
    /// the object's position
    pos: Vector,
    pad30: [4]u8,
    /// the object's rotation angles
    rot: Vector,
    /// tb_GameTicks at its last placing or move, 0 after a load
    clock: u32,
};

/// a character's walk through the town, a slot of the walk event
pub const WalkSlot = extern struct {
    pub const c_name = "HEWALKSLOT";

    /// the walking character's netId, -1 free
    chr: i32,
    /// the id of the building it walks to
    target: i32,
    /// the walk's stage counter
    stage: u8,
    /// flags: 1 counted, 4 done, 0x10 played, 0x20 a character with +0x1f0, 0x40 held
    state: u8,
    /// the step through ai_Buildings (a random ai_RandomStrides entry)
    step: u8,
    /// the ai_Buildings index of the building
    bld_index: u8,
    /// the hour the character was held at, 0xff none
    hold_hour: u8,
    pad: [3]u8,
};

/// the town's walkers (he_person.c he_RunWalk)
pub const Walk = extern struct {
    slots: [10]WalkSlot,
};

/// a riot or an uprising: six figure groups in turn (he_person.c he_RunSixGroupEvent)
pub const Riot = extern struct {
    /// 0 the riot (AUFRUHR), 1 the uprising (AUFSTAND), which also lets the officials of level 6 / 9 send office
    /// messages
    mode: i32,
    /// the six figure groups, a shuffle of 1 .. 6
    groups: [6]i32,
};

/// a business audit by an inspector (he_person.c he_RunAudit); the one who ordered it is the event's character
pub const Audit = extern struct {
    /// the inspector figure's netId
    inspector: i32,
    /// the audited building's id
    building: i32,
    /// the building the inspector goes back to
    home: i32,
    /// the room object there
    home_room: i32,
};

/// a patrol of the surroundings gathering at a place (he_person.c he_RunCountryPatrol); its figures are the
/// event's ids
pub const CountryPatrol = extern struct {
    /// the name of the scene object the figures gather at; an ambush of another character at the same place is its
    /// opponent
    place: [0x20]c_char,
    /// the building the figures go back to (the fight party's attacker building)
    home: i32,
    /// the room object there
    home_room: i32,
    /// the id of the fight party, -1 none
    party: i32,
};

/// a lease auction of a building (he_person.c he_RunLeaseAuction)
pub const LeaseAuction = extern struct {
    /// the id of the building auctioned
    building: i32,
    /// the start price; a bidder must be worth at least as much
    price: i32,
};

/// a title's ceremony (he_person.c he_RunTitleCeremony)
pub const TitleCeremony = extern struct {
    /// the title given: 2 the citizenship, 7 .. 9 the highest ones
    title: u8,
    pad01: [3]u8,
    /// the netId of the character who gets it
    character: i32,
    /// 1 once the title was sent as the character's field
    sent: i32,
};

/// the master exam's question to a character (he_person.c he_RunExamQuestion)
pub const ExamQuestion = extern struct {
    pad00: [4]u8,
    /// the id of the exam offer that asks
    offer: i32,
};

/// the master exam's offer (he_person.c he_RunExamOffer)
pub const ExamOffer = extern struct {
    /// the netId of the character it is for
    character: i32,
    /// 1 when the player said yes to the question
    accepted: i32,
};

/// a delay of some days (he_person.c he_RunDelay)
pub const Delay = extern struct {
    /// the days still to wait, one counted off per day, 0 frees the event
    days: i32,
};

/// a conversion of the town's faith (he_person.c he_RunConversion)
pub const Conversion = extern struct {
    /// the characters still to turn
    left: i32,
    /// the rounds (days) left
    rounds: i32,
    /// the faith (AICHAR.faith, 0 / 1) turned into the other
    from: i32,
};

/// the applicants for an open office (he_person.c he_RunApplicants)
pub const Applicants = extern struct {
    /// the office kind applied for (amt_GetOpenOffice), 0 none
    office: i32,
    /// the highest office kind looked at
    max_kind: i32,
    /// the netIds of the two created applicants, -1 none
    applicants: [2]i32,
};

/// the award of an imperial office (he_person.c he_RunOfficeAward)
pub const OfficeAward = extern struct {
    /// the clock of the award, shown in the news
    when: Clock,
    pad0e: [2]u8,
    /// the netId of the character who gets the office
    character: i32,
    /// the office kind 0x23 .. 0x25 (the voice and the news by it)
    office: i32,
};

/// an AI message the random-message event runs (he_person.c he_RunRandomMessage; rmsg.c's callbacks take it)
pub const RandomMessage = extern struct {
    pub const c_name = "G14MSG";

    /// the netId of the character it is for
    id: i32,
    /// the message type 0 .. 0x44, the table index; its text 0x12e7 + type
    type: u16,
};

/// a random journeyman sent to a building (he_person.c he_RunGeselle)
pub const RandomJourneyman = extern struct {
    /// the netId of the character the news goes to
    character: i32,
    /// the id of the building the journeyman is sent to
    building: i32,
    /// the objId of the building's main object: where he goes, the news box's jump target
    room: i32,
    /// the text id of the news
    news: u16,
    pad0e: [2]u8,
    /// the netId of the journeyman its hire made, -1 none
    hired: i32,
};

/// a couple's offspring on its way (he_person.c he_RunOffspring)
pub const Offspring = extern struct {
    /// stage 0: the chance built up run by run; stage 1: the runs waited, to 3
    progress: f32,
};

/// a pickpocket gang at work (he_person.c he_RunGang); the members are the record's ids
pub const PickpocketGang = extern struct {
    /// the buildings the members are sent to, -1 at the start
    targets: [6]i32,
    /// the start; after 0x1e0 minutes the gang is collected
    start: Clock,
    /// the member the run handles next
    next: u8,
    pad27: u8,
    /// the netId of the gang's leader
    leader: i32,
    /// the members the gang has (ids not -1)
    members: u8,
};

/// a protection money collection (he_person.c he_RunProtection); the collector is the event's character
pub const Protection = extern struct {
    /// the collector figure's netId
    collector: i32,
    /// the victim building's id, whose owner pays
    victim: i32,
    /// the protection money
    amount: i32,
    /// -1 open, 0 refused, 1 paid, 2 asked a player (the question 0x63)
    answer: i32,
    /// the collector's building, which counts the money, -1 none
    home: i32,
    /// the room object there the collector goes back to
    home_room: i32,
};

/// the question to a player whether he pays protection money (he_person.c he_RunProtectionAsk)
pub const ProtectionQuestion = extern struct {
    /// the id of the protection event it answers
    protection: i32,
};

/// a robbery from an inn's dark corner (he_person.c he_RunDarkCorner)
pub const DarkCorner = extern struct {
    /// the netId of the carrier figure its creation made, -1 none
    carrier: i32,
    /// the id of the victim building
    victim: i32,
    /// the objId of the inn's workroom the carrier goes to and the news jumps to
    room: i32,
    /// the next target building, -1 at the start
    target: i32,
    /// the robbery steps left, 5 + random(4) at the start
    steps: i32,
    /// the loot level 0 .. 3, 0 at the start
    loot: i32,
    /// the walk over the 0x100 buildings: the index it is at, random
    cursor: i32,
    /// the walk's step, a random ai_RandomStrides entry
    step: i32,
};

/// a trial's punishment in payments: the fine 0x5b and the pillory 0x5c (he_person.c he_RunFinePayment,
/// he_RunPilloryPunishment)
pub const Punishment = extern struct {
    /// the amount of each payment: taken from the character by the fine, the negated income of the pillory's AP
    /// event
    amount: i32,
    /// the payments left, counted down
    payments_left: i32,
};
