/* The record and replay of a network game (src/netrec.c): a client writes every message it receives, and one copy
   of the game runs again from that file without a server, so that its checksum log (netsum.h) can be compared with
   the recording run's. A step towards deterministic lockstep: the simulation should be a function of the messages
   alone, and a replay shows what else it depends on. Off unless the command line asks:

     NETRECORD           writes netrec-<process id>.rec in the working directory
     NETRECORD=<file>    writes <file> (a name without blanks; tools/netsim.zig --record gives netrec-p<k>.rec)
     REPLAY=<file>       runs the recording <file> in place of the network: no server, no socket; the copy starts
                         as the recorded one did (the host with HOST=<players>, a client as with IP=), takes the
                         recorded messages in their order, drops its own sends, and ends (exit code 0) when the
                         recording is used up. tools/netreplay.zig (zig build netreplay) runs it and compares.

   Why the client's received stream: it is all the input a machine gets from outside (the relay sends a sender's
   own messages back to it, with their send slot, src/zig/server/session.zig, so they are in it too), in the order the
   machine took them, and recording it needs no server or protocol change. It starts with the first message after
   the connection (the server's hello answer, then the lobby, the game transfer, the start) to the end of the run.

   When each message is fed back: by the poll, the count of the message layer's receives (cm_ReceiveMessages
   while a connection is open) since the connection. A message the recording took in poll n is given in the
   replay's poll n (or the first one after, the replay never runs ahead), so the messages reach the game in the same
   batches between the same steps of its own code. Code that polls by the clock (sv_RunFrame every 7 ms, waits with
   a timeout) still runs a different number of frames between two polls in a replay: what that changes is part of
   what a replay finds. A recording is replayed by the build that made it: another build may take other paths
   between the polls.

   The answers to this machine's own sends carry its send slot (cm_TxStates_tbl, which waiting code asks; a
   handler given one treats the message as its own). The replay's own AI may send more or fewer messages of a kind
   than the recording did, so its slots move: an answer goes to the replay's first unanswered send of its type
   with the same content, else to its n-th send of that type when the recorded send was the n-th, else to a spare
   slot far from those in use (the handler still sees an own message; no waiting send gets a foreign state).

   What else a copy's own code depends on, made the same in a replay (from the connection on, its first send or
   poll): rand(), the game thread's local generator its own AI draws from, is seeded then (SEED=<n> gives this
   copy's seed, else the clock; the recording keeps it), and so are the clock values the code seeds with
   (netrec_Clock). The time base: the game's thread takes the ticks at its syncs (every poll and every frame's
   event pump, netrec_Pump), and the recording holds how many it took at which sync; a replay takes them at the
   same syncs, so its frames, polls and timeouts fall where the recording's did. The window's input (keys,
   buttons, the cursor) is left out from then on (netrec_InputOff): a background window's cursor would otherwise
   steer the hover picks, and a replay has no input.

   The file: "RGXNREC1", then little-endian u32 fields: version (2), ai_GameFlags, ai_NumPlayers, the size of
   cm_GameNet and its bytes, the length of the (upper-cased) command line and its bytes, the seed of rand(), and
   the time base at the start (d3_Time, tb_Calls, tb_AnimTick, tb_OddTick, tb_SlowCount). Then records, each a
   byte kind, u32 poll, u16 length and that many bytes: 'R' a message received, 'S' a message this machine queued
   to send (a part of a split one too), each a G17MSG from its type as the network carried it; 'T' the time base's
   ticks taken (u32), its u32 the sync's number instead of the poll. A replay compares its own sends with the
   recorded ones, the n-th of a type with the recorded n-th: the sends that differ (more than recorded, another
   size, content or slot) and those it did not make are counted, the first noted in its checksum log ("# replay:
   ...", with its poll: the earliest sign of another path), the first 20 traced; it ends with exit code 0 when all
   were equal and the clock steps fell at their syncs, 4 when not. Its end depends on the recording alone: a file
   that ends with received messages may hold only part of that poll's (its copy was stopped while writing), so the
   replay ends before that poll; past the recorded clock steps its clock stands. */
#ifndef NETREC_H
#define NETREC_H

/* reads NETRECORD / REPLAY= from the (upper-cased) command line; a replay's file is read here */
void netrec_Configure(const char *cmd);
/* nonzero while a recording is being replayed */
int netrec_Replaying(void);
/* the replayed recording's host: its number of players, 0 for a client (then cm_GameNet holds the recorded game) */
int netrec_ReplayHost(void);

/* the message layer polls the network (cm_ReceiveMessages, while a connection is open) */
void netrec_Poll(void);
/* a wait of the message layer without a connection: the counted ticks run, unless the clock is the network's
   (a record, a replay, LOCKSTEP: it moves at the syncs alone) */
void netrec_Unconnected(void);
/* a message was received (the record) */
void netrec_Received(const void *msg);
/* a message was queued to send (the record; a replay compares it) */
void netrec_Sent(const void *msg);

