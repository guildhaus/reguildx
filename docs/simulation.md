# The shared simulation

How the game's code runs the one shared world on every machine (docs/lockstep.md). docs/events.md has the event
kinds that run on every machine.

## The fixed sim tick

A frame reads input, runs the ticks that are due (tb.c `tb_Run`, at most `TB_FRAME_TICKS` = 8) and draws the last
tick's state. Per tick, `sv_SimTick` steps, in order: the scene objects' root motion, the animals, the scripts, the
characters' walks, the cannon balls and the fight. It saves and restores the global query cursors (`GMQUERIES`)
around this. The drawing between two ticks follows the frames and never feeds back (docs/drawing.md).

In a session game a tick runs its step only inside the turns (`netrec_SimTicks`). Outside them (the lobby, the
loading) nothing steps, the bodies stand too: a loaded game's are on their way, and a frame's time is each machine's
own. `tb_GameTicks` counts the turns' ticks
since the game's start; the save keeps it.

The rules:
- Nothing shared runs per frame or reads frame time, the camera, the shown scene or presentation state.
- A tick's step runs the same on every machine however many ticks a frame takes. netsim's jitter run checks this.

**The walks** read nothing a machine has alone:
- The characters step in name order, ties broken by creation (`ch_Order`), not by list slot. Random walks draw from
  a hash of the character's name and the tick (`ch_TickKey`).
- A body is placed on the finest terrain mesh (`CH_GROUND_LOD`), not the camera's level of detail.
- The town's walk map (d3_sm.c `d3sm_Build`) stamps the shown objects' meshes. A network game loads the full meshes
  and shows the building sites' vegetation as the highest detail does, whatever each machine's graphics options
  (options.c `ai_ApplyLodOption`, lc.c `ai_ShowVgObjects`). A walk map's build takes each object's finest surface,
  not the one the last drawing chose by the camera's distance, and its world matrix from its place, not the one the
  object holds (d3_sm.c `d3sm_Surf`, `d3sm_World`). netsum hashes the town's map (`townWalkMap`, `townHeights`).
- A new cart starts behind its body's place as taken from the body's position, not from its matrix, which only a
  drawing fills (ch.c `ch_AttachTransport`).
- Obstacles are the characters that are not hidden (`ch_Obstacle`), not what the camera shows, and a shared body's
  are shared: a machine's own bodies (below) step around its own alone.
- A body's visibility (`CH_HIDDEN`, ch.c `ch_SetVisible`) is shared: only shared code changes it, at the same step on
  every machine. What one machine alone shows or hides (a shown building's bodies, the group on screen, a fade-in
  beside the queue, a presentation's action) changes the drawing only (`CHPUPPET.unshown`, ch.c `ch_Show`). The walks
  of a machine's own bodies and inside a building, which are that machine's, meet the bodies as it draws them.
- A path search writes back the town's map as last built (`ch_SaveTownGround`), not a copy taken when the shown scene
  changes. Another scene's ground (not a fight's, which each fight keeps) is saved at a walk's first mark in it
  (ch.c `ch_SetGroundDiamond`, `ch_SaveGround`), whatever scene this machine shows.
- A scene's walk map is built from its own objects and terrain (ch.c `ch_GetSceneHMap`, `ch_GetHMap`), not from the
  selected scene's, which is the one this machine shows.
- A path search marks the cells it reaches with its map's own stamp (path.c `path_NextStamp`), counted from the map's
  build and cleared before it comes round: the original's one counter ran through the interiors' searches too, which
  are each machine's, and a cell that still held a stamp come round counted as reached.
- A walk map's ground types come from a table made at each build (d3_sm.c `d3sm_Build`), not kept by the terrain's
  address, which a later terrain can take.
- A walk names its scene by a key (`init_SceneKey`), not a slot. A character's room moves by message (0x30, 0x2f), so
  every machine moves the body. A move's (0x33), a gate's (0x34) and a walk-to-dummy's (0x39) scene is a key too
  (ch.c `ch_SceneKey`), as the queuing takes it, and so is a body's own (`CHARACTER.sceneKey`; ch.c `ch_Scene` gives
  this machine's slot).
- A walk's retry after a failed path search, a fade's start and a wait's start are stamps of `tb_GameTicks`, not of
  `ch_Time` or `d3_Time`, which each machine's timer moves from its own start.
