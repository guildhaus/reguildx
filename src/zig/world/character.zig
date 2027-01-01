//! The characters: the humans, the computer players, their families and workers, the town's people (f3gmt.c
//! gm_CreateCharacter). A character's inventory, its body and whether this machine's player has it selected are tables
//! beside it by its place in ai_Chars (ai.h ai_CharObjects, ai_CharScenes, ai_CharSelected). A fight's fighters and
//! some windows keep copies of the record outside the World.

const Ref = @import("ref.zig").Ref;
const Building = @import("building.zig").Building;
const WorkSet = @import("building.zig").WorkSet;
const Event = @import("event.zig").Event;
const Clock = @import("clock.zig").Clock;

pub const count = 768;
/// the desires of a character (ai_types.h AI_DESIRE_*)
pub const desire_count = 14;
/// the talents (ai_char.h AI_SKILL_*)
pub const skill_count = 5;

/// The AI's walk over the characters (ai.c ai_UpdateCharacters): each run updates a share of them, as many as the
/// game minutes since the last run give.
pub const UpdateCycle = extern struct {
    pub const c_name = "AIUPDATE";

    /// the ai_Chars index the next run starts at
    next_char: i32,
    /// the clock of the last run, the hour's start after a walk over all of them
    last: Clock,
    /// the fraction of a character the runs' counts left over
    carry: f32,
};

/// A desire of a character: each step value = value + growth - decay * value, kept in 0 .. 1000 (ai_GrowDesires);
/// growth also stands for the character's bent (the laws' callbacks weigh growth - 2).
pub const Desire = extern struct {
    pub const c_name = "AIDESIRE";
    pub const c_by_value = true;

    growth: f32 = 0,
    /// growth * 0.001 for an avatar's (gv_AllocAvatar)
    decay: f32 = 0,
    value: f32 = 0,
};

