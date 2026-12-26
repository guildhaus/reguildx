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
  `netsim -- --solo --record --minutes 1600 --testplayer 0=../../tests/testplay/sp.txt`, then
  `zig build netreplay -- netrec-p0.rec`.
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
- Phase 3: the tools (home machine, shared region, AI streams), the AI's errands on every machine (3a), the
  round's AI (3b), the choice (3c), every action's execute (3d) and the masters of the computers' businesses (3e) on
  every machine. `ai_IsLocalMaster` is gone. The players' production settings are shared state, changed by a player
  command (3f.1); a player's business's errands are made on every machine, and the windows move workers into and
  out of jobs by a player command (3f.2); a player's business's masters run on every machine with the computers' and
  `ai_IsLocalJob` is gone (3f.3a); the round's figures that the masters and the windows book are shared state, the
  windows' by a player command, and every machine clears them at the day end (3f.3b); a player who leaves keeps his
  businesses running with his last settings on the machines that play on (3f.4). The simulations' one-machine events
  (accident, disease, inn, graveyard workers) run each character on its home machine, the used-up good is sold from
  home, and the day's weather is one roll on every machine; `ai_CanAct` and `ai_IsLocalWorker` are gone (3g).

Remaining:
- **Phase 4**: events without active copies.
- **Phase 5**: the simulation out of the cutscenes and interiors.
- **Phase 6**: the simulation's state owned by Zig.
- **Phase 7**: player commands throughout.

## Next: phase 4

Phase 4 is planned and tracked as epiq tickets, one per step below (Later phases); each step leaves the game agreeing
and follows the Rules.

### Risks

- **Local reads not yet found.** The map of phase 3 comes from reading the code. The region's detector catches event
  sends, the total catches state that parts, and the streams in the global row catch a read that only changes the
  number of draws.
- **Rooms.** The computers' masters read them on every machine (`ai_Chars[x].scene->group == bld->id`, netsum's
  `~room`, `~scriptRoom`). If they stop agreeing (the interior re-entry tick), phase 5's interior work comes first.
- **Timing.** Applied in place, a decision's effects are seen by later decisions in the same minute (no duplicate
  hire, a group's conflict decided by the pass order). Deterministic; the balance shifts slightly toward fewer
  duplicate orders.
- **Cost.** Each machine computes what single player computes; not measured.

## Later phases

