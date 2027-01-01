# Lockstep

Every machine of a game computes the one shared world itself, from the same start and the same inputs in the same
order. Only the players' inputs travel; no machine sends another the state it computed. Single player is the same
game: a session of one player in the game's own process.

The details live in the topic documents:
- docs/network.md: the server, the transport, the lockstep clock, single player's session, a player who leaves;
- docs/simulation.md: the fixed tick, the seams, the shared region, the AI, parties and fights;
- docs/events.md: the shared events, the questions, the errands;
- docs/saves.md: what a save keeps for the shared world;
- docs/drawing.md: the drawing between ticks;
- docs/testing.md: netsum, recording and replay, netsim, the test player, checking a change.

## What travels

The server (src/zig/server/) keeps no game state. It puts every machine's messages into one order and relays them:
- the player's inputs: the player commands (`CMSYS_PLAYER_CMD`, src/zig/sim/cmd/) and the original's messages a
  window or a computer's decision sends;
- the session's system messages: the turns, the minutes (`CMMSG_TIME`), the day end, the barriers' answers.

Every machine runs each message's handler at the same tick, in the same order. A handler never sends a follow-up
that every machine can compute: every machine writes it in place (docs/simulation.md, seams). Where the original
gave a decision to one machine (an event's active copy, the day master), the port runs it on every machine alike
wherever it can: the AI in its shared region, the shared event kinds (docs/simulation.md, docs/events.md). What still
runs on one machine sends its result as a message, which then reaches every machine in the one order.

## Turns and lookahead

The game's time is ticks of 14 ms (`TB_TICK_MS`). The server hands it out in turns of about two ticks
(`CMSYS_TURN`); a game runs a turn's ticks and answers `CMSYS_TURN_DONE` when it has used them up.
- A message a game sends after its k-th TURN_DONE belongs to batch k. The server holds it until every game has
  acknowledged turn k + 1 and turn k + L has gone, then relays the batch, by slot, right before turn k + L + 1. The
  batches and turns alternate, so the order of the stream follows from the games' messages alone, never from the
  network's timing.
- L, the lookahead, is the number of turns the server keeps in flight beyond the one the games need next. The host's
  `[Network] Lookahead` sets it in ms (112 by default, 4 turns; at least 56). While L turns cover the round trip and
  a frame, no game waits; a longer delay makes every game wait for the slowest, only while it lasts.
- The price is the input's delay: an input made during turn k runs at the start of turn k + L + 1, on every machine.
- Single player has no lookahead: there is no round trip to cover, and an input runs at the next frame's turn.

The rules:
- Shared code runs only at a message point: a message's handler, the minute step or a tick's step.
- Inside the turns, never poll for an answer. A wait for an own message draws frames (cm.c's cm_Await*) or goes on in
  stages when the answer arrives; a loop that polls without a frame would wait forever, and a detector stops it.

docs/network.md has the server's side and the game's.

## The fixed tick

All shared state changes in ticks, the same ticks on every machine. A frame runs the ticks that are due, 1 to 8, and
draws; a tick's step does the same whatever number of ticks its frame takes. Inside the turns a tick runs its step
only when a turn gave it. docs/simulation.md has the tick's steps and what they read.

## The generators

A shared draw never comes from an unseeded rand(), and a new generator is seeded by reading simrng's state, not by
drawing from it, so the shared sequence does not shift.
- **simrng** (src/zig/world/simrng.zig, PCG32): the simulation's generator. Single player's seed travels as
  `CMSYS_GAME_SEED` (SEED= or the clock). A network game starts it at 0 while the city loads, then takes the host's
  seed from the mission mode message; a loaded game takes the saved state.
- **The AI's streams** (`simrng_Ai*`): one stream per part of the AI that runs on every machine (the round, the
  characters, the masters, the events), each seeded at its part's first region. Inside a region, rand() and
  util_Random* draw from the part's stream (rng.c `rng_StreamBegin`).
- **Scope generators** (rng.c `rng_ScopeBegin`): the animals' and each shared script's.
- **The fight's generator** `cm_CutRandom`, seeded with the party's seed.
- **The presentation generator** (`rng_PresRandom`): display scripts, a fight's sounds. Nothing shared draws from it.
- **rand()**: each machine's own. A handler that seeds it first (hire, creation, raise dead, crime) and the weather's
  roll draw alike everywhere; every other use is local.

## Deterministic math

Every machine computes the same bits, whatever its CPU or Windows version:
- float and double arithmetic in SSE2 (target pentium4), each operation rounded to its type; no fast-math, no FP
  contraction (`-ffp-contract=off`), no x87 arithmetic;
- the rounding functions only from dmath (src/zig/dmath/, `dm_*`: musl's sin, cos, tan, atan, atan2, acos, log10,
  copied so a toolchain update cannot change them, and lrintf by integer steps);
- float to int by C's truncation or `dm_lrintf`, never by a rounding mode;
- the modes fixed (src/fpenv.c `fpenv_Fix`): MXCSR round to nearest without flush to zero or denormals as zero, and
  the x87 unit's rounding to nearest, before a frame's messages and ticks, at each tick and after each frame, so that
  a driver, an overlay or Direct3D (created without `D3DCREATE_FPU_PRESERVE`, which sets the x87 unit to single
  precision, kept) cannot change them for the simulation; the trace names the first change found (`fpenv: ...`).

include/dmath.h is included first in every C unit: it maps those names to `dm_*` and makes the other rounding
functions compile errors. Presentation that wants the runtime's writes the name in parentheses, `(pow)(x, y)` (the
gamma ramp, the only one). tools/mathimports.zig checks the linked exe on every build: a math import from the C
runtime other than pow and `__setusermatherr` fails it. The player commands' rule (src/zig/sim/cmd_rules.zig)
forbids `@sin` and its kin in cmd/.

