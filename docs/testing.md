# Testing the lockstep

How to check that every machine computes the same world (docs/lockstep.md).

## netsum

src/netsum.c hashes the state at every minute's message point (cm.c `cm_ExTime`, before the AI) in every game.
include/netsum.h documents the log (NETSUM), the detail file (NETSUMDETAIL) and the summary line.

- **In the total**: time, characters (their rooms too, their bodies' places: `scene`, `queue`, `queue.acts`, `spot`,
  `hand`, a human's worth: `worth`, `worth.cash`), buildings (a graveyard's graves, a human's production setting and his
  `worth.equip` and `worth.stall` too), objects (by objId, their slot a value), offices, player records, the global row
  (id counters, simrng, the AI's streams, `gameTick`, weather, wind, laws, crimes, evidence as a set, history, the
  town's rating and statistics, the cannon balls in flight, ...), town positions and the walk state the walks read
  (`pos`: docs/network.md, the desync record), parties (`party`: the record and its shared run's stage, deadline, humans
  asked, those done, answers, phase, generator and kind's state), markets, the errands (`errand`), the shared kinds'
  events (`sevt`; an errand's and a shared event's slot a value), the other events (`evt`) and the fights (`fight`: each
  slot's fight with its clock, generator, sides, orders, the goods' holders, fields taken, bombs, thrown pots and
  ground, its fighters' copies with their walk state, the outcomes by their party's record), the forests' plant maps
  (`plant`), the alchemist records (`alch`) and the carts' routes (`route`), by slot.
- **Not in the total**: the local fields (`loc`: a news box whole, which only its human's machine has, the round's
  figures, a bank's credit offers, a party's cutscene on this machine: `done`, `window`, `stage`; presentation) and
  rand() (`rnd`).
- The server compares the totals (session.zig `Hashes`) and reports the first minute that differs and the first that
  agrees again; a game that left is not waited for.
- tools/netsum_diff.zig names the first differing field: `zig build netsum-diff -- <log> ...`; on desync records
  also the first sim step whose town bodies differ, and the bodies (the tick ring, docs/network.md).

## Recording, replay and netsim

- **Recording** (include/netrec.h, NETRECORD; netsim `--record`): every message the game receives and the ticks taken
  at each sync. A single player recording also holds the profile, city, difficulty and a loaded game's save.
  `zig build netreplay -- netrec-p<k>.rec` replays it and compares the replay's sends, state hashes included, with
  the recorded ones. A network game loaded from a save cannot be replayed.
- **netbisect** (tools/netbisect.zig): where a recorded game's machines parted, to the sim step or the message.
  `zig build netbisect` takes every netrec-p<k>.rec of the run directory (or the recordings named) and each one's
  netsum-p<k>.log, beside the recording or in the run directory, whose first differing minute it finds. It replays
  every recording at once up to that minute with STEPSUM= (include/netsum.h): from the minute before's hash on, each
  replay hashes the state after every sim step and every message's handler (bisect-p<k>.steps.log and .detail) and
  ends. It checks that each replay gives its game's minutes, then prints the first point whose totals differ, what
  ran before it on each machine (`# step 1615`, `# message type=0x1e sender=255 ...`) and netsum-diff's parts and
  fields there:

  ```
  netbisect: the game logs first differ at year 0 06:31: the replays hash the points after year 0 06:30
  netbisect: every replay gives its game's minutes up to year 0 06:31
  netbisect: FIRST DIFFERING POINT year 0 06:30.1, after:
    player 0: # message type=0x1e sender=255 seq=0 data[0]=0x00
    player 1: # message type=0x1e sender=255 seq=0 data[0]=0x00
  ...
    p 0 spyPaid: 0 / 1
  ```

  A replay that does not give its game says that what parted the machines is not in the messages alone (the frames,
  a machine's options or presentation); netreplay of that recording shows where it goes its own way. The cost is
  each game's replay up to the minute, the replays side by side. Arguments that are not recordings go to every
  replay (`WORLDGUARD=2`).
  A game outside netsim is bisected alike when every player started it with `NETRECORD=netrec-p<k>.rec` on the
  command line, a network game from the lobby, not one loaded from a save: each recording, in the reguildx folder of
  the install, goes into that player's desync record folder, whose netsum-p<k>.log names the minute, and
  `zig build netbisect -- <folder of p0>\netrec-p0.rec <folder of p1>\netrec-p1.rec` replays them with this PC's
  install and the build that made them. Without NETRECORD a game keeps no recording, and its desync record cannot be
  bisected.
- **netsim** (tools/netsim.zig, whose header documents every option) starts a network game, or with `--solo` a single
  player game, on this PC and checks it: the netsum logs agree, the server dropped no message, no desync was traced or
  shown, no shared-region or unframed-poll detector line, every test player line's `expect` holds. Unpaced is the
  default above `--timescale 1`. `--jitter K=SEED` makes a player's frames take 1 to 8 ticks (JITTER=), which exposes
  simulation that follows the frames.
- **Reproducible runs**: an unpaced run is seeded (`--seed N`, 1 by default), and its frames, turns and messages
  follow from the messages alone (docs/network.md, the game's side), so the same command line gives the same run on
  this PC, its desyncs and script outcomes included; `--seed` and `--jitter` vary it. Only the logs' ends differ,
  where netsim stops the games, and the network notes (`#` lines).

## The test player and test setups

The test player (src/zig/testplay.zig documents the script format and every command; src/testplay.c issues them) plays a
script of commands at game times: `year <y> <hh>:<mm> <COMMAND> <args> expect <outcome>`. netsim's `--testplayer K=FILE`
gives it to player k. The scripts are tests/testplay/p0.txt and p1.txt (the two-player run), p2.txt (the third player of
a run with a leaver) and sp.txt (single player). Commands name things by stable identifiers (`<type>.<n>`, the player's
n-th building of a type in the order they were built). Dialog commands run a dialog's button code, including its waits,
at a frame of the game screen: a screen above it (the player's own duel or scene) holds them, as it holds a player's
clicks. One still held five game minutes after its time is traced (`testplayer: waits for the game screen`), and netsim
names it when the run ends first. A step held past its time runs a minute after the step before it, as a player's
next click: what that one sent has arrived, as it had at the script's times. A cutscene the machine shows for
presentation alone does not start while the test player runs a dialog's code or has one due (cmscene.c
`cm_RunOwedParties`), nor does the next of several owed: its length is the machine's presentation, and inside the
dialog's waits it would hold the dialog and every later step of the script, so that a change of the presentation moved
them. One that already plays holds a dialog command that comes due, as it holds a click. `VISIT`
shows a building's interior on the test player's machine alone, as a click does: netsim otherwise loads no interior,
and an interior is each machine's presentation.

The parties and fights have verbs that bring them at a known time, each run shared and checked on every machine: FIGHT,
HOSTFIGHT (a fight the player hosts without being in it; between computers decided at once), GUARDFIGHT (the guards'
bounty), LOSSFIGHT (a sure weapon loss), BOMBFIGHT (a thrown pot and its crater), CAPTURE with the end dialog's choice
and AICAPTURE (a computer's capture), DUEL and OFFICEDUEL, WEDDING and SCENE (the other kinds), TRIAL, AUCTION with BID,
and DEATH, whose mode plays on as the insured, picks the heir in the family tree, or leaves the heir to the default.
CANNON fires a ball that every machine flies and lands, and leaves the cannon window's state on the player's machine as
its close does, which a save keeps in its local trailer alone. OPINION sets a building's workers' opinion of the
player; the checks DAMAGED (a riot's damage) and STAYED (the round's quit roll) send nothing. SERMON has the
player's church preach against a character, and the check PREACHED sees the others' opinion of him fall
(tests/testplay/sermon.txt).
HISTORY 21, 25 and 2 bring the robber knights 0x51, the plague 0x59 and the uprising 0x7d
(tests/testplay/disasters.txt).
MISSION makes the single player's mission done, and MISSIONEND answers the game's question for the next one, the
player command mission_end (tests/testplay/mission.txt, a single player run with its recording's replay).
tests/testplay/load.txt is the test player of the game loaded from the scripted run's quicksave (a save in a party's
run, below).

What a computer does only by a rare draw or after years (a fight, a kidnapping, an attack, a haunting, a theft), a
window's order of a human's crime building, a demolition and a trial's sentence, the test player sends as that
computer's, owner's or trial host's own message from its machine: no player command.

Test setups are player commands (src/zig/sim/cmd/test_setup.zig) that put the game into states a short run cannot
reach. They apply only when the host started with TESTSETUP (netsim adds it with a test player) and are refused
`NotTesting` elsewhere. To add one:
1. test_setup.zig: a value in `What`, a variant in `Setup`, its `encode` / `decode`, its apply and text, and tests.
2. src/zig/sim/sim_c.zig: an export `pcmd_Test<Name>` that issues it; its declaration in include/pcmd.h.
3. src/zig/testplay.zig: the verb in the command table and its line in the format's documentation;
   include/testplay.h: its `TP_` number; src/testplay.c: its cases (the setup dispatch and the call of
   `pcmd_Test<Name>`).
4. A script line with its `expect` in tests/testplay/, and the run that shows it applied on every machine.

The scripted run does not reach, and a local experiment (forced decisions, not committed) checks instead:
- a graveyard owner's decay and plunder, a graveyard's grave care and training, the pact's due day: send them as the
  computer's own messages (forcing the plunder's victim, reserving a grave) and shorten the pact's time;
- a human's ransom demand, whose kidnapping of a human succeeds by a rare draw: force it;
- a watch whose target is gone by its message's arrival, or a watch's walk home without a guard room: send the watch
  with a gone building's id or drop the room;
- the passed master exam, whose title period the run does not serve: let the exam skip the check; a bribe, as no
  player is held: hold him by his message and bribe a human (the other player, who answers) and the jailer;
- the alchemist's training and its end, and a place's research to its end: one research runs at a time, and each
  takes a day or more of the laboratory's day hours: start the training in place of the own research and run a day
  longer;
- a human's pickpockets' and robbery's takings (`gangTakings`, `burglaryTakings`), as no human runs a thieves' guild
  or a robbers' camp, and the watch catches ROBBERY's gang: book the computers' takings in the first human's record
  and let the watch miss; both values in every player's netsum detail.
- the graveyard turn's lease offer to a human holder and its notices to a human owner, as the run's graveyard is a
  computer's and no human holds one of its graves: post the offer for a computer's grave to the first human, and the
  notices to every human.
- the office check's news of an office won or lost, as no holder changes in the run, and a town's missing building,
  as no town has the three buildings its office needs: give every human both notices at the check's end, and build
  the town building without the office's candidates.
- the day's disasters (the plague, the fire, the storm), as the record's sum stays below its limit in the run: let it
  pass the limit every day and pick the next one in turn; an inn's report to its owner, as no human owns an inn: send
  it to the first human; the dark corner's clear and the regulars' table's leave, as the run's inns have neither:
  send both for every inn (they apply in place, refused for the missing object).

## Checking a change

A change is checked by the unit tests, the scripted run, the scripted run once more with each of `--view-chaos 0=31
--view-chaos 1=47`, `--anim-test 1=50` (with its options below), `--snapshot-test 0=300 --snapshot-test 1=300` and
`--engine-test 1=<name>` for slot, time and purge, and single player's record and replay. The items below
say what each checks; the others are for what a change touches.

- **The unit tests**: `.toolchain\zig\zig build test`.
- **The scripted run**: an unpaced two-player netsim run in which both test players play their scripts, each
  machine's frames take 1 to 8 ticks and player 1 has the low graphics options (`--ini`, its own options file):

```bat
.toolchain\zig\zig build netsim -- --minutes 2900 --profession 0=51 --profession 1=69 ^
  --testplayer 0=../../tests/testplay/p0.txt --testplayer 1=../../tests/testplay/p1.txt ^
  --jitter 0=3 --jitter 1=1 --ini 1=Gfx.details=0 --ini 1=Gfx.lod_handling=0 MO_MONEY
```

  It passes when the logs agree, the server relayed every message, no desync was reported, every script line's
  `expect` holds and no detector line appears: the simulation follows the turns, not the frames or a machine's own
  options, on every machine. The graphics options once changed the town's walk map (docs/simulation.md, the walks).
- **Single player record and replay**: `zig build netsim -- --solo --record --minutes 1600
  --testplayer 0=../../tests/testplay/sp.txt`, then `zig build netreplay -- netrec-p0.rec`. It checks single
  player's own rules (`GAME_SOLO()`) and that its recording replays with the same sends and state hashes.
- **A paced run** (`--pace --timescale 1 --frame-sleep 1=30`): the pacing itself (netrec.c's paced sync, the
  catch-up, `NR_WAIT_MS`, the session's turn schedule on wall time, TIMESCALE), the window's input path and the
  input's delay, which unpaced runs do not read.
- **A paced run over a network delay** (`--pace --timescale 1 --latency 50`): the lookahead's turns in flight. The
  frames' report shows the waits for a turn; `LOOKAHEAD=<ms>` among the arguments runs the same with another
  lookahead. `--loss` and `--latency-spread` impair the server's datagrams further; `--rate KBS` makes each way a
  path of that rate with a router's queue, which the links' congestion window meets (a start's upload and fan-out).
- **What a machine's presentation loads** (`--anim-test 1=50`, with player 1's other graphics options, e.g.
  `--ini 1=Gfx.character_detail=0 --ini 1=Gfx.floor_lod=2 --ini 1=Gfx.shadow_detail=0`): player 1's game drops its
  unused animations every 50 frames and loads the bodies' walks and turns as a display script names them (ANIMTEST=,
  include/netrec.h), so that its cache's first loaders differ from player 0's. The logs agree.
- **What a machine's engine holds** (`--engine-test K=NAME` on the scripted run, repeatable, ENGINETEST=,
  include/netrec.h): player k's engine differs from the others' on purpose. `slot`: every body's third animation
  slot is held by an animation of that machine's own, so the engine's first free slot is another. `lod`: the town's
  meshes at the lower detail level and the bodies always at their low-poly ones. `morph`: every blend's engine
  animation fails to be made. `time`: the clock `d3_Time` starts 1000003 ticks ahead. `purge`: the animation cache
  drops what no slot plays every frame. The logs agree when the simulation reads none of it (docs/world.md, the
  reads).
- **Each machine's own view** (`--view-chaos 0=11 --view-chaos 1=22` on the scripted run): each player's view changes by
  itself at its frames, by its own seed (VIEWCHAOS=, include/viewchaos.h): the camera scrolls, zooms, turns and goes to
  a building, a building's room is shown and left, the panel shows a building, a character or a cart of the player's, a
  read-only window of the panel's opens and closes (the statistics, the ranking, the family tree, the player's books, a
  building's balance), the graphics and sound options change. The logs agree: the View never feeds back into the World.
  A change that sends a message itself fails the run ("viewchaos: sent"); one that causes a message later, or writes the
  World, shows as the logs' difference. The scripts' lines are only reported: a step that waits for the game screen, or
  answers a question after a shown fight, is issued later, as a player's click would be, and the World moves with it on
  every machine.
- **A run at a display's frame rate** (`--timescale 1 --minutes 30 --fps 0=144 DRAWLOG=8`, CAMTEST): how smoothly
  the frames draw between ticks (docs/drawing.md, checking the drawing).
- **A 3-player run** (`--players 3`): the homes split among more than two machines.
- **`--drop K=N`**: a player whose game ends without its leave; the session makes the leave, his homes fall to a
  live machine and the others play on alike. `--desync-test K=N` tests the desync check.
- **A save** (`--load NAME`): starts from a save; network copies get `SAVETAG=P<k>`.
- **The network saves**: every network run compares the saves it wrote, each player's copy with player 0's, their
  shared parts (docs/saves.md): `netsim: the network saves agree (N compared)`. Each copy must be a whole save of
  this build: not empty, a gzip stream that inflates, the build's version (include/ls.h `LS_VERSION`) first, more
  than the header and the local trailer last. One that is not fails the run with exit code 6 and a line naming it:
  `netsim: the save QUICKSAVE-P1.SAV is no longer than its header: 0 bytes inflated: no whole save of this build`.
  What the walk of the World holds only a load reads: a `--load` network run fails so too when a game wrote no
  snapshot of the state it loaded (`netsum-p<k>.load.log`, below): `netsim: player 1 did not load the save
  QUICKSAVE: no netsum-p1.load.log`; a run whose games loaded it prints `netsim: every game loaded the save
  QUICKSAVE`. A game that refuses the save (docs/saves.md), `--solo` too, ends the run at once with exit code 6, its
  box unanswered: `netsim: player 1 refused the save QUICKSAVE: start: the own save's version 0x10066, this build's
  0x10067`.
- **What a save keeps**: with the detail on (netsim's runs), a save writes the state it saves as a netsum minute of
  every field (netsum.h `netsum_Snapshot`: `netsum-p<k>.save-<title>.log` and `.detail`) and a load the state it
  loaded (`netsum-p<k>.load.log`), before any tick; `zig build netsum-diff -- <save log> <load log>` names what the
  save did not bring back. A loaded game's first minute, single player's too, comes as many ticks after the load as
  the saved game's came after the save (docs/network.md, a loaded game's clock): its line compares with the saved
  run's.
- **A save in a party's run**: the scripted run's quicksave at year 0 21:30 falls while player 1's death waits for
  his answer. `--minutes 600 --load QUICKSAVE --testplayer 0=../../tests/testplay/load.txt --testplayer
  1=../../tests/testplay/load.txt`, with the scripted run's `--jitter`, `--ini` and `MO_MONEY`, loads it in fresh
  processes: the death asks again, the test player plays on, the party resolves alike, and the logs and the day's
  autosaves agree past the loaded game's first day end.
- **A snapshot loaded in place** (`--snapshot-test K=N`, SNAPSHOTTEST=<n>, include/ls.h): at the end of every n-th
  game minute's steps (where a network save is written; a minute with a fight or a view open waits for the next
  without, docs/saves.md) player k's game writes its snapshot into memory and loads it over the running game
  (docs/saves.md, snapshots), and traces its
  size, the times and the netsum parts but the view's (`loc`) in which the state after the load differs from the state
  before (`snapshot: year 0 07:00: 17000176 bytes, written in 18.1 ms, loaded in 2185.5 ms; the state after the load
  is the state before`, else `... differs from the state before in: total pos`); netsim prints each line, and fails
  when one could not be written or loaded or a player made none. With every player's test the logs agree; with one
  player's the run desyncs at the first snapshot whose load does not bring back every part, or leaves out what the
  game goes on from and netsum does not hold.
- **A second game in the same processes** (`--rejoin 240 --minutes 300`, with the scripted run's other
  options): at the first game's 240th minute its host asks for the network quicksave and leaves 15 minutes later as
  the options menu leaves; every game goes back to the main menu, where the host loads the quicksave as the network
  menu's saved game and the others join it again by address (REJOIN=, include/main.h). The second game's logs are
  netsum-p<k>-2.log; both games' logs agree. What a game leaves behind in its process (a counter, a cache, a buffer)
  shows here and not in a fresh process's `--load`: with the second game's logs copied out of `zig-out/run` (the next
  run deletes them), `--load QUICKSAVE` with the same options and `--minutes` plays the same game in fresh processes,
  and `zig build netsum-diff -- <copy of netsum-p<k>-2.log> zig-out/run/netsum-p<k>.log` finds no difference.
- **Exact positions** (the host's `[Network] ExactPositions`, default 1): every machine's netsum hashes the bodies'
  positions by their bits, not by steps of 1/64, so that the first minute of a last-bit difference is the first that
  differs (a game flag, the host's, include/netsum.h).
- **A screen restart** (`--solo --minutes 3200 SCREENRESTART`): the game restarts its screen once before the game, as
  a resolution change in the options does (src/main.c `main_RestartScreen`); the run reaches winter's snow in year 3,
  which draws through the weather's vertex buffers the restart makes again.
- **A hang**: netsim watches every run for one (`--dump-on-stall S`, 120 s by default, 0 off). Once no game's log
  has grown for S seconds, it dumps each game to `stall-p<k>.dmp` in the run directory, prints each one's main
  thread with its source lines and the locals of its top frames, stops the games and ends with a "netsim: stalled"
  line and exit code 3. The end of a run prints the logs' longest pause (under 20 s in the scripted run).
  `zig build stacks -- <dump>` prints every thread of a dump, `zig build stacks -- <pid>` those of a running game
  (attached noninvasively), and `zig build dump -- <pid>` writes a dump. The cdb of `.toolchain/cdb` reads them, with
  the symbols of `zig-out/bin/reguildx.pdb`: a dump read after a rebuild has none for the game.
- **A crash or an early end**: a game that ends on its own fails the run with exit code 4, its line naming the player,
  the pid, the game minute its log reached and the exit code, a crash's by its name, then its trace's last line:
  `netsim: player 0 (pid 26352) ended on its own at year 3 07:00 (game minute 3160) with exit code 0xC0000005: access
  violation`, or `netsim: player 1 (pid …) quit on its own at … (game minute 61 of 120)` for a clean exit before
  `--minutes`, or `… reached only game minute M of N by the timeout`. A `--drop` game's exit 0 at its minute, a game
  closed without `--minutes` and the games netsim stops at the end pass (`netsim: every game played to its end`).
  netreplay prints the replay's whole exit code too (`exit code 0xC0000005 (a crash)`). A game the machine ended,
  not the game's code, has a trace line `crash: environment: <cause>` (the World's guard's failed VirtualProtect, e.g.
  error 1455 at the system's commit limit with many games at once): the run fails with exit code 5 and the line
  `netsim: player 1 ended on an environment failure, not the game's: <cause>`, to be run again with fewer games.
- **A crash record** (include/crash.h, src/crash.c): every game, a player's too, catches an unhandled exception in any
  thread, a Zig panic (the three Zig objects' `panic`) and the C runtime's `abort()`, and writes
  `crash\<date>_<time>[_p<player>]\` in the reguildx folder of the install, whatever the working directory
  (zig-out/run in netsim; include/main.h main_OwnFile):
  - `reguildx.dmp`, a minidump (dbghelp's MiniDumpWriteDump, loaded at the start): every thread's stack and the
    memory its frames point to, and the exe's globals (the game's state) without the heap and without the DLLs' data,
    about 17 MB (33 MB after a stack overflow); a full dump is some 650 MB;
  - `crash.txt`: the exception, its address and module with the offset, a panic's message, the exe and its link
    time, the build's and the game data's hashes (once the game has computed them), the game minute, single player or
    the network game's player, then the trace's last 64 KB (include/netsum.h);
  - in a network game `netsum-p<k>.log` and `.detail`, the netsum ring's last minutes as in a desync record.

  The handler writes from a thread of its own (a stack overflow leaves the crashed thread a page) out of static
  buffers, shows a German box with the folder (not with MINIMIZED, so never in netsim, nor with NOCRASHBOX) and ends
  the process with the exception's code (a panic's and abort's 0xE0000001). The last 5 records are kept.
  `CRASHTEST=<n>` reads through a null pointer at the game's n-th game minute, `CRASHSTACK=<n>` overflows the stack
  there; netsim passes them as `--crash-test K=N` and `--crash-stack K=N`. Such a run fails with exit code 4 and
  names the record (`netsim: crash record <run dir>\crash\2026-12-28_22-58-10_p1: reguildx.dmp 16646 KB, exception:
  0xC0000005 access violation at 0x005AAC72, thread 33828`); a game that crashed without one, or a record without a
  crashed game, fails it too, and a run without a crash prints `netsim: no crash record`. `zig build stacks --
  <dump>` prints the exception, the crashed thread's stack as the exception left it with its source lines and its
  frames' locals, then every thread. It takes the symbols from the dump's folder first, then zig-out/bin: a player's
  record is read with the reguildx.pdb of its release, which `zig build dist` writes beside the zip and the release
  workflow attaches to the GitHub release as `reguildx-<tag>.pdb` (saved as reguildx.pdb in the record's folder);
  its crash.txt's link time tells the build.
- **The Derived caches** (include/cachecheck.h, src/cachecheck.c; CACHECHECK, which netsim passes): every game
  minute each machine recomputes its Derived caches (docs/world.md) from the World and compares them with the live
  ones: the object lists (`ai_BuildingObjects`, `ai_ObjectLinks`, `ai_CharObjects`) by the objects' `heldBy`,
  `f3gm_ObjectCount`, the carts' `cart.job` against the transport events, `ai_DefaultEffect` by the wind, the town
  floor's divide maps, and at 06:00 `ai_ObjPrices`; a walk's path (`ch_WalkPaths`) is checked for its cell, and a
  shared body's engine object in the town or a fight for the body's place and angles (ch.c `ch_ModelApart`), and the
  motion table's shapes of its clocks' animations and of the animation queued next against the engine's cache of
  them (ch.c `ch_ShapeApart`). The town's
  walk map is built into scratch beside each of its builds (ch.c `ch_SaveTownGround`), since the carts it stamps move
  on, and every minute it is still as built (after a load as the save had it, ch.c `ch_TakeTownGround`). The first
  difference ends the game through the crash record, its message (`cachecheck: <time>: <cache> ...`) in the trace and
  in crash.txt. Every 600 minutes the trace has the check's cost (`cachecheck: 600 minutes, 0.5 ms a minute`).
- **The World's guard** (include/worldguard.h, src/worldguard.c; WORLDGUARD=1, a debug build's default and
  netsim's and netreplay's, or 2; 0 off, a release build's default): the World's section is read-only in a game
  outside the simulation's write points. WORLDGUARD=1 traces a write from elsewhere (`worldguard:
  write to <global>[<index>]+<offset> ...`) and ends the game through the crash record, whose dump has the writer's
  stack; WORLDGUARD=2 traces each writing instruction once with its global and its 4 callers, by function and source
  line where the exe's pdb is beside it (else as `reguildx+0x<offset>`), lets the write through and runs on. A
  VirtualProtect of the section that fails ends the game through the crash record with the message `environment:
  worldguard: VirtualProtect failed with error <n> ...`, since the section left as it was would fault at the next
  legal write as a stray one. Every 600 minutes the trace has the guard's cost (`worldguard: 600 minutes, ... ms a
  minute in VirtualProtect`).
- **A sanitizer build** (`-Dsanitize`, e.g. `zig build netsim -Dsanitize -- ...` or `zig build run -Dsanitize`):
  the game's C with clang's UBSan and the stack protector; the default build has neither. A failed check does not
  stop the game: src/sanitize/ubsan.c writes each check site once to `ubsan-<pid>.log` in the game's working
  directory (zig-out/run in netsim): its file, line and column, what failed (the index and the array, the shift, the
  float and the type it did not fit), then the frames that reached it by name and source line, from
  zig-out/bin/reguildx.pdb. Not checked is what the C flags define or x86 does alike: signed overflow (`-fwrapv`),
  null (`-fno-delete-null-pointer-checks`), alignment (packed records), pointer overflow (LLVM fails some units with
  it next to the bounds check). A smashed stack ends the game with a crash record, whose stack (`zig build stacks`)
  names the function. The run plays as the default build: its netsum logs agree with a default run's. Some sites
  are the decompiled code's own forms, not wrong accesses: a loop's end as a field address of the element after an
  array (`&he_ApEvents[0x100].apIncome`).
- **Two checkouts at once**: netsim runs in a second checkout (a git worktree) while one runs in the first. Each
  run's game port is its own: the first free one from 7531 up (`--port N` names one); a host whose server finds the
  port taken meanwhile starts again on the next. Each checkout stages its own `zig-out/run`, so the logs and saves
  stay apart. A new worktree needs, before its first `zig build netsim`:
  - `.toolchain/game-dir`, copied from the first checkout (`.toolchain/` is not in git);
  - the first checkout's toolchain by its absolute path, e.g. `<first checkout>\.toolchain\zig\zig build netsim --
    ...`; its packages come from the global cache on the first build;
  - for runs alike to the first checkout's, its `zig-out/run/game.ini` copied in (staging keeps a game.ini there and
    rewrites only its GfxPath; a fresh one is the install's, with other options).

  Windows may ask once whether the worktree's reguildx.exe may use the network; netsim's games talk over the
  loopback and run without the answer. Before a worktree is removed, its junctions go as links only
  (`cmd /c rmdir zig-out\run\Data` and the others), never deleted recursively into the install.
- **Another PC**: a recording made on one PC and replayed on another CPU maker or Windows version checks the
  deterministic math across machines.