pub const Character = extern struct {
    pub const c_name = "AICHAR";

    /// its place in ai_Chars, AI_NO_CHAR a free record
    id: u16 = 0,
    /// AICHAR_*
    kind: u8 = 0,
    /// the id the messages name it by, which it shares with the buildings and objects (ai_Ids)
    net_id: u32 = 0,
    /// 100 alive, 0 dead (gm_KillSpieler); in a fight 4 stunned by the poison dagger, counted down to 1, then 100 again
    /// (cm_PoisonStep). How healthy it is: gm_CharacterHealth
    life_state: u8 = 0,
    /// 0 / non-0: the partner search asks for the other one
    sex: u8 = 0,
    /// in years (gm_CharAge; a child above 11, below 40); 0x10 for a raised dead person (gv_RaiseDead)
    age: u16 = 0,
    /// 0 / 1: the person tooltip names it, the baptism window sets it to 1 - it, the church donation reaches the
    /// characters of the owner's faith (lc.c)
    faith: u8 = 0,
    /// AI_LEVEL_FIRST .. AI_LEVEL_LAST: the rank gv_CheckRankUp and the title ceremony raise (he_RunTitleCeremony); a
    /// grave keeps it (GVGRAVE.titleLevel)
    title_level: u8 = 0,
    // The life model (gm_CharacterHealth): a child's vitality runs from birth_vitality at birth to vitality at
    // adult_age; from then on vitality falls by v = v - loss + loss / v a year (gm_AgeCharacter from adult_vitality,
    // the daily step gm_DailyCharacterStep); the health is the vitality plus health_offset, the character dies when it
    // is used up.
    /// vitality * 0.33 plus a random share at creation (gm_CreateCharacter)
    birth_vitality: f32 = 0,
    /// the yearly loss, 30 .. 37 at creation, inherited in part; a raised dead person's daily loss
    /// (gv_DecayRaisedDead)
    vitality_loss: f32 = 0,
    /// the vitality at adult_age, 1000 at creation: gm_AgeCharacter ages from it
    adult_vitality: f32 = 0,
    /// 1000 at creation; 100 when the pact with death revives the character
    vitality: f32 = 0,
    /// 12 at creation: a child below it (gm_IsUnderAge, the parents' and applicants' tests)
    adult_age: f32 = 0,
    /// the hurt and healing on top of the vitality: hits and poisons subtract (cm_FighterAct, cm_PoisonStep,
    /// gm_AddHealth), the medicus heals half, ai.c's character pass lets it fade toward 0
    health_offset: i32 = 0,
    /// the year of the death (gm_KillSpieler; gm_BirthDate counts back from it)
    death_year: i16 = 0,
    /// the ailment counters, 0 at creation: the fields at bits 0, 4, 8, 12, 14, 17, 20, 23, 25 (4, 4, 4, 2, 3, 3, 3,
    /// 2, 4 bits), the daily step halves each, the diseases 2 .. 9 sit in the field pairs (f3gm.c gm_CatchDisease)
    ailments: u32 = 0,
    /// copied to the grave (GVGRAVE.first); its first four bytes read as one number are gm_BirthDate's seed for the
    /// birthday
    first_name: [0x10]c_char = @splat(0),
    /// copied to the grave (GVGRAVE.family)
    family_name: [0x10]c_char = @splat(0),
    /// the dynasty: a running number (ai_Ids.next_family_id), a child's from its parent, a spouse's from the wedding; a
    /// dynasty head with a player record has AI_PLAYER_RECORD and the record's index; a family grave is its
    /// (GVENTRY.familyId, gv_BuryCharacter)
    family_id: u16 = 0,
    /// the dynasty's coat of arms, AI_CREST_PICTURE + 0 .. AI_CRESTS - 1 (the save keeps it less AI_CREST_PICTURE);
    /// its low byte picks a cart's texture set ('g' + it, ls.c ls_MakePuppet)
    crest_picture: i32 = 0,
    /// 1 for a character created without parents, else the parent's + 1 (gm_CreateCharacter); 0 at creation by
    /// hmt_Create
    family_generation: u8 = 0,
    /// the netIds of its relatives (gm_KillSpieler clears them when one dies, ai_DecideUseDynastyObject walks
    /// [3..7]): [0] the husband or wife (the start couple point at each other; never picked as a partner,
    /// ai_DecideOfficePartner), [1] / [2] the parents (the player gets the start couple), [3] a child (the start
    /// couple get the player)
    relatives: [8]i32 = @splat(0),
    /// above 1.0 the mother gives birth (gm_PartnerStep), set from the birth chance, reset below 0 after the birth;
    /// 1.1 for the partner of sex 1 when a courtship ends in the party (he_person.c, a float delta of 1.1 - it)
    pregnancy: f32 = 0,
    /// AI_SKILL_*, 0 .. 252 (copied to the grave, GVGRAVE.traits)
    skills: [skill_count]u8 = @splat(0),
    desires: [desire_count]Desire = @splat(.{}),
    /// the desire the AI follows (ai_GrowDesires picks the strongest)
    current_desire: u8 = 0,
    /// the action the AI chose before the current one (ai_Actions' index)
    prev_action: u8 = 0,
    /// the action the AI chose last (ai_Actions' index)
    action: u8 = 0,
    /// of a fighter copy (CMFIGHT.fighters): its side by its leader, CMFIGHT.attacker or CMFIGHT.defender
    /// (cm_SetupFightScene), by cm_SideId; AI_SIDE_NONE none
    side_id: u32 = 0,
    /// the profession's title 0 .. 0x5e (TXT_BERUFE_MAENNLICH + it; gm_TitleGroup gives its group of six), 0
    /// "Kein Meistergrad"
    profession_title: u8 = 0,
    /// the kind of a worker (TXT_PERSONAL_MAENNLICH + it), as AIBLDPROTO.journeymanKind / apprenticeKind name the
    /// ones a building hires; its talents gm_TitleTalents
    staff_kind: u8 = 0,
    /// the kind of the office held, 0 none (amt_KindColumn / amt_GetKind take it)
    office_kind: u8 = 0,
    /// the office kind held before the current one
    prev_office: u8 = 0,
    /// the office kind applied for, 0 none
    applied_office: u8 = 0,
    /// the second office kind, the deputy one
    second_office: u8 = 0,
    /// the building it works in or runs (its job's), none also of a fighter copy
    workplace: Ref(Building) = .none,
    /// where it lives (the desire WOHNUNG grows without it; the daily step's skill 8, the residence's AP)
    residence: Ref(Building) = .none,
    /// the days served in the current job: 0 when hired (cm_ExHire), a job change clears it (gm_SetJob),
    /// gm_TitlePeriodServed weighs it against the title period; the AI's title check wants it >= 4
    job_days: i32 = 0,
    /// the event it works in; freed: its record was freed under him (he.c he_DetachFreedJob)
    job: Ref(Event) = .none,
    /// the kind (first byte) of job, refreshed on load
    job_kind: u8 = 0,
    /// the portrait picture of its head record (gm_ChooseHeadIcon; the player's INIT_PLAYER.modelId,
    /// main_CreateStartCouple). Windows draw gm_Portrait: the head the body shows when it has one
    portrait: i32 = 0,
    /// the AP per round the round change prints on the player's balance page (text 0x1eff)
    ap_per_round_shown: i32 = 0,
    /// 0 .. AI_ACTION_POINTS_MAX (sv_CheckActionPoints, cm_ExApDelta)
    action_points: i32 = 0,
    /// the round's money paid for goods (cm_ExSellObjekt adds count * price, unless the goods go into a trading
    /// post's store ob_IMPORTLAGER / ob_EXPORTLAGER); the round's balance page shows it (TXT_AR_2_PUNKTE_EINKAUF),
    /// gm_EndDayIncomes clears it
    goods_bought: i32 = 0,
    /// the round's money from goods sold (cm_ExSellObjekt, not from a trading post's store) and the wages
    /// main_SettleRound pays; the balance page shows it (TXT_AR_2_PUNKTE_VERKAUF), the income laws of the decisions
    /// 9 / 10 / 0xb tax it, gm_EndDayIncomes clears it
    earnings: i32 = 0,
    /// the money of a trading post's trade in its stores' own directions: sales from ob_EXPORTLAGER and purchases
    /// into ob_IMPORTLAGER (cm_ExSellObjekt); the decision 0xc taxes it with kontor_other_direction (gm_IncomeKind4),
    /// missions count both (AI_MISSION_MONEY_TRADE)
    kontor_own_direction: i32 = 0,
    /// the same the other way: sales from ob_IMPORTLAGER and purchases into ob_EXPORTLAGER
    kontor_other_direction: i32 = 0,
    /// the worth inherited: a heir gets the dead's (gm_InheritEstate), a character taking over another its own
    /// (gm_TakeOverCharacter); the decision 0xd taxes it once (gm_IncomeKind3)
    inheritance: i32 = 0,
    /// the money it gave the church: ai_IndulgenceWindow adds the price and shows it (text 0x1964), gm_DonationRank
    /// ranks the characters by it
    donated: i32 = 0,
    /// 0 .. 7 at creation: a quarter of it is the chance to give to a church service's collection
    /// (gm_TakeChurchCollection)
    collection_chance: u8 = 0,
    /// the rounds it is held: message 0x5b adds to it, each round adds 0xff (main.c); nonzero: the AI chooses no new
    /// action, the character takes no office (amt.c), the player's room click does not switch rooms (sv.c)
    held_rounds: u8 = 0,
    /// the work settings it took over from its building (Building.work_set; cm_ExHire copies them, main_SettleRound
    /// and the master letter window too)
    work_set: WorkSet = .{},
    /// a fighter's formation type 0 .. 5 (cm_GiveFightOrders, cm_OrderRating)
    formation: u8 = 0,
    /// the chance in 10 that a fight takes the weapons (cm_FightWeaponLoss): each fight kept adds 1, a loss clears
    /// it, the whetstone ob_SCHLEIFSTEIN halves it (ai_UseGoodWhetstone)
    weapon_wear: u8 = 0,
    /// AI_ELECT_*
    elections: u16 = 0,
    /// AI_DEED_*
    round_deeds: u32 = 0,
    /// AI_STANDING_*
    standing: u32 = 0,
    /// 0 .. 1, starts at 0.25 .. 0.75; gm_ShiftLoyalty / gm_TakeChurchCollection move it
    loyalty: f32 = 0,
    /// its worth (gm_GetWorth) of the last rounds, [3] the newest (gm_UpdateWorthDesire shifts it)
    worth_history: [4]i32 = @splat(0),
    /// scales the base growth of the desire GELD (money); message 0x1a keeps it in sync
    money_desire_rate: f32 = 0,
    /// AI_CONDUCT_*
    ai_conduct: u32 = 0,
    /// the classes of the Domizil goods in use (ai_UseGood sets them), cleared for every character at the round start
    /// (main_BeginPlayerRound)
    goods_mask: u32 = 0,
    /// the avatar record it came from (gv_AllocAvatar's GVAVATAR.id), 0 none: a newcomer (gm_PopulationStep counts
    /// them)
    avatar_id: i32 = 0,
    /// its own name, empty: the job's name record (gm_CharNameRecord)
    own_name: [0x18]c_char = @splat(0),
    /// the scene party it belongs to (sv_RunFrame passes it to cm_PartyById)
    party_id: i32 = 0,
    // The family feud of an office holder or a computer player (ai_StepFeud; the news "Eine Warnung",
    // "Familienfehde", "Ein Friedensangebot").
    /// the netId of the rival, -1 none: the character it remembers worst, once its dislike of that one runs deep
    /// enough
    feud_rival: i32 = 0,
    /// its memory of the rival when the feud began: the feud ends once the memory now outweighs it
    feud_start_memory: i8 = 0,
    /// war past 3, stepped on by the actions at war (ai_ExecuteAction); from feud_length on it cools down, past
    /// feud_length + 5 it is over
    feud_step: u8 = 0,
    /// from the dislike, clamped by ai_Difficulty
    feud_length: u8 = 0,
    /// action_mask at war: inherited from a parent or drawn by kind and title group (gm_CreateCharacter)
    war_action_mask: u8 = 0,
    /// the action groups (AIACT.flags) the AI may choose for it: 1 at peace, war_action_mask at war
    action_mask: u8 = 0,
};
