/* The checksum log of the simulation state (src/netsum.c): one line per game
   minute with hashes of the state's parts, written by every machine of a game, so that two machines' logs show
   where their states part. Read-only: it changes no state. The hashes are made every minute in every game: their
   total is the minute's state hash of the desync check (cm.c cm_SendStateHash); the log is off unless the command
   line asks:

     NETSUM            the log <prefix>-p<player>.log (prefix "netsum", in the folder of the game's records, main.h
                       main_OwnFile)
     NETSUM="prefix"   another prefix (a path; the command line is upper-cased, Windows does not mind); also
                       NETSUM=prefix, without blanks
     NETSUMDETAIL      also <prefix>-p<player>.detail: per game minute the fields that changed, by entry
                       ("year <y> <hh>:<mm> <table> <index> name=value ...", a local field as ~name=value, "-" for an
                       entry no longer in use; tables: time, c characters (a human's worth too, gm_GetWorth, with
                       its cash), b buildings (a human's: the worth's equipment and stall), obj the objects the
                       buildings' and characters' lists hold, by objId (inBld / inChr their container, parent the
                       object holding them, next the next of their list), o offices, p player records, g the id
                       counters, the simulation's generator and the AI's streams, pos the places of the bodies in
                       the town (inside the buildings they are each machine's display) and what their walks read
                       besides (src/netsum.c ns_WalkRow: the angles, the offset, hidden, the contacts, the running
                       walk action w.*, the animation slot, the morph, the next animation, the turn's path turn.*,
                       the cart; ~flags and ~inflated local): the characters' by their index, then the carts' by
                       objId, the animals' by record, the shared scripts' figures by name, a row of the animals' and
                       scripts' generators; party the scene parties by record; e the
                       events by their id; m the markets' stock blocks and goods records; f the fight; pl the plant
                       maps, al the alchemist records and rt the routes, by slot)

   A second game in the same process (main.h REJOIN=) writes <prefix>-p<player>-2.log and .detail.

   tools/netsum_diff.zig compares the logs of the machines of one game (zig build netsum-diff -- <log> <log> ...).

   The summary line: "year <y> <hh>:<mm> total=<16 hex> time= chars= bld= obj= off= plr= glob= pos= party= evt=
   errand= sevt= mkt= fight= plant= alch= route= loc= rnd= srnd= nchars= nbld= nobj= nevt= nfight=".
   total hashes the parts every machine must agree on (time, chars, bld, obj, off, plr, glob, pos, party, evt,
   errand, sevt, mkt, plant, alch, route; not fight, which only a fight's machines have); loc (fields that may differ
   by design: the AI decisions of the machine that owns a character, the news boxes whole, which their human's
   machine alone has, presentation) and rnd (this thread's random generator, which presentation draws from too) are
   reported but not in it; srnd is the simulation's generator (src/zig/world/simrng.zig), which glob holds (g's
   rng.simulation.*). Lines starting with '#' are notes (the network statistics of each round).

     DESYNCTEST=<n>    a test of the desync check: the n-th minute's state hash (from 1) is returned changed, the
                       log keeps the real one (tools/netsim.zig --desync-test)
     NORING            a network game keeps no ring of its last minutes (netsumfmt.h, desync.h): a measurement's
     DESYNCSTATE=<n>   a real desync: after the n-th minute's hash, this machine adds 1 to the first player
                       record's spyPaid (p 0 spyPaid), which the day end clears (tools/netsim.zig --desync-state)
     STEPSUM=<y>:<hh>:<mm>  with NETSUMDETAIL: from that minute's hash to the next minute's, the state hashed as at a
                       minute after every sim step and every received message's handler (netsum_Point), into
                       <prefix>-p<player>.steps.log and .detail, each point's line named "year <y> <hh>:<mm>.<point>"
                       (the points counted from 1 after the minute) with a note of what ran ("# step <n>", "# message
                       <type> ..."), its detail lines the changes since the point before; the game ends (exit code 0)
                       after the next minute's line. tools/netbisect.zig gives it to the replays of a desync
     NETSUMCOMPARE     each row src/netsum.c puts together for a table of World records (src/zig/world/) is compared
                       with the row walked from the record's type, the first value apart traced ("netsum compare:") */
#ifndef NETSUM_H
#define NETSUM_H

/* reads the NETSUM flags from the (upper-cased) command line */
void netsum_Configure(const char *cmd);
/* the clock reached a new game minute (cm_ExTime, the server's message 0x1e, before the minute's world steps):
   hashes the state, writes the minute's line when the log is on, and returns the total */
unsigned long long netsum_Minute(void);
/* with NETSUMDETAIL: the state hashed as at a minute, now (a save written, a load done: ls.c), into
   <prefix>-p<player>.<name>.log and .detail, one minute's line named by the clock's minute with every field of every
   entry, which netsum-diff compares as a log's; the minutes' sums, lines and detail values are left as they were */
void netsum_Snapshot(const char *name);
/* STEPSUM='s window (above): a point after a sim step (type -1, sv_SimTick) or after the handler of a received
   message (cm_ExecCommands), named by its type, sender, sequence number and first data byte */
void netsum_Point(int type, unsigned int sender, unsigned int seq, unsigned int sub);
/* the state hashed as at a minute, now, without any file: its summary line into line, at most size bytes */
void netsum_State(char *line, int size);
/* a sim step done (sv_SimTick): in a network game, the town bodies' places and angles into the tick ring
   (netsumfmt.h ns_TickBegin), which a desync record writes as netsum-p<k>.ticks */
void netsum_Tick(void);
/* the sim steps since the game's first minute, as the tick ring counts them (0 outside a network game): the
   presentation's trace lines name the step they come after */
unsigned int netsum_Steps(void);
/* the game ended (main_EndGame): the files closed, the detail lines and the ring dropped, the exact positions off */
void netsum_EndGame(void);
/* nonzero: the positions in pos by their bits, not by steps of 1/64 (the host's [Network] ExactPositions, default
   1, or EXACTPOS: a game flag, the same on every machine, src/cm.c), so that a last-bit difference shows at its
   minute */
extern int netsum_ExactPositions;
/* writes a note line ("# text") to the log, when it is on, and to the ring's newest minute (netsumfmt.h) */
void netsum_Note(const char *text);
/* the log's first line ("# reguildx netsum 1, player <k> of <n>, network game") */
const char *netsum_Head(void);
/* the trace line of the time the hashes and the detail lines took so far (every 600 minutes too) */
void netsum_Cost(void);
/* nonzero when the log is on */
int netsum_On(void);

/* The network trace (NETTRACE on the command line): nettrace-<process id>.log (main.h main_OwnFile), one line per
   event with the milliseconds since the start, for finding where a network start waits. The messages sent and
   received are traced until the game clock runs (the first netsum_Minute), the steps (netsum_Trace) always. The
   host's server has a trace of its own (src/zig/server/shell.zig), nettrace-server-<process id>.log. */
void netsum_Trace(const char *fmt, ...);
/* the trace's last lines (64 KB, kept with or without NETTRACE) to the file at path; 0 when it cannot be written */
int netsum_TraceTail(const char *path);
/* the trace's last lines copied into buf, at most size bytes (no allocation: the crash handler's); their length */
unsigned int netsum_TraceTailCopy(char *buf, unsigned int size);
/* a message (a G17MSG) sent (dir "send"), received ("recv") or run in place in a shared region ("here", cm.c
   cm_RunHere): its type, sender, slot, sequence and first bytes */
void netsum_TraceMsg(const char *dir, const void *msg);

#endif
