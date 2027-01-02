# The World

The game's state falls into six kinds by who computes it and who keeps it. Only the World is the shared game: what
every machine of a game computes alike from the same inputs (docs/lockstep.md). The lists below name where each
piece lives; netsum is src/netsum.c (docs/testing.md), the save is ls.c `ls_SaveGameTo` (docs/saves.md).

## The kinds

- **World**: the shared game: records, counters, generators, clocks. Changes: only at a message point, alike on every
  machine. Saved: the shared part. netsum: in the total.
- **Derived**: computed from the World and the Assets alone, alike on every machine. Changes: rebuilt by the code that
  reads it, or after a load. Saved: no, or rebuilt on load from what is. netsum: as a check, where hashed.
- **Assets**: the game's data, read from the install's files at the start or at a game's setup. Changes: never by play.
  Saved: no. netsum: no.
- **View**: one machine's presentation and its player's own interface: camera, interiors, windows, news boxes, the
  bodies' drawing. Changes: by the frames and the local player. Saved: the local trailer, or not at all. netsum: local
  (`loc`) or not at all.
- **Session**: the network session and this machine's place in it: who plays where, the message queues. Changes: by the
  session's system messages. Saved: the header and the queues, reset for a network game. netsum: the player count only.
- **Scratch**: a call's or a minute's temporaries. Changes: within the call. Saved: no. netsum: no.

The rules:
- A World value is read and written only by shared code (docs/simulation.md): never from a frame, a window or the
  local player. A World record names another World record by its id, never by a pointer: slots and addresses are
  each machine's.
- A Derived value is never the only copy of anything: it can be thrown away and rebuilt from the World.
- A View value never feeds back into the World (docs/lockstep.md, presentation never feeds back).
- A Session value is alike on every machine where netsum or a message reads it, but it is not the game: a loaded
  network game starts a new session.

## The globals

- `ai_Chars` (AICHAR x 768): World, but the fields below. In src/zig/world/character.zig; save:
  the walk (ls.c `ls_FixSavedChar`); netsum: table `chars`.
