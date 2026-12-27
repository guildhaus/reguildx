# The network game: how it works

How the lockstep game works. Every game, single player included, is a session: the session orders the messages and
relays them; every machine applies them at the same tick and computes the rest itself.

## The server

The server is Zig (src/zig/server/), linked into reguildx.exe and run as a thread in the host's process
(include/srv.h `srv_Start` / `srv_Stop`). The host connects to it over UDP like any other player. When the host's
game ends, the server stops, and the other games end too.

- frame.zig: the wire records (the G17MSG header, at most 0x91 bytes on the wire) and the one message size table.
  The game's `cm_MessageSize`, `cm_SpeedTicks` and `cm_SpeedTick` are its exports, so game and server cannot disagree.
  The server accepts a message only at its type's exact size.
- session.zig: the session core. It has no sockets and does not read the clock: events go in, per-connection output
  comes out. It runs the lobby, the save upload, the start flags and the ready gate, the SYNC barrier, the turns, the
  speed, the day end and its master, and it holds groups. Every rule has a unit test.
- shell.zig: the socket, the links, the UDP announce, the loop and the trace `nettrace-server-<pid>.log`. Its
  `drops:` lines are what netsim checks.
- link.zig: the game stream's reliable link (below); client.zig: the game's end of it (include/lnk.h).
- portmap.zig and upnp.zig: the router's forwarding of the game port while the server runs (below, playing over
  the internet).
- sdl.zig: the SDL3 and SDL3_net functions the server and the game's link use.

