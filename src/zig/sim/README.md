# The sim

The game's rules in Zig, on the game's state. Today the state still lives in C's records; the sim reads and writes it
in place. A player's command is sent to the server, which puts all messages into one order, and every machine applies
it on arrival, so all machines change their state alike.

## Files

| File | Responsibility | Sees C |
|---|---|---|
| `sim_c.zig` | The exports C calls (`pcmd_*`, declared in `include/pcmd.h`); ties the steps below together | via `boundary` |
| `boundary.zig` | C besides the state: the C record and message types, the local player, sending a message, the slot states, the trace | yes |
| `world.zig` | The game state: ids, value sets, `Building` / `Player` handles, `World` lookups, `TestWorld` for tests | yes |
| `command.zig` | The list of commands (`Kind`, `Command`), the message header, `encode` / `decode` | no |
| `wire.zig` | The wire pieces commands share: `Words` (31 `i32`), `DecodeError`, `keep`, the name packing | no |
| `apply.zig` | Looks up the issuing player and lets the command apply itself; `ApplyError` and `Effect` built from the commands | no |
| `cmd/*.zig` | One command each: its fields, wire format (`arg_count`, `encode`, `decode`), rule (`ApplyError`, `Effect`, `apply`), trace lines (`writeRefused`, `writeApplied`) and tests | no |
| `sim.zig` | The root of the tests (`zig build test`), everything but `sim_c.zig` | no |
| `game_c.h` | The C headers translated for the sim (`ai.h`, `amt.h`, `cm.h`, `netsum.h`) | — |
| `world_test.c` | The record layouts as the C compiler sees them, compared by a test in `world.zig` | — |

A new command is a file in `cmd/` and one line each in `command.Kind` and `command.Command`. The dispatch is
`inline else`, generated at compile time: no function pointers, the same code as a hand-written switch.

Rules a command's `apply` follows: it reads only state that is the same on every machine (no interface, selection,
scene, local player or local AI) and draws only from the simulation's generator.

## A command's way

```
issue (the issuing machine)                 arrive (every machine, in the server's order)
C  lcdom.c / testplay.c                     C  cm.c cm_ExSysMessage, CMSYS_PLAYER_CMD
→  sim_c  pcmd_RenameBuilding               →  sim_c  pcmd_Arrived
   world  BuildingName.fromBytes (check)       boundary  messageWords
   boundary  localPlayer (the issuer)          command   decode (untrusted: checked)
   command  encode → Words                     apply     apply → cmd/*.apply (changes the state)
   boundary  sendCommand                       cmd/*     writeApplied / writeRefused → boundary.trace
←  C  cm_SendExSysMessage                   ←  C  the slot state: CM_SLOT_DONE / CM_SLOT_REFUSED
```

The state changes only on arrival, on the issuing machine too.

## The seams

| Direction | Where | What |
|---|---|---|
| C calls Zig | `sim_c.zig` only | `pcmd_SetLabour`, `pcmd_RenameBuilding`, `pcmd_Arrived` |
| Zig calls C | `boundary.zig` only | `cm_SendExSysMessage`, `netsum_Trace` |
| Zig reads and writes C's state | `world.zig` (`ai_lpBuildings`, `ai_Chars`, through handles), `boundary.zig` (`ai_PlayerId`) | in place, no copies |
| C types translated | `game_c.h` → the `game_c` module (`build.zig`, `addTranslateC`) | imported only by `world.zig` and `boundary.zig` |

`command.zig`, `wire.zig`, `apply.zig` and `cmd/` never see C. They run in the tests on a `TestWorld`.

`world.zig`'s interface hands out Zig ids, enums and handles. The one C type in it is a handle's `raw` pointer, which
`sim_c.zig` sets from the pointer C passes in. Values read from C, a save game or a message are converted only with a
check (`std.enums.fromInt`, `fromBytes`, `clamp`).
