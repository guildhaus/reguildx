/* The record and replay of a network game (src/netrec.c): a client writes every message it receives, and one copy
   of the game runs again from that file without a server, so that its checksum log (netsum.h) can be compared with
   the recording run's. A step towards deterministic lockstep: the simulation should be a function of the messages
   alone, and a replay shows what else it depends on. Off unless the command line asks:

     NETRECORD           writes netrec-<process id>.rec in the game's folder of its records (main.h main_OwnFile)
     NETRECORD=<file>    writes <file>, a relative one there too (a name without blanks; tools/netsim.zig --record
                         gives netrec-p<k>.rec)
     REPLAY=<file>       runs the recording <file> (a relative one from there) in place of the network: no server,
                         no socket; the copy starts as the recorded one did (the host with HOST=<players>, a client
                         as with IP=), takes the recorded messages in their order, drops its own sends, and ends
                         (exit code 0) when the recording is used up. tools/netreplay.zig (zig build netreplay)
                         runs it and compares.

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

   A single player game (the in-process session, docs/network.md) is recorded as a network client is: its game
   takes the session's messages. What its start takes from outside goes with them: a new game's seed is a message
   (CMSYS_GAME_SEED, from netrec_Clock); the player's profile, the city and the difficulty, which the menus or the
   command line set before the connection, and a loaded game's save are in the header (netrec_SoloStart).

   The file: "RGXNREC1", then little-endian u32 fields: version (3), ai_GameFlags, ai_NumPlayers, the size of
   cm_GameNet and its bytes, the length of the (upper-cased) command line and its bytes, the seed of rand(), the
   time base at the start (d3_Time, tb_Calls, tb_AnimTick, tb_OddTick, tb_SlowCount), the size of the single player
   start (0 for a network game) and its bytes, the length of the loaded save (0 none) and its bytes. Then records,
   each a byte kind, u32 poll, u16 length and that many bytes: 'R' a message received, 'S' a message this machine
   queued to send (a part of a split one too), each a G17MSG from its type as the network carried it; 'T' the time
   base's ticks taken (u32), its u32 the sync's number instead of the poll. A replay compares its own sends with the
   recorded ones, the n-th of a type with the recorded n-th: the sends that differ (more than recorded, another
   size, content or slot) and those it did not make are counted, the first noted in its checksum log ("# replay:
   ...", with its poll: the earliest sign of another path), the first 20 traced; it ends with exit code 0 when all
   were equal and the clock steps fell at their syncs, 4 when not. Its end depends on the recording alone: a copy
   that was stopped may have written any part of its last poll's records, so the replay ends before the poll of the
   last received message, whose records before are whole; past the recorded clock steps its clock stands. */
#ifndef NETREC_H
#define NETREC_H

/* reads NETRECORD / REPLAY= from the (upper-cased) command line; a replay's file is read here */
void netrec_Configure(const char *cmd);
/* nonzero while a recording is being replayed */
int netrec_Replaying(void);
/* the replayed recording's host: its number of players, 0 for a client (then cm_GameNet holds the recorded game) */
int netrec_ReplayHost(void);
/* nonzero when the replayed recording is a single player game's (its game flags without GAME_NETWORK), which the
   replay starts as the direct start does (main.c), with the recorded flags */
int netrec_ReplaySolo(void);
unsigned int netrec_ReplayFlags(void);
/* a single player game's start (main_GameLoop, before its connection), the city ai_CityName (NR_CITY_LEN bytes) and
   the save it loads (0 for a new game): a record keeps them with the player's profile (init_PlayerProfileData) and the
   difficulty, and the save's bytes, in its header; a replay sets the profile, the city and the difficulty from its
   recording here */
void netrec_SoloStart(char *city, const char *save);
/* a replay of a loaded single player game: the recorded save's bytes (*len of them), which it loads in place of the
   file (ls_LoadGameMemory); 0 otherwise */
unsigned char *netrec_Save(unsigned int *len);

/* the message layer polls the network (cm_ReceiveMessages, while a connection is open) */
void netrec_Poll(void);
/* a wait of the message layer without a connection (before any game: the engine's start, the menus): the counted
   ticks run, unless the clock is the network's (it moves at the syncs alone) */
void netrec_Unconnected(void);
/* a message was received (the record) */
void netrec_Received(const void *msg);
/* a message was queued to send (the record; a replay compares it) */
void netrec_Sent(const void *msg);

/* the frame's sync point (sdl3_PumpEvents): the game's thread takes the time base's ticks (see above; in every
   game, the timer only counts them: tb.c), TB_FRAME_TICKS at most, and runs their simulation steps with those a
   poll owes (tb_Run) */
