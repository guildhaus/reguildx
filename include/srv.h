/* The network game's server, the port's (src/zig/server/, srv_c.zig these exports; docs/zig-server.md): linked into
   the game, where the original loaded server.dll by game.ini's [Network] Server and called its Init. The host runs
   it as a thread of its own process and connects to it over TCP as every other player does (main.c). It keeps no
   game: it runs the lobby, relays the host's save, steps the clock and relays every message in one order. */
#ifndef SRV_H
#define SRV_H

struct NETHDR;

/* starts the server for the network game record hdr on its port, the listener open when it returns (a server still
   running is stopped first); 1: started, 0: not */
int srv_Start(const struct NETHDR *hdr);
/* stops the server and waits for its thread's end; nothing when none runs */
void srv_Stop(void);

/* The port's single player on the session core (src/zig/server/solo.zig, docs/zig-server.md, the in-process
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

#endif
