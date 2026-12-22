# A Zig server: decisions

The plan for replacing server.dll with Zig, as decided on 2026-12-22. All six steps are done: the server is Zig
(src/zig/server/), linked into reguildx.exe; there is no server.dll, and the C server is deleted (its code is in the
history before step 5). Single player is to run on the same session core (below).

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
the day end, several human players on one PC (hotseat), and the start (the lobby's join, upload and net flags, in
process or shortened for one player, a saved game's load included).

The order, after seam C (below):
1. Lockstep for play in multiplayer (done, below): the next minute once every game is done with the last and its
   wall time has passed; the window's input under the game's time base; everyone waits for the slowest machine.
2. The in-process transport: single player on the session core, with a pause.
3. The wall-clock path (the server's tick by wall time, NOLOCKSTEP / --no-lockstep) and the offline branches
   deleted.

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
   - the relay: the sender's echo keeps `idx`, the others get `idx = -1`, and `sender` is the slot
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

Decided 2026-12-22 as a test and replay mode; since step 1 of the order above the clock of every network game (the
server's wall clock only with `NOLOCKSTEP` on the command line, every game's; the host's server reads it too). With
the server's clock on wall time, every game spun its frames until the next minute came (some 26000 frames a minute
under NODRAW), and how many frames a minute got, and where in them the other players' messages landed, depended on
the machine's speed. Two ways to run it: paced, as played, and `UNPACED`, the tests' (tools/netsim.zig above
`--timescale 1`; `--pace` / `--no-pace`).

- **The server** ticks the next minute once every connection has sent `CMSYS_MINUTE_DONE` for the last one and,
  paced, the minute's wall time (cm_SpeedTicks at the speed level, over TIMESCALE) has passed: everyone waits for the
  slowest machine. The minutes keep their schedule while on time; a minute that comes a whole minute late (a machine
  kept it) is not caught up, the next is due a minute after it. Unpaced, the minutes come as fast as the games
  acknowledge them. The kind is consumed, never relayed; it is noted when the relay reaches it, so a held group
  delays it as it delays the messages before it. The tick waits while any SYNC is held, and comes at the end of the
  step, after that step's relay. The ready gate (the start, the day end) ticks as before, without acknowledgements.
- **The game's time base** runs on the game's thread from the connection on (netrec's clocked mode, tb_Deferred) to
  its close (net_Close, netrec_Closed: the timer runs it again, so a later single player game is as before). While
  the clock runs (from a `CMMSG_TIME` received to a `CMSYS_DAY_END` received) a minute is a budget of time base
  ticks, the wall clock's count: the minute's ms at the speed level received last (cm_SpeedTicks) over the tick's
  14 ms, the remainders carried. Paced, every sync (a frame's event pump, a poll) takes the timer's ticks up to the
  budget, so d3_Time moves with the wall clock as before and stands when the budget is used up; the ticks that come
  while the game waits for the next minute, up to NR_CATCHUP_MS, are taken after it, so a round trip of the
  acknowledgement that long costs the clock nothing. Unpaced, each frame takes one tick, so a minute has the same
  frames on every machine at any speed. The budget counts ticks (tb_Calls), not d3_Time, which an event's pause
  (tb_Paused) or tb_Slow holds back: those stand for the machine alone, as on the wall clock, and the minutes go on.
- **The wait:** the first sync that finds the budget used queues the acknowledgement (after the minute's own sends,
  in the send queue's order). Paced, a frame then waits on the socket at most NR_WAIT_MS and goes on: it is drawn
  and takes the window's input while the clock stands. Unpaced, it waits until a message comes. While the budget is
  used up every frame polls the network (sv_RunFrame), so that a message a SYNC waits for is run though d3_Time
  stands. Sends made while waiting belong to the next minute.
- **The input:** a paced game takes the window's input: the input is the machine's own, what it changes in the game
  leaves the machine as messages, and the checksum logs compare what they apply. A record, a replay and an unpaced
  game leave it out (netrec_InputOff): a replay has no input to give, and a background window's cursor would steer
  the hover picks of a test's game.
- **Not budgeted:** before the first minute and in the day end the server waits for the games (their END_ROUND), so
  their ticks are the timer's, scaled by TIMESCALE as before.
- **Record and replay:** the recording holds the ticks taken at each sync ('T'): the unpaced budget's follow from the
  messages, the paced ones, the day end's and the start's are the timer's. A replay runs with its recording's
  NOLOCKSTEP / UNPACED (tools/netreplay.zig passes them on) and waits where the recording waited (its polls until
  the next message are the recorded ones). NODRAW draws a frame once every NR_DRAW_TICKS of d3_Time while the time
  base is the game thread's, so that a replay draws the frames its recording drew.
- **Measured** (the scripted 2-player run of 2900 minutes): unpaced 74 s against 116 s at TIMESCALE 20 on the wall
  clock. A budgeted minute costs some 17 ms: its 55 frames at about 0.3 ms each (a replay's profile: 58 % the 3D
  world's collection and clipping, which NODRAW=3 still runs), the wait for the next minute about 1 ms. Paced at
  TIMESCALE 1, a game minute takes 773 ms of wall time against the default speed's 770 (2 players on one PC).
- **Open:** lockstep fixes the minute's boundary, not where in a minute another player's message lands (it comes
  when the other machine sent it); a script line that depends on that can come out by timing. The mode is each
  command line's: a game with NOLOCKSTEP under a lockstep server never acknowledges, and the server waits for it.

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
  `cm_IsDayMaster()` (the day's master, or offline, for the day end's steps), and ai.h's local AI gates
  (`ai_IsLocalMaster`, `ai_IsLocalJob`, `ai_IsLocalWorker`, `ai_CanAct`). Writes in place of a send: the field or
  record itself, `gv_Bury` (a grave order 0), the office message's `amt_ExecuteOfficeMessage`, and money through
  `sim_MoveBuildingMoney` (pcmd.h, Zig's `World.moveMoney`). A passive copy whose run falls on a local draw or on
  its own clock runs at another point of the message order on each machine: what it would send goes from the active
  copy, never in place and never as a `he_Notice`, which counts an event id.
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
