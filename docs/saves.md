# Saves

A save must bring the shared world back alike on every machine (docs/lockstep.md). The save format version is
0x1007b: the original's 0x1005a with a character's
flags in four words by kind (`roundDeeds`, `standing`, `elections`, `aiConduct`) in place of the original's three, the
characters' fields one by one (`ls_WriteCharacters`), the World's walked globals (below) and the port's blocks
appended to a full save (`LS_VERSION`). A
single player save's message queues may hold a message that sets a character's field by its offset in the record (cm.c
`cm_AddFieldValues`), the offset of the record's layout (src/zig/world/character.zig). A network game of another
version is refused at its start (f3init.c `init_JoinNetworkGame`), and so is any other save of another version (ls.c
`ls_LoadGameFrom`). A city file of a new game (`ls_LoadCity`, a network game's city by `ls_ReceiveGame`) is a
map-only save of this version or of the original's city files' (0x10053 to 0x1005a, `LS_CITY_OLDEST`,
`LS_CITY_NEWEST`: the install's are 0x10053 and 0x10056), any other is refused: an original's has its actions all
free and its characters start without flags. A refused save, and one that cannot be read, shows the
box of a wrong version and the game ends (main.c `main_RefuseSave`, traced "load: the save is refused" after the
reason); a network game's host save that a machine cannot load is refused so too.

## The walk of the World

A global of the World that Zig owns is written as a block of the walk (src/zig/world/save.zig, ls.c `world_SaveTables`):
its C name, its record's size and its count, then its records' bytes, each its layout with what is no state zero as
netsum's reflection sees it (a `pad…` field, the gaps, a union's variants other than the one its record's
`netsumVariant` names). A pool's records are written in their slots with their generations, the free ones too; what a
record holds of one machine's own (a cart's job, a slot of the events; a character's job, which may name a record of a
kind each machine keeps in its own slots, is written as its id) is written as every machine has it (ls.c
`ls_FixSavedObject`, `ls_FixSavedChar`). A load reads the blocks in the order they were written (ls.c
`world_LoadTables`) and takes the bytes as they are; a block whose name, size or count is not this build's global fails
the load, which is traced ("load: ... the save's ..."). The walked globals, each group at its place in the save (ls.c
`LS_CRIMES` and the other lists): the objects, with the order of the lists that hold them after them (`ls_ObjectOrder`),
the buildings with the forests' plant maps, the graveyards, the alchemists' records and the id counters (`ai_Ids`) and
the building sites (`ai_BuildSites`), the characters, the player records, the markets and the towns (their yearly
inhabitants, the city's Assets, written by hand after them), the offices, the laws' current values (`gv_LawValues`), the
crimes and the evidence, the opinions, the statistics, which avatars a character was made from
(`gv_AvatarsUsed`), the events' shared kinds (the other kinds' records after them, by hand) with the AP events, the
party records, the history's lists, the weather and the wind, the cannons' effects, the bodies and their actions
(below), the missions, the production settings, the alchemist candidates' walk and the historical characters' state
(`hmt_*`), the carts' routes, then the town's walk map as its last build made it, written by hand (ls.c
`ls_WriteTownGround`: its cells a side, origin, cell size, heights and ground types), which the load puts over its own
build (`ls_PutTownGround`). An original's city file (`ls_LoadCity`) has its records read field by field, as the original
wrote them.

The bodies (`ch_Bodies`), the actions (`ch_Queue`) and the walks' paths (`ch_WalkPaths`, which a walk searched at its
start alone) are walked in their slots with their generations (ls.c `ls_WriteBodies`): the bodies of the characters, of
the carts, of the animals and the shared scripts' figures (the bodies the running shared scripts name, below), the
shared queues of the animals, of the figures and of those the engine object names an owner of; another body (a duel's or
a kidnapping's copy) is written as a free slot whose generation the save retires, another action free, as is the path of
an action not written: what made them makes them again. A body of a building is written hidden, as on the machines that
do not show the building (chwalk.c `ch_ActFade`). After them, by hand: each body's owner (the record names none: a
character by its place in `ai_Chars`, a cart by its object's, an animal by its record's in `anm_Animals`; the figures
last, in the order they were made, which orders the figures of one name in the step, ch.c `ch_Order`). The load reserves
the scenes the saved moves, gate walks and dummy walks go to, as play reserved them when it queued them (ls.c
`ls_ReserveActionScenes`: a move to a key of no scene fails), takes the records as they are, but a body paused by single
player's cutscene (`CH_PAUSED`, which no cutscene of the load resumes) goes on, and makes each body's engine objects
again (ls.c `ls_MakePuppet`): its model in the scene its record's key names (`sceneKey`, which may be another than its
building's or room's: a country site's workers stand in its outdoor scene, their room a hut; the scene is reserved as
play reserved it, `ls_BodyUniverse`) at its place and angles, its owner's name and marks, the objects in its hands, a
cart's cart where the record's `anim.cart` has it, and its animations in their slots with their clocks (ch.c
`ch_PutAnims`). A blend's morph is made again of what `anim.blend` keeps of it (`ch_PutBlend`: the animation and key
frame it starts at, the one it ends at, its length) and goes on at its clock; so does a turn's path, of what
`anim.turnPath` keeps of it (`ch_PutPath`: its keys' time, the angles it turns by, the body's place and angles at its
start). An action's scene object (`ch_ActionObjects`) and step sound frame, each machine's, start none.

