# A Zig server: decisions

The plan for replacing server.dll with Zig, as decided on 2026-12-22. All six steps are done: the server is Zig
(src/zig/server/), linked into reguildx.exe; there is no server.dll, and the C server is deleted (its code is in the
history before step 5). Single player runs on the same session core, in process (below); the wall clock and the
offline path are deleted (the order's item 4).

## Starting point

What the C server was when the plan was made. Since B3 (f87fd10b6), server.dll keeps no game state. It:

- accepts the connections
- runs the lobby (src/lb.c)
- relays the host's save
- reads the save header's clock
- steps the game clock, with a SYNC barrier, speed ticks and the day end with its master role
- holds a message group until its end
- relays every message to every connection
- traces what it drops

About 900 lines of C do real work: src/server_main.c, src/lb.c, src/srv/cm.c, src/srv/udp.c and src/srv/srv_net.c.

The game loads the server by `LoadLibraryA` and calls `Init(NETHDR *)` (main.c ~4892-4916). The server runs as one
thread inside the host's process.

The estimate is about a week including verification. The bulk is matching the wire format and the clock's timing.

## Decisions

1. **Form: first (a), then (b).**
   - (a): a Zig server.dll behind the same `Init`/`Exit` exports, so the game is unchanged.
   - (b): then link the Zig server into the game and drop `LoadLibrary`, server.def and the stage's server folder.
     This also removes two problems: `FreeLibrary` unloading the code under the running server thread, and the
     server's process-wide crash filter (`err_Init`) replacing the game's.
   - Rejected for now: a separate server process (c).
2. **A/B during the switch.** A build option (`-Dserver=zig|c`) keeps the C server buildable for comparing netsim
   runs. The C server and its `REGUILD_TARGET_server` branches are deleted once the Zig server passes a series of
   clean runs.
3. **Fix the transport bugs while porting**, not 1:1 first:
   - One failing connection drops only that connection, not the whole server.
   - Refusal replies are sent clean; the C server sends an uninitialised `G17MSG` (server_main.c ~848, ~871).
   - The speed index of `CMSYS_SPEED` is clamped at both ends; today a negative value reads outside
     `cm_SpeedTicks`.

   The receive-length bug and the 5-minute wait on a closed peer in `srv_RecvPacket` are fixed in the C server
   already, as part of the server size check.
4. **The port comes from the game.** The server takes the port the game uses (`[Network] Port`, passed in
   `NETHDR.port`). It no longer reads its own `game.ini [Config] Port`, which can disagree today.
5. **One message size table.** The Zig size table also replaces the game's `cm_MessageSize` (cm.c), so the game and
   the server cannot disagree about a message's size. The two originals disagreed on one type: the server's copy gave
   `CMMSG_CHR_SET_POS` (0x32) 0x34 bytes, the game's 0x30. No machine sends that type and its handler reads 0x20
   bytes (cm_ExChrSetPos: the head and a `CMPOSMSG`), so the game's 0x30, which a sender would use, is the table's
   (step 5). Since step 6 the game's `cm_MessageSize`, `cm_SpeedTicks` and `cm_SpeedTick` are the Zig server's
   exports (src/zig/server/srv_c.zig), and the server takes a message only at its type's exact size.

Single player runs on the session core, as multiplayer does (decided 2026-12-22, replacing the earlier decision to
keep its loopback without a server). The session (src/zig/server/session.zig) is already apart from its sockets
(shell.zig); single player gets a second transport, in process: the game's sends go straight into the session and
its relays straight back, no sockets, no delay. Then single and multiplayer share one path: the ordering, the
lockstep clock, the day end, the speed, and the record and replay; the offline branches (no connection, the
loopback, cm_IsDayMaster's offline case) go. What the session has to take over from single player's clock: the
continuous speed, the clock switched off during scene loads, cutscenes and the day end, the pause and the advance to
the day end, and the start (the lobby's join, upload and net flags, in
process or shortened for one player, a saved game's load included).

The order, after seam C (below), all four items done:
1. Lockstep for play in multiplayer (done, below): the next minute once every game is done with the last and its
   wall time has passed; the window's input under the game's time base; everyone waits for the slowest machine.
   Then the inputs at fixed turns within a minute (done, below), so that every machine runs them at the same tick.
2. The fixed sim tick (done, below; steps 0 to 8): all simulation in a fixed number of ticks per minute, the
   same ticks on every machine; a frame runs the ticks that are due (0, 1 or several) and only draws and reads
   input. Some simulation ran once per frame (sv_RunFrame: he_RunQuickList, evt_StepAll, the walking), so a
   paced game's course depended on the PC's frame rate. First an analysis of what runs per frame and what of it
   touches shared state, then the switch.
3. The in-process transport: single player on the session core, with a pause (done, below).
4. The wall-clock path (the server's tick by wall time, NOLOCKSTEP / --no-lockstep) and the offline branches
   deleted (done, below: the in-process transport).

### The end state: everyone computes

Decided 2026-12-24, after a review of the state reached. Every machine runs the AI, the events, the parties and the
fights from shared state with the shared generators; only the player inputs (player commands) and the session's
messages travel. The original's split authority goes away:

- the AI's share of the characters by netId modulo the players (ai.c `ai_IsLocalMaster`, `ai_IsLocalJob`,
  `ai_CanAct`, `ai_IsLocalWorker`): one machine thinks for a character and sends what it decided;
- the events' active copies (`HE_OPT_ACTIVE`, he.h `he_IsActive`, some 79 sites) and the one-machine events
  (`HE_OPT_ONE_MACHINE`): one copy decides, the others take its posts;
- the owner-decides-and-sends patterns (a fight's weapon loss, the start dialog's bribe and escort rolls, the
  transport legs, an event's characters idling);
- rand() and util_Random as the deciding machine's local generator (netrec.c `nr_Begin`, which seeds it at the
  connection).

The rule until then: **no new mechanism where one machine decides and sends.** A subsystem a change touches moves to
everyone computes, as the fight did (step 6c below). Seam B's named machines (below) are the original's design that
this replaces, not a pattern for new code. The original is a deterministic relay: each machine decides its share
with its own draws and sends the results, which every machine applies in one order. The plan up to here leads there
and no further; the end state is a lockstep of inputs, where the session only orders the inputs and every machine's
state follows from the start and the inputs.

The phases after the order above, in this order (decided 2026-12-24):
1. **Hardening** (small items, first; the player command migrations wait until it is done):
   - A desync check in every game, not only netsim's: each game sends a per-minute state hash (netsum's total) as a
     CMSYS message, the server compares them and traces and shows a mismatch. Done:
     - Every game, single player too, hashes its state at each minute's message point (cm.c cm_ExTime, netsum.c
       netsum_Minute: the rows and the total as before, the log and the detail file only under NETSUM) and sends the
       total as `CMSYS_STATE_HASH` (args the minute's year, hour and min, the total's low and high word). The server
       takes it and relays none, as TURN_DONE (cm_QueueSend awaits no answer to it).
     - The session (session.zig `Hashes`) judges a minute once every connection in the game has sent its hash, the
       minutes in order; a game that left is not waited for, a hash it sent before it left still counts. A minute's
       hashes come before its sender's TURN_DONE of the minute's first turn, so in a network game a minute is judged
       before the next one starts; more than 8 minutes waiting (a game that sends none) gives the oldest up, traced
       "unchecked". The first minute the hashes differ is traced ("desync: year Y HH:MM the hashes differ: [slot]
       hash ...") and told every game (`CMSYS_DESYNC`, apart 1); the minutes after it that differ are counted, not
       told; the first that agrees again is traced with the count and told (apart 0).
     - A game shows the verdict as a line of the chat log (cm.c cm_DesyncArrived: "Desync detected at HH:MM (year
       Y): the games differ." / "The games agree again at HH:MM (year Y)."), which the quick chat strip shows for a
       moment and the chat console keeps, and writes it to its trace ("desync: shown: ") and its netsum log (a note).
       The game plays on: no stop, no resync (Open issues).
     - A replay (netreplay) compares the replaying game's sends with the recorded ones, so its state hashes are
       checked against the recording's minute by minute ("own send ... differs in content").
     - Cost: the hash of a minute, without the log, took 0.3 ms on average and 0.66 ms at most (the scripted run's
       2820 minutes, both games, measured around a pass of netsum_Minute without files): some 0.04% of a minute at
       the default speed (770 ms), so the full total is made always and only the log is optional.
     - netsim fails a run whose server traced a "desync:" line or whose game showed one (checkDesync).
       `--desync-test K=N` (the game's `DESYNCTEST=N`, netsum.h) sends player k's N-th minute's hash changed and
       fails unless the server found the hashes apart and every game showed it.
     Player-visible: in a network game, a chat line at the first minute the games differ and at the first they agree
     again; nothing else changes. Single player shows none (one game).
   - netsum covers the events (`he_Evts`, its pointer fields as ids) and the goods' prices, in the total; the fight
     table goes into the total. Done in part (the events and the fight stay out of the total, decision pending):
     - Table `mkt` (detail `m <i>`, in the total): per stock block (gm_StockBlocks_abu7, five) its demand index and
       factors, then its goods records in use: item, amount, rate, v00c, daily, demand, mean, offer, f2c, baseStock,
       stock, price, marketKind, the groups and their factors. The prices' cache in the goods prototypes
       (AIGOOD.price) is left out: gm_ItemPrice returns the same with or without it (f3gmt.c).
     - The history, in glob (in the total): hmt.c's persons and events in play and next, the pending election;
       hst.c's KOMMENTARE key list (first, last, next).
     - Table `evt` (detail `e <id>`, by the event's id: a one-machine event takes a record slot on one machine only,
       so the slots differ): every live record's id, kind, chr, netId, from, stage, opts, the three clocks, a hash of
       its message box text, words14 (`w14`), ids and the 40 tail words (`tail[k]` at AIJOB + 0xac + 4k; netsum-diff
       writes `e <id> kind=0x.. tail[3] +0xb8`). Local: the copy marks (opts 2 / 4, and the same bits of the message's
       flags byte that words14 copies), exSlot, the event bar slot, the gfx info, and the tail's pointers (the
       reaper's scene object, the message box's voice sample, the research event's loader record: 0 in the tail,
       whether set local; a post copies the sender's pointer to the others). A one-machine event
       (`HE_OPT_ONE_MACHINE`) is in loc whole and counted apart (`nevt1` in the summary line, `nevt` the shared ones);
       netsum-diff takes an entry whose fields are all local for a local difference.
     - The events are **not in the total**: the scripted run has them apart in 2832 of its 2868 minutes, with the
       copy marks local. The original's split authority: an active copy changes its record before its post or without
       one, and the post (cm_SendExSetHE) carries the clocks, the stage and the tail only. The first: a transport
       (0x0f, year 0 06:33) whose active copy sets end, clock60 and its leg's state (transportStarted, rounds, the
       cart's last position, the route slot) while the passive copies wait for the stage's post (he_c.c
       he_RunTransport: the passive copy returns at stage 0 and 1). Others: the construction (0x0d) sets `from` to the
       new building on its active copy only (he_b.c stage 3; the post does not carry `from`); the spy (0x18), the
       watch (0x43) and the country patrol (0x65) fill ids[] on the active copy; the pamphlet (0x35) walks its
       characters (tributeNext, tributeLeft) on the active copy; the ambush (0x48), blackmail (0x45), fire (0x4f) and
       council (0xa2) move their clocks there; the kill-player event (0x72) frees its passive copies at stage 2 while
       the active one runs on half an hour. In the total, every network game would show a desync in its first hour.
       netsum-diff reports the first minute the events differ ("the events (evt, not in the total) first differ at
       ..."); `--events` judges them as if they were in the total.
     - The fight stays out of the total: only the fight's members run its simulation (cmfight.c cm_Sim) and have
       the fighters' copies; the others have no rows, so no part of it is alike on every machine until phase 5 runs
       the fights everywhere.
     - Cost: the hash of a minute, without the files, 0.41 ms on average, 0.85 ms at most (0.3 / 0.66 before), of it
       the events and the markets 0.13 ms on average (the scripted run's first 1437 minutes, both games).
     Measured: the scripted run agrees (2868 minutes, the markets and the history alike throughout, every message
     relayed, no desync in the games, 93 + 49 lines as expected, no detector site, 2 min 18 s); the events differ as
     above. No paced run (the ticks a frame takes are unchanged).
     Open: whether the events go into the total before phase 4 (Open issues).
   - A fixed message order within a turn. Done:
     - The session relayed each connection's messages as they arrived, step by step, so which player's message came
       first within a turn was the network's timing (alike on every machine, not reproducible). Now (session.zig
       `relay`, `release`) a message a connection sends after its k-th TURN_DONE belongs to its turn batch k and is
       held (`Conn.held`) until every live connection has sent its (k+1)-th; then the batch goes on by slot, each
       connection's in its own order, in the step that sends the next turn and before it. A group keeps the batch of
       its outermost GROUP_BEGIN, also when the sender's TURN_DONE lies inside it. A closed connection's held
       messages go with their batch.
     - What the server reads of a relayed message is read at the release: SYNC (the barrier), END_ROUND (the ready
       gate), SPEED (the next minute's length), single player's own TIME and CLOCK. So the barrier's release, the
       ready gate and the speed follow the batches too, not the arrival.
     - Not held: TURN_DONE, which closes the batch, and the messages the server consumes (STATE_HASH, SOLO_CLOCK);
       and every message of batch 0, before the sender's first TURN_DONE (the loading, whose waits for an own message
       poll outside the turns and would wait for a turn that waits for them). The start's idle turns, the day end's
       and single player's in-process session (one connection) take the same path.
     - No latency: a game runs a turn's messages once it has the next turn, which the server sends only after every
       TURN_DONE, and the release comes right before it. A message sent while a game waits for the next turn (after
       its TURN_DONE: paced, an input in the round trip of the acknowledgement and the slowest machine's lag) goes
       with the turn after the next, one turn (some 110 ms) later than when it reached the server before the next
       turn did.
     - A connection's held messages are limited as its receive queue is (CM_RX_RECORDS); more close it.
     Player-visible: none but that rare extra turn of an input made while the game waits.
   - The hello carries a build hash and a game-data hash. Done:
     - src/zig/ver.zig (include/ver.h `ver_Get`): the build's hash is a Wyhash of the running exe's bytes (so another
       compiler or optimization mode of the same source counts as another build: it may compute its floats otherwise);
       the data's is the hash of the files every machine's simulation reads, each named, an absent one marked:
       `data\A_Geb.dat` and `A_Obj.dat` (the tables), ai_method_addon.ini and alchemy_data.ini next to the exe,
       `gamedata\ai\*.dfn` under the vfs root, and scripts.bin, groups.bin and scenes.bin with their overlays bin0 to
       bin5. Left out: textures, animations, objects (also the bodies' shapes, 28 MB), sounds and texts, and the city
       files, which the host's upload carries. Computed once per process (at the engine's start, whose hello answers
       itself): 1.8 ms the data, 4.5 ms the 16 MB exe, from the file cache.
     - G17HELLOMSG gains `build` and `data` (the hello's size 0x1c to 0x2c: an older build's hello has the wrong size
       and is closed unanswered). The server takes its host's own hashes at srv_Start (it runs in the host's process)
       and answers a hello whose hashes differ with `CM_HELLO_OTHER_VERSION`, then closes it (traced "closes: the
       connection of id N, its build ... / data ... are not the host's ..."). The joining game shows a message box
       ("The host runs another build of the game or other game data. This game cannot join.") instead of the lobby,
       and traces the hashes of each hello it sends. Single player checks none.
     Player-visible: a game of another build or other data cannot join; it says why.
   - TESTSETUP is a game flag. Done: the host's command line's TESTSETUP (read by the server, shell.zig `Options`, as
     main.c read it) goes to every machine as the game's flags in CMSYS_NET_PLAYER's arg 1 (`CM_GAME_TEST_SETUPS`);
     cm.c sets tp_SetupsOn from it, which World.testSetups reads; main.c reads it no more. Single player's session
     reads its own command line alike; a replay takes it from the recording. netsim gives it to the host only.
   - `evt_TickClock` counted from the game's start. Done: it is gone; a shared script's clock (evt.c `evt_Clock`, its
     waits and GetTime) is `tb_GameTicks`, the ticks inside the turns since the game's start or its save, which the
     save keeps (ls.c). Inside the turns every tick's step is a tick of it, so the waits are as long as before;
     outside them (the menus, the lobby) it stands, where no shared script runs. Scripts are not saved (they start
     again after a load), so a loaded game's GetTime goes on from the saved tick as the continued game's does.
   Measured (the four above together): the scripted run agrees (2851 minutes, every message relayed, no desync in
   the games, 93 + 49 lines as expected with TESTSETUP on the host's line only, no detector site, 2 min 22 s); with
   `--record` (2845 minutes) the replay of player 1 is faithful (64303 own sends equal, its log agrees). Single player
   (sp.txt, TIMESCALE=10) runs its lines, the fight and the day end, the next year's WAGE applied. No paced run: the
   ticks a frame takes are unchanged, only the server's order of a turn's messages.
   - The step-5b desync in building 53 traced. Done in part: the patrol was not its cause, and the logs of then
     cannot name the object (Open issues, below).
     - The 5b run's logs (kept in a scratch folder) show two episodes, each on the host alone, each a change to an
       object's field other than its count (the building's `objects` hash changed, objCount and objAmount did not).
       Year 2 11:20 in building 53: at 11:40 the difference moved with an object into building 8 (the foundry 41.0,
       player 0's) and ended at 11:47, when both games took an object out of it. 13:12 to 17:01 in building 18
       (type 0x48, a computer's): it ended when objects left on both. netsum-diff named the first only. The host
       makes both buildings' decisions: the master runs the computers' AI, and the foundry's hired master runs on its
       owner's machine.
     - Not the patrol: he_RunPatrolEvent steps only a cart with a route (`cart.route`). Only the route editor (rt.c
       rt_EditCartRoute, message 0x68) or a save gives one. The test players have no route command and the run
       starts new, so he_PatrolStep never ran. The 183 runs traced in 5b were the event's, each finding no cart. 5c's
       send of `patrolWait` stays right, but no run has exercised it.
     - The detail file holds a building's objects as one hash, so the object and its field cannot be named from it.
       Writes found in the code to a field of that hash on one machine: he_c.c he_RunObjectUpgrade (the sale event
       2, made on one machine: message flags 1 from ai.c's master upgrade and lc.c's upgrade window) sets the new
       object's flags13 0xa0 in place for a player owner. f3init.c init_SyncSceneObjects clears flags13 0xa0 of the
       objects of the room this machine shows: the upgrade effect is display state kept in a shared field. Neither
       fits 53: the scripted runs make no sale event. The transport writes the cart's job24, escort and flags13 0x40
       in place (he_c.c he_AllocTransport, he_RunTransport's -1), on every copy at the same message point.
     Measured: two scripted runs agree (2846 and 2869 minutes, every message relayed, no desync in the games, 93 + 49
     lines as expected, no detector site); the first recorded. Neither run made a sale event.
   - netsum's objects by objId. Done: table `obj` (detail `obj <objId>`, in the total), a row per object that the
     characters' inventories and the buildings' lists hold (the set the per-container hashes covered), in the order of
     the objIds (their records' slots need not be alike): objId, kind (AIOBJ.id), its place (inBld / inChr the
     building or character whose list holds it, parent the object holding it, next the next of its list, by ids), owner,
     holder, count, fill, flags13, a cart's bldId (cartBld), job24 (its event's id), escort, routeIdx and patrol fields
     (route and the selection's flags20 left out, as before), another object's kind data as 8 words (`data[k]`, the
     last padded). A building's and a character's row hold their list's first object (objFirst, invFirst), its count
     and amount, and the records the walk could not follow (objBroken, invBroken: outside ai_Objects or reached twice,
     where the old walk hashed on). The first objects and the links are the lists' structure and order, so the
     per-container hashes are gone: the total means the same, hashed once. netsum_diff names an object's field with
     its kind ("obj 1636 kind=121 flags13: 0xa0 / 0x0"); the detail file keeps an object's previous values by its slot,
     as the events'. Summary line: `obj=` after `bld=`, `nobj=` after `nbld=`.
     Cost (the scripted run, both games, a pass of netsum_Minute without files, measured with a timer since removed):
     0.60 ms per minute on average, 1.26 ms at most, of which the objects 0.21 ms (1256 objects at the end); some
     0.08% of a minute at the default speed. The detail file's previous values take 16 MB more (NETSUMDETAIL only).
   - The upgrade effect's mark out of the shared object. Done: he_c.c he_RunObjectUpgrade (the sale event 2, on one
     machine) set flags13 0xa0 (AI_OBJ_UPGRADE_MARK) of the new object when the building's owner is this machine's
     player; f3init.c init_SyncSceneObjects played "Effekte/upgrade2.esc" for a marked object of the room this machine
     shows and cleared the bits. The mark is now this machine's display state: f3init.c's table of marked objIds
     (init_MarkUpgrade, the event's; taken by init_SyncSceneObjects; 64 marks, a full table drops its oldest; cleared
     with the objects, f3gmt.c gm_ClearObjects). Readers and writers of flags13: carts 0x20 the repair bit (he_c.c's
     repair event, the patrol, lcdom.c's transport window) and 0x40 the transport (he_c.c), both by messages or on
     every copy, untouched; 0x80 / 0x20 of another object were only the mark (init_SyncSceneObjects's objects are no
     carts: it takes no class 0x1d). The save keeps the original's format: ls.c writes a marked object's flags13 with
     0xa0, and reading a save moves 0xa0 of an object other than a cart into the marks (old saves too, on every
     machine that loads it), so flags13 never holds it while the game runs. The sale event's shared part goes by
     messages (cm_SendExSellObject, the grave order of gv_OrderOpenSize, the STAMMTISCH message, the news, the
     building scene's sys message 4); what stays one machine's is the event itself (its clock, its building check, the
     sale's sender), phase 4's. The test player's p0.txt gives the foundry's master the upgrade order (WORKORDER 41.0
     8 1): in the run below he bought an object (kind 121, year 2 10:03) on the host, whose flags13 the old code would
     have set there alone.
     Player-visible: none (the effect plays as before, when the owner next shows the room).
     Measured: the scripted run agrees (2858 minutes, every message relayed, no desync in the games, 94 + 49 lines as
     expected, no detector site); its upgrade's object has flags13 0 on both machines.
2. **Foundations:**
   - Deterministic math for the simulation: sin, cos, atan2, pow and acos come from Windows' CRT math DLL, which can
     differ between CPUs and Windows versions (plain float arithmetic is SSE and the same everywhere). Done:
     - What the game called: of the C units, fabs, sqrt, fmod, floor, ceil and floorf (exact: every correct library
       gives the same bits), and the rounding sin, cos, atan2, acos, log10 and pow, and lrintf (the three FtoI helpers
       of d3_engine.h, d3_fl.h, d3_light.h, the original's fistp), whose result depends on the rounding mode. Of the
       Zig half, D3DX's rotationX and perspectiveFovLH (@sin, @cos, @tan of f32). The exe imported acos, atan2, pow and
       lrintf from `api-ms-win-crt-math` (ucrtbase.dll, which picks SSE2 or x87 code by the CPU at run time); sin,
       cos, tan, log10 and the exact ones came from zig's compiler_rt (musl's algorithms, static), because zig's mingw
       import library leaves out what compiler_rt has: the same everywhere already, but by the toolchain's choice.
     - The simulation's calls: log10 in the prices and fortunes (amr.c ai_WealthRating, ai_WealthRatingHalf,
       ai_DuelStart; grave.c gv_LeasePrice, gv_ProtectionPrice; poker.c ai_PokerStart; amr_b.c
       ai_ExecuteBuyIndulgence; townwin.c's donation and indulgence windows, whose sums are sent); acos in d3_vec.c
       d3_VecAngle and acos, sin, cos in d3_interface.c d3_YawTo, the characters' turns (ch.c, chwalk.c, cmfight.c,
       cm.c, lc.c); sin, cos in shot.c's wind (ai_InitWind, ai_UpdateWind, ai_GetDefaultEffectScale, from cm.c's
       handler) and cannon aim (ai_SolveCannonAim, aicannon.c), sv.c sv_SetupWeather (cm.c), he.c he_SpreadGfxInfos,
       tl/d3_mat.c d3_MatFromAngles (lc.c, sv.c); lrintf in tl/d3_fl.c's height lookups (map_Pick). Not traced
       whether it reaches the simulation: atan2 in d3_MatToAngles (the animations' poses, tl/d3_anim.c, d3_pose.c).
       Presentation: the particles (d3_par.c), explosions (d3_tools.c), water (d3_fl.c d3fl_UpdateWater), the
       loaders (d3_io_t.c, d3_io_fl.c), the sky, the sound's pan and wind (d3_snd.c), the frustum (d3_engine.c), the
       camera (sv.c sv_MouseCamera, sv_ScrollCamera), sprites (d3if_DrawSprite), the animations' blend weights
       (d3_anim.c, cos), the gamma ramp (d8_vesa.c, pow), D3DX.
       The rest of the sim's float work (ch.c, chwalk.c, cmfight.c, he_c.c, ...: distances) is sqrt and fmod, exact.
     - No x87 arithmetic: the 153 C units compiled to assembly (the build's flags, -O2) hold x87 loads and stores
       only (a function's float result comes back in st(0) on x86, which loads and stores exactly), spills of such a
       result, one fild of a 64-bit integer (d8_vesa.c) and a negated 1; no long double. The original's inline
       fistp (src/d3s.c) is not built (src/tl/d3s.c takes lrintf); cabinet.c and crimewin.c declare `_ftol` but
       never call it.
     - src/zig/dmath/ (module `dmath`): sin, cos, tan, sinf, cosf, tanf, atan, atan2, acos and log10, musl's code as
       zig 0.17.1 ports it (compiler_rt's sin, cos, tan and log10 with their kernels and argument reduction,
       std.math's atan, atan2 and acos), copied so that a toolchain update cannot change it: SSE arithmetic, integer
       bit work and @sqrt, no CPU dispatch, no FMA, no libcall but floor (exact) in the reduction of huge angles. And
       lrintf: to the nearest, a tie to the even, NaN or out of range minInt (x86's integer indefinite), by integer
       steps, whatever the rounding mode. dmath_c.zig exports them to C as dm_*.
     - The rule, enforced: every C unit of the game includes include/dmath.h first (build.zig's C flags,
       `-includedmath.h`), which maps sin, cos, tan, atan, atan2, acos, log10, sinf, cosf, tanf and lrintf to dm_*
       and makes the other rounding functions (asin, exp, log, pow, the float variants, rint and lrint ...) calls of
       an undeclared function, a compile error, until dmath has them. Presentation that wants the runtime's names it
       in parentheses, which a function-like macro does not expand: `(pow)(x, y)` (the gamma ramp, the only one).
       dmath.h stops a compilation without SSE2 float math or with fast-math; dmath.zig stops one for x86 without
       SSE2; the C flags add `-ffp-contract=off` (no fused multiply-add, whatever a target's FMA; zig's float mode is
       strict). D3DX takes dmath's sinf, cosf, tanf. The player commands' rule (src/zig/sim/cmd_rules.zig) forbids
       @sin, @cos, @tan, @exp, @exp2, @log, @log2, @log10 and std.math's rounding functions in cmd/ and lets it
       import `dmath`. The third-party decoders (pl_mpeg, dr_mp3) keep the runtime: presentation. The exe now imports
       of `api-ms-win-crt-math` pow only (and the CRT start's __setusermatherr).
     - The check on the linked exe (decided: option (a) of the gap below): tools/mathimports.zig reads reguildx.exe's
       import table at every `zig build` (a step of the install, so `stage`, `run` and `netsim` too) and fails, naming
       each import, on any import of `api-ms-win-crt-math-*` but pow and __setusermatherr, and on any math.h function
       (with its f / l forms and MSVC's _CI intrinsics) from ucrtbase.dll, msvcrt.dll or an msvcr*.dll. It catches
       every way to the DLL: a C unit's `(name)(`, a Zig unit's @sin or std.math call that the link resolves there, a
       library. Shown: an `(acos)(f)` put into tl/d8_vesa.c for the test failed the build with "acos from
       api-ms-win-crt-math-l1-1-0.dll" (`(acos)(0.5)` did not: clang folds it). Unit tests (`zig build test`,
       mathimports_test): the import table of a PE32 image built in the test, an image that is none, the rule.
     - The float rule, for every machine's same results: float and double arithmetic in SSE2 (target pentium4, no
       FMA), each operation rounded to its type; no -ffast-math, no FP contraction; a rounding function only from
       dmath; float to int by C's truncation (cvttss2si) or dm_lrintf, never by a rounding mode.
     - Against the runtime of this PC (ucrtbase.dll, 2 million arguments each, floats widened as the game passes
       them): sin, cos, tan on [-2 pi, 2 pi] differ in 3.1%, 2.7%, 3.6% of the arguments, sin on [-1000, 1000] in
       3.1%; atan2 on [-5000, 5000]^2 in 17.8%; acos on [-1, 1] in 7.6%; log10 of integers in [1, 1e8] in 0.02%;
       each by 1 ulp at most, and none of them changes the result rounded to float. lrintf: the same everywhere
       (half-integers included). Against compiler_rt, which the exe linked for sin, cos and log10: the same bits.
     - Tests (`zig build test`, dmath_test on the game's 32-bit target and dmath_host_test on the host, whose CPU has
       FMA, AVX2 and AVX-512): known values (sin(1e22), exact atan2 and acos points, log10 of the powers of ten),
       symmetry, the game's ranges (sin² + cos², acos's inverse, log10 against ln), lrintf's ties and limits, and the
       bits of eight results pinned, the same on both targets. cmd_rules' scan test has the new findings.
     Player-visible: none. sin, cos, log10 give the bits they gave; acos and atan2 differ from the runtime's by an
     ulp now and then, below what a float keeps.
     Measured: the scripted run agrees (2873 minutes, every message relayed, no desync in the games, 94 + 49 lines as
     expected, no detector site, 2 min 15 s). No paced run (the ticks a frame takes are unchanged). netsim runs both
     games on one PC, so it cannot show that two CPUs agree. What would: the test player's run recorded on one PC
     and replayed with netreplay on a PC of another CPU maker or Windows version (Tests), and the dmath tests' pinned
     bits run there.
   - Single player's start seeds in the message stream, and a single player record and replay test. Done:
     - The seed: init_SetupNewGame sends it through the session as `CMSYS_GAME_SEED` (cm_types.h; the session relays
       it as any sys message) and seeds rand() and the simulation's generator when it comes back (cm.c), where it
       seeded both from timeGetTime() before. The value is SEED='s or netrec_Clock()'s (the clock a replay gives
       alike). Nothing else of a single player start reads the clock: ai_RandomSeed is reseeded from netrec_Clock at
       each use, anm_Rng from the simulation's generator.
     - The recording (netrec.h, version 3) holds what a start takes outside the messages: the player's profile
       (init_PlayerProfileData), the city and the difficulty (netrec_SoloStart, from main_GameLoop), and a loaded
       game's save, its bytes (the file can change after the recording). A replay of a single player recording
       starts as DIRECTSTART or DIRECTLOAD did, with the recorded game flags, connects to the recording in place of
       its session (net.c net_ConnectSolo), and loads the recorded save from memory (ls.c ls_LoadGameMemory,
       vfs_MemOpen). netreplay names the recording's role "single player".
     - netsim `--solo`: one copy (DIRECTSTART, or DIRECTLOAD=NAME with `--load NAME`), with every check but the logs'
       comparison (one log); `--record` records it, `zig build netreplay -- netrec-p0.rec` replays it. The test
       player's single player QUICKSAVE counts as done (its save is written when ai_Quicksave returns), so
       tests/testplay/sp.txt is checked by netsim now.
     Player-visible: none (the seed comes back before the town is built, as it came from the clock before).
     Measured: sp.txt for 200 minutes recorded (`--solo --record`, 11 s) and replayed: faithful, the logs agree (239
     minutes). A game started without SEED= (its seed from the clock), recorded and replayed: faithful, the logs agree
     for 1048 minutes, through a day end. A loaded game's recording is not replayed exactly: two replays of it differ
     from it and from each other by one position step (1/64 unit) of one or two bodies from its second minute (Open
     issues, a loaded game's start).
   - An unpaced jitter mode for netsim, to replace most paced runs (Tests, below). Done: the test word
     `JITTER=<seed>` (include/netrec.h; netsim `--jitter K=SEED`, repeatable, refused with a paced run): an `UNPACED`
     game's frames inside the turns take 1 to `TB_FRAME_TICKS` ticks each, at most what the turn has left, by a
     xorshift pattern of the seed (apart from rand() and the shared generators, which no frame may move), where they
     took one (netrec.c nr_Sync). With a different seed on each player, or on one only, the machines' frames differ
     as at different frame rates, at unpaced speed. A record holds the ticks taken, so a replay needs no word.
     Instruments: every game counts its frames inside the turns by the ticks they took, the simulation steps run (the
     owed ones apart; tb.c tb_Run returns them, sv_SimTick says whether it stepped), the ticks without a step (paused,
     or a loading loop's pump, which steps nothing) and the frames of more than one tick inside a wait for an own
     message (cm.c cm_AwaitStep, `cm_Awaiting`); traced with the detector's counts ("netrec: frames by ticks taken"),
     printed by netsim per player. Evidence from the scripted run below (`--jitter 0=1 --jitter 1=2`), player 0:
     frames of 1 to 8 ticks 10526, 8642, 7304, 6103, 4955, 4035, 3576, 2227 (10192 of 0: the waits for the next
     turn), 165967 steps on both machines (the same ticks: the turns'), owed 0 (inside the turns a poll takes no
     tick, step 2 (h)), no tick without a step, 146 multi-tick frames inside an own message's wait (player 1: 102).
     Every one of those frames steps the objects per tick (d3_ObjectsByTick is netrec_SimTicks(), 1 inside the
     turns). A plain unpaced run shows frames of 0 and 1 tick only.
     It detects frame-rate dependence: with the animals stepped once per frame that took ticks instead of per tick
     (anm_Update moved from sv_SimTick into sv_RunFrame, a test's, removed), the scripted run of 60 minutes with
     `--jitter 1=2` differed at year 0 06:01 (pos's anmClock 64 / 17) and the in-game desync check reported it on both
     machines; the same build unpaced without jitter agreed in all 60 minutes (frames of 0 or 1 tick, so a step per
     frame is a step per tick). 7 s each.
     The detector: the jitter runs first showed one or two polls "without a frame" at sv_RunFrame's own poll
     (sv.c, `mask & 0x20000`), after a fight: a scene's frame (cm_DialogFrameFlags 0x716c6) ran a nested frame wait
     (cmscene.c cm_WaitEventFull / cm_WaitGroupScripts, 0x79706) before its own poll, whose poll took the frame's
     mark, so the outer frame's own poll counted as a loop's (multi-tick frames reach that poll more often: it runs
     once d3_Time passes cm_nStepNextNet). A frame's own poll is never a loop's: sv_RunFrame marks it
     (netrec_FramePoll) and the detector leaves it out, as it leaves out nr_Wait's polls.
     Measured: the scripted run with `--jitter 0=1 --jitter 1=2` agrees (2853 minutes, every message relayed, no
     desync in the games, 94 + 49 lines as expected, no detector site), 1 min 37 s (the plain unpaced run: 2 min 15 s,
     the dmath note above; a frame of several ticks costs one frame's overhead).
   - Saves keep the shared generators' state and the tick's position in the minute. Done:
     - ls.c's block after the tick ("RGXSTAT1", its length first: a later version appends, an older reader skips
       what it does not know; a save without it loads as before, the simulation's generator from seed 0): the
       simulation's generator (simrng_Get / simrng_Set, state, stream and draws), rand()'s state (rng_State, cheap:
       one word; each machine's own until the AI runs everywhere, so a network game's machines restore their own),
       the missions' generator ai_nSeedMission, the animals' generator and clocks (anm.c anm_GetState / SetState) and
       single player's place in its minute. Not in it: the presentation's generator; the shared scripts' generators
       (the scripts are not saved, they start again after a load); the fight's (a fight is never saved).
     - The place in the minute: single player's session tells each running turn the minute's clock units before it
       and per tick (`CMSYS_TURN_UNITS`, `CMSYS_TURN_SECONDS`); netrec_MinuteUnits counts the ticks taken of the last
       one, the save keeps it, the loaded game sends it with its `CMSYS_CLOCK` (`CMSYS_CLOCK_UNITS`) and the session's
       clock starts there (session.zig `Solo.resume_units`), so the loaded game no longer runs the saved minute's
       ticks again. A network game's place stays 0 (its server's turns carry no units): a network load runs the
       saved minute from its first tick, as before (Open issues).
     Player-visible: a loaded single player game goes on from the tick it was saved at (before: up to a game minute
     again); its draws go on as the saved game's would have.
     Measured, single player (SEED=5, sp.txt's QUICKSAVE at 10:00, saved 1 tick into the minute): the continued run
     and the loaded one (`--solo --load QUICKSAVE`) have the same clock and characters at 10:01 (time and chars
     sums equal) and the generator's draws restored (145 at the save, 145 at the load); the loaded game's tick is
     one ahead (14093 / 14092: one idle turn while its town syncs before the clock starts). What differs, and why:
     the original's save leaves out the markets' daily statistics and offers (mkt), the transports' travel30 and
     building 29's data[0..1] (bld), the scene objects' list order (objFirst, obj), and every walk restarts at a load
     (pos at 10:01, chars from 10:02); the animals and the shared scripts start again. Open issues.
   - A netsim test word for a network load. Done: `zig build netsim -- --load NAME` starts the host with
     HOSTLOAD=NAME (main.c main_SetupHostSaved, the host's half of the menu's main_JoinNetworkGame, out of it) and
     the clients with IP=, whose main_FindDirectGame now takes a saved game's record and joins it as the menu's
     search does (main_JoinSaved, out of main_SearchNetworkGame: GAME_NETSAVED, the save's name, the joined character
     from this machine's save). Every network copy of netsim gets SAVETAG=P<k>: its network saves are
     Gamedata\network\<name>-P<k>.SAV / .SRV (main_NetSavePath, every place that names one), so that the copies on
     one PC keep their own (each machine's .SAV holds its own player and its events' copies). A first network run
     whose test player saves (QUICKSAVE) writes them. init_JoinNetworkGame's seed 0 is overridden by the saved state.
     Player-visible: none (SAVETAG= and HOSTLOAD= are test words; without SAVETAG the names are the original's).
     Measured: the run works (lobby, the .SRV sent, both games loaded at the saved tick with the same generator
     draws), and shows that a network load desyncs: Open issues (a network load). The scripted run's QUICKSAVE (year
     2 15:40) loaded for 62 minutes: everything in the total agrees but the yaw of 7 bodies, 2 pi apart (the same
     angle, another representation). A quicksave of year 0 08:00 loaded: two townspeople (characters 31, 32, kind
     0) walk apart from 08:02 (about 1000 units a minute), the events' copies (kind 0x0f) differ from the load on.
3. **The AI on every machine.** Its loop runs on every machine already, at the same message point: the local gates
   go, each subsystem gets its shared generator, and the AI applies its decisions in place instead of sending them.
   Planned (below, "Phase 3: the AI on every machine"): its own errands are one machine's events, which it reads
   back, so it takes the minimum of phase 4 first (3a); the players' masters need the production settings as a
   player command (3f, from phase 7).
4. **Events without active copies.** The one-machine events and the decisions of he_RunQuickList and
   cmscene.c cm_UpdateParties run in the tick on every machine; the whole-record event posts
   (`he_SendFeastGuestGone`, `he_SendProtectionAnswer`: a later post can undo another's change) disappear.
5. **The simulation out of the cutscenes and interiors:** the parties and the fights run on every machine; the
   bodies' positions are kept on the simulation's side, whatever scenes a machine loaded.
6. **The simulation's state owned by Zig** (decided 2026-12-24, placed here as it needs the state complete: before
   phase 5 the positions live in the 3D engine's scene objects and the cutscenes run on copies). The records the
   C globals in main.c hold (the characters, objects, buildings, events, markets, the history, the generators, the
   clock and tick) move into one Zig state that hands the same symbols on to C, so the C keeps working unchanged.
   One defined block of state: the save, the netsum, a load and a comparison work on it whole, and snapshots
   (rollback, a resync after a desync) become possible. The C's direct access moves behind Zig piece by piece with
   phase 7.
7. **Player commands throughout**, ordered by hazard (the event answers given in dialogs first), each designed so
   that the tick, and the AI once it runs everywhere, can call its apply directly. The small settings migrations
   (such as feast_menu) are paused until the hardening is done.

### Phase 3: the AI on every machine (plan)

Planned 2026-12-24, from an analysis of the code (nothing run). The AI's loop runs on every machine at the minute's
message point already; what keeps it on one machine per character is the gates, rand(), the sends, the events the
AI makes for itself and a few reads of local state. All five have to move together for a part of the AI, so the
plan moves the AI part by part, each part completely.

In plain words: today each machine thinks for its share of the computer characters with its own dice and tells the
others what it decided. After phase 3 every machine thinks for every computer character with the same shared dice and
writes the result straight into its own copy of the town; nothing about the computers' decisions travels any more,
except the jobs and errands a decision starts (the events), which the old deciding machine still posts until phase 4.
The order: first the tools and the evidence, then the computers' own errands visible on every machine, then the
round's investments, then the computers' choice of what to do, then what they do (group by group), then the masters
who run the businesses, last the players' own masters (which needs the players' production settings to travel).
Each step leaves the game working and the machines in agreement, and each is checked by the default test plus a
single player record and replay. Expected for the players: the computers behave as before, with other dice rolls;
their decisions take effect a turn earlier (some 110 ms); a player who leaves no longer freezes his share of the
computers.

#### The map

The per minute order (cm.c cm_ExTime, every machine, the server's order): the state hash (before the AI), the test
player, the wind, he_RunEvents (every copy, the passive ones return early), the rating, ai_UpdateNeeds
(ai_GrowNeeds for all 768: needs and `sel`, in place on every machine, shared already), then
- ai_RunMasterEvaluation for every character (ai.c, from 6:30, no upper hour): gate ai_IsLocalJob and the local
  flags1b4 `AI_WORK_ORDER_ACTIVE`; writes `budget` in place; dispatches by building kind to the production
  (ai_EvaluateProduction, ...Flags, ...Category2, ...Graveyard, ...Gypsies), the guard, thieves, robbers, bank and
  long-distance masters, which fan out to ai_UpdateProduction, ai_UpdateStaff, ai_BuySlots, ai_BuyCapacity,
  ai_BuyUpgrade, ai_SendJobOrders, ai_MeisterCollectTrans, ai_MeisterTrade, ai_MeisterBewaffnen, ai_CalcAngriff;
- ai_UpdateCharacters: 12.8 characters a minute from the shared cursor ai_UpdateInfo, 6 to 22 o'clock; each
  ai_UnloadCarts (gate ai_IsLocalJob) and the v024 decay (shared since seam B); ai_MasterUpdate from 7 to 21 o'clock
  (computers every visit, the others every other hour), gate ai_IsLocalMaster: the foreman hire (cm_SendHire),
  ai_FindPartner (sends), ai_FillNearRing, ai_ChooseAction (amr.c: every action's eval and decide, with
  ai_ChooseSubAction's recursion; writes prev, act, arg1, arg2 in place) and ai_ExecuteAction (amr_b.c: the exec
  callbacks of amr_b.c, aip.c, am.c, am_grave.c, am_law.c, amt_ai.c, aicannon.c; then the need block, sent);
- lc_UpdateGoodsReserves (32 characters a minute), sv_MarkMasterCarts (reads the local flags1b4).

Per round (main.c): main_RundenBeginn (gate ai_CanAct, `GAME_SOLO` every character), main_EndRound's renovations
(gate ai_IsLocalMaster or a foreman's ai_IsLocalWorker, util_Random(0x5a), a group of payment and event 0x1c), the
buildings' `budget` from the goods value after this machine's renovations, `AICHAR.budget` copied under ai_IsLocalJob;
main_BeginPlayerRound's master tasks (`CM_NET_MASTER`: main_SettleRound, gm_DailyCharacters, the wages,
amt_CheckOffices, he_DailyEventChecks, gv_CheckRankUps, ai_RollCharFlags, he_SpawnFounders, hmt_FillCouncils), which
compute on one machine and send. The elections decide on the council cutscene's host (cmscene.c amt_ElectOffices,
amt_UpdateOffices). No AI step runs per tick or per frame (the fight's orders do, phase 5).

The gates (file:function): ai.c ai_IsLocalMaster (ai_MasterUpdate; main.c's renovations), ai_IsLocalJob
(ai_RunMasterEvaluation, ai_UnloadCarts; main.c's budget copy; a human owner's masters run on the human's machine),
ai_IsLocalWorker (main.c's renovations; he_person.c he_IsAtWork and he_IsSimCandidate: the accident and disease
simulations; it has no human case, so a human's workers fall to the owner's netId share), ai_CanAct (main.c
main_RundenBeginn and the single player cart visibility; he_person.c he_FindGuestInn, he_IsSimCandidate; lcdom.c's
used-up good); he_grave.c he_GraveyardRunsHere; `CM_NET_MASTER` for the round's tasks; the event copies
(cm_MakeLongMessageEvent's flag 1 and 2, he_IsActive).

The sends: 266 send sites in the AI files (ai.c 124, amr_b.c 83, aip.c 21, am.c 21, amr.c 9, am_grave.c 6, amt_ai.c
2), some 450 with the groups' and field blocks' pieces; amt.c's 59 belong to the elections and the round (master and
cutscene code), cmorders.c's 47 to the fight (done in 6c). By what the handler changes:
- (a) plain state, every machine can apply it in place from the same decision, about 60% of the sites: money and
  goods (0x0f MoveGoods, 0x10 unchecked, 0x11 SellObject, 0x14 RemoveGoods, 0x5a MoneyDelta, 0x40 GoodsDelta),
  fields (0x16 / 0x17 field blocks, 0x18 the need block, 0x19 SetField, 0x1a FloatDelta), 0x1b Relations, 0x39
  SetHome, 0x48 SetJob, 0x24 ProofExecuted, 0x23 RetireCrime, 0x66 EffectLoad, 0x53 the dark corner's purchase, 0x38
  Ownership (once gm_AssignBuilding's own-player branch, ai_ProdSetting, is the same everywhere), 0x44 Application.
- (b) a reply, a handshake, presentation or an issuer's follow-up: he_ShowNews and he_MessageBoxQuickjump (to
  he_Notice; a Quickjump notice does not exist yet); 0x54 TableRequest (its `cm_IsIssuer` follow-up
  he_StammtischCommand); 0x45 OfficeRecord with its cm_AwaitSlot waits (amt_ApplyOfficeMessage, as
  amt_FillTownOffice's inPlace path does); 0x3d Hire and 0x0b CreateCharacter (the handler draws the seed from simrng
  and reseeds rand(); the created record is the slot's value); 0x22 Crime (gv_Accuse: the sender draws the escape
  with rand() and takes ai_NextCrimeId); 0x2c SetPlant (rebuilds the plant models); sv_SendToGroup / sv_MoveToGroup
  (the room move by 0x30 / 0x2f, ch->job set in place, the old job's event freed).
- (c) events, parties, fights: every cm_SendLongMessage (the AI's job orders and errands, flag 1 or 2), 0x1d SetHE
  (-1, an event dropped), the grave orders 0x60 to 0x62, 0x67 Shots, the council cutscene's elections, cmorders.c.

The AI's events are the crux. Its own work orders (ai_SendJobOrders' harvest, herbs, animals, production, deposits,
mining; repairs, transports and their watch HE_AI_WATCH_TRANSPORT, grave care, training, renovation, upgrades, the
storage slots) are flag 1 events with a computer as target: cm_MakeLongMessageEvent makes them on the issuing machine
only. The AI reads them back (he_FindEvent / he_NextEvent: ai.c 58 sites, amr_b.c 18, aip.c 7, am_grave.c 4, am.c 2;
ai_WorkLoad counts the open watch jobs), in the choice too (ai_DecideTrainSkill looks for its HE_TALENT_SPIELER). So
no part of the AI that reads its own orders can run on another machine before those events exist there.

The draws: some 320 draw sites in the AI files (ai.c 51, aip.c 56, am.c 9, am_grave.c 10, am_law.c 12, amr.c 43,
amr_b.c 87, amt.c 15, amt_ai.c 20, aicannon.c 2, ahm*.c 13) and some 120 in the helpers they call (f3gm.c, f3gmt.c,
gs.c, ordgrid.c, rdpoint.c, usegood.c, io_text.c's random text groups), all on rand(). Helpers shared with other
callers: the walks of amt_ai.c (ai_PickActionBuilding, ai_FindPartnersRandomWalk, ai_FindCandidates: the events,
rmsg.c, the player's windows), ai_UseGood, ai_EvalFest, ai_RollStudyOffers, the amt_Execute*Message (townwin.c),
gv_Accuse, gm_GetCreditOffers, ord_RandomObjectId, gm_Shuffled. What else draws on rand() during play: the handlers
that seed it first (shared), the events (rand() but four simrng sites in he_c.c: local or shared by the copy rule),
rmsg.c's random messages (local), the player's windows (local), the scenes' few draws, and 85 sites of 3D
presentation still on rand() (d3_tools.c, d3_fl.c, d3_par.c, d3_light.c, d3_engine.c), which move each machine's
rand() by its frames. rand() therefore cannot become the AI's shared generator before phases 4 and 5; the AI needs
its own.

Local reads that would make every machine's AI differ:
- the human's kind: `AICHAR_PLAYER` on its own machine, `AICHAR_NETPLAYER` elsewhere; in ai.c ai_DrawSettingGood's
  callers (668, 877, 1153, 2669, 2916) and ai_SettingFactor (5210), right today only because ai_IsLocalJob runs a
  human's masters on his machine;
- ai_PlayerId as the reference of a computer's choice: am_grave.c ai_DecideGraveyardOwner2 (ai_PickActionBuilding
  from the local player);
- the production settings (lcmap.c ai_Settings, ai_ProdSetting): the goods weights of a building, made on demand
  with a seed from rand(), changed by the owner's window, never sent, saved per machine; the masters read them
  (ai_DrawSettingGood) for every building, computers' too;
- the room of a body: some 25 tests `ai_Chars[x].scene && ai_Chars[x].scene->group == bld->id` in ai.c count idle
  workers and pick them (ai_CalcMeisterWache, ai_StartBuildingWork, ai_EndWorkerPose ...); the rooms move by message
  since step 5c, but no netsum line shows that they agree; ai.c 1283's forest planting returns without the interior's
  map; amt_ai.c ai_PickBuildSite and aicannon.c ai_AimCannon read the default scene's objects (loaded everywhere);
- the netsum's local fields, written in place by the machine that runs the character: prev, act, arg1, arg2 (the
  choice), job (sv_MoveToGroup), flags1b4 (also other characters' bits, ai.c 4706-4878), budget, prodAll, target,
  flags1c8's AI_CHF_STAFF_CHECKED, AI_CHF_MASTER_DONE and 0x10, the buildings' budget, the round's statistics
  (renovationSpent, upgradeSpent); `sel` is labelled local but ai_GrowNeeds writes it on every machine;
- caches: ai_TradeMsgCount (ai_WorkLoad multiplies this machine's trade sends by the players), ai_Actions[].w3
  (changed by two decisions), amt_Flip (first value from rand(), not saved);
- generators seeded by a clock: ahm.c ahm_ShufflePlayers (from main_EndRound's ahm_FillSteps, `srand` from each
  machine's netrec_Clock), rmsg.c's ai_RandomSeed (the local player's random messages only).

#### The tools (step 3.0, before 3a)

- **The home machine.** `ai_HomeSlot(c)`: the machine the old gates name for a character (its netId share; for a
  worker or a job its owner's, a human owner his own), remapped to a live machine when that one left (below). The
  gates become `ai_IsHome(c)` and keep only what still is one machine's: the class (c) sends and, until a part is
  moved, the part itself. `ai_HomePlayer(c)`: the human player of the home machine, for the reads the original made
  of its local player (ai_PlayerId, `kind == AICHAR_PLAYER`): a shared part reads what the deciding machine read, so
  single player and the home machine's view keep the original's choice.
- **The shared region.** `ai_SharedBegin(stream)` / `ai_SharedEnd`: rand() draws from the stream (rng_ScopeBegin, so
  every util_Random* in the callees takes it), and a send is applied in place: cm_QueueSend hands the message to
  `cm_ApplyHere`, which runs its handler as another machine's message (s = 0) at once, with the long message's texts
  where cm_ExecCommands puts them and the stream suspended (rand() the thread's own, as on arrival: the handlers
  that seed rand() first, hire, creation, raise dead, crime, then draw the seeded numbers as on arrival; rng.c's
  srand writes the thread's state, not a scope's). A group in the region is checked whole (cm_CheckGroup's checks
  against the state, nothing else runs between) and applied or refused whole. The global query cursors (gm_Query,
  gm_BuildQuery, he_FindEvent) are saved around an in-place handler: cm_ExSellObjekt walks gm_Query inside the AI's
  own gm_Query loops. A class (c) send in a region is not applied: `cm_SendFromHome(c, ...)` sends it from the home
  machine only; a plain cm_SendLongMessage, SetHE or grave order in a region is refused and traced ("ai: class c send
  in a shared region"), a detector site that netsim fails on.
- **The streams.** Three scope generators of rand()'s kind (the Microsoft LCG, 15 bits: util_Random(n) keeps its
  modulo and its cap at 32767 for n above it, so every distribution is the original's): the round's, the character
  pass's and the master evaluation's. Seeded from simrng's state at their first use (read, not drawn, as anm.c),
  saved in RGXSTAT1 (appended; an older save seeds them anew), in netsum's glob row.
- **The fixes the analysis found:** the nine AIMSG records sent without a memset (amr_b.c ai_ExecuteTrainSkill,
  ai_ExecuteTrainJobSkill, ai_ExecuteSpy, ai_ExecuteApprenticeship, ai_ExecuteStudy; amt_ai.c ai_ExecBuildBuilding;
  aip.c aip_ExecPamphlet, aip_ExecDrohen, aip_ExecAnschwaerzen): today one machine's stack bytes travel, computed on
  every machine each would differ; ahm.c ahm_ShufflePlayers' seed from the machine's clock to simrng.
- **Instruments:** netsum's character row gets its room (the body's group and script group) and job (`job`, local
  until 3f), so the first run shows whether the rooms agree; netsim prints per player the AI's sends by message type
  and its executed actions by id (traced counters), so that a step shows its kinds at 0 and the run shows which
  actions it exercised at all.
- A Quickjump notice (he.c, as he_Notice: the box with its jump on the target's machine only, an event id counted
  everywhere).

Player-visible: none but the alchemist's walk numbers (another seed). Test: the default check (the AI's send counts
as before), the single player record and replay.

Done (2026-12-24). Every tool is there and tested; no part of the AI runs in a region yet, and the gates are as they
were (a part's gate goes in the step that moves it). include/aishared.h has the whole of it:
- **The home** (src/aishared.c): `ai_HomeSlot(c)`, `ai_IsHome(c)`, `ai_HomePlayer(c)`. A worker, foreman, or a
  master with a job, in an owned building runs for the owner; a human is at his player index, everyone else at the
  netId share. The remap (src/zig/aishared.zig `liveSlot`, `ai_LiveSlot`): a departed index falls to the first one
  still playing. The human's index comes from the table `ai_HomeChars` (each player index's human, by netId), which
  cm.c's named character creation fills by its message's sender on every machine, and which RGXSTAT1 keeps. A save
  without it takes the netId share instead, alike on every machine. The departed indexes are `ai_HomesLeft`, from
  CMSYS_PLAYER_LEFT's sender.
  The code differed from the plan here: a relayed message's sender was the session's connection slot, not the
  player index the gates share by (CMSYS_NET_PLAYER's, which closes the gaps of the lobby's leavers). So the session
  now relays a game's messages with the player index as their sender (session.zig `Conn.index`; test "the player
  indexes close the gap ...").
  The old gates stay: they are not one rule. ai_IsLocalMaster goes by the character's own netId, ai_IsLocalWorker
  by the owner's share even for a human owner, and ai_CanAct by the human's own kind. Making them `ai_IsHome` now
  would move work between machines.
- **The region** (aishared.c `ai_SharedBegin(part)` / `ai_SharedEnd`, cm.c `cm_SendShared`):
  - The draws: rng.c `rng_StreamBegin`. rand() takes 15 bits, util_Random(n) PCG's below-n, util_RandomF [0, 1),
    all from the part's stream. srand still seeds the thread's own generator; a scope begun inside it (the animals,
    the scripts) takes rand() over.
  - A send's class comes from aishared.zig `sendClass`, a switch over every message type.
  - Applied in place (`cm_RunHere`): the handler runs with s 0, sender CM_SENDER_SERVER and idx unsequenced. Its
    long message goes into cm_LongMessage_arr, the queries' cursors are kept (gm_SaveQueries), and the region is
    suspended (the thread's rand(); the handler's own sends go on the wire, as on arrival).
  - The slots: each send takes a sequence number with its final state at once (`cm_TakeSlot`), so cm_GetSlotState,
    the group's state and cm_AwaitSent read it as an echo's. A slot's value (cm_GetSlotValue: a creation's, a
    hire's) is not set by a handler run with s 0; the step that moves a creation or hire into a region (3c) gives
    it.
  - A group is held (64 messages at most) and checked whole at its end. A class c send, a session message, a group
    left open at the region's end and a wait for an answer are refused and traced "ai: shared region: ...". netsim
    fails a run on such a line (reportAi).
  - `cm_HomeBegin(c)` / `cm_HomeEnd` and `cm_SendFromHome(c, msg)`: the sends between them go from c's home only.
    Elsewhere their slots are done at once, and a region does not take them.
- **The streams** (simrng.zig `AiStreams`, simrng.h `simrng_Ai*`, decision 2 (b)): three PCG32 streams (sequence
  "RGXA" + the part). Each is seeded at its first `ai_SharedBegin` from the simulation generator's state, read and
  not drawn, and unseeded by simrng_Seed. They are appended to RGXSTAT1 with the homes; a block of the first version
  loads with the streams unseeded and the homes unknown. netsum's glob row has them in the total (`aiRng.<part>`,
  `aiDraws.<part>`; 0 while unseeded).
- **The fixes:**
  - The nine AIMSG records are cleared before they are filled.
  - ahm_ShufflePlayers' seed is `simrng_State()`, read and not drawn. It is called from main_EndRound's ahm_FillSteps
    and also once at the start (ahm_LoadPrototypes).
  - Found on the way: cm_SendLongMessage fell off its end, and the callers that keep its slot (lc.c, he_b.c,
    cabinet.c, grave.c) got whatever eax held. It returns cm_QueueSend's slot now.
- **Instruments:**
  - netsum's character row: `~room` and `~scriptRoom` (the body's group and script group), local. `~job` was there
    already.
  - The counts:
    - The parts: `ai_PartBegin` is set around ai_RunMasterEvaluation's loop and ai_UpdateCharacters (cm_ExTime),
      main_RundenBeginn's loop and main_EndRound's renovations.
    - What is counted: the sends in cm_QueueSend, those applied in place, and the actions in ai_ExecuteAction.
    - Traced once a game hour and at the day end (netrec.c), printed by netsim per player.
- **The Quickjump notice:** he.c `he_NoticeQuickjump`, built by he_QuickjumpMessage as he_MessageBoxQuickjump is.
  Nothing calls it yet (3c's news).

Tests: simrng.zig (a stream seeded at its first use without a draw, the streams apart, rand's 15 bits),
simrng_c.zig (the C layer saved and set again, a seed unseeds; simrng.h's AI_PARTS), aishared.zig (the remap, the
classes), aishared_c.zig (aishared.h's numbers), session.zig (the indexes), netsim.zig (the trace's counts and
detector lines).

Runs:
- The default check: the logs agree for 2868 minutes, no desync, the server relayed every message, scripts 94/94 and
  49/49, no detector line.
- The rooms: compared across the two detail files minute by minute, `room` and `scriptRoom` agree for every
  character in all 2868 minutes, so 3e's prerequisite holds in this run. `job` differs, as expected: the event a
  worker works in is one machine's.
- The AI's sends over the run, player 0 / player 1:
  - the masters' 0x14 RemoveGoods: 63393 / 6948;
  - the masters' 0x17 FieldValues: 116467 / 26523;
  - the character pass' 0x18 need blocks: 612 / 618;
  - 0x1c long messages: 963 and 172 / 115 and 198.
  They are most of a minute's traffic.
- The actions exercised: 24 ids (0x04, 0x05, 0x08, 0x0a to 0x0e, 0x11, 0x13, 0x17 to 0x1e, 0x24, 0x25, 0x27 to 0x2d,
  0x35, 0x3e, 0x45).
- `--solo --record` (sp.txt, 1500 minutes, through a day end) and its replay: the logs agree (1509 minutes).
  `--solo --load QUICKSAVE` loads the new block.
- A local experiment, not kept: main_RundenBeginn's loop in a region (single player, where it runs for every
  character). Its 147 money deltas were applied in place, there was no detector line, and the replay agreed.

#### The steps

Each step: the part runs in a shared region on every machine (its draws on its stream, its class (a) and (b) sends in
place, its class (c) sends from the home machine), its local fields go into netsum's total, its gate goes. The default
check, `--solo --record` and its replay, and the part's counters (its sends at 0, its actions exercised; a part the
scripted run does not reach gets a test player line first). No paced run: no step changes how ticks map to frames.
One 3-player run after 3d and after 3e, for the shares (netId modulo 3).

- **3a: the AI's errands on every machine** (from phase 4, as its minimum). A flag 1 event whose target is a
  computer is made on every machine: the issuer's copy active, the others passive, as flag 2's (cm.c
  cm_MakeLongMessageEvent); its end goes from the active copy (cm_SendExSetHE -1 or the kind's post), so its lifetime
  is the same everywhere. Per kind the worker checks what a passive copy's run does (the `opts & 4` branches) and that
  it ends with the active one; netsum's evt table shows each kind's records alike (in the total per kind once they
  are). Player-visible: none. Without it the parts that read their own orders (3c's choice included) cannot move.

  Done (2026-12-24). include/he_errand.h has the whole of it, src/he_errand.c the code:
  - **The kinds** (`he_IsErrandKind`): the job orders (harvest 0x28, herbs 0x14, animals 0x15, production 0x04,
    mining 0x03, deposits 0x08 / 0x09, the master's production 0x8c), the cart repair 0x10, the trade watch 0x0b,
    grave care 0x8d, the graveyard's training 0x8f, the training 0x16 and 0x60, the renovation 0x1c, the upgrades
    0x1e and 0x02, the storage slots 0x12 / 0x13, the hire 0x06. cm_MakeLongMessageEvent turns flag 1 into 2 for
    them when the target is no human: every machine makes the event, the sender's copy active, the others passive.
    Single player keeps flag 1. Not in the list: the crime masters' events (0x3f, 0x40, 0x49, 0x61, 0x64) and the
    actions' events (0x19, 0x1a, 0x2f, 0x69, 0x89, 0x8a), which 3d and 3e take with their parts; a human's own
    errands stay his machine's.
  - **The active copy** runs as the one machine's event did (alloc, run, draws, sends). Its first post goes after
    its alloc handler; after the minute's steps (cm_ExTime, after the hash) `he_PostErrands` posts every active
    copy whose clocks, stage or tail changed since its last post. A turn's messages are relayed before the next
    turn, the next minute's first included, so the posts of a minute reach every machine before the next hash.
  - **A passive copy** runs neither handler (the alloc's room moves go by sv_SendToGroup, as a one-machine event's
    did, he.c he_MoveToGroup). What an alloc sets from the message alone outside a post's words is set on every
    copy: the renovation's `from` (its building, he_AllocRepair; he_FindEvent's key 3 searches it). No errand
    handler tests `opts & 4`, so no kind has a passive branch to check.
  - **The end.** Where the active copy's code frees the record (he_FreeEvent), the record stays, its end is posted
    (`HE_STAGE_ENDED`, due now) and the active copy runs no more. Every copy is freed at its first run after the post
    (he_RunEvents), the same run on every machine. An end that this machine's code did not post (sv_MoveToGroup's
    `he_SendDueNow(-1)` when a job's last worker left) runs the active copy's handler once more with that stage, as
    the one machine's event did, then frees it. A new game or a load frees every record at once.
  - **A leave** (CMSYS_PLAYER_LEFT): the errands of the leaver's player index end on every machine at once. Their
    members' `job` was the leaver's machine's only, and until 3e no machine runs the leaver's masters: the
    businesses were frozen before, and they still are.
  - **ai_WorkLoad** counts the open trade watches this machine made, as the original's machine saw only its own
    (`HE_OPT_PASSIVE` skipped). 3e counts every machine's, with the trade orders.
  - **netsum:** the errands have a table of their own, `errand` ("er" in the detail file), in the total. Their
    group (ids, the rank counts w14[0] and w14[1]) is local: the job orders (ai.c) and the errand's own handlers
    write it on the active copy's machine. `evt` keeps the other events, out of the total. netsum-diff names an
    errand's kind and its words' places as an event's.

  Runs: the default check (2900 minutes): the logs agree with the errands in the total, no desync, the server
  relayed every message, scripts 94/94 and 49/49, no detector line. Compared across the two detail files minute by
  minute before the errand table split them off: every errand record exists on both machines in the same minutes
  (none ends early), and its clocks, stage, tail, `from` and words agree; only the members and rank counts differ,
  in the group kinds (0x03, 0x04, 0x08, 0x09, 0x14, 0x16, 0x28, 0x8c). Exercised: 0x03, 0x04, 0x06, 0x08, 0x09,
  0x0b, 0x10, 0x12, 0x13, 0x14, 0x16, 0x1e, 0x28, 0x60, 0x8c; not reached in the run: 0x02, 0x15, 0x1c, 0x8d, 0x8f
  (no hunter or graveyard business among the computers, no renovation in two years); their handlers write nothing
  outside a post's words but the renovation's `from` (above). A temporary trace (not kept) found no code that freed,
  posted or moved a worker into or out of a passive copy. The single player record and replay agree.

  Player-visible: the computers' errands show on every machine as they do in single player (their icons over the
  buildings, the renovation's progress in a building's panel; before, only the issuer's machine showed them). An
  ended errand's record stays until the next game minute's event run (the original freed it at once on its
  machine; its workers leave at the same moment as before): a master who would give the same order again in that
  minute gives it a minute later.
- **3b: the round's AI** (main.c main_EndRound): the renovations on the round's stream, their group (payment and
  event) from the home machine; the buildings' `budget` and `AICHAR.budget` the same everywhere, in the total.
  main_RundenBeginn for every character on every machine, its field and money sends in place, its `GAME_SOLO` rule
  gone (Open issues). Player-visible: none.

  Done (2026-12-24):
  - **main_RundenBeginn** runs its loop in `ai_SharedBegin(AI_PART_ROUND)` on every machine for every character of
    the kinds 1 to 8 (the history's characters too, as the original's offline game and single player did); its gate
    (`GAME_SOLO()`, else ai_CanAct without `AICHAR_NETPLAYER`) is gone, and the title bonus takes both human kinds.
    Its sends, 0x19 SetField (the poisons' flags) and 0x5a MoneyDelta (the AP), are applied in place. It runs at the
    day end's message (cm.c's `CMSYS_DAY_END` handler, main.c `main_DayEndArrived`), the same point of the message
    stream on every machine, single player's session included. The round loop called it when its frames left the
    day, which the turns do not keep alike (a dialog, a scene, a frame's ticks), and the AP are clamped (0 ..
    AI_ACTION_POINTS_MAX), so a message between two machines' calls would part them. The loop still calls it for a
    day that ended without the message (single player's advance, `gm_AllowAll`); a loaded game's first day end
    begins no round, as before (GAME_LOADED, GAME_NETSAVED). The round's begin thus moved from after the day's last
    frames to right after the 23:00 minute: the messages between (the minute's posts, the idle turns') now count
    for the next round on every machine.
  - **main_EndRound's renovations and budgets** run in the same part's region, at the message point of its second
    sync wait (after END_ROUND), for every character. The gate (ai_IsLocalMaster, a foreman's ai_IsLocalWorker) is
    now who renovates without the machine's share: ai_WorksForMaster (kinds 2 to 5) or a foreman. The roll
    (util_Random(0x5a)) comes from the round's stream; the renovation's group (GROUP_BEGIN, 0x0f MoveGoods, the
    renovation errand 0x1c, GROUP_END) goes whole from the character's home (cm_HomeBegin / cm_HomeEnd), elsewhere
    its slots are done at once; the payment comes back as a message on every machine, as before. `value`, the
    buildings' `budget` and `renovationSpent` follow the decision on every machine at once.
  - **Kept for later parts:** main_EndRound's copy of the building's budget into `AICHAR.budget` keeps its gate
    (ai_IsLocalJob) and the field stays local, unlike the plan above: the master evaluation (3e) writes it in place
    on the home machine (ai.c, the hires, upgrades, trades), so it can go into the total only with 3e.
    `renovationSpent` stays local too: the master evaluation, ai_ExecuteAction and the player's window write it.
  - **Found: the AP events are local** (he.c he_ApEvents, read by main_RundenBeginn's he_SumApEvents). Besides the
    round's own entries (now every machine's alike), five events register one on their active copy only: the
    ransom (he_c.c he_RunRansom), the pillory (he_person.c he_RunPilloryPunishment, a flag 1 event), the
    apprenticeship and the university's teacher costs (he_RunApprenticeship, he_RunUniversity) and the lover's pay
    (he_RunLover). The original's machine that began a character's round counted them only when it had also run the
    event. They now go through `he_AddApEventShared` (he.h): sent as `CMSYS_AP_EVENT`, which every machine, the
    sender too, registers on arrival (cm.c), so the round's begin finds them alike (the sender's entry comes one turn
    later than the original's). A minute's arrive before the next hash. Phase 4 removes the message: the events run
    on every machine and each copy registers its own.
  - **netsum:** the buildings' `budget` is in the total; each character's row has `apIncome` and `apCost`, its AP
    events summed by key (netsum.c ns_CollectApEvents), in the total.

  - **The test player's CONDITION** (src/zig/testplay.zig; the setup `building_level` of
    src/zig/sim/cmd/test_setup.zig, pcmd.h `pcmd_TestBuildingLevel`, TESTSETUP only): sets the state (AIBLD.level,
    0 .. AI_BLD_LEVEL_MAX) of a building of any owner. A building loses 2 to 4 of its level on most days and a
    renovation needs it below a roll of 90, which the scripted run's two years never bring; p0.txt runs down two
    computers' buildings at year 0 18:00 (5.0 and 4.1, to 10) and tries a level of 101 (not issued).

  Runs:
  - The default check (2851 minutes): the logs agree, no desync, the server relayed every message, scripts 97/97 and
    49/49, no detector line. The round part: applied in place 0x5a 214 times on each machine (no poison flag was set,
    so no 0x19); sent from home one renovation group (0x05, 0x06, 0x0f, 0x1c, player 0's machine; the other
    building's roll or budget let it be), its errand and the budgets in the total, alike.
  - Before the CONDITION lines, two local experiments, not kept: the roll's bound raised by 20 (8 renovations from
    player 0's home, 3 from player 1's, the logs agreed), and an AP event every game hour from one machine by turns
    through he_AddApEventShared (`apCost` agreed in every minute). None of the five events occurred in the scripted
    run.
  - `--solo --record` (sp.txt, 1500 minutes, through a day end) and its replay: the logs agree (1510 minutes).

  Player-visible: the round's AP come at the day end's 23:00 message instead of after the day's last frames (the
  balance page shows the same; a change in between counts for the next round); the history's characters get their
  round's AP in a network game as in single player; the AP an event takes or charges (ransom, pillory, lover,
  teachers) counts on every machine, so on the character's own as well. The renovation's roll is the round
  stream's (another number than rand()'s, decided).
- **3c: the choice.** ai_MasterUpdate's head on every machine on the character pass's stream: the foreman hire in
  place (cm_ExHire through cm_ApplyHere), ai_FindPartner in place (its news by he_Notice; its text draws stay on the
  stream), ai_FillNearRing, ai_ChooseAction. `ai_DecideGraveyardOwner2` and the decides' kind tests read
  ai_HomePlayer. ai_ExecuteAction stays the home machine's, outside the region, on rand(), sending. prev, act, arg1,
  arg2, b215 to b217, relationBias into the total. If the choice reads a field the master evaluation writes in place
  (flags1b4, flags1c8's local bits, budget), 3e's part that writes it comes first. Player-visible: the choice's dice
  are other numbers; a hire is in effect at once (no second hire before the echo).

  Done (2026-12-24):
  - **ai_MasterUpdate** (ai.c) runs its head for every character of the kinds 2 to 5 (ai_WorksForMaster) on every
    machine inside `ai_SharedBegin(AI_PART_CHARS)`: the foreman hire, ai_FindPartner, ai_FillNearRing and
    ai_ChooseAction; its gate ai_IsLocalMaster is gone from it (the function has no caller now). The execute runs after
    the region on the character's home machine (`ai_IsHome`), on rand(), sending, with ai_Partner and the near ring as
    the choice left them: the original's order (the choice, then its execute, then the next character) is kept. No
    execute of a computer waits for an answer (the waits in the executes' reach, ai_UseObjPanel and the order windows,
    are a player's), so no message runs on the home machine between two characters' choices. The pass is at cm_ExTime's
    minute message on every machine, so no timing seam.
  - **The in-place sends:** the hire (0x3d), the partner search's field blocks (0x16) and relations (0x1b), the
    cannon tower decide's flag (0x19) and effect load (0x66). The partner search's three news (lcmap.c
    ai_ShowPartingNews, ai_ShowFeudNews, ai_ShowPartnerNews, their only caller) are he_Notice: the box where the
    partner plays, the event id counted everywhere; their texts' draws come from the stream. No quickjump news is in
    the choice's reach: he_NoticeQuickjump's first user is the master evaluation (3e, ai.c's staff news) or an
    execute (3d).
  - **The slot value:** a handler run in place keeps the value it gives its slot (cm.c `cm_KeepValue`: cm_ExHire's
    hired character, cm_ExCreateCharacter's created one), and the region's slot takes it with its state
    (`cm_SetHereSlot`), as an echo's would. cm_LastCharId stays the creations' (it resolves the id -2 of a group);
    the hire does not set it.
  - **The searches:** inside a region he_FindEvent / he_NextEvent walk the records by their event id (he.c
    `he_FindOrdered`, `he_FindAfter`, saved with the queries' cursors in GMQUERIES), the same order on every machine,
    so every loop that takes the first of several matches (the building sales' price, amr_b.c) picks the lowest
    id. A network game's one-machine events (HE_OPT_ONE_MACHINE) are not
    seen there (`he_SeenShared`), nor by he_c.c he_UpgradeEventOf (he_BuildingMarks: a player's upgrade counts once
    its mark's message has come, on every machine at once). Outside a region the searches are the original's.
  - **The events the choice reads**, made on every machine: every kind it looks for is a flag 2 event, an errand
    (3a), or now an errand too: the master exam 0x24 (ai_DecideChangeProfession; main.c's round task gives it on
    the round's master machine, so the original's computer saw its exam only when that machine was its own) and the
    graveyard owner's decay 0x89 and plunder 0x8a (ai_DecideGraveyardOwner2 / 3; his execute gives them, flag 1).
  - **The reads of the local player:** ai_DecideGraveyardOwner2's fallback building is ai_HomePlayer's. The other kind
    tests in the choice's reach take both human kinds alike or test the deciding character itself, a computer
    (gm_GetCreditOffers, ai_FillNearRing, ai_FindPartner, ai_FindMasterBuilding); io_CharacterName's "you" is a text
    shown on the player's own machine. ai_Difficulty is 2 in every network game (main.c), the same everywhere.
  - **What the choice reads, checked by reading** (the decides and evaluations of the 73 actions, the order handlers
    of ord_DispatchOrder in their query modes 1 and 2, and their callees): no field the master evaluation writes in
    place (flags1b4, AICHAR.budget, prodAll, target, job, flags1c8's local bits), no room, no production setting,
    no ai_Actions[].w3 (the executes' cache). The cannon's aim (ai_AimCannon, ai_PickBuildSite) reads the default
    scene's objects, which every machine has.
  - **netsum:** sel, prev, act, arg1, arg2, relationBias and b215 to b217 are in the total; ownKind and partyId stay
    local.

  Runs:
  - The default check (2861 minutes): the logs agree with the choice in the total, no desync, the server relayed
    every message, scripts 97/97 and 49/49, no detector line. The character pass applied in place on each machine
    0x16 41 times, 0x1b 18 and one foreman hire 0x3d (the same counts on both); the actions executed from both homes
    cover 28 ids (0x04, 0x05, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0e, 0x0f, 0x11, 0x13, 0x18, 0x19, 0x1a, 0x1c to 0x1e,
    0x22, 0x24, 0x25, 0x27 to 0x29, 0x2b, 0x2d, 0x35, 0x3e, 0x45). 18 master exams of computers were errands on
    both machines, alike. Not reached: the decay and plunder (no graveyard among the computers), the partner news (no
    human in a computer's search).
  - A local experiment, not kept: one foreman hire forced at year 0 09:00 (600 minutes): applied in place on both
    machines, the logs agreed.
  - `--solo --record` (sp.txt, 1500 minutes, through a day end; one hire in place) and its replay: the logs agree
    (1511 minutes).

  Player-visible: the choice's dice are the stream's (other numbers, decided); a hire is in effect at once, so a
  computer whose workshop lacks a foreman hires one, not one per machine's view before the echo; the partner news
  comes at the minute's message on the partner's machine; a computer's pending master exam keeps it from changing
  its profession on every machine, as in single player (the original's network game saw the exam only on the
  round's master machine).
- **3d: the executes, a group per step,** each into the region by a table of the shared actions
  (`ai_ExecShared[act]`; ai_ExecuteAction's need block and partner field follow its execute):
  1. the dummies and the needs;

     Done (2026-12-24):
     - **The split** (src/zig/aishared.zig `Action`, every action id named, and `execStep`; aishared.h
       `ai_ExecShared`): each action id is in the switch under the step that moved its execute, or under `home`. A
       later step moves its ids' lines from `home` to its own step. ai_MasterUpdate (ai.c) carries a moved action out
       right after the choice, inside the character pass's region, on every machine; any other on the home machine
       after the region, as since 3c.
     - **Moved:** the six dummies (0x01 DummyUnversehrtheit, 0x02 DummyBeruf, 0x03 DummyVergnuegen, 0x06
       DummyRechtschaffenheit, 0x07 DummySicherheit, 0x08 DummyFortpflanzung) and 0x1a ApsSparen, whose executes only
       return their id; the medicus visit 0x16, which for a computer is a query: ai_ExecuteVisitMedicus asks
       ord_MedicusOrder in its list mode (kind 1), which writes a text for a player's own kind only (the cure is the
       player's window, ai_MedicusHandler; the original's computers never pay a medicus by this action); and the three
       whose execute returns 0 (0x12 Wohnsitz upgraden (Credits), 0x15 Betrieb upgraden (Credits), 0x30
       Buergermeister upgrade: the original links them to sv_ReturnZero). What remains is ai_ExecuteAction's tail:
       the need block (0x18) and the partner field b215 (0x16), both applied in place. No draw, no event, no search,
       no value-giving handler in reach. The plan's groups did not name the medicus visit; it is a need's
       (Unversehrtheit) and has no effect, so it is the needs' here.
     - **netsum:** nothing to move: the needs (`mood`) and b215 are in the total already. `ai_Actions[].w3` (the map's
       cache) is no state between two executes: the executes that write it (0x17, 0x18, 0x1b to 0x20, 0x48) return
       success after the write, and the tail copies w1 back at once; the moved actions never write it.

     Runs:
     - The default check (2854 minutes): the logs agree, no desync, the server relayed every message, scripts 97/97
       and 49/49, no detector line. Executed on both machines alike: 0x08 104 and 0x1a 327 times; their 431 need
       blocks (0x18) and the partner fields applied in place on each machine (the character pass: 0x16 55, 0x18 431,
       0x1b 24). The need blocks of the home executes still go on the wire (466 / 343). The other dummies are never
       chosen (their decide returns their id as 0x08's does); 0x12, 0x15 and 0x30 hand the choice to a sub-action
       (ai_ChooseSubAction), and an execute that returns 0 is not counted.
     - The medicus visit was not chosen, also not in a local experiment (not kept) that held every computer sick
       (`v024` -30) from 09:00 to 16:00 of the first day (900 minutes; the logs agreed), so a test setup that makes a
       computer sick would not bring it either. Its execute is the call its decide makes, which the choice runs in the
       region for every computer at each visit since 3c.
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 216 need blocks in place) and its replay: the logs
       agree (1516 minutes).

     Player-visible: none. A moved action's need change is in effect at once instead of one turn later.
  2. social and family (aip.c: partners, suitors, visits, theatre, honour, blood feud, curse; amr.c's feast);
     Relations carry ai_DifficultyScale / ai_DifficultyValue, which must be the session's (checked here);

     Done (2026-12-24):
     - **Moved** (aishared.zig `execStep`, `.social`): the visits 0x2b Beleidigen, 0x2c Erpressen and 0x2d UsePrivs,
       whose execute (aip.c ai_CheckVisitAction) runs the visit's order handler (ord.c, kind 3) for the computer: 0x2d
       courts (ord_ApplyForOffice, lcamt.c ai_CourtshipWindow), accuses (ord_AccusationOrder, trialwin.c
       ai_AccusationWindow) or intimidates (ord_IntimidateOrder, ai_IntimidateContact), 0x2c blackmails
       (ai_BlackmailBuildingListener), 0x2b insults (ai_BlackmailContact); and the gypsy camp's four (aip.c): 0x44
       Blutrache, 0x45 Verfluchen, 0x46 Theater, 0x47 Ehrerbietung. Not here: 0x27 UseAmt, the office privileges of
       aip.c's leisure table (ord.c's privilege orders, the laws, the faith's accusation), which is the offices' (3d.4).
       The plan's partners are ai_FindPartner (3c); marriage and children come from the courtship event's run, and the
       feast (amr.c ai_EvalFest) from the feast event (he_person.c he_RunFeast) and the player's window, not from an
       action: both are the events' (phase 4).
     - **Their reach, applied in place:** the payments (0x5a MoneyDelta: the insult's and the intimidation's 2, the
       feud's, the play's and the homage's cost; 0x10 MoveGoodsUnchecked: the curse's), the used-up flags (0x19
       SetField of flags1cc: feud, curse, homage), the relations (0x1b: the failed blackmail's -26, the feud's helpers,
       the homage). Their draws (the insult's two texts, the blackmail's roll against the evidence, the trial's judge
       and assessors in ai_OpenTrial and ai_PickPartnerRandomWalk) come from the character pass's stream. No handler in
       reach gives its slot a value, nothing waits for an answer (the waits are the players' windows: lc_SendInsult).
     - **Sent from home** (cm_SendFromHome, decision 3 (a)): the flag 2 events: the courtship 0x41, the blackmail
       0x45, the insult's letter 0x47, the intimidation 0x4b, the curse's visit 0x9d, the play 0xa0; the trial 0x2c
       through trialwin.c `ai_OpenTrialFromHome` (cm_HomeBegin around ai_OpenTrial, which the players' window calls
       as before; the faith's accusation, still a home execute under 0x27, takes it too). ai_OpenTrial's `fromId` is
       the sending machine's player, as the original's deciding machine sent it.
     - **News:** the feud's (lcmap.c ai_GypsyDeliveryText, to the helpers and the victim if human) are he_Notice on
       the execute's path; the function takes its show function now (he_ShowNews from the player's window,
       contacts2.c ai_BloodRevengeWindow). No other execute of the group shows news (the events do, as before).
     - **The searches and reads:** the courtship's, the accusation's and the blackmail partner's event searches
       (HE_WERBUNG, HE_PROZESS, HE_ERPRESSUNG) are flag 2 events, by id inside the region. The order handlers read only
       the character, its flags and level; the computer's branches test the character's own kind (`AICHAR_IS_HUMAN`,
       never a human here). The relations' ai_DifficultyScale / ai_DifficultyValue: ai_UpdateCharacters sets them from
       ai_Difficulty before the pass, which is 2 in every network game (main.c) and the recording's in a replay, so the
       in-place relations carry the same values everywhere.
     - **netsum:** the fields the group writes (money, flags1cc) were in the total. New in it: each character's
       relations and their memory (f3gmt_Relations_tbl, ai_RelationMem_arr), a hash per row (`relations`,
       `relationMem`), which the AI changes in place since 3c and no row showed before.

     Runs:
     - The default check (2876 minutes): the logs agree with the relations in the total, no desync, the server relayed
       every message, scripts 97/97 and 49/49, no detector line. Executed on both machines alike: 0x2b 9, 0x2d 35, 0x45
       4 times (in place on each: 0x5a 28, 0x10 4, 0x19 4 in the character pass). A run with a temporary trace (not
       kept): 19 courtships, 16 intimidations and 8 insults, each event sent by its computer's home machine alone (the
       two machines' shares: 8 and 11, 7 and 9, 1 and 7). Not chosen in the runs: 0x2c and the accusation (their decides
       need a culprit the computer counted often, ai_DecideOfficeAcquaintance, ai_DecideCloseAcquaintance), 0x44 and
       0x46 (no computer's gypsy camp has the elders' hide or the circus tent), 0x47 (its decide returns 0x45, the
       original's: the choice turns a homage into a curse of strength 0; fixed after 3d.2, below).
     - A local experiment, not kept (600 minutes): five computers forced at 09:00 into 0x44 (the victim player 0's
       character, the helper player 1's), 0x47, 0x2c, the accusation and 0x45. The feud's two news were notices on the
       right machine each (the same event ids on both), the blackmail fell to its relations, the accusation found no
       evidence (0x60), the curse's visit went from its home alone; the logs agreed.
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 0x2b 5, 0x2d 18, 0x45 2) and its replay: the logs
       agree (1501 minutes).

     No test player line: the unreached actions need a computer's gypsy camp with its upgrades or a computer's
     evidence, which no cheap setup gives; their reach is the experiment's.

     Player-visible: the visits' and the gypsy actions' dice are the stream's (the insult's texts, the blackmail's
     roll, the trial's judge and assessors); their payments, flags and relations are in effect at once on every
     machine instead of a turn later; the events and news come as before, from the computer's home machine.

     The fixes after 3d.2 (2026-12-24), from its Open issues:
     - **The homage** (the original's, fixed): aip.c ai_DecideEhrerbietung returns 0x47 where the original returned
       0x45 (0x4abe58), so a computer's homage runs 0x47's execute instead of a curse of strength 0. That execute
       passes the characters' netIds to cm_SendRelations, as the players' window does; the original's (0x4abea8)
       passed their record ids, which cm_ExRelations does not look for. Cost and relation are the window's (the cost
       paid, the relation + 5 times it); a human honoured gets no news (the window's he_ShowNews), as in the original's
       execute.
     - **The blood feud's helpers** (the original's, fixed): its 0x4ab6b0 counts a helper slot when gm_FindChar finds
       none (`test eax, eax; jne` over the `inc` at 0x4ab71d, 0x4ab73a, 0x4ab74f), as the decompilation had it.
       ai_ExecBlutrache counts the helpers found, as contacts2.c ai_BloodRevengeWindow does. The decide's helper test
       (s + w >= money, 0x4ab61b) is the original's too and stays.
     - **The choice's records:** ai_ChooseAction clears its six AIARG records whole (memset) where the original
       cleared kind, ref and arg. The sub-actions' own records stay (Open issues).

     Runs:
     - The default check (2860 minutes): the logs agree, no desync, the server relayed every message, scripts 97/97
       and 49/49, no detector line. 0x47 executed twice on both machines alike (3d.2's run counted 0x45 4 times, the
       homages among them; no 0x45 now).
     - A local experiment, not kept (600 minutes): a computer forced at 09:00 into 0x44 with two helpers (the
       original's count would have walked a null record) and another into 0x47 for a player's character: the feud
       counted n 2 with both helpers, the homage raised the relation by 10 for its cost 2, on both machines; the logs
       agreed.
     - `--solo --record` (sp.txt, 1500 minutes; 0x47 twice) and its replay: the logs agree (1522 minutes).

     Player-visible: computers pay homage (a relation to the honoured, their action points spent) instead of a curse
     of no strength; a computer's blood feud with fewer than four helpers no longer reads a null record, and one with
     four counts all four (their relations by record ids: fixed before 3d.3).
  3. skills, profession, study, apprenticeship, citizenship (0x48 SetJob in place, the training events from home);

     The fixes before 3d.3 (2026-12-24), from the Open issues of 3d.2:
     - **The blood feud's relations by netIds** (the original's, fixed): aip.c ai_ExecBlutrache and the players'
       window (contacts2.c ai_BloodRevengeWindow) pass the victim's and the helpers' netIds to cm_SendRelations, which
       cm_ExRelations looks up as netIds; the original passed their record ids (0x4ab7b6, 0x5d8a77: `mov ax, word
       [rec]`), so the helpers' fall with the victim landed on other characters or on none.
     - **The decides' records cleared whole:** every AIARG record a decide declares (amr_b.c, am.c, am_grave.c) is
       zero at its declaration: those it passes to ai_ChooseSubAction (its 53 calls) and those it fills for a helper
       and copies out (ai_DecideChangeProfession's: ref2 and fvalue reached `arg1` unset). ai_ChooseSubAction clears
       its best records whole too: with no sub-action decided, the original handed the caller its stack's bytes (it
       cleared kind only). The fields the original set stay set as before.

     Done (2026-12-24):
     - **Moved** (aishared.zig `execStep`, `.careers`): 0x04 Bildung and 0x05 Bildung (Beruf), 0x19 Buergerrecht,
       0x34 Change Profession, 0x3a Berufsausbildung and 0x3b Studium (amr_b.c ai_ExecuteTrainSkill,
       ai_ExecuteTrainJobSkill, ai_ExecuteCitizenship, ai_ExecuteChangeProfession, ai_ExecuteApprenticeship,
       ai_ExecuteStudy).
     - **Their reach, applied in place:** the trainings' fee (0x5a), the citizenship's payment to the town's treasury
       (0x10 MoveGoodsUnchecked), its rank (a field block) and flag (0x19), the profession's flag `AI_CHF_BUILT`, job
       (0x48 SetJob: gm_SetJob and the head icon, no draw) and money (0x5a), the study's offered flag (0x19). The
       citizenship's date of the rank news (two draws) comes from the character pass's stream.
     - **Sent from home** (decision 3 (a)): the training errand (0x16 HE_TALENT_SPIELER, flag 1 to a computer, an
       errand since 3a), the citizenship's rank news to each human (0x69, flags 9), the apprenticeship (0x5e) and the
       study (0x5f), flag 2 events (cm_SendFromHome); the profession's construction (0x0d, amt_ai.c
       ai_ExecBuildBuilding) inside cm_HomeBegin / cm_HomeEnd around the call, since ai_ExecBuildBuilding is the build
       actions' too (3d.5: a mayor's build for the town's character ai_PlayerChar, whose home is not the deciding
       machine) and keeps its plain send.
     - **No search, no value-giving handler, no news** in the executes' reach; the decides (in the region since 3c)
       read the training errands and the apprenticeships by id. ai_ExecBuildBuilding reads the game's files
       (vfs_GetPath) and the plot of the default scene, alike everywhere; netsum leaves the plot's pointer out
       (`arg2.ref` of kind 0xc), which differs between machines.
     - **netsum:** nothing to move: the fields they write (money, level, jobId, jobDays, flags1c8's shared bits, the
       player record's jobByGroup, skills) are in the total already.

     Runs:
     - The default check (2871 minutes): the logs agree, no desync, the server relayed every message, scripts 97/97
       and 49/49, no detector line. Executed on both machines alike: 0x04 180, 0x05 30, 0x19 7 times; the character
       pass applied in place on each 0x10 7, 0x19 8, 0x5a 235 times. Not chosen: 0x34 (a computer needs 160000 of its
       currency), 0x3a (a grown-up child without a job), 0x3b.
     - A local experiment, not kept (900 minutes): three computers forced at 09:00 into 0x3b, 0x3a (a child without a
       job of another computer) and 0x34 (the first title group the character may build for): the apprenticeship and
       the construction went from their home machine alone, the job (0x48) was applied in place on both, the logs
       agreed. The study's execute returned 0 on both machines: it sends to the character of netId 0, which no game
       has (Open issues).
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 0x04 85, 0x05 28, 0x19 2) and its replay: the logs
       agree (1487 minutes).

     No test player line: the unreached actions need a computer's fortune, a grown-up child or the study's fix; their
     reach is the experiment's.

     Player-visible: the trainings' fees, the citizenship and a change of profession take effect at once on every
     machine instead of a turn later; the citizenship's news date is the stream's; the errands, the courses and the
     construction come as before, from the computer's home machine. A blood feud's helpers now turn against the
     victim (the original's changed other characters' relations or none).
  4. offices and laws (amt_ApplyForOffice with the group checked in place; am_law.c; 0x27 UseAmt, the office
     privileges of aip.c's leisure table (ord.c's privilege orders, trialwin.c ai_FaithAccusationWindow);
     amt_ExecutePriceMessage, ShareMessage, MayorPowerMessage with an in-place parameter, their news by amt_Notice*);

     The fix before 3d.4 (2026-12-24), from the Open issues of 3d.3:
     - **The AI's study to the chosen child** (the original's, fixed): amr_b.c ai_ExecuteStudy sends the study (0x5f)
       and sets the offered flag on the child its decide chose (s1->ref), as the players' window (trialwin.c
       ai_UniversityWindow) does; the original looked up netId 0 (0x4a1665: `push 0; call gm_FindChar`), which no
       character has, so a computer's child never studied.

     Done (2026-12-24):
     - **Moved** (aishared.zig `execStep`, `.offices`): 0x0a Amtsbewerbung, 0x27 UseAmt, 0x36 Preismanipulation,
       0x37 Zunftaufstand and 0x38 the guild house's third power (amr_b.c ai_ExecuteApplyForOffice,
       ai_ExecuteUseOffice, ai_ExecutePriceManipulation, ai_ExecuteGuildRiot, ai_ExecuteGuildLevel3). 0x37, which the
       plan put with crime (6.), is the guild house's second power, its execute amt_ExecuteShareMessage alone: it moved
       here with its two siblings.
     - **Their reach, applied in place:** the application's group (0x44 with its checks, held and checked whole at
       the group's end); 0x27's privileges through aip.c ai_CheckLeisureAction and ord.c's orders into the windows'
       AI branches (lcamt.c, trialwin.c): the office messages (0x45: the dismissals, the miracle's office), the laws
       (0x46 gv_OnDecisionValue), the seat swap (0x5c), the relations, the money, the goods (0x10), the field blocks
       and flags, the crimes retired by the penance (gv_RetireCrimesOf, now with a `tell` callback: the AI's
       ai_NoticeEvidenceVoid, the windows' and the indulgence's ai_ShowEvidenceVoidNews); the guild house's powers
       (amt_ExecutePriceMessage, amt_ExecuteShareMessage, amt_ExecuteMayorPowerMessage, by `inPlace` 1: their goods,
       relations, money, fields and office messages). Their draws (the hatred's, the conversion's, the miracle's, the
       embezzled sum, the price's shuffle) come from the character pass's stream.
     - **News:** he_Notice / he_NoticeQuickjump to the told player from the AI's branches (the hatred, the hearing,
       the peace, the dismissal, the expulsion, lcamt.c ai_Miracle and trialwin.c ai_Interrogate by a `show`
       parameter, as 3d.2's gypsy) and from the guild house's powers (amt.c amt_Notice, amt_NoticeQuickjump by
       `inPlace`); the players' windows keep he_ShowNews / he_MessageBoxQuickjump.
     - **Sent from home** (decision 3 (a)): the counter-espionage's SetHE and its long message, the interrogation
       windows' refusal (HE_ERPRESSUNG, flag 2) and the expulsion's estate and death (gm_InheritEstate, 0x21 with its
       grave orders and news) inside cm_HomeBegin / cm_HomeEnd; the faith's accusation opens its trial through
       trialwin.c ai_OpenTrialFromHome (3d.2's).
     - **Not moved:** the elections and the council stay with the cutscene's host (3g / phase 5): the application and
       the office messages change amt_Table_tbl, in the total since 3c, which the council reads later. am_law.c's
       decides run in the choice (shared since 3c); only the 0x46 handler writes a law. The buildings' powers of an
       office (0x2e, 0x31, 0x39, 0x3c) are 3d.5's.
     - **netsum:** the laws (gv_Decisions' current values), the crime records (ai_Crimes) and the evidence pairs
       (ai_Evidence, as a set: Open issues) into the global row's total.

     Runs:
     - The default check (2900 minutes, twice): the logs agree, no desync, the server relayed every message, scripts
       97/97 and 49/49, no detector line. Executed on both machines alike: 0x0a 23, 0x27 24 times; the character pass
       applied in place on each 0x44 23, 0x45 18, 0x46 3 times. 0x27's privileges seen: the dismissal ask 0x12, the
       laws 0x13 / 0x14, the counter-espionage 0x1d, the embezzlement 0x21, the hearing 0x27, the conversion 0x29,
       the interrogation 0x31. 0x36 to 0x38 are not chosen (a guild house of level 2 or 3).
     - Of five earlier default runs, one showed a desync of one minute (year 1 07:02, the harvest errand 0x28's stage
       and end, agreeing again at 07:03); the four others and the experiments agreed. Not seen again; the harvest is
       outside this step's reach (found and fixed after 3d.4, below).
     - Local experiments, not kept (900 to 2900 minutes): computers given the office each privilege needs and forced
       into the rest of 0x27's privileges (the bewitching 0x1c, the seat swap 0x24 with its 0x5c, the hatred 0x25,
       the expulsion 0x28, the peace 0x2a, the penance 0x2b, the faith's accusation 0x2c, the miracle 0x2d, the
       dismissal 0x32, the interrogation windows 0x35 / 0x37) and a town mayor into 0x36, 0x37 and 0x38 (args set,
       the decides need a guild house of level 2 or 3): every execute ran on both machines, home on one, the logs
       agreed, no detector line.
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 0x0a 10, 0x27 10) and its replay: the logs agree
       (1523 minutes).

     No test player line: the privileges need a computer in an office (the OFFICE setup gives the player one) and the
     guild house's powers its level; their reach is the experiments'.

     Player-visible: a computer's office privileges, application and guild house powers take effect at once on every
     machine instead of a turn later; their news come to the told player as before (now from every machine's same
     point); computers' children study at the university.

     The fixes after 3d.4 (2026-12-24), from its Open issues:
     - **The harvest's minute apart** (found, fixed): sv.c sv_MoveToGroup set a harvest errand's stage to -1 in
       place when its worker left it (stage below 3), as the original's one-machine event did. Only the active
       copy's machine has the worker's `job`, so only that copy took it; when a message's handler moved the worker
       (a dismissal's 0x47 cm_SendCharClear, a death's 0x21, which run at a turn inside the minute), he_PostErrands
       posted the change only after the next minute's hash: that minute apart, stage -1 against 2, then the post.
       Reproduced at will by a local experiment (not kept): the active copy's worker cleared by a 0x47 sent after the
       errand's post gave `er kind=0x28 stage: -1 / 2` for one minute, the reported desync. The end now goes by its
       post on every machine (he_errand.c `he_ErrandEndDue`): the active copy sends it due now and waits
       (`ERRAND_END_DUE`: its handler not run, he_PostErrands skips it), and at the post every copy takes stage -1;
       the active copy runs its handler's end once (the plant given back), then every copy is freed, as for the
       herbs', animals' and master's production's last worker (the same function now: a stage post of the minute
       sent before the end could otherwise arrive after it and undo it). A post sent at a turn reaches every machine
       before the next turn, the next minute's time included (session.zig `relay` before `tick`), so the end comes
       a turn after the leave instead of at once, inside the minute. Single player and a human's harvest keep the
       write in place.
     - **The expulsion's news** (the original's, fixed): lcamt.c ai_ExpelWorkerWindow's AI branch tells the
       building's owner by his netId; the original pushed the owner's record id as both netIds (0x5cbf14).
     - **A failed application** (the original's, fixed): amr_b.c ai_ExecuteApplyForOffice counts
       amt_ApplyForOffice's -1 (no open office, applied already) as not done; the original tested for nonzero
       (0x49764d, `neg; sbb; and 0xa`), so a failed application spent the action's need block and a sent one in slot
       0 did not.
     - **The dismissal's news** (the original's, fixed): trialwin.c `lc_DismissalNewsOffice` names the office the
       holder loses (amt_GetFirstOffice's record, read before the dismissal) by the holder's sex, in both branches.
       The original's man got the text 0x253 ("(Ohne Amt)") with no office added (0x5cea61, 0x5cec9a), its woman
       0x27b plus officeKind read after the office message: the player's branch had awaited it (officeKind 0:
       "(Ohne Amt)" too), and the AI's applies it in place since 3d.4.
     - **The interrogation's cost and flag** (no bug, nothing changed): both branches of ai_InterrogationWindow1 / 2
       only send the event 0x45 (0x5cee5d, 0x5cef8e: ai_SendInterrogationRefusal), whose alloc handler (he_person.c
       he_AllocBlackmail, 0x546c40) charges partner1 4 (the variant's code -4, 0x546e84) and sets AI_CHF_BLACKMAILER
       (0x546e5f) for a computer as for a player. 3d.4's note read the player's sv_CheckMoney as the payment.

     Runs:
     - A local experiment, not kept (1330 minutes): at year 1 10:00 in the character pass's region a computer
       interrogated an office holder (its 11 AP were 7 and flags1c8 0x100 at 10:05, on both machines), dismissed
       player 0's councillor (the news "aus dem Amt >Kämmerer< entlassen"), expelled a worker of player 0's foundry
       (the notice to its netId 623, record 1, shown on player 0's machine alone) and applied for an office kind no
       record has (0, the original's 10); the logs agreed.
     - The default check (2900 minutes) three times, the jitter seeds 1 / 2, 3 / 4 and 5 / 6: the logs agree, no
       desync, the server relayed every message, scripts 97/97 and 49/49, no detector line.
     - `--solo --record` (sp.txt, 1500 minutes) and its replay: the logs agree (1524 minutes).

     Player-visible: a computer's dismissed or killed harvester gives back its tree a turn later (some 110 ms); the
     dismissal's news names the office lost; a player whose worker a computer expels gets the news; a computer whose
     application fails keeps its wish for an office.
  5. buildings and money (build, upgrade, repair, credit, rooms, the guild house, the master builder; the groups that
     hold an event stay one group sent from home: a payment in place and its event sent would lose the group's
     all-or-nothing);

     Done (2026-12-24):
     - **Moved** (aishared.zig `execStep`, `.buildings`): 0x0b Objekt kaufen and 0x0e Raum kaufen (a building's goods
       and rooms, mostly the upgrades' sub-actions), 0x0f Repair Building, 0x10 Wohnsitz kaufen, 0x11 Wohnsitz bauen,
       0x13 Betrieb bauen, 0x33 Kredit Nehmen (amr_b.c ai_ExecuteProduceGood, ai_ExecuteBuyRoom,
       ai_ExecuteRepairBuilding, ai_ExecuteBuyBuilding, ai_ExecuteBuildResidence, ai_ExecuteBuildBusiness,
       ai_ExecuteTakeCredit); the offices' buildings 0x2e Buergermeister, 0x2f Baumeister, 0x31 Buergermeister
       Rathaus, 0x3c Buergermeister Kerker, 0x39 Upgrade Zunft (ai_ExecuteMayor, ai_ExecuteMasterBuilder,
       ai_ExecuteMayorTownHall, ai_ExecuteMayorPrison, ai_ExecuteUpgradeGuild); 0x40 Build Domizil and 0x43
       BuildSculpture (am.c ai_ExecBuildDomizil, ai_ExecBuildSculpture); 0x0d Objekt kaufen (AP) and 0x14 Betrieb
       upgraden (AP), whose decide and execute return 0. Not here: 0x0c Objekt Kaufen (Markt), a use-object decide's
       sub-action (the objects, 3d.7), and 0x35 Stammtisch, which no group of the plan names (Open issues).
     - **Applied in place:** the goods and rooms bought (0x11 SellObject; cm.c cm_ExSellObjekt now keeps its bought
       object for the region's slot, cm_KeepValue), the payments outside a group (0x0f MoveGoods: 0x0b's from a
       treasury for 0x39, 0x39's credit into the guild's treasury), the business's flag AI_CHF_BUILT (0x19). The
       renovation's `renovationSpent` and 0x2f's weight (`ai_Actions[0x2f].w3`, which ai_ExecuteAction's tail uses
       and resets at once) are written on every machine; `renovationSpent` stays local (the master evaluation and
       the player's window write it on one machine).
     - **Sent from home** (decision 3 (a)), each group whole inside cm_HomeBegin / cm_HomeEnd: the upgrades (a
       payment and the errand 0x1e: 0x11, 0x13, 0x2e, 0x2f, 0x31, 0x3c, 0x39, 0x40, 0x43), the renovation (payment
       and errand 0x1c, as main.c's round renovation), the credit (the money, the event 0x23 and the building's
       budget), the mayor's and the master builder's town constructions (the treasury's payment with the
       construction for the town's character `ai_PlayerChar`: the deciding officer's home sends it), the purchase of
       an offered building (amr_b.c `ai_SellBuildingFromHome`: gm_SellBuilding's group with the seller's quickjump
       news, the payment, the ownership and the offer's end, for 0x10 and 0x13); the constructions of 0x11, 0x13,
       0x40 and 0x43 through amt_ai.c `ai_ExecBuildBuildingFromHome`, which 3d.3's change of profession uses now too.
       The code around a home send runs on every machine (a text gm_SellBuilding formats draws from the stream on
       every machine alike); the results do not depend on the slots, so they agree.
     - **The buildings' creation:** no building is made inside the region. A construction is the event 0x0d (flag 2)
       sent from home; its active copy sends the building (0x0a CreateBuilding, he_b.c he_RunConstruction stage 2),
       which every machine makes on arrival in the server's order, so its id is the same everywhere, as before, and
       the active copy takes it from its slot. The objects made in the region (a room and its parts, gm_AllocRaum;
       a bought good, gm_CreateObject; the money objects of a payment) take ai_NextObjectId at the same point of
       every machine's pass, so their ids agree (glob's `nextObjectId`, the obj table, in the total).
     - **The searches and reads:** the sale offers (HE_GEB_VERKAUFEN, flag 2, by id inside the region), the
       treasuries (gm_PlayerSeat, the guild's ob_ZUNFTKASSE), the town's character and the plots of the default
       scene: shared. No news in place: the sale's news to the seller goes in its group from home, as before.
     - **netsum:** nothing to move: money, goods, objects, the buildings (budget, flags5a, owner) and flags1c8's
       shared bits are in the total; the plot's pointer (`arg2.ref` of kind 0xc) stays out (3d.3).

     Runs:
     - The default check (2900 minutes) twice, the jitter seeds 1 / 2 and 3 / 4: the logs agree (2858 minutes), no
       desync, the server relayed every message, scripts 97/97 and 49/49, no detector line. Executed on both
       machines alike: 0x0b 191 / 181, 0x0e 6 / 6, 0x0f 3 / 3, 0x11 16 / 19, 0x13 4 / 6 times; the character pass
       applied in place on each machine 0x11 197 / 187 times (the goods and rooms bought). Not chosen: 0x10, 0x2e,
       0x2f, 0x31, 0x33, 0x39, 0x3c, 0x40, 0x43 (the master builder decides from year 4 on, the mayor's on the town's
       statistics and treasury; the town has no guild house; the credit needs a building's budget below the hour's
       limit and a 1 in 10 roll; a residence's purchase an offered house of the right level).
     - A local experiment, not kept (900 minutes): from year 0 09:00 a computer a minute forced into 0x33, 0x2e (an
       upgrade, a construction), 0x31, 0x3c, 0x2f (an upgrade, a construction), 0x40, 0x43, 0x10, 0x13 (a purchase,
       an upgrade) and 0x11's upgrade, the office set for the call: each executed on both machines, its group sent by
       the home machine alone; the credit event, the upgrade errands and the constructions came on both, the two
       purchased buildings changed owner at the same minute on both; the logs agreed, no detector line. A second one
       (600 minutes) ran 0x39's credit and 0x0b's treasury path (0x39) against the town's treasury: 0x0f applied in
       place twice on each machine, the logs agreed.
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 0x0b 112, 0x0e 1, 0x11 25, 0x13 6) and its
       replay: the logs agree (1515 minutes).

     No test player line: the unreached actions need a computer in the mayor's or the builder's office, a guild
     house or a credit's narrow window; their reach is the experiments'.

     Player-visible: the goods and rooms a computer buys for its buildings are there at once on every machine
     instead of a turn later; its purchases, upgrades, renovations, credits and constructions come as before, from
     its home machine.

     The fixes after 3d.5 (2026-12-25), from its Open issues (decided by the user: all three; each address checked
     against the binary again):
     - **The master builder's new well** (the original's, fixed): amr_b.c ai_DecideMasterBuilder's last branch sets
       the record's kind 5, which ai_CanBuildType asks first; the original set the type 8 and the count only
       (0x49ea30, 0x49ea38: the kind byte at the record's start is never written), so its builder never built a new
       well.
     - **The guild house's masters** (the original's, fixed): ai_EvalUpgradeGuild and ai_DecideUpgradeGuild leave out
       a character whose second office is not one of the four guild masters' (AMT_TOWN_OFFICE_FIRST ..
       AMT_TOWN_OFFICE_LAST); the original's `k < 0x1e && k > 0x21` (0x4a09b2, 0x4a0aa9: `jae` past the second test)
       was never true, so every character rated the action and took the joiners' house.
     - **The credits of the domicile, the sculpture and a new business** (the original's, fixed):
       ai_DecideTakeCredit takes the asks of 0x40 and 0x43 too (the original's list 0x33, 0x13, 0x10, 0x11 at
       0x49eef4), and ai_DecideBuildBusiness asks for its construction's credit with 0x13, as for its other two (the
       original pushed 0, 0x4990f5). The callers return the credit's choice (0x33, the bank and the offer) as their
       own: the credit's execute (3d.5) pays the offer's sum, and the next visit's decide finds the money and builds
       or upgrades. The offer's sum is above the shortfall; for the sculpture, which counts half the money, a sum
       below twice the shortfall leaves it short again, and the next visit asks again (as the business's and the
       residences' credits do).
     - **0x35 Stammtisch** (decided: option (a)): it goes with 3d.7, before ai_IsLocalMaster goes.

     Runs:
     - Local experiments, not kept (1000 and 1100 minutes, year 0): a computer made master builder for the call and
       the decide's last branch forced (the year, the treasury, the roll and the upgrades skipped) decided 0x2f with
       kind 5, type 8 and a plot, its construction went from its home machine, and the town's wells were 4 at 09:00
       and 5 at 21:00 on both machines. With the town hall and its treasury standing in for a guild house (the town
       has none), no character without a guild office rated 0x39 (the original's: every one), and a computer given
       the office 0x21 rated it and chose the stand-in's repair (0x0f, its level lowered for the call), carried out
       on both machines. Computers asking with 0x40, 0x43 and 0x13 were granted 0x33 (offers of 39701 to 61830),
       each credit's group went from its home machine, and their money had risen by the sum on both machines half an
       hour later. The logs agreed, no detector line.

     Player-visible: a computer master builder builds new wells (from year 4, when the town's treasury holds enough
     and a roll of 1 in 8 lets it); in a town with guild houses only the four guild masters repair or upgrade their
     own house, from its treasury or with a credit from their money, where every character used the joiners' house;
     a computer slightly short of a domicile's, a sculpture's or a new business's price takes a credit instead of
     waiting for its money.
  6. crime (bribe, sabotage, beating, spying, threats, pamphlets, denouncing, the dark corner, the guild riot):
     gv_Accuse's crime id from the counter on every machine and its escape roll from the stream, on the AI's path
     only (the events' and windows' accusations stay until phase 4 / 7);

     Done (2026-12-25):
     - **Moved** (aishared.zig `execStep`, `.crime`): 0x09 Bestechung, 0x17 Sabotieren, 0x18 Verpruegeln, 0x25
       Spionage, 0x28 Drohen, 0x29 Pamphlete, 0x2a Anschwaerzen and 0x32 Dunkle Ecke (amr_b.c ai_ExecuteBribe,
       ai_ExecuteSabotage, ai_ExecuteBeatUp, ai_ExecuteSpy, ai_ExecuteThreaten with aip.c aip_ExecDrohen,
       ai_ExecutePamphlets with aip_ExecPamphlet, ai_ExecuteDenounce with aip_ExecAnschwaerzen, ai_ExecuteDarkCorner
       with aip.c ai_ExecMessage74 and ai_ExecBuyDunkleEcke). The guild riot 0x37 moved with 3d.4; the crime
       masters' events stay with 3e.
     - **Applied in place:** the bribe's payment (0x0f MoveGoods), relation (0x1b) and flag (0x19, AI_CHF3_BRIBED);
       the flags of the pamphlets, the denunciation and the dark corner (0x19 of flags1e8, flags1cc); the dark
       corner's purchase, a group checked whole (0x53 'buy ' with the seller's news in its handler, 0x24 the proof
       into ai_Evidence, 0x10 the price to the shop's owner); the robbery's cost (0x5a), which the original sent in
       no group with its event. The draws (the beating's object, ord_RandomObjectId; the threat's chance; the
       pamphlet's variant) come from the character pass's stream.
     - **Sent from home** (decision 3 (a)): the sabotage 0x19 and the beating 0x1a (flag 1 to the computer itself),
       the spying 0x18 and the pamphlet 0x35 (flag 2), each a group of its event alone; the threat's group (the
       threat 0x2e, flag 2, by chance, and its cost) and the denunciation's (0x2f, flag 1 to the told character, and
       its cost) whole, as 3d.5's groups that hold an event; the robbery 0x74 (flag 2) by cm_SendFromHome.
     - **News:** the bribe's news to a bribed human is he_Notice. The purchase's news is its handler's (cm.c
       cm_ExDarkCorner, he_Notice since seam C).
     - **The searches and reads:** no event search, no value-giving handler, no wait in the executes' reach; they
       read the characters, the buildings and the default scene's building objects (ord_RandomObjectId), alike
       everywhere. The evidence: the purchase's proof takes its pair's slot or the first free one
       (gv_EvidenceSlot), so the set agrees while the slots may not (netsum hashes it as a set); no code in the
       group's reach takes the first of several pairs. The corner's offers are crime ids in the corner object,
       looked up by id (gv_EvidencePrice, gv_FindCrime). No execute accuses: the crimes are the events' (their
       handlers call gv_Accuse on their copies), so the plan's gv_Accuse has nothing to move here; it goes with the
       events (phase 4) and the windows (phase 7).
     - **The events 0x19, 0x1a and 0x2f** (3a left them out of the errands for their parts): no code of the AI
       looks for them, so they stay one machine's, made from the home machine as the original's deciding machine
       made them.
     - **netsum:** nothing to move: money, flags1e8, flags1cc, the relations, the objects (the corner's offers in
       its data words), the crimes and the evidence are in the total.

     Runs:
     - The default check (2900 minutes) twice, the jitter seeds 1 / 2 and 3 / 4: the logs agree (2885 and 2848
       minutes), no desync, the server relayed every message, scripts 97/97 and 49/49, no detector line. Executed on
       both machines alike: 0x09 1 / 0, 0x17 0 / 1, 0x18 5 / 3, 0x25 32 / 32, 0x28 2 / 1, 0x29 18 / 15 times; the
       character pass applied in place on each machine (first run, every moved group's) 0x0f 1, 0x10 5, 0x19 57,
       0x1b 46, 0x5a 238 times.
       Not chosen: 0x2a (its decide, after the house and its library, needs one character near and another 50 to 100
       units from both, then a roll: aip.c ai_DecideCharPair) and 0x32 (the town's two taverns have no dark corner,
       an upgrade no computer bought in the runs).
     - Local experiments, not kept (1000 and 1100 minutes): computers forced into 0x09, 0x17, 0x18, 0x28, 0x29 and
       0x2a against player 0's character (the denunciation told to player 1's) and 0x25 by its decide; a dark corner
       made in both taverns on every machine at the same point, then a computer's purchase of an offered crime in
       the other's (0x53, 0x24 and 0x10 applied in place once on each machine) and a robbery from its own (0x74 from
       its home): each executed on both machines, its events from the home machine alone, the logs agreed, no
       detector line.
     - `--solo --record` (sp.txt, 1500 minutes, through a day end; 0x18 1, 0x25 30, 0x29 7) and its replay: the logs
       agree (1511 minutes).

     No test player line: 0x2a needs two characters placed around a computer, 0x32 a tavern's dark corner; their
     reach is the experiments'.

     Player-visible: a computer's bribe, its pamphlets' and denunciations' marks and its dark corner purchases take
     effect at once on every machine instead of a turn later; the crimes' dice (the beaten's object, the threat's
     chance, the pamphlet's text) are the stream's; the sabotage, beating, spying, threat, pamphlet, denunciation
     and robbery come as before, from the computer's home machine; the bribed player's news comes at the minute's
     message.
  7. religion, graveyard, objects (ai_UseGood and its use callbacks, the indulgence, the secret room, alchemy, the
     cannon tower), and the regulars' table 0x35 Stammtisch (decided after 3d.5). The duel's, feast's and trial's
     answers inside cutscenes (cm_TrialAskAI, ai_DuelThrow) stay with phase 5.
  After 3d.7 ai_IsLocalMaster is gone.
- **3e: the masters of the computers' businesses** (ai_RunMasterEvaluation, ai_UnloadCarts for an owner that is no
  human), a building kind group per step: production, staff, slots, capacity and upgrades, trade and carts, bank and
  long-distance trade, the crime masters. The job orders' events from home (3a has them everywhere); the room moves
  (sv_SendToGroup) in place, which every machine applies alike already. ai_WorkLoad: ai_TradeMsgCount counts every
  master's trade orders on every machine, so the factor ai_NumPlayers goes (single player's count stays as it is).
  flags1b4, budget, prodAll, target, job and flags1c8's local bits into the total. Prerequisite: the rooms agree
  (3.0's netsum line); where they do not, phase 5's interior work first. Resolves building 53's desync if it was
  the host's master. Player-visible: a trade's or job's effect a turn earlier.
- **3f: the players' masters.** The production settings become shared state: every machine makes a building's
  record alike (its seed from the master evaluation's stream), the owner's window changes it by a player command
  (phase 7's, brought forward), the saves keep it. Then ai_IsLocalJob's human rule and the kind tests of
  ai_DrawSettingGood's callers and ai_SettingFactor (an owner that is a human) go. Player-visible: none.
- **3g: the rest of the gates.** What stays one machine's after 3f: he_person.c's simulations (he_IsAtWork,
  he_IsSimCandidate, he_FindGuestInn) and he_grave.c he_GraveyardRunsHere, the one-machine events of phase 4, now on
  `ai_IsHome`; the round's master tasks (`CM_NET_MASTER`) and the elections in the council cutscene, a track of
  their own (amt.c's model is amt_FillTownOffice's inPlace path), before or with phase 4. lcdom.c's used-up good and
  main.c's single player cart visibility read ai_HomePlayer.

The mixed states: a part runs either in a region on every machine or on its home machine alone, never both; a home
part draws rand() and sends, a shared part draws its stream and writes in place; a shared part never reads a field a
home part writes in place: each step's fields go into the total, so the in-game desync check finds a break at its
first minute, and netsum-diff names the field; class (c) sends go from home in both. Home parts read shared state
freely (a message they send arrives in the server's order, as today).

#### A player who leaves

Today the leaver's share stops: the computers of his netId share, and their businesses' masters, are run by nobody
(ai_NumPlayers stays, ai_IsLocalMaster names his slot). After 3c to 3e they run on every machine without him. What
still needs a live machine is the home machine's class (c) sends: `ai_HomeSlot` maps a departed slot to the day's
master (the first live connection, as the session names it). For that every game must know every departure: the
session makes a `CMSYS_PLAYER_LEFT` for a connection lost without one (as its lobby makes a LEAVE), and the games keep
a mask of the slots that left instead of the one cm_LeftPlayerId. Its uses: cmscene.c cm_EndsParty (a party whose
human host left ends by the master's message: the mask), main.c's message at the game's end ("a player left" or a
network error: any bit set). The leaver's own character stays a human that does nothing; his businesses' masters run
on with his last settings after 3f (Open decision 4). netsim gets a test word for a leave at a minute
(`--leave K=MINUTE`: the copy sends its leave and ends), run once after 3e.

The session's leave is done (with 3a, 2026-12-24). A connection that closes in the loading or the game without its
game's own `CMSYS_PLAYER_LEFT` gets one made by the session (session.zig `announceLeave`): sender its player index,
`arg[0]` `CMSYS_PLAYER_LEFT_LOST` (-2, the session does not know the character), relayed at once before the first
turn, else held in the turn batch after what the connection sent, as its own messages are; an unfinished group it
left in the queue is dropped. The games take the character from `ai_HomeChars` (cm.c), so cm_LeftPlayerId, the
parties' end and the game end's message are a quitter's. A quit's own leave is relayed and none is made at its
close. The mask of the departed is `ai_HomesLeft` (phase 3's tools). netsim's `--drop K=MINUTE` (netrec.c DROP=)
ends player K's game at its minute without a leave (TerminateProcess, as a lost connection); netsim compares the
logs over the minutes they share, the survivors' to the end, and checks the server made the leave and every
survivor took it. Tests: session.zig ("a connection lost in the game gets its leave made ...", "a quit's own
leave is relayed ..."), netsim.zig (the word). Run (with 3a's errands in the total): 3 players, 500 minutes,
player 2 dropped at 250: the survivors' logs agree to their end (516 minutes), all three to 250, no desync, the
leave made and taken.

#### Risks

- **The events (3a).** A passive copy of an AI order that runs differently, or ends early, as the hardening's events
  table shows for other kinds (0x72's copies end early). Each kind needs its run handler read; it is the largest piece
  of work in phase 3 and pulls phase 4's analysis forward.
- **Local reads not yet found.** The map above is from reading, not from a run. The regions' detector catches class
  (c) sends, the total catches state that parts; a read that only changes a draw's count shows as a stream that parts
  (the streams are in the glob row).
- **Rooms.** If the rooms do not agree (the interior re-entry tick, Open issues), 3e waits for phase 5's part.
- **Timing.** Applied in place, a decision's effects are seen by the decisions after it in the same minute: no second
  hire before an echo, a harvest's plant taken by the first worker, a group's conflict decided by the order of the
  pass instead of the arrival; field blocks become values (cm_AddFieldDelta sends a target minus the sender's current
  value). All deterministic; the balance shifts slightly toward fewer duplicate orders.
- **Cost.** Each machine computes what single player's machine computes now (ai_NumPlayers 1 there: every character,
  every master), at the same minute point; so no machine carries more AI than single player does today, and the AI's
  messages (most of a minute's traffic) go. Not measured.
- **Saves.** The streams are appended to RGXSTAT1; the settings move into every machine's save alike; the network
  load's desync (each machine's own save) stays until phase 4's one save.

#### Decisions

Decided 2026-12-24 by the user: 1 (a), 2 (b) simrng, 4 (a), 5 (a); 3 and 6 as recommended, (a) each. The AI's
draws come from simrng's streams: util_Random(n) above 32767 and the modulo's bias differ from the original's
rand(), so the computers' odds shift slightly (accepted); one stream per AI part where the plan's tools name one.

1. **Phase 3 before phase 4?** The AI's errands are one machine's events. (a) Keep the order and pull the minimum of
   phase 4 forward (3a: the AI's own events on every machine as passive copies); (b) slice phases 3 and 4 per
   subsystem: a subsystem's decisions and its events to everyone computes at once, active copies gone for those kinds
   (needs phase 5's interiors for the job orders, whose workers walk inside); (c) phase 4 first, whole. Recommended:
   (a), the smallest steps on an existing mechanism; phase 4 then removes the active copies.
2. **The AI's generators.** (a) Three streams of rand()'s kind (round, character pass, master evaluation);
   (b) simrng (PCG32: util_Random(n) above 32767 would reach values the original never drew, and the modulo's bias
   changes: a change of behaviour); (c) a stream per subsystem (more saved state, no gain in correctness: every
   machine draws alike either way). Recommended: (a).
3. **The class (c) sends until phase 4 / 5.** (a) Sent from the home machine (`cm_SendFromHome`), decided everywhere;
   (b) keep each deciding part wholly on its home machine until its events run everywhere. Recommended: (a): the
   decisions agree at once, and the one machine only posts; it is the existing mechanism, removed by phase 4.
4. **A departed player's dynasty.** (a) His businesses run on with his last settings, his character idle;
   (b) a computer takes it over (kind 5, the AI's choice from then on); (c) frozen as today. Recommended: (a) now;
   (b) is a feature for later.
5. **The production settings' command (3f).** (a) Bring it forward from phase 7; (b) keep the players' masters on
   their home machine until phase 7. Recommended: (a): it is small, and without it a human's masters stop when he
   leaves.
6. **The timing of an in-place change.** (a) At once (the shifts under Risks); (b) applied at the next turn on every
   machine, a deferred queue of its own, closer to the original's moment. Recommended: (a): single player's delay
   was one turn too, and (b) is a mechanism to keep.

## Tests

Decided 2026-12-24. The check for a change, by default: the unit tests (`zig build test`) and one unpaced scripted
netsim run (the test player's scripts; the logs agree, every message relayed, no desync reported in the games, the
scripts' lines as expected, no detector site), with `--jitter 0=1 --jitter 1=2` (Foundations, above): it costs no
more than the plain run and adds the frame-rate check, which the plain run cannot make (every frame takes one tick
there, on every machine). The paced run with a slowed player (`--pace --timescale 1 --frame-sleep 1=30`, some 15
minutes for 1500 game minutes) is no longer the check that the simulation does not follow the frames; it stays
for what only wall time shows, and only when a change touches it: the pacing itself (netrec.c's paced branch of
nr_Sync, the carry and NR_CATCHUP_TICKS, nr_Wait's NR_WAIT_MS, the session's turn schedule on wall time, TIMESCALE),
the window's input path (a paced game alone takes it, netrec_InputOff), and the input's delay. Now and then:
record on one PC and replay it with netreplay on another. The paced runs the steps below report were each step's
check then, not the rule.

## Open issues

Every item left open in the sections below, in one place; each section's "Left:" or "Open:" paragraph keeps its
history. Each names where it is and the phase that resolves it.

- **Building 53's desync** (step 5b): one scripted run of three differed on the host alone in an object's field,
  in building 53 from year 2 11:20 (a cart's way into the foundry) and in building 18 from 13:12; not the patrol, as
  5b assumed (no cart has a route), nor the upgrade mark (no sale event in those runs). It has not been seen since. A
  recurrence now names the object and field (netsum's table obj). Then phase 3 (the AI on every machine), if it is
  the host's AI.
- **Interior re-entry tick** (step 5c): interior walks and fades take ticks only where the interior is loaded, so a
  character may come back to the town at another tick on a machine that shows that interior. The scripted run of
  phase 3's tools found the rooms alike all through (netsum's `~room`, `~scriptRoom`), so 3e need not wait for it
  unless a run shows them apart. Phase 5.
- **A network load desyncs** (Foundations, the network load test): each machine loads its own save, whose events'
  copies (active and passive, kind 0x0f) differ, and two townspeople walked apart from the second minute of a year 0
  load; a year 2 load kept the total but for 7 bodies' yaw, 2 pi apart. Its minute runs again from its first tick
  (the server's turns carry no place in the minute). Rand() is each machine's own (saved per machine). Phase 4 (no
  active copies), then one save for every machine.
- **What a save leaves out** (Foundations, complete saves): the markets' daily statistics and offers, the
  transports' travel30, some building data, the scene objects' list order and every walk's plan (a load restarts
  the walks), the animals and the shared scripts. A loaded single player game agrees with the continued one in the
  clock and the characters at its first minute and parts from the second; it also runs one idle tick more while its
  town syncs. Options: (a) append them to the state block one by one, each checked by the continue-against-load
  comparison (recommended, after phase 4 shrinks the events' part); (b) leave the original's format: a load is a
  new start from the saved state, as in the original.
- **A loaded game's start** (Foundations, record and replay): the replay of a loaded single player game parts from
  its recording, and from another replay, by a position step of one or two bodies from its second minute; a new
  game's replays are exact. Likely a frame outside the turns that moves the restored walks by its own time while the
  town is set up (netsum.c's positions note). Not traced. Foundations.
- **A network loaded game is not replayed** (netrec.h): a replay starts a network game as a new one (GAME_NEW), and
  the recording does not hold the machine's save. As single player's: the save's bytes in the recording.
- **A lost connection's leave without its character** (step 6b, 3a): the session makes a `CMSYS_PLAYER_LEFT` for a
  connection lost in the game (`CMSYS_PLAYER_LEFT_LOST`), which names the player index only; the games take the
  character from `ai_HomeChars`, so its parties end as a quitter's do (cmscene.c cm_EndsParty). A save without that
  table (RGXSTAT1's first version) leaves the character unknown, and his parties belong to nobody. Phase 5 (the
  parties on every machine).
- **A save between a party's run and its end** (step 6b): the record is kept and a load asks its owner again (`state`
  is not saved). Phase 5.
- **The fight's owner draws** (steps 6c, 6d): the weapon loss (cmfight.c cm_FightWeaponLoss, util_Random) and the
  start dialog's bribe and escort rolls (cm_FightStartDialog) are one machine's draws, their result sent; each
  outcome's end dialog runs on one machine and sends. Phase 5.
- **The non-member host's quick way** (step 6d): cm_RunFight with cm_SkipEvents on the one machine of a host with no
  member to hand the fight to. Phase 5.
- **Fights between computers' sides are never fought** (step 6d): the original's too. Decided: kept.
- **`GAME_SOLO` rules that exist only for the split authority**: cm.c cm_MakeLongMessageEvent (~3393: which machine
  makes an event), cmfight.c cm_EndFightScene (~2148: who takes a fight's health). They go with phases 4 and 5;
  main.c main_RundenBeginn's went with 3b.
- **The events' AP events sent from their active copy** (3b; decided 2026-12-24: kept until phase 4): five events
  decide an AP event (he.c he_ApEvents) on their active copy and send it (`he_AddApEventShared`, `CMSYS_AP_EVENT`),
  which every machine registers on arrival, so that main_RundenBeginn sums alike; one machine decides and sends,
  as the active copies do. The table's slots differ between machines (netsum sums it by character); a full table
  (0x100 entries) would drop another entry on each. Phase 4 removes the message: the events run on every machine
  and each copy registers its own.
- **`AICHAR.budget` local** (3b): main_EndRound copies the building's budget into it under ai_IsLocalJob, and the
  master evaluation writes it in place on the home machine. 3e, then into the total.
- **Local decisions sent from one machine** (steps 4a, 4d, 5c): the transport legs (`he_TransportStadtStadt`'s rand(),
  the active copy's), an event's characters idling (he_CharacterBehavior, the active copy's draws), a character's
  room moves by `sv_SendToGroup` from the one-machine events, `sv_IsAtDoor`'s position decisions, seam C's
  `watch_bind` (the guards picked by the attacker's machine's view, sent as a command). Phases 3 to 5.
- **The events not in the total** (hardening, netsum's events): an event's active copy changes its record before
  its post or without one, a post carries the clocks, the stage and the tail only, and some passive copies end early
  (the done note above lists the kinds the scripted run shows). netsum's `evt` table has them, out of the total;
  since 3a the AI's errands are in the total (table `errand`), their groups local.
  Options: (a) leave it out until phase 4 removes the active copies (recommended: the in-game check stays quiet and
  netsum-diff reports the events); (b) put in the total the part that agrees today, if any: the run shows even the
  records' lifetimes apart (0x72), so (b) needs the per-kind work phase 4 does anyway; (c) make each such change a
  post, which is a new one-machine-decides mechanism (ruled out). Phase 4.
- **The construction's `from`** (netsum's events): he_b.c's construction event (0x0d) sets `from` to the new building
  at stage 3 on its active copy, and cm_ExSetHE does not carry `from`, so the passive copies keep the message's
  building. Whether a passive copy's later stage reads it is not traced. Phase 4.
- **The fight not in the total** (netsum): only its members have its rows. A second hash in the state hash message
  (the fight part with its party id), compared by the session among the games that send one for the same party,
  would check it in every game before phase 5. Decision pending.
- **After a desync the games play on apart** (hardening, the desync check): the check warns, nothing resyncs. A
  resync (the host's state sent to the others, as a network load) needs a network load that agrees (it has the
  test word and the saved generators now, not yet the agreement: above); until then a desync is for the players to
  notice and the traces to show. Decision pending.
- **Deterministic math, its gaps** (Foundations): the build checks the exe's imports (tools/mathimports.zig, option
  (a), done), so no call reaches the runtime's math DLL. Left: a rounding function that the link takes from zig's
  compiler_rt (static: a Zig unit's @sin outside cmd/, or C's `(sin)(` escape) is musl's code and the same on every
  CPU, but by the toolchain's choice, not dmath's (a toolchain update could change it unseen); a function looked up
  at run time (GetProcAddress) or by a delay-load table is not checked. Not yet shown across CPUs: a recording
  replayed on a PC of another CPU maker or Windows version (Tests).
- **The round's weather from every machine** (phase 3's analysis): main.c main_EndRound sends `CMSYS_WEATHER` with
  its own netrec_Clock on every machine; each handler reseeds rand() and rolls the weather, the last in the server's
  order wins. Alike everywhere, but N rolls where one is meant: the master's alone. Small, any time.
- **Two machines simulate one character's disease** (phase 3's analysis): he_person.c he_IsSimCandidate is
  `ai_IsLocalWorker || ai_CanAct`, and each machine runs its own disease simulation event, so a worker whose own share
  differs from its owner's, and a human (PLAYER on his machine, his netId share's NETPLAYER elsewhere), are candidates
  on two machines. Phase 4 (the one-machine events).
- **The errands' groups** (3a): an errand's members (ids) and their rank counts, and each worker's `job`, are the
  active copy's machine's: the job orders (ai.c) and the errand's alloc and run handlers move the workers there.
  netsum has them local. 3e (the group moves in place on every machine), then into the total.
- **The errands not seen in a run** (3a, 3c): animals 0x15, grave care 0x8d, the graveyard's training 0x8f, the
  graveyard owner's decay 0x89 and plunder 0x8a (3c), the renovation 0x1c and the object upgrade 0x02 did not occur
  in the scripted run (read only: their handlers write nothing of the record a post leaves out but the renovation's
  `from`, which every copy sets). The round's renovation (0x1c) runs since 3b's CONDITION lines (p0.txt). A test
  player line or a run with a hunter's or a graveyard's business, before 3e moves their masters.
- **An errand's record after its end** (3a): it stays until the next minute's event run on every machine, so
  he_FindEvent finds it there for up to a game minute (a master's next same order a minute later). The search order
  inside a region is the ids' since 3c (he_FindOrdered); outside one it is the slots', which differ between machines,
  so a handler that takes the first of several matches on arrival still may differ (none known). 3e.
- **A slot's value of an in-place run** (phase 3's tools, 3c): the hire and the creation keep their character for
  the region's slot (cm.c cm_KeepValue), the purchase its bought object (cm_ExSellObjekt, 3d.5). Another handler
  that gives its slot a value (a building, a made good, a sermon, an event) gives none in place until it calls
  cm_KeepValue too: the step that moves its send into a region adds it. No building is made in a region: the
  constructions are events sent from home (3d.5).
- **The flag 2 events' copies as the choice reads them** (3c): the choice looks for flag 2 events (the sales, the
  advertising, the trials, the spying, the credits, the constructions) by their key fields and some of their
  words. Their copies run their handlers on every machine, and a handler that writes a word on one machine only
  (a draw, a home-machine branch) would part the copies; the choice would then show `act` or `arg` apart in the
  total. The run shows none; phase 4 makes the events' records shared and checks them.
- **The executes not seen in a run** (3d.1): of the moved actions only 0x08 and 0x1a are chosen in the scripted
  run; the other dummies, the medicus visit and the three null executes take the same path (their id returned, or
  0, then ai_ExecuteAction's tail), read only. Each later step of 3d lists its own and adds a test player line where
  one can bring an action.
  3d.2: 0x2c, the accusation (a 0x2d visit), 0x44, 0x46 and 0x47 are not chosen in the scripted run; a local
  experiment ran 0x44, 0x47, 0x2c and 0x45 (not 0x46's play nor a trial).
  3d.3: 0x34, 0x3a and 0x3b are not chosen in the scripted run; a local experiment ran 0x34 and 0x3a. 0x3b runs since
  its fix before 3d.4 (9 times in a 900-minute run, the study event from the home machine alone).
  3d.4: 0x36, 0x37, 0x38 and ten of 0x27's privileges are not chosen in the scripted run; local experiments ran them
  all (3d.4's runs).
  3d.5: 0x10, 0x2e, 0x2f, 0x31, 0x33, 0x39, 0x3c, 0x40 and 0x43 are not chosen in the scripted run (0x0d and 0x14
  never are: their decide returns 0); local experiments ran each of them, 0x39 and 0x0b's treasury path against the
  town's treasury (the town has no guild house).
  3d.6: 0x2a and 0x32 are not chosen in the scripted run (0x09 and 0x17 in one of two runs); local experiments ran
  all eight, the dark corner's purchase and robbery with a corner made in the town's taverns for the run.
- **0x35 Stammtisch with 3d.7** (3d.5; decided after 3d.5: option (a)): no group of the plan's 3d named the
  regulars' table; it goes with 3d.7, before ai_IsLocalMaster goes. Its execute sends 0x54 TableRequest (its
  `cm_IsIssuer` follow-up he_StammtischCommand) and a flag in one group; it runs on its home machine until then.
- **The credit decide's latent test** (3d.5, read only): ai_DecideTakeCredit's 0x33 branch tests `best < 0 &&
  best > 2` (0x49f17b..0x49f184, never true) and with no offer rated above 0 would read the record before its offers;
  the bank rate's range (10 .. 25, gs.c) rates every offer above 0, so it cannot happen. Kept as the original's.
- **The evidence pairs' slots** (3d.4): with ai_Evidence hashed as an array the total differed at year 1 06:01 while
  the pairs agreed: the same pairs in other slots. netsum hashes them as a set. A scan that takes the first pair it
  finds could then pick another on each machine; phase 4 (the crimes' events) makes the slots shared. 3d.6's reach
  writes a pair (the dark corner's proof) and scans none.
- **ai_IsLocalMaster has no caller** (3c): ai_MasterUpdate's choice runs on every machine and its execute on
  ai_IsHome. The function (0x47dd90) is kept for its references in the comments; 3d.7 deletes it.
- **The homes of a network load** (phase 3's tools): each machine reads `ai_HomeChars` from its own save, as it
  reads the rest of it. They agree while the players come back with the indexes of the saved game. Phase 4's one
  save.
- **The D3D full screen** (step 6): a game in full screen elsewhere on the machine keeps netsim's games from getting a
  Direct3D device. Postponed by the user.

## Step plan

1. **Frame module.** The G17MSG header (type u8, size u16, sender u8, idx i32, seq u32, next7 u32, data 0x81, at most
   0x91 bytes on the wire) and the size table in Zig. Comptime asserts, a C-compiled layout test like
   src/zig/sim/world_test.c, and a test that the table equals the C one for every type below `CMMSG_COUNT`.
2. **A pure session core**, with no sockets and no clock reads: events in, per-connection outputs. It covers:
   - connections and the hello
   - the lobby's kinds 0..6, with their quirks (a coat already taken, own-id-only changes, the host leaving)
   - the save upload and fan-out, and the header clock read through src/zig/zio.zig
   - the start flags and the ready gate
   - the SYNC barrier, ticks, speed, and the day end with its master
   - group holding
   - the relay: the sender's echo keeps `idx`, the others get `idx = -1`, and `sender` is the slot (in the game the
     player index since phase 3's tools)
   - drop events

   Each rule gets a unit test. The core is written so a later single-player orderer (above) can use it.
3. **The shell.** ws2_32 externs (the pattern of tools/netsim.zig's kernel32 externs), with non-blocking
   accept/recv/send and correct partial reads. Also the UDP announce, the 15/TIMESCALE ms loop, and the
   `nettrace-server-<pid>.log` trace with the same `drops:` lines tools/netsim.zig parses. `Init`/`Exit` exports,
   where `Exit` joins the thread.
4. **Build.** A Zig server.dll target behind `-Dserver=zig|c`. Run netsim with 2 and 3 players, `--timescale` and the
   test scripts, several runs each, compared with the C server; then `--record` and netreplay.
5. **Delete the C server** (done): src/server_main.c, src/lb.c, src/srv/*, include/server_main.h, the
   `REGUILD_TARGET_server` blocks in cm.h, udp.h, err.c and mem.c, and the build's `-Dserver` option. The size
   tables agree (decision 5). The test player finds a cart by its home building wherever it is (src/testplay.c
   tp_Cart), so that the scripts' cart lines no longer depend on when a cart leaves.
6. **(b): link it into the game** (done). The server is an object of its own linked into reguildx.exe (build.zig,
   root src/zig/server/srv_c.zig), still its own thread in the host's process:
   - main.c calls `srv_Start(&ls_stPathSave.net)` and `srv_Stop()` (include/srv.h) instead of `LoadLibraryA`,
     `GetProcAddress("Init")` and `FreeLibrary` on game.ini's `[Network] Server`, which is no longer read. The host
     still connects to its server over TCP as any player. The 2.5 s sleep after the start is gone: it waited for
     the DLL's thread to open the listener (the C server's srv_Start / srv_Open ran on its thread), and srv_Start
     opens it before it returns.
   - The game stops the server on a cancelled lobby (after the original's 1 s), in main_EndGame (every end of a
     started game: the end of main_GameLoop, a failed network load), and in main_Exit. The original's server ran on
     after the host's game ended until a connection failed; now the host's end of the game ends the others' too.
   - Gone: dll.zig's library reference (`FreeLibraryAndExitThread`; srv_Stop still joins the thread), src/server.def,
     the server.dll artifact, tools/stage.zig's server folder and its `[Network] Server` rewrite.
   - The game's `cm_MessageSize` is frame.zig's `messageSize` (decision 5); build.zig's `gameMessageSize` and the
     comparison tests in layout_test.zig went with the C function. A field list whose records run past the record
     is sized as the whole record, where the C walked on through the memory behind it; the server refuses either.

## The lockstep clock (LOCKSTEP)

Decided 2026-12-22 as a test and replay mode; since step 1 of the order above the clock of every network game, since
item 4 the only one (the server's wall clock, once `NOLOCKSTEP`, is deleted). With
the server's clock on wall time, every game spun its frames until the next minute came (some 26000 frames a minute
under NODRAW), and how many frames a minute got, and where in them the other players' messages landed, depended on
the machine's speed. Two ways to run it: paced, as played, and `UNPACED`, the tests' (tools/netsim.zig above
`--timescale 1`; `--pace` / `--no-pace`).

- **Turns** (decided 2026-12-23, "finer fixed points"): the server splits each minute into turns of some
  `turn_ticks` (8) ticks of the game's time base, 7 at the default speed (55 ticks, turns of 7 or 8 ticks, some
  110 ms), 10 at the slowest, 3 at the fastest. A turn is a server message to every connection, `CMSYS_TURN`
  {ticks, index, count}, behind the minute's `CMMSG_TIME` for the first. Every message the server relays before a
  turn belongs to it: a game runs it when its clock has used the turns before, so every machine runs every input
  at the same tick, wherever in its frames it arrived. Which turn an input belongs to is the server's order: the
  messages a game sends in a turn precede that turn's acknowledgement, so they are relayed before the next turn.
  Since the hardening the order within a turn is fixed too: the server holds a turn's messages and relays them by
  slot, each game's in its order, right before the next turn (the hardening's done note above).
- **The server** sends the next turn once every connection has sent `CMSYS_TURN_DONE` (0x42, the former
  MINUTE_DONE) for the last one and, paced, the turn's share of the minute's wall time (cm_SpeedTicks at the speed
  level, over TIMESCALE) has passed: everyone waits for the slowest machine. After a minute's last turn the next
  `CMMSG_TIME` and its first turn go together (session.zig `Minute`, `turn`, `tick`). The minute's ticks are the
  server's count, its ms over the tick's 14 ms (frame.zig `tick_ms`, TB_TICK_MS) with the remainders carried
  (reset at the ready gate), spread evenly over its turns; the speed sets the next minute's. The turns keep their
  schedule while on time; a minute that starts a whole minute late (a machine kept it) is not caught up, it starts
  then. Unpaced, the turns come as fast as the games acknowledge them. The acknowledgement is consumed, never
  relayed; it is noted when the relay reaches it, so a held group delays it as it delays the messages before it. A
  turn waits while a SYNC barrier is complete (every connection's sync in, released at the next step, so before the
  turn), not while it still waits for a sync: a game runs messages only at turns, and the missing sync can be a
  game's answer to one (a scene party's non-member answers its notice, cmscene.c cm_RunSceneParty, by sv_RunFrame's
  sv_BroadcastText), which would otherwise wait for a turn the barrier withholds. The C's clock stood for any held
  sync, as its games ran messages on arrival; now the clock runs on for the one to three turns such a barrier waits.
  A turn comes at the end of the step, after that step's relay. While the clock stands (the start, the day end:
  the server waits for every game's END_ROUND) the turns go on without a minute (step 5b of the fixed sim tick):
  `CMSYS_TURN` {`turn_ticks`, the count since the clock stopped, `CMSYS_TURN_IDLE` (0)}, each once every connection
  has acknowledged the last and, paced, its 8 ticks' wall time has passed (session.zig `idleTurn`). The day end's
  minute (its `CMMSG_TIME`, then `CMSYS_DAY_END`) brings the first such turn; the start's first comes once every game
  has its town, its first `TURN_DONE` (the lobby and the loading lie before the turns). The ready gate (every
  END_ROUND relayed, no SYNC held) is checked where the next turn is due: then the clock starts, the next minute's
  `CMMSG_TIME` and its first turn instead.
- **The game's time base** is netrec's from the connection on to its close (net_Close, netrec_Closed): its clocked
  mode decides how many of the counted ticks a sync runs. Before and after, a sync runs all that came, so a later
  single player game is as before. Inside the turns (from netrec_EnterTurns, main_GameLoop's town loaded, to the
  close) the game's time is a budget of time base ticks, the turns' ticks: the minutes' and, while the clock stands,
  those without a minute. It begins used up: the first sync's acknowledgement tells the server the town is there.
  Paced, every frame's sync (its event pump) takes the timer's ticks up to the budget, so d3_Time moves with the
  wall clock as before and stands when the budget is used up; the ticks that come while the game waits for the next
  turn, up to NR_CATCHUP_MS, are taken after it, so a round trip of the acknowledgement that long costs the clock
  nothing. Unpaced, each frame takes one tick, so a
  minute has the same frames on every machine at any speed. A poll takes none (below: the waits). The budget
  counts ticks (tb_Calls), not d3_Time, which an event's pause (tb_Paused) or tb_Slow holds back: those stand for the
  machine alone, as on the wall clock, and the turns go on.
- **The hold:** cm_ExecCommands runs nothing while the budget has ticks left (netrec_Held). Once it is used up it
  runs the messages up to the next turn when that is in, the turn's handler adding its ticks
  (netrec_Run); without it they wait. The original's holds stay: a group until its end, a message until its split
  parts are in (parts the server relayed after the turn hold the turn too, alike on every machine). Outside the
  budget (the lobby, the loading) messages run as they arrive, as before.
- **The wait:** the first sync that finds the budget used queues the acknowledgement (after the turn's own sends, in
  the send queue's order). Paced, a frame then waits on the socket at most NR_WAIT_MS and goes on: it
  is drawn and takes the window's input while the clock stands. Unpaced, it waits until a message comes. While the
  budget is used up every frame polls the network (sv_RunFrame), so that the next turn runs as it comes. Sends made
  while waiting come after the acknowledgement, so they go with the turn after the next (since the hardening's
  fixed order; before, with the next turn the server sent after them).
- **Waits for their own message**: the answer comes with the next turn, so a wait lasts the rest of the turn (up to
  some 110 ms paced) where it waited for a round trip; a chain of such waits waits a turn each. Inside the turns a
  poll takes no ticks (the fixed sim tick, step 2: every tick's step runs in a frame), so these waits draw frames
  there (`cm_AwaitSlot` / `cm_AwaitGroup`), whose syncs take the turn's ticks; a loop that polled without frames
  would wait forever, and the detector stops the game after NR_UNFRAMED_LIMIT such polls in a row, naming the site
  (include/netrec.h). Outside the turns (the lobby, the loading) the original's polling loops stay: a poll there
  takes the timer's ticks.
- **The input:** a paced game takes the window's input: the input is the machine's own, what it changes in the game
  leaves the machine as messages, and the checksum logs compare what they apply. A record, a replay and an unpaced
  game leave it out (netrec_InputOff): a replay has no input to give, and a background window's cursor would steer
  the hover picks of a test's game.
- **Not budgeted:** the lobby and the loading: their ticks are the timer's, scaled by TIMESCALE as before.
- **Record and replay:** the recording holds the ticks taken at each sync ('T'): the unpaced budget's follow from the
  messages, the paced ones and the lobby's and the loading's are the timer's. What arrived with which turn needs no
  record of its own: the turns are messages in the received stream. A replay runs with its recording's UNPACED
  (tools/netreplay.zig passes it on) and waits where the recording waited (its polls until
  the next message are the recorded ones). NODRAW draws a frame once every NR_DRAW_TICKS of d3_Time while the time
  base is the game thread's, so that a replay draws the frames its recording drew.
- **Measured** (the scripted 2-player run of 2900 minutes): unpaced 74 s against 116 s at TIMESCALE 20 on the wall
  clock. A budgeted minute costs some 17 ms: its 55 frames at about 0.3 ms each (a replay's profile: 58 % the 3D
  world's collection and clipping, which NODRAW=3 still runs), the wait for the next minute about 1 ms. Paced at
  TIMESCALE 1, a game minute takes 773 ms of wall time against the default speed's 770 (2 players on one PC).
  With turns: unpaced 85 to 89 s (the six more round trips a minute); paced 770 ms a minute. The input's delay,
  paced at the default speed, from the send queue to its run on the sender: 91 to 110 ms for the test player's
  commands (issued as a minute begins, so a whole turn), 98 ms on average and 123 at most for all of a machine's
  own messages while the clock ran (most are sent as a turn begins, by what its messages started). A click falls
  anywhere in a turn: 0 to 110 ms, before turns 120 to 240.

## The in-process transport

Done (the order's item 3): single player runs on a session core of its own, in process (src/zig/server/solo.zig),
as a one-player network game; since item 4 always (below). main_GameLoop connects to it (net.c `net_ConnectSolo`, the
socket `NET_SOLO_SOCKET`, so `NET_ONLINE()` holds) where it called `net_Connect(0, 0)`; no lobby, no window, no socket.
net.c's send, receive and wait go to srv.h `srv_SoloSend` / `srv_SoloRecv` / `srv_SoloWait`: a send goes into the core's
inbox, a receive steps the core when nothing is queued, a wait steps and sleeps (the core's `sleep_ms`, on a
high-resolution waitable timer) until a message comes. The core is session.zig with `initSolo`: one connection, the
host's slot; after its hello the game gets the start flags of a host that is the master and has started (`startSolo`),
and the phase is the game's. So the order, the hold, the turns, the day end and its master, the record (NETRECORD
records the session's messages like a network client's) are a network game's. The stopgap's turns of their own (netrec.c
`nr_SoloTurns`, `netrec_SoloPoll`, `netrec_Solo`, `netrec_LeaveTurns`) are gone, and so is the detector's exception: a
poll inside the turns that draws no frame is an error in single player too.

- **The clock** stays single player's: the session's minutes follow the game's clock settings, which netrec.c
  reports before a `TURN_DONE` when they changed (`CMSYS_SOLO_CLOCK`, the port's: the game seconds a clock update adds
  (sv.c `sv_ClockSeconds`, the speed of the options, the keys and the advance to the day end), 0 while the clock
  stands (`tb_Paused`, or sv.c `sv_ClockRunning`: switched off by a scene, a cutscene, the day end, or 23:00), the
  ticks of a clock update (`SV_CLOCK_TICKS`) and whether the day ends at 23:00 (not in the tutorial)). The session
  (session.zig `Solo`, `soloTurn`) counts each running turn's ticks at that rate and sends the minute's `CMMSG_TIME`
  when a minute's worth is in, a turn ending where its minute does; paced, a turn carries the ticks whose wall time
  has passed (`TB_FRAME_TICKS` at most, a stall beyond `solo_catchup_ms` dropped), unpaced one tick. While the clock
  stands the turns are idle (`CMSYS_TURN_IDLE`), so the frames, the fades and the dialogs run on, as a network game's
  day end does.
- **The game's own times** set the session's clock: a `CMSYS_CLOCK` (the day's 6:00, a loaded game's clock) always,
  a player's `CMMSG_TIME` (the night's) when later. A loaded game sends its clock and an `END_ROUND` (main.c), as a
  network game's server reads the clock from the save and waits for every `END_ROUND`.
- **The day end**: at 23:00 the session sends `CMSYS_DAY_END` (the master's), the question comes as in a network
  game (sv.c cm_DayEndRequest), and the clock stands until the next `END_ROUND`. The night block of main_GameLoop
  (the clock to the next day's 6:00 before the elections and the day's steps) stays single player's (`GAME_SOLO`).
- **Pause, menus, speed, saving**: unchanged from the player's view: the pause and the menus set `tb_Paused`, which
  stops the minutes (the turns go on idle); the speed slider and keys change `sv_ClockSeconds`; the save and the
  quicksave are single player's (`GAME_NETWORK` is not set); the focus lost pauses (`GAME_SOLO`).
- `GAME_SOLO()` (f3gm.h, the port's): no `GAME_NETWORK` (the in-process session; the menus too, flags 0); the name of
  the rules where single player differs from a network game on purpose.

The branches on the connection (`NET_ONLINE()`, `NET_OFFLINE()`, the socket), the final state after item 4: the
offline column is the original's (and the port's until item 4); "online" means the branch is gone and every game
takes the network game's path; "kept" names the cases without a game connection where it still decides.

| Branch | Offline (the original's) | Now |
| --- | --- | --- |
| cm.c cm_FlushSendQueue, cm_QueueSend, cm_ReceiveMessages, cm_EnqueueReceived, cm_WaitMessage | the sends straight into the receive list | kept for no connection: the engine's start (main_OpenEngine's hello answers itself) and the menus; a game always has its connection |
| cm.c cm_IsDayMaster | always | `CM_NET_MASTER` (the session makes single player the master) |
| cm.c cm_MakeLongMessageEvent | every event | `GAME_SOLO`: every event (one machine makes them all) |
| cmfight.c cm_EndFightScene | every fight's health taken | `GAME_SOLO`: every fight's |
| ai.c ai_IsLocalMaster, ai_CanAct, ai_IsLocalWorker, ai_IsLocalJob | every character (ai_IsLocalMaster: ai_CurrentPlayer's share) | online: one player, every character (main_GameLoop sets `ai_NumPlayers` 1) |
| f3gm.c gm_EndDayIncomes, gm_SendDayIncomes | the clears and the offices in place | online: the master's `CMSYS_DAY_INCOMES` |
| f3gmt.c gm_UpdatePrices | the market synced and shaken daily | `GAME_SOLO`: daily; its waits draw frames (cm_AwaitSlot) |
| f3init.c init_SetupNewGame | own seeds | `GAME_SOLO`: own seeds |
| he_grave.c he_GraveyardRunsHere | every graveyard | online: one machine |
| he_person.c he_RunProtectionAsk (the answer's time) | 6:00 of today | online: now |
| hst.c hst_YearlyHistory | sends the seed | the master sends it |
| main.c main_ActivateApp, sv.c sv_RunFrame (the focus) | pauses, skips the drawing | `GAME_SOLO`, and kept for no connection (the menus after a network game): pauses, skips the drawing |
| main.c main_CloseLoadingScreen's frame mask | 0x24086 | `GAME_SOLO`: 0x24086, kept for no connection (a network game's failed start) |
| main.c main_RundenBeginn | every character | `GAME_SOLO`: every character |
| main.c main_BeginPlayerRound (the day steps, the history, the figures) | runs them | the master runs them |
| main.c main_GameLoop: the connection | none (net_Connect(0, 0)) | the session (net_ConnectSolo); without one (no memory) the game ends with an error message |
| main.c main_GameLoop: a network game's load | "no server" without a connection | kept (a network game whose connection failed) |
| main.c main_GameLoop: the loaded game | no END_ROUND | the clock and `END_ROUND` (the port's, above) |
| main.c main_GameLoop: the events 3a/3b/A6 | `GAME_SINGLE` | `GAME_SINGLE` or the master |
| main.c main_GameLoop: the night | the times to the next day's 6:00 | `GAME_SOLO`: the night; its waits draw frames |
| main.c main_GameLoop: the elections | runs them | the master |
| mission.c ai_MissionCompleteSequence | the single player sequence | `GAME_SOLO`: the single player's |
| sv.c sv_RunFrame: the own time send | every frame (ai_TimeCopyRec) | deleted: the session's minutes |
| sv.c sv_UpdateClock (the clock update, a time base function) | the clock copy's game seconds | deleted: a switch alone (sv_SetClockOff), which netrec.c reports |
| sv.c sv_RunFrame: the day end at 23:00 | the hour | deleted: the session's `DAY_END` |
| sv.c sv_SendToGroup | the room move in place | online: by message (0x30, 0x2f), a fade more |
| lobby.c lobby_Screen | leaves | kept: a lobby whose connection failed or was lost leaves |
| netrec.c nr_Wait, netrec_Sent, netrec_Unconnected | none | kept: a lost connection ends the wait; the engine's hello and a wait without a connection (before any game) |
| netsum.c the log's header | "single player" | `GAME_SOLO`: "single player" |

Item 4 (done): the wall-clock path and the offline branches are deleted. Gone: the server's tick by wall time
(session.zig `Pace.lockstep`, the non-LOCKSTEP branches of `gameStep` / `tick`, shell.zig's NOLOCKSTEP), netsim's
`--lockstep` / `--no-lockstep`, netreplay's NOLOCKSTEP; netrec.c `nr_Lockstep`, `netrec_Lockstep` and the
non-LOCKSTEP paths of `nr_Begin`, `nr_Sync`, `netrec_Poll`; single player's old clock: sv_UpdateClock's body and its
time base function (`tb_OpenFunction` / `tb_CloseFunction`), the clock copy `ai_TimeCopyRec` (its writes in cm.c's
`CMSYS_CLOCK`, which also switched the clock off around them against the original's timer thread, and in ls.c's two
loads), sv_RunFrame's own time send and its own day end at 23:00; the offline branches above. The clock's switch
(`tb_SetFunctionOff(sv_UpdateClock, ..)` at the scenes, the cutscenes, the day end and the mission's end) is
sv.c `sv_SetClockOff` / `sv_IsClockOff`, read by `sv_ClockRunning`. A single player game sets `ai_NumPlayers` 1:
a load kept the count of the game before (a network game's), by which the AI gates, now online, would share the
characters out. Tests: session.zig's wall-clock tests went (the minute by wall time,
the day end and the step's order on it), the ready gate's and the day end's checks moved into the LOCKSTEP tests.
Player-visible against item 3: none intended; a single player game loaded after a network game runs every character
again (above), and a session that cannot open (no memory) ends the start with an error message where the game ran
offline. Measured (as item 3's runs): single player 07:00 to 12:00 in 18.6 s, the day end from 12:00 to the next
day's 07:00 in 44.3 s, through two day ends and year ends; the test player's commands applied 14 ms after their
issue; the quicksave of 10:00 loaded by DIRECTLOAD ran from 10:01 through two day ends. Multiplayer: the scripted run
agrees in three runs (2846 to 2861 minutes, every message relayed, 89 + 37 lines as expected, no detector site;
131 to 169 s, HEAD before item 4 145 s on the same PC); its recording's replay of player 1 agrees; paced with
`--frame-sleep 1=30` (1500 minutes): agrees in all 1474, no detector site. There is no test word for the tutorial.

- **The tests**: session.zig's single player tests (the start without a lobby, the clock standing until `END_ROUND`,
  unpaced and paced turns, the frame's cap and the catch-up, the pause's idle turns, the advance's speed, the day end
  at 23:00 and the night, the tutorial past 23:00, a later own time and `CMSYS_CLOCK`). AUTOPLAY now pages through the
  year end's history dialog (hst.c, the port's), which waited for a click.
- **Record and replay**: NETRECORD records single player as it records a network client (the session's messages,
  the turns), and the recording holds the start: the seed travels as `CMSYS_GAME_SEED` (Foundations, below), the
  player's profile, city and difficulty and a loaded game's save bytes are in the file (netrec.h, version 3). Done
  in the Foundations; netsim `--solo` runs it unattended.
- Player-visible against the stopgap: the year end's history dialog shows, as on the old path (the stopgap's turns
  skipped it; not traced why); a worker sent into a room moves by message
  with its fades (sv_SendToGroup), as in a network game; the protection answer is due at its minute, not at once;
  an input runs at the next turn (2 to 16 ms after its issue at TIMESCALE 10, one frame; the stopgap 3 to 8 ms).
- Measured (DIRECTSTART AUTOPLAY, TIMESCALE=10, speed 80): 16.6 game minutes a second (07:00 to 12:00 in 18.1 s;
  the stopgap 18.4 s), the day end from 12:00 to the next day's 07:00 in 44.3 s (the stopgap 44.5 s), past the year
  end's history dialog; the quicksave written at 10:00 and loaded by DIRECTLOAD, which ran from 10:01 through two day
  ends. Multiplayer as before: the scripted run agrees (2864 minutes, every message relayed, 89 + 37 lines as
  expected, no detector site); paced with `--frame-sleep 1=30` (1500 minutes): agrees in all 1473, no detector site.
- Left: the record of a single player game cannot be replayed (above; in Open issues).

## Seams for handler side effects

Decided 2026-12-22, in this order. The problem: code that every machine runs (a message handler, an event's alloc
handler of a shared event, the minute step) still had side effects meant for one machine. A message it sends goes out
once per machine, and a message box it shows the target player arrives once per machine. Each machine applies the
copies alike, so the checksum logs cannot catch them.

- **A. Notice** (done): news is a local output, never a message. Code that runs on every machine shows it with
  he.c `he_Notice` (Zig: `World.notice`), which makes the box on the machine of the player it is for and nowhere
  else, and counts the event id the message would have had on every machine. Code that runs on one machine only (an
  event's active copy, a local master's AI, an issuer's interface) keeps `he_ShowNews`, which sends.
- **B. A handler never sends.** A follow-up that can be computed from shared state is written in the same apply on
  every machine. One that needs local state (scene positions, a fight cell) is sent by exactly one named machine,
  through named gates such as `cm_IsIssuer(s)` / `he_IsActive(e)` instead of a bare `s != 0` / `opts & 2`.
  The gates (done): cm.h `cm_IsIssuer(s)` (the machine that issued the message being applied), he.h `he_IsActive(e)`
  (the machine holding the event's active copy, `HE_OPT_ACTIVE`; every `opts & 2` test is it now), cm.h
  `cm_IsDayMaster()` (the day's master, for the day end's steps), and ai.h's local AI gates
  (`ai_IsLocalMaster`, `ai_IsLocalJob`, `ai_IsLocalWorker`, `ai_CanAct`). Writes in place of a send: the field or
  record itself, `gv_Bury` (a grave order 0), the office message's `amt_ExecuteOfficeMessage`, and money through
  `sim_MoveBuildingMoney` (pcmd.h, Zig's `World.moveMoney`). A passive copy whose run falls on a local draw or on
  its own clock runs at another point of the message order on each machine: what it would send goes from the active
  copy, never in place and never as a `he_Notice`, which counts an event id.
  Since 2026-12-24 (the end state, above) these named machines are what the plan removes: no new code sends from one
  machine what every machine could compute.
- **C. Event field commands** (done). Contested event fields change by player commands (`CMSYS_PLAYER_CMD`),
  compare-and-set: the first in the server's order wins, a later one is refused alike on every machine. Whole-record
  SetHE posts of a watch (the patrol event `HE_STREIFE`) became field-level commands (Zig: `World.event`, `Event`).
  - `watch_bind {watch, attack, attacker}` (cmd/watch_bind.zig): he_c.c `he_DetectAttack` picks the watch from the
    attacker's machine's view of the guards and `he_WatchCatches` claims it (`pcmd_BindWatch`); applied only while the
    watch is free (`patrolWait` `HE_WATCH_FREE`), not of the attacker's character and with a guard, it binds it
    (`patrolWait` the attack, due `HE_WATCH_BIND_MINUTES` on). The four attacks (sabotage stage 3, brawl 7, burglary
    and robbery 2) keep their slot and wait; only once the claim came back applied do they send the guards
    (`he_SendWatchGuards`) and the accusation, one run later than the original (accepted); a refused claim sends
    nothing and looks again. A table of this machine's claims in flight keeps two attacks from claiming one watch in
    one step.
  - `patrol_step {watch, wait, stage, end, step, round, way, release, drop}` (cmd/patrol_step.zig): the posts of
    he_person.c `he_AllocPatrol` (the way) and `he_RunPatrol` (its steps, the release of a bound watch), issued by the
    active copy, and the guards sv.c `sv_SendSelectedToBuilding` takes out. A run's step applies only while
    `patrolWait` is still the one it was computed from, so no post wipes a claim; the run changes nothing in place and
    waits while its post is on its way (`exSlot`). The alloc's start, end, step, round and free `patrolWait` are
    written on every copy.

## The fixed sim tick

The analysis (2026-12-23) found simulation that runs per frame (sv.c `sv_RunFrame`) or by a frame's elapsed time:
the root motion (tl/d3_anim.c `d3_Animate`, `dt = now - animTime`, only while the world is drawn: mask 0x40,
`sv_WorldOn`, `ai_FrameWait`) and the walks (ch.c `ch_Update`, chwalk.c's turn by `ch_Time - ch_LastUpdate`), which
feed walk arrival and `sv_IsAtDoor`; the scripts (evt.c `evt_StepAll`, mask 0x200, with rand() in `rnd` and
`GetRndObjectHandle`, and callbacks such as `he_PlaceGebaeudeObject`'s build count); cmscene.c `cm_UpdateParties`;
the fight's poison (`d3_Time % 0x15e == 0`, skipped by a frame that skips that tick) and bombs; gv.c's cannon shots;
the cutscene's `cm_SpeedFactor = 0.6` on one machine; branches of `he_RunQuickList`'s handlers (the ransom's 79 of
100); single player's clock on the timer thread (tb.c, a race with the game thread). Screens whose mask lacks 0x40 or
0x200 stop the walks and scripts while the clock runs on.

Decided:
- A frame reads input, runs the ticks that are due, at most about 8 (after a stall the clock falls behind; the server
  waits in multiplayer), and draws the last tick's state. Interpolation between ticks later.
- The loops waiting for their own message (`while (... CM_SLOT_PENDING) sv_PumpNet();`) advance only the clock and
  the network; the simulation of the ticks they took runs at the next frame. Superseded inside the turns (step 2):
  there the waits draw frames and a poll takes no ticks; since item 4 every game has its turns, and the rule holds
  only before any connection (the engine's start, the menus).
- Local scripts and the camera run per tick too.
- Single player keeps the 14 ms tick, a game minute has fewer ticks at higher speeds (cm_SpeedTicks), as in
  multiplayer; a pause runs no ticks.
- Position-dependent decisions (`sv_IsAtDoor`) stay with one named machine until a netsum line shows that positions
  agree on every machine (they do since step 5c; the end state above moves them to every machine).

Steps, each one worker, each checked by the scripted unpaced run (the logs agree, pos reported apart; unpaced is one
tick per frame today) and, from step 3 to step 5c, by a paced run with one player's frames slowed (netsim
`--frame-sleep K=MS`), as those steps moved simulation from the frames into the ticks: within that one run both
machines' logs agree, positions included. Since 2026-12-24 a paced run only where a change touches how ticks map to
frames (Tests, above). Runs are not compared with each other: two runs with the same --seed differ from the first
minute (the start makes other ids).
0. Instruments: a test word slowing one game's frames, a netsum line for character and cart positions. Done:
   `FRAMESLEEP=<ms>` (include/netrec.h), the netsum part `pos` (the scene bodies of the characters and carts, in
   1/64 units), reported apart from the total until step 5c (now in the total, the town's bodies only). The baseline
   (2026-12-23): the positions differ between the machines from 06:18 / 06:19 on, in 99 % of the minutes unpaced (the
   scripted run) and in all from then on paced (120 minutes, with and without FRAMESLEEP=30 on one player), by up to
   thousands of units, some in other scenes; everything else agrees; the sleep changes nothing visible yet.
1. The time base on the game thread in every mode; the timer only counts. Done: tb_TimerProc counts (tb_Pending),
   tb_RunPending runs the counted ticks at the syncs outside the clocked mode (every event pump, netrec_Pump; then
   a poll under NOLOCKSTEP until item 4; cm_WaitMessage without a connection), so d3_Time and the tick functions move
   only on the game thread; a stretch without a sync (a load that does not pump, a movie) runs its ticks at once at the
   next.
2. One tick loop at the top of `sv_RunFrame`, with the cap and an empty per-tick hook. Done: tb.c `tb_Run` is the
   loop, at every frame's sync (netrec_Pump, `sv_RunFrame`'s first act; the loading loops' pumps are frames too):
   the steps the polls owe (`tb_SimOwed`, oldest first), then per tick `tb_Tick` and the hook `sv_SimTick` (empty);
   a poll runs `tb_Tick` alone and owes the steps, all of which the next frame runs (uncapped: they belong to ticks
   the clock already shows, and a turn's steps must not lag into the next). A tick that leaves d3_Time standing
   (`tb_Paused`) has no step. A frame takes `TB_FRAME_TICKS` (8) ticks at most: the rest stay in the timer's count,
   paced LOCKSTEP's in the carry (beyond NR_CATCHUP_TICKS dropped as before, the server waits); a replay takes its
   recorded counts, which hold the cap. The problem step 2 left (closed by batch (h)): a poll that took a turn's last
   ticks could run the next turn's messages (cm_ExecCommands) before the frame ran the owed steps, while another
   machine ran those steps first. Decided (2026-12-23): the loops go first. Before step 3 the waits for an own message
   (`while (... CM_SLOT_PENDING) sv_PumpNet();` and their kin) become code that goes on when the answer arrives,
   with no waiting loop; then a poll never takes ticks and every step runs in a frame.
   The analysis (2026-12-23): about 150 such waits, 62 of them inside the turns (the rest in the lobby, the start,
   loading and the day end, where no turns run: they stay). Decided: inside the turns a wait draws frames (a helper,
   `cm_AwaitSlot` / `cm_AwaitGroup`: the original's own idiom, 37 frame waits already), with the original's dialog
   mask 0x20007 (parties and the event bar run on); a scene's waits with the scene's frame flags. Only the party
   start check (cmscene.c `cm_UpdateParties`: leave, master change, cutscene ready) becomes stages that go on when
   the answer arrives (the `exSlot` pattern), as a frame there would run it again. The per-tick step runs only
   inside the turns (the start and the day end take each machine's own ticks). Dialogs get test-player verbs.
   Batches: (a) the helpers, `netrec_Budgeted` and a detector (a poll inside the turns without a frame, counted
   with its call site, reported by netsim); (b) test-player verbs for a few dialogs (divorce, storage, quicksave);
   (c) the scenes (cmscene.c, amt.c, cmfight.c); (d) the party start check as stages; (e) lcamt.c; (f) lcdom.c,
   townwin.c, trialwin.c, crimewin.c; (g) mission.c, options.c (with the save barrier), main.c's day start;
   (h) the switch: a poll inside the turns takes no ticks, the detector an error.
   (a) done: cm.c `cm_AwaitSlot` / `cm_AwaitGroup` / `cm_AwaitStep`, sv.h `SV_FRAME_NET` / `SV_FRAME_WAIT`, netrec.h's
   detector (sites by the macros of sv_PumpNet, cm_ReceiveMessages, cm_WaitMessage). Baseline (the scripted run):
   main.c:5158 (the day start's group), main.c:5196 (the host's autosave), options.c:1344 (the save's acks),
   cmscene.c:4932 (cutscene ready), sv.c:7581 a few times (a frame's own poll after that loop in the same frame).
   One of three runs stood at year 1 06:01 in cmscene.c:4932's loop; likely cause: unpaced, a poll takes a tick only
   while a received message is held, so with none the turn's TURN_DONE is never sent.
   (d) done: cmscene.c `cm_UpdateParties` keeps a local stage per party record (`cm_PartyChecks`, on the owner's
   machine) and goes on at the frame the answer of the leave / master change / ready is in, the party held meanwhile;
   the scripted run reports no cmscene.c site, its parties ask and are answered in the same game minute as before.
   (b) done: the test player's dialog commands QUICKSAVE (options.c ai_Quicksave), STORESLOT / STORECAP (lcdom.c
   lc_BuyStoreSlot / lc_BuyStoreCapacity, one payment wait) and COURT (lcamt.c lc_SendCourtship), run at a frame
   of the game screen (testplay.c tp_Frame) and checked by their `answered` line; the scripted run's detector lists
   options.c ai_Quicksave's, lcdom.c lc_PayStoreOrder's and lcamt.c lc_SendCourtship's waits.
   (c) done: cmscene.c (the council session, cm_RunSceneParty), amt.c and cmfight.c (cm_SetupFightScene) wait by
   cm_AwaitSlot / cm_AwaitGroup with the scene's frame (`CM_SCENE_FRAME`, the fight setup's without world and scripts);
   the scripted run lists none of their sites (its elections ran at the day end, outside the turns).
   (b2) done: the test setups LEVEL / POINTS / SPOUSE / SICK / OFFICE (a player command, cmd/test_setup.zig, applied
   only under TESTSETUP, which netsim gives every game) and the dialog commands DIVORCE, MEDICUS, INSULT, EMBEZZLE,
   DEPOSE, APPLYOFFICE, DISMISS through their windows' extracted button code (lcamt.c, townwin.c, trialwin.c lc_*);
   the scripted run's detector lists their waits, the deposition's council session runs the next morning. A
   computer's duel (an insult's answer, a scene party with one human member) stopped the lockstep run at its sync:
   the server withheld the turns while a sync was held, the other machine answered it only once a turn ran the
   party's notice. Fixed: only a complete barrier withholds the turn (above, the lockstep clock); the scripted run's
   duel (INSULT on a computer) ran its scene party four times in one run, each sync answered within some 30 ms
   (the duel needs the computer's random acceptance, so a run may have none).
   (e) done: lcamt.c's 15 waits in the dialogs' buttons wait by SV_FRAME_WAIT's frames (cm_AwaitSlot, cm_AwaitStep for
   the blackmail's event); the computer's divorce keeps its poll (an ask from the planning, never made); the
   scripted run lists no lcamt.c site.
   (f) done: the 13 waits of lcdom.c, townwin.c, trialwin.c, crimewin.c's dialogs wait by SV_FRAME_WAIT's frames
   (cm_AwaitSlot, cm_AwaitGroup); the scripted run lists none of their sites.
   (g) done: mission.c's network dialogs (the mission's end, reached only in a mission game) and options.c's
   quicksave request and leave wait by SV_FRAME_WAIT's frames, the quicksave's with `SV_FRAME_NOSAVE` (sv.h, the
   original's 0x200000), so the save it requests starts at the game screen's frame as behind the poll. The save
   barrier (options.c ai_SaveNetworkGame, run by sv_RunFrame's tail at the request's message point) hashes the header,
   sends its ack and waits for every player's, then syncs (sv_BroadcastText) and only then writes the save: its ack
   wait now draws the frames of those sync waits (`sv_FrameMask | SV_FRAME_SYNC`, the original's frames around it),
   whose NOSAVE bit keeps another save from starting inside it, and ends at the frame that ran the last ack. Every
   machine writes after the same sync's turn, as the original wrote after its sync's frames. main.c's day start
   (the send group of he_PostEvent*, the host's autosave request) waits by the frames of the sync wait before it
   (`SV_FRAME_ROUND | SV_FRAME_SYNC`), so the autosave starts at the game screen's frame as before.
   cm.c `cm_SendPlayerId` returns its slot (the original's eax), which the leave waits for. The scripted run
   (its autosaves and quicksave) and a recorded run of 1500 minutes and its replays agree; the detector lists no
   site for either player.
   (h) done: netrec.c `nr_Sync` takes no ticks at a poll inside the turns (paced the timer's count waits for the next
   frame; unpaced the frame's one tick alone, the poll's tick while a message was held is gone), so `tb_SimOwed`
   stays 0 there and every step of the turns runs in a frame, after the messages of the turns before it and before
   the next turn's, on every machine. The gate `netrec_SimTicks` (tb.c `tb_Run`): in a LOCKSTEP game, from the
   connection on, a tick runs its step only inside the turns; outside them (the start, the day end, each machine's
   own timer's ticks) it runs none and owes none (steps owed then are dropped). Single player, NOLOCKSTEP (both until
   item 4) and the time before a connection have no turns: there every tick runs its step as before, a poll's at the
   next frame (single player's minute joins the tick at step 7). The detector is an error: NR_UNFRAMED_LIMIT (10000)
   polls in a row without a frame inside the turns stop the game (exit 1) with "netrec: stopped: <n> polls in a row
   without a frame inside the turns at <site>" in the trace, the checksum log and the error log; tools/netsim.zig fails
   the run.
3. Root motion and walks in the tick, not gated by the screen; drawing per frame. Done: `sv_SimTick` runs, per tick
   of sv_RunFrame's own sync (a loading loop's pump moves no body, as the original moved them in sv_RunFrame alone),
   tl/d3_engine.c `d3_StepObjects` (d3_Animate's object step over every scene, `d3anim_TickObject`: one tick whatever
   animTime says, so the steps a poll owes move a tick each and a stretch the frames animated is not stepped again;
   no texture frame) and `ch_UpdatePositions` / `ch_Update` / `ch_SyncObjectOffsets` (`ch_LastUpdate` one tick back,
   so the walks turn by one tick). A frame then draws and only animates the textures by the time
   (`d3anim_AnimateTexture`, `ts_UpdateScroll`) and counts its fps (`d3_ObjectsByTick`). Where the ticks run no
   steps (a LOCKSTEP game's lobby, start and day end) the frames move the bodies by their time as the original did:
   the day end's council sessions walk there, so standing still is no option until the day end runs in turns.
   Bodies in a building's or room's scene step whether or not the machine shows or loaded that scene, as d3_Animate's
   `all` did; a walk in a scene not loaded on a machine (still dirty) is dropped there (chwalk.c, ch_InsertAction),
   as before. The netsum `pos` names a scene by what it shows (building kind, object prototype, else its name), not
   its slot, which each machine reserves in its own order. Measured: the scripted run agrees, every message relayed,
   89 + 37 lines as expected; pos differs in 2825 of 2855 minutes (baseline 99 %), the first from 06:31 a character
   unplaced in another room on each machine, in the town from 08:09 on (baseline 06:18) and then spreading through
   the walks' avoidance.
   Paced with `--frame-sleep 1=30` (120 minutes): agrees, pos differs in 69 of 119 minutes, the town from 06:51 (one
   cart), the rest two characters in unloaded scenes (baseline: every minute from 06:19). The causes traced (per tick
   position traces of both machines, compared): the animals (presentation bodies, rng_PresBegin) in a walk's
   avoidance, ch.c `ch_FindNear300` (07:09: one machine replans around an animal the other does not have); a cart's
   goal by rand(), he_c.c `he_RandomTransporter` (util_Random) in the shared handler cm.c `cm_ExChrGotoBuilding`
   (06:33: the goal cell 139,113 against 135,119, the same message); the scenes a machine loaded. Not traced: the
   visibility test of `ch_FindNear300` (the body or its low-poly body shown: the LOD by the camera and the shown
   group), scene slot indices sent in messages (cm.c `cm_ExChrWalkTo`'s scene), the day end's frame steps. pos stays
   out of the total. Single player (DIRECTSTART AUTOPLAY): the characters walk. No unattended look at the drawing: a
   window in the background stays black.
4. Local influences out of the shared walks: the cutscene's speed factor, `ch_RandomNear`'s rand(), the animals in
   `ch_FindNear300`, `he_RandomTransporter`'s rand() in `cm_ExChrGotoBuilding`, the shown-body test of
   `ch_FindNear300`, scene slot indices in messages, the scenes loaded on one machine only.
   Decided (2026-12-23): the animals become shared (per tick, the shared generator, created alike on every machine),
   so the walks keep stepping around them; positions inside buildings stay local display (an interior is loaded only
   where shown): no shared logic may depend on them, and the position check covers the town only.
   Split: 4a the shared walks' local inputs (the cutscene's speed factor, ch_RandomNear, the cart goal, the shown-body
   test, scene indices in messages, pos for the town only); 4b the animals shared; 4c the weather shared (decided
   2026-12-23: it sets the carts' speed, he_SetCartSpeed; every machine rolls the same clouds and rain by the shared
   generator from the same inputs); 4d an event's characters idling (he.c `he_CharacterBehavior`, called by he_c.c's
   and he_person.c's event handlers: walks by rd_PointsNear and gestures, by rand() and only on a machine that shows
   the town, `d3_CurrentScene == 0`).
   4a done: the cart's goal in the shared handler cm.c `cm_ExChrGotoBuilding` by the shared generator (he_c.c
   `he_SharedTransporter`, simrng; the active copy's `he_TransportStadtStadt` keeps rand()); the cutscene's 0.6 slows
   only the bodies outside the town (ch.c `ch_SceneSpeedFactor`, `ch_WalkSpeedFactor`), the town's walks keep the
   shared speed level (sv_AdvanceGame's 4.9375 is single player's only); `ch_RandomNear` and the walk to a random
   dummy (`ch_FindDummyFor`, action 0x39, queued by handlers also into the town) draw by a hash of the character's
   name and the tick (`ch_TickKey`: the game minute and the steps since its message, sv.c `sv_NextTickKey`), and the
   idle characters of the town step aside whatever scene the machine shows; the walks step around the characters
   not hidden (`ch_Obstacle`), not by the body the camera's distance shows; `ch_Update` steps the characters, and
   `ch_FindNear` / `ch_FindNear300` take their neighbours, in the order of their names (`ch_Order`): the shared
   characters' slots in ch_List come in another order on each machine from year 0 11:00 on in the scripted run, and
   a step reads the steps before it; a town character's fade (action 0x38) lasts its 50 ticks whatever the machine
   shows (it ended at once where another group was current); the walk message names its scene by a key alike on
   every machine (f3init.c `init_SceneKey` / `init_SceneSlot`; the only message field holding a scene slot,
   cm_SendChrWalkTo's); pos holds the bodies in the town only, and sv.c `sv_IsAtDoor` measures the distance only
   there (as sv_IsCartAtDoor). Shared code that still reads positions (left to its steps): the fights (cmorders.c,
   cmfight.c, cm.c cm_PlaceFighter), he_c.c he_RunAmbush, the transport legs (the active copy's).
   Measured: the scripted run agrees, every message relayed, 89 + 37 lines as expected; pos differs in 2702 of 2871
   minutes, the first at 08:38 (step 3: 2825 of 2855, 08:09; the first varies with the animals, 07:53 to 09:42 in
   four runs). Paced with `--frame-sleep 1=30` (120 minutes): agrees, pos differs in 9 of 119 minutes (step 3: 69),
   from 07:51, one cart and one character (a second run: 34, from 06:50, a character avoiding an animal); without
   the animals in `ch_Obstacle` (a measurement only) the paced run's positions agree in all 119 minutes. The causes
   left, traced per tick in the scripted run: the animals in the avoidance (4b; without them in `ch_Obstacle` the
   first difference moved to 09:50); a cart's speed, he_c.c `he_SetCartSpeed`, which only the transport's active
   copy runs, each round, by the rain's and the snow's particle counts (presentation) and its weatherStage (the
   active copy's until its next post): the cart walks at another speed there (09:49, without it the first
   difference moved to 14:45; open: the speed needs shared inputs and one message point, e.g. the posted record);
   a script's actions (chc.c's animation commands, evt.c per frame: step 5) on one machine (14:44). pos stays out
   of the total.
   4b done: the animals (anm.c, the town's only: they are created in the default scene, no interior has any) step
   per tick in `sv_SimTick` (anm_Update, before the characters; the original stepped them in the game screen's
   frames, sv_HandleRightClick), in a round (ai_GameState) and in a LOCKSTEP game in every step of the turns:
   ai_GameState follows each machine's own way into the game screen, which gave one machine 8 more steps per day.
   Their draws (anm_Update, rd_DoorPos / rd_PointsNear / rd_RandomNamedObject, their characters' steps in
   `ch_Update`) take a generator of their own (rng.c `rng_ScopeBegin`, which replaces rng_PresBegin: rand() draws
   from a given state; anm.c `anm_RngBegin`), seeded at their first step after the game's start or load from the
   shared generator's state (read, not drawn), so neither the shared generator's sequence nor rand() moves; the
   simrng was not taken, as every draw would shift the shared draws after it, nor a tick hash, as the draws are made
   in callees shared with other code. They spawn, age and are removed by the count of their steps (`anm_Clock`),
   not d3_Time, which each machine's own timer moves at the start and the day end; the original's age rule (the
   clock against twice the birth) is kept on that clock. Their number follows the detail option in single player;
   in a network game every machine takes the highest detail's (32). A flagged animal fades out (action 0x38) and
   goes once hidden: the original waited until it was off this machine's screen (the material's clip flag 0x40).
   `ch_Update` steps an animal only in the tick's step (`ch_TickStep`): at a LOCKSTEP game's start and day end they
   stand. They sort in `ch_Order` by their record (the animals of a kind share an object name). Not saved, as
   before (transient scene objects): a start or a load begins without animals on every machine (`anm_Alloc` clears
   every record; the original cleared the first only). Sounds, particles and the animation's texture frames stay
   presentation. pos holds the animals by record (kind, place) and a row with their generator, clock and count.
   Cost per tick: one record's update (at most 32 animals, one stepped per tick) and the animals' actions in
   `ch_Update`, as before per frame. The tick's step saves and restores the global searches' cursors (f3gm.h
   `GMQUERIES`: gm_BuildQuery, gm_Query, he_FindEvent): it runs in every frame of the turns, also in those a dialog
   draws inside such a search, where the original never stepped the animals (they needed the game screen's mask
   0x800), and the animals search the buildings. Measured: the scripted run agrees, every message relayed, 89 + 37 lines
   as expected; pos differs in 2606 of 2871 minutes, the first at 10:26 (a cart; 4a: 2702 of 2871 from 08:38), the
   animals' rows agree in every minute. Paced with `--frame-sleep 1=30` (120 minutes): agrees, pos agrees in all 119
   minutes (4a: 9 of 119), with animals in 7 records. The causes left, traced per tick (scripted runs, the first
   difference varies from 07:03 to 15:27): a cart's speed by the weather (he_SetCartSpeed's 0.8 on one machine at 07:03:
   4c); he.c `he_CharacterBehavior` (an event's characters idling: walks by rd_PointsNear and gestures, rand() and only
   where the town is shown, `d3_CurrentScene == 0`; called by he_c.c and he_person.c's event handlers) on one machine
   (11:29, 13:39): 4d.
   4c done: the weather the game reads comes from shared state alone. The roll was alike already: sv.c
   `sv_SetupWeather` draws the day's clouds, thunder and wind by rand() right after CMSYS_WEATHER's handler seeded
   it (cm.c `cm_ExSysMessage`, on every machine at the message's point), by the chances of
   `ai_PlayerSlotsArr[ai_OwnPlayer]`, the home town's (ai_OwnPlayer is the town slot of the city file and the saves,
   not the local player); the saves keep sv_Weather and the winter weather (ls.c), a load sets them up without a roll,
   so nothing restarts. The readers differed: the emitters' particle counts (`d3t_RainCur->count`,
   `d3t_SnowfallCurrent->count`), which sv_UpdateWeather sets only at a frame of the game screen and d3t_DrawRain /
   d3t_DrawSnow ramp in over a second of each machine's time. sv.c `sv_RainLevel` / `sv_SnowLevel` (the levels
   sv_UpdateWeather gives the emitters for the clock's hour) and `sv_HasRain` / `sv_HasSnow` (the emitters
   sv_SetupWeather keeps by the winter weather) replace them in every game reader: he_c.c `he_SetCartSpeed`,
   `he_RunTransport`'s breakdown chance, `he_RunBurn`'s rain, he_person.c's walks through town (`he_FillWalkSlot`,
   `he_StepWalk`). The cart's speed: the legs set it on the transport's active copy only, each round, the other
   machines kept the alloc's; now the minute step sets it on every machine for every transport (he_c.c
   `he_UpdateCartSpeeds`, cm.c `cm_ExTime` after he_RunEvents), and the breakdown's `transportWeatherStage` reaches
   every copy by the post (cm_SendExSetHE of a copy, waited for by exSlot), not in place first. The sky's textures,
   the thunder, the sun rays, the particles and the sounds stay presentation, driven by sv_Weather. netsum's glob row
   holds the winter weather and the hours' clouds (in the total).
   4d done: he.c `he_CharacterBehavior` (an event's characters idling about a place: the ambush's gang, he_c.c
   `he_RunAmbush`, and the patrol gathering's figures, he_person.c `he_RunCountryPatrol`) sends its walks and
   gestures from the event's active copy (cm_SendChrWalkTo into the town, cm_SendChrAnim), which every machine queues
   at the message's point; the draws stay the active copy's rand(), as their results travel in the messages. The
   original queued them in place, on a machine whose run got there while it showed the town (`d3_CurrentScene == 0`):
   the ambush's only on its active copy, the gathering's on every copy, each by its own draws. Not left local: the
   town's bodies are shared and checked by pos, and an idle walk steps other walks aside (ch_FindNear300). The
   gathering's active copy finds its place in the town whatever its machine shows.
   Measured: the scripted run agrees (the weather in the glob row included), every message relayed, 89 + 37 lines as
   expected; pos differs in 2223 of 2879 minutes, the first at 16:57 (4b: 2606 of 2871 from 10:26; the first varied
   from 15:08 to 17:13 in eight runs). Paced with `--frame-sleep 1=30` (120 minutes): agrees, pos agrees in all 119
   minutes. The cause left, traced per tick (every town body of ch_List, scripted runs): the location scripts'
   figures (the field workers "feldarbeiter", bodies with no ai_Chars record, moved by evt.c's scripts per frame
   with rand()) walk at another tick on each machine (15:00) and a shared walk steps around one on one machine only
   (15:07: its speed scale, ch_GetNewPath; in two runs traced without those bodies a walk replanned or turned
   with no shared body near, 15:35 and 17:12): step 5. pos stays out of the total.
5. Scripts in the tick, their random draws off rand().
   Done: evt.c `evt_StepTick` steps the scripts in `sv_SimTick` (between the animals and the characters, where
   evt_StepAll stood in the frame), in the order of their ids, not of the slots, which each machine fills with its own
   scripts too. Two kinds:
   - Shared (evt.h `evt_Share`): loaded by code every machine runs at the same point, with bodies in the town or a
     callback into shared state: he_b.c he_RunConstruction's Hausbau.esc (the workers carrying the site's objects;
     he_PlaceGebaeudeObject counts down constructPlacing, which stage 6 waits for) and Hausbau_2.esc (the builders),
     he_person.c he_RunBard's barde_create.esc (the bard and his crowd), and the scripts they start (RunScript*).
     They step in every tick's step whatever the screen's mask and the shown group (the bard's, group 0 and not its
     own scene, stood while a machine showed an interior), in their own scene; their waits (Sleep, GetTime) count the
     ticks' steps (`evt_Clock`), not d3_Time; each draws from a generator of its own (rng_ScopeBegin), seeded from the
     shared generator's state (read, not drawn) and the count of shared starts; their ids are that count above
     `EVT_SHARED_IDS`, alike on every machine, as the events keep them (constructScript, bardScript) and stop the
     scripts by them (a local id from another machine's post could stop an unrelated script before). DummyBlocked
     takes a shared script's group, not the shown one; a script that is not shared stops no shared one
     (KillLocalScripts). Outside the turns (a LOCKSTEP game's start and day end) they stand, as the animals.
   - The others are each machine's display: the interiors' location, shop and harvest scripts, the cutscenes, the
     camera flights, the effects (also those shared code starts: geb_bauen, geb_upgrade, upgrade2, befoerdern,
     Hausbrand, the chimneys, the cannon's, the fog), the town's windmill (the scene's enter event). They step per
     tick under the frame's mask 0x200 and the shown group as before, outside the turns per frame as before, and draw
     from the presentation generator (`rng_PresState`), not rand(). They create and move bodies in interiors and
     cutscene scenes only. Not checked: the market's MARKTMENSCH1 (Locations/Markt/enter_MARKT.esc), should a machine
     show the market in the town's scene.
   A `#singlestep` script now runs a statement per tick (some 71 a second) where it ran one per frame; the scripts
   wait for walks, animations and Sleep, so they look the same. ch.c `ch_Order` ties equal names by the order of
   creation (`ch_Birth`): the figures of one script share a name ("hausbau_char_1") and take slots in another order on
   each machine. netsum's pos holds the town's figures (bodies of no character, cart or animal, by name and creation,
   up to 64) and, in its last row, the shared scripts' count and generators.
   Measured: the scripted run agrees, every message relayed, 89 + 37 lines as expected; pos differs in 1841 of 2861
   minutes, the first at year 1 06:01 (4d: 2223 of 2879 from year 0 16:57): the whole first day agrees, figures and
   up to 10 shared scripts included. The cause left: the day end, outside the turns, where the frames move the town's
   bodies by each machine's own time (step 3); with no body moving outside the turns (a measurement only) pos agrees
   in all 2040 minutes up to year 1 23:00, where that run stood in the second day end (a council session waits for
   its walks). Paced with `--frame-sleep 1=30` (120 minutes): agrees, pos agrees in all 119 minutes, with a shared
   script and its figures from 07:12. pos stays out of the total until the day end's bodies run alike. Single
   player (DIRECTSTART AUTOPLAY, traced): the construction's scripts walk their workers, place the site's objects
   (the event went on to the builders' Hausbau_2.esc) and the chimneys' effects run.
   Decided (2026-12-23, replacing "the per-tick step runs only inside the turns" above): the day end and the start
   get turns too. The day end's council sessions walk their characters, and outside the turns each machine moved
   them by its own time, so the town's positions parted at the first day end; the server sends turns through the
   day end and the start as during the day, and every body moves per tick alike there (step 5b).
   5b done: the server's turns go on while its clock stands (the lockstep clock above): the day end's minute brings
   a turn of `turn_ticks` without a minute (`CMSYS_TURN_IDLE`), and such turns follow, acknowledged and paced as the
   minutes' (session.zig `idleTurn`), until the ready gate, which is now checked where the next turn is due (all
   END_ROUNDs relayed, no SYNC held: `startClock`, the next minute's time and first turn). The game enters the turns
   once, when its town is loaded (netrec.c `netrec_EnterTurns`, main.c main_GameLoop before the rounds' first
   frame), with its budget used up: its first `TURN_DONE` tells the server, which sends the start's first turn once
   every game's is in; the lobby and the loading stay outside, on each machine's timer (a machine still loading
   sends nothing and is waited for). `CMSYS_DAY_END` no longer ends the budget or a turn. So in a LOCKSTEP game every
   tick from the town's first frame on, the start's, the days' and the day ends', is a turn's tick and runs its
   step: the bodies, the animals and the shared scripts move per tick alike on every machine there too, and the
   frames' own-time paths (`d3_ObjectsByTick` 0, `evt_StepLocal`, the animals standing) serve only the lobby and
   the loading, before the town (single player and NOLOCKSTEP had no turns then and stepped every tick).
   The waits that now fall inside the turns draw frames: the cm_Await* waits (amt.c, cmscene.c: the elections, the
   council sessions at the day start) by themselves; the polls converted, with the frames of the sync waits around
   them (sv.h `SV_FRAME_ROUND_WAIT`, sv_NetworkSyncWait's `SV_FRAME_ROUND | SV_FRAME_SYNC`): main.c main_EndRound's
   weather, the day end's half hours (`cm_SendTime`), the elections' party (`cm_SendNewParty`), f3gm.c
   gm_SendDayIncomes, gm_PartnerStep's and gm_PopulationStep's new characters, he.c he_TopUpCharMoney and
   `HE_SEND_FOUNDER`, hmt.c hmt_FillCouncils, gs.c gv_SendCrimes, grave.c gv_GraveyardTurn, hst.c
   hst_YearlyHistory's seed. The master's day steps (main_BeginPlayerRound: ten `sv_PumpNet(); Sleep(100)`, a tenth
   of a second each for the answers to its sends to come in before the next step reads them) wait for those answers
   inside the turns (main.c `main_DayStep`, cm.c `cm_AwaitSent`: the last send's answer, which comes after all
   before it; a turn each, paced about as long as the sleep). The pumps between bursts of sends (f3gm.c's
   gm_NetMsgCount, main_SettleRound's) only send inside the turns (cm.c `cm_PumpSends`): their answers come with
   the next turn anyway, and a poll there takes no ticks. Player-visible: the day end's sequence and screens are
   as before; where it polled it draws the sync wait's frames; everyone waits for the slowest machine there too.
   Measured: the scripted run agrees in two of three runs, every message relayed, 89 + 37 lines as expected, the
   detector lists no site for either player; pos differs in 688 of 2855 minutes from year 2 08:08 and in 2323 of
   2873 from year 0 15:11 (step 5: 1841 of 2861 from year 1 06:01): the day ends agree, the first two in the one,
   the start and the first in the other. The third run differed at year 2 11:20 in the objects of building 53, the
   town's transport building (type 68), which holds every cart on its way, for twenty minutes: older than this step.
   The guard patrol event (0xa6, he_PostEventA6) is posted by the master to its own player, so only the master's
   machine has it (traced: 183 runs on the host, none on the client), and its step counts a patrolling cart's
   `cart.patrolWait` up in place, with no message (he_c.c he_PatrolStep): a cart with a route waiting at its first
   point then has another count on the master. Open (step 6, he_RunQuickList's and the events' shared branches;
   Open issues, above). Later traced (hardening): not this difference's cause, as no cart in the run has a route.
   Paced with `--frame-sleep 1=30` (1500 minutes, a day end of some 11 s): agrees, pos in all 1473 minutes.
   Recorded (1500 minutes, unpaced): agrees, pos in all 1485 minutes; both replays faithful, their logs agree.
   The causes left in
   the scripted runs, both outside the day end: a body's height alone (year 2 08:08, a script's figure standing
   still; 11:31 a character): the walks put a body on the ground by the terrain mesh at its tile's level of detail
   (ch.c `ch_PlaceOnGround` and the walks, d3_fl.c `map_Pick` with lod 1), which follows this machine's camera; and
   a character back in the town after four hours inside (year 0 15:11): one machine put it at the door it had come
   out of at 10:32, the other at its place of 06:29, the start, as the building it left is loaded on one machine
   only (local display, step 4). pos stays out of the total.
   5c done: the town's positions come from shared state only, and pos is in the total.
   - The height: the walks put a body on the ground by the finest terrain mesh everywhere (ch.h `CH_GROUND_LOD`,
     map_Pick's lod 0, in ch_PlaceOnGround, ch_FollowGround and ch_PlaceTransport), and a walk's arrival places a body
     by its own scene (chwalk.c, `!ch_InTown`), not by the scene this machine shows.
   - The town's walk map: the construction rebuilds it (`CMSYS_REBUILD_HMAP`, d3sm_Build), stamping the scene's
     objects. d3sm_ShadowCB now brings a stamped object's world matrix up to date (src/tl/d3_sm.c): the carts and the
     flags (transient 1) kept the matrix of when this machine last drew them, so the map, and the bodies' heights on
     it, differed. A construction stage is now shown, and its active copy asks for the rebuild, whatever the machine
     shows (he_b.c he_RunConstruction); the original did both only with the town on screen, and the parts shown
     are the parts stamped.
   - The re-entry: a character's room in a building (sv.c sv_MoveToGroup's body move: group, script group, scene) was
     changed in place by code that runs on one machine (the windows in lc.c, ai.c ai_SendJobOrders, the allocs of the
     one-machine events: study, harvest, healing, the graves, the recipes), so a later exit left by another building's
     door there. These now send the move (sv.c `sv_SendToGroup`: messages 0x30 and 0x2f, as for hired workers;
     he.c `he_MoveToGroup` picks it by `HE_OPT_ONE_MACHINE`), and every machine moves the body alike.
   - The guard patrol (he_c.c he_PatrolStep): its wait count goes by a field send, like the route index beside it,
     not in place on the master. Its other writes are the event's own (exSlot, he_PatrolBuilding) or already sent.
   Player-visible: a body far from the camera may stand slightly off the coarser ground drawn there; a building's
   stage is current when the town comes back on screen; a moved character fades and walks in its room as a hired
   worker does. Measured: the scripted run (pos in the total) agrees in
   four of four runs (2852 and 2872 minutes in the last two), every message relayed, 89 + 37 lines as expected, the
   detector lists no site; before the walk map fix about every second run differed at year 2 08:13 in a cart's
   height. Paced with `--frame-sleep 1=30` (1500 minutes): agrees in all 1472 minutes, pos included.
   Left: interior walks and fades take ticks only where the interior is loaded (dropped or at once elsewhere), so a
   character leaving a building may come back to the town at another tick on a machine that shows that interior;
   not seen in these runs (Open issues, above).
6. Parties, fight, cannon shots in the tick; the wind in the minute step; `he_RunQuickList`'s shared branches.
   6 done (in part; the parties and the fight's sharing between machines are open, below):
   - The cannon balls (gv.c `gv_UpdateEffects`) fly in `sv_SimTick`, gated as the animals (a round, or a LOCKSTEP
     game's turns). A ball steps once per tick of d3_Time already (shot.c ai_StepShot), but it landed, exploded and
     sent its damage (gv_ExplodeShot: message 0x4f or the level's field delta, from the firing machine) at the frame
     after; now at its landing tick on every machine.
   - The wind (shot.c `ai_UpdateWind`) moves in the minute step (cm.c `cm_ExTime`), not per frame; a load sets the
     wind's effect record from the loaded state (ls.c ls_FixupAfterLoad), and the load's weather setup (sv.c
     sv_SetupWeather, reroll 0) keeps the saved wind: the original drew a new one there from each machine's rand()
     (and negated the loaded wind rose). The wind travels in the shot's message (ai_InitShot copies it), so only the
     firing machine reads it; netsum's glob row holds its angle and scale (in the total).
   - The fight (cmfight.c `cm_FightTick`, by `sv_SimTick` while `cm_FightLoop` runs, `cm_FightTicking`, and is not
     paused): the poison (`cm_PoisonStep`, every `CM_POISON_TICKS`, which a frame that took several ticks skipped),
     the fighters turning to their partners (`cm_TurnFighters`: a quarter of the angle per tick, it was per frame)
     and the bombs (`cm_UpdateBombs`, `cm_UpdateGrenades`: they exploded at the frame after their time, their damage
     drawn from the fight's generator cm_Random between other draws). The shadow dagger's fade, the damage numbers,
     the portraits and the clicks stay in the loop's frames.
   - `he_RunQuickList` (per frame, the event bar's events): traced every handler. All but two of its kinds are
     one-machine events (flags 9, HE_OPT_ONE_MACHINE): their decisions (rand(), the clicks) go out by messages, so
     the frame only sets the turn they go in, as a player's input does. The two on every machine, HE_EFFEKT (a
     particle emitter) and HE_TREFFEN_SZENE (the fog script), are presentation. Fixed, as seam B: the feast
     invitation (he_person.c he_RunFeastInvitation) freed a declining guest of the feast (HE_FEST, on every machine)
     in place on the guest's machine and posted the invitation instead of the feast (`he_SendFeastGuestGone` posts
     the feast); the protection-money question (he_RunProtectionAsk) wrote the answer and due clock of the shared
     event in place before its post (`he_SendProtectionAnswer` posts a copy).
   - The cutscene's `cm_SpeedFactor = 0.6`: done in 4a (ch_SceneSpeedFactor slows only bodies outside the town).
   Player-visible: the poison takes its points every 4.9 s as meant (it was skipped at some frame rates); fighters
   turn at the same speed whatever the frame rate (faster than at a low one); a ball explodes up to a frame earlier;
   after a load the wind is the saved one (the rain's drift keeps its direction); a declined feast invitation frees
   the guest's place for the host too.
   Measured: the scripted run agrees in all 2852 minutes before the two he_person.c fixes and in all 2865 after
   them (wind included), every message relayed, 89 + 37 lines as expected, the detector lists no site. Paced with
   `--frame-sleep 1=30` (1500 minutes): agrees in all 1473 minutes. A game in full screen elsewhere on the machine
   keeps netsim's games from getting a Direct3D device ("screen: no Direct3D device"; Open issues, above). None of
   these runs has a fight or a cannon shot (netsum does not cover them yet).
   Open:
   - The parties (cmscene.c `cm_UpdateParties`, per frame) are each machine's own records by the original's design:
     the owner postpones a party in place, a non-member drops it at its time (cm_ClearParty), a member keeps it
     until its cutscene ends, the master sets an ownerless party's host to its own player, and he_c.c
     he_RunMessageBox sets `done` in place. Its decisions read only the clock (minutes) and message state, so the
     frame count does not change them; it cannot run in the tick, as it starts the cutscene (frames). But shared
     handlers read a party's existence (he_c.c he_RunAmbush stage 3, the raids, the kill, he_person.c's raid and
     gathering, the gang's cm_FindPartyOfKind) and see it gone on one machine and running on another. A shared
     lifetime (the party ends by a message from the machine that ran it, nobody drops it in place): decided
     (2026-12-23), a step of its own (done, 6b below).
   - The fight between machines: a fight runs on its members' machines only; the bombs' and blows' damage is taken
     in place (AICHAR.v024, cm_CheckDeath's health) on each of them by cm_Random, of which the owner draws more
     (the poison, cm_RunCutOrders); cm_GiveFightOrders (every member machine, for the computers) draws rand() and
     writes AICHAR.formation (in the netsum) in place; the AI orders' period follows the frames (cmorders.c).
     Decided (2026-12-23): every machine draws the same numbers (not the owner deciding and sending); a test setup
     that forces a fight first (done, 6c below).
   - From the handler trace, not changed (player-visible or the original's): the protection money is paid twice
     (he_RunProtectionAsk's pay and he_RunProtection's stage 3 both send it); the ransom demand's stage 3 posts its
     own record, not the kidnapping's (the kidnapping ends by itself at its next run, with its news); grave.c's
     message handlers gv_ExtendGrave / gv_SetGraveHolder skip on the owner's machine (`ai_PlayerChar`) and pay in the
     receiving machine's currency. Decided (2026-12-23): fix all three. Done (6d below): the first two fixed; the
     graves' is no bug (their `ai_PlayerChar` is the town's character, `ai_OwnPlayer` the home town's slot, the same
     on every machine).
   6b done: the parties' shared lifetime. A party record (G28REC, cm_Parties_arr) is alike on every machine at every
   message point: it comes by a message (0x27, as before) and every change of it goes as one, applied by every machine
   at its turn; nobody drops or changes it in place. The writes found and their fixes:
   - The ownerless party's host (cmscene.c cm_UpdateParties, the master's own player, in place on the master): the
     master sends the master change (0x65, as cm_CheckMaster's) and the party waits for its answer (`CM_CHECK_ADOPT`).
   - The owner's postponements (CM_READY_AGAIN 5 minutes, CM_READY_LATER 30, from 22 o'clock 9 hours more): a new
     system message `CMSYS_PARTY_POSTPONE` {party, the new time}, awaited (`CM_CHECK_POSTPONE`).
   - The end: the original dropped a party where it was not run at its time and where it ran at its cutscene's end,
     each machine at its own frame. Now one machine sends `CMSYS_PARTY_END` once it is done with it (ran it or does
     not run it): the host's while the host is a player's character in the game (not `cm_LeftPlayerId`), else the
     master's, single player its own (cmscene.c `cm_EndsParty`, alike everywhere). The end clears the members' links
     back to it (AICHAR.partyId) and the record, as the cancel (0x58) does (`cm_EndParty`, its handler's body now).
     Every other machine done with it keeps the record (`CM_CHECK_DONE`) until the end arrives; one whose host
     leaves takes the master's end then. A failed kind check's cancel (0x58, as before) is awaited the same way
     (`CM_CHECK_ENDED`): the owner asked and sent the notes again at every frame until it arrived.
   - The pending parties (flags 1: the elections' council session, main.c, run by ai_RunPendingParties at the round's
     start on every machine, dropped there in place): run and done the same way; the host's machine ends them.
   - The cutscene's writes to its record (flags 4 and 0x40, the window, the council session's and the fight's
     members, the single player run's members gone): it runs on a copy (cmscene.c `cm_RunParty`, cm_RunRecord), so
     the record can end while a member's cutscene still runs; the member changes and the host change that arrive
     meanwhile are applied to the copy too (`cm_RunningCopy`), as the original's run saw them in its record.
   - A machine that still owed a run when the end came (its frames without the party update, a dialog open, while the
     host ran and ended it) runs it from a copy kept then (`cm_OwedParties`), as the original ran it from its own
     record after the others had dropped theirs.
   - he_c.c he_RunMessageBox: `done` stays this machine's own (whether it runs the cutscene: the invitation's yes);
     a shared `done` would run every member's cutscene on every machine. Single player's no removed the member in
     place; it now sends the leave (0x2a) as the network game's. A click on the party's place when the party has
     ended no longer reads a null record.
   - main.c main_ReplaceFigure (no writer of main_ReplaceFigureOn, so not reached): cancels by message.
   The readers (he_c.c he_RunAmbush stage 3, the raids, the kill; he_person.c's raid and gathering; the gang's
   cm_FindPartyOfKind; sv.c's dying status; he_RunMessageBox) read only the shared record. cm_UpdateParties stays
   per frame: it starts the cutscenes, which run frames, and its shared decisions read the clock and the records,
   which change at message points only, and go out as messages; no frame takes other ticks for it, so no paced run.
   netsum: a table `party` (by record: id, kind, host, thing, time, flags, state, members, seed, the kind's data from
   +0x7c; `done` and `window` local), in the total.
   Player-visible: the take-over and a postponement act a turn later (some 110 ms); a non-member's record lasts until
   the host's cutscene ends, as the member's did; a member of a party whose host did not run it is free for the next
   party (the original left AICHAR.partyId set there, so its owner's ready check took the member out of later
   parties, and a network quicksave found the player in a party); a cutscene goes on to its end if its party is
   cancelled meanwhile (the original's record was cleared under it).
   Measured: the scripted run agrees (2852 minutes, party in the total, every message relayed, 89 + 37 lines as
   expected, no detector site); its two parties (year 2 06:32 .. 09:13, by the script's timing the duel, and 14:36 ..
   14:52) live and end in the same minutes on both machines. Single player (the test words of item 7, TIMESCALE=10)
   runs through the day end and its elections into the next day.
   Left: a connection lost without its leave (no `CMSYS_PLAYER_LEFT`) leaves its host's parties to nobody until it is
   known; the other machines' games go on. A save taken between a party's run and its end keeps the record, and a load
   asks its owner again (`state` is not saved). Both in Open issues (above).
   6c done: the fight between machines. Every machine that runs the fight (its members') runs it alike: from the same
   tick, with the fight's generator (cm_Random, seeded with the party's seed) drawn in the same order at the same ticks.
   - The start: each member's fight loop sends a new system message `CMSYS_FIGHT_READY` {party, its character}; the
     simulation (cmfight.c `cm_Sim`) runs from the tick after the last human member's arrived (by the party record,
     whose leavers every machine drops alike), seeds the generator and counts its own clock. The original's loop
     started on each machine at its own frame after its own intro and start dialog.
   - The step (`cm_FightStep`, by cm_FightTick per tick, after the characters, not while paused): the computers'
     orders (cm_GiveFightOrders, first after 0x1a4 - 0x15e ticks, then every 0x1a4, the original's timer calls, which
     followed the frames), the winner check, every member's orders (cm_RunCutOrders, the owner's only before), the
     poison (per 0x46 ticks of the clock, its damage taken on every machine, the owner's message gone), the turn,
     the bombs and grenades. The end: a winner, or the clock at the countdown (cm_SceneDuration periods of 0x46);
     the loop closes when it sees it (`CM_FIGHT_OVER`). The countdown shown is the clock's.
   - Its draws: the hit rolls of cm_RunCutOrders and cm_Attack (util_Random before: the local generator) and the
     orders' draw of cm_GiveFightOrders (util_RandomF) come from the fight's generator; the presentation's (the intro
     music, the ambience, the shouts) from the presentation's (rng_PresRandom), so a frame draws none of the fight's.
   - Its writes: the step's messages (the orders' entries 0x4a / 0x4b, the walks 0x4e, the commands 0x55) are made
     on every machine and applied at the step's end in their order (cm.c `cm_FightQueue`, `cm_FightFlush`); a walk
     is the sender's (the original's the owner's) everywhere. The strike-back and the bomb's step away run on every
     machine (the owner's only before), without their wait for the slot (`orderSlot`, its answer came at another
     frame on each machine); the AICHAR.fought marks go out from the owner (`CM_FIGHT_SENDER`). A blow that lands
     once the fight is over does nothing more. cm_RunCutOrders' state 3 read its order uninitialized: cleared.
   - The player's input: his orders (the clicks, cm_OrderAttack .. cm_OrderConquer) go as messages (0x4a), applied at
     the turn; the frame's view of the record is a copy (single player's record was the one its orders wrote). The
     pause goes as `CMSYS_FIGHT_PAUSE`. A member who settles in the start dialog (bribe, the right click) settles it
     on every machine of the fight (`cm_FightSettledByAny`); the original's loop ended on his machine alone.
   - AUTOPLAY: the start dialog fights (the text), the loop orders each idle fighter of its side to attack its
     nearest enemy (`cm_AutoFight`, at most once per 0x46 ticks).
   - Test setup: the testplayer's `FIGHT <k>` (testplay.c tp_Fight) starts a fight party (kind 3, as the attack
     parties) against player k: the town guards attack, led from the own residence, the workers of k's building with
     the most of them defend; p0.txt and sp.txt fight at 07:35 (from 08:05); p1.txt's dialog commands moved to 15:10,
     after it.
   netsum: a table `fight` (`f`: the simulation's party, phase, clock, next orders, generator, winner, pause, a hash
   of each member record's orders; per fighter health, v024, formation, ware, fled, action, position and yaw),
   not in the total, its count `nfight` in the summary line; netsum-diff weighs it where both machines run the fight.
   Player-visible: the fight starts when the last member's loop does (the first one sees the field still for the
   other's intro and start dialog); orders and the pause act a turn later (some 110 ms); the computers' orders come
   at the simulation's period, not the frames'; a non-member sees the result when the host's cutscene ends, as
   before.
   Measured: the scripted run agrees (2850 minutes, the fight table 134 minutes alike on both, every message relayed,
   90 + 37 lines as expected, no detector site, 2 min 15 s); its fight ends with the same winner at the same tick on
   both machines. The outcome differs from run to run (the autoplay's orders leave at the frames): in one of three
   the office column of p0.txt's year 1 DEPOSE then had no holder (expected issued, got skipped). The paced run
   (`--pace --timescale 1 --frame-sleep 1=30`, 330 minutes, 4 min 40 s) agrees with the fight from 08:25 to 11:02
   (158 minutes in the table), its winner at the same tick on both. Single player (TESTPLAYER=sp.txt, TIMESCALE=10)
   fights it: the autoplay's orders arrive, fighters fall on both sides, the fight ends (twice by a winner, once at
   the countdown); the clock stands during the fight, as before, so its minutes have no fight rows.
   Left: the end dialog's loot (cm_FightEndDialog, cm_LootStock's cm_Random) runs on each member's machine after the
   fight; a machine that is no member but the party's host (flags 2) resolves the fight quickly (cm_SkipEvents) by its
   own draws, as before; the start dialog's bribe and escort rolls (cm_FightStartDialog, util_Random) are the
   settler's machine's own, only their result goes to the others (its record's answer). Done (6d below): the end
   dialog draws from the fight's generator at its last tick; the non-member host does not occur (its ready check
   hands the party to a member); the start dialog's rolls stay the settler's (decided).
   6d done: the original's handler bugs and the fight's end.
   - The protection money (he_person.c): the asked player's pay button (he_RunProtectionAsk) set the building's flag
     0x100, moved the money and counted it in the collector's home building, and the protection event's stage 3
     (he_RunProtection, on its active copy) did all of it again: the owner paid twice and the home counted it twice.
     The button now posts the answer only and stage 3 pays, as it does for a computer's building.
   - The ransom demand (he_c.c he_RunRansomDemand): its stage 3 (a computer victim paid) posted its own record, a
     one-machine event it then freed, so the post found no event (cm_ExSetHE's "He not found"). It now ends the
     kidnapping (the ransom event 0x3d, stage -1), as the escape does (crimewin.c ai_HostageEscape). The kidnapping, an
     event of the round's start, is freed at the next round's start, as before; its own end's news ("is free", 0x19da)
     went to the victim, here never a player's character, so no one saw it; its second walk home and the guild's
     hostage set in place to the victim and sent back to -1 are gone. A player's payment (stage 1) leaves stage 3 out,
     in the original too (its stage 3 overwritten by -1, as the binary has it): that kidnapping ends itself with its
     news, unchanged.
   - The graves (grave.c gv_ExtendGrave, gv_SetGraveHolder; the other orders' handlers alike): no bug. `ai_PlayerChar`
     is the town's character "STADT" (the owner test refuses the town's graveyard) and `ai_OwnPlayer` the home town's
     goods slot, whose money every price is in; both are the same on every machine (saved, uploaded), so every
     machine applies the order alike. The trace took them for the local player (their names); the comments had been
     corrected (2026-12-21). Unchanged.
   - The fight's end (cmfight.c): the end dialog's draws (cm_FightEndDialog: the loot's money share and goods counts,
     the computer's outcome, the damage to a taken building) come from the fight's generator as the simulation's last
     tick left it, on a copy (`cm_EndRandom`, `cm_Sim.endRng`). Each outcome's dialog runs on one machine (the
     attacking player's; the defending player's against a computer; the fight owner's sends), which sends its result
     as before; what it draws no longer depends on that machine's frames, the computer's outcome no longer on its
     util_Random, and the fight's generator stays alike after the fight on every machine of it (netsum's fight row).
     The weapon loss (cm_FightWeaponLoss, util_Random) stays the fight owner's draw, its result sent.
   - The non-member host's quick way (cm_RunFight with cm_SkipEvents): traced, unchanged. The party's ready check
     before its time (cmscene.c cm_CutsceneReady, cm_CheckMaster) makes a member the host where the host is none: the
     first human member, else the last computer member. So a fight with a human member runs on its members' machines
     with a member as its owner (the health back, the sends), and a fight between computers' sides gets a computer
     host, whose fight no machine runs: it is not fought (the original's too; the raid or attack waiting for it goes on
     once the party ends). The quick way is left for a host with no member to hand it to, on that one machine, whose
     every result goes out by its messages (gm_AddHealth's field values and death, the weapon loss, cm_LootStock /
     cm_LootCarts), so every machine takes it alike.
   - Test: the test player's `HOSTFIGHT <a> <d>` (testplay.c tp_SendFight: FIGHT's party between two other player
     characters, the player its host only); p0.txt's year 1 11:00 (a computer against player 1: the ready check makes
     player 1 the host, its machine alone runs the fight) and 13:00 (two computers: a computer host, run nowhere).
     DEPOSE picks the k-th office of the column in AMT_OFFICE_HELD, as the order refuses another
     (ai_DismissOfficeAsk): the flaky line of 6c (year 1 09:30) found the column's first other office open or
     contested after the elections, which differ from run to run. No line for the protection money, the ransom or the
     graves: each needs a profession's building and an event that a player answers in its window (no command of the
     test player's), or a lease that runs out after years.
   Player-visible: the protection money is paid once, at stage 3's run, a minute after the click; the end dialog's
   loot and the computer's outcome are other draws of the same kind.
   Measured: the scripted run agrees (2872 minutes, every message relayed, 92 + 37 lines as expected, no detector
   site, 2 min 46 s); its FIGHT runs on both machines; the first HOSTFIGHT's party has player 1 for its host from its
   ready check and runs on player 1's machine alone (fight table there only), the second's a computer and runs
   nowhere, its record ending at the same minute on both; DEPOSE picked office 17 in both runs. Single player
   (TESTPLAYER=sp.txt, TIMESCALE=10) fights its FIGHT to the countdown, shows the end and runs through the day end.
   None of these runs pays protection money or a ransom or extends a grave, and their fights' end dialogs draw no
   loot (the mountain pass takes none). No paced run (the ticks a frame takes are unchanged).
   Left: a fight between computers' sides is not fought (above); whether it should be decided by the quick way, as
   cm_RunFight's code for it suggests the designers meant, is open; decided 2026-12-24: kept. The weapon loss stays
   the owner's own draw (Open issues, above).
7. Single player's minute in the tick.
   7 done, with the order's item 3 in part (single player in turns; not yet on the session core): from the town loaded
   (main_GameLoop's netrec_EnterTurns) to the game's end (main_EndGame, netrec.c `netrec_LeaveTurns`), a single
   player game runs the network game's path with turns of its own, unless `NOLOCKSTEP` (then its old clock, as
   before; both gone since item 4). Decided (2026-12-23, for a playable result soon): the turns are made in netrec.c,
   not by the session core in process. The core's protocol (the hello, the lobby, the upload, the ready gate, the SYNC
   barrier, the day end's master, the speed levels) is a network game's, and the game would have to run online for it,
   which switches some 34 offline branches (`NET_ONLINE()`: the pause, the menus' pause, the save, the day end's
   question, the speed slider): player-visible. What single player shares now is the game's half: the budget of ticks,
   the hold (`netrec_Held` / `netrec_Run`), `CMSYS_TURN`, the minute's `CMMSG_TIME` through cm_ExTime, the frames' waits
   (cm_AwaitSlot draws frames inside the turns), the per-tick steps.
   - The turns (netrec.c `nr_SoloTurns`): the turn used up (a sync's `nr_TurnDone`), the next one goes into the
     receive list at once, behind the sends made so far (`cm_FlushSendQueue`: offline they go straight into the
     receive list), as the server's would after a `TURN_DONE`. Paced it carries the ticks the timer counted beyond
     the last turn (the frame's cap at most; 0 above 71 frames a second), so a message runs at the next frame's turn,
     as the original ran it at its next frame; `UNPACED` one tick.
   - The minute: the clock's ticks (d3_Time moving, so not while paused, and only while sv.c `sv_ClockRunning`: the
     clock function on, before 23:00 or in the tutorial) count at the speed of each tick (`sv_ClockSeconds`,
     sv_UpdateClock's step: `(speed * 0.00625 + 0.5) * main_ClockScale` game seconds per `SV_CLOCK_TICKS` ticks), so
     a minute takes the wall time it took and a speed change (the keys, the options, the advance to the day end)
     acts at once. A turn ends where its minute does; the next starts with the minute's `CMMSG_TIME`, made into the
     clock's next minute when it runs (`netrec_Run`), so a `CMSYS_CLOCK` or the night's times before it are kept.
     sv_UpdateClock and sv_RunFrame's own time send stand meanwhile (`netrec_Solo`).
   - A poll (cm_ReceiveMessages without a connection, `netrec_SoloPoll`) takes the timer's ticks too and makes the
     next turn, its steps owed to the next frame as before: no other machine waits, so the offline loops that poll
     for their own message (the day's first clock, the night's times in main_GameLoop) go on as they did; the
     detector of the polls without a frame is off.
   - The pause (tb_Paused: the options menu, ai_PauseGame, the focus, the events' and the tutorial's pauses) runs
     no steps and counts no minute; the turns go on, their ticks move tb_Calls (the 2D fades, the key repeat), and
     messages sent while paused run at them.
   - Test words: `DIRECTLOAD=<name>` (main.c) loads Gamedata\Saves\<name>.SAV as the load window does, without the
     menus (a test of a load, as DIRECTSTART of a new game); the test player's QUICKSAVE saves a single player game
     (testplay.c tp_Quicksave). An unattended single player game, from zig-out/run:
     `reguildx.exe DIRECTWINDOW MINIMIZED MULTI DIRECTSTART AUTOPLAY NOSOUND NETTRACE NETSUM=sp
     TESTPLAYER=../../tests/testplay/sp.txt TIMESCALE=10 NODRAW=3` (its log SP-p0.log, a line per minute; the trace
     nettrace-<pid>.log), then `DIRECTLOAD=QUICKSAVE` in place of DIRECTSTART; it runs until stopped.
   Player-visible: an input runs at the next frame's turn, as before (the test player's commands applied 3 to 8 ms
   after their issue at TIMESCALE 10); a minute's step runs once per game minute (the original's ran once per clock
   update, about a second of wall time, which moved the clock 50 to 150 game seconds by the speed, a minute and 40
   at the default 80); the seconds of the clock stay 0; the master's day steps wait a turn each instead of a tenth of
   a second (main_DayStep), so the day end is shorter; the animals and the cannon balls step at the day end too
   (sv_SimTick's gate, netrec_Budgeted); after a stall longer than NR_CATCHUP_MS the clock does not catch up the
   time lost (the original's timer count did, up to 8 ticks a frame); messages run while paused (above).
   Measured (DIRECTSTART AUTOPLAY, TIMESCALE=10, speed 80): 16.9 game minutes a second (the formula's 596 ms a
   minute at TIMESCALE 1), through the day end into the next day; the quicksave written at 10:00 and loaded by
   DIRECTLOAD, which ran on from 10:01 through its day end. The old path (HEAD, the same words) stands at year 1
   06:00 in two runs (unattended, older than this step; not traced); in turns it goes on. The scripted network run
   agrees (2873 minutes, every message relayed, 89 + 37 lines as expected, no detector site); paced with
   `--frame-sleep 1=30` (1500 minutes): agrees in all 1473 minutes, no detector site.
   Left: the session core in process (the order's item 3: the ordering and the record and replay shared with a
   network game, a replay of single player); the turns are not recorded; the old path and the
   offline branches stayed until item 4 (done). The turns of their own were replaced by the session core in process (the
   in-process transport, below); the stand at year 1 06:00 was the history dialog of the year end (hst.c
   hst_LastYearDialog), which waits for a click that AUTOPLAY did not give: the old path shows it too, and it hung
   there; the turns of their own skipped it.
8. Saves: a saved tick counter; the stamps in saved records (`retryAt`, `reaperClock`) rebased on load.
   8 done: the game's tick (tb.h `tb_GameTicks`): the ticks of the turns (tb.c tb_Run, while `netrec_Budgeted`), 0 at
   a game's start (main_StartGame), written at the end of a full save (ls.c `ls_WriteGameTicks`: the tag `RGXTICK1`
   and the tick, after the routes) and taken from there by a load (`ls_ReadGameTicks`). Every machine takes the same
   ticks inside the turns and a network load reads the same save on every machine, so it is alike everywhere (netsum's
   glob row `gameTick`, in the total). The stamps of the time base found in what ls.c saves:
   - The action queue (ch_Queue): a walk's `retryAt`, a fade's start (`CHACT_FSTART`), a wait's start (action 0x3b's
     args[1]). The load restarts every action already (count 0, `retryAt` -1, the path dropped: the original's
     ls_ReadSceneRecords), so nothing is stamped across a load: a walk replans at once, a fade or a wait runs its whole
     time again (a few seconds at most). Left as the original's.
   - The reaper's `reaperClock` (he_person.c, a quick-list event, moved per frame): the flight's step is the time since
     its last move. It counts the game's tick; the object is not saved and is made again after a load at its saved
     place (he_CreateReaper), which now keeps the saved clock, so the flight goes on as without the load; the original
     restarted the clock there (the step after a load moved nothing).
   - The fire's `burnVoiceAt` (he_c.c he_RunBurn: the owner's "Brand_Zerstoert" voice, 0x20d ticks apart) counted
     tb_Calls, which begins anew with each process: a fire loaded in a younger process than the saving one stayed
     silent until this one had run as long. Now the game's tick.
   - Not saved, so nothing to rebase: the cannon balls' effect times (gv.c sets them at the load), the thunder, the
     fades of ch_Fades, the tutorial's times, the animals (anm_Clock), the scripts (evt_TickClock; since the
     hardening a shared script's clock is the game's tick, which the save keeps).
   Compatibility: the version stays 0x1005a. The original and the port's earlier builds stop reading after the routes,
   so they load a new save and leave the block unread (their d3_Time / tb_Calls then meet the tick's stamps: the
   reaper's first step and the fire's voice may be off once). A save without the block (the original's, a city file,
   the port's before) loads at tick 0 with its reapers' clocks and fires' voices at 0.
   Also, for a loaded game to start alike everywhere:
   - The characters' tick key (sv.c sv_NextTickKey) adds the game's ticks since the minute's first, not its calls: a
     frame's own-time path outside the turns (a loaded game's sync waits at the save's minute) added each machine's
     frame count. It begins afresh at a game's start (`sv_ResetTickKey`): a game loaded at the minute this process's
     last game stood in counted on from that game's steps.
   - The builders' and the bard's script ids (constructScript, bardScript) are dropped at the load (ls.c
     ls_ReadEventTables): scripts are not saved and the shared ids count anew in each game (evt_Share), so a saved id
     could name another shared script, which the construction's end then stopped. The builders' script now starts
     again at the construction's next stage after a load (the original's stale id kept it away); the bard's restarted
     already.
   Checked, alike on every machine after a network load: the shared generator (seeded 0, init_JoinNetworkGame),
   anm_Clock and the animals (anm_Alloc), evt_SharedStarts. Not alike: evt_TickClock (every step since the process
   began, the menus' too); the shared scripts compare it only with their own wait's start, alike, but a script's GetTime
   reads it whole (the scripts in the archives not checked). Resolved in the hardening: evt_Clock reads tb_GameTicks.
   Not kept by a save (left): the minute's tick position (a loaded game runs the save's minute from its first tick, at
   most a game minute again), the shared generator's state and rand() (the draws after a load differ from the
   continued game's, as in the original). Resolved in the Foundations (above), with the network load test.
   Player-visible: after a load the reaper flies on from where it was; a fire's voice is heard after a load; a
   construction's builders come back after a load. Measured: single player (the test words of item 7, TIMESCALE=10),
   with a reaper posted at 07:00 for the test (not kept): the quicksave at 10:00 holds tick 10284; the loaded game
   (DIRECTLOAD=QUICKSAVE) goes on from 10284 and its reaper from the saved place, tick for tick as the continued game
   (positions equal at 10285, 10293, 10301); a save of the original's format (GILDE_SAVEGAME_2) loads and runs. The
   scripted network run agrees (2847 minutes, gameTick in the total, every message relayed, 89 + 37 lines as
   expected, no detector site); no paced run (the ticks a frame takes are unchanged).
   Left: netsim cannot load a save (no network load check). Resolved in the Foundations: `netsim --load NAME`.

Done when, within a paced run whose machines draw at different frame rates, the netsum logs agree, positions
included (pos is in the total since step 5c). Reached for the runs above; the phases after the order (the end state,
above) go on from here. The jitter mode (Foundations) gives the same check unpaced.
