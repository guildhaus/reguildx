# Saves

A save must bring the shared world back alike on every machine (docs/lockstep.md). The save format version stays
0x1005a: the port appends its blocks to a full save, and the original reads up to the routes and ignores them.

## The port's blocks

- `RGXTICK1` (ls.c `ls_WriteGameTicks` / `ls_ReadGameTicks`): `tb_GameTicks`. Time stamps in saved records count
  this tick.
- `RGXSTAT1`, length first, so a later version appends and an older reader skips the rest: simrng's state, rand()'s
  state, `ai_nSeedMission`, the animals' generator and clocks, single player's place in its minute, the AI's streams,
  `ai_HomeChars`, whether the day's town routines are due and the applicants' next sex. A save without it loads with
  simrng seeded 0, the streams unseeded and the homes taken from the netId share; one whose block ends early leaves
  the missing parts at those defaults.

The upgrade effect's mark lives in f3init.c's table while the game runs (`init_MarkUpgrade`); the save writes it into
flags13 (0xa0) as the original did, and a load moves it back out.

## Loading the shared events

A save holds records as its machine had them, copy marks included; a load makes them one state again:
- It takes the copy marks off the records of the shared kinds (he.c `he_ShareLoadedEvents`).
- A record that was one machine's own copy under its own id (a town simulation, the graveyard workers', a network
  game's copies of the day's routines) is dropped and made anew after the streams (`he_RemakeLoadedTownSims`,
  `he_RemakeLoadedTownDay`). Every human still playing gets the own events he has none of
  (`he_MakeLoadedHumanEvents`). The population, the bard and the walks, made by message with one id everywhere, keep
  their records.
- A network game's town and history events with copy marks are dropped (each was one machine's record or followed its
  machine's own draws); the plague, whose copies took every change from its active copy's posts, keeps its record.
- A network game's records with copy marks of the kinds the original made on one machine (the ransom demand, the
  fine, the pillory, the denunciation, the duel challenge, the carousal, the healing and the gypsy camp's show, whose
  characters leave them, the gypsy's curse and slowdown, the petty loss, the event good, the sending home, the
  research, the room upgrade and the demolition, whose buildings lose their marks, a bought building's new
  master, a master's hire, the money messenger, the staff's dismissal, quitting and theft, the alchemist's research
  and training, a building's offer, a bribe and the ceremonies of a passed exam, a title and a skill's level) or
  whose copies missed changes their active copy did not post (the pamphlet, the blackmail, whose partners lose their
  marks with it, the university, whose child may be sent again, the domicile, the credit) are dropped. Single player
  keeps them, and its denunciation or duel challenge not yet shown asks its human anew.
- An older record that still waits for a send slot (a deed's figure, an errand's sale or spawn, a haunting's walk,
  a council's due, a secret room's agent or walk, a transport's route, a construction's payment or building, a
  master's spawn, a promotion's rank drop) is let go of the slot and goes on, or ends, as the handler's
  `he_ShareLoaded*` says. A single player's offer or ceremony whose window was shown asks again. A trial
  waiting for its crimes' hand-over takes the answer the crimes show: held for it, or refused.
- An election's award with copy marks is dropped in every game: the original's was one machine's.
- The event bar's records' handlers run once to show their windows again (ls.c `ls_FixupAfterLoad`), but a shared
  kind's: its question's window opens per frame.

- An older save's message queues may hold an AP event's message (`CMSYS_AP_EVENT`, received or still to send),
  which nothing takes on arrival: the load registers its AP event (ls.c `ls_TakeQueuedApEvents`).

A load restarts every walk and action, the animals and the scripts.

## Network saves

Each machine of a network game saves and loads its own copy (`Gamedata\network\<name>[-<SAVETAG>].SAV`). The round's
autosave waits for the acks of the humans still in the game. A loaded network game's host sends the server only the
start of its .SRV's header, for the clock (docs/network.md, the start). A network game loaded from a save cannot be
replayed (docs/testing.md).
