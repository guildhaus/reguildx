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
   own messages back to it, with their send slot, server_main.c srv_Exec, so they are in it too), in the order the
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

   The file: "RGXNREC1", then little-endian u32 fields: version (1), ai_GameFlags, ai_NumPlayers, the size of
   cm_GameNet and its bytes, the length of the (upper-cased) command line and its bytes. Then records, each a byte
   kind, u32 poll, u16 length and that many bytes of the message (a G17MSG from its type, as the network carried
   it): 'R' a message received, 'S' a message this machine queued to send (a part of a split one too). A replay
   compares its own sends with them, the n-th of a type with the recorded n-th: the first of each kind of
   difference (another slot, size or content, more than recorded) is noted in its checksum log ("# replay: ..."),
   the counts when it ends. */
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
/* a message was received (the record) */
void netrec_Received(const void *msg);
/* a message was queued to send (the record; a replay compares it) */
void netrec_Sent(const void *msg);

/* the replay's network (net.c): the fake connection, the next message due in this poll (copied to rx, 1; 0: none
   due), a send (dropped) */
unsigned int netrec_Connect(void);
int netrec_Recv(void *rx);
void netrec_Send(void);

#endif