## The port's blocks

- `RGXSTAT3`, its length first, which must be this version's: the place in the running minute (docs/network.md, a loaded
  game's clock); then the walked game's tick (`tb_GameTicks`, which the time stamps in saved records count), the
  generators (`simrng_Generators`: the simulation's and the AI's streams), the parties' shared runs (`cm_PartyRuns`) and
  the fights' stores and outcomes (`cm_FightStores`, `cm_FightOutcomes`: an ended fight's outcome waits there for its
  party's run) and the slot a new fight looks from (`cm_FightNext`), the first character the goods reserves' walk checks
  next (`lc_ReserveCursor`, lcdom.c `lc_UpdateGoodsReserves`), the missions' seed (`ai_nSeedMission`), each player
  index's human character (`ai_HomeChars`), whether the day's town routines are due (`he_TownDayDue`), the applicants'
  next sex (`amt_Flip`), the player whose choice of the next mission the game waits for (`ai_MissionPartner`) and the
  animals (`anm_Animals`, their generator, clocks, count, the next one stepped, whether they are in use). A run whose
  party record the load dropped before is dropped with it (cmscene.c `cm_TakeLoadedRuns`); the fights' scenes and views
  start empty (cmfight.c `cm_FightResetViews`). Last the running shared scripts (ls.c `ls_WriteScripts`, below).
- The local trailer (`ls_WriteLocal`), last in every save, the map-only one too: the machine's own view of the game,
  then its length (u32) and the tag `RGXLOCL3` as the file's last 12 bytes, so that a reader finds it from the end
  (`ls_SharedSize`). Everything before it is the shared part. It holds the machine's `ai_PlayerId`, its player's header
  fields (name, worth and the rest `main.c` reads for the join), the building and room its view showed, every player
  record's camera and odds of the dice and poker games (`AIPLAYERREC.duelBias`, `tavernChance`, `pokerChance`, which
  only the player's own machine sets), each building's room its panel shows (lc.c `ai_PanelRoom`; the original kept it
  in `AIBLD.mainRoom`, which the port leaves to shared code), the banks' offers (`AIBLDVIEW.credits`, kept for the
  machine's player, f3gmt.c `gm_GetCreditOffers`), the shown camera, the quick list's function keys, the message boxes
  (`HE_MESSAGEBOX`, made only where their player plays) and rand()'s state, which the presentation and the machine's
  other own draws move on it alone, and the cannon window's sliders, aim and selection (gv.c `gv_Cannon`), which the
  shared part holds as a new game's reset leaves them. A load reads the save whole first and lays the trailer over the
  shared part; a save without one loads as written, rand() seeded with 0.

The upgrade effect's mark lives in f3init.c's table while the game runs (`init_MarkUpgrade`); the save writes it into
flags (0xa0) as the original did, and a load moves it back out.

## Loading the shared events

A save holds records as its machine had them, copy marks included; a load makes them one state again:
- It takes the copy marks off the records of the shared kinds (he.c `he_ShareLoadedEvents`).
- A record that was one machine's own copy under its own id (a town simulation, the graveyard workers', a network
  game's copies of the day's routines) is dropped and made anew after the streams (`he_RemakeLoadedTownSims`,
  `he_RemakeLoadedTownDay`). Every human still playing gets the own events he has none of
  (`he_MakeLoadedHumanEvents`). The population, the bard and the walks, made by message with one id everywhere, keep
  their records.
- A network game's town and history events with copy marks are dropped (each was one machine's record or followed its
  machine's own draws); the plague, whose copies took every change from its active copy's posts, keeps its record.
