/* The network game's server, the port's (src/zig/server/, srv_c.zig these exports; docs/network.md): linked into
   the game, where the original loaded server.dll by game.ini's [Network] Server and called its Init. The host runs
   it as a thread of its own process and connects to it over UDP as every other player does (main.c). It keeps no
   game: it runs the lobby, relays the host's save, steps the clock and relays every message in one order. */
#ifndef SRV_H
#define SRV_H

#include "lnk.h" /* LNKSTATS */

struct NETHDR;

/* starts the server for the network game record hdr on its port, the listener open when it returns (a server still
   running is stopped first); with forward nonzero (and without NOUPNP on the command line) it asks the router by
   UPnP to forward the port to this PC while it runs (src/zig/server/upnp.zig). lookahead_ms: the wall time of the
   turns the server keeps in flight beyond the next, rounded up to whole turns (docs/lockstep.md, turns),
   SRV_LOOKAHEAD_DEFAULT for the server's default; LOOKAHEAD=<ms> on the command line goes before it.
   exact_positions nonzero (the host's [Network] ExactPositions; EXACTPOS on the command line too): every machine's
   netsum hashes the positions by their bits (netsum.h). 1: started, 0: not */
#define SRV_LOOKAHEAD_DEFAULT (-1)
int srv_Start(const struct NETHDR *hdr, int forward, int lookahead_ms, int exact_positions);
/* stops the server and waits for its thread's end, the forwarding removed; nothing when none runs */
void srv_Stop(void);

/* SRVPORTMAP.state, the router's forwarding of the game port (src/zig/server/portmap.zig State) */
#define SRV_FORWARD_OFF 0       /* not asked */
#define SRV_FORWARD_SEARCHING 1 /* the router not answered yet */
#define SRV_FORWARD_OPEN 2      /* forwarded: others join at ip:port */
#define SRV_FORWARD_NO_ROUTER 3 /* no UPnP router answered */
#define SRV_FORWARD_REFUSED 4   /* the router refused (err: its UPnP error) */
#define SRV_FORWARD_PRIVATE 5   /* the router's internet address (ip) is private: a second router or carrier NAT */
#define SRV_FORWARD_IP_MAX 46
/* SRVPORTMAP.err of a router that does not let this PC forward: UPnP's "Action not authorized", and the FRITZ!Box's
   "Not available Action" while its "allow independent port sharing" is off for the PC */
#define SRV_FORWARD_NOT_AUTHORIZED 606
#define SRV_FORWARD_NOT_AVAILABLE 403

typedef struct SRVPORTMAP {
  int state;
  int port; /* the external port */
  int err;
  char ip[SRV_FORWARD_IP_MAX]; /* the router's internet address, "" while unknown */
} SRVPORTMAP;

/* the forwarding's status into out; returns a count that changes with it. Writes the forwarding's log lines into the
   network trace and the error log */
unsigned int srv_PortMap(SRVPORTMAP *out);

/* shell.zig Overview: the host's network overview (netstats.h), what the server in its process knows of every
   player's link and of the desync check, copied by the server's thread every 250 ms */
#define SRV_PLAYERS 8
typedef struct SRVOVERVIEW {
  struct {
    int index; /* the game's player index, -1: no player's slot */
    int host, lost;
    char name[16]; /* the lobby's first name, without its 0 when it fills the 16 */
    LNKSTATS link; /* the server's end of the player's link */
  } players[SRV_PLAYERS];
  /* the latest minute whose hashes the server judged (judged 1), and whether they differed since an earlier one */
  int judged, year, hour, min, apart;
} SRVOVERVIEW;
/* the overview into out; 1: a server runs in this process, 0: none (out unchanged) */
int srv_Overview(SRVOVERVIEW *out);

/* The port's single player on the session core (src/zig/server/solo.zig, docs/network.md, the in-process
   transport): a session of its own in the game's process and thread, which net.c talks to as to a server, minus the
   sockets. Opens it (one still open is closed first); 1: open, 0: not */
int srv_SoloOpen(void);
void srv_SoloClose(void);
/* the message's len wire bytes into the session; 0: taken, 1: the connection is lost */
int srv_SoloSend(const void *bytes, unsigned int len);
/* the session's next message into out (its wire bytes, at most a G17MSG's); 1: one, 0: none, -1: lost */
int srv_SoloRecv(void *out);
/* waits up to ms for a message; 1: one waits or the connection is lost, 0: none came */
int srv_SoloWait(unsigned int ms);
/* paced: when the last tick of the turns sent so far was due on the wall clock, in SDL_GetTicksNS's ns; 0 unpaced or
   before the first turn */
unsigned long long srv_SoloDue(void);

#endif
