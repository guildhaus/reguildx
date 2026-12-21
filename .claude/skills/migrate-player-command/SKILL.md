---
name: migrate-player-command
description: Migrate a player action from C to a Zig player command (src/zig/sim/cmd/), sent as CMSYS_PLAYER_CMD and applied by every machine on arrival. Use when the user asks to convert, port or migrate the next command, a field delta/value send, or a UI action to the sim.
---

# Migrate a player command from C to Zig

Read `src/zig/sim/README.md` first (the files, the seams). The commands already in `src/zig/sim/cmd/` are the
examples to copy; read at least two.

## 1. Understand the C original

- Unless the user names the command: list the field sends left in the interface and take the smallest one whose
  state fits an existing handle in `world.zig`; say which ones you passed over and why.
- Find the call site in the interface that sends the change: `cm_BeginFieldBlock` + `cm_AddFieldValue` /
  `cm_SendFieldDeltas` / `cm_SendFieldValues`, or another `cm_Send*`.
- Note: the record fields written, their valid values (the UI's sliders, lists, input limits), and who may do it.
  Check how the original game's receiver handles it (`cm.c`), and the server's (`src/srv/cm.c`).
- The server keeps its own copy of the state and applies every command too (`sim_srv.zig`). Find whether the server
  reads the fields (`grep` them in `src/srv/*.c`: a rule of its own, such as a sale's reserve in
  `cm_ExSellObjekt`) and say so in the report: its copy follows only through its own apply. The rule's reads must
  be state the server keeps as the players do; the original server left out some (it gave the computers no crest,
  which the crest rule reads: the port's `src/srv/f3gmt.c` `gm_CreateCharacter` now does). Where it lacks one,
  make the server's twin of the game's code compute it as the game does, and say so in the report.
- Never add or extend a rule or state of the server's own (`src/srv/*.c`): no new check in a server handler, no
  new field or global only the server keeps. The server is being reduced to putting the messages in order
  (`src/zig/sim/README.md`); change a server twin only to keep it equal to the game's, until the server's state is
  removed.
- Never stop to ask: decide every open point yourself, by the game's intention, and report each decision with its
  evidence. Find the intention in the C original: what the UI allows (who may open the window, which values its
  controls offer, what it disables), how the game's own code uses the fields, and the comments in the headers.
  - Who may and which values: enforce in `apply` what the UI strongly suggests (only the owner reaches the window, a
    slider's range, a disabled choice), even when the original receiver did not check it.
  - A field only some records have (a member of a union by building class, record kind, ...): refuse a record of
    another class or kind, since the same bytes mean something else there.
  - A field delta that carries the new value rather than a difference: set the value, do not add it.
  - Leave out a rule the evidence does not clearly support, and say so in the report.

## 2. `world.zig`: the state the rule needs

- Add accessors one field at a time on a handle (a new handle only if none fits): read returns as stored, write takes
  only a type that holds valid values (an enum, a range type, a checked struct).
- Add every field read to the layout table in `world_test.c`.
- State outside the record (a table indexed by a record's field, the same on every machine) is read through `World`.
- A field inside an anonymous struct or union of the record is reached by its C name with `cField`; the layout test
  finds it the same way.
- No C types in the public interface; a body `//` comment names the C function a lookup follows.
- No magic numbers, in code or tests: every base, count, limit or id comes from a named C constant (`c.<NAME>`). If C
  has none, add a `#define` to the C header of the record and use it in Zig and in the C function you migrate.

- Every C global `world.zig` reads must exist in server.dll too (its units are `build.zig`'s `server_sources`;
  the server defines most of the state in `src/srv/`): a global only the game has is a link error of server.dll.
  Give the server the same definition, never a copy of its values: a table goes into a unit both link, as
  `src/gm_jobs.c`.

## 3. `cmd/<name>.zig`: the command

One file, the same pieces as the existing commands: fields; `arg_count`, `encode`, `decode` (explicit words,
untrusted input: check everything; a scale is `clamp`ed, a choice is refused with `BadValue`; `wire.keep` for
unchanged); `ApplyError`, `Effect` (what was before), `apply`; `writeRefused`, `writeApplied`
(`pcmd: <name> by <issuer> <target> ...`, the target as what the command acts on, if anything); tests (wire layout,
round trip, refuses garbage, apply, refusals change nothing, the trace lines).

`apply` reads only state equal on every machine: no interface, selection, scene, local player, local AI or `rand()`.
`zig build test` fails, naming the file and line (`src/zig/sim/cmd_rules.zig`, the list in `README.md`), when a
file of `cmd/`, its tests too, imports anything but `std`, `world.zig`, `wire.zig`, `command.zig`, `apply.zig`,
uses C (`@cImport`, `extern`, ...), reaches past the handles (`.raw`, a field of `World` or `TestWorld`), reads
the machine (`std.time`, `std.fs`, ...) or draws (`rand`, `std.Random`, `std.crypto`). A test that needs to set
up or compare a record gets a `TestWorld` helper in `world.zig` (`setOwner`, `setListHolder`, `objectsBytes`, ...).

Then in `command.zig` append the kind to `Kind` (never reorder or reuse a number) and the line
`<kind>: @import("cmd/<name>.zig")` to `Command`; nothing else lists the commands (their tests run through `Command`).
Shared wire pieces go to `wire.zig`.

## 4. The C side

- `sim_c.zig`: `export fn pcmd_<Name>(...) callconv(.c) c_int` as the others: wrap the C pointer the target comes as
  (if any), trace the issue, check the input (tracing why it was not issued, -1), then `return issue(.{ .<kind> =
  ... })` (the local player, `command.encode`, `boundary.sendCommand`; -1 before a game).
- `include/pcmd.h`: the declaration with its comment (what it sets, the send slot, when -1). The header has no list
  of the commands; do not add one.
- The call site: replace the old send with `pcmd_<Name>`; send only when the value changed. Mark it
  `/* the port's: ... (pcmd.h) */`. Update the C function's header comment where it describes the old send.

## 5. The test player

- `src/zig/testplay.zig`: a script command in `commands` (its signature from the argument kinds documented there)
  and the doc comment's list and example.
- `include/testplay.h`: the `TP_<NAME>` value, its index in `commands` + 1 (`zig build test` fails otherwise,
  `src/zig/testplay_c.zig`). `src/testplay.c` `tp_Run`: its case.
- The scripts in `tests/testplay/`: a few lines using it, including one that is refused or skipped on purpose. Every
  line ends with its expected outcome (`expect applied`, `expect refused <Error>`, `expect not issued`,
  `expect skipped`, `expect issued`, `expect unparsed`; the doc comment of `testplay.zig`); the header comment says
  why, not again what.

## 6. Verify

```bat
.toolchain\zig\zig fmt --check <the .zig files you changed>
.toolchain\zig\zig build
.toolchain\zig\zig build test
```

Then run the netsim with the test player scripts, as the command in the scripts' header comment gives it.

The netsim must report the players' logs as equal, that the server applied the commands as every player
(`the server applied the <n> player commands as every player`), and each script's lines as expected
(`player <k>'s script ...: <n> lines, <n> as expected, 0 not reached`): it checks every line's outcome on the
issuing machine against its `expect`, and that every other machine had the same outcome (`tools/testplay_check.zig`).
It also lists the messages the server's copy refused by type, relayed or not, and fails when the server dropped a
message or refused one of a type not in its `kept_refusals` (`tools/netsim.zig`): report such a failure.
A line it lists as not reached lies after the run's end: lengthen `--minutes` rather than leave it. At least one line
should change the state; if the game cannot reach such a case, say so: the change is then covered only by the unit
tests.

Report what ran and its result, and every decision you made in step 1 with its evidence; do not commit unless asked
(message style: `sim: <what>`).