- A shared body's animation steps by its shape in the motion table (docs/world.md), read from its file by one rule,
  whoever loaded it first into the machine's cache, a display script too, and whenever a full cache dropped it; every
  loader of a body's animation into the cache decides by its name too (ch.c `ch_WalkAnim`). A morph that finds no free
  slot is freed at once (`ch_DropMorph`), not left for the cache, which
  each machine's frames empty.
- The cutscene's speed factor slows only bodies outside the town.
- A morph takes its points from the surface the last drawing chose, and from the model's first one where no drawing
  chose one yet (ch.c `ch_MorphMesh`): the original made none for a model its machine never drew, while a morph's time
  delays the next animation and the turns and walk ends that wait for it. A fade runs over its time for such a model
  too (chwalk.c `ch_ActFade`).
- A path search's free cell range and its cell size follow the terrain of the body's own scene (ch.c
  `ch_GetNewPath`), not the selected scene's, which is the one this machine shows.
- A gate's fade-out of a town body follows its shared visibility, not its model's low-poly swap, which the camera's
  distance decides (ch.c `ch_ActUsingGate`).
- The character list's first `CH_SHARED_MAX` slots (the original's 768) are the shared bodies'. The bodies of a
  machine's own display (the figures of a script that is not shared, a stand-in, a cutscene's copies:
  `ch_LocalBegin`) take slots after them and are local (ch.c `ch_Alloc`), so they never take a slot a shared body would
  take nor fill the list on one machine alone. A shown fight's copies, which its machine keeps for the outro, become
  local at the run's end, their records moved to local slots and their actions into the presentation's pool
  (`ch_MakeLocal`), which retires the shared slot as the other machines' delete of their copies does. The shared
  slots' records are the World's (`ch_Bodies`), the local ones' each machine's (`ch_LocalBodies`, docs/world.md). A
  body found by its name is the first created of the name (`ch_FindByName`), not the first by slot, and shared code
  finds no local body.
- A return to the town that one machine alone shows (a building or a room left, f3init.c `init_AfterTownShown`)
  leaves the town's hidden bodies hidden; the original showed them all. A move into the town shows the body whatever
  group this machine shows (ch.c `ch_ActMove2Universe`).
- A machine that leaves the town's display for a building drops the frame callbacks of the presentation's actions
  there and mutes the sound callbacks of the shared ones (chwalk.c `ch_ClearSceneCallbacks`), as the original dropped
  them; a shared action's callback itself runs on every machine.
- A body that comes into the town from another scene faces the town walk queued after its move, with its walk's
  speed scale and contacts afresh (ch.c `ch_EnterTown`): what an interior's walks and display scripts did to it stays
  on the machine that showed the interior.

**The cannon balls** (gv.c `gv_UpdateEffects`) fly one step a tick (shot.c `ai_StepShot`), from the step at which
every machine started them: a computer's in place in the character pass, a player's at the turn of his message (0x67).
Every machine lands a ball at the same step and books its damage and its owner's news in place, in the events' region
(`gv_ExplodeShot`, a notice); the shooter's cannon window takes its own table of the landings besides. netsum hashes
the balls' slots (`cannonBalls`).

**Interiors are each machine's.** An interior is loaded only where it is shown, so positions inside buildings are local:
the simulation only reserves a building's or a room's scene (f3init.c `init_ObjectSceneUniverse`), even the one the
machine shows or is loading: a load's fade runs frames, whose turns would step the World inside the simulation's code
on that machine alone. Shared logic never reads the positions, and netsum's `pos` covers the town only. A body's
shared place is its scene's key (`init_SceneKey`), its shared queue, whose head is what it does there, its spot there
and the object in its right hand: netsum's character row holds them (`scene`, `queue`, `queue.acts`, `spot`, `hand`),
and they are alike whatever each machine shows. The
idle animation of a body in the shown interior plays in a slot of its own beside the body's, without root motion
(`CHPUPPET.idle`). The head a body shows is its own (`CHPUPPET.portrait`); the shared portrait is `AICHAR.portrait`.

What a shared body does inside a building (a building's or a room's scene, `ch_IsInterior`) takes no shared time, as
on a machine that never loaded the scene; the machine that shows the building shows it (ch.c ch_PresQueue):
- A walk the shared code queues there is parked (`CHPUPPET.parked`), never stepped by the shared queue. A parked walk
  in the body's scene becomes its presentation once the shared queue is done. One queued before a move out of the
  shown building is walked by a stand-in (`CHPUPPET.ghost`, a local copy of the body) that fades out, while the body
  is already where the move took it.