## Presentation never feeds back

Each machine shows the shared world its own way: its camera, its shown scene, its interiors, its windows, its sounds
and the drawing between ticks (docs/drawing.md). Nothing shared reads any of it:
- nothing shared runs per frame or reads frame time, the camera, the shown scene or a draw-only field;
- positions inside buildings are each machine's: an interior is loaded only where it is shown; a body's shared place
  there is its scene, queue, spot and hand (docs/simulation.md, the interiors);
- a machine's own bodies (a display script's figures, a stand-in, a cutscene's copies, a shown fight's copies after
  its end) take list slots after the shared ones; shared code never finds them, and shared walks never meet them;
- a cutscene runs on a copy of its party and sends only the player's inputs: a question's answer
  (`CMSYS_PARTY_ANSWER`) and single player's pause of the shared bodies while it plays (`CMSYS_SCENE_PAUSE`); a fight
  is simulated on every machine whether or not it is shown;
- news is a local output (`he_Notice`), never a message; every machine counts the event id it would have taken;
- display scripts, idle animations, flames and fight sounds draw from the presentation generator or rand();
- what a player picks on the screen becomes a message, which carries no matrix.

netsim's `--view-chaos` checks it (docs/testing.md): each machine's camera, shown room, panel, windows and options
change by themselves, differently on each, and the logs still agree.

## The desync check

src/netsum.c hashes the shared state at every minute's message point, in every game. Every game sends its total
(`CMSYS_STATE_HASH`); the server compares a minute once every game in it has sent one, traces the first minute that
differs and tells every game (`CMSYS_DESYNC`), which shows it as a chat line and plays on, until the host resyncs the
games (docs/network.md, the resync). A part that runs on every
machine has its fields in the total, so a break shows at its first minute. docs/testing.md has what the total covers
and how to find the first differing field.

Games that differ play on to their end. What they apply can then not fit: a message's object, building or cart that
another machine has and this one has not, a sync that only one machine sends. Each such path skips the
message with a trace line (`he: ...`, `cm: party ...`, the server's `desync: ...`) instead of crashing or waiting for
good; in games that agree none fires. Once the server has said they differ (`Hashes.ever_apart`, `cm_GamesApart`),
a sync that the same connection's next one finds still held is answered, and a SYNC barrier still missing a sync after
`apart_sync_ms` is released.