/* the frame's sync point (sdl3_PumpEvents): the game's thread takes the time base's ticks (see above; in every
   game, the timer only counts them: tb.c), TB_FRAME_TICKS at most, and runs their simulation steps with those a
   poll owes (tb_Run) */
void netrec_Pump(void);
/* The port's LOCKSTEP (docs/zig-server.md), a network game's clock unless NOLOCKSTEP: the time base runs on the
   game's thread from the connection on, as in a record, and inside the server's turns (from netrec_EnterTurns, the
   town loaded, on) the game's time is a budget of ticks: each minute's ticks (as many as the wall clock gives it at
   the speed) in turns of some TURN_TICKS (src/zig/server/frame.zig turn_ticks), and while the server's clock stands
   (the start, the day end) turns of TURN_TICKS without a minute (CMSYS_TURN_IDLE). The game's
   frames take the timer's ticks up to the budget (UNPACED, a test's: one each frame), its polls none. The first sync
   that finds the budget used queues CMSYS_TURN_DONE; a frame then waits on the socket for a message, at most
   NR_WAIT_MS so that the frame is still drawn and its input taken (UNPACED: until any message comes); the server
   sends the next turn once every game has sent its and the turn's wall time has passed (UNPACED: at once). Every
   message received after a turn runs at the next one, when the budget is used up (netrec_Held): every machine runs
   an input at the same tick. Outside the budget (the lobby, the loading) the ticks are the timer's and the messages
   run as they come.
   Nonzero while the budget is used up: sv_RunFrame then polls every frame, so that the next turn runs as it comes,
   with the messages before it (a SYNC another machine waits for), though d3_Time stands */
int netrec_Waiting(void);
/* nonzero inside the server's turns (LOCKSTEP, from netrec_EnterTurns to the connection's close): a wait for an own
   message draws frames there (cm_AwaitSlot), so that every tick it takes runs its steps in a frame */
int netrec_Budgeted(void);
/* LOCKSTEP: the town is loaded (main_GameLoop, before the rounds' first frame): the game enters the server's turns
   for the rest of the connection, the start's and the day ends' too, where the server's clock stands and its turns
   carry ticks without a minute (CMSYS_TURN_IDLE). The budget begins used up: the first sync's TURN_DONE tells the
   server, which sends the first turn once every game has sent it; the lobby and the loading lie before, outside */
void netrec_EnterTurns(void);
/* The port's single player in turns (docs/zig-server.md, the fixed sim tick, step 7), unless NOLOCKSTEP: from
   netrec_EnterTurns to netrec_LeaveTurns a game without a connection runs the network's path with turns of its own.
   The time base is the game thread's budget, as a LOCKSTEP game's; the turn used up, the next one is put into the
   receive list at once, behind the sends made so far (offline they go straight into it), and carries the ticks the
   timer counted beyond the last (paced; UNPACED one), so a message runs at the next frame's turn. A game minute
   (CMMSG_TIME, made into the next minute of the clock when it runs) goes before the turn that starts it: the clock's
   ticks count towards it at the speed of each (sv_ClockSeconds), not while paused (tb_Paused stops d3_Time) nor
   while the clock is switched off or the day is at its end (sv_ClockRunning); a turn ends where its minute does.
   Unlike a network game's, a poll takes the timer's ticks too (its steps run at the next frame): no other machine
   waits for this one, and the turns come without a wait.
   Nonzero while it runs: sv_UpdateClock and sv_RunFrame's own time sends stand */
int netrec_Solo(void);
/* the game ends (main_EndGame): single player's time base goes back to the timer */
void netrec_LeaveTurns(void);
/* single player in turns: the message layer polls (cm_ReceiveMessages without a connection) */
void netrec_SoloPoll(void);
/* nonzero while a tick runs its simulation step (tb_Run): in a LOCKSTEP game from the connection on only inside the
   turns, where every machine takes the same ticks (the lobby and the loading take each machine's own timer's);
   otherwise (single player, in its own turns or under NOLOCKSTEP; NOLOCKSTEP; before the connection) at every tick */
int netrec_SimTicks(void);

/* The port's detector of the polls without a frame (docs/zig-server.md, the fixed sim tick, step 2): a poll inside
   the turns with no frame's sync since the last sync is a loop that waits without frames (nr_Wait's, the frame's own
   wait for the next turn, aside). Counted by the poll's call site, the first NR_SITES sites by name; the network
   trace gets each new site, and once a game hour and at the day end the counts when they changed ("netrec: polls
   without a frame: <n>: <site> <n>, ..."), which tools/netsim.zig reports. Inside the turns a poll takes no ticks,
   so such a loop would wait forever for an answer the next turn brings: NR_UNFRAMED_LIMIT polls in a row stop the
   game ("netrec: stopped: ... at <site>"), which tools/netsim.zig reports as a failure.
   The site is the innermost call of sv_PumpNet, cm_ReceiveMessages or cm_WaitMessage, by their macros (sv.h, cm.h):
   a stack walk would need the C half's debug information, DWARF (build.zig), which nothing on Windows reads at run
   time. Their definitions and their own inner calls write the name in parentheses, which no macro expands. */