- Its fades end at once, with the visibility it has where the building is not shown: hidden for a body of a building
  (a group), else as the fade has it. Where the building is shown, a fade-in is drawn beside the queue
  (`ch_ShowFadeIn`).
- The 0x2f message's walk to a room's object, or to a dummy it draws, is presentation. Its shared result is the
  body's spot (`CHARACTER.spot`, ch.c `ch_SendToSpot`): the object's name, or the draw's key, in the scene the body's
  queued moves end in, kept until a move ends elsewhere. A machine that has the scene loaded walks the body there
  once the body is in it (`ch_ActMove2Universe`), and one that loads the scene to show it places the body at its spot
  (f3init.c `init_LoadBuildingScene`, `init_LoadObjectScene`; `ch_SpotObject`), where the original drew a dummy of
  its own.
- The display's actions on the body (scripts that are not shared, `ch_Display`) go to its presentation queue
  (`CHPUPPET.pres`). It runs while the shared queue is empty and the body rests, on the puppet's copies of the
  body's walk state and of the flags it sets (`CHPUPPET.walk`, `presFlags`; ch.c `ch_Walk`, `ch_Flags`: the copies
  in the presentation's view, `ch_PresView`, the body's outside it), and gives way to a shared action: its actions
  and copies are dropped and the body's animation, sitting and hand objects are as they were before it began, but
  for a hand object the shared code changed meanwhile (a weapon lost in a fight, ch.c `ch_SetHandObject`): that one
  stays. The shared code and the saves see the body without it (its `flags` and `walk`, `ch_SharedRightHand`: the
  names in `CHARACTER.hands`, where the puppet holds the objects); the display's scripts wait for both queues
  (`ch_Busy`).
- The presentation's actions and those of the characters the display creates (`CH_LOCAL`) come from a pool of
  their own (`ch_PresQueue`), not the shared queue's.

A fight's copies (flag 0x8000) and the scenes of no building (fights, cutscenes) keep their walks, and a fight's
copies fade over their time whatever building a machine shows.

**The weather**: main.c `main_EndRound` rolls the day's weather in place on every machine, rand() seeded from
simrng's state. Readers use `sv_RainLevel`, `sv_SnowLevel`, `sv_HasRain`, `sv_HasSnow`, never the particle emitters.
The carts' speed and the wind change in the minute step.

**The scripts**: shared scripts (evt.h `evt_Share`: the construction's and the bard's, and what they start) step in
every tick whatever the screen, ordered by id, with ids counted alike on every machine above `EVT_SHARED_IDS`, the
clock `tb_GameTicks` and a generator each. All other scripts (interiors, cutscenes, effects, camera) are each
machine's display: they step per frame, draw from the presentation generator and move bodies only in interiors and
cutscene scenes.

**The animals** (anm.c) are shared: town only, stepped per tick, with their own generator and step count. A network
game always uses the highest detail's 32. They are not saved.

## Seams

How code that every machine runs keeps one machine's side effects to one machine.

- **A. Notice.** News is a local output, never a message. Shared code shows it with he.c `he_Notice` /
  `he_NoticeQuickjump` (Zig: `World.notice`): the box appears on the machine of the player it is for, and every
  machine counts the event id the message would have taken. Code that runs on one machine only uses `he_ShowNews`,
  which sends.
- **B. A handler never sends.** A follow-up that every machine can compute is written in place by every machine (the
  field itself, `gv_Bury`, `amt_ExecuteOfficeMessage`, `sim_MoveBuildingMoney`). No simulation code is gated to one
  machine: neither the message's issuer nor the original's day master decides anything. What still sends from one
  machine is a player's input (his windows, his answers, his fight orders, the test player) and the session's own
  messages. Nor does an event belong to a machine: every record is one state on every machine but a news box, which
  is its human's machine's display.
- **C. Event field commands.** Contested event fields change by player commands with compare-and-set: the first in
  the server's order wins, a later one is refused alike everywhere. `watch_bind` is the rule that binds a watch to an
  attack; every attack is a shared kind and binds by it in place (`sim_BindWatchHere`), so no code issues the command.
  `patrol_step` takes guards out of a watch, and the watch's own run steps by the same rule in place.
  `event_answer` answers a question (docs/events.md).

## The home machine and the shared region

include/aishared.h describes the mechanism; the code is in src/aishared.c, cm.c and src/zig/aishared.zig.