**The transport.** The game (net.c, udp.c) and the server use SDL3_net (build.zig.zon's MinGW package; SDL3_net.dll
ships next to SDL3.dll). The game stream is UDP on the game's port: the server has one datagram socket there, IPv4
and IPv6; each game has one on a port of the system's choice. On it every connection is a link (link.zig), which
makes the two byte streams reliable and ordered as deterministic lockstep over UDP sends its inputs:
- A packet is a head of 28 bytes (the protocol's mark "RGXL" and version, the kind, the data's length, the
  connection's nonce, the ack, the data's stream offset, the sender's stamp and the echo) and at most 1172 bytes of
  the stream, 1200 in all, below any path's MTU.
- While the unacknowledged bytes fit one packet (the game's messages), every packet carries all of them, from the
  oldest, and the count of bytes received (the ack); it goes again every tick (`resend_ms`) until the ack comes. A
  lost packet is covered by the next one, a tick later.
- A backlog beyond one packet (a new game's city fan-out and the host's upload of it) goes in packets cut at fixed
  stream offsets, at most a window of 16 in flight; the rest follows as the acks come. Each packet goes once, and
  again only when its ack is overdue: the round trip's estimate and four times its deviation, at least a tick more
  (`overdue_margin_ms`), at most a second. Bytes written behind a packet already sent go alone. The window is the
  only limit on a link's rate (no congestion control): about 190 KB/s per joiner at a round trip of 100 ms.
- The round trip comes from the stamps: each packet carries the sender's ms and echoes the stamp of the packet that
  last moved its received stream on, so an ack that moves the stream on is a sample of the copy that arrived,
  whatever went again (RFC 6298's smoothed mean and deviation, 200 ms before the first sample).
- The receiver takes a packet's bytes from the next one its stream needs. A packet that starts beyond it (an earlier
  one was lost) is kept, up to 16, until the gap is filled; one that ends before it (a duplicate) adds nothing. So
  the bytes are handed on once and in order, and the framing reads them as from a stream.
- A side sends at once when bytes are written, the ack alone when a packet with bytes came, and a keepalive every
  `keepalive_ms` otherwise.
- The game connects with a connect packet carrying a nonce it draws, again every 250 ms, until the server's first
  packet of that nonce answers (within net.c's `NET_CONNECT_MS`). The server takes a connect from a new peer
  (address, port, nonce) into the slot the session gives and leaves it unanswered while it gives none. A packet of
  another nonce or protocol is not the connection's; a data packet the server cannot place is answered with a close.
- A close packet ends the connection; a flushed close (a refusal, the leaver's own LEAVE) first waits up to a second
  for the peer's ack of what was written. A link that hears nothing for `timeout_ms` (5 s) is lost: the server makes
  it a loss (`Loss.silent`) and the session goes on as for a closed one (`CMSYS_PLAYER_LEFT_LOST`); the game's
  net_Recv reports the lost connection.

The session sees only whole messages: a link with no room for the next message holds back the queue as a full socket
would. The game's end has a thread of its own (client.zig) that pumps the link every `pump_ms`, so that it
acknowledges, resends and keeps alive whatever the game's thread does; the game's sends go out at once from its own
thread. The server pumps its links while the session sleeps. netsim's `--loss`, `--latency` and `--latency-spread`
lose and delay the server's datagrams both ways (shell.zig `Impair`). At each change of the session's phase the
server's trace has a `link` line per connection: its datagrams and bytes sent and received so far and its round
trip, so that the upload's and the fan-out's cost and rate show.

The server announces its game record by UDP to 255.255.255.255 on port 12345 (`UDP_PORT`), once per `announce_ms`;
the menu's search (udp.c `udp_FindServers`) listens there on IPv4. A join by address (the search window's direct join,
IP= on the command line) asks the server itself: a query packet (no connection, a nonce of its own) on the game
port, again every 250 ms, which the server answers with an info packet of the last announcement's record while the
lobby takes players (client.zig `lnk_Query`, shell.zig `answerQuery`; main.c `main_FindDirectGame`). Only when no
answer comes within 20 s does the game scan the LAN's announcements once and take the one of the host's address and
the game port (the record's `NETHDR.port`), else the only one on that port: two games hosted on one PC announce from
one address. The scan lists a server per address and port (udp.c `udp_FindServers`). The server
thread is an SDL thread. Its clock is SDL_GetTicks, and it sleeps with SDL_DelayNS (a high-resolution timer) in
slices of `pump_ms`, so that `srv_Stop` waits at most one slice. SDL3_net is started and ended on the game's thread
only: by `net_Connect` / `net_Close`, `udp_Init` / `udp_Exit`, each search, and `srv_Start` / `srv_Stop`.
- solo.zig: the in-process transport for single player (below). srv_c.zig: the exports for the game.

The server keeps no game state. It orders messages and relays them: the sender's echo keeps its `idx`, the others
get `idx = -1`, and `sender` is the player index (session.zig `Conn.index`, the index CMSYS_NET_PLAYER gave). It is
not the connection slot. A failing connection drops only itself. The port is the game's `[Network] Port`.

**Playing over the internet.** A joiner types the host's address as "host", "host:port" or "[IPv6]:port"
(address.zig; the port is the game's own when it names none) and joins by address as above: the game stream and the
query need only the game port, UDP, to reach the host. The host's router forwards it:
- While the server runs, a thread of its own (upnp.zig, on miniupnpc, built from build.zig.zon's source and linked
  in) asks the router by UPnP IGD: the search (2 s, on the default route's interface), the router's internet address
  (GetExternalIPAddress), then AddPortMapping of the game port's UDP to this PC with a lease of 3600 s and the
  description "reguildx". The external port is the game port, or the next of 8 when another PC holds it (718); a
  router of permanent forwardings only (725) gets one without a lease. The lease is renewed at half its time; a
  renewal the router refuses forwards again. srv_Stop removes the forwarding (DeletePortMapping) and waits for the
  thread; a crashed game's forwarding ends with its lease.
- The steps (portmap.zig `Mapper`) have unit tests on a test router; `zig build upnp -- [port [description URL]]`
  runs them against this PC's router (or a test router's description) and confirms the router lists the forwarding
  and then no more.
- The host's lobby shows the outcome below the city (lobby.c `lobby_ShowForward`, srv.h `srv_PortMap`): the internet
  address and port to give the others, or why there is none (no UPnP router, a refusal with the router's error, a
  router whose own internet address is private), with notes in the chat on what to do: forward UDP on the game port
  to this PC by hand. The forwarding's lines ("upnp: ...") go into the network trace and the error log when the game's
  thread next reads its status.
- `[Network] UPnP=0` in game.INI, or NOUPNP on the command line, leaves the router alone (netsim's host has NOUPNP:
  its games are killed at the end, and a forwarding would stay until its lease ends).
- Nothing gets through a router whose own internet address is private (carrier-grade NAT, DS-Lite's IPv4, a second
  router): there is no relay or NAT traversal.

**The version check** (src/zig/ver.zig, include/ver.h): the hello (G17HELLOMSG) carries a build hash (Wyhash of the
running exe's bytes) and a data hash (the files every machine's simulation reads: `data\A_Geb.dat`, `A_Obj.dat`,
ai_method_addon.ini, alchemy_data.ini, `gamedata\ai\*.dfn`, scripts.bin, groups.bin, scenes.bin and their overlays;
run from the install, each from the own `reguildx\Resources` where it is there, else the install's, as the vfs reads
them). A release's players have the same exe, so the same build hash. The server answers a hello whose hashes
differ from the host's with `CM_HELLO_OTHER_VERSION` and closes the connection; the joining game says why. Single
player checks nothing.

**Game flags**: TESTSETUP on the host's command line goes to every machine in CMSYS_NET_PLAYER's arg 1
(`CM_GAME_TEST_SETUPS`). Single player's session reads its own command line; a replay takes it from the recording.

## The lockstep clock

**Turns.** The server splits each game minute into turns of about `turn_ticks` (2) ticks of 14 ms (`TB_TICK_MS`).
At the default speed a minute has 55 ticks in 28 turns, about 28 ms each. A frame runs on across the turns its game
holds already, up to `TB_FRAME_TICKS` (8) ticks (the game's side, below), so the turn's length sets neither a
frame's ticks nor a frame rate the game needs; each turn costs a `CMSYS_TURN` to every game and a TURN_DONE from
each. A turn is `CMSYS_TURN` {ticks, index, count, lookahead}; a minute's first turn follows its `CMMSG_TIME`. A
game sends `CMSYS_TURN_DONE` for each turn it has used up; its first one, before any turn, says that its town is
loaded.

The server keeps L turns in flight beyond the one the games need next, the lookahead: turn k + 1 + L is sent once
every TURN_DONE of turn k has arrived and, when paced, once its share of the minute's wall time is at most L turns
away (`turn_ticks` ticks each). Turns 1 to L + 1 go once every game has its town. The host's `[Network] Lookahead` in
game.INI sets it in ms (frame.zig `lookahead_default_ms`: 112; at least `lookahead_min_ms`: 56, at most
`lookahead_max_ms`: 1000), rounded up to whole turns (`lookaheadTurns`: 112 ms are 4 turns); LOOKAHEAD=<ms> on the
host's command line goes before it, and the server's trace names L ("the turns: ..."). Single player's session has
none (below).
- Stall-free while L turns cover the round trip and a frame: a game holds the next turn when it has used one. A
  longer delay makes every game wait for the slowest machine, but only while it lasts.
- An input made during turn k runs before turn k + 1 + L: L turns later than without a lookahead (below).
- Without a turn in flight a game would run each turn in one frame and then stand, even without a network delay, and
  a round trip longer than the lookahead slows the game down: hence the minimum, which covers a LAN's round trip and
  a frame.
- Unpaced, turns come as fast as the games acknowledge them.
- Paced, a minute that starts late is not caught up, nor is an idle turn a whole turn late. After such a stall the
  turns go as the TURN_DONEs come, the next L within their lead again.

**The fixed message order.** A message a connection sends after its k-th TURN_DONE belongs to its batch k: its game
runs turn k then. The server holds it (`Conn.held`) until every live connection has sent its (k+1)-th TURN_DONE and
turn k + L has gone. Then the batch goes out by slot, each connection's in its own order, right before turn
k + L + 1 (session.zig `release`, `turnDue`). The batches and the turns alternate, so the stream's order follows from
the games' messages alone, not from the network's or the pacing's timing. A group keeps the batch of its outermost
GROUP_BEGIN. The server reads SYNC, END_ROUND, SPEED and single player's TIME and CLOCK at the release, not on
arrival. Not held: TURN_DONE, the messages the server consumes (STATE_HASH, SOLO_CLOCK) and batch 0 (the loading).
A connection's held messages are limited like its receive queue (CM_RX_RECORDS).

So every machine runs every message at the same tick, in the same order. An input made during turn k runs once
turn k + L is used up, at the start of turn k + L + 1; one made while a game waits for its next turn goes with the
batch of that turn.

**Barriers.** A turn waits only while a SYNC barrier is complete (released at the next step). It does not wait while
a sync is still missing, because the missing sync may be a game's answer to a message that only a turn runs. The
answers go to every game right after the batch that completed the barrier, before the next turn; the turns already
in flight run meanwhile.

**Idle turns.** While the clock stands (the start, the day end), turns go on without a minute: `CMSYS_TURN`
{`turn_ticks`, count since the stop, `CMSYS_TURN_IDLE`} (session.zig `idleTurn`), acknowledged, paced and kept in
flight like the minutes' turns. The day end's minute (`CMMSG_TIME`, then `CMSYS_DAY_END`) brings the first idle turn.
At the start, the first idle turns come once every game has loaded its town and sent its first TURN_DONE (netrec.c
`netrec_EnterTurns`). The ready gate (every END_ROUND relayed, no SYNC held) is checked when the next turn is due,
after the batch before it; then the clock starts. So what a turn is (idle or a minute's) follows from the batches
before it alone.

**The game's side** (netrec.c). From `netrec_EnterTurns` until the connection closes, the game's time is a budget of
ticks: the turns' ticks. While the budget has ticks left, cm_ExecCommands runs nothing (`netrec_Held`). Once the budget
is used up, it runs the messages up to the next turn, if that turn has arrived, and the turn adds its ticks
(`netrec_Run`); the turns received later wait in the receive queue with their batches. Paced, a frame takes the timer's
ticks up to the budget, and ticks that come while waiting (up to the catch-up limit) are taken after the wait. With
turns in flight (every turn tells the lookahead, `CMSYS_TURN_LOOKAHEAD`) the clock stands instead while the game waits
for a turn not yet received, the first one too: ticks taken after such a wait would use up the turns it holds ahead, and
it would wait at every turn from then on. Unpaced, a frame takes one tick, so every machine runs the same frames per
minute. The first sync that finds the budget used up queues the TURN_DONE, one per turn. When the next turn is received
already (the lookahead), the same frame runs it (sv.c `sv_RunFrame` polls while the budget is used up). Otherwise,
paced, a frame waits at most `NR_WAIT_MS` and is drawn anyway (at FPS='s rate until its slot); unpaced, it waits for a
message. A message ends the wait at once. While the game window is minimised or hidden (netsim's games), a paced frame
whose budget has ticks left but finds none counted waits for the timer's next tick or the window's input, `NR_WAIT_MS`
at most (`netrec_AwaitTick`): with turns in hand nothing else holds it, and such a window's present does not wait for
the display, so it would run thousands of frames a second. A shown window's present waits for the display and draws
at its rate, above the ticks' (about 71 a second).

**A frame across turns.** With a lookahead the frame goes on into the turn it ran (netrec.c `netrec_NextTurn`): it
takes that turn's ticks, the timer's up to `TB_FRAME_TICKS` in all (unpaced: those its one tick or its JITTER pattern
left), queues its TURN_DONE when they use it up, polls, runs the next turn's messages if that turn is received, and so
on. So a frame takes 1 to 8 ticks whatever the turn's length, and a slow frame catches up the turns it holds instead of
waiting a frame for each.
- The order is that of frames that each run one turn: a turn's messages (sv_RunFrame's poll, the place they run
  between two frames) before its ticks, and every message at the same tick on every machine.
- A message's handler that draws frames itself (a dialog, a scene's wait, an own message's wait) ends the frame's
  turns: the frames it drew took their own ticks (`netrec_Frame` names the frame whose sync came last). An answer to
  an own message ends them too, so that a wait for it (cm_Await*, its frame returning to the waiting loop) goes on
  before the next turn's ticks.
- Single player's session has no lookahead: its turns come one per TURN_DONE and carry the wall time's ticks. Paced,
  the frame goes on into the turn its poll brought, which holds the ticks due by then; unpaced, its frames run one
  turn each.
- A recording holds each such sync's ticks like a frame's; the replay goes on into the next turn at the same points.

The frames' report in the trace ("netrec: frames by ticks taken: ...", netsim prints it) counts the frames by the ticks
they took and a network game's waits for a turn not yet received of a tick or more, their ms and the longest (single
player's frames wait for each turn its clock gives: none counted). Outside the turns (the lobby, the loading) messages
run on arrival and ticks come from the timer. There a minimised or hidden window's frame waits for the timer's next
tick or the window's input (`netrec_AwaitTick`), and a loop that waits for a message, polling without sending, waits
for the connection's next message (cm.c `cm_ReceiveMessages`, `netrec_AwaitMessage`), `NR_WAIT_MS` at most each: a
minimised window's lobby and loading would otherwise spin a core at hundreds of thousands of polls a second. A record
holds the polls that ran, and a replay does not wait.

**Waits for an own message.** An answer to a message sent during turn k comes before turn k + L + 1, so a wait lasts
the rest of the turn and L turns more. Inside the turns a poll takes no ticks. A wait draws frames instead (cm.c
`cm_AwaitSlot`, `cm_AwaitGroup`, `cm_AwaitStep`, `cm_AwaitSent`; the frame masks `SV_FRAME_WAIT`,
`SV_FRAME_ROUND | SV_FRAME_SYNC`, a scene's `CM_SCENE_FRAME`). A loop that polls without drawing a frame would wait
forever. The detector stops the game after `NR_UNFRAMED_LIMIT` such polls in a row and names the site ("netrec:
stopped: ..."); netsim fails the run. A frame's own poll is marked (`netrec_FramePoll`) and does not count. The
master's day steps wait L + 1 turns each (main.c `main_DayStep`, `cm_AwaitSent`), and so do the day's two barriers;
the pumps between bursts of sends only send (`cm_PumpSends`).

**Input.** A paced game reads the window's input. Unpaced games, recordings and replays do not (`netrec_InputOff`).

Rules:
- Shared code runs only at a message point: a message's handler, the minute step (cm.c `cm_ExTime`) or a tick's step.
- Never poll for an answer inside the turns; draw frames (cm_Await*) or continue in stages when the answer arrives
  (the `exSlot` pattern).

## Single player: the in-process transport

Single player is a one-player session in the game's process (src/zig/server/solo.zig, session.zig `initSolo`).
main_GameLoop connects with net.c `net_ConnectSolo` (socket `NET_SOLO_SOCKET`, so `NET_ONLINE()` holds). Sends,
receives and waits go to `srv_SoloSend` / `srv_SoloRecv` / `srv_SoloWait`. There is no lobby and no socket. Message
order, holds, turns, the day end and its master, and recording are the same as in a network game, without a
lookahead: there is no round trip to cover, and an input runs at the next frame's turn.

- **The clock** follows the game's settings. netrec.c reports them before a TURN_DONE when they change
  (`CMSYS_SOLO_CLOCK`): the game seconds per clock update (sv.c `sv_ClockSeconds`, 0 while the clock stands:
  `tb_Paused`, a scene, a cutscene, the day end; sv.c `sv_ClockRunning`), `SV_CLOCK_TICKS`, and whether the day
  ends at 23:00 (not in the tutorial). The session (`Solo`, `soloTurn`) counts ticks at that rate and sends
  `CMMSG_TIME` when a minute is complete. A paced turn carries the ticks whose wall time has passed (at most
  `TB_FRAME_TICKS`; a stall beyond `solo_catchup_ms` is dropped); an unpaced turn carries one tick. While the clock
  stands, turns are idle.
- Paced, the session's turns are the game's clock: a frame takes their ticks as they come, not the timer's counts,
  whose phase is not the session's. The session makes a turn when the game polls or waits once a tick is due: a
  hidden window's frame waits for it (netrec.c `nr_Wait`, `NR_WAIT_MS` at most); a frame that blends (FPS=, a shown
  window) does not, it waits for its slot or the display and takes the turn at its poll.
- The session tells each turn the minute's clock units (`CMSYS_TURN_UNITS`, `CMSYS_TURN_SECONDS`), so a save knows
  its place in the minute. A loaded game sends its `CMSYS_CLOCK` with `CMSYS_CLOCK_UNITS` and an END_ROUND, and the
  session resumes there (`Solo.resume_units`).
- At 23:00 the session sends `CMSYS_DAY_END`. The night block of main_GameLoop is single player's.
- Pause, menus and focus loss set `tb_Paused`: no minutes, idle turns go on, messages still run.
- `GAME_SOLO()` (f3gm.h: no `GAME_NETWORK`) names the rules where single player differs on purpose. A single player
  game sets `ai_NumPlayers` to 1.
- A path without a connection exists only for the engine's start (its hello answers itself) and the menus.

## The fixed sim tick

All simulation runs in ticks, the same ticks on every machine. A frame reads input, runs the ticks that are due
(tb.c `tb_Run`, at most `TB_FRAME_TICKS` = 8) and draws the last tick's state. Per tick: `tb_Tick`, then
`sv_SimTick`, which steps, in order: the scene objects' root motion (`d3_StepObjects`), the animals (`anm_Update`),
the scripts (`evt_StepTick`), the characters' walks (`ch_UpdatePositions`, `ch_Update`), the cannon balls
(`gv_UpdateEffects`) and the fight (`cm_FightTick`). It saves and restores the global query cursors (`GMQUERIES`)
around this. A frame animates only textures by time, and the camera.

The camera is each machine's own and moves by the frame's time, not by the ticks: its flight (the shown camera's
path, `d3_StepCamera` from sv_RunFrame, not while `tb_Paused`; every other object's path steps per tick), the
scroll's speed (`sv_ScrollCamera`) and the height's easing (`sv_EaseCameraHeight`, a fifteenth of the way per tick of
time). The frame's time is on the wall clock where the ticks follow it (paced, not a replay: `netrec_WallClock`),
else the ticks taken, at most `TB_CAMERA_TICKS` (tb.c `tb_FrameClock`, `tb_ClockTicks`). A flight's place takes the
fraction of its time too, so a frame between two ticks moves it. Nothing shared reads the camera: the culling, the
level of detail, the sounds, the picking and the player's camera record (saved, not hashed) are presentation.

The blend clock (tb.c `tb_FrameAlpha`, src/zig/drawclock.zig): each frame computes `tb_Alpha`, the share of the way
from the last step to the next on the wall clock. The timer counts on its own thread, at 14 ms multiples of its start
on the performance counter (a high-resolution waitable timer, src/sdl3/sdl3_time.c), so its counts come evenly, a
minimised window's too. It stamps each count (`tb_CountQpc`); the last step was due
the counts not yet taken (`netrec_Owed`: `tb_Pending` and the paced carry) and those taken or dropped without a step
(`tb_SinceStep`: a paused clock, a wait for a turn) before the last stamp. Paced single player's ticks are its
session's turns': the stamp is when the last turn's last tick was due on the session's clock (`srv_SoloDue`), and the
ticks not yet taken are those of the turns run. It never goes back within one step, so it
holds at 1 while the clock stands. It is 1 unless the frame blends (`netrec_Blends`: paced inside the turns, not a
replay, a shown window or FPS=). It is presentation only: the simulation never reads it.

Each object keeps its transform from before the step that last moved it (`D3OBJECT.drawPrev`, src/zig/drawprev.zig),
for the frames between two ticks. `sv_SimTick` brackets each step (`d3draw_BeginStep`, `d3draw_EndStep`). The first
write of an object's place, offset, angles or scene in a step (the setters `d3_SetObjectPos`, `d3_SetObject078`,
`d3_SetObjectRot`, a scene move, `d3_DrawCapture` before a direct write) copies the values before it and the step
(`stamp`). A write outside a step, the object's creation (`d3_InitObject`, a clone's too) and its showing
(`d3if_Show`) place it at once (`snap`), and later writes in that step take nothing. Draw-only: the simulation never
reads them.

The drawn transform (tl/d3_engine.c `d3_DrawObjectCB`, src/zig/drawblend.zig): a mesh drawn while `tb_Alpha` is
below 1 whose chain (the mesh and its parents) holds an object the last step moved is drawn between its two tick
states. Such an object's place and offset go alpha of the way from `drawPrev`, its angles the shorter way round; the
world matrix is composed through the parents as `d3_MatToWorld` does, each blended or at its tick, into
`D3MESH.drawWorld`, and `cameraMatrix` is made from it. An object is drawn at its tick when its stamp is not the last
step's, it was placed at once (`snap`), its scene changed, or its place moved more than `max_move` (16 units) along
the ground in the step: walkers, animals and carts go at most 4.5 units a step, the builders 6.2 (DRAWLOG); a climb
onto a raised floor, which eases up by a quarter of the height a step, is drawn along its way. A mesh drawn so is made
anew every frame, and once more at its tick when it stops. `worldMatrix`, `pos`, `matrix`, the level of detail and
the surface stay the tick's. Between two drawings `cameraMatrix` is the last drawing's until the object's next write.
The shadows take the drawn world (tl/d3s.c through `d3_DrawnWorld` and `d3_DrawnPoint`), and a blended frame
projects a blended object's shadow anew; the mirror reflects the drawn worlds too (tl/d3_mir.c). The screen's readers
(picking `d3_GetBounds`, the screen boxes of d3_interface.c, the band selection of sv.c) take `cameraMatrix` as the
last drawing drew it (`d3_DrawnMatrix`): a click hits what is shown, and the command it makes carries no matrix.
A vertex animation (a walk, a gesture) is drawn between its ticks too: each step saves every slot's phase before it
(`D3MESH.animPrev`: the animation, the key frames, the sub-frame and its fraction; tl/d3_anim.c `d3anim_TickObject`),
and a frame below 1 draws the phase alpha of the way from it to the tick's, within the key frame segment or on into the
next (`d3anim_DrawPhase`, from `d3anim_WriteVerts`). Another animation, another direction, a segment further on or a
phase that goes back (a loop's restart, a new start) is drawn at the tick. The slots themselves, which the
simulation reads (an animation's end, the root motion), stay the tick's.
`[Gfx] Interpolate=0` in game.INI draws every object at its tick.

In a session game, a tick runs its step only inside the turns (`netrec_SimTicks`). Outside them (the lobby, the
loading) the frames move bodies by their own time and the shared steps stand. The game's tick `tb_GameTicks` counts
the turns' ticks since the game's start; the save keeps it.

The walks:
- The characters step in name order, ties broken by creation (`ch_Order`, `ch_Birth`), not by list slot.
- Random walks draw from a hash of the character's name and the tick (`ch_TickKey`, sv.c `sv_NextTickKey`).
- A body is placed on the finest terrain mesh everywhere (`CH_GROUND_LOD`), not the camera's level of detail.
- A new cart starts 70 units behind its body's place (ch.c `ch_AttachTransport`), taken from the body's position,
  offset and pivot, not from the body's matrix, whose translation row only a drawing or another world update fills.
- Obstacles are the characters that are not hidden (`ch_Obstacle`), not what the camera shows.
- A path search marks the walkers around it in the town's map and then writes the saved ground back
  (`ch_RestoreGround`). That save is the town's map as last built (ch.c `ch_SaveTownGround`: the town's setup,
  `CMSYS_REBUILD_HMAP`), not a save taken when the shown scene changes.
- A walk message names its scene by a key (f3init.c `init_SceneKey` / `init_SceneSlot`), not by a slot.
- A character's room moves by message (sv.c `sv_SendToGroup`: 0x30 and 0x2f), so every machine moves the body.
- The cutscene's speed factor slows only bodies outside the town.

Positions inside buildings are each machine's display: an interior is loaded only where it is shown. Shared logic
must never read them. netsum's `pos` covers the town only.

The idle animation of a body in the shown interior (ch.c `ch_StartIdle`, where the last drawing did not cull it) is
each machine's presentation: it plays in a slot of the mesh beside the body's own, without root motion, is not the
body's `slot` and ends before the body's own animations start (`CHARACTER.idle`).

A character's portrait: `AICHAR.picture` is its head record's (f3gm.c `gm_ChooseHeadIcon`), shared. The head a body
shows in an interior is the body's own (`CHARACTER.portrait`, `gm_ShowHeadIcon`), and windows draw that one when there
is one (`gm_Portrait`).

The weather and wind: main.c `main_EndRound` rolls the day's weather once, in place on every machine, rand() seeded
from simrng's state (read, not drawn). Readers
use `sv_RainLevel`, `sv_SnowLevel`, `sv_HasRain`, `sv_HasSnow`, never the particle emitters. The carts' speed is set
for every transport in the minute step (he_c.c `he_UpdateCartSpeeds`). The wind moves in the minute step.

The scripts: shared scripts (evt.h `evt_Share`: the construction's Hausbau.esc and Hausbau_2.esc, the bard's
barde_create.esc and what they start) step in every tick whatever the screen. They are ordered by id, their ids
count above `EVT_SHARED_IDS` alike on every machine, their clock is `tb_GameTicks` (`evt_Clock`) and each has its
own generator. All other scripts (interiors, cutscenes, effects, camera) are each machine's display: they step under
the frame's mask, draw from the presentation generator and move bodies only in interiors and cutscene scenes.

The animals (anm.c) are shared: town only, stepped per tick, with their own generator and step count (`anm_Clock`).
A network game always uses the highest detail's 32. They are not saved.

Rules:
- Nothing shared runs per frame or reads frame time, the camera, the shown scene or presentation state.
- A tick's step runs the same on every machine regardless of how many ticks a frame takes. The jitter run checks
  this.

## Saves

- `RGXTICK1` at the end of a full save (ls.c `ls_WriteGameTicks` / `ls_ReadGameTicks`): `tb_GameTicks`. Time stamps
  in saved records count this tick (the reaper's `reaperClock`, the fire's `burnVoiceAt`).
- `RGXSTAT1` after it, length first (a later version appends, an older reader skips the rest): simrng's state,
  rand()'s state, `ai_nSeedMission`, the animals' generator and clocks, single player's place in its minute, the AI's
  streams, `ai_HomeChars`, whether the day's town routines are due and the sex of the applicants' next new applicant
  (amt.c `amt_Flip`). A save without it loads with simrng seeded 0, the streams unseeded and the homes taken from
  the netId share; one whose block ends before a part's stream (`AI_PART_EVENTS`'s) loads with that stream unseeded,
  one before the routines' mark with none due, one before the applicants' sex with it drawn.
- A load takes the copy marks off the records of the shared event kinds (he.c `he_ShareLoadedEvents`). A town
  simulation's record or the graveyard workers' that has them is a machine's own copy, which each machine's save held
  under its own id: the load drops it and, after the streams, makes the town's one (`he_RemakeLoadedTownSims`, the
  shared events, the graveyards' events). An older save's plunder offer 0x8b or grave lease offer 0x92 at the stage 0
  asks as the question until its end (`he_ShareLoadedOffer`). So it
  does with a human's own event that has them (the shared events, a human's own events), each machine's save holding
  its player's only; single player's one machine held every human's and keeps them, but for the master exam's
  announcement 0x25 and the journeyman 0x4a, whose records the port reads otherwise. After the streams every human
  still playing gets the checks he has none of (`he_MakeLoadedHumanEvents`). A network game's copies of the day's
  routines are dropped too and made anew after the streams (`he_RemakeLoadedTownDay`): the routine's "sent to work"
  marks, which only the day master's routine set, cleared, the market supervisor trading from the load's minute on.
  The population, the bard and the walks, made by message with one id everywhere, keep their records. A network
  game's town's and history's events that have them are dropped (a fire, its burnings and the storm end, the
  history's questions go unasked): each was one machine's record or followed its machine's own draws and frames;
  the plague, whose copies took every change from its active copy's posts, keeps its record. So do the town's daily
  affairs, as the town's records (an alchemist's day keeps its alchemist): a council's passive copy that its first
  post had not reached takes the due its active copy's alloc gave it (he_council.c `he_ShareLoadedCouncil`), the
  applicants' creation slots, which no load keeps, are let go. An election's award 0xa5 that has them is dropped in
  every game: the original's was one machine's, without the event bar's listing its question's window needs.
- A load runs the event bar's records' handlers once to show their windows again (ls.c `ls_FixupAfterLoad`), but a
  shared kind's: its question's window opens per frame.
- The save format version stays 0x1005a; the original reads up to the routes and ignores the blocks.
- The upgrade effect's mark (flags13 0xa0 of an object) lives in f3init.c's table (`init_MarkUpgrade`) while the
  game runs. The save writes it into flags13 as the original did, and a load moves it back out.
- A load restarts every walk and action, the animals and the scripts. Each machine of a network game loads its own
  save (`Gamedata\network\<name>[-<SAVETAG>].SAV`).

## The generators

- **simrng** (src/zig/simrng.zig, PCG32): the simulation's shared generator. Single player's seed travels as
  `CMSYS_GAME_SEED` (SEED= or the clock). A network game starts it at 0 on every machine while the city loads,
  then takes the host's seed from the mission mode message (cm.c); a loaded game takes the saved state.
- **The AI's streams** (simrng.zig `AiStreams`, simrng.h `simrng_Ai*`): one PCG32 stream per part (`AI_PART_ROUND`,
  `AI_PART_CHARS`, `AI_PART_MASTERS`, `AI_PART_EVENTS`), each seeded at its first `ai_SharedBegin` from simrng's
  state. The state is read, not drawn. Inside a region, rand() and util_Random* draw from the part's stream (rng.c
  `rng_StreamBegin`).
- **Scope generators** (rng.c `rng_ScopeBegin`): the animals' (`anm_RngBegin`) and each shared script's, seeded from
  simrng's state (read, not drawn), so neither simrng nor rand() moves.
- **The fight's generator** `cm_Random`, seeded with the party's seed (below).
- **The presentation generator** (`rng_PresState`, `rng_PresRandom`): display scripts, a fight's sounds.
- **rand()**: each machine's own. A handler that seeds it first (hire, creation, raise dead, crime) and the weather's
  roll draw alike everywhere. Everything else on rand() (events' active copies, windows, 3D presentation) is local.

Rules: a shared draw never comes from an unseeded rand(). To seed a new generator, read simrng's state instead of
drawing from it, so the shared sequence does not shift.

## Deterministic math

The float rule: float and double arithmetic in SSE2 (target pentium4), each operation rounded to its type; no
fast-math, no FP contraction (`-ffp-contract=off`), no x87 arithmetic; rounding functions only from dmath; float to
int by C's truncation or `dm_lrintf`, never by a rounding mode.

- src/zig/dmath/ (module `dmath`, exported to C as `dm_*` by dmath_c.zig): sin, cos, tan, sinf, cosf, tanf, atan,
  atan2, acos, log10 (musl's code, copied so a toolchain update cannot change it) and lrintf (round to nearest even,
  by integer steps).
- include/dmath.h is included first in every C unit (`-includedmath.h`). It maps those names to `dm_*` and turns the
  other rounding functions (asin, exp, log, pow, ...) into compile errors. Presentation that wants the runtime's
  writes the name in parentheses: `(pow)(x, y)` (the gamma ramp, the only one).
- tools/mathimports.zig checks the linked exe on every `zig build`: an import from `api-ms-win-crt-math-*` other
  than pow and `__setusermatherr`, or any math.h function from ucrtbase, msvcrt or msvcr*, fails the build.
- The player commands' rule (src/zig/sim/cmd_rules.zig) forbids `@sin` and similar builtins in cmd/; they use
  `dmath`.

## Seams

How code that every machine runs keeps one machine's side effects to one machine.

- **A. Notice.** News is a local output, never a message. Shared code shows it with he.c `he_Notice` /
  `he_NoticeQuickjump` (Zig: `World.notice`). The box appears on the machine of the player it is for, and every
  machine counts the event id the message would have taken. Code that runs on one machine only uses `he_ShowNews`,
  which sends.
- **B. A handler never sends.** A follow-up that every machine can compute is written in place by every machine:
  the field itself, `gv_Bury`, `amt_ExecuteOfficeMessage`, `sim_MoveBuildingMoney` (Zig `World.moveMoney`). The named
  gates for what runs on one machine: cm.h `cm_IsIssuer(s)`, he.h `he_IsActive(e)`, `cm_IsDayMaster()`. These gates
  are the original's split authority; new code does not use them to decide and send.
- **C. Event field commands.** Contested event fields change by player commands (`CMSYS_PLAYER_CMD`) with
  compare-and-set: the first in the server's order wins, a later one is refused alike everywhere. `watch_bind`
  (cmd/watch_bind.zig) is the rule that binds a watch to an attack: every attack (the burglary, the sabotage, the
  beating, the robbery) is a shared kind and binds by it in place (he_c.c `he_WatchCatchesHere`,
  `sim_BindWatchHere`), so no code issues the command; `patrol_step`
  (cmd/patrol_step.zig) takes guards out of a watch field by field (the selection), and the watch's own run steps it
  by the same rule in place (`sim_PatrolStepHere`); `event_answer` (cmd/event_answer.zig) answers a question (the
  shared events, below).

## The home machine and the shared region

include/aishared.h describes the whole mechanism; the code is in src/aishared.c, cm.c and src/zig/aishared.zig.

**The home.** `ai_HomeSlot(c)` is the player index the original's gates give a character: its netId share of the
players; for a worker, or a master with a job in an owned building, its owner's; for a human, his own index. A
departed index falls to the first index still playing (aishared.zig `liveSlot`, `ai_LiveSlot`; the departed are
`ai_HomesLeft`). `ai_IsHome(c)` asks whether this machine is the home. `ai_HomePlayer(c)` is the home's human, for
code that read the local player. Each index's human is in `ai_HomeChars`, filled at the named character's creation
and kept by RGXSTAT1.

**The region.** Between `ai_SharedBegin(part)` and `ai_SharedEnd` a part of the AI runs on every machine alike:
- Draws come from the part's stream.
- A send is applied in place (cm.c `cm_RunHere`): its handler runs at once as another machine's message (s 0) with
  the long message's texts in `cm_LongMessage_arr`, the query cursors kept (`gm_SaveQueries`) and the region
  suspended (the handler draws from the thread's rand() and sends on the wire, as on arrival).
- Each send takes its slot with its final state (`cm_TakeSlot`). A handler that gives its slot a value keeps it
  (`cm_KeepValue`: a hired or created character, a bought object) and the region's slot takes it
  (`cm_SetHereSlot`). A handler that gives a value without `cm_KeepValue` gives none in place.
- A group (at most 64 messages) is held and checked whole at its end, then applied or refused whole.
- Event searches walk the records by id (he.c `he_FindOrdered`, `he_FindAfter`) and skip a network game's
  one-machine events (`he_SeenShared`).
- A send's class comes from aishared.zig `sendClass`; an event's message (its creation `long_message`, its post
  `set_he`, a member's leave `change_player_he`) of a shared kind is plain state (`sendClassOf`, below), and so are a
  party record's changes (parties and fights, below), its postponement `CMSYS_PARTY_POSTPONE` the one system message
  (`sysClass`). An event's, a fight's or a cutscene's own message (class c: `cut_info`, `alloc_cutscene`, `cut_entry`,
  `cut_entry_update`, `damage`, `fight_command`) that is not sent from home, a session message, a group left open and
  a wait for an answer are refused and traced "ai: shared region: ..."; netsim fails a run on that line.

**Home sends.** Between `cm_HomeBegin(c)` and `cm_HomeEnd`, and by `cm_SendFromHome(c, msg)`, sends go from c's home
only; on the other machines their slots are done at once. Groups that hold an event go whole from home, so the
payment and the event stay all-or-nothing. The code around a home send runs on every machine.

The counts: the AI's sends by part and type, those applied in place, the executed actions and the events' handler
runs by kind, shared and local, traced hourly and at the day end ("ai: sends ...", "ai: actions ...", "ai: events:
shared ... | local ...") and printed by netsim.

## The shared events

An event kind is shared simulation when it is listed in aishared.zig `shared_kinds` (he.h `he_KindShared`). Its
records are one state on every machine:
- **Made everywhere.** Its message makes the record on every machine without copy marks: cm.c
  `cm_MakeLongMessageEvent` takes off flags 1, 2 and 4, in single player too, so its handlers never see an active
  or passive copy. Its alloc handler runs in the events' region (`AI_PART_EVENTS`, he.c `he_CreateEvent`), at the
  message's point or in place. Every machine counts one event id for an event message, made or not, and keeps the
  ids its alloc counted for the records it made in place (cm.c `cm_CountEventId`), so no two records share an id.
- **Run in id order.** `he_RunEvents` first runs the due records of the shared kinds in the events' region, by
  ascending id (the slots differ between machines; the ids, counted on every machine, do not): the pass lists the
  shared records once (id and slot) and sorts them by id, then runs each that still holds its id and is due, so a
  handler may free any record, its own too. A record made during the pass (its id at or above the counter at the
  pass's start) runs from the next minute on. Then the other records run by slot, as before. The
  per-frame runners (`he_RunQuickList`, `he_RunEveryFrameEvents`) leave the shared kinds out, but for a question's
  window (below). A record whose message asked for a run at every frame (flag 0x10, `HE_OPT_EVERY_FRAME`) runs at
  every pass instead, whatever its due clock (he.c `he_SharedDue`).
- **In-place messages.** In a region a shared kind's `long_message`, `set_he` and `change_player_he` apply in place
  (aishared.zig `sendClassOf`; the kind is the new record's, the posted record's, or the leaver's job's: cm.c
  `cm_SendEvent`). A record made in place gives its slot the record (`cm_KeepValue`). In the events' region such a
  message of a kind that is not shared goes from the home of the character it names (the message's `to`, the
  record's `chr`, the leaver; none: the first index still playing), outside a group (cm.c `cm_SendEventFromHome`).
- **No send slot to wait for.** A record's run starts with its send slot cleared (`exSlot` -1, he.c
  `he_RunSharedEvents`): its sends applied in place, and the slot number it kept is each machine's own, which that
  machine's send ring lends again to a later send (every in-place send takes a number too) that may still be on its
  way there. A slot's value is read in the run that made the send.
- **Checked whole.** Their rows are netsum's table `sevt`, in the total.

A kind joins by its line in `shared_kinds` once its handlers read and write only what every machine has alike (no
`he_IsActive` gate, no local player, no per-frame run: flag 8 but for a question's window). The kinds: the delay 0x80
(`he_RunDelay`, whose existence `amt_RecalcTownOffices` reads at the day end), the conversion 0x81
(`he_RunConversion`, its turns of faith field deltas in place), the questions (below), the town's simulations, the
deaths, a human's own events, the town's routines, the town's and the history's events, the town's daily affairs, the
errands, the dark deeds, the graveyard owner's haunting and the graveyards' events (below).

**The town's simulations** (he_person.c): the accident 0x66 (`he_RunAccidentSim`), the disease 0x70
(`he_RunDiseaseSim`) and the inn 0x68 (`he_RunInnSim`) are one record each for the town, with no character. main.c
`main_EndRound` makes the missing ones in place on every machine at the weather's point (he.c `he_MakeTownSims`, no
message; the id counted as a message's), not in the tutorial. Each round of one visits every character once, as each
machine's copy of the original did for the characters of its machine: the accident and the disease 12 characters
every 30 minutes from 10:00 to 18:00 in a stride drawn from the events' stream, the inn 0x180 characters at 22:30 and
22:45. Their candidates (`he_IsAtWork`, `he_IsSimCandidate`, `he_FindGuestInn`) leave out the history's characters.
What they roll applies in place: the health and ailments, a worker's leave (he.c `he_LeaveJob`), his way home, the
inn's sales as one group; the boss's and a player's news are notices (`he_WorkerNews`, `he_Notice`). The plague and a
graveyard's illness, which run on one machine, send theirs.

**The deaths**: a worker's death by accident or illness 0x71 (he_c.c `he_RunDiePlayer`) and a character's death 0x72
(`he_RunKillPlayer`, sent by `gm_AddHealth` and the daily step; in a region made in place). They lay the body down
and kill the character in place. A stage that waited for the body's script to end waits one run: the script is each
machine's display. The death's funeral party is made in place and the record keeps its id; its inheritance
(f3gmt.c `gm_InheritEstate`, which reads the local player) and the kill after it go from the dead one's home, in the
original's order, so the grave order reaches every machine before the kill.

**A human's own events**: the title period's check 0x7c (he_c.c `he_RunTitleDue`), the mission check 0x4c (he_b.c
`he_RunMissionCheck`), the random messages 0x42 (he_person.c `he_RunRandomMessage`, rmsg.c's callbacks) and the
journeyman 0x4a one of them sends (`he_RunGeselle`), one set per human. main.c `main_EndRound` makes them in place on
every machine at the weather's point for every human still playing (he.c `he_MakeHumanEvents`, in the events'
region): the check of each kind he has none of (the mission check while missions run, not the single mission of the
mode 5, whose check the game's start sends), and his random messages of the day, their number and types drawn from
the events' stream. The original's round posted them to its own player (`MAIN_NOTE`, flag 1), the random messages,
from a generator seeded by the machine's clock, after the round's page.
- Where the original read its local player they read the record's human: the journeyman's news goes to the random
  message's character (rmsg.c `ai_MsgFreeBuildingObjectType2e`).
- Their changes apply in place: the random messages' money, relations, skills, health, goods and field deltas, the
  journeyman's hire, whose character the record keeps (`geselleHired`, the original kept the hire's slot), and his
  walk, the told mark of the title check. Their news are notices. What they make of another kind goes from its
  character's home (a dismissal 0x31, a transport's post).
- The mission check makes its owner the mission partner in place (`ai_MissionPartner`, the effect of the system
  message `CMSYS_MISSION_PARTNER`, which has no place in a region). Missions run in single player only: a network
  game's host sends the mode -1.
- A human who left gets none any more: none is made for him, his title check and his random messages end unrun;
  a journeyman runs on (his hire is made), the announcement ends (below).
- The tips 0x84 and the tutorial's tour 0x85 and intro 0x87 stay one machine's presentation (`MAIN_NOTE`, flag 1):
  their records are local in netsum, and every machine counts their messages' event ids.

**The town's routines**: one record each for the town, with no character. The original's round posted the daily
routine 0x3a (he_c.c `he_RunRoutine`), the market supervisor 0x3b (`he_RunMarketSupervisor`) and the guard patrol of
the town's carts 0xa6 (`he_RunPatrolEvent`) from the day master's machine, and every machine its own night watchman
0x73 (`he_RunNightWatch`); its new game's host posted the population 0x6d (he_person.c `he_RunPopulation`), the bard
0x6b (`he_RunBard`) and the walks through town 0x7a (`he_RunWalk`), the host's copies active.
- main.c `main_EndRound` marks the day's routines due at the weather's point (he.c `he_TownDayBegins`), and the next
  minute (cm.c `cm_ExTime`, before `he_RunEvents`) makes them in place on every machine with the new day's clock
  (`he_MakeTownDay`; their ids counted as messages'): the population, the bard and the walks where there are none,
  then the routine, the market supervisor, the guard patrol and the night watchman, each replacing a running one as
  the original's post did (but the routine). The mark is in netsum's global row and RGXSTAT1, so a save between the
  round and its first minute (the round's autosave) makes them after its load.
- They run once per minute pass for the town, so a patrol step, a market trade or a newcomer happens once, whatever
  the number of machines. Their draws come from the events' stream, their sends apply in place, their news are
  notices; what they make of a kind that is not shared goes from its character's home (the patrol's cart repair
  0x10 and transport 0x0f).
- The routine's "sent to work" mark (`AI_CHF_SENT_TO_WORK`) is set in place and in netsum's total. The population
  keeps its newcomer's netId, not the creation's slot. The walks look for their partners and buildings for the human
  of the first index still playing (`ai_FirstHomePlayer`), the host's, as the original's active copy did.
- The guard patrol steps the carts by objId, whatever this machine shows; the original's day master skipped it while
  his machine did not show the town (`ai_GameState`). The cart commands `cart_patrol_on` and `cart_patrol_level`
  set what it reads; its own changes (a cart's wait and route point) are field values applied in place.
- The night watchman draws his calls on every machine; his bell and words are each machine's presentation, played
  where the town is shown and, for the words, the speech switch is on. Each of its waiting runs adds a second to the
  game clock, as the original's did on each machine with its own watchman.
- The routine and the walks read a body's room (`CHARACTER.group`, `scriptGroup`), whether its action queue is
  empty (`sv_IsAtDoor`) and the town's bodies (`ch_Count`), which netsum keeps local, as the masters do. A body's
  actions step by the ticks on every machine, so these change with its town position and presence, which are in the
  total, but for an interior shown on one machine (its fades take time there): there they differ with the position.

**The town's and the history's events**: the day's disaster (f3gm.c `ord_UpdateMessageEvent`, the day master's step
of the day's turn: the fire 0x4e, the storm 0x50, the plague 0x59) and the yearly history's text commands (hst.c,
`hst_YearlyHistory(1)` on the host: the festival 0x53, the riot 0x7d, the fire and the storm, the mercenaries'
plunder 0x57 and marauding 0x58, the robber knights' countdown 0x51, the comment 0x52, the plague, the siege's exam
offer 0x7f, the donation 0x54 and the investment 0x55) post their records as messages, which make them on every
machine at the message's point. The original made the fire, the festival, the riot, the mercenaries and the exam
offer on the machine of the player it named (flag 1), the others on every machine, the sender's copy active.
- They run in the events' region on every machine: their draws come from the events' stream, their sends apply in
  place, their news are notices. A fire's burnings 0x4f (he_c.c `he_RunBurn`; also a sabotage's and an explosion's)
  are made in place, the burning building's people fetch water and its state falls once for the town; its flames,
  their sounds and scripts are each machine's display, the owner's voices play where he plays. The storm writes the
  next hours' weather (`sv_Weather`, shared). The plague's carriers are made in place and kept by their netIds, its
  infections and the sick workers' leave apply in place. The investment's return 0x56 is made in place on a yes.
- The plague's reaper 0x78 (he_person.c `he_RunReaper`), a figure flying over the town with its music, is each
  human's display: the plague makes it where he plays, its id counted on every machine (`he_ShowReaper`, as a
  notice's); it runs every frame there and is local in netsum.
- The comment 0x52, the robber knights' countdown 0x51 and the investment's return 0x56 ran at every frame (flag
  0x10); they run at every minute's pass.
- A burning's helpers are those its building's body holds (`CHARACTER.group`), as the routine reads them.

**The town's daily affairs**: a church's service 0x2b (he_person.c `he_RunChurchService`), one per church; the
applicants for the open offices 0x86 (`he_RunApplicants`), the council's year 0xa2 (he_council.c `he_RunCouncil`) and
the lease auction of a forest, quarry or mine 0x67 (he_person.c `he_RunLeaseAuction`), one each for the town; an
alchemist's laboratory day 0x98 (he_recipe.c `he_RunAlchemistDay`), one per residence with an alchemist. The
original's daily event checks posted them from the day master's machine (flag 2: every machine's copy, the master's
active, the others following its posts) to its player; the port's day's turn posts them in place on every machine
(he.c `he_PostDailyEvents`, main.c `main_DayTurn`, the round's region), where they are due, as town records of no
character but an alchemist's day. The church's sermon window posts its church's service where it has none.
- They run in the events' region on every machine: their draws come from the events' stream, their sends apply in
  place, so no post waits for its send slot (`exSlot`), and their news are notices. The applicants are made in place
  and kept by their netIds (the original kept their creation's send slots), set up for the office a minute on as
  before; the sex of the next one (amt.c `amt_Flip`) is in netsum's global row and the save's state block.
- The council's steps: the history's figures' end and beginning (hmt.c `hmt_Update`, `hmt_Begin`: their offices,
  deaths and creations in place), the year's election (`hmt_Election`, the candidates' office bits in place) and its
  decision (`hmt_ClearOffices`, `hmt_DecideElection`). The pending election (`hmt_PendingElection`) is set in place,
  where the original sent the system message `CMSYS_ELECTION`, which a region has no place for.
- The decision's award 0xa5 is a question (below) to the winner and to every other human.
- The church service pays its takings by the richest character searched afresh (f3gm.c `gm_HandOutMoney` in a region),
  as `gm_FindRichest`'s cache is each machine's.
- The lease auction looks at the buildings of the first index's human still playing and makes him its party's host
  (`ai_FirstHomePlayer`), where the original's were the day master's player's.
- An alchemist's day reads the research of its residence (ahm.c `ahm_ResearchState`). A network game's research
  events 0x95 .. 0x97 are their owner's machine's (flag 1), which a shared search does not see (`he_SeenShared`):
  there the state is the residence's job order's alone, as the original's day master saw it for another machine's
  alchemist.

**The dark deeds**: the spying 0x18 (he_c.c `he_RunSpying`), the sabotage 0x19 (`he_RunSabotage`), the beating 0x1a
(`he_RunBrawl`) and the inn's dark corner 0x74 (he_person.c `he_RunDarkCorner`), each done by a figure spawned for it.
A human's window (lcdom.c, lc.c) or a computer's decision from its home (amr_b.c, aip.c `ai_ExecMessage74`) sends
the message, which makes the record on every machine. The original made the sabotage and the beating on the machine of
their character (flag 1), the spying and the dark corner on every machine as copies, the sender's active (flag 2).
- Their alloc and runs are in the events' region: their draws come from the events' stream, their sends apply in
  place, their news are notices. The figure's spawn applies in place, so the record keeps its netId from the alloc
  on, where the original kept the spawn's send slot until its stage 0; a group's spawn (the spying's, the dark
  corner's) is read after the group's end, which applies it. Every machine's run kills the figure at the end, where
  the original's active copy did.
- A sabotage or a beating a watch sees binds it in place (`he_WatchCatchesHere`) and keeps the accusation's crime by
  its id (`sabotageCrime`, `brawlCrime`), read in the run that made it. The sabotage's smoke, earth and explosion are
  each machine's display, drawn from the presentation generator where the town is shown; its burning 0x4f is made in
  place.
- The spying is due at once for a human's spying or one on a human (`AICHAR_IS_HUMAN`), where the original asked for
  its machine's player. A crime's spies get its evidence in the order of the spyings' ids (cm.c `cm_ExAddStraftat`,
  he.c `he_FindKindById`), as their news count event ids. The interface's ends of a spying (the espionage window, the
  counter-espionage, a secret room's catch) go by message, so every machine's record ends at its message point.
- The dark corner takes its proofs from the open crimes of others since its start, the lowest crime ids first
  (he_person.c `he_DarkCornerProofs`), where the original walked the crime records from a random one; an ownerless
  target building counts a skill of 0.
- An older save's record (with copy marks) loses its slots (he.c `he_ShareLoadedDeed`): a sabotage's or a beating's
  accusation ends as an unreported one, a spying or a dark corner whose stage 0 still waited for its figure goes on
  without it.

**The questions.** A question is a shared kind whose record asks its character, a human, in a window of the event
bar (flag 8; he.h `HE_QUESTION_ASKING`):
- The record waits in the stage `HE_QUESTION_ASKING` until its end (`he_AskQuestion`, at its creation for a human).
  `he_RunQuickList` runs only its window per frame (he.c `he_RunQuestionWindow`, the kind's opener given by
  `he_SetQuestionWindow`): it opens on the machine where the asked character plays (`AICHAR_PLAYER`), and its click
  (the text button yes, button 1 no, any other dismisses) sends the player command `event_answer` (event id, stage,
  answer; `he_AnswerQuestion`) and keeps the window shut until the record moves on. A window is presentation: one
  that cannot open waits for a free slot, and the bar's room frees no shared record (`he_FreeOldestSlot`); a full
  quick list leaves a shared record unlisted, without its window, but made.
- On arrival every machine checks the command: the record is a question (world.zig `Question`), it asks the
  issuer's character and still waits in the stage the window showed, the asking one; a second or late answer is
  refused alike (`Stale`, `NoEvent` once freed). It sets the stage `HE_QUESTION_ANSWERED` + the answer and the end
  to the clock, so the record runs at the next minute's pass.
- The run handler decides in the events' region: on the answer, on the time's end (the kind's own rule for no
  answer), or, for a computer asked, by its own rule from the events' stream. Its news are `he_Notice`'s, its
  changes in place.
- A question kind: its line in `shared_kinds` and in world.zig `Question` (whose build fails on a kind that is not
  shared), its window opener, what its click shows on the asking machine where it shows more than the answer
  (`he_SetQuestionClick`), and its run handler on `HE_QUESTION_ASKING` and the answered stages.

The feast invitation 0x36 (he_person.c `he_RunFeastInvitation`): a human guest answers within a day, a computer's
master exam (`ai_MasterExamPassed`) decides two hours after the invitation, and so does it for a human who did not
answer; a guest who declines or fails leaves the feast's guests in place (the salon's field delta, or the feast event's
field on its every copy). The protection money's question 0x63 (`he_RunProtectionAsk`): the owner answers within three
hours; the answer goes into the protection money event 0x62 in place on its every copy while that waits for it
(stage 3, answer 2), and makes it due; without an answer the event reports none after its own three hours. The
master exam's announcement 0x25 (he_c.c `he_RunMasterExamNotice`), which the title check sends a human whose title
period is served: it asks without an end, as the original's box waited for its click, and looks every minute whether
it still holds (`he_ExamNoticeHolds`: its human still in the game, told, in the job he was asked in); a passed exam,
which changes the job, ends it, where the original's passed exam 0x26, one machine's record, ended it from its alloc.
Its yes selects the study in the asker's panel (`he_ExamNoticeClick`); any answer frees it. The election's award
0xa5 (he_person.c `he_RunOfficeAward`, the council's decision makes it for the winner and every other human, its
message listed for the event bar, flag 8) asks without an end while its human plays and the awarded character
exists, as the original's box waited for its click; any answer frees it, as does the next run of a computer's (the
original's day master made the winner's, a computer's too, and never ran nor freed that one).

The history's questions go to the humans (above). The donation 0x54 (he_person.c `he_RunDonation`) asks from its
start without an end, as the original's box waited for its click, while its human plays: yes moves 3% of his worth
from him to him (the original's move) and raises his relation to every character with a profession, no lowers it.
The investment 0x55 (`he_RunInvestmentOffer`) keeps 5% of his worth at its start and asks for three hours: yes makes
the return 0x56 in place, which after four passes pays him twice or half the fee by a draw against his first skill.
The siege's exam offer 0x7f (`he_RunExamOffer`) asks its question 0x7e (`he_RunExamQuestion`) for two hours; yes marks
the offer accepted in place, and the offer, eight hours on, costs the accepted human health and pays him, or tells him
he declined. Another click frees each without an answer.

A graveyard's plunder offer 0x8b and grave lease offer 0x92 ask until their end (the graveyards' events); a dismissed
window refuses at once, where the original's closed window let the offer run to its end.

## The AI: what runs where

Per minute (cm.c `cm_ExTime`, every machine): the state hash, the test player, the wind, the shared masters
(`ai_RunSharedMasters`), `he_RunEvents` (the shared events, then the others), the parties' decisions
(cmscene.c `cm_DecideParties`), the rating, `ai_UpdateNeeds`, `ai_UpdateCharacters`.

- **The character pass** (ai.c `ai_MasterUpdate`, kinds 2 to 5) runs in the `AI_PART_CHARS` region on every machine:
  the foreman hire, `ai_FindPartner`, `ai_FillNearRing`, `ai_ChooseAction` and `ai_ExecuteAction`. Events, deaths,
  grave orders and shots it creates go from home. News goes through he_Notice.
- **The round** runs in the `AI_PART_ROUND` region: `main_RundenBeginn` for every character at the day end's
  message (`main_DayEndArrived`); the day's turn (below); `main_EndRound`'s renovations and buildings' budgets after
  END_ROUND.
- **The day's turn** (main.c `main_DayIncomesTurn`, `main_DayTurn`): the day master's tasks that read and write
  only what every machine has alike run in place on every machine, in the round's region, in two parts at two
  barriers among the master's other steps. Each barrier is a sync every machine sends (`main_AwaitDayTurn`, cm.c
  `cm_SendDayBarrier`) while it draws frames until it comes back; the server answers every machine still playing at
  the same turn's start, and the answer, known by its send slot (a sync carries no arguments), runs its part (cm.c
  `CMSYS_SYNC`). The master's steps run in its frames with their waits (`main_DayStep`) and send their results, so
  everything they send arrives before the next barrier's answer.
  - The first barrier follows the master's crimes, round settlements and daily characters: the worth mood (f3gm.c
    `gm_UpdateWorthMood`, the richest character searched afresh, `gm_FindRichest`'s cache being each machine's), the
    incomes (`gm_EndDayIncomes`: the taxes, the income sums' histories, every fourth year's loyalty shift, the clears
    of the wages, of the spending and of the buildings' round sums), the town offices recalculated under
    `HE_VERZOEGERUNG` (amt.c `amt_RecalcTownOffices`, outside the region: the town building it may build goes from
    the master alone), the upkeep (`gm_CharacterUpkeep`) and the wages (`gm_PayAllCharacterWages`, the citizens'
    extra drawn from the round's stream), in the original's order. Every message before the barrier is in the
    incomes and cleared by them, every one after it is kept.
  - The second barrier follows the master's office check (`amt_CheckOffices`, after the wages as in the original),
    the inns' daily checks (he.c `he_DailyEventChecks`), the rank-ups, the message record, the founders and the
    councils (the round start's parties, the elections and every human's round report come before both): the town's
    daily affairs (he.c `he_PostDailyEvents`, the shared events), the citizens' daily flags (amr_b.c
    `ai_RollCharFlags`, drawn from the round's stream), the statistics (`ord_UpdateStatistics`, its message 0x41 in
    place) and the relations' decay (`cm_SendRelations` kinds 3 and 4).

  Both come before `main_EndRound` and the next day's clock. The clock stands at the old day's 23:00 then; single
  player's is at the next day's 6:00, its night sent before (main.c `main_GameLoop`). A machine that left is not
  waited for.
- **The round's figures** (a player record's lines of the round report, AIFIN): the masters, the round's
  renovations and the message of the goods made book them in place on every machine, the windows by the player
  command `round_spending` (cmd/round_spending.zig: upgrades, renovations, loans repaid, the dark deeds, the other
  purchases). At the day end's message every machine rolls every human's record into its totals and clears it
  (main.c `main_CloseRoundFigures`), keeping its own player's figures for its round report; a booking after the
  message goes into the next round's report. Events and fights book their takings and fees on the machine that
  runs them.
- **The masters** of an owned business, a computer's or a human's (ai.c `ai_BuildingMastersShared`,
  `ai_MasterShared`: every master with a job in an owned building) run in the `AI_PART_MASTERS` region at the
  minute's start, before `he_RunEvents`. Their job orders, hires, promotions, slots, capacity, cart buys'
  events, repairs, trade watches, the renovations and upgrades a human's master buys, the graveyard's raisings, grave
  care and training and the crime masters' events go from home (an errand made at the message's point on every
  machine, below); where the original read the local player, they read
  their home's human (`ai_HomePlayer`), and where it tested the owner's kind on the master's machine, a human owner
  (`AICHAR_IS_HUMAN`: his production setting); the room moves (`sv_SendToGroup`), the workers' leaves, free marks and
  lazing, the bank's interest and the money moves of the bank and the long-distance trader apply in place, so `job`
  and the errands' members agree. Each master starts from empty work
  tables (`ai_Slots`, `ai_arEntries`): the production choice reads places past their count. `ai_UnloadCarts` runs
  for them in the region, `main_EndRound` copies their budget on every machine, the player's budget and order flags
  change by player commands (`master_budget`, `work_order`), a graveyard worker's lazing bit is set in place by the
  graveyard workers' event (the graveyards' events) and cleared by the player's blow's message (svgrave.c
  `ai_GraveyardSchlag`), and a trade watch books its master's budget in place (he_b.c
  `he_RunTrade`). `ai_WorkLoad` counts the minute's trade messages (`ai_TradeMsgCount`, reset
  at the region's start) and every open trade job, an errand on every machine.
  A master there frees a job's workers only among the characters whose job is alike (ai.c `ai_JobShared`: a
  business's workers, foremen, masters and a graveyard's raised dead).
- **The production settings** (lcmap.c `ai_Settings`: a human's building's goods weights and sales factor, which
  its master reads, `ai_DrawSettingGood`, `ai_SettingFactor`) are shared state. Every machine makes a human's
  building's record when the building is made or handed to him (f3gmt.c `gm_CreateBuilding`, `gm_AssignBuilding`),
  its seed drawn from the masters' stream (lcmap.c `ai_SettingSeed`). The master letter changes its own copy
  (`ai_SettingView`, `ai_SpreadSettingWeight`) and sends it at its exit as the player command `production_setting`
  (cmd/production_setting.zig), which makes the record on arrival where the building has none. The saves keep the
  chain on every machine alike; the master draws from the seed (`ai_SettingRandom`) on every machine.
- The town's simulations and the graveyards' events are shared events (above, below). A used-up good (lcdom.c
  `lc_UpdateGoodsReserves`) is sold from its holder's home.
- **On one machine**: the day master's other tasks (`CM_NET_MASTER`: main.c `main_BeginPlayerRound`'s steps, the
  elections and offices, the round's events and figures); the elections on the council cutscene's host.
- **AP events**: five events (ransom, pillory, apprenticeship, university, lover) register an AP entry on their
  active copy only. They send it as `CMSYS_AP_EVENT` (he.h `he_AddApEventShared`), which every machine registers on
  arrival.

## The errands

**The errands**, the work orders, trainings and crimes the AI gives itself (include/he_errand.h, src/he_errand.c), are
shared kinds (he_errand.c `he_IsSharedErrand`), a human's as a computer's. A business's: the sale 0x02, the extraction
0x03, the production 0x04, the customers 0x06, the deposit searches 0x08 and 0x09, the trade watch 0x0b, the cart repair
0x10, the storage slots 0x12, the store extension 0x13, the herbs 0x14, the animals 0x15, the renovation 0x1c, the
building upgrade 0x1e and the harvest 0x28. The crime masters' and the town guard's: the kidnap 0x3c, the burglary 0x3f,
the building spying 0x40, the attack 0x49, the pickpockets 0x61, the audit 0x64, the watch 0x43, the raid 0x44, the
ambush 0x48, the patrol of the surroundings 0x65 and the robbery 0x75 (below). The trainings: a crime master's 0x16, a
character's skill 0x60 and a graveyard's 0x8f. A graveyard's or gypsy camp's: the master's own production 0x8c, the
grave care 0x8d and the owner's decay 0x89 and plunder 0x8a. A computer's master exam 0x24, which the day master's daily
step sends (main.c `main_UpdateFigure`). One record on every machine, its alloc and runs in the events' region; no
posts, no copies. Their sends apply in place (the goods, the hire's spawn, the plant), and a run reads a send's value in
the run that made it: the production keeps what its make did (he.h `HE_PRODUCTION_SENT`), the sale the object it made
(`saleMade`), the customers event the spawned customer; the trade watch, the harvest and the production wait on no slot.
The trade watch's messages 0xf (the transport 0x0f, an active copy's event of the character's machine) go from the
character's home and arrive before the next minute: the watch reads the transports (`transportCart`, `transportGoal`),
which every copy sets from its message, at the next run. A burglary the watch sees binds the watch in place by
`watch_bind`'s rule (he_c.c `he_WatchCatchesHere`, pcmd.h `sim_BindWatchHere`): the guards it reads are the ones in the
town, whose bodies every machine has alike, and the claims in flight, one machine's own, are not read; it keeps the
accusation's crime (`burglaryCrime`, cm.c `cm_ExAddStraftat`'s kept value), as does the robbery (`robberyCrime`). An
attack keeps its fight party's id in the run that made it; its host is the human of the first index still playing
(`ai_FirstHomePlayer`), and a loot without a fight draws from the region's stream (cmfight.c `cm_LootStock`). The
kidnap's ransom 0x3d, a one-machine kind of active and passive copies run each frame, goes from the master's home (cm.c
`cm_SendEventFromHome`); a trial's held participant is one a thieves' guild holds as its hostage (`AIBLD.hostage`,
cmscene.c `cm_IsHostage`), not one his ransom's copy names. The room moves go by message in place (he.c
`he_MoveToGroup`, `sv_SendToGroup`), the joins (the workers a message names, the decay's and the plunder's agent) and
the leaves (`he_ErrandMoveOut`) in place; a worker leaving the last job of the herbs, the animals or the master's
production ends it in place (`he_ErrandEndDue`). An ended record is freed at once (`he_FreeEvent`); in a network game
its workers leave it then (`he_ErrandAtFree`, `he_ErrandLeaveAtFree`), single player keeps the original's job on the
freed record. Their news are notices (`he_Notice`, `he_NoticeQuickjump`), the sale's scene refreshed in place (cm.c
`cm_ShowBuildingScene`), and the local player the original's machine read is the home's human (`ai_HomePlayer`): the
pickpockets' leader takes his own takings where he is his home's human; the skill training tells its trainee where he is
a human (the original's record was his own machine's). The kidnap tells the town of every player's and computer's
kidnapping. The grave care hands its care to the grave in place (grave.c `gv_AdjustEntryHere`), as a grave order has no
place in a region. What they send of a one-machine kind goes from its character's home (cm.c `cm_SendEventFromHome`):
the skill training's level up 0x6a and the passed exam 0x26. The plunder's offer 0x8b is a question (the graveyards'
events), made in place. Their group's members (`ids`, the rank counts) are in netsum's total where the business's
masters run on every machine (ai.c `ai_BuildingMastersShared`), local elsewhere. An older save's record (with copy
marks) loses its slots (he.c `he_ShareLoadedErrand`): a sale at its stage 2 ends without its effects, a customers spawn
at its stage 2 spawns anew, a burglary or a robbery at its stage 3 ends as an unreported one, an attack at its stage 3,
a raid at its stage 4 and an ambush at its stage 2 as after their fight, a patrol of the surroundings at its stage 3
goes home.

