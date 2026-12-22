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

#endif