**The home.** `ai_HomeSlot(c)` is the player index the original's gates give a character: its netId share of the
players; for a worker, or a master with a job in an owned building, its owner's; for a human, his own. A departed
index falls to the first index still playing (`ai_LiveSlot`). `ai_IsHome(c)` asks whether this machine is the home,
`ai_HomePlayer(c)` is the home's human, for code that read the local player. Each index's human is in
`ai_HomeChars`.

**The region.** Between `ai_SharedBegin(part)` and `ai_SharedEnd` a part of the AI runs on every machine alike:
- Draws come from the part's stream.
- A send is applied in place (cm.c `cm_RunHere`): its handler runs at once as another machine's message would, with
  the query cursors kept and the region suspended. A send with an apply function of its own runs it the same way
  without the message (`cm_CallHere`): the field family's (field values and deltas, a field's bits, a float delta,
  opinions, held rounds, a model, the statistics, a decision), the crimes', the offices', the graveyard's and the
  alchemist's, the goods' and money's (sales, money moves, production, an object's move or removal) and the
  buildings', objects' and carts' (a building made, upgraded, destroyed or owned, a home, a removal, a plant, a cart's
  state and its route's end), the characters' (walks, stops, gestures, a stage, a job, a scene character's removal,
  a creation, hire, spawn, takeover or death) and the parties' (a new party, a leave, a master change, a cancel, a
  ready, a postponement). A shared kind's event messages (a new event, its times and tail, a job's event left) and a
  new party carry the send's long message into their apply and are classified first as the message would be
  (`cm_CallHereText`), so that an event of a kind that is not shared is still refused. Code that reads no slot
  writes the change itself where a send would apply at once (`cm_InPlace`): a worker's job kind at his move (sv.c
  `sv_MoveMember`). A send that returns no slot and only changes fields calls its apply itself, without a slot: an
  empty good's removal, the desire, action point and skill deltas, a market's goods deltas, an evidence pair (cm.c
  `cm_HereWithoutSlot`). A chimney's smoke is each machine's view: where the send would apply at once it is shown
  there, with neither a slot nor the region's suspension (`cm_SendUpdateSmoke`).
- Each send's slot takes its final state. A handler that gives its slot a value keeps it (`cm_KeepValue`: a hired or
  created character, a bought object); without `cm_KeepValue` it gives none in place.
- A group (at most 64 messages) is held and checked whole at its end, then applied or refused whole. Its members
  keep their messages, apply functions or not: each check (`cm_Checks`) reads a held message against the state before
  the first apply, and the handlers run through `cm_RunHere`. A group its handlers send (an event's alloc runs a
  region of its own) is held behind it.
- Event searches walk the records by id (`he_FindOrdered`) and skip a network game's records of the kinds that are
  not shared (the news boxes, each machine's display).
- A send's class comes from aishared.zig `sendClass`. A shared kind's event messages, a party record's changes and
  a graveyard's orders (its entries' leases, holders and care, a burial, a raised dead) are plain state. A type whose
  sender applies it by call (`by_call`) has a message in a region only as a held group's member; outside a group its
  message is refused, as a send that skipped its call. The types without such a call apply their message in place
  (`in_place`): the setup's and the market's, a fight's walk, a cannon's effect, a cart's route. An event's, a
  fight's or a cutscene's own message, a session message, a group left open and a wait for an answer are refused
  too. Every refusal is traced "ai: shared region: ..."; netsim fails a run on that line.

Everything else a region sends, the events with their payments in one group, applies in place; its news are
notices.

The AI's sends by part and type, those applied in place, the actions and the events' handler runs by kind are traced
hourly and at the day end ("ai: sends ...", "ai: actions ...", "ai: events: ...") and printed by netsim.

## The AI: what runs where

Per minute (cm.c `cm_ExTime`, every machine): the state hash, the test player, the wind, the shared masters,
`he_RunEvents`, the parties' decisions, the rating, `ai_UpdateDesires`, `ai_UpdateCharacters`.

- **The character pass** (ai.c `ai_MasterUpdate`) runs in the characters' region on every machine. The events,
  deaths and grave orders it creates apply in place; its cannon balls start in place (the cannon balls, below).
- **The masters** of an owned business, a computer's or a human's (`ai_BuildingRunsMasters`), run in the masters'
  region at the minute's start. What they make (job orders' events, hires, buys, repairs, room moves, the workers'
  leaves and lazing, the money moves) applies in place. Where the original read the local player they read the home's
  human, and a human owner's production setting where it tested the owner's kind. Each master starts from empty work
  tables.
