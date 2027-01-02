# The sim

The game's rules in Zig, on the game's state. The state lives in C's records; the sim reads and writes it in place.
A player's command is sent to the server, which puts all messages into one order, and every machine applies it on
arrival, so all machines change their state alike.

The server keeps no game: it orders and relays, and the players' identical state decides every message, as in single
player, whose session core runs in the game's process (`docs/network.md`). It relays every message as sent
(`src/zig/server/session.zig`), dropping only a type no handler knows (traced, `drops:`); a group goes on whole once its
end is in. Every machine makes the object, plant, event, crime and party ids as its handlers do, in the server's order
(an event of flag 1, made on one machine only, is counted on all), draws a creation's seed from the simulation's
generator in the handler, and resolves the last created ids (-2 / -3 / -4) as single player does; the checksum log holds
the id counters (`netsum.c`, table g), so an id one machine makes alone shows at once. What the server keeps is the
session: the connections, the lobby, the net flags, the sync barrier, the game speed and the clock, which starts at the
host's save game's (its header, the one part of the save it reads) and gives the day end, the first connection becoming
the day's master. The game follows deterministically from the ordered inputs. No rule or state of the game is in the
server.

## Files

| File | Responsibility | Sees C |
|---|---|---|
| `sim_c.zig` | The game's exports (`pcmd_*`, declared in `include/pcmd.h`): the root of the sim object; ties the steps below together | via `boundary` |
| `anim_c.zig` | A shared body's animation clock and root motion for ch.c (`include/animclock.h`), by the motion table (`world/motion.zig`) it holds | the matrix builder, the game's files, the trace |
| `arrive.zig` | A command's arrival: `decode`, `apply`, the trace line, the slot state | via `boundary` |
| `boundary.zig` | C besides the state: the C record and message types, the local player, sending a message, the slot states, the trace | yes |
| `world.zig` | The game state: ids, value sets, `Building` / `Object` / `Player` / `Event` handles, `World` lookups, `TestWorld` for tests | yes |
| `command.zig` | The list of commands (`Kind`, `Command`), the message header, `encode` / `decode` | no |
| `wire.zig` | The wire pieces commands share: `Words` (31 `i32`), `DecodeError`, `keep`, the name packing | no |
| `apply.zig` | Looks up the issuing player and lets the command apply itself; `ApplyError` and `Effect` built from the commands | no |
| `cmd/*.zig` | One command each: its fields, wire format (`arg_count`, `encode`, `decode`), rule (`ApplyError`, `Effect`, `apply`), trace lines (`writeRefused`, `writeApplied`) and tests | no |
| `cmd_rules.zig` | The test of the commands' rule on the source of `cmd/` (below) | no |
| `sim.zig` | The root of the tests (`zig build test`), everything but the roots and `arrive.zig` | no |
| `game_c.h` | The C headers translated for the sim (`ai.h`, `amt.h`, `cm.h`, `netsum.h`) | — |
| `world_test.c` | The record layouts as the C compiler sees them, compared by a test in `world.zig` | — |

The root is an object of its own (`build.zig` `simObject`), with the records translated with the game's macros. The
job tables `gm_TitleGroups` and `gm_BuildingJobs` the sim reads are `src/gm_jobs.c`.

A new command is a file in `cmd/` and one line each in `command.Kind` and `command.Command`. The dispatch is
`inline else`, generated at compile time: no function pointers, the same code as a hand-written switch.

Rules a command's `apply` follows: it reads only state that is the same on every machine (no interface, selection,
scene, local player or local AI), draws only from the simulation's generator, takes its sin, cos, ... from `dmath`
(`src/zig/dmath/`, the same bits on every machine) and tells a player only through `World.notice`, never by a
message.

The test `cmd_rules.zig` checks every file of `cmd/` (the build lists the folder, so a new file is checked) and
names the file and line of each break: it imports only `std`, `world.zig`, `wire.zig`, `command.zig`,
`apply.zig`, `dmath` (not `game_c`, `boundary.zig`); no `@cImport`, `@extern`, `extern`, `export`, `@embedFile`; no
`@sin`, `@cos`, `@tan`, `@exp`, `@exp2`, `@log`, `@log2`, `@log10` and no rounding function of `std.math` (`pow`,
`atan2`, ...), which take whatever library the link finds; no
`.raw` and no field of `World` or `TestWorld` (the C records and arrays behind the handles); no `std` part that
reads the machine (`time`, `fs`, `process`, `Io.Clock`, ...) and no generator of its own (`rand`, `random`,
`std.Random`, `std.crypto`). Tests in `cmd/` included: they set up a `TestWorld` through its helpers. The
character kinds `player` (this machine's) and `net_player` (another's), which differ between machines, are not
`pub`: a command tells humans apart only through `World.player`.