- **4. Events without active copies.** The one-machine events and the decisions of `he_RunQuickList` and
  `cm_UpdateParties` run in the tick on every machine. The whole-record posts (`he_SendFeastGuestGone`,
  `he_SendProtectionAnswer`) and the `CMSYS_AP_EVENT` message disappear; the events go into the total; one save for
  every machine. With it, the day master's tasks (main.c `main_BeginPlayerRound`, `CM_NET_MASTER`), modelled on amt.c
  `amt_FillTownOffice`'s in-place path, in this order:
  1. An ordered point: the tasks run in the `AI_PART_ROUND` region at a message every machine applies (as
     `gm_DayIncomesArrived`), not at the master's frame; `main_DayStep` goes, and a step that reads a field after
     its own send reads it before (main_SettleRound's opinion after `cm_SendRelations`).
  2. In place: the relations loop, `ai_RollCharFlags`, `gm_UpdateWorthMood` (f3gm.c `gm_FindRichest`'s cache is
     each machine's), `ord_UpdateStatistics`.
  3. The incomes: `gm_EndDayIncomes(3)` with `gm_DayIncomesArrived`'s clears (`CMSYS_DAY_INCOMES` goes),
     `gm_CharacterUpkeep`, `gm_PayAllCharacterWages`.
  4. `gv_SendCrimes` (its job events' search).
  5. The new characters: `gm_DailyCharacters`, `he_SpawnFounders`, `hmt_FillCouncils` (`cm_KeepValue`, deaths and
     the baptism from home, news by `he_Notice`).
  6. `main_SettleRound` with `gv_GraveyardTurn`.
  7. The offices: `amt_CheckOffices` (the deputies, office 0x22, the town offices in place, the town building's send
     from home, now `cm_IsDayMaster`), main.c's `amt_UpdateOffices`.
  8. `gv_CheckRankUps`, `main_UpdateFigures` (the master exam 0x24 from home).
  9. The events the master posts: `he_DailyEventChecks` (the yearly elections' `HE_HANSE_POLITIK`, the lease
     `HE_PACHT`), `ord_UpdateMessageEvent`, a new game's `he_PostEvent3a` / `3b` / `A6`.
  The yearly history's seed (hst.c `CMSYS_SEED`) is display. The council session's elections are phase 5's.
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

Open, by the phase that resolves it:
- **Phase 4**: an ended errand's record stays up to a minute.
- **Phases 4 and 5**: the round's figures that events and fights book (burglaries, gangs, ransoms, loot, customers,
  constructions, the fees of sabotage, spying and brawls) and the mission totals they roll into are booked on the
  machine that runs them; netsum keeps them local. Original bug: the pickpocket gang 0x61 books its takings only
  when its leader is the local player (he_person.c, 0x54a7b0, `AICHAR_PLAYER`), so a gang whose event another
  machine runs leaves its human's report without them; recommended: book for any human once the gang runs on every
  machine (phase 4).
- One unexplained desync in building objects (buildings 53 and 18, the host only, one run in three), not seen since.
  netsum's `obj` table names the field if it recurs.
- **Phase 4**: the graveyard's haunting 0x88 (he_grave.c `he_RunHaunting`, an event, not an errand) puts its undead
  on and off its job on the active copy alone. A computer reaches it only with a gargoyle head, ruins or angel
  statue in its graveyard, which computers do not buy.
- **Phase 4**: the events (`evt`) are not in the total: active copies change records before or without a post, a
  post carries only clocks, stage and tail, and some passive copies end early (0x72). The construction's `from` is
  set on the active copy only.
- **Phase 4**: the flag 2 events the choice reads run their handlers on every machine; a handler that writes a word
  on one machine only would part the choice.
- **Phase 4**: the evidence pairs' slots differ between machines (netsum hashes them as a set); a scan that takes the
  first pair could pick differently.
- **Phase 4**: the ambush 0x48's passive copies draw on their own in its stage 1 (he_c.c); the protection check
  (`he_NoProtectionEvent`) reads fields of the protection 0x62 that only its posts carry.
- **Phase 4, the day master's tasks**: the original gives the day master's own player (`ai_PlayerChar`) what no
  machine-independent rule decides, so it depends on who is master that day: main_SettleRound's foreman and work
  order of the kinds 0xb .. 0xd and its equipment message 0x1b (0x53a520), the ownerless buildings it hands to him;
  grave.c `gv_GraveyardTurn` treats his graveyard as unowned (0x4f1de0); amt.c `amt_ElectDeputies` leaves him out
  (0x4e88a0); `amt_FillTownOffice` builds the town building for him (0x4e8dc0); `he_SpawnFounders` counts his
  buildings as nobody's (0x53f6b0); `he_PostEvent67` auctions only his buildings (0x540c90); the ord visits go
  to him (0x4f9220). Each needs a rule before its step moves; recommended: every human alike, as single player
  treats its one player.
- **Phase 4**: `GAME_SOLO` rules that exist only for the split authority: cm.c `cm_MakeLongMessageEvent`, cmfight.c
  `cm_EndFightScene`.
- **Phase 4, then one save**: a network load desyncs (each machine loads its own save, whose event copies and homes
  differ; the minute runs again from its first tick).
- **Phases 4 and 5**: decisions still sent from one machine: transport legs (`he_TransportStadtStadt`'s rand()), an
  event's characters idling (`he_CharacterBehavior`), room moves from one-machine events, `sv_IsAtDoor`,
  `watch_bind`'s choice of guards.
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
  and a computer's hunt for animals 0x15 only in a local experiment; the crime masters' kidnap 0x3c and attack 0x49;
  the graveyard's grave care 0x8d and the owner's decay 0x89 and plunder 0x8a (the run's graveyard has no compost
  heap, necromancer's tower, ruins or angel statue and no raised dead), and the animals 0x15 (a herbalist that makes
  the toad slime or the toad drink) only in a local experiment; a fighter with the shadow dagger only in a local
  experiment (the forced fight's first attacker and defender given it, both sides by the players' orders or by the
  computers'); a human's building without a production setting (one bought in the tutorial while the player is a
  computer, an older save's), which the master letter's command makes, only in the unit tests.
- **netsim and full screen**: a full-screen game elsewhere on the PC keeps netsim's games from getting a Direct3D
  device. Postponed.
