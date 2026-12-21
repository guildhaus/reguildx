---
name: migrate-player-command
description: Migrate a player action from C to a Zig player command (src/zig/sim/cmd/), sent as CMSYS_PLAYER_CMD and applied by every machine on arrival. Use when the user asks to convert, port or migrate the next command, a field delta/value send, or a UI action to the sim.
---

# Migrate a player command from C to Zig

Read `src/zig/sim/README.md` first (the files, the seams). The examples to copy are `cmd/labour.zig` and
`cmd/rename_building.zig`.

## 1. Understand the C original

- Find the call site in the interface (mostly `src/lcdom.c`) that sends the change: `cm_BeginFieldBlock` +
  `cm_AddFieldValue` / `cm_SendFieldDeltas` / `cm_SendFieldValues`, or another `cm_Send*`.
- Note: the record fields written, their valid values (the UI's sliders, lists, input limits), and who may do it
  (owner `isOwnedBy`, master `isMasteredBy`, other). Check how the original game's receiver handles it (`cm.c`).
- Ask the user if who-may-do-it or the value range is unclear. Do not guess a rule.

## 2. `world.zig`: the state the rule needs

- Add accessors one field at a time on the handle (`Building`, `Player`): read returns as stored, write takes only a
  type that holds valid values (an enum, a range type with `fromInt` / `clamp`, a checked struct like `BuildingName`).
- Add every field read to the layout table in `world_test.c`.
- No C types in the public interface; a body `//` comment names the C function a lookup follows.

## 3. `cmd/<name>.zig`: the command

One file, the same pieces as the examples: fields; `arg_count`, `encode`, `decode` (explicit words, untrusted input:
check everything, settings `clamp`ed, `wire.keep` for unchanged); `ApplyError`, `Effect` (what was before), `apply`;
`writeRefused`, `writeApplied` (`pcmd: <name> by <issuer> building <id> ...`); tests (wire layout, round trip, refuses
garbage, apply, refusals change nothing, the trace lines).

`apply` reads only state equal on every machine: no interface, selection, scene, local player, local AI or `rand()`.

Then in `command.zig` append the kind to `Kind` (never reorder or reuse a number) and the line to `Command`. Shared
wire pieces go to `wire.zig`.

## 4. The C side

- `sim_c.zig`: `export fn pcmd_<Name>(...) callconv(.c) c_int` as the others: wrap the C pointer, check the input,
  `boundary.localPlayer()`, `command.encode`, `boundary.sendCommand`; -1 when nothing is sent. Trace the issue.
- `include/pcmd.h`: the declaration, and the command in the header's list (fields, range, UI, what it was before).
- The call site: replace the old send with `pcmd_<Name>`; send only when the value changed. Mark it
  `/* the port's: ... (pcmd.h) */`.

## 5. The test player

- `src/zig/testplay.zig`: a script command in `commands` (signature: `b` building, `v` integer, `t` text) and the doc
  comment's list and example.
- `include/testplay.h`: the `TP_*` value, in `commands`' order. `src/testplay.c` `tp_Run`: its case.
- `tests/testplay/p0.txt`, `p1.txt`: a few lines using it, including one that is refused or skipped on purpose.

## 6. Verify

```bat
.toolchain\zig\zig fmt --check src/zig
.toolchain\zig\zig build
.toolchain\zig\zig build test
.toolchain\zig\zig build netsim -- --minutes 1500 --timescale 10 --testplayer 0=../../tests/testplay/p0.txt --testplayer 1=../../tests/testplay/p1.txt
```

The netsim must report the players' logs as equal. In `zig-out/run/nettrace-*.log` check the `testplayer:` and
`pcmd:` lines for each script line: applied (on both machines), refused, not issued or skipped as intended. Report what ran and its result; do not commit unless asked (message style: `sim: <what>`).