void netrec_Pump(void);
/* sv_RunFrame, before its sync: while the game window is minimised or hidden (netsim's games) and the timer has
   counted no tick, the frame waits for its next tick or the window's input, NR_WAIT_MS at most: from the connection
   on outside the turns (the lobby, the loading's frames), and inside them paced while the budget has ticks left.
   Nothing else holds such a frame (inside the turns netrec_Waiting is 0), and such a window's present does not wait
   for the display: it would draw the same clock thousands of times a second, a core busy. A shown window's present
   waits for the display, which holds its frames at the display's rate, above the ticks'. The wait only moves the
   wall time at which the frame takes the timer's ticks, as a frame rate does; inside the turns unpaced, in a replay
   and under FRAMESLEEP none.
   The port's FPS=<hz>, a test's: inside the turns, paced, a frame waits for the next of hz slots a second on the
   wall clock instead, whatever ticks are counted and whether or not the window is shown (a shown window's present
   need not wait for the display), so that a hidden window draws as a shown one on a display of hz
   (tools/netsim.zig --fps K=HZ), single player's while its budget is used up too: its session makes the next turn
   at the frame's poll. A network game's frame that waits for a turn waits for its slot after its sync instead
   (netrec.c nr_Wait), where a message ends the wait at once. Unpaced it does nothing */
void netrec_AwaitTick(void);
/* sv_RunFrame, before its drawing: FPS='s frame that a message woke while it waited for a turn (netrec.c nr_Wait)
   ran that message at once; it is drawn in the slot it waited for, as a display's frame is */
void netrec_AwaitDraw(void);
/* the port's: whether the frame's drawing stands between the last two ticks (tb_FrameAlpha): paced inside the
   turns and not replayed, where the frames come at a display's rate, a shown window's or FPS='s, not at the ticks'.
   A hidden window's frame waits for its tick (netrec_AwaitTick) and draws it whole */
int netrec_Blends(void);
/* the port's: whether the game's ticks follow the wall clock: outside a session, or paced and not replayed
   (tb_FrameClock) */
int netrec_WallClock(void);
/* the port's: the ticks due and not yet taken, and in *stamp the performance counter when the last tick was due
   (tb_FrameAlpha). A network game's are the timer's counts (tb_Pending and the paced carry, stamped tb_CountQpc);
   paced single player's are the ticks of the turns run and not yet taken, its session's turns being its clock
   (srv_SoloDue) */
int netrec_Owed(long long *stamp);
/* The port's DRAWLOG=<n>, a test's: each frame inside the turns that draws the town or a cutscene's scene (sv_RunFrame,
   cm_SceneDepth) writes a line to drawlog-<process id>.log (main.h main_OwnFile): the wall time in microseconds, the
   simulation steps so far (tb_SimSteps), the share of the way to the next tick that the frame draws (tb_Alpha, 1: the
   last tick's state), the 3D drawing's wall time in microseconds (d3_RenderUs), the camera's place and what moves it
   (sv_DrawLogCamera), in the town also the water's wave phase and a particle's tick and drawn places
   (d3_DrawLogEffects) and the first n of the town's shown walkers in the step's order, their first n carts and the
   first n animals, those on the screen first, each with its tick's place, its drawn one and its shadow's, a walker's
   with its vertex animation's phase at the tick and as drawn (ch_DrawLog, d3_DrawnAnim), n at most NR_DRAWLOG_MAX.
   tools/netsim.zig checks how smooth the drawn movement is (tools/drawlog_check.zig). Off, the frame tests
   netrec_DrawLog alone */
#define NR_DRAWLOG_MAX 64
extern int netrec_DrawLog;
void netrec_DrawFrame(void);
/* The port's CAMTEST, a test's: the town's camera moves by itself on the wall clock, in a loop of a scroll to the
   right, one to the left and a flight there and back, with smoke and earth below it at each pause (sv.c sv_CamTest),
   so that DRAWLOG= logs how it and the particles move at the frame rate of the run */
extern int netrec_CamTest;
/* The port's ANIMTEST=<n>, a test's: every n-th frame this machine's animation cache drops what no body plays, and
   the bodies' walks and turns are loaded again as a display script names them (ch.c ch_AnimTest), so that what this
   machine's presentation loads first differs from the others'. The run's logs still agree */
extern int netrec_AnimTest;
/* The port's ENGINETEST=<bits>, a test's: this machine's engine differs from the others' on purpose, by the bits
   below (ch.c ch_EngineTest, sv.c, options.c ai_ApplyLodOption), so that a simulation that reads the engine shows
   as the logs' difference */