## A command's way

```
issue (the issuing machine)                 arrive (every machine, in the server's order)
C  lcdom.c / testplay.c                     C  cm.c cm_ExSysMessage
→  sim_c  pcmd_RenameBuilding               →  sim_c  pcmd_Arrived
   world  BuildingName.fromBytes (check)       arrive    arrived
   sim_c  issue                                boundary  messageWords
     boundary  localPlayer (the issuer)        command   decode (untrusted: checked)
     command  encode → Words                   apply     apply → cmd/*.apply (changes the state)
     boundary  sendCommand                     cmd/*     writeApplied / writeRefused → boundary.trace
←  C  cm_SendExSysMessage                   ←  C  the slot state: CM_SLOT_DONE / CM_SLOT_REFUSED
```

The state changes only on arrival, on the issuing machine too. The server relays the command to every machine as
sent: each applies or refuses it alike and traces why, and the issuer's slot state is its own `apply`'s. The netsim
(`tools/netsim.zig`) compares the players' checksum logs, and each test player script's outcomes with every other
machine's (`tools/testplay_check.zig`).

## The seams

| Direction | Where | What |
|---|---|---|
| C calls Zig | `sim_c.zig` only | the `pcmd_*` exports; `sim_MoveBuildingMoney`, `World.moveMoney` for C that every machine runs (seam B) |
| Zig calls C | `boundary.zig`; `world.zig` for `gm_AssignBuilding`, `he_Notice` | sending a message, the trace; a building's owner, a news box |
| Zig reads and writes C's state | `world.zig` (the game's arrays, through `World` and the handles), `boundary.zig` (the local player) | in place, no copies |
| A command pays | `world.zig` `World.money`, `World.moveMoney` (below) | money objects moved, made and removed in place |
| A command hands a building on | `world.zig` `World.assignBuilding` | C's `gm_AssignBuilding` (f3gmt.c), as the ownership message 0x38 runs it |
| A command changes an event | `world.zig` `World.event`, `Event`, `World.now` | a watch's fields (patrol.wait, stage, end, guards, step, round, way), compare and set by the watch's commands; a question's stage and end (`Event.answer`); the game clock (`docs/simulation.md`, seam C) |
| A command announces | `world.zig` `World.notice` | C's `he_Notice` (he.c): a news box on its player's machine only, one event id counted on every machine (`docs/simulation.md`, seam A) |
| C types translated | `game_c.h` → the `game_c` module (`build.zig`, `addTranslateC`) | imported only by `world.zig` and `boundary.zig` |

`command.zig`, `wire.zig`, `apply.zig` and `cmd/` never see C. They run in the tests on a `TestWorld`.

A command pays through `world.zig`: `World.money(holder)` reads a holder's money and `World.moveMoney(payer, payee,
amount)` moves it, as the original's message 0xf did (cm.c `cm_CheckMoveGoods`, `cm_ExMoveGoods`). A `MoneyHolder` is a
player (its inventory), a building (its objects) or an object (the list it holds, a room's); null for the payer or the
payee is none, money that enters or leaves the game; a `Money` is a count of the home town's currency (`World.currency`,
`ai_Towns[ai_TownSlot].moneyGood`, the same on every machine). Money is objects of that good in the holder's
list: the payer's first one pays and is removed at 0, the payee's first one takes it, else a new object at the end of
its list, its id the next of `ai_Ids.nextObjectId`, counted on every machine as B2 counts ids; `moveMoney` refuses
(`NoMoney`, `ObjectsFull`) before it changes anything. netsum.c's table g holds the currency and the counters, the lists
are in the characters' and buildings' rows (a list an object holds within its holder's).

`world.zig`'s interface hands out Zig ids, enums and handles. The one C type in it is a handle's `raw` pointer, which
`sim_c.zig` sets from the pointer C passes in. Values read from C, a save game or a message are converted only with a
check (`std.enums.fromInt`, `fromBytes`, `clamp`).
