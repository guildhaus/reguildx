/* The port's game stream (src/zig/server/client.zig and link.zig, docs/lockstep.md, the transport): the game's
   connection to the server, a reliable ordered byte stream over UDP, which net.c reads and writes as it read and
   wrote the original's TCP socket. SDL3_net must run (NET_Init) while one is open. */
#ifndef LNK_H
#define LNK_H

typedef struct LNK LNK;

/* connects to the server at host:port within timeout_ms; NULL when it does not answer (SDL_GetError says why) */
LNK *lnk_Open(const char *host, int port, int timeout_ms);
/* sends what was written first (within a second), tells the server, frees the connection */
void lnk_Close(LNK *l);
/* len bytes into the stream, all or none; 1: taken, 0: no room yet, -1: the connection is lost */
int lnk_Write(LNK *l, const void *bytes, int len);
/* up to len received bytes into out; their count, 0: none yet, -1: the connection is lost (after its bytes) */
int lnk_Read(LNK *l, void *out, int len);
/* waits up to ms for bytes to read; nonzero: there are, or the connection is lost */
int lnk_Wait(LNK *l, unsigned int ms);

#endif