- The player's windows (the production, mining and deposit windows, the thieves' guild's attack and pickpocket
  windows, the member list, the selection's orders, the training) move a worker into or out of a job by the player
  command `job_move` (src/zig/sim/cmd/job_move.zig, sv.c `sv_SendToJob`, `sv_LeaveJob`): every machine moves him at
  its arrival, the job kind written in place (sv.c `sv_SetJobHere`), and a job waiting for its first workers (stage
  `HE_JOB_WAITING`) starts work (`HE_JOB_WORKING`) in that move; a join is refused while the building's master runs it,
  as the windows stay shut then (sv.c `sv_CheckCharacterFlag`). The room move goes by its messages (0x30, 0x2f).
- The crews of the town guard and the robbers, whose messages the original made on every machine as copies (flag 2,
  the sender's active), are errands too, made where their message arrives (the crime masters' send from home, a
  human's window):
  - The watch 0x43 (he_person.c `he_RunPatrol`): its way drawn in its alloc, each post a patrol step in place
    (`sim_PatrolStepHere`). An attack of a shared kind binds it in place; a one-machine attack's claim
    (`watch_bind`) and the selection's drop (`patrol_step`) arrive as commands. Its guards are sent on each step, its
    pay is a notice and a money move in place.
  - The raid 0x44 (`he_RunRaid`), a human's town guard's window's order, and the ambush 0x48 (he_c.c `he_RunAmbush`):
    their fight party is made in place, its id kept in the run (the attack's way), the host the human of the first
    index still playing. The ambush's idle walks and gestures (he.c `he_CharacterBehavior`) apply in place, its waits
    draw from the events' stream once for the town, where each copy drew its own; it takes only members in the town
    for being at its place, and it looks at the transports 0x0f, each machine's copies, by their creation's fields
    (the cart, the character).
  - The patrol of the surroundings 0x65 (he_person.c `he_RunCountryPatrol`): its fight against an ambush at its place
    is made in place as the ambush's.
  - The robbery 0x75 (he_c.c `he_RunRobbery`), a human's robbers' camp's window's order (flag 1 in the original: its
    machine's alone): its gang, the camp's people, joins and leaves in place, and the last one's leave ends it in
    place (`he_GroupEmptied`).
- The protection money 0x62 is the crime masters' one crew event of copies left, an active copy on one machine and
  passive ones on the others: of a business whose masters run on every machine its collector joins every copy at its
  creation, his job kind written in place (`he_CrewJoins`); the handlers' joins are then no-ops (`he_ErrandJoin`), his
  leave goes by 0x47, and at the final free every copy takes him off the job in place (`he_ErrandLeaveAtFree`).
- Where the original freed a job with its workers still on it (a training, a kidnap or an audit cancelled or without
  its building, a protection money without its victim), they leave it there in every game: an errand's in place
  (`he_ErrandFreeMember`), a crew event's, which every copy frees, in place (`he_ErrandFreeCrew`).
- A character left on a record that is freed (a worker its handler did not move out) keeps a
  job that stays a freed record in a network game (he.c `he_DetachFreedJob`), not the slot: the next record made there
  differs between the machines, and his next move would leave it (sv.c `sv_MoveMember`), ending or recounting a shared
  record on one machine alone.
- The graveyard owner's haunting 0x88 (he_grave.c `he_RunHaunting`), no errand, whose message the original made on
  every machine as copies (flag 2, the sender's active), is a shared kind too: its alloc and runs in the events'
  region on every machine, its sends in place (the owner's payment, the haunter's walks, his moves into and out of its
  group, and so the end or recount of the job he leaves, an errand's), its news notices (lcmap.c `ai_HauntingText`).
  The walk's send slot, each machine's own, is not kept. The haunter's leave on his way ends the haunting
  (`sv_MoveMember`); back home he leaves it at stage 5, and the record is kept for its years, in which its owner does
  not haunt that victim again, and ends on every machine at their end (the original freed it at that leave). An end
  takes the haunter off its job only when he is on it (the original's put him on it). An older save's haunting puts its
  haunter on the job on every machine while he is on his way (he.c `he_ShareLoadedHaunting`).

**The graveyards' events** (he_grave.c) are shared kinds, made in place where a shared record sends them and by
message elsewhere, run in the events' region on every machine, their news notices:
- The graveyard workers' event 0x93 (`he_RunGraveyardWorkers`) is one record for the town, made in place on every
  machine at the weather's point of `main_EndRound` where there is none (he.c `he_MakeGraveyardWorkers`, the id
  counted as a message's), where each machine's original posted its own over every graveyard. Its draws come from the
  events' stream; the lazing of a worker whose job is alike (`ai_EndCharExtra`, the bit and the pose) and his return
  apply in place. It skips a graveyard without an owner, on which the original's loop never went on, so that the game
  hung. Its theft message 0x94 names the graveyard's owner; the original's named its player by his index, which is
  no character's netId, so that no theft was ever made (`he_RunGraveyardWorkers`). The theft (`he_RunGraveyardTheft`)
  goes on while the owner's opinion of the worker is -26 or below: one piece of a good of the graveyard's store is
  lost, sold in place to nobody, and the owner's notice says that the worker broke it at play.
- The meeting 0x90 (`he_RunMeeting`) and its fog 0x91 (`he_RunMeetingScene`): the meeting's alloc makes the fog in
  place, pays and holds its four rounds of diseases in place; the fog's script is each machine's display, its id
  local in netsum (`ns_EvtPtrs`), checked each minute where the original's copies checked each frame. A meeting
  that ends is freed at once (the original went on with the freed record).
- The seance's pact 0x8e (`he_RunDeathDue`), made from the seance's message: 72 hours later its human pays, or his
  descendants, else he, lose their health, in place.
- The plunder offer 0x8b (`he_RunPlunderOffer`) and the grave lease offer 0x92 (`he_RunGraveLease`) are questions
  (below) to a human, made at their stage `HE_QUESTION_ASKING` (`he_AllocPlunderOffer`, `he_AllocGraveLease`) with
  the original's end: six hours, from 23:00 the next noon. A plunder offer whose victim paid already or whose
  graveyard owner is gone ends at once (`he_PlunderOfferHolds`); its yes pays the price (`he_PlunderTakePrice`),
  any other answer or none fails it (`he_PlunderFailNews`). The lease's yes extends the grave
  (`he_AnswerGraveLease`), any other answer or none frees it (`he_ExamCancelled`), both in place (grave.c
  `gv_ExtendGraveHere`, `gv_SetGraveHolderHere`), as a grave order has no place in a region.

## A player who leaves

A connection that closes without its game's own `CMSYS_PLAYER_LEFT` gets one made by the session (session.zig
`announceLeave`, arg 0 `CMSYS_PLAYER_LEFT_LOST`), relayed in its turn batch. The games take the character from
`ai_HomeChars` and mark the index in `ai_HomesLeft`, so homes fall to a live machine. A question that asks the
leaver waits out its time and takes its kind's rule for no answer (the shared events, the questions). His own
events stop (the shared events, a human's own events). A party whose
human host left is not readied any more and ends by the master's message (cmscene.c `cm_EndsParty`); in a scene
party the host answers for the leaver's character as for a computer's (cmscene.c `cm_HostAnswers`: his votes in a
council session, for one). The leaver's character stays a human; a network save (the round's autosave, options.c
`ai_SaveNetworkGame`) waits for the acks of the humans still in the game.

## Parties and fights

**Parties** (cmscene.c, `G28REC`): a party record is the same on every machine at every message point. It comes by
message (0x27) and every change goes by message: the members' joins (0x29) and leaves (0x2a), the master change
(0x65), postponements (`CMSYS_PARTY_POSTPONE`), the ready (0x59), the cancel (0x58) and the end (`CMSYS_PARTY_END`,
sent by the host's machine while the host plays, else the master's). No machine drops or changes a party on its own.
In a shared region these messages but the end apply in place on every machine, at the same point of the message
order: a new party takes its id from every machine's counter (`ai_NextPartyId`) and its seed from simrng
(`cm_DrawSeed`), and its send's slot holds the record at once (`cm_KeepValue`), as an echo's would. A send applied in
place never goes on the wire, and one from home (`cm_HomeBegin`) only goes on the wire, so no change applies twice;
the region's parties and the wire's count their ids in the one message order. A cutscene runs on a copy of the
record (`cm_RunParty`), and a machine that still owes a run when the end arrives runs it from a kept copy.

A party's decisions before its time run in the minute step on every machine (cmscene.c `cm_DecideParties`, in
`cm_ExTime` after `he_RunEvents`), in the events' region, by ascending id; a party made during the pass is decided
from the next minute. Each request applies in place at once:
- An ownerless party (host -1) gets the human of the first index still playing as its host (`ai_FirstHomePlayer`).
- Within the hour before its time, while not ready (`state` 0) and while its host is a human still in the game (the
  original asked on the host's machine; `ai_HumanLeft`), the ready check (`cm_CutsceneReady`): the members' leaves
  (a party without flag 0x80, single player's), a human member in another party (`AICHAR.partyId`) postpones it by
  30 minutes, the master check (`cm_CheckMaster`: a host who is no member gives way to the first human member, and
  the party is postponed by 5 minutes), then the ready (0x59), which sets `state` and the members' `partyId`; a
  refused ready postpones it by 30 minutes. A postponement to 22:00 or later goes on by 9 hours.
- Then the kind's check (`cm_KindsArr[].check`, the trial's, the fight's, the duel's, ...): its notes and news are
  notices (`cm_SendPartyNote` in a region, `he_Notice`), its changes in place; 0 cancels the party (0x58).

Per frame (`cm_UpdateParties`, each machine) stays what is this machine's own: whether it runs the party once its
time has come (`done`: no check, its player a member running in it, or its host with flags 2), the run of a done
party within its hour, the owed runs (`cm_RunOwedParties`), and its end (`cm_EndsParty`, `CMSYS_PARTY_END`).
`done` and `window` are each machine's own.

**The fight between machines** (cmfight.c): a fight runs on its members' machines, alike on each.
- Each member's fight loop sends `CMSYS_FIGHT_READY`; the simulation (`cm_Sim`) starts at the tick after the last
  human member's, seeds `cm_Random` with the party's seed and counts its own clock.
- `cm_FightStep` per tick: the computers' orders, the winner check, every member's orders, poison, turning, bombs.
  Its messages are made on every machine and applied at the step's end (`cm_FightQueue`, `cm_FightFlush`).
- The player's orders and the pause (`CMSYS_FIGHT_PAUSE`) are messages applied at the turn.
- The holder of a cart's goods the fighters pick up or drop is the fight's own (`cm_Sim.wares`, cmfight.c
  `cm_WareHolder`; the original's `AIOBJ.holderId`), not the goods' record; the loot reaches every machine by the
  end's sales.
- No decision reads a fighter's model. One who escaped is gone by his character's hidden flag (cmfight.c
  `cm_Gone`); the shadow dagger's holder is hidden from the other side while no living fighter of another building
  stands within reach (`cm_Unseen`, from the bodies' positions): no enemy chooses him, and an attack on him ends. The
  display hides him by this machine's viewer (`cm_UpdateSceneChars`), the drawing alone.
- The end dialog draws from the fight's generator as the last tick left it (`cm_EndRandom`); its result is sent by
  one machine. The weapon loss and the start dialog's bribe and escort rolls are one machine's draws.
- A fight between two computers' sides gets a computer host and is not fought, as in the original.
- The fight scene's ground, which its path searches write back, is saved once its map is built
  (`cm_SetupFightScene`), on every machine of the fight.

**A duel** (cmscene.c `cm_RunDuel`) runs on each human duellist's machine. Its hits and healing go out from the
host's machine alone (`cm_DuelBooksHere`), as its office loss and relations do.

## netsum and the desync check

src/netsum.c hashes the state at every minute's message point (cm.c `cm_ExTime`, before the AI) in every game.
include/netsum.h documents the log (NETSUM), the detail file (NETSUMDETAIL) and the summary line.

- **In the total**: time, characters, buildings (a graveyard's graves and a human's production setting too),
  objects (`obj`, by objId), offices, player records, the global row (id counters, simrng, the AI's streams,
  `gameTick`, weather, wind, laws, crimes, evidence as a set, history, the applicants' sex, the crime grid's counts,
  the town's rating and statistics, the income sums' histories), town positions (`pos`), parties, markets (`mkt`),
  the errands (`errand`) and the shared kinds' events (`sevt`).
- **Not in the total**: the other events (`evt`, whose active copies run ahead by the original's design), the fight
  (only its members have it), the local fields (`loc`: the job state and errand groups outside an owned business, a
  human's own job, the round's figures events and fights book and their totals, a character's room, presentation)
  and rand() (`rnd`).
- Every game sends the total as `CMSYS_STATE_HASH`. The session (session.zig `Hashes`) compares a minute once every
  game in it has sent one; a game that left is not waited for. The first minute that differs is traced and told
  to every game (`CMSYS_DESYNC`), as is the first that agrees again. A game shows it as a chat line
  (cm.c `cm_DesyncArrived`) and plays on.
- tools/netsum_diff.zig compares logs and names the first differing field (`zig build netsum-diff -- <log> ...`).

A part that runs on every machine has its fields in the total, so a break shows at its first minute.

## Recording, replay and netsim

- **Recording** (include/netrec.h, NETRECORD; netsim `--record`): every message the game receives and the ticks
  taken at each sync. A single player recording also holds the profile, city, difficulty and a loaded game's save.
  netreplay (`zig build netreplay -- netrec-p<k>.rec`) replays it and compares the replay's sends, state hashes
  included, with the recorded ones. A network game loaded from a save cannot be replayed.
- **netsim** (tools/netsim.zig, its header documents every option) starts a network game (or `--solo` a single
  player game) on this PC and checks it: the netsum logs agree, the server dropped no message, no desync was traced
  or shown, no shared-region or unframed-poll detector line, every test player line's `expect` holds. Unpaced is the
  default above `--timescale 1`. `--jitter K=SEED` makes a player's frames take 1 to 8 ticks, across the turns it
  holds (JITTER=), which exposes simulation that follows the frames. `--frame-sleep K=MS` slows a paced player.
  `--load NAME` starts from a save (network copies get `SAVETAG=P<k>`); `--drop K=N` ends a player without its
  leave; `--desync-test K=N` tests the desync check.

## The test player and test setups

The test player (src/zig/testplay.zig documents the script format and every command; src/testplay.c issues them)
plays a script of commands at game times: `year <y> <hh>:<mm> <COMMAND> <args> expect <outcome>`. netsim's
`--testplayer K=FILE` gives it to player k. The scripts are tests/testplay/p0.txt, p1.txt (the two-player run) and
sp.txt (single player). Commands name things by stable identifiers (`<type>.<n>`, the player's n-th building of a
type). Dialog commands run a dialog's button code, including its waits.

Test setups are player commands (src/zig/sim/cmd/test_setup.zig) that put the game into states a short run cannot
reach. They apply only when the host started with TESTSETUP (netsim adds it with a test player) and are refused
`NotTesting` elsewhere. To add one:
1. test_setup.zig: a value in `What`, a variant in `Setup`, its `encode` / `decode`, its apply and text, and tests.
2. src/zig/sim/sim_c.zig: an export `pcmd_Test<Name>` that issues it; its declaration in include/pcmd.h.
3. src/zig/testplay.zig: the verb in the command table and its line in the format's documentation;
   include/testplay.h: its `TP_` number; src/testplay.c: its cases (the setup dispatch to `tp_Setup` and the call of
   `pcmd_Test<Name>`).
4. A script line with its `expect` in tests/testplay/, and the run that shows it applied on every machine.

What a computer does only by a rare draw or after years (a fight, a crime master's kidnapping or attack, a graveyard
owner's haunting, a graveyard worker's theft), a human's town guard's raid and watch, a human's sabotage, an inn's dark
corner's and a robbers' camp's robbery (each a window's order) and a building's demolition, the test player sends as
that computer's or owner's own message, from its machine (FIGHT, HOSTFIGHT, KIDNAP, ATTACK, RAID, WATCH, DEMOLISH,
SABOTAGE, DARKCORNER, ROBBERY, HAUNT, MEET, OFFER, LEASE, PACT, THEFT): no player command. The scripted run reaches with
them and the setups PIECE and HISTORY the kidnap 0x3c (and one cancelled before its gang set off), the attack 0x49, the
raid 0x44 (and ones whose target or start building is demolished under them), the watch 0x43 of a building without a
scene object and of one demolished under it, the demolition 0x20, a human's sabotage 0x19, the dark corner 0x74 of an
inn the setup PIECE gives one, the robbery 0x75 by a camp's people on an ambush, the haunting 0x88 (of a human, its
haunter taken from his job, and of one by a haunter without a job; and one that ends at once, its haunter staying on his
job), the meeting 0x90 with its fog 0x91 (and one that ends at once), the questions 0x8b (paid, and one that ends at
once) and 0x92 (extended, refused, unanswered), the pact 0x8e's record, the theft 0x94 and the shared kinds' events
0x80, 0x81, the history's questions 0x54, 0x55 and 0x7e with the return 0x56 and the exam offer 0x7f; the graveyard
workers' event 0x93 runs every day, and the computers' spyings 0x18, sabotages 0x19 and beatings 0x1a come by
themselves. It does not reach a graveyard owner's decay 0x89 and plunder 0x8a, nor a graveyard's grave care 0x8d, whose
hand-over needs a used grave, and training 0x8f, nor the pact's due day 72 hours on: a local experiment sends them as
the computer's own messages (forcing the plunder's victim, reserving a grave) and shortens the pact's time. Nor does it
reach a watch whose target is gone by its message's arrival, which needs a message in flight across the demolition, or a
watch's walk home without a guard room, which every town guard has: a local experiment sends the watch with a gone
building's id or drops the room. INVITE and PROTECT bring the questions 0x36 and 0x63 as a feast's and a robbers' camp's
messages, and ANSWER clicks their window; the scripted run's title period's check asks player 1 the master exam's
announcement 0x25 on its third day, which ANSWER answers too, as the history's questions the setup HISTORY brings.

## Checking a change

- **The unit tests**: `.toolchain\zig\zig build test`.
- **The scripted run**: an unpaced two-player netsim run in which both test players play their scripts and each
  machine's frames take 1 to 8 ticks:

```bat
.toolchain\zig\zig build netsim -- --minutes 2900 --profession 0=51 --profession 1=69 ^
  --testplayer 0=../../tests/testplay/p0.txt --testplayer 1=../../tests/testplay/p1.txt ^
  --jitter 0=1 --jitter 1=2 MO_MONEY
```

  It passes when the logs agree, the server relayed every message, no desync was reported, every script line's
  `expect` holds and no detector line appears: the simulation follows the turns, not the frames, on every machine.
- **Single player record and replay**: `zig build netsim -- --solo --record --minutes 1600
  --testplayer 0=../../tests/testplay/sp.txt`, then `zig build netreplay -- netrec-p0.rec`. It checks single
  player's own rules (`GAME_SOLO()`) and that its recording replays with the same sends and state hashes.
- **A paced run** (`--pace --timescale 1 --frame-sleep 1=30`): the pacing itself (netrec.c's paced sync, the
  catch-up, `NR_WAIT_MS`, the session's turn schedule on wall time and its lead, TIMESCALE), the window's input path
  and the input's delay, which unpaced runs do not read.
- **A paced run over a network delay** (`--pace --timescale 1 --latency 50`): the lookahead's turns in flight. The
  frames' report shows the waits for a turn; `LOOKAHEAD=<ms>` among the arguments runs the same with another
  lookahead.
- **A run at a display's frame rate** (`--timescale 1 --minutes 30 --fps 0=144 DRAWLOG=8`): `--fps K=HZ` (FPS=<hz>)
  makes player k's minimised window draw HZ frames a second inside the turns, as a shown window does on a display of
  that rate, whatever ticks are due (paced only; netrec.c `netrec_AwaitTick`). A frame that waits for a turn waits for
  its slot too; a message that comes meanwhile ends the wait at once, runs, and the frame is drawn in its slot
  (`netrec_AwaitDraw`). DRAWLOG=<n> makes each game log, for every frame that draws the town, the wall time, the
  simulation steps so far, the share of the way to the next tick it draws (`tb_Alpha`), the 3D drawing's time
  (`d3_RenderUs`), the camera's place and what moves it (`sv_DrawLogCamera`) and the tick and drawn places of the first
  n shown walkers, their first n carts and the first n animals (netrec.h, ch.c `ch_DrawLog`; the drawn place is the one
  the drawing took, `d3_DrawnPoint`; while a shadow of it is shown, the place that shadow was projected for,
  `d3_DrawnShadow`; a walker's main vertex animation's phase at the tick and as drawn, `d3_DrawnAnim`). netsim then
  reports per game and kind how smoothly it draws them (tools/drawlog_check.zig): the share of a moving object's frames
  in which its drawn place changes and how even its drawn progress keeps up with the wall clock (the coefficient of
  variation of its rate, the progress being the step and the share of the step's move drawn; drawn at the ticks about
  1), and it fails a drawn place that goes back along the object's way within a step or leaves the segment between its
  last two tick places, or a jump (a step along the ground longer than `max_move`, a body placed by a message) not drawn
  at its tick place at once, and a shadow projected for another place than the drawn one. At 144 frames a second nearly
  every frame changes a moving object's place; with `Interpolate=0` about half do. CAMTEST moves the camera by itself
  (sv.c `sv_CamTest`: a scroll each way and a flight there and back, in a loop on the wall clock); the checker reports,
  by what moves it, the share of its frames that move it, its speed, the median distance and time of a scroll or a
  flight and how evenly it moves from frame to frame. Its scrolls and flights go as far in as long at 60 as at 144
  frames a second. A walker's animation fails when its drawn phase goes back within a step; the share of a running
  animation's frames in which the drawn phase changes is near all at 144.
- **A 3-player run** (`--players 3`): the homes split among more than two machines.
- **`--drop K=N`**: a player whose game ends without its leave; the session makes the leave, his homes fall to a
  live machine and the others play on alike.
- **Code the scripted run does not reach**: a test player line or a test setup (above); otherwise a local experiment
  (forced decisions, not committed) whose logs agree.
- **A hang**: netsim watches every run for one (`--dump-on-stall S`, 120 s by default, 0 off). Once no game's log
  has grown for S seconds, it dumps each game to `stall-p<k>.dmp` in the run directory, prints each one's main
  thread with its source lines and the locals of its top frames in the game, stops the games and ends with a
  "netsim: stalled" line and exit code 3. The end of a run prints the logs' longest pause (under 20 s in the
  scripted run). `zig build stacks -- <dump>` prints every thread of a dump, `zig build stacks -- <pid>` those of a
  running game (attached noninvasively: the game runs on), and `zig build dump -- <pid>` writes a dump. The cdb of
  `.toolchain/cdb` reads them (tools/bootstrap.cmd installs it), with the symbols of `zig-out/bin/reguildx.pdb`: a
  dump read after a rebuild has none for the game.
- **Two checkouts at once**: netsim runs in a second checkout (a git worktree) while one runs in the first. Each
  run's game port is its own: the first free one from 7531 up (`--port N` names one), in every player's options
  file and the joiners' `IP=127.0.0.1:<port>`; a host whose server finds the port taken meanwhile starts again on the
  next. Each checkout stages its own `zig-out/run`, with its own junctions into the install, its own Resources and
  game.ini, so the logs and saves stay apart. A new worktree needs, before its first `zig build netsim`:
  - `.toolchain/game-dir`, copied from the first checkout (`.toolchain/` is not in git);
  - the first checkout's toolchain by its absolute path, e.g.
    `<first checkout>\.toolchain\zig\zig build netsim -- ...`; its packages (`zig-pkg`) come
    from the global cache on the first build;
  - for runs alike to the first checkout's, its `zig-out/run/game.ini` copied in (staging keeps a game.ini there
    and rewrites only its GfxPath; a fresh one is the install's, with other options).

  Windows may ask once whether the worktree's reguildx.exe may use the network; netsim's games talk over the
  loopback and run without the answer. Before a worktree is removed, its junctions go as links only
  (`cmd /c rmdir zig-out\run\Data` and the others), never deleted recursively into the install.
- **Another PC**: a recording made on one PC and replayed on another CPU maker or Windows version checks the
  deterministic math across machines.
