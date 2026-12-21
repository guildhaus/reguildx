# The sim

The game's rules in Zig, on the game's state. Today the state still lives in C's records; the sim reads and writes it
in place. A player's command is sent to the server, which puts all messages into one order, and every machine applies
it on arrival, so all machines change their state alike. The server keeps its own copy of the state for its own rules
(it allows or refuses a sale, a fight, ...), so it applies every command as well, before it relays it.

Where the server is heading: to an orderer and relay only. Its copy of the state is partial and drifts from the
players' (its rule code is a twin of the game's, kept equal by hand), and a message it refuses by that copy is
applied by no machine, while single player, which has no server, lets the client's handler alone decide. So the
steps are: its refusals are traced and listed by the netsim (`server_main.c` `srv_TraceRefused`); it relays every
well-formed message and the players' identical state decides, as in single player (`srv_Exec`); ids, seeds and
event ids are made on every machine alike; its state is deleted. The goal is a game that follows deterministically
from the ordered inputs. Until then no rule or state is added to the server; a twin changes only to stay equal to the
game's. Since the third step the server runs its handlers on a copy of each message and relays it as sent: every
machine counts the object, plant, event and crime ids as its handlers make them, in the server's order (an event
of flag 1, made on one machine only, is counted on all), draws a creation's seed from the simulation's generator
in the handler, and resolves the last created ids (-2 / -3 / -4) as single player does. The checksum log holds
the id counters (`netsum.c`, table g), so an id one machine makes alone shows at once.

## Files

| File | Responsibility | Sees C |
|---|---|---|
| `sim_c.zig` | The game's exports (`pcmd_*`, declared in `include/pcmd.h`): the root of the game's sim object; ties the steps below together | via `boundary` |
| `sim_srv.zig` | server.dll's one export, `pcmd_Arrived`: the root of the server's sim object, which issues no commands | via `boundary` |
| `arrive.zig` | A command's arrival, the game's and the server's: `decode`, `apply`, the trace line, the slot state | via `boundary` |
| `boundary.zig` | C besides the state: the C record and message types, the local player, sending a message, the slot states, the trace (the server's own `netsum_Trace`, `server_main.c`, writes it into the server's trace) | yes |
| `world.zig` | The game state: ids, value sets, `Building` / `Object` / `Player` handles, `World` lookups, `TestWorld` for tests | yes |
| `command.zig` | The list of commands (`Kind`, `Command`), the message header, `encode` / `decode` | no |
| `wire.zig` | The wire pieces commands share: `Words` (31 `i32`), `DecodeError`, `keep`, the name packing | no |
| `apply.zig` | Looks up the issuing player and lets the command apply itself; `ApplyError` and `Effect` built from the commands | no |
| `cmd/*.zig` | One command each: its fields, wire format (`arg_count`, `encode`, `decode`), rule (`ApplyError`, `Effect`, `apply`), trace lines (`writeRefused`, `writeApplied`) and tests | no |
| `cmd_rules.zig` | The test of the commands' rule on the source of `cmd/` (below) | no |
| `sim.zig` | The root of the tests (`zig build test`), everything but the roots and `arrive.zig` | no |
| `game_c.h` | The C headers translated for the sim (`ai.h`, `amt.h`, `cm.h`, `netsum.h`) | — |
| `world_test.c` | The record layouts as the C compiler sees them, compared by a test in `world.zig` | — |

The two roots are two objects (`build.zig` `simObject`), each with the records translated with its artifact's
macros. Zig compiles only what a root reaches: the server's never reaches the local player or sending, which
server.dll does not have (`ai_PlayerId`, `cm_SendExSysMessage`). The state the sim reads is defined in both (the
server's in `src/srv/`); the job tables `gm_TitleGroups` and `gm_BuildingJobs` are one unit of both,
`src/gm_jobs.c`.

A new command is a file in `cmd/` and one line each in `command.Kind` and `command.Command`. The dispatch is
`inline else`, generated at compile time: no function pointers, the same code as a hand-written switch.

Rules a command's `apply` follows: it reads only state that is the same on every machine (no interface, selection,
scene, local player or local AI) and draws only from the simulation's generator.

The test `cmd_rules.zig` checks every file of `cmd/` (the build lists the folder, so a new file is checked) and
names the file and line of each break: it imports only `std`, `world.zig`, `wire.zig`, `command.zig`,
`apply.zig` (not `game_c`, `boundary.zig`); no `@cImport`, `@extern`, `extern`, `export`, `@embedFile`; no
`.raw` and no field of `World` or `TestWorld` (the C records and arrays behind the handles); no `std` part that
reads the machine (`time`, `fs`, `process`, `Io.Clock`, ...) and no generator of its own (`rand`, `random`,
`std.Random`, `std.crypto`). Tests in `cmd/` included: they set up a `TestWorld` through its helpers. The
character kinds `player` (this machine's) and `net_player` (another's), which differ between machines, are not
`pub`: a command tells humans apart only through `World.player`.

## A command's way

```
issue (the issuing machine)                 arrive (the server first, then every machine, in the server's order)
C  lcdom.c / testplay.c                     C  srv/cm.c cm_ExSysMessage (the server) / cm.c cm_ExSysMessage
→  sim_c  pcmd_RenameBuilding               →  sim_srv / sim_c  pcmd_Arrived
   world  BuildingName.fromBytes (check)       arrive    arrived
   sim_c  issue                                boundary  messageWords
     boundary  localPlayer (the issuer)        command   decode (untrusted: checked)
     command  encode → Words                   apply     apply → cmd/*.apply (changes the state)
     boundary  sendCommand                     cmd/*     writeApplied / writeRefused → boundary.trace
←  C  cm_SendExSysMessage                   ←  C  the slot state: CM_SLOT_DONE / CM_SLOT_REFUSED
```

The state changes only on arrival, on the issuing machine too. The server applies the command to its own state, then
relays it to every machine whether it applied or not: each machine refuses it alike and traces why, and the issuer's
slot state is its own `apply`'s. The netsim (`tools/netsim.zig`) compares the `pcmd:` outcome lines of the server's
trace (`nettrace-server-<pid>.log`) with every player's: they show the state before, so a server whose copy did not
follow differs.

## The seams

| Direction | Where | What |
|---|---|---|
| C calls Zig | `sim_c.zig` (the game), `sim_srv.zig` (the server) only | the `pcmd_*` exports |
| Zig calls C | `boundary.zig` only | sending a message, the trace |
| Zig reads and writes C's state | `world.zig` (the game's arrays, through `World` and the handles), `boundary.zig` (the local player) | in place, no copies |
| C types translated | `game_c.h` → the `game_c` module (`build.zig`, `addTranslateC`) | imported only by `world.zig` and `boundary.zig` |

`command.zig`, `wire.zig`, `apply.zig` and `cmd/` never see C. They run in the tests on a `TestWorld`.

`world.zig`'s interface hands out Zig ids, enums and handles. The one C type in it is a handle's `raw` pointer, which
`sim_c.zig` sets from the pointer C passes in. Values read from C, a save game or a message are converted only with a
check (`std.enums.fromInt`, `fromBytes`, `clamp`).
