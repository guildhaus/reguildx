# The network game

The server, its transport and the lockstep clock on both its ends. docs/lockstep.md has the goal they serve.

## The server

The server is Zig (src/zig/server/), linked into reguildx.exe and run as an SDL thread in the host's process
(include/srv.h `srv_Start` / `srv_Stop`). The host connects to it over UDP like any other player. When the host's game
ends, the server stops, and the other games end too.

- frame.zig: the wire records and the one message size table. The game's `cm_MessageSize` is its export, so game and
  server cannot disagree; the server accepts a message only at its type's exact size.
- session.zig: the session core. It has no sockets and does not read the clock: events go in, per-connection output
  comes out. It runs the lobby, the save upload, the ready gate, the SYNC barrier, the turns, the speed and the day
  end. Every rule has a unit test.
- shell.zig: the socket, the links, the UDP announce, the loop and the trace `nettrace-server-<pid>.log`.
- link.zig and client.zig: the game stream's reliable link and the game's end of it (include/lnk.h).
- portmap.zig and upnp.zig: the router's forwarding of the game port.
- solo.zig: single player's in-process transport; srv_c.zig: the exports for the game.

The server keeps no game state. It orders messages and relays them: the sender's echo keeps its `idx`, the others get
`idx = -1`, and `sender` is the player index (the one CMSYS_NET_PLAYER gave), not the connection's slot. A failing
connection drops only itself.

**The start.** Once every player is ready, the lobby closes and each game gets its net flags and player index at
once. The host uploads its game (ls.c), paced only by its link:
- A new game: the city file, which the server sends on to every game as fast as each link takes it (session.zig
  `fanout_ahead`); each loads it (`ls_ReceiveGame`).
- A loaded game: the host's .SAV, sent on the same way; every machine loads it (docs/saves.md, network saves). Its
  header has no network start flag (session.zig `save.network`).

The server takes the version and the clock from the game's header. The start flag follows, a new game's once every
game has sent a message after the city, a loaded game's once it is sent on: each loads it after the flag.
What the games sent before it goes ahead of it.

**The new game's setup** (f3init.c `init_StartNetworkGame`, `init_SetupNewGame`) runs on every machine alike; none
of it travels. The host sends the game's seed and its options' opponents' difficulties with the mission mode
(`CMSYS_MISSION_MODE`), and waits for it like the others: its handler seeds the simulation's generator (simrng.zig)
and sets the difficulties the setup gives the computers (f3init.h `init_Rivals`) on every machine. At the answer of
the start's first barrier every machine has run every message the games sent before it (the players' characters,
the mission mode, their start money), and none comes before the next barrier's answer, as each game sends its next
SYNC after its setup. In between every machine makes the town's characters, buildings, offices and relations in a
shared region (docs/simulation.md): its draws come from the round's stream, its sends apply in place and their slots
are done at once, so that the setup's many waits for what a send made (a created character, an office's holder) do
not wait. A single player game's setup takes the same path on its session, its seed and difficulties in
`CMSYS_GAME_SEED`. The markets' fill, sync and shake follow there, in the region too (f3init.c `init_SetupMarkets`).

## The transport

The game (net.c, udp.c) and the server use SDL3_net. The game stream is UDP on the game's port (`[Network] Port`):
the server has one datagram socket there, IPv4 and IPv6; each game has one on a port of the system's choice. Each
connection is a link (link.zig) that makes the two byte streams reliable and ordered, as lockstep needs its inputs:
- A packet is a head of 28 bytes and at most 1172 bytes of the stream, 1200 in all, below any path's MTU.
- While the unacknowledged bytes fit one packet (the game's messages), each byte goes three times (`copies`): in its
  packet and the next two, which carry the newer bytes too or, when none come, go a tick apart (`resend_ms`). A lost
  packet is covered by the next one, a tick later at most. When the last copy of the first unacknowledged byte waits
  for its ack past the round trip's estimate (`Rtt.overdue`, as a backlog's packet), all of them go, three times
  again. Every unacknowledged byte in every packet, each tick, cost some 52 KB/s each way at a round trip of 100 ms
  in a game that did little; now some 19 KB/s (heads included), and the turns wait no longer under 2% loss. Two
  copies held the stream for a round trip and more whenever both were lost, a few times a minute at 2%.