- A network game's records with copy marks of the kinds the original made on one machine (the ransom demand, the
  fine, the pillory, the denunciation, the duel challenge, the carousal, the healing and the gypsy camp's show, whose
  characters leave them, the gypsy's curse and slowdown, the petty loss, the event good, the sending home, the
  research, the room upgrade and the demolition, whose buildings lose their marks, a bought building's new
  master, a master's hire, the money messenger, the staff's dismissal, quitting and theft, the alchemist's research
  and training, a building's offer, a bribe and the ceremonies of a passed exam, a title and a skill's level) or
  whose copies missed changes their active copy did not post (the pamphlet, the blackmail, whose partners lose their
  marks with it, the university, whose child may be sent again, the domicile, the credit) are dropped. Single player
  keeps them, and its denunciation or duel challenge not yet shown asks its human anew.
- An older record that still waits for a send slot (a deed's figure, an errand's sale or spawn, a haunting's walk,
  a council's due, a secret room's agent or walk, a transport's route, a construction's payment or building, a
  master's spawn, a promotion's rank drop) is let go of the slot and goes on, or ends, as the handler's
  `he_ShareLoaded*` says. A single player's offer or ceremony whose window was shown asks again. A trial
  waiting for its crimes' hand-over takes the answer the crimes show: held for it, or refused.
- An election's award with copy marks is dropped in every game: the original's was one machine's.
- The event bar's records' handlers run once to show their windows again (ls.c `ls_FixupAfterLoad`), but a shared
  kind's: its question's window opens per frame.

A load restarts this machine's own scripts, which display; the shared scripts, the bodies and their shared actions go
on where they were (the walk, above; the shared scripts, below).

## The shared scripts

The running shared scripts (evt.h `evt_Share`: the construction's builders and tree fellers, the bard's crowd) are
World: their figures walk in the town, their callback counts the construction's placed trees. The save writes them after
`RGXSTAT3`'s tables (ls.c `ls_WriteScripts`): `evt_Share`'s count, then each script in the order of its id: its record
(`LSSCRIPT`: name with its event's mark, id, group, flags, mode, wait, scene and generator; its pointers as offsets into
its source and its stack, its function by its place in the script's, its command by its place in `evt_Builtins`), its
preprocessed source and lines, its variables' bytes, the used part of its stack, the waiting command's string arguments,
and its words that name something (`ls_ScriptWords`: the body it was started for, the waiting command's arguments, the
int variables' elements, the running frames' locals on the stack), each by where it is and what it names: a body by its
slot, a shared kind's event by its slot, a place on its stack, a callback, an object of the town's scene by its path of
names from the top, or from a building's model by the building's slot (each with the count of its siblings of that name
before it); the town is selected meanwhile, whatever scene is shown. An object freed leaves the shared scripts' words
that held it 0 (evt.c `evt_ForgetObject`, as a deleted body does by `chc_ForgetCharacter`), so none holds an address the
save cannot name. A script whose source includes another, or that holds a place outside its own source or stack, is not
written, traced ("save: the shared script ..."). The load compiles each script from its source in a free slot, puts the
bytes and the frames back and the named words as the loaded game has them (`ls_ReadScripts`): the script goes on at its
statement, in its wait, with its generator and id, and the construction's and the bard's records keep the script's id.

## The shared part

Every machine of a network game writes the same shared part. It is written as the machine of the first human still
playing (`ai_FirstHomePlayer`) has the game: his character is the header's player and the saved `ai_PlayerId`. A
load gives its own machine's player back from the trailer (`ai_LocalHuman`); an original's city file's other humans,
kind 7, are read as `AICHAR_HUMAN`. What else each machine has its own way is written alike:
- the header's view: no building and no room (-1); the player records' cameras: zero; their odds: the day's start
  values (0.5, 1, 1); the banks' offers: none;
- the events: the shared kinds' records in their slots (the walk, `he_Evts`), the other kinds' after them in the order
  of their ids, not of their slots, which are each machine's; the message boxes go to the trailer; a send slot's event
  (`CM_SLOT_EVENT`) by its id;
- a cart's job (a pointer into `he_Evts`): 0;
- the quick list: none;
- the message queues, in a network game: as a new connection has them (cm.c `ai_ResetMessages`), the last made ids
  kept; a loaded network game starts a new session;
- a body of a building: hidden, as on the machines that do not show the building (chwalk.c `ch_ActFade`); a parked
  walk and a presentation's action: none;
- the scene (d3_wr_io.c `d3_SaveShared`): the shown camera at the origin; the day's light and fog and every light as
  the first set and key set them (the blend follows each machine's frames, a lamp its random phase); an object on a
  path as one machine's presentation (a windmill's sails, which scripts that are not shared turn), now or before, at
  its pose before its first such path (d3_anim.c `d3anim_KeepBase`), as on a machine whose scripts never moved it: a
  path frees itself at its end, and a turn started during another ends where that one was; no group head that is the
  display's own (a gfx info's model, a body) and saves nothing.