- The player's budget and order flags for a master change by player commands (`master_budget`, `work_order`).
- **The production settings** (lcmap.c `ai_Settings`) are shared: every machine makes a human's building's record
  when the building is made or handed to him, its seed from the masters' stream. The master letter edits its own copy
  and sends it at its exit as the command `production_setting`.
- **The round** runs in the round's region: `main_RundenBeginn` for every character at the day end's message,
  the day's turn, and after END_ROUND `main_EndRound`'s AP event costs, renovations and budgets.
- **A new game's setup** (f3init.c `init_SetupNewGame`: the town's characters, buildings, offices and relations; then
  `init_SetupMarkets`: the markets' fill, sync and shake) runs in the round's region on every machine, between the
  start's first two barriers (docs/network.md, the start).
- **The round's figures** (the round report's lines): the masters, the renovations and the goods made book them in
  place on every machine; the windows by the command `round_spending`. At the day end's message every machine rolls
  every human's figures into the totals (`main_CloseRoundFigures`); a booking after it goes into the next round.
  The shared events book theirs in place on every machine: the construction's payment, the worker hires' cost, the dark
  deeds' fees, the burglaries' and robberies' takings, the pickpockets' and the ransoms, and a fight's loot
  (`lootTakings`, its total `missionMoney[1]`) at the fight's end.
- **AP events** (`he_ApEvents`): the round (`main_RundenBeginn`) and the shared kinds' runs (ransom, pillory,
  apprenticeship, university, lover) register their entries in place, so every machine has the same entries in the
  same slots; `main_RundenBeginn` counts them down on every machine right before its grant, as the original's round
  start followed its count down; after END_ROUND every machine takes each human's entries' cost from him while his
  player plays (`main_EndRound`).
  Netsum's character rows carry each character's sums (`apIncome`, `apEventCost`, `apRounds`). `CMSYS_AP_EVENT` (0x4c)
  stays reserved: no machine sends one.

