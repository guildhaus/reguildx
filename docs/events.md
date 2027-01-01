# The shared events

The original ran an event as copies: one machine's active copy decided (opts 2), the others followed its posts
(passive, opts 4), or only one machine had the record at all (flag 1). An event kind is shared simulation when it is
listed in aishared.zig `shared_kinds` (he.h `he_KindShared`); that list, with a line per kind and its handler, is the
reference for which kinds are shared. Its records are one state on every machine. Every simulation event is of a
shared kind; the kinds that are not shared are each machine's display: the news boxes, the plague's reaper, the tips
and the tutorial, made only where their human plays (flag 1) and local in netsum. The two keep their records in pools
of their own (ai.h `HE_EVENTS`, he.c `he_FreeRecord`): a shared kind's record takes the first free slot of `he_Evts`,
the same slot on every machine; the others take theirs from `he_LocalEvts`, each machine its own, at the slots after
the first pool's (world.h `he_EventAt`). docs/simulation.md has the shared region and the seams this builds on.

## The rules of a shared kind

- **Made everywhere.** Its message makes the record on every machine without copy marks (cm.c
  `cm_MakeLongMessageEvent` takes off flags 1, 2 and 4, single player too), so its handlers have no copy to ask
  for. An older save's marks come off at its load (docs/saves.md). Its alloc handler runs in the events' region
  (`AI_PART_EVENTS`). Every machine counts one event id for an event message, made or not, so no two records share an
  id.
- **Run in id order.** `he_RunEvents` first runs the due shared records in the events' region by ascending id. A
  handler may free any record, its own too. A record made during the
  pass runs from the next minute on. A record whose message asked for every frame (flag 0x10) runs at every minute's
  pass instead, but the ransom, a child's apprenticeship and university, a credit, the robber knights' countdown, the
  history's comment, the investment's return and a computer's master exam, which run once a round at the day end's
  message (`he_RunRoundEvents`), as only the original's round start ran them. The per-frame runners leave the shared
  kinds out, but for a question's window.
- **In-place messages.** In a region a shared kind's `long_message`, `set_he` and `change_player_he` apply in place
  (aishared.zig `sendClassOf`); a record made in place gives its slot the record. A message of a kind that is not
  shared is refused in a region: news are notices.
- **No send slot to wait for.** A record's run starts with its send slot cleared (`exSlot` -1): its sends applied in
  place, and the slot number is each machine's own, which its send ring lends again. A slot's value is read in the run
  that made the send.
- **News are notices** (`he_Notice`), draws come from the events' stream, and a figure, an effect, a sound or a script
  a record shows is each machine's display.
- **Checked whole.** Their rows are netsum's table `sevt`, in the total.

A kind joins by its line in `shared_kinds` once its handlers read and write only what every machine has alike: no
copy's gate, no local player, no per-frame run.

## The kinds