## Network saves

Each machine of a network game saves its own copy (`Gamedata\network\<name>[-<SAVETAG>].SAV`), at the message point
the request runs at (`CMSYS_SAVE_REQUEST`, cm.c `cm_ReleaseSave`), the same on every machine, whatever it shows then.
Each writes its .SAV to memory and sends the hash of its shared part with its `CMSYS_SAVE_ACK` (options.c
`ai_SaveNetworkGame`), then writes the files; a hash apart from the own one is traced ("save: ... differs"). No
machine waits for the acks. netsim compares the saves of every run (tools/netsim.zig `checkSaves`).

No save holds a running fight, as the original saved during none: a network save requested while a fight is built
(the round's autosave, the host's save from the menu) is held on every machine and written at the first minute
without one, and a quicksave is refused then (options.c `ai_HasQuicksavePlayer`, `ai_Quicksave`). A party's run is
saved whatever its stage (`RGXSTAT3`), so a save may fall in one: the game loaded from it shows each member his
party's presentation again and takes the answers still missing.

A network game loads the host's .SAV on every machine (f3init.c `init_JoinNetworkGame`): the host uploads it, the
server sends it on to every game, the host's too (docs/network.md, the start), and each loads its shared part with
the trailer of its own copy (ls.c `ls_LoadNetworkGame`): its player and view. The load keeps the session's message
queues. A
network game loaded from a save cannot be replayed (docs/testing.md).

## Snapshots

A snapshot is a save written into memory at a message point (ls.c `ls_SnapshotWrite`: this machine's save of its game's
kind, plain, some 17 MB in a new two-player game, written in some 20 ms) and loaded over the running game
(`ls_SnapshotLoad`): the load of a save (above) that keeps the session's message queues, as a network game's does, and
draws no frame while it builds the scenes (`ai_GameState` off meanwhile). Before it, what a game's end frees of the
town's view and the load does not is freed (main.c `main_FreeTownView`: the queued quads, the name plates, the scripts,
the events' marks over the buildings (he.c `he_GraphicsInfos_arr`, whose objects go with the town's), the sounds on the
scene's objects, the weather's objects, the sky and the sun rays), and the animals' records let go of their bodies
(`anm_Alloc`), which the load gives back. The forest's scene is loaded with the rest, as a game's start loads it
(f3init.c `init_LoadTypeBScene`): the simulation's first need of it would load it with a fade, whose frames run turns.
After the load the weather is set up again from the loaded clock. The load takes some 2.2 s, most of it the scenes and
models it builds again.

A snapshot loads only over the town's game frame with no view open (sv.c `sv_ViewsClosed`: a message point of the game
frame's own frame, lc.c `ai_GameFrame`, with no interior, cutscene, fight, dialog or wait shown above it), as a load
from the menu loads only after the game's frames have ended: a view's frames hold what they showed of the old game and
would go on over the loaded one. Else it is not loaded (traced "snapshot: not loaded: a view is open above the town").
The load closes the info panel and the selection and leaves the town shown. The resync loads the host's snapshot so
on every machine, each with its own view (ls.c `ls_ResyncLoad`: its own snapshot's local trailer, as a network save's
load takes the machine's own; docs/network.md, the resync).

A snapshot loaded in place brings back the state saved, as a load from a file does: netsum's total is the one before
the load. What differs is the machine's view (`loc`): an event's send slot and display (`exSlot`, `gfx`), which a load
lets go of and makes anew. The old game's lists name none of the loaded objects: the
cleared object table leaves no building's list naming a slot (f3gmt.c `gm_ClearObjects`), which the load's
`gm_ClearBuildings` would free after the objects were read into it. The old game's characters are released without a
message (cm.c `cm_Mute`): a release leaves its job by one (sv.c `sv_MoveToGroup`), which the kept session would
deliver into the loaded game. Every machine that loads the same snapshot at
the same point goes on alike. SNAPSHOTTEST= tests it (docs/testing.md).