#define NR_ENGINE_SLOT 1  /* every body's third animation slot is held by an animation of this machine's own */
#define NR_ENGINE_LOD 2   /* the town's meshes at the lower detail level, the bodies always at their low-poly ones */
#define NR_ENGINE_MORPH 4 /* no morph is made: every blend's engine animation fails */
#define NR_ENGINE_TIME 8  /* the clock d3_Time starts NR_ENGINE_TIME_AHEAD ticks ahead */
#define NR_ENGINE_PURGE 16 /* every frame the animation cache drops what no slot plays */
#define NR_ENGINE_TIME_AHEAD 1000003u
extern int netrec_EngineTest;
/* cm_ReceiveMessages, a poll that brought no message, outside the turns (the lobby, the loading; inside them a
   loop's poll takes no ticks and the frames wait): when nothing was sent since the poll before and nothing waits to
   be sent, the poll is a loop's that waits for a message (an answer, the game's transfer, the start), and it waits
   for the connection's next message, NR_WAIT_MS at most, which wakes it at once. A loop that sends (the save's
   upload) runs on, and so does sv_RunFrame's own poll. Polls run as before, fewer of them: a record holds them as
   they ran, and a replay does not wait */
void netrec_AwaitMessage(void);
/* The port's LOCKSTEP (docs/network.md), every game's clock (single player's on its in-process session): the
   time base runs on the game's thread from the connection on, as in a record, and inside the server's turns (from
   netrec_EnterTurns, the town loaded, on) the game's time is a budget of ticks: each minute's ticks (as many as the
   wall clock gives it at the speed) in turns of some TURN_TICKS (src/zig/server/frame.zig turn_ticks), and while the
   server's clock stands (the start, the day end) turns of TURN_TICKS without a minute (CMSYS_TURN_IDLE). The game's
   frames take the timer's ticks up to the budget (UNPACED, a test's: one each frame), its polls none. The first sync
   that finds the budget used queues CMSYS_TURN_DONE, one per turn used; the next turn runs at once when it is
   received already (the server keeps the lookahead's turns in flight, docs/lockstep.md), and the same frame goes on
   into it (netrec_NextTurn); else a frame waits on the socket for a message, at most NR_WAIT_MS so that the frame is
   still drawn and its input taken (UNPACED: until any message comes; a frame that still takes ticks waits on for its
   next turn, and a turn runs only in a frame that takes its ticks, so that the frames follow from the messages).
   Every message received after a turn runs at the next one, when the budget is used up (netrec_Held): every machine
   runs an input at the same tick. Outside the budget (the lobby, the loading) the ticks are the timer's and the
   messages run as they come.
   Nonzero while the budget is used up: sv_RunFrame then polls every frame, so that the next turn runs as it comes,
   with the messages before it (a SYNC another machine waits for), though d3_Time stands */
int netrec_Waiting(void);
/* the count of the frames' syncs: sv_RunFrame notes its own after its sync, for netrec_NextTurn */
unsigned int netrec_Frame(void);
/* sv_RunFrame's poll ran the messages up to the next turn: with turns in flight (a network game's lookahead) the
   frame takes that turn's ticks too, its timer's (UNPACED: its pattern's, waiting for the turn) up to TB_FRAME_TICKS
   in all, as the next frame would have; nonzero when they used it up, so that the frame polls and runs the turn after
   it in turn.
   Messages run where they ran between two frames, a turn's before its ticks. Not when another frame ran since the
   frame's sync (a handler's dialog or wait) or an answer to an own message ran (its wait goes on first), nor
   without a lookahead (single player's turns come one per TURN_DONE) */
int netrec_NextTurn(unsigned int frame);
/* nonzero inside the server's turns (LOCKSTEP, from netrec_EnterTurns to the connection's close): a wait for an own
   message draws frames there (cm_AwaitSlot), so that every tick it takes runs its steps in a frame */
int netrec_Budgeted(void);
/* LOCKSTEP: the town is loaded (main_GameLoop, before the rounds' first frame): the game enters the server's turns
   for the rest of the connection, the start's and the day ends' too, where the server's clock stands and its turns
   carry ticks without a minute (CMSYS_TURN_IDLE). The budget begins used up: the first sync's TURN_DONE tells the
   server, which sends the first turn once every game has sent it; the lobby and the loading lie before, outside */
void netrec_EnterTurns(void);
/* nonzero while a tick runs its simulation step and counts tb_GameTicks (tb_Run): from the connection on only inside
   the turns, where every machine takes the same ticks (the lobby and the loading take each machine's own timer's),
   and not while netrec_HoldWorld holds; before any connection (the engine's start, the menus) at every tick */