**The day's turn** (main.c `main_DayTurn`): the original day master's daily steps run in place on every machine, in
the round's region, at the day's barrier. The barrier is a sync every machine sends (`cm_SendDayBarrier`) while it
draws frames; the server answers every machine at the same turn's start, and the answer runs the turn. A machine that
left takes no part, and the others run the day's steps without it.
- The incomes (`main_DayIncomes`): the elections, the original master's at the day end (`main_DayElections`: the
  columns without a human elected, `amt_CheckOfficeColumns`, else the council's party of the kind 1 of every player's
  character, its host the first player still playing; none while a council still runs), the offices brought in line
  (`amt_UpdateOffices`) unless there is a council (which brings them in line at its end), the crimes' retirement
  (`gv_SendCrimes`: the open ones counted down, the handed-over ones whose trial is gone freed), the round's settle of
  every living character (`main_SettleRound`: its buildings' round sums, stores and wear, the wages with the unhappy
  workers' quits 0x33 and thefts 0x34, the graveyards' turn `gv_GraveyardTurn` with its grave orders in place and its
  notices, the town's handover of the buildings of characters without a home), the characters' day
  (`gm_DailyCharacters`: the deaths, the births with their baptisms, the population; its news notices; a newborn's
  change to a child waits for the pass's next pump, where the original's queue came back), the worth mood, the incomes
  (taxes, the income histories, the clears of the round sums), the town offices recalculated, the upkeep, the wages
  and the office check (`amt_CheckOffices`: the holders who no longer fit lose their office, the town offices,
  the deputies and the office 0x22 elected; a town's missing building is built in place on a site of the town scene,
  which a network game shows alike on every machine; the news are notices), in the original's order. Every message
  before the barrier is in the incomes and cleared by them, every one after it is kept.
- Then, in the original's order, the daily event checks (`he_DailyEventChecks`: the town's daily affairs,
  docs/events.md, and the inns' day: the dark corner's clear, the regulars' table left by the dead, the owner's inn
  report as a notice), the rank-ups (`gv_CheckRankUps`: a ceremony 0x69 for a human, the level for any other, the
  citizenship's news a notice), the citizens' daily flags, the statistics, the town's disasters
  (`ord_UpdateMessageEvent`: the record's draws, the plague, fire or storm made in place), the founders
  (`he_SpawnFounders`), the relations' decay, the councils' new members (`hmt_FillCouncils`), whose created characters a
  region's slot gives at once, and the figures (`main_UpdateFigures`: the days in the job, the computers' master exams
  0x24, the bankrupt masters' health), the original's round end. The founders and the councils' new members come after
  the rank-ups, which leave them for the next day.

The turn comes before `main_EndRound` and the next day's clock.

## Parties and fights

**Parties** (cmscene.c, `CMPARTY`): a party record is the same on every machine at every message point. It comes by
message and every change goes by message or is made in place: joins, leaves, the master change, postponements, the
ready and the cancel; its end comes in its shared run (below). No machine drops or changes a party on its own. In a
shared region these messages apply in place: a new party takes its id from every machine's counter and its seed from
simrng. A send applied in place never goes on the wire, so no change applies twice. A cutscene runs on a copy of the
record, so a machine that still owes it when the end comes runs it from a kept copy. A cutscene changes no shared state
itself: what a player answers in it goes out as his input (`CMSYS_PARTY_ANSWER`, below), so does single player's pause
of the shared bodies while it plays (`CMSYS_SCENE_PAUSE`), and no machine waits in it for another.
docs/network.md has the messages that travel and the old ones refused. The members' and the host's links to the party
(`partyId`) clear at its end, not at a cutscene's.

A party's decisions before its time run in the minute step on every machine (`cm_DecideParties`), in the events'
region, by ascending id:
- An ownerless party gets the human of the first index still playing as its host.
- Within the hour before its time, while not ready and while its human host plays, the ready check
  (`cm_CutsceneReady`): a member gone leaves it, and so does a human member in another party, but for a party whose
  members are its own (flags 0x80), which that postpones by 30 minutes; a host who is no member gives way to the first
  human member, else a computer member (5 minutes); then the ready, which sets the members' `partyId`; a refused ready
  postpones it by 30 minutes. A postponement to 22:00 or later goes on by 9 hours.
- Then the kind's check; its news are notices, its changes in place; 0 cancels the party.

Every party kind runs shared (`cm_SharedKinds`: the picture show, the council, the trial, the fight, the duel, the
execution, the wedding, the birth, the death, the bankruptcy, the auction and the sale): after its decisions the party
is run on every machine (`cm_StepPartyRun`): once its time has passed it opens, and the bookings that need no answer
apply (the kind's open function: the child's kind, the death's outcome with its revival or forfeit). At its end the rest
apply in place (the kind's resolve function, split from the original's run function) and the party ends, with no end
message. A kind that asks nothing ends in the minute step after its opening. The council, the trial, the fight, the
duel, the auction, the birth and the death ask: their run fixes at its opening the humans it asks (an answer slot each,
`CMPARTYRUN.asked`) and a deadline in the game's ticks (`tb_GameTicks`), so that the answer time is the same at every
game speed:
- the council: each human member still playing whose office's column has votes for him (`cm_CouncilQuestions`), 1500
  ticks (21 s, the original vote dialogs' time) per vote of the most asked one, at most 6;
- the death and the birth: their host (the dead person, the parent), the cutscene before the question as it plays
  (2647 and 1036 ticks) and 120 s (8572 ticks), where the original's question had no limit; unless the insured plays
  on, the death then asks the heir in a phase of its own (`cm_NextDeath`), 120 s, as the original's family tree had no
  limit either;
- the trial and the auction: a phase each of their questions (the kind's next function, `cm_NextTrial`,
  `cm_NextAuction`), which asks anew and has its own deadline of 1500 ticks (21 s, the original dialogs' time). The
  trial's are the accused's plea, the accuser's torture and instrument, the torturer's mercy, the three votes of the
  judge and the assessors, and the judge's sentence, each of a human playing; the auction's are its rounds (at most
  5), each human bidder still in who can pay the price asked for his bid;
- the duel: a phase each of its questions (`cm_NextDuel`): each duellist playing is asked whether he cheats, then in
  up to three rounds whether he insults, dodges or shoots, 750 ticks each (10.5 s, the dialogs' time) after the
  scene before the question as it plays: the intro (2075 ticks), the cheats (420) or the round before (its turns'
  waits, at most 1190 ticks, `cm_DuelSceneTicks`). A phase's shots
  and rolls are settled at its end in the order of the original's turns, a shot in its turn (the original's landed
  when its animation reached it, which the scene's frames decided), its hit taken at once; the cheaters' seconds'
  shots come at the end of the first phase. The hit that takes a duellist under a fifth of his life downs him, which
  ends the duel (the original checked before the hit: the next shot at him downed him, also a miss, and that hit's
  damage was not taken);
- the fight: its start dialog and a capture's question (the fight between machines, below);
- each with 72 ticks (1 s, the longest lookahead) for the answer's way.

What the original asked a player in the cutscene is asked while the run is open, on the machine of the player who
answers (the kind's ask, `cm_AskOpenParties`): his answers go out as inputs (`CMSYS_PARTY_ANSWER`, 0x4d: bits of an
answer slot, or that his slot is done) that every machine takes into the run until its end and drops after. A run that
asks ends in a tick's step (`cm_PartyRunsTick`, in the events' region) at the first tick at which every human it asks is
done or has left the game, or its deadline has passed; a member without an answer gets the original's default (a council
vote: what his own judgement gives, as the dialog's timeout proposed it; a trial's question: its first button, the
instrument any one, as the original's one of three shown, the vote an acquittal, the sentence the accused's rank + 1; a
duel's: no cheat, the shot; an auction's round: no bid; a death's question: no revival, the heir one the family tree
offers, at random as the death's event picked the successor). A computer or a human who left answers by the kind's AI
callback when the phase ends, with the run's own generator (`CMPARTYRUN.rnd`, from the party's seed). An answer is
tagged with its phase, and one that arrives after it is dropped. A question still open on a machine then is closed. The
council's votes are a nibble per office of the voter's slot, the ties and draws come from the party's seed, and its
outcome is logged for the cutscene (`cm_SessionLog`); so are the trial's (`cm_TrialLogOf`: its crimes, answers, votes
and sentence) and the auction's (`cm_AuctionLogOf`: its rounds and winner). The trial's bookings come at its end (the
crimes retired, the fees, the sentence, the mercy's and the robe's relations), as do the auction's (the winner's last
bid, also when its last round had none, 9/10 to the town's chest and 1/10 to the holder of office 0xb, the building's
ownership, price and year; without a winner the town keeps it), and the duel's (the score healed fivefold to each who
did not cheat, the loser's office lost with every player's notice of it, both relations +15). The birth's and the
death's cutscenes ask (the child's name; whether the insured plays on, else the heir the family tree picks, whose
take-over is the answer), so they are shown while the run is open; so is the duel's, which shows each phase as it is
settled and asks the next after it, as the original's scene did (`cm_DuelAskInScene`); a scene behind its run asks
nothing more and shows what was settled. The death's party stays until the end, so its event's estate handover (he_c.c)
waits for the answer. At the end the heir takes the dead human's place on every machine (`gm_TakeOverCharacter`): the
heir's record moves into the human's slot, which his machine plays as its player and the others as his; the death's
event then finds him alive. The other cutscenes are presentation after the end, on each machine that would have run them
(`cm_PartyOwed`; the council's on every member's), from a copy. The sale's relations are applied once, where every
machine of the original ran it and sent them. The run's stage, deadline, humans asked, those done and answers are saved
and in netsum's party rows.