**The town's one records.** The accident, disease and inn simulations, the graveyard workers' event and the town's
routines (the population, the bard, the walks, the daily routine, the market supervisor, the guard patrol, the night
watchman) are one record each for the town, with no character, made in place on every machine where there are none
(he.c `he_MakeTownSims`, `he_MakeGraveyardWorkers`, `he_MakeTownDay`; the ids counted as a message's). The original
made them on one machine (the host, the day master) or one per machine. As one record they run once per minute pass
for the town, so a patrol step, a market trade or a newcomer happens once, whatever the number of machines.
- The simulations visit every character once a round, in a stride drawn from the events' stream, and leave out the
  history's characters.
- `main_EndRound` marks the day's routines due; the next minute makes them with the new day's clock. The mark is in
  netsum's global row and the save, so the round's autosave makes them after its load.
- Where the original's active copy looked for the host's buildings or player, these take the human of the first index
  still playing (`ai_FirstHomePlayer`).
- The guard patrol steps the carts by objId, whatever this machine shows. The night watchman's bell and words play
  only where the town is shown.
- The routine and the walks read a body's room, which is in netsum's total, and its shared action queue, which a
  shown interior's display leaves alone (docs/simulation.md, the interiors).

**A human's own events**: the title period's check, the mission check, the random messages of the day and the
journeyman one of them sends, one set per human, made in place at the weather's point for every human still playing
(`he_MakeHumanEvents`), the random messages' number and types drawn from the events' stream. Where the original read
its local player they read the record's human. A human who left gets no new ones, and his title check and random
messages end unrun. Missions run in single player only: a network game's mode is none. The mission check makes a
human whose mission is done the mission partner in place; his machine then asks him for the next, and his choice is
the player command `mission_end` (src/zig/sim/cmd/mission_end.zig), which every machine applies: the done mission
freed, the next one given (a network dialog's drawn from the simulation's generator), the mission mode set, the
game ended on quit, the partner cleared. The tips and the tutorial's tour and intro stay one machine's presentation,
local in netsum.

**The deaths** (0x71, 0x72) lay the body down and kill the character in place. A stage that waited for the body's
script waits one run instead: the script is each machine's display. The inheritance (`gm_InheritEstate`) and the kill
after it apply in place in that order, so the grave order finds the dead one; its news are notices.

**The town's and the history's events** (the day's disaster, the yearly history's text commands) post their records
as messages, which make them on every machine. A fire's burnings are made in place; the burning building's people
fetch water and its state falls once for the town, while its flames and sounds are each machine's display. The storm
writes the next hours' weather. The plague's reaper is each human's display, made where he plays, its id counted on
every machine.

**The town's daily affairs** (a church's service, the applicants, the council's year, the lease auction, an
alchemist's day) are posted in place on every machine in the day's turn (`he_DailyEventChecks`), where the original's
day master posted them. The council's steps set the history's figures, the elections and the pending election in
place, where the original sent `CMSYS_ELECTION`, which a region has no place for. The church service and the worth
mood search the richest character afresh, as `gm_FindRichest`'s cache is each machine's. An alchemist's day reads
the research in his laboratory, its first record by id (ahm.c `ahm_ResearchState`).

**The dark deeds** (the spying, the sabotage, the beating, the inn's dark corner), each done by a figure spawned for
it, are made by the message a window or a computer's AI sends. The figure's spawn applies in place, so the record
keeps its netId from the alloc on. A sabotage or a beating a watch sees binds the watch in place and keeps the
accusation's crime by its id. A crime's spies get its evidence in the order of the spyings' ids. The dark corner takes
its proofs from the open crimes since its start, lowest crime ids first, where the original walked them from a random
one.

**The kidnapping's ransom and the trial's sentences.** The ransom (0x3d) runs once a round at the day end's message,
after the AP events are summed (`he_RunRoundEvents`), as only the original's round start ran it; its demand (0x3e) is
a question to a human victim and a draw for a computer. The fine and the pillory are made where the trial's message
arrives. A trial's held participant is one a thieves' guild holds as its hostage.

**The quarrels and deeds between two characters** (the threat, the denunciation, the pamphlet, the courtship, the
blackmail, the insult and its duel challenge, the intimidation, the lover) are made by the message a window or a
computer's AI sends, and their rounds, payments and ends run in place. A character's release
(`gm_ReleaseCharacter`) ends its courtships, affairs, blackmails and insults in place on every machine. The insult's
fight party has the insulter's home's human for its host. The denunciation and the duel challenge are questions to a
human judge or challenged (a day, two hours): a denunciation unanswered, or to a computer, is decided by the original's
draw; a duel challenge unanswered is declined. The window's own posts (a courtship's gift, an affair's end) reach every
machine as messages.

**The education, the feasts, the trials and the meetings** (a child's apprenticeship and university, a home's feast
and its invitations, a kontor's carousal, the accusation's trial, the circus tent's play, the inn's regulars' table)
are made by the message a window or a computer's AI sends, and their rounds, payments and news run in place. The
trial's crimes are handed over in its alloc, which keeps the answer, and handed back in place when a participant is
released; the suitor hears the answer where he is a human or the partner another home's, as the original's machine
told him, and the trial's party has the suitor's home's human for its host. A healing and a gypsy camp's show are
errands: their characters leave them as an errand's workers do.

**The gypsy's curses, the secret room's deeds and the used goods' events** (the gypsy's approach 0x9d, its curse
0x9e and slowdown 0x9f; the secret room's paralysis, poisoning, forged evidence and spy hunt 0x99 and the domicile
0x9b; the used goods' effect 0x76, sending home 0x77 and skill bonus 0x82; the petty loss 0xa3 and the event good
0xa4) are made by the message a window or a computer's AI sends, and their rounds, payments and news run in place.
The secret room's agent is spawned in the alloc and kept by its netId. The effect's emitter is each machine's
display: the record ends by its time, and its emitter then lets its particles die out on its own.

**The transports, the construction, the research and a building's sale, room upgrade and demolition** (0xf, 0xd,
0xc, 0x1b with its buyer's new master 0x6e, 0x1f, 0x20) are made by the message a window, a computer's AI, a trade
watch, the guard patrol or a death's estate sends, and their legs, payments and news run in place:
- A transport's route answer is read in the run that sent it and kept as refused or not, its cart's goal dummy drawn
  from the events' stream. Its arrival news is left out only where the news' player plays while his transport window
  shows the goal (`he_NoticeQuickjumpShown`, the event id counted on every machine). The cart does not walk on inside a
  home it arrives at, whose scene is loaded only where it was shown.
- The construction pays and makes its building in one run each, its `from` is the building on every machine, and the
  town's height map is built anew in place (`cm_RebuildTownGround`), where the original sent `CMSYS_REBUILD_HMAP`. Its
  site shows each stage's props on every machine, whatever it shows, from stage 0 on, as their names say (he_b.c
  `he_RunConstruction`, `he_ShowConstruction`). A load keeps the site as the saved scene holds it: a stage's pass
  skips a light already shown, which its parent of a later stage hides in one pass and its own name shows in the next,
  so a further pass would turn it over. The room upgrade shows the building's scene anew in place.
- A sale's buyer is drawn from the events' stream; the new master is hired in the alloc of 0x6e and kept by his netId.
  The sale window's withdrawal ends the record by its post on every machine.
- The demolition frees the building's own carts, wherever they are. A cart of another building parked in it goes back
  to its building's list with its load and drives home (cm.c `cm_SendCartHome`), where the original freed it with the
  building and left its man standing; a cart whose building is gone too is freed, its body with it
  (f3gmt.c `gm_FreeObjectExtra`).

**The credits, the staff's events and the alchemist's research** (a credit 0x23, the money messenger 0x27, a master's
hire 0x07, a promotion 0x32, a dismissal 0x31, a worker who quits 0x33 or steals 0x34, the alchemist's new recipe
0x95, a place's research 0x96 and a share's training 0x97) are made by the message a window, a computer's AI, the
round's settlement, a random message or a gypsy's curse sends, and their rounds, payments and news run in place:
- A credit runs by the round at the day end's message (`he_RunRoundEvents`), as only the original's round start ran
  it (flag 0x10); an ended one (paid back, its partner gone) is freed at the next minute. The payback window ends it by
  its post and waits for it, and the credit lists leave out an ended one, so a loan is paid back once. A bank's offers
  are the interface's, drawn outside the simulation for its machine's player (netsum local).
- A master's spawn is read in the run that sent it and kept by his netId.
- A promotion drops the rank, posts its stage and makes the model anew in place, on every machine in the same run:
  the body's script, each machine's display, is stopped for good where its exit still runs.
- A dismissal or a worker who quits sees his building as it was before his field cleared it.
- A theft's good and a research's recipe are drawn from the events' stream. The research events are errands: the
  alchemist joins the laboratory's group in place and leaves it as an errand's workers do. The order's comment of the
  selected workers plays on the machine whose player ordered it.

**The offers and the ceremonies** (an offer for a building 0x21, a held character's bribe to the jailer 0x39, the
passed master exam 0x26, a title 0x69 and a skill's new level 0x6a) are questions to a human (below), made by the
message their window, the day's rank check, a computer's citizenship or a training sends:
- An offer asks a human master at once, and a bribe a human jailer: yes sells or frees, no refuses, another click
  refuses the offer and ends the bribe unsaid, as the original's did. A computer decides at the record's end, as the
  original's did, by the events' stream. An offer whose building has another master by then is refused.
- A ceremony gives what it tells once due, on every machine: the exam its new job and the other humans' notices, the
  title the character's rank; the window only shows it, its button, a right click or Enter closing it.

## The questions

A question is a shared kind whose record asks its character, a human, in a window of the event bar:
- The record waits in the stage `HE_QUESTION_ASKING` until its end. Per frame only its window runs: it opens on the
  machine where the asked character plays, and its click (yes, no, or any other button to dismiss) sends the player
  command `event_answer` (event id, stage, answer) and keeps the window shut until the record moves on. The window is
  presentation: one that cannot open waits for a free slot, and the bar's room frees no shared record.
- On arrival every machine checks the command: the record is a question, it asks the issuer's character and still
  waits in the asking stage; a second or late answer is refused alike. It sets the answered stage and the end to the
  clock, so the record runs at the next minute's pass.
- The run decides in the events' region on the answer, on the time's end (the kind's rule for no answer), or, for a
  computer asked, by its own rule from the events' stream.

A question kind needs its line in `shared_kinds` and in world.zig `Question` (whose build fails on a kind that is not
shared), its window opener (`he_SetQuestionWindow`), its click where it shows more than the answer
(`he_SetQuestionClick`), and its run handler on the asking and the answered stages.

Each question's own rule is in its run handler. Those the original asked in a box that waited for a click (the master
exam's announcement, the election's award, the donation, the offers and the ceremonies) ask without an end while
their human plays. A dismissed window of the graveyards' offers refuses at once.

## The errands

The work orders, trainings and crimes the AI gives itself (include/he_errand.h, src/he_errand.c), a human's as a
computer's, and the crews of the town guard and the robbers are shared kinds (`he_IsSharedErrand`): one record on
every machine, their alloc and runs in the events' region, no posts, no copies.
- Their sends apply in place (the goods, the hire's spawn, the plant), and a run reads a send's value in the run that
  made it (the production's make, the sale's object, the customer spawned, an attack's fight party).
- The room moves go by message in place; joins and leaves apply in place. A worker leaving the last job of the herbs,
  the animals or the master's production ends it in place. An ended record is freed at once; its workers leave it
  then.
- The player's windows move a worker into or out of a job by the command `job_move`, which every machine applies on
  arrival; a job waiting for its first workers starts work in that move. A join is refused while the building's master
  runs it.
- The personnel books' hire of a worker for a row is the command `hire_worker`: at its arrival every machine has the
  building's running worker hire ask for the row too, or starts a new one for it.
- What they send applies in place, the skill training's level up and the passed exam too. The trade watch's
  transports are made in place.
- A burglary or a robbery the watch sees binds it in place by `watch_bind`'s rule, reading only the guards in the
  town, whose bodies every machine has alike, and not the claims in flight. A fight's host is the human of the first
  index still playing; a loot without a fight draws from the region's stream.
- Where the original freed a job with its workers still on it (a training, a kidnap or an audit cancelled), they leave
  it in place in every game. A character left on a freed record has the freed reference as his job in every game
  (`he_DetachFreedJob`, `WORLD_REF_FREED`): the next record made in that slot is an unrelated one, which his next move
  would end, free or recount, and in a network game it may differ between machines.
- The ambush's idle walks and waits draw from the events' stream once for the town, where each copy drew its own; it
  counts only members in the town as at its place.

**The graveyard owner's haunting** (0x88) is no errand but runs as one: its sends in place, the haunter's leave on his
way ends it, and back home the record is kept for its years, in which its owner does not haunt that victim again.

**The graveyards' events** (he_grave.c):
- The graveyard workers' event is one record for the town. It skips a graveyard without an owner, on which the
  original's loop hung. Its theft message names the graveyard's owner; the original's named the player's index, which
  is no character's netId, so no theft was ever made. The theft goes on while the owner's opinion of the worker is -26
  or below.
- The meeting makes its fog in place; the fog's script is each machine's display, its id local in netsum.
- The seance's pact: 72 hours later its human pays, or his descendants, else he, lose their health, in place.
- The plunder offer and the grave lease offer are questions with the original's end (six hours, from 23:00 the next
  noon); their answers' grave orders apply in place.