- `ai_CharObjects` (AIOBJ * x 768, a character's inventory by its place in `ai_Chars`): Derived from the objects'
  holders, rebuilt from `ownerId` on load. In f3gmt.c; save: no; netsum: `inv*` in the character's row.
- `ai_CharScenes` (CHARACTER * x 768, a character's body by its place in `ai_Chars`, `AI_SCENE`): View pointers to
  World bodies. In f3gmt.c; save: the body's place in the save's order; netsum: `pos`; `scene`, `queue`, `spot`,
  `hand` in `chars`. A copy of a character finds its body in its own table: a fighter's in cmfight.c's
  `cm_FightViews`, a duellist's and the shown hostage's in f3gmt.c's `ai_SceneCopies` (`ai_SceneCopy`); another
  copy's is its character's.
- `ai_CharSelected` (x 768, by the place in `ai_Chars`, `AI_SELECTED`): View: whether the machine's player has the
  character selected, which the windows and the fight's clicks set. In f3gmt.c; save: no; netsum: no. A fighter copy's
  is in cmfight.c's `cm_FightViews`; another copy has none.
- `ai_Buildings` (AIBLD x 256): World, but the fields below. In src/zig/world/building.zig; save: the walk;
  netsum: table `bld`.
- `ai_BuildingObjects` (AIOBJ * x 256, a building's object list by its place in `ai_Buildings`): Derived from the
  objects' holders, rebuilt from `ownerId` on load. In f3gm.c; save: no; netsum: `obj*` in the building's row.
- `ai_BuildingViews` (AIBLDVIEW x 256, by the place in `ai_Buildings`): View: a building's scene object, chimney smoke
  effect, production window scroll and a bank's offers for the machine's player. In f3gm.c; save: the offers in the
  trailer; netsum: `prodScroll` and `smokeEffect` local in the building's row.
- `ai_ObjectLinks` (AIOBJLINKS x 0x5008, by the place in `ai_Objects`): Derived from the objects' holders: the head of
  the objects an object holds and the next object of its own list, rebuilt from `ownerId` on load. In f3gmt.c; save:
  no; netsum: `parent`, `next` in the object's row.
- `ai_ObjectViews` (AIOBJVIEW x 0x5008, by the place in `ai_Objects`): View: an object's scene object, and a cart's
  man or horse, a View pointer to a World body (as `ai_CharScenes`). In f3gmt.c; save: the body by its place in the
  save's order; netsum: finds the carts' bodies of table `pos` by it.
- `ai_Objects` (AIOBJ x 0x5008): World, but the fields below. In src/zig/world/object.zig; save: the walk, in its
  slots, and the order of the lists that hold them; netsum: table `obj`, by objId.
- `amt_Offices` (AMTOFFICE x 42): World. In src/zig/world/office.zig; save: the walk; netsum: table `off`.
- `gv_Yards` (GVYARD x 257), `gv_Entries` (GVENTRY x 30 each), `gv_Graves` (GVGRAVE x 64 each): World. In
  src/zig/world/graveyard.zig; save: the walk, after the buildings; netsum: `yard.*` in the building's row.
- `gm_PlayerRecords` (AIPLAYERREC x 16): World. In src/zig/world/player_record.zig; save: the walk;
  netsum: table `plr`.
- `gm_PlayerViews` (GMPLAYERVIEW x 16): View, a player record's camera and the odds of the dice and poker games,
  which the round change sets on the player's machine and only its games read. In f3gmt.c; save: the trailer;
  netsum: no.
- `gm_PlantMaps` (PLANTMAP x 256, a forest's 64 plant places each): World, named by the forest (`plantMap`). In
  src/zig/world/plant.zig; save: the walk, after the buildings; netsum: table `plant`.
- `ahm_Alchemists` (AHMREC x 256): World, named by the residence (`alchemist`). In src/zig/world/alchemist.zig; save:
  the walk, after the buildings; netsum: table `alch`.
- `rt_Routes` (RTROUTE x 768, a building's 3 carts each): World, named by the cart (`cart.route`). In
  src/zig/world/route.zig; save: the walk; netsum: table `route`.
- `he_Evts` (HEEVENT x 0x400, `HE_EVENTS`): World, the shared kinds' records; `he_LocalEvts` (the same x 0x400): View,
  the other kinds', whose slots follow (world.h `he_EventAt`, `he_EventSlot`). In src/zig/world/event.zig, its tail a
  kind's variant there (decoded from its message, he.c `he_TakeKindData`) or the message's words; save:
  `ls_WriteEventTables`: `he_Evts` the walk, in its slots, the other kinds' by id;
  the boxes in the trailer; netsum: `evt`, `errand`, `sevt`, the variant's fields or the words.
- `he_EventViews` (HEEVENTVIEW x 0x800, by the record's slot, `he_EventSlot`): View, a record's place in the event bar,
  its gfx info, the send slot of its last post (Session) and the scene and sound handles each machine makes for it.
  In he.c; save: no, a loaded record starts without them; netsum: local, in its record's row.
- `he_EventTexts` (HEEVENTTEXT x 0x800, by the record's slot): View, heap: a message box's text, a kind of each
  machine's own (no shared kind has a text). In he.c; save: `ls_WriteEventTables`, by value with its record; netsum:
  `text` in its record's row.
- `he_ApEvents` (HEAPEVENT x 0x100): World. In src/zig/world/ap_event.zig; save: the walk, in their slots, after the
  events (ls.c `ls_WriteEventTables`); netsum: summed per character in `chars`, `apEvents` in `glob`.
- `cm_Parties` (CMPARTY x 96): World. In src/zig/world/party.zig; save:
  the walk; netsum: table `party`.
- `cm_PartyRuns` (CMPARTYRUN x 96, by the place in `cm_Parties`): World. In src/zig/world/party.zig; save:
  the walk, in `RGXSTAT3`; netsum: in `party`.
- `gm_Markets` (GMMARKET x 5): World. In src/zig/world/market.zig; save: the walk; netsum: table `mkt`.
- `ai_Towns` (GMTOWN x 4): World. In src/zig/world/town.zig; save: the walk; the header; netsum:
  `currency` in `glob`.
- `ai_Opinions`, `ai_OpinionMemory`: World. In src/zig/world/relation.zig, world.zig; save:
  the walk; netsum: in `chars`, a hash of each subject's row.
- `ai_Crimes` (CRIME x 0x200), `ai_Evidence` (EVIDENCE x 0x800): World. In src/zig/world/crime.zig; save:
  the walk, by slot; netsum: `crimes`, `evidence` in `glob`.
- `gv_LawValues` (the laws' current values): World. In src/zig/world/world.zig; save: the walk, before the crimes;
  netsum: `laws` in `glob`. `gv_Decisions` (AIDEC x 0x1d, the laws' rules and the AI's decision callbacks; a rule's
  `cur` the law's value at the program's start): Assets. In gs.c; save: no; netsum: no.
- `ai_Clock` (AITIME): World. In src/zig/world/clock.zig; save: the header; the globals; netsum: table `time`.
- `tb_GameTicks`: World. In src/zig/world/world.zig; save: the walk, in `RGXSTAT3`; netsum: `gameTick` in `glob`.
- `ai_Ids` (AIIDS: the next object, event, plant, crime and party id, the next dynasty number and player record):
  World. In src/zig/world/ids.zig; save: the walk, after the buildings, and the globals and the crimes (the next crime
  id) give theirs again; a city file holds no plant id: its load counts it from the plants; netsum: `ids.*` in `glob`.
- `ai_CharCount`, `ai_TownSlot`, `ai_UpdateInfo` (AIUPDATE, the AI's walk over the characters): World. In
  src/zig/world/world.zig, character.zig; save: the globals (docs/saves.md), a city file's too; netsum: `charCount`,
  `ownPlayer`, `currency`, `updateCycle.*` in `glob`.
- `ai_TownCharIndex` (the town's character, `ai_TownChar()`), `ai_JudgeCatholicIndex`, `ai_JudgeProtestantIndex` (the
  judges), `ai_GuardIndices` (the guards, `ai_Guard(i)`): World, by the characters' places in `ai_Chars`, so a dead
  judge or guard keeps his. In src/zig/world/world.zig; save: the globals (the town's character) and
  `ls_WriteCharacters`, by netId; netsum: no.
- `simrng_Generators` (SIMGENERATORS: the simulation's generator, the AI's streams), `ai_nSeedMission`: World. In
  src/zig/world/simrng.zig, world.zig; save: the walk, in `RGXSTAT3`; netsum: `rng.*`, `missionSeed` in `glob`.
- the animals (`anm_Animals`, ANMREC x 32, `anm_Rng`, `anm_Seeded`, `anm_Clock`, `anm_LastSpawn`, `anm_NAnimals`,
  `anm_NextAnimal`, `anm_Live`): World; their bodies (`anm_Bodies`, by the record's place): View, as `ai_CharScenes`. In
  src/zig/world/animal.zig, world.zig; save: the walk, in `RGXSTAT3`, the bodies with the others' (docs/saves.md, the
  walk); netsum: `pos`, `anm*` in `glob`.
- the running shared scripts (`evt_Scripts`' shared ones and their ids; `evt_Shared`, `evt_SharedRng` by the
  scripts' slots, which differ between the machines; `evt_SharedStarts`): World, the scripts themselves in evt.c, the
  marks and generators in src/zig/world/world.zig; save: after `RGXSTAT3` (docs/saves.md, the shared scripts), by the
  scripts' ids; netsum: `scriptRngs` in `pos`, their figures' rows.
- `ai_HomesLeft` (the session's players who left, by their index): Session: a loaded game's session starts with every
  player who joins it. In aishared.c; save: no; netsum: no.
- `ai_HomeChars`, `amt_Flip`, the town day's mark (`he_TownDayDue`): World. In src/zig/world/world.zig; save: the
  walk, in `RGXSTAT3`; netsum: `homeChars`, `amtFlip`, `townDayDue` in `glob`.
- `lc_ReserveCursor` (the first character the goods reserves' walk checks next, 32 a minute: lcdom.c
  `lc_UpdateGoodsReserves`): World. In src/zig/world/world.zig; save: the walk, in `RGXSTAT3`; netsum:
  `reserveCursor` in `glob`.
- `sv_WinterWeather`, `sv_Weather` (SVWEATHER, the day's weather): World. In src/zig/world/weather.zig, world.zig;
  save: the walk; netsum: `winterWx`, `weather` in `glob`.
- `ai_Wind` (WIND, the wind): World. In src/zig/world/weather.zig; save: the walk; netsum: `wind`
  in `glob`.
- `gv_CannonSlots` (CANNONSLOT, the cannon balls), `gv_CannonClock`: World. In src/zig/world/cannon.zig,
  world.zig; save: the walk; netsum: `cannonBalls`, `cannonClock` in `glob`. A slot's balls' scene objects, its
  callback and argument (the cannon window's shot table) are View (gv.c's `gv_EffectViews`).
- `gv_Cannon` (GVCANNON, the cannon window's sliders, aim and selection): View. In amt.c; save: the local trailer;
  netsum: no.
- `ai_CannonShot` (AIMEDSHOT, the computers' aimed shot): World. In src/zig/world/cannon.zig; save: no; netsum:
  `cannonShot` in `glob`.
- `ahm_CandidateWalk` (AHMWALK: the walk that picks the alchemist candidates, the order it takes the player
  prototypes in, its generator and the three candidates offered): World, started at a new game by the game seed's
  message (ahm.c `ahm_StartWalk`). In src/zig/world/candidate_walk.zig; save: the walk; netsum: `walk.*` in
  `glob`.
- `hmt_CurrentPerson`, `hmt_Person`, `hmt_CurrentEvent`, `hmt_Event`, `hmt_PendingElection`: World. In
  src/zig/world/world.zig; save: the walk; netsum: `hmt*` in `glob`.
- `hst_Lists` (HSTLIST x 4), `hst_TextsOn`: World. In src/zig/world/history.zig, world.zig; save: the walk;
  netsum: `hstLists`, `hstTextsOn` in `glob`.
- `ai_Grid` (AIGRID x 8 x 8, the crime grid): World. In src/zig/world/statistics.zig; save: the walk; netsum:
  `crimeGrid` in `glob`.
- `ai_Rating`, `ai_RatingBase`, `ord_RatingRate`, `ord_SkillAverages` (the characters' average skills): World. In
  src/zig/world/world.zig; save: the walk; netsum: `rating*`,
  `skillAverages` in `glob`.
- `ord_StatisticsInfo` (ORDSTATS), `ord_StatisticsClock`, `ord_StatisticsHistory` (ORDSTATROUND x 16): World.
  In src/zig/world/statistics.zig; save: the walk; netsum: `statistics*` in `glob`.
- `ord_Disasters` (DISASTERS, the disasters): World. In src/zig/world/statistics.zig; save:
  the walk; netsum: `disasters` in `glob`.
- `gm_IncomeHistory`: World. In src/zig/world/world.zig; save: the walk; netsum: `incomeHistory` in `glob`.
- `gv_Avatars` (GVAVATAR x 32, the characters the graveyard raises): Assets. In gv.c. Which a character was made
  from (`gv_AvatarsUsed`, `gv_AllocAvatar`): World. In src/zig/world/world.zig; save: the walk, in the avatars' place;
  netsum: `avatarsUsed` in `glob`.
- `ai_Missions` (MISSION x 0x80), `ai_MissionMode`: World. In src/zig/world/mission.zig, world.zig; save:
  the walk; netsum: `missionMode`, `missions` in `glob`. A mission's end changes them by the player command
  `mission_end`.
- `ai_MissionPartner` (the player whose mission is done and whose choice of the next the game waits for): World, set by
  the mission check in the events' region, cleared by `mission_end`; -1 at the program's start. In
  src/zig/world/world.zig; save: the walk, in `RGXSTAT3`, so that a load asks for the choice at once; netsum:
  `missionPartner` in `glob`.
- `ai_Settings` (AIPRODSETTING x 256, a pool): World. In src/zig/world/setting.zig, world.zig; save: the walk;
  netsum: `setting.*` in `bld`.
- `ai_BuildSiteCount`, `ai_BuildSites` (BUILDSITE x 16, the town's building sites, recorded as the town's start loads
  their scenes, f3init.c `init_LoadSiteScene`): World. In src/zig/world/site.zig, world.zig; save: the walk, after the
  buildings (a city file's field by field); netsum: `buildSites`, `buildSiteBoxes` in `glob`.
- `cm_FightStores` (CMFIGHT x 9: the slots' fights and the idle store, their fighter copies, their members' orders,
  the flags' holders and the laid bombs), `cm_FightOutcomes` (CMOUTCOME x 96, by the party's record): World. In
  src/zig/world/fight.zig; save: the walk, in `RGXSTAT3` (no save holds a running fight, but an ended fight's
  outcome waits there for its party's run); netsum: table `fight`. `cm_FightNext` (the slot a new fight looks for a
  free one from): World. In src/zig/world/world.zig; save: the walk, in `RGXSTAT3`; netsum: `fightNext` in `glob`.
  `cm_Fight`, the store selected, and the kept store (cmfight.c `cm_KeptStore`, a shown fight's copied at its end for
  its end dialog and outro) are View, outside.
- `cm_FightViews` (CMFIGHTVIEW x 10, by the fight store): View: the fight's scene slot on this machine and whether
  it shows the fight, by fighter copy the scene object it carries, its body and its selection mark, the thrown bombs
  in flight (their object, path and the cell they fall on), the laid bombs' objects, the flags' objects (their
  holders are the store's, `CMFIGHT.holders`), the boots' model, the sides' roles that pick the voices and AUTOPLAY's
  clock of each fighter's next order. In cmfight.c; save: no; netsum:
  `ware` in the fighter's row, whether it carries one; the body's place and action; the thrown bombs' cells and
  objects' places, the scene's ground and walk map in the fight's row.
- `cm_SceneLists` (AICHAR * x 32 x 10, by the fight store, `ai_SceneCharsEntries` while it is selected): Derived: the
  store's fighters whose body is in its fight's scene, which the fight's code walks; the idle store's is View, the
  other cutscenes' and the windows' list. In cmfight.c; save: no; netsum: no.
- `ch_Bodies`, `ch_Queue` (the bodies and their actions): World in the town; View inside a building and in the drawing.
  In src/zig/world/body.zig, action.zig; save: the walk, in their slots (ls.c `ls_WriteBodies`, docs/saves.md); netsum:
  `pos`; `scene`, `queue`, `spot`, `hand` in `chars`.
  The bodies' records (CHARACTER) are two tables by their slot, whose slots run on from one to the other (world.h
  `ch_BodyAt`, `ch_BodySlot`): `ch_Bodies` (x 768), the shared slots', World, in the guarded section;
  `ch_LocalBodies` (x 256), this machine's own bodies' (`CH_LOCAL`), View. A slot's record is a body while its `id`
  names the slot (ch.h `ch_Listed`), -1 free, which a new table starts with. A body made local moves to
  a local slot's record (`ch_MakeLocal`). A body is named by a reference, its slot and the slot's generation, which a
  delete retires (world.h `ch_BodyRef`, `ch_BodyOf`, `ch_BodyRetire`): an action's body and a walk's target, a body's
  contacts. The generations are World: a new game and a load start every free slot's at 0 (ch.c
  `ch_ResetGenerations`), and the shared slots are deleted alike on every machine; netsum names a reference by its
  body's slot. A body's queue starts at an action's slot (`CHARACTER.head`, `ch_Head`). The actions (CHACTION x 2000)
  in src/zig/world/action.zig: its queue's neighbours by their slots, its update by its type and its frame callback by
  index (`ch_ActionCallbacks`); a type's data and a callback's are named variants. A walk names its path by a
  reference (`walk.path`): a walk path (CHWALKPATH, 0x600 cells: a search's path and, searched anew round the bodies
  in its way, the rest of the old one) of the pool `ch_WalkPaths` (x 256), World: searched at the walk's start alone,
  taken first free alike on every machine (ch.c `ch_TakeWalkPath`; a full pool fails the search, traced "walk: path
  pool full"), zeroed and retired when the walk lets it go (`ch_DropWalkPath`), named in netsum by its action's slot;
  save: the walk, after the actions; netsum: `walkPaths` in `glob`, a hash, and `w.path` of the walking body in `pos`.
  The presentation's walks take theirs from `ch_LocalWalkPaths` (x 64, View), whose slots follow. Beside the actions by
  their slot: the scene object a turn or a pick-up names (`ch_ActionObjects`, View), a walk's frame of its last step
  sound (`ch_StepFrames`, View) and whether this machine's display muted its sound callback when it left the action's
  scene (`ch_SoundsMuted`, View; chwalk.c `ch_ClearSceneCallbacks`). `ch_PresQueue` (the same type x 2000): View, the
  presentation's actions.
- the scene (`d3_Terrain`, the town's objects): Assets with the World's buildings hooked in; View: the camera, the
  lights' blend, the paths. In d3_fl.c, d3_wr_io.c; save: `d3_SaveScene`, the shared form; netsum: a fight's `ground`,
  `walkMap`.
- the town's walk map (`d3_Scenes_afa5[0].hmap`: its origin, cell size, heights and ground types): World, as its last
  build made it (d3_sm.c `d3sm_Build`, at the shared code's builds: f3init.c `init_PrepareTownScene`, cm.c
  `cm_RebuildTownGround`). A build stamps the scene's objects as they stand then, the carts among them, which move on;
  the objects made for the object records (the carts) after the scene's, in the records' order, which a load keeps,
  and a loaded scene keeps its buildings' transient bits (f3init.c `init_PrepareTownScene`). In d3_sm.c; save:
  ls.c `ls_WriteTownGround`, put over the load's own build; netsum: `townWalkMap`, `townHeights` in `glob`.
- `f3gm_ObjectCount`: Derived: the object records in use. In f3gmt.c; save: no: set by the reader; netsum:
  `objectsInUse`.
- `ai_DefaultEffect`: Derived: from the wind. In shot.c; save: no; netsum: `windScale`.
- the humans' worth (`gm_GetWorth`): Derived. In f3gmt.c; save: the header's; netsum: `worth*`.
- `gm_RichestChar`, `gm_RichestYear`, `gm_RichestWorth` (`gm_FindRichest`'s cache): View: the richest of the
  machine's first search in the game year; a shared reader clears it and searches afresh. In f3gm.c; save: no;
  netsum: no.
- `ai_BldProtos`, `ai_ObjProtos`: Assets, the records of A_Geb.dat and A_Obj.dat made into src/zig/world/proto.zig's
  types at the start (f3gmt.c gm_LoadTables); C reads them const. Save: no; netsum: no.
- the motion table (src/zig/world/motion.zig, held by src/zig/sim/anim_c.zig): Assets: the shape of each animation a
  shared body's clock plays, by the body's anim set and the animation's name: its range, each frame's ticks, root
  place and angles, and whether it is relative (the walks). An animation is read from its file
  (animations/character/<set>/<name>.baf) the first time the simulation names it, by one rule, as the engine's loader
  makes the file's shape (d3_bganim.c `d3_LoadBinaryAnimStream`), and kept for the program's run: what the table
  holds depends on the file and the rule alone, not on when it was read. The clocks' starts, steps and ends, an ended
  animation's root (ch.c `ch_EndRoot`) and a blend's length and the next animation's first frame
  (`ch_CheckAniMorph`) read it (include/animclock.h). Save: no; netsum: no; CACHECHECK compares it with the engine's
  cache where both hold an animation (ch.c `ch_ShapeApart`).
- the engine's animation cache (`D3ANIMDATA`, d3_anim.c `d3_FindAnim`): View: a render cache of the animations' points
  and frames, by name. Which loader put an animation in first (the simulation's, a display script's), the cache's
  purge (`d3anim_Purge`, by `d3_FrameCount`) and a name's reuse decide what it holds on a machine; the simulation
  reads none of it. Save: no; netsum: no.
- `ai_ObjPrices`: Derived from the object prototypes at the start (f3gmt.c gm_ComputePrices): every price of n pieces
  (gm_ItemPrice) reads it. Save: no; netsum: no.
- `amt_Kinds`, `gm_TitleGroups`, `gm_BuildingJobs`, `gm_CurrencyRates`: Assets. In amt.c, gm_jobs.c, f3gmt.c; save:
  no; netsum: no.
- `gm_TownInhabitants` (GMPOINT x 10 per town, the city file's yearly inhabitants): Assets, read with the towns. In
  f3gmt.c; save: after the walked towns, as a load reads no city file; netsum: no.
- `ai_PlayerPrototypes`, `ai_RecipePrototypes`: Assets; the walk takes the player prototypes in its order. In ahm.c;
  save: no; netsum: no.
- `ai_PlayerId`, `ai_LocalHuman` (its netId): Session: this machine's player; which human is a machine's is no
  part of the World, whose humans are all `AICHAR_HUMAN` (`ai_IsLocalPlayer`, `ai_IsRemoteHuman`). In main.c; save:
  the trailer; the shared part has the first human's; netsum: no.
- `ai_NumPlayers`, `ai_NetPlayer`: Session. In main.c, cm.c; save: the header; netsum: `numPlayers`.
- `cm_RxPoolArr`, `cm_SendRing`, `cm_TxStates_tbl`, `cm_SaveAcks`, the last ids: Session. In cm.c, ls.c; save:
  `ls_WriteMessageQueues`, reset in a network game; netsum: no. A send slot's value names a building, an object, an
  event or a party it made by its reference (`G17STAT.world`), other records by a pointer.
- `ai_Difficulty`, `ls_SaveSlot`, `ai_ScrImage_arr`: Session. In main.c, ls.c; save: the header; netsum: no.
- `d3if_MegaCam`, `ai_PlayerBuilding`, `sv_PanelShown`, `ai_Bookmarks`, `he_QuickList`: View. In d3_interface.c, sv.c,
  svtip.c, main.c; save: the trailer; netsum: no.
- rand(): View: each machine's own draws. In the C runtime; save: the trailer; netsum: `rnd`, beside the total.
- netsum's tables, the global searches' cursors, the save's screen shot: Scratch. In netsum.c, f3gmt.c, ls.c; save: no;
  netsum: no.

## The records' fields that are not World

- AICHAR `sideId`: World, of a fighter copy (`CMFIGHT.fighters`) only: its side by its leader's place in `ai_Chars`
  plus 1 (cmfight.c `cm_SideId`), 0 none. Not written: no save holds a running fight.
- AICHAR `workplace`, `residence`: World, references to their records in `ai_Buildings`, written as they are.
- AICHAR `job`: World, a reference to its record in `he_Evts`, freed where the record was freed under him. Written
  as the event's id (ls.c `ls_FixSavedChar`).
- AIBLD `travelWeight`: World; a city file holds none: its load sets 5000 for every building.
- AIBLD `yard`: World, a reference to its record in `gv_Yards`.
- AIBLD, AIOBJ `generation`: World, written with the records in their slots; a city file holds the records in use
  only, its load puts them in the first slots at generation 0.
- the plants' models (rd.c `veg_Model`, by the place in `gm_PlantMaps`): View. Not written: a load forgets them
  (`veg_ForgetModels`).
- AIBLD the room a panel shows (`ai_PanelRoom`): View. The trailer.
- AIOBJ `cart.job`: Derived: a reference to its transport event in `he_Evts`. Written none (ls.c `ls_FixSavedObject`),
  found again on load.
- AIOBJ `cart.route`: World, a reference to its record in `rt_Routes`; saved as it is, the routes
  walked in their slots.
- the route editor's list (rt.c `rt_EditRoute`, RTPOINT): View; the message that sets a route carries its points.
- a party's `cm_RunsHere`, the running cutscene's form `cm_RunForm` (cmscene.c) and its stage on this machine: View.
  Not written; hashed local.
- CHARACTER a body of a building's `CH_HIDDEN` (the fade of the machines that show the building, chwalk.c
  `ch_ActFade`) and an inflated model: View. The save writes a body of a building hidden; hashed local.
- CHPUPPET, a body's drawing beside its record by the slot (ch.c `ch_Puppet`): the low-poly, idle and fade flags, the
  texture set, the head shown, the idle animation, a stand-in's mark, the family screen's place, its place in this
  machine's order of creation (`birth`, which orders a shared script's figures of one name alike on every machine),
  whether this machine draws the body (`unshown`, ch.c `ch_Show`; the visibility `CH_HIDDEN` is World), the script it
  runs (`scriptId`, set by the display's scripts), its presentation's queue and its parked walks (`pres`, `parked`),
  the copies of the body's walk state and flags a presentation runs on (`presOn`, `presFlags`, `presFading`, `walk`),
  the engine's objects and animations (`obj`, `CH_OBJ`: the model, the hands' objects, the animation slots, the morph,
  the next animation, the turn's path, the cart, the low-poly body; where they stand is the body's `anim`, below),
  what its morph was made of (`blend`, which the record takes with the morph):
  View. Its flags are written in the body's flags word, where the original kept them; the rest is not written nor
  hashed.
- CHARACTER `pos`, `rot`, the place and angles of a body in the town or in a fight: World, the shared code's moves (ch.c
  `ch_MoveBody`, `ch_TurnBody`, the root of an animation it ends) and, in the objects' step of a tick, its animations'
  root motion and its turn's path, which move the body first and its engine object after it (below). A body whose
  place becomes the shared code's (made, entering a scene, a fight's copy) takes its engine object's (`ch_AdoptPlace`).
  A machine's own body and one inside a building read its engine object's instead (`ch_Pos`, `ch_Rot`), which the
  presentation moves there. Saved by the body's record in the town; netsum: `x`, `y`, `z`, `yaw`, `rx`, `rz` in
  `pos`.
- CHARACTER `anim` (CHANIMATION), where a body's animations stand in the town and in a fight: the clocks of the slots of
  its model that hold its animation, its morph and its sitting, by the slot's index (the engine starts an animation in
  the first free one; another slot's is the presentation's, an idle animation), the animation queued next and the times
  it plays, its turn's path and what it was made of (`turnPath`), its cart's place and what its morph was made of
  (`blend`); a load makes the path and the morph again from these. World. The objects' step of a tick steps those clocks
  in the record by their animations' shapes in the motion table (below; the morph's is made of `blend`)
  (src/zig/world/anim_clock.zig, by ch.c `ch_StepClock` in the engine's step of the model, d3_anim.c `d3anim_Step`; ch.c
  `ch_MarkClocks` names the bodies and slots), and the engine's slots take the clocks back to draw them. Where a clock
  asks for root motion, anim_clock.zig moves the body's `pos` and `rot` in the engine's float order, by the matrix the
  engine builds of the body's angles (d3_mat.c `d3_MatFromAngles`), and the engine object follows the body (ch.c
  `ch_BodyMoved`, `ch_BodyTurned`); so does an ended animation's last move (`ch_EndClock`). The clock of its turn's
  path, when the path is its turn's (ch.c `ch_StepTurn`), is stepped so too, in the engine's step of the path
  (`d3anim_StepPath`), after the engine placed the body by it (`ch_PlaceBody`: the keys are the engine's). The shared
  code's starts and changes of the slots and of the animation queued next write the record first, and the slot takes
  the record's values to draw them (ch.c `ch_StartAnim`, `ch_ReleaseAnim`, `ch_SetAnimWord` and the others in ch.h,
  `ch_SetNext`); it reads a slot's frame and flags from the record (`ch_AnimFrame`, `ch_AnimWord`). A start takes the
  started slot, as the engine chose it (the first free one), but for its stop place and radius: the record's clock
  keeps them from the slot's last use by the shared code's walk (`ch_SetAnimStop`, `ch_SetAnimRadius`), and the slot
  takes them, where the engine's slot keeps its own too, which a walk inside a building that only some machines show
  sets (`ch_ClearClock`); a release clears the name and the play bit of every slot of that name, as the engine's
  does, whether the shared code releases it or the step ends an animation without hold (`ch_StepClock`). A turn starts
  in the record as the engine starts a path (`ch_StartTurn`) and its path takes the record's clock; its end clears it
  (`ch_EndTurn`, `ch_TurnEnded` reads it), and so does the step when the engine frees a path that ends without hold.
  The cart's place, its angles and its body's place at its last move are written in the record first, and the cart's
  engine object follows (`ch_AttachTransport`, `ch_PlaceTransport`; `d3_YawTo` reads the object, which stands at the
  record's place). Before and after each tick's step and at the minute before its hash (ch.c `ch_KeepAnims`) the record
  names the body's slots by their indices and clears the others but for their stop places, and without a morph what a
  blend was made of, as it clears a body whose animations are not the shared code's; a body whose animations become the
  shared code's (made, entering the
  town, a fight's copy) takes its model's slots but for their stop places, with its morph what the morph was made of
  (CHPUPPET `blend`, kept where the morph was made or made again), the animation queued next with its times
  and its path there, and a cart that becomes the shared code's (attached before, brought into the town) its object's
  place, as a body takes its place (`ch_AdoptPlace`). The path's keys and tangents are the engine's, made of the shared
  code's values, which the record keeps (`turnPath`: `ch_StartTurn`, `ch_AdoptAnims`; a turn's tangents stay none). Not
  in the record: the puppet's copy of the times the animation queued next plays (CHPUPPET `nextloops`) is read where the
  animations are the presentation's. None elsewhere, where the animations are each machine's presentation. Saved by the
  body's record, whose slots, morph, turn's path, animation queued next and cart a load makes again (ch.c `ch_PutAnims`,
  docs/saves.md); netsum: the animation's and the cart's columns in the walk state of `pos` and of a fighter's row in
  `fight`, the main slot's `lastFrame`, `lastSub`, fades and `playFlags`, the slots' indices (`animMain`, `animMorph`,
  `animSit`), each slot's clock as a hash (`slotClock[i]`), the turn's `turnSpeed`, `turnFlags` and `turnPlayFlags`,
  with a turn what its path was made of as a hash (`turnPath`), the times the animation queued next plays (`nextLoops`)
  and, with a morph, what it was made of as a hash (`blend`).

## The heap blocks of the World

None. A fight's ground (the copy of its walk map's ground types) is a table in its store (CMFIGHT `ground`,
`CM_FIGHT_GROUND` cells: 256 x 256, the bound of the scenes' saved ground, ch.c `ch_arGround1`, 256 KB a store); a
larger map stops the game (cmfight.c `cm_FightSaveGround`).

## The records in Zig

The World's records that Zig owns are src/zig/world/'s extern structs. The Assets and Derived globals among them are
defined by the sim's object; the World's own are C's, in the World's guarded section (below). The build writes the C
header `world.h` from their types (src/zig/world/c_header.zig): the typedefs with C's field names, a size and offset
assert for every field, the globals' `extern` declarations, and for a record that a reference (src/zig/world/ref.zig:
slot and generation) can name, its accessors. C declares none of them itself. netsum walks such a record's row from its
type (src/zig/world/reflect.zig): the clock (`ai_Clock`), the offices (`amt_Offices`), the player records
(`gm_PlayerRecords`), the plant maps, the alchemists and the routes (`gm_PlantMaps`, `ahm_Alchemists`, `rt_Routes`, by
slot, a slot's generation local), and table `glob`'s row starts with the ids (`ai_Ids`), the candidates' walk with its
candidates (`ahm_CandidateWalk`) and the generators (`simrng_Generators`). A global starts at its `initial` value (the
mission kind -2, chosen none yet, which a joining machine waits on), else at its record's field defaults (the first
object and party id 1, the simulation's generator seeded 0), zero where it has none. A record that C's records outside
the World still hold by value (the clock, in the jobs, the messages and the objects) keeps their layout (its `c_pack`),
and the sim's translation of C's headers sees its typedef too. The graveyards (`gv_Yards`) are still hashed by C's row
of their building (netsum.c `ns_Yard`).

The guarded section (include/worldguard.h, src/worldguard.c): world.h defines the World's globals for src/worldguard.c
alone, in the section `.world` of the exe, which holds no bytes in the file (clang's bss pragma; a variable of a named
section is initialised data else). A global whose start is not zero gets it first thing at the program's start
(sim_c.zig `world_SetStarts`). The World's globals that C defines are there too, between worldguard.h's `WORLD_BEGIN`
and `WORLD_END` without an initial value; a start that is not zero is set by the file's `<prefix>_WorldStarts`
(`worldguard_Starts`). With the guard on (a debug build, netsim, netreplay; WORLDGUARD=) the section is read-only while
a game runs, but inside the simulation's write points (worldguard.h), so that a write from elsewhere faults.

A pool is a table of such records sized by what the game can create, in place of the heap blocks that C's records named
by pointers: its holder names a record by a reference, and a field of the record says whether it is in use (a yard's
`level`, a plant map's or an alchemist's `used`). The shared code takes the first free record, alike on every machine,
and gives it back with its slot's next generation. A full pool gives no record, as the original's out-of-memory path
gave none; a load fails then.

## The fence

The World is written only by the simulation: the shared code at the message points, and the player commands' apply
(docs/simulation.md). The code outside it, a frame's, a window's, the checks', reads the World and never writes it. Two
checks hold the line before a game runs; the World's guard (docs/testing.md) catches at run time what they cannot see.

- **Zig** (src/zig/world_rules.zig, a test of `zig build test`): every .zig file under src/zig but sim/ and world/ (the
  build lists them) reaches the World's globals only by `world.read`, a `*const`, and the world module's types and
  const values. The test names the file and line of each `world.get`, writable pointer of the module (`world.chars`,
  ...) or function that is not a reader's, of each writable pointer to a World record (`*world.Character`,
  `[]world.Event`), each World global named at the link (`extern var`, `@extern`) and each `@constCast` in a file that
  imports the World. Its list `writers` names the files outside the two folders that write the World, each with why:
  the simulation's generators (simrng_c.zig). A global added to the World (world.zig `globals`) or a writable pointer
  added to the module is fenced without a change to the test.
- **C** (tools/worldfence.zig, part of `zig build`): every C unit of the game is compiled with WORLD_READONLY but the
  units of the tool's list `writers`, each with why (the simulation's units, the units that mix it with presentation,
  and presentation and tests that keep World records in the view's writable pointers: the building entered,
  `ai_PlayerBuilding`, and the pick, `sv_PickedObject`). world.h (include/world_ro.h) gives a read-only unit the World's
  globals const, its accessors (`ai_BuildingOf`, ...) const records and no `Retire`, and names each global by its
  read-only symbol `<name>$ro`, an alias of the storage in the World's section: a write through one fails the unit's
  compile. The tool reads the units' objects (a static library of the same sources and flags, built for the
  check) and fails on a unit outside `writers` that names a World global by its writable symbol or defines one, and on a
  unit of `writers` that names none. The World's globals are the symbols the objects define in the section, so a global
  added to the World is fenced without a change to the tool. Not seen: a World record a writer's function hands out by a
  writable pointer, which the guard catches when it is written outside a write point.

### The reads

The simulation reads only World, Assets and Derived: what it decides depends on nothing a machine's engine, view or
options hold. Two checks keep the reads it still makes of them from growing; each read they allow is listed with what
it is, and the lists only shrink.

- **C** (tools/readfence.zig, part of `zig build`): a simulation unit (a unit of worldfence's `writers` whose reason is
  the simulation) names no symbol of the engine's and the view's units (the tool's `engine_units`: d3*, d2, gfx, sv*,
  the sound, the input, the options), of the window units (lc*, *win.c) and worldfence's mixed and presentation
  writers (main.c, evt.c, f3gm.c, hst.c, ...), or of the Zig view's exports (`view_prefixes`: the drawing's clock, the
  save preview) beyond the tool's list `allowed`. The list is grouped by unit; each read has its kind and why:
  `output` (the engine or the sound follows what the simulation decided), `presentation` (the local player's windows,
  screen, input and modal frames), `pure` (math, a constant), `files` (the game's files: the town's ground, the
  scripts, their paths), `shared_rule` (a shared rule on the World's records that lives in a view, window or mixed
  unit), `session` (the session's settings, alike on every machine by the game's start) and `view_state` (the engine's
  or the view's state, which can differ between machines). The tool fails on a read the list does not have and on a
  listed read the unit no longer makes. Not seen: a field read through an engine pointer (a model's info, its detail
  level's surfaces), and the mixed units' own reads.
- **Zig** (src/zig/world_rules.zig, a test of `zig build test`): the files of src/zig/sim/ and src/zig/world/ (the
  build lists them) import only their own files and the modules std, builtin, world, dmath, aishared, game_c and
  cmd_files: no view's, engine's or options' module. They name no engine or view symbol (`d3_`, `sv_`, `d2_`, the
  drawing's, `ai_Options`, ...) beyond the test's list `sim_reads`, each with why.