A network game's clock runs while a run waits, so the world goes on: a voter, holder, challenger or applicant who died
or whose human left by the end takes no part in the council (a vote for such an applicant counts as none), a trial one
of whose accuser, accused, judge or assessors (or its torturer, when it tortures) died calls the trial off with nothing
booked, as the original's run gave up, an auction's bidder who died or whose human left bids no more and takes nothing,
a duel whose duellist died before it opened is called off, while one who dies since fights on as the original's copy of
him did, unasked, the bookings on him coming to nothing, a day end in a council's session makes no second one, and an
heir picked who died or is no longer one the family tree offers (a living child older than 10) gives way to the default
heir; a human playing with no heir left forfeits the estate and starts anew, as one without an adult relative, and the
death's event finds the successor of a human who left. Each record runs once: every party ends at its run's end. Single
player's clock stands while such a run is open (`cm_PartyRunsHold`, in the clock its game reports, docs/network.md), as
the original's stood in those cutscenes: one player waits for nobody, and the hold follows the shared state, so a replay
holds alike.

Per frame each machine does only what is its own (`cm_UpdateParties`): it asks its player the open runs' questions and
shows the cutscenes it owes, one at a time: a dialog's frames inside a cutscene, its first fade to black too, start
no other.

**The fight between machines** (cmfight.c): a fight (kind 3) runs shared on every machine like any party.
- Its run opens in the minute step. A fight whose attackers or attacker's building are gone, or whose carts hold
  nothing, is called off (`cm_FightAdmit`). A fight without a human member playing is decided at once by strength, in
  place, from the region's stream (`cm_FightQuick`).