int netrec_SimTicks(void);
/* a loaded game, single player's too, at netrec_EnterTurns: the turns without a minute before its first turn of a
   minute step no world, so that its ticks go on from the saved tick (docs/network.md, a loaded game's clock) */
void netrec_HoldWorld(void);

/* The port's detector of the polls without a frame (docs/network.md, waits for an own message): a poll inside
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
/* sv_RunFrame's own poll runs while on is nonzero: a frame's, never a loop's, also when a frame nested in it before
   (a scene's frame waits, cmscene.c cm_WaitEventFull / cm_WaitGroupScripts, 0x79706) polled since its sync */
void netrec_FramePoll(int on);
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
   up and the next turn is received behind it; unpaced with a lookahead also until a frame takes its ticks */
int netrec_Held(const void *m);
/* cm_ExecCommands runs the received message m: a turn adds its ticks to the budget */
void netrec_Run(const void *m);
/* the network overview's look at the turns (netstats.h): those received and not yet run, the lookahead in turns, the
   waits for a turn of a tick or more so far and their ms, and the longest since the last look */
typedef struct {
  int held, lookahead;
  unsigned int waits, waitMs, peakMs;
} NRTURNSTATS;
void netrec_TurnStats(NRTURNSTATS *out);
/* the place in the running minute. Single player's in its session's clock units (session.zig Solo; a minute is 60
   game seconds times SV_CLOCK_TICKS, a tick adds sv_ClockSeconds): from the last turn of a minute, which tells its
   units (CMSYS_TURN_UNITS), and the ticks taken of it; a minute's worth when its ticks are used up and its CMMSG_TIME
   is due. A network game's in ticks: those its minute's turns ran since its CMMSG_TIME, 0 from the CMMSG_TIME or the
   day end until the minute's first turn. A save keeps it (ls.c), and a loaded game's clock starts there
   (CMSYS_CLOCK_UNITS), so that it does not run the saved minute's ticks again; netrec_SetMinuteUnits sets the loaded
   place */
unsigned int netrec_MinuteUnits(void);
void netrec_SetMinuteUnits(unsigned int units);
/* nonzero while a record, a replay or an UNPACED game runs the time base (from the connection on): the window's
   input is left out (a paced LOCKSTEP game is played: its input leaves the machine as messages only) */
int netrec_InputOff(void);
/* the connection is closed: a LOCKSTEP game's time base goes back to the timer (a record or replay's stays) */
void netrec_Closed(void);
/* the clock for a seed of this copy's own (timeGetTime()); seeded (SEED=, a record or replay) a value of the seed
   and d3_Time, inside the turns of the ticks since they began: the same in a replay, and in every run of the same
   messages */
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
   (docs/simulation.md, the fixed sim tick). Unlike sdl3_Sleep it sleeps in a replay too: tools/netreplay.zig does
   not pass it on. */
/* The port's DROP=<n>, a test's: at its n-th game minute (cm_ExTime, after the minute's state hash) the game ends at
   once, without its leave, so that the session sees its connection lost in the game (tools/netsim.zig --drop K=N;
   docs/network.md, "A player who leaves"). A replay ignores it. */
void netrec_DropMinute(void);
/* The port's JITTER=<seed>, a test's: an UNPACED game's frames inside the turns take 1 to TB_FRAME_TICKS ticks each
   (across its turns, which it waits for, netrec_NextTurn), by a pattern of the seed, where they would take one: the
   frames differ between the machines as at different frame rates, at unpaced speed (tools/netsim.zig --jitter
   K=SEED; docs/testing.md, Checking a change). A paced game ignores it. A record holds the ticks taken; a replay
   draws the recorded JITTER's pattern only for the turns its frames wait for. Every game counts its frames inside the
   turns by the ticks they took, the simulation steps they ran (the owed ones apart), the ticks without a step
   (paused, or a loading loop's pump) and the frames of more than one tick inside a wait for an own message
   (cm_AwaitStep), traced with the detector's counts: "netrec: frames by ticks taken: ...", which tools/netsim.zig
   reports. */

/* the replay's profile (the port's): the wall time since the last mark goes to the part, the sums are noted at the
   end ("# replay: profile ...") */
enum { NR_PROF_OUTSIDE, NR_PROF_TICKS, NR_PROF_LOGIC, NR_PROF_WORLD, NR_PROF_DRAW, NR_PROF_PRESENT, NR_PROF_PARTS };
void netrec_Prof(int part);

#endif
