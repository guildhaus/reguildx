# The network game: goal and plan

How the network game works today is in docs/lockstep.md. This document states where it is going and what comes next.

## The goal: everyone computes

Every machine runs the AI, the events, the parties and the fights from shared state with shared generators. Only the
player inputs (player commands) and the session's messages travel. The session orders the inputs; every machine's
state follows from the start and the inputs (a deterministic lockstep). Single player is a one-player session on the
same path.

The original split authority between machines, and that is what goes away:
- the AI's share of the characters by netId modulo the players: one machine thinks for a character and sends what
  it decided;
- the events' active copies (`HE_OPT_ACTIVE`, `he_IsActive`) and the one-machine events (`HE_OPT_ONE_MACHINE`): one
  copy decides, the others take its posts;
- owner-decides-and-sends patterns (a fight's weapon loss, the start dialog's bribe and escort rolls, transport legs,
  an event's characters idling);
- rand() as the deciding machine's local generator.

## Rules

- **No new "one machine decides and sends" mechanism.** What every machine can compute, every machine computes.
- **A subsystem a change touches moves to everyone computes**, completely: its gate, its draws, its sends, the events
  it reads and its local reads move together.
- **Until phases 4 and 5**, an event a decision creates (and a group that holds one) is sent only from the
  character's home machine (`cm_SendFromHome`, `cm_HomeBegin` / `cm_HomeEnd`); the decision itself runs everywhere.
- **Mixed states**: a part runs either in a shared region on every machine or on its home machine alone, never both.
  A shared part never reads a field a home part writes in place. Each part's fields go into netsum's total when it
  moves, so the in-game desync check finds a break at its first minute.
- **The quality bar**: the game behaves as intended from a player's point of view. Other dice rolls are fine; a
  feature that silently stops working is not.
- **Original bugs** are fixed when confirmed against the original binary (the address in the comment) and approved
  by the user. Until approved, they are listed under Open issues and kept as the original behaves.

## Tests

The check for every change:
- the unit tests: `.toolchain\zig\zig build test`;
- one unpaced scripted netsim run with jitter:

```bat
.toolchain\zig\zig build netsim -- --minutes 2900 --profession 0=51 --profession 1=69 ^
  --testplayer 0=../../tests/testplay/p0.txt --testplayer 1=../../tests/testplay/p1.txt ^
  --jitter 0=1 --jitter 1=2 MO_MONEY
```

  It passes when the logs agree, the server relayed every message, no desync was reported, every script line's
  `expect` holds and no detector line appears.

Only when relevant:
- **Single player record and replay**, for a change that single player runs differently:
  `netsim -- --solo --record --testplayer 0=../../tests/testplay/sp.txt`, then `zig build netreplay -- netrec-p0.rec`.
- **A paced run** (`--pace --timescale 1 --frame-sleep 1=30`), only for a change to the pacing itself (netrec.c's
  paced sync, the catch-up, `NR_WAIT_MS`, the session's turn schedule on wall time, TIMESCALE), the window's input
  path or the input's delay.
- **A 3-player run** (`--players 3`) after a step that changes which machine is home.
- Code the scripted run does not reach gets a test player line or test setup (docs/lockstep.md) where one is cheap,
  otherwise a local experiment (forced decisions, not committed) whose logs must agree.
- Now and then: record on one PC and replay on another CPU maker or Windows version.

## Phases

Done:
- The Zig server, linked into the game; the C server and server.dll are gone.
- The lockstep clock with turns and a fixed message order; the fixed sim tick; single player on the session core.
- Hardening: the in-game desync check, netsum's markets, history, events and objects, the build and data hashes in
  the hello, TESTSETUP as a game flag.
- Foundations: deterministic math, single player's seed in the message stream, record and replay of single player,
  the jitter mode, the generators' state in saves, a netsim network load.
- Phase 3 up to 3d: the tools (home machine, shared region, AI streams), the AI's errands on every machine (3a), the
  round's AI (3b), the choice (3c) and every action's execute (3d) on every machine. `ai_IsLocalMaster` is gone.

Remaining:
- **3e**: the masters of the computers' businesses.
- **3f**: the players' masters and the production settings command.
- **3g**: the remaining gates.
- **Phase 4**: events without active copies.
- **Phase 5**: the simulation out of the cutscenes and interiors.
- **Phase 6**: the simulation's state owned by Zig.
- **Phase 7**: player commands throughout.

## Next: the rest of phase 3

Each step: the part runs in a shared region on every machine (its draws on its stream, its plain and reply sends in
place, its event sends from home), its local fields go into netsum's total, and its gate goes.

### 3e: the masters of the computers' businesses

`ai_RunMasterEvaluation` and `ai_UnloadCarts` for owners that are not human move to every machine one building group
at a time (ai.c `ai_MasterGroup`; a group moves by `ai_MasterGroupShared`). The production workshops, the herb,
perfume and tailor workshops, the raw materials (forest, quarry, mine), the graveyard and the gypsies run there. Left,
in this order: the crime masters (`AI_MASTERS_CRIME`, their events 0x3f, 0x40, 0x49, 0x61, 0x64), the bank and the
long-distance trade (`AI_MASTERS_MONEY`).

- A group moves whole: its steps share the master's budget, flags1b4 and the work tables.
- The raids' end in `sv_MoveToGroup` (`cm_SendExSetHE(-1)`, the crime masters' workers) is refused in a region; it
  needs the errands' in-place end (he_errand.c).
- A worker hired from a crime business carries the crime master's `AI_CHF_STAFF_CHECKED` from his home machine
  (netsum's `flags1c8.staff`, in the total for the moved groups' workers) until the round clears it; it goes with
  the crime group.
- Local reads to remove: the room tests of the other groups (`ai_Chars[x].scene->group == bld->id`); with the last
  group the factor `ai_NumPlayers` in `ai_WorkLoad` and the count `ai_TradeMsgCount` go. `amt_Flip` (amt.c) is the
  offices', not the masters'.
- One-machine code that takes a worker of such a business out of his job must do it by message, as the accident and
  the illness do (he.c `he_LeaveJob`) and the errands' handlers do (he_errand.c `he_ErrandMoveOut`): still in place
  in the training 0x16 (he_c.c). netsum's `job` names any other.
- An errand whose alloc handler puts its workers on the job puts them there on every copy (he_errand.c
  `he_ErrandPassiveBegin`, as for the herbs 0x14, the animals 0x15 and the harvest 0x28): still on the active copy
  alone in the training 0x16 (`he_AllocStudy`).
- Prerequisite: the rooms agree on every machine (netsum's `~room`, `~scriptRoom` have so far). Where they do not,
  phase 5's interior work comes first.
- Before moving the crime group: a run that reaches its errands. The graveyard's grave care 0x8d, training 0x8f and
  the owner's decay 0x89 and plunder 0x8a ran only in a local experiment (the run's graveyard has no compost heap,
  necromancer's tower, ruins or angel statue and no raised dead). The animals 0x15 need a herbalist that makes the
  toad slime or the toad drink (a building type the run's computers do not reach).
- After 3e: a 3-player run, and a `--drop` run to show that a leaver's computers and businesses run on.

Player-visible: a trade's or job's effect comes a turn earlier.

### 3f: the players' masters

The production settings (lcmap.c `ai_Settings`, `ai_ProdSetting`: a building's goods weights, made on demand with a
seed from rand(), changed by the owner's window, never sent, saved per machine) become shared state:
- every machine makes a building's record alike, its seed from the master evaluation's stream;
- the owner's window changes it by a player command (brought forward from phase 7);
- the saves keep it on every machine alike.

Then `ai_IsLocalJob`'s human rule goes, and so do the kind tests (`AICHAR_PLAYER` on the own machine,
`AICHAR_NETPLAYER` elsewhere) in `ai_DrawSettingGood`'s callers and `ai_SettingFactor`. `renovationSpent` (the
players' renovations and upgrades, ai.c `ai_BuyUpgrade`) goes into the total.

**A player who leaves**: his businesses run on with his last settings; his character stays a human who does nothing.

### 3g: the remaining gates

- he_person.c's simulations (`he_IsAtWork`, `he_IsSimCandidate`, `he_FindGuestInn`) and he_grave.c
  `he_GraveyardRunsHere` move onto `ai_IsHome` (the one-machine events stay until phase 4).
- The round's master tasks (`CM_NET_MASTER`: main_SettleRound, the daily characters, wages, offices, event checks,
  rank ups, char flags, founders, councils) and the elections in the council cutscene: a track of their own, before
  or with phase 4. The model is amt.c `amt_FillTownOffice`'s in-place path.
- lcdom.c's used-up good and main.c's single player cart visibility read `ai_HomePlayer` (`ai_CanAct` goes).
- The round's weather: `main_EndRound` sends `CMSYS_WEATHER` from every machine; only one roll is meant.

### Risks

- **Local reads not yet found.** The map of phase 3 comes from reading the code. The region's detector catches event
  sends, the total catches state that parts, and the streams in the global row catch a read that only changes the
  number of draws.
- **Rooms.** If they stop agreeing (the interior re-entry tick), 3e waits for phase 5.
- **Timing.** Applied in place, a decision's effects are seen by later decisions in the same minute (no duplicate
  hire, a group's conflict decided by the pass order). Deterministic; the balance shifts slightly toward fewer
  duplicate orders.
- **Cost.** Each machine computes what single player computes; not measured.

## Later phases

- **4. Events without active copies.** The one-machine events and the decisions of `he_RunQuickList` and
  `cm_UpdateParties` run in the tick on every machine. The whole-record posts (`he_SendFeastGuestGone`,
  `he_SendProtectionAnswer`) and the `CMSYS_AP_EVENT` message disappear; the events go into the total; one save for
  every machine.
- **5. The simulation out of the cutscenes and interiors.** Parties and fights run on every machine; the bodies'
  positions live on the simulation's side, whatever scenes a machine has loaded.
- **6. The simulation's state owned by Zig.** The records main.c's globals hold (characters, objects, buildings,
  events, markets, history, generators, clock) move into one Zig state that hands the same symbols to C. Save,
  netsum, load and comparison work on it whole; snapshots (rollback, resync) become possible.
- **7. Player commands throughout**, ordered by hazard (the event answers given in dialogs first), each designed so
  the tick and the AI can call its apply directly (the migrate-player-command skill).

## Open issues

Pending decisions:
- **The fight is not in the total**: only its members have its rows. Option: a second hash per party in the state
  hash message, compared among the games that send one.
- **No resync after a desync**: the check warns and the games play on apart. A resync needs a network load that
  agrees.
- **What a save leaves out**: the markets' daily statistics and offers, the transports' travel30, some building data,
  the scene objects' list order, every walk's plan, the animals and shared scripts. A loaded game parts from the
  continued one from its second minute. Options: append them to RGXSTAT1 one by one (after phase 4), or keep the
  original's "a load is a new start".
- **The patrol's guards** (original bug): the patrol 0x43 moves its guards into its group at each stage and never
  out (he_person.c `he_RunPatrol`; the three `sv_MoveToGroup` calls at 0x545a45, 0x545c10 and 0x545f5a all join),
  so its end leaves them on the freed record: not idle for the guard master until another move takes them, and on
  their home machine a later record in that slot holds them. Options: move them out at the end, as the other
  errands do (recommended, with the crime masters' group), or keep.

Open, by the phase that resolves it:
- **3e**: the other groups' `AICHAR.budget`, jobs and errand groups are local; an ended errand's record stays up to
  a minute; the event searches outside a region go by slot, which differs between machines.
- **3e**: one unexplained desync in building objects (buildings 53 and 18, the host only, one run in three), not seen
  since. netsum's `obj` table names the field if it recurs; perhaps the host's master.
- **Phase 4**: the graveyard's haunting 0x88 (he_grave.c `he_RunHaunting`, an event, not an errand) puts its undead
  on and off its job on the active copy alone. A computer reaches it only with a gargoyle head, ruins or angel
  statue in its graveyard, which computers do not buy.
- **Phase 4**: the events (`evt`) are not in the total: active copies change records before or without a post, a
  post carries only clocks, stage and tail, and some passive copies end early (0x72). The construction's `from` is
  set on the active copy only.
- **Phase 4**: the flag 2 events the choice reads run their handlers on every machine; a handler that writes a word
  on one machine only would part the choice.
- **Phase 4**: two machines simulate one character's disease (`he_IsSimCandidate` is `ai_IsLocalWorker ||
  ai_CanAct`).
- **Phase 4**: the evidence pairs' slots differ between machines (netsum hashes them as a set); a scan that takes the
  first pair could pick differently.
- **Phase 4**: `GAME_SOLO` rules that exist only for the split authority: cm.c `cm_MakeLongMessageEvent`, cmfight.c
  `cm_EndFightScene`.
- **Phase 4, then one save**: a network load desyncs (each machine loads its own save, whose event copies and homes
  differ; the minute runs again from its first tick).
- **Phases 4 and 5**: decisions still sent from one machine: transport legs (`he_TransportStadtStadt`'s rand()), an
  event's characters idling (`he_CharacterBehavior`), room moves from one-machine events, `sv_IsAtDoor`,
  `watch_bind`'s choice of guards.
- **Phase 5**: while a fight runs on one machine only, town bodies part there by small steps (`pos`: a defender's
  own body, an event's extra created during the fight), seen only in a local experiment with a long cart fight.
- **Phase 5**: interior walks take ticks only where the interior is loaded, so a character may re-enter the town at
  another tick on a machine that shows it (not seen so far).
- **Phase 5**: the fight's owner draws (weapon loss, the start dialog's bribe and escort rolls); the quick way of a
  host with no member (`cm_RunFight` with `cm_SkipEvents`).
- **Phase 5**: a save between a party's run and its end makes a load ask its owner again; a lost connection's
  character is unknown with a save that lacks `ai_HomeChars`.
- **Record and replay**: a loaded single player game's replay parts from its recording by one position step of one
  or two bodies from its second minute (likely a frame outside the turns while the town is set up); a network game
  loaded from a save cannot be replayed.
- **Deterministic math**: functions the link takes from zig's compiler_rt are musl's by the toolchain's choice, not
  dmath's; run-time lookups (GetProcAddress) are not checked; no replay across CPUs yet.
- **Not reached by the scripted run**: many actions run only in local experiments (offices' privileges, guild house
  powers, the master builder, credits, denunciation, dark corner, gypsy actions); never run at all: the play 0x46, a
  computer's trial, the cannon tower 0x42, the graveyard owner's (0x3d) way 0; the graveyard owner's ways 2 and 3
  and a computer's hunt for animals 0x15 only in a local experiment.
- **netsim and full screen**: a full-screen game elsewhere on the PC keeps netsim's games from getting a Direct3D
  device. Postponed.