- Else the fight takes one of `CM_FIGHTS` slots (one per human player: a human is in one ready party at a time) and
  is built headless in its slot's scene: its walk map, its bodies (flag 0x8000), its cells. The slot a fight takes is
  the next one whose fight has ended, on every machine alike. With no slot free the run waits unopened, the party
  kept. So does a fight one of whose fighters is in a fight built (`cm_FightCanOpen`), until that one's end: a
  character fights in one fight at a time, as in the original, which ran one fight at a time. Fights pick their
  fighters apart (a building's workers defend it while some of them raid elsewhere; a gang at a gathering place meets
  two others), so without the wait one character could be in two.
- A fight's state lives in a store (`CMFIGHT`) with a scene of its own among the last `D3_FIGHT_SCENES` (55 to 63),
  which no interior or cutscene takes (d3_tools.c `d3t_FindFreeScene`): `D3_FIGHT_SCENE0` + its slot, else the one
  the kept fight's presentation leaves free (cmfight.c `cm_FreeFightScene`). There is a store per slot and the idle
  store (src/zig/world/fight.zig, the original's globals of its one fight), and each machine's kept store (View). The
  code reads and writes the store selected in place (`cm_Fight`): a shared path selects the fight's by its slot, the
  interface the one this machine shows, else the idle store.
- Phase 0 is the start dialog: every human member playing is asked, until the intro's length, 120 s and a margin
  have passed (`CM_FIGHT_INTRO_MS`); the attacker's 1 settles, a raided defender's 10 / 50 / 90 offers that share.
  At its end every machine draws the offer's acceptance and the computer defender's escort roll from the run's
  generator and books the loot in place (`cm_FightSettle`).
- Phase 1 is the fight, which keeps the run open until it is over (`CMSHAREDKIND.busy`): a winner, or the countdown's
  end. Per tick (`cm_FightTick`) every running fight steps in its own scene with its own generator (`cm_FightEnter`):
  the computers' orders (a human's who left the game too), the winner check, every member's orders, poison, turning,
  bombs. Its messages (0x4e, 0x50, 0x51, 0x55) are made on every machine and applied at the step's end
  (`cm_FightLocal`, cm.c `cm_FightFlush`), never sent. The player's orders and single player's pause are messages
  applied at the turn, in their fight. A fight body's action callback runs in its fight's state (`cm_FightActionCB`);
  its walk is stepped and avoids the others as a body of the shown scene, at the cutscene's speed (ch.c
  `ch_WalkSpeedFactor`).
- Phase 2 follows a won capture whose attacker is a human (`cm_FightCaptures`): he is asked what becomes of the
  building until 120 s and a margin have passed; without an answer it is 0, honour.
- At the run's end every machine books the end in place (`cm_FightFinish`), drawing from the run's generator: the
  weapon loss, the carts' goods, the capture's choice (the human's answer, the computer's roll), the guards' bars and
  bounty. Then it carries the fighters' health back (`cm_FightClose`) and drops the bodies and the scene, which is free
  again (`d3if_FreeScene`), unless this machine shows the fight: then its copies become local (`ch_MakeLocal`) and its
  store and view are copied to the kept store (`cm_FightKeep`), their bodies' objects and the scene list repointed to
  the kept copies, so that the end dialog and the outro show them where they are. The slot's store ends alike on
  every machine, its view empty.
- What every machine booked is netsum's fight outcome by the party's record (`cm_FightOutcome`): the winner, the
  start's loot, the health carried back, the weapons lost, the end's choice and value.
- A member's machine shows the fight while its run is open (`cm_RunFight`): the scene, the intro (which ends with the
  start dialog's phase), the dialog as its answer, the fight loop, the end dialog and the outro. Its sounds and texts
  play only there (`CMFIGHTVIEW.shown`, cmfight.c).
- The holder of a cart's goods the fighters pick up is the fight's own (`cm_WareHolder`); the loot reaches every
  machine by the end's sales.
- No decision reads a fighter's model. One who escaped is gone by his hidden flag; the shadow dagger's holder is
  unseen while no enemy stands within reach (`cm_Unseen`, from the bodies' positions); the display hides him by this
  machine's viewer alone.
- The end dialog shows the booked end (`cm_FightEndDialog`); on the attacker's machine it asks phase 2's question.
- Each fight's ground is saved once its map is built, in its store's table (`cm_FightGround`), which its path
  searches restore. A thrown bomb's crater lands in the fight's floor at the cell it fell on. An attack on a ground
  cell whose pot or bomb is used up (an order given while the last one was in the air) ends (cmorders.c
  `cm_RunCutOrders`), the throw under way left to finish.

The cannon balls, the interiors and the bodies of a machine's own display are under the fixed sim tick, above.