- A larger backlog (a new game's city fan-out and the host's upload of it) goes in packets cut at fixed stream
  offsets, each sent again only when its ack is overdue (RFC 6298's round-trip estimate, from stamps each packet
  carries and echoes). A congestion window sets how many are in flight (RFC 5681): it starts at 16 packets, doubles
  each round trip while the backlog fills it and nothing is lost, up to 128 (1.5 MB/s at a round trip of 100 ms),
  then grows by one a round trip. A loss halves it, once for all the packets in flight at the time, down to 16.
  At 16 a link has the rate a home upload takes without a loss, about 190 KB/s at 100 ms: a path's losses at that
  rate are no full queue, so the window does not shrink below it. Game messages and a backlog that does not fill the
  window leave it as it is.
- A backlog goes 16 packets a ms at most, so that a window does not arrive at once: the receiver's socket buffer
  (64 KB on Windows) would drop what comes past it between two pumps.
- The receiver keeps up to 128 packets beyond a gap until it is filled and hands the bytes on once and in order.
- The game connects with a nonce it draws and repeats the connect every 250 ms until the server answers. A link that
  hears nothing for 5 s is lost; the session treats it as a closed connection.

The session sees only whole messages: a link with no room for the next one holds back the queue. The game's end pumps
its link on a thread of its own (client.zig), so that it acknowledges, resends and keeps alive whatever the game's
thread does. SDL3_net is started and ended on the game's thread only. At each change of the session's phase the
server's trace has a `link` line per connection (datagrams, bytes, the packets sent again, round trip, window).