extern const char *netrec_Site;
#define NETREC_STR_(x) #x
#define NETREC_STR(x) NETREC_STR_(x)
#define NETREC_AT_VOID(call)                                                                                           \
  ({                                                                                                                   \
    const char *netrec_outer_ = netrec_Site;                                                                           \
    netrec_Site = __FILE_NAME__ ":" NETREC_STR(__LINE__);                                                              \
    call;                                                                                                              \
    netrec_Site = netrec_outer_;                                                                                       \
  })
#define NETREC_AT(call)                                                                                                \
  ({                                                                                                                   \
    const char *netrec_outer_ = netrec_Site;                                                                           \
    __typeof__(call) netrec_result_;                                                                                   \
    netrec_Site = __FILE_NAME__ ":" NETREC_STR(__LINE__);                                                              \
    netrec_result_ = call;                                                                                             \
    netrec_Site = netrec_outer_;                                                                                       \
    netrec_result_;                                                                                                    \
  })
/* cm_ExecCommands reaches the received message m: nonzero holds it and the ones after it, until the budget is used
   up and the next turn is received behind it */
int netrec_Held(const void *m);
/* cm_ExecCommands runs the received message m: a turn adds its ticks to the budget; single player's minute gets
   its time */
void netrec_Run(void *m);
/* nonzero while a record, a replay or an UNPACED game runs the time base (from the connection on): the window's
   input is left out (a paced LOCKSTEP game is played: its input leaves the machine as messages only) */
int netrec_InputOff(void);
/* the connection is closed: a LOCKSTEP game's time base goes back to the timer (a record or replay's stays) */
void netrec_Closed(void);
/* the clock for a seed of this copy's own (timeGetTime()); seeded (SEED=, a record or replay) a value of the seed
   and d3_Time, the same in a replay */
unsigned long netrec_Clock(void);

/* the replay's network (net.c): the fake connection, the next message due in this poll (copied to rx, 1; 0: none
   due), a send (dropped) */
unsigned int netrec_Connect(void);
int netrec_Recv(void *rx);
void netrec_Send(void);

/* The fast replay (the port's): a replay needs no wall time, everything it takes is in the recording. From the
   connection on its game thread does not sleep (sdl3_Sleep returns at once: the clock moves only at the syncs, so a
   sleep changes nothing the game sees). NODRAW=<level> (NODRAW alone: 3) leaves out the drawing, but for one frame
   every NR_DRAW_MS of wall time: 1 the present (dd_Flip, which waits for the display's refresh), 2 the frame's 2D
   drawing too (but the 2D animations and the fades still advance: a scene load waits for its fade's done flag, which
   the drawing sets), 3 the 3D world's drawing too (d3_Render still collects and clips the frame's objects: their
   surfaces, boxes and dirty bits are read by the game; a try that left out all of d3_Render went another way). The
   window's events are pumped every frame as before. NODRAW works in a live game too (tools/netsim.zig --timescale).
   While the time base runs on the game's thread (a record, a replay, LOCKSTEP) the frame drawn is one every
   NR_DRAW_TICKS of d3_Time instead, so that a replay draws the frames its recording drew (a frame's drawing changes
   what the game reads, the 2D animations' state).

   The random draws whose count follows the frames (the rendering's, the sound's) take their own generator
   (rng_PresRand, rng.h): on rand(), which the copy's own AI draws from too, a replay, which runs other frames than
   its recording, took other numbers and its AI decided otherwise. */
#define NR_DRAW_MS 2000
/* by d3_Time: as often as NR_DRAW_MS at netsim's default TIMESCALE (tb.h's TB_TICK_MS) */
#define NR_DRAW_SCALE 20
#define NR_DRAW_TICKS (NR_DRAW_MS * NR_DRAW_SCALE / TB_TICK_MS)
/* nonzero when the frame draws the part of the given level (1 the present, 2 the 2D drawing, 3 the 3D world) */
int netrec_Draws(int level);

/* The port's FRAMESLEEP=<ms>, a test's: every frame's sync (netrec_Pump, and the event pumps of the loading loops)
   sleeps that long, so that this game runs fewer frames than the others on the same PC (tools/netsim.zig
   --frame-sleep K=MS gives it to one player): the frame rate's mark on the simulation shows in the checksum logs
   (docs/zig-server.md, the fixed sim tick). Unlike sdl3_Sleep it sleeps in a replay too: tools/netreplay.zig does
   not pass it on. */

/* the replay's profile (the port's): the wall time since the last mark goes to the part, the sums are noted at the
   end ("# replay: profile ...") */
enum { NR_PROF_OUTSIDE, NR_PROF_TICKS, NR_PROF_LOGIC, NR_PROF_WORLD, NR_PROF_DRAW, NR_PROF_PRESENT, NR_PROF_PARTS };
void netrec_Prof(int part);

#endif
