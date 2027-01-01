/* The port's desync record and notice (src/desync.c, docs/network.md): when the server finds the games' state
   hashes apart (CMSYS_DESYNC), every machine writes what it knows of the minutes before into a folder of its own,
   desync\<date>_<time>_p<player>\ in the game's folder of its records (main.h main_OwnFile: the install's reguildx
   folder, whatever the working directory):

     netsum-p<k>.log     the summary lines of the last minutes (netsum.h), from the ring's oldest key minute on
     netsum-p<k>.detail  that key minute's fields, then each later minute's changes (the .detail format)
     netsum-p<k>.ticks   the town bodies' places and angles per sim step, from two minutes before the first
                         differing one (netsum.h netsum_Tick)
     nettrace-p<k>.log   the trace's last lines (netsum.h netsum_Trace, kept in memory without NETTRACE too)
     game.ini            this machine's options file
     info.txt            the minute, the player, the build's and the game data's hashes

   and shows a message box over the town that says so, which the player closes; the game plays on meanwhile.
   tools/netsum_diff.zig compares two machines' folders (zig build netsum-diff -- <folder> <folder>). Nothing of it
   is sent, hashed or read by the simulation. */
#ifndef DESYNC_H
#define DESYNC_H

/* cm.c's CMSYS_DESYNC handler: the server's verdict on a minute (apart: the hashes differ from it on) */
void desync_Arrived(int apart, int year, int hour, int min);
/* each sv_RunFrame with its frame mask: the box opened over the town and closed by its button */
void desync_Frame(unsigned int mask);

/* The resync (docs/network.md): the host's box has a button [Abgleichen] (RESYNC on its command line presses it at
   once), which asks the server for it. Every game closes its views (sv.h sv_CloseViews, at CMSYS_RESYNC_CLOSE),
   then waits in a box over the town while the turns run on until every game waits; the turns stop at a minute's
   end, the host sends its snapshot (a host in a fight says later: asked again a minute on), every game loads it with
   its own view and says so, and the turns go on. Its box then says that the games were resynced. */
void desync_Configure(const char *cmd);
void desync_ResyncClose(void);
/* CMSYS_RESYNC, after the last turn before the stop: every turn before it has run */
void desync_ResyncStop(void);
/* from CMSYS_RESYNC to the load: no turn comes, so a frame waits for none (netrec.c nr_Wait, nr_AwaitTurn) */
int desync_ResyncStands(void);
/* the views closed after CMSYS_RESYNC_CLOSE: the town's game frame (lc.c ai_GameFrame) runs desync_ResyncWait */
int desync_ResyncDue(void);
void desync_ResyncWait(void);

#endif