**Finding a game.** The server announces its game by UDP broadcast on port 12345 (`UDP_PORT`); the menu's search
listens there. A join by address (the search window's direct join, IP= on the command line) asks the server itself
with a query packet on the game port, which it answers while the lobby takes players. Only when no answer comes within
20 s does the game fall back to the LAN's announcements: the one of the host's address and port, else the only one on
that port.

**LOOPBACK.** With LOOPBACK on the command line every socket of the game binds 127.0.0.1 instead of every interface:
the server's on the game port and its announcer (shell.zig), the link's and the query's (client.zig), the search's
and the ranking's (udp.c). The announcements and the ranking go to 127.0.0.1 then instead of the broadcast address,
so that a search on this PC still finds the game. Windows' firewall asks nothing for a program on the loopback alone:
netsim's games, all on one PC, have LOOPBACK unless `--join` names another address, and so have netreplay's and
netbisect's.

**Playing over the internet.** A joiner types "host", "host:port" or "[IPv6]:port" (address.zig). Everything goes
over the game port, so the host's router only has to forward UDP on it:
- While the server runs, upnp.zig (on miniupnpc) asks the router by UPnP IGD for its internet address and a
  forwarding of the game port to this PC, leased for an hour and renewed at half its time; the next of 8 ports when
  another PC holds it. srv_Stop removes it; a crashed game's forwarding ends with its lease.
- The host's lobby shows the address to give the others, or why there is none, with notes in the chat on forwarding
  by hand (lobby.c `lobby_ShowForward`). The steps log as "upnp: ..." in the network trace and the error log.
- `[Network] UPnP=0`, or NOUPNP on the command line, leaves the router alone. netsim's host has NOUPNP: its games are
  killed at the end, and a forwarding would stay until its lease ends.
- A router whose own internet address is private (carrier-grade NAT, DS-Lite) cannot be reached: there is no relay
  or NAT traversal.
- portmap.zig's steps have unit tests on a test router; `zig build upnp -- [port]` runs them against this PC's
  router.

**The version check** (src/zig/ver.zig): the hello carries a hash of the running exe and one of the data files every
machine's simulation reads (the vfs's choice of each, the own `reguildx\Resources` before the install's). The server
refuses a hello whose hashes differ from the host's (`CM_HELLO_OTHER_VERSION`), and the joining game says why. Single
player checks nothing.

**Game flags**: TESTSETUP on the host's command line goes to every machine in CMSYS_NET_PLAYER's arg 1
(`CM_GAME_TEST_SETUPS`). Single player reads its own command line; a replay takes it from the recording.

## The lockstep clock

**Turns.** The server splits each game minute into turns of `turn_ticks` (2) ticks. At the default speed a minute has
55 ticks in 28 turns. A turn is `CMSYS_TURN` {ticks, index, count, lookahead}; a minute's first turn follows its
`CMMSG_TIME`. A game's first TURN_DONE, before any turn, says that its town is loaded; turns 1 to L + 1 go once every
game has its town.

The server sends turn k + 1 + L once every TURN_DONE of turn k has arrived and, when paced, once its share of the
minute's wall time is at most L turns away. The host's `[Network] Lookahead` (frame.zig: 112 ms by default, 56 to
1000) is rounded up to whole turns; LOOKAHEAD=<ms> on the host's command line overrides it, and the server's trace
names L. The minimum exists because without a turn in flight a game would run each turn in one frame and then stand.
Paced, a minute that starts late is not caught up: after a stall the turns go as the TURN_DONEs come. Unpaced, turns
come as fast as the games acknowledge them.

**The fixed message order.** The server holds a connection's batch k (session.zig `Conn.held`) until every live
connection has sent its (k+1)-th TURN_DONE and turn k + L has gone, then releases the batches by slot right before
turn k + L + 1. A group keeps the batch of its outermost GROUP_BEGIN. The server reads SYNC, END_ROUND, SPEED and
single player's TIME and CLOCK at the release, not on arrival. Not held: TURN_DONE, the messages the server consumes
(STATE_HASH, SOLO_CLOCK) and batch 0 (the loading). Batch 0 goes in a fixed order too (session.zig `startOrder`):
what came before the start flag first, by slot, ahead of the flag, then each game's parts between its SYNCs, a
barrier's parts by slot, so that the ids the start's creations take do not follow the network's timing.

**Barriers.** A turn waits only while a SYNC barrier is complete (it is released at the next step), never while a
sync is still missing: the missing one may be a game's answer to a message that only a turn runs. The answers go to
every game right after the batch that completed the barrier.
A game waits for its sync's answer by the sync's sequence number (cm.c `cm_SyncPending`), not by its send slot,
which the game's own sends during a long wait take again (a TURN_DONE each turn). A barrier waits for every game still
playing, however long: one that is still missing a sync after `late_sync_ms` gets the games at it told whom it waits
for (`CMSYS_SYNC_LATE`, the player index bits), and they show "Warte auf <name>..." in the waiting box or the status
line (sv.c `sv_NetworkSyncWait`, `sv_AwaitSync`). A lost connection leaves the game as any (`announceLeave`), and the
barrier no longer waits for it.

**Idle turns.** While the clock stands (the start, the day end), turns go on without a minute (`CMSYS_TURN_IDLE`),
acknowledged, paced and kept in flight like the minutes'. The ready gate (every END_ROUND relayed, no SYNC held) is
checked when the next turn is due, so whether a turn is idle follows from the batches before it alone.

**A loaded game's clock.** A loaded network game goes on from the saved tick:
- Each game counts its place in the running minute: the ticks its minute's turns ran since the minute's `CMMSG_TIME`
  (netrec.c `netrec_MinuteUnits`), 0 from the day end on. A save keeps it (docs/saves.md, `RGXSTAT3`).
- The loaded host sends it with a `CMSYS_CLOCK` before its END_ROUND (`clock_arg.units`). At the ready gate the
  session runs the minute's rest first, its ticks less those run, in turns without a `CMMSG_TIME` before them, and
  sends the next minute after them (session.zig `startClock`); with none left, the next minute comes at once.
- Its idle turns before its first turn of a minute step no world and count no game tick (netrec.h
  `netrec_HoldWorld`): their messages run, the world stands at the saved tick.

So the loaded game's next minute comes as many ticks after the load as the saved game's came after the save. The
minute's length is the session's at the loaded game's speed, with no ms carried from the minute before. A loaded
single player game goes on so too, its place counted in its session's clock units (the in-process transport, below).

**The game's side** (netrec.c). Inside the turns the game's time is a budget of ticks: the turns' ticks. While the
budget has ticks left, the game runs no message. Once it is used up, the game runs the messages up to the next turn,
if that has arrived, and the turn adds its ticks; later turns wait in the receive queue with their batches.
- Paced, a frame takes the timer's ticks up to the budget. With turns in flight the clock stands while the game waits
  for a turn not yet received: ticks taken after such a wait would use up the turns it holds ahead, and it would wait
  at every turn from then on.
- Unpaced, a frame takes one tick (JITTER=: its pattern's), so every machine runs the same frames per minute. A
  frame that still takes ticks waits for its next turn, and a turn runs only in a frame that takes its ticks
  (netrec.c `nr_AwaitTurn`, `netrec_Held`): the frames, and every message's place among them, follow from the
  messages alone, so an unpaced run with the same seeds is the same run (docs/testing.md). The time base's tick
  functions and `tb_AnimTick` count from the turns' start (tb.h `tb_Phase`), not from `d3_Time`'s own start, before
  which the menus, the lobby and the loading took wall time: a scene's countdown (`cm_SceneTick`) decides when its
  host sends the scene's next message.
- A paced frame waits at most `NR_WAIT_MS` for its turn and is drawn anyway; a message ends the wait at once.
- A minimised or hidden window's frame waits for the timer's next tick or the window's input (`netrec_AwaitTick`),
  and outside the turns a loop that waits for a message waits for the connection (`netrec_AwaitMessage`): such a
  window's present does not wait for the display, so it would otherwise spin a core.

**A frame across turns.** A frame goes on into the turns its game holds already (`netrec_NextTurn`), up to
`TB_FRAME_TICKS` (8) ticks: it takes a turn's ticks, queues its TURN_DONE, runs the next turn's messages if received,
and so on. So a frame takes 1 to 8 ticks whatever the turn's length, and a slow frame catches up instead of waiting a
frame per turn. The order stays that of frames that each run one turn: a turn's messages before its ticks.
- A message's handler that draws frames itself (a dialog, a scene's wait) ends the frame's turns, and so does an
  answer to an own message, so that its wait goes on before the next turn's ticks.
- A recording holds each sync's ticks like a frame's; the replay goes on into the next turn at the same points.

The trace's "netrec: frames by ticks taken: ..." line (netsim prints it) counts the frames by their ticks and a
network game's waits for a turn not yet received.

**Waits for an own message.** An answer to a message sent during turn k comes before turn k + L + 1, so a wait lasts
the rest of the turn and L turns more. A wait draws frames (cm.c `cm_AwaitSlot`, `cm_AwaitGroup`, `cm_AwaitStep`,
`cm_AwaitSent`). The detector stops the game after `NR_UNFRAMED_LIMIT` polls in a row without a frame and names the
site ("netrec: stopped: ..."); netsim fails the run. The messages the server takes without an answer (`TURN_DONE`,
`SOLO_CLOCK`, `STATE_HASH`) have their send slots done at once (cm.c `cm_QueueSend`): a send group whose frames
send one, a message box's between its begin and its end, does not wait for them.

**Input.** A paced game reads the window's input. Unpaced games, recordings and replays do not (`netrec_InputOff`).

## Single player: the in-process transport

Single player is a one-player session in the game's process (solo.zig, session.zig `initSolo`): net.c
`net_ConnectSolo` connects to it (socket `NET_SOLO_SOCKET`, so `NET_ONLINE()` holds), and sends and receives go to
`srv_SoloSend` / `srv_SoloRecv` / `srv_SoloWait`. There is no lobby and no socket. Message order, holds, turns, the
day end and recording are those of a network game, without a lookahead.

- **The clock** follows the game's settings. The game reports them before a TURN_DONE when they change
  (`CMSYS_SOLO_CLOCK`): the game seconds per clock update (0 while the clock stands: paused, a scene, a cutscene, the
  day end, the open run of a council, a trial, a fight, a duel, an auction, a birth or a death, docs/simulation.md), the
  ticks
  per update and whether the day ends at 23:00 (not in the tutorial). The session counts ticks at that rate and sends
  `CMMSG_TIME` when a minute is complete. A paced turn carries the ticks whose wall time has passed (at most
  `TB_FRAME_TICKS`; a longer stall is dropped); an unpaced turn carries one tick.
- Paced, the session's turns are the game's clock: a frame takes their ticks, not the timer's counts, whose phase is
  not the session's.
- Each turn tells the minute's clock units (`CMSYS_TURN_UNITS`), so a save knows its place in the minute: a minute's
  worth or more once the minute's last turn is used up, until its `CMMSG_TIME` and the next turn run together. A
  loaded game resumes there (`Solo.resume_units`): with a minute's worth, the `CMMSG_TIME` comes before its first
  turn. Its idle turns before the first turn of a minute step no world (`netrec_HoldWorld`, as a network game's).
- At 23:00 the session sends `CMSYS_DAY_END`. Pause, menus and focus loss stop the minutes; idle turns go on and
  messages still run.
- `GAME_SOLO()` (f3gm.h) names the rules where single player differs on purpose. A single player game sets
  `ai_NumPlayers` to 1.
- A path without a connection exists only for the engine's start and the menus.

## Parties and fights on the wire

Every party runs shared (docs/simulation.md, parties and fights): its decisions and its end are made in place on every
machine, and what travels is what one machine alone makes:
- a party's record changes by the original's messages (a new party 0x27, a leave 0x2a, the cancel 0x58, the ready
  0x59, the master change 0x65): a window or an event outside a shared region sends them, the shared code applies
  them in place; the postponement (`CMSYS_PARTY_POSTPONE`, 0x45) is made in place only;
- a player's answer to a party's run (`CMSYS_PARTY_ANSWER`, 0x4d): an answer slot's bits or that his slot is done,
  tagged with the run's phase; one for a phase or a run that has ended is refused;
- a fight's player orders (0x50, 0x51) and single player's pause key (`CMSYS_FIGHT_PAUSE`, 0x48), applied in their
  fight at the turn. A fight's own orders and commands are made in its step on every machine and never sent;
- single player's cutscene's pause of the shared bodies and their resume at its end (`CMSYS_SCENE_PAUSE`, 0x4f),
  applied at the turn (cmscene.c `cm_PauseSceneChars`); this machine's own bodies pause at once.

An older recording's party messages are refused on arrival, their numbers kept so that no other shifts: the scene
party notice (`CMSYS_PARTY_NOTICE`, 17), the party end (`CMSYS_PARTY_END`, 0x46) and a fight member's ready
(`CMSYS_FIGHT_READY`, 0x47). Nothing sends the member state 0x26, nor the original's cutscene alloc
0x28, party member 0x29 and fighter's damage 0x52; those three are refused on arrival (cm.c `cm_ExRefused`), their
numbers kept.

## A player who leaves

A connection that closes without its game's own `CMSYS_PLAYER_LEFT` gets one made by the session
(`CMSYS_PLAYER_LEFT_LOST`), relayed in its turn batch. The games mark the index in `ai_HomesLeft`, so the leaver's
homes fall to the first index still playing (docs/simulation.md, the home machine). A question to the leaver waits out
its time; his own events stop (docs/events.md). A party whose human host left is not readied and ends in its shared run;
there the kind's AI callback answers for the leaver's character as for a computer's (docs/simulation.md, parties).
The leaver's character stays a human. A network save (the round's autosave) waits for the acks of
the humans still in the game; the day's barriers do not wait for a machine that left.

## The network overview

During a network game the "^" key (left of 1; `DIK_GRAVE`) shows and hides a few lines in the screen's top left
corner, below the top bar (src/netstats.c, include/netstats.h). All function keys are taken: F1 to F11 are the
bookmarks, F12 their window. The key does nothing while a text input has the focus, nor in single player. The
overview starts hidden. Its figures are taken once a second; the recent ones are those of the last 10 s:

```
Spieler1 (Host): 0 ms, 0 wdh., ok          on the host: every player's link, as the server sees it
Spieler2: 103 ms, 0 wdh., ok
Server: 103 ms, 0 wdh., ok                 on the others: this machine's link to the server
Züge: 1 da, Vorlauf 4                      turns received and not yet run; the lookahead in turns
Warten (10 s): 3x, 52 ms, längstes 20 ms   waits for a turn of a tick or more
Senden 19,5 KB/s, Empfang 19,8 KB/s        the datagrams' bytes, heads and repeats included
Bilder/s: 80                               frames a second
Sync: ok, geprüft bis 07:17                the desync check (on the others: "Sync: ok"), or "DESYNC seit 07:20"
```

- A link line has the round trip (link.zig `Rtt`), the packets sent again for an overdue ack in the last 10 s (a
  backlog's, or the game messages' after all their copies), and its state:
  "ok", "still 1,2 s" when nothing came from the peer for half a second or more (keepalives come every 100 ms), or
  "getrennt" when the connection is lost. On the host the rates are those of the other players' links; its own goes
  over the loopback.
- The host reads the server in its own process (srv.h `srv_Overview`): the server thread copies every link's figures,
  the players' names and the latest minute the desync check judged every 250 ms. The others know only their own link,
  and of the desync check only the verdicts the session sends (`CMSYS_DESYNC`, on a change); no message carries
  more.
- It is presentation only: it reads the link, netrec's turn figures (`netrec_TurnStats`) and the server's copy, and
  sends, hashes and draws from nothing shared.
- NETSTATS on the command line starts it shown and writes its lines to the trace every 10 s ("netstats: ...", with
  the times it was drawn and its box), so that a run without a window checks it: `zig build netsim -- --netstats K`
  (tools/netsim.zig) prints each such player's last line, and fails when it wrote none.

## A desync: the box and the record

When the server finds the games' state hashes apart (docs/lockstep.md, the desync check), every machine gets its
verdict (`CMSYS_DESYNC`) at the same place of the stream and plays on. Each then (src/desync.c, include/desync.h):

- writes a chat line, "Desync ab 06:31 (Jahr 0): Die Spiele sind nicht mehr gleich.", and the overview shows
  "DESYNC seit 06:31"; when they agree again, "Die Spiele sind ab 06:01 (Jahr 1) wieder gleich.";
- writes its record, `desync\<date>_<time>_p<player>\` in the reguildx folder of the install, whatever the working
  directory (zig-out/run in netsim; include/main.h main_OwnFile):

  ```
  netsum-p1.log      the summary lines of the last minutes (include/netsum.h), from a key minute up to the verdict
  netsum-p1.detail   the key minute's every field, then each later minute's changes
  netsum-p1.ticks    the town bodies' places and angles at every sim step, from two minutes before the first
                     differing one
  nettrace-p1.log    the trace's last 64 KB (kept in memory without NETTRACE too)
  game.ini           this machine's options file
  info.txt           the first differing minute, the player, the build's and the game data's hashes
  ```

- opens a box over the town, once per desync, which the player closes with its button; the game runs on beneath it.
  The host's box also has the button [Abgleichen], which resyncs the games (below); the others' boxes say
  "Der Spieler, der das Spiel erstellt hat, kann die Spiele abgleichen." instead of the host's line:

  ```
  Die Spiele sind nicht mehr synchron!

  Ab Jahr 0, 06:31 Uhr rechnen die Spieler mit unterschiedlichen Städten. Das Spiel läuft weiter, aber nicht mehr
  bei allen gleich. Mit [Abgleichen] übernehmen alle Spieler deinen Stand.

  Jeder Rechner hat seine Daten dazu im Ordner reguildx\desync\2026-12-28_22-26-49_p1 abgelegt. Bitte packt die
  desync-Ordner aller Spieler in ein Zip und schickt es mit einer kurzen Beschreibung an die Entwickler.

                                 [Abgleichen]    [Okay]
  ```

Every machine's netsum hashes the bodies' positions by their bits: a game flag from the host's `[Network]
ExactPositions` (default 1; EXACTPOS on its command line sets it too), so that all hash alike. A difference in the last
bits of a place then shows at its first minute; with `ExactPositions=0` the positions go in by steps of 1/64, which show
it only when it crosses a step.

A game that parts and agrees again many times writes three records at most. The record needs no command line flag:
every network game keeps its last 48 minutes' lines in memory (src/zig/netsum_c.zig, the ring), every 16th minute a
key minute with all fields, so that the ring always reaches back at least 32 minutes to one. The verdict comes a minute
or so after the first differing minute, which so is in the record. What it costs, measured over a 3000-minute game:
the hashes alone 1.0 ms per game minute, with the ring's detail lines 3.1 ms; the ring holds some 5.5 MB. NORING on
the command line turns the ring off (for such a measurement).

A minute's hashes bound where the walks parted to its 55 ticks; the tick ring names the step and the body (src/netsum.c
`netsum_Tick`, src/zig/netsum_c.zig). After every sim step of a network game it keeps each town body's and each fight
body's place and angles (x y z, rotation x y z, by their bits), in the step's order (ch.c `ch_Order`), with the step's
hash, for the last 512 steps (some 9 minutes at the default speed). A body is named by its name's hash and its rank
among the bodies of that name; the steps are counted from the game's first minute. The record's netsum-p1.ticks has
the bodies' names (`body <key> <name> [c<index>]`), then per step a line
`tick <step> year <y> <hh>:<mm> total=<hash> bodies=<n>` and the bodies that changed since the step before
(` <key> x y z rx ry rz`, ` <key> -` gone), all of them at the first. It costs some 7 µs per step, 0.4 ms per game
minute (the scripted run, docs/testing.md), and holds some 2.2 MB.

The pos rows hold what the walks read besides a body's place (include/netsum.h, src/netsum.c `ns_WalkRow`): its other
angles and offset, `hidden` (the walks step around the bodies not hidden), its contacts by name and their flags with
`contactSteps` and `speedScale` (the last path search's), the running action's record (`act.*`, walked from its type
in src/zig/world/action.zig: its type's and its callback's variant; local the stamps of a machine's clock, the scene
universes, a walk's target index and step sound frame) and a walk's `w.path` (its cells hashed) and `w.retryWait`,
the animation slot that moves it (`anim`, `frame`, `subFrame`, `frameTime`, `speed`, `stop*`, `stopRadius`), the morph
and the next animation, the turn's path animation (`turn.*`) and a cart's pulled object. All of it is shared and in
the total, so that a difference is reported at its minute; local are the action's fields above, the flags word (its
bit in the total is `hidden`) and `inflated`, whether the body's model is loaded: the drawing and a
return from an interior (f3init.c `init_AfterTownLoad`) load models; a morph is made for a model not loaded too (ch.c
`ch_MorphMesh`).

What each machine showed is in its trace, as lines `pres: step <n>, ...` with the sim step they follow: the shown
scene, the selected character, the camera object, its flight, the mouse camera, the focused object and the screens'
depth at each change (sv.c `sv_TraceShown`), a character clicked, a building shown (f3init.c `init_ShowBuildingScene`)
with the town bodies it showed or hid, the town shown again with the town bodies it loaded and those it left hidden
(`here`: by this machine alone) or showed, and a morph found cached or not made for a body without a mesh.

Two machines' records compare like their logs: `zig build netsum-diff -- <folder> <folder>` names the first
differing minute, its part, the first step whose bodies differ with those bodies' values (from the .ticks files)
and the fields that differ (tools/netsum_diff.zig rebuilds both states from the key minute).
`zig build netsim -- --desync-state K=N` tests it all with a real desync: player k's game changes a field
after its N-th minute (DESYNCSTATE=, p 0 spyPaid), and the run fails unless every game wrote its record for the
server's minute and showed its box, and netsum-diff on the records names spyPaid. Without a desync test, a run fails
on any record or box.

## The resync

Only the host asks for it, with its desync box's [Abgleichen] (RESYNC on its command line presses it as soon as the
box shows). Every game then takes the host's state where the stream stands (src/desync.c, include/desync.h; the
server's part is src/zig/server/session.zig `Resync`):

1. The host's request (`CMSYS_RESYNC_REQUEST`) goes to the server, which tells every game to close its views
   (`CMSYS_RESYNC_CLOSE`, at a turn like any message). Each leaves what it shows as a load from the menu would: the
   frames above the town's game frame are popped one at a time and leave by their exits (sv.c `sv_CloseViews`), and
   until the load no owed cutscene or question opens and no quick jump enters a building. A test player's dialog
   command, one click's code, ends by itself.
2. Back in the town's game frame (lc.c `ai_GameFrame`) each game says it is ready (`CMSYS_RESYNC_READY`) and waits in
   a box, "Die Spiele werden abgeglichen...", while the town and the turns run on beneath it.
3. Once every game is ready, the server stops the turns at the next minute's end, after the last turn of it, and
   releases no batch; every game gets `CMSYS_RESYNC` there, once it has run every turn before it, and waits for no
   turn while it stands (netrec.c). The messages of the batches already released stay for the first turn after.
4. The host writes its snapshot (docs/saves.md, snapshots) and uploads it packed as the start's game goes
   (`load_size`, `load_block`): some 17 MB of state packed to some 0.7 MB. The server sends it on to every other
   game. A host in a fight, which no save holds, answers `CMSYS_RESYNC_LATER` instead: the turns go on for a minute's
   turns, the games waiting in their boxes, and the server stops them again.
5. Every game loads the host's state over its running game with its own view (its local trailer) and says so
   (`CMSYS_RESYNC_DONE`); once every game has, the turns go on. Its box then says:

   ```
   Die Spiele waren nicht mehr synchron und wurden abgeglichen.

   Jeder Rechner hat seine Daten dazu im Ordner reguildx\desync\2026-12-28_22-26-49_p1 abgelegt. Bitte packt die
   desync-Ordner aller Spieler in ein Zip und schickt es mit einer kurzen Beschreibung an die Entwickler.

                                        [Okay]
   ```

No input is lost: a command sent during the wait goes in its batch after the load. On this PC the wait from the
host's button to the turns going on is some 3 s, most of it the load (some 2 s). `zig build netsim --
--desync-state 1=30 --resync` tests it: the run fails unless every game loaded the host's state at the same minute
and their logs agree on every minute after it.
