/* The port's game stream (src/zig/server/client.zig and link.zig, docs/network.md, the transport): the game's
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
/* link.zig Stats, the network overview's figures of a link (netstats.h): the counts since the connection began
   wrap at 2^32 */
typedef struct LNKSTATS {
  unsigned int rttMs, resent, sentBytes, receivedBytes;
  unsigned int silentMs; /* since the peer's last packet */
  unsigned int window;   /* the congestion window in packets */
} LNKSTATS;
/* the link's figures into out; 1: connected, 0: the connection is lost */
int lnk_Stats(LNK *l, LNKSTATS *out);
/* the game record of the server at host:port, a join by address, which hears no LAN announcement: asks until the
   server answers or timeout_ms passed; the record's byte count in out (at most size), 0 when none came */
int lnk_Query(const char *host, int port, int timeout_ms, void *out, int size);
/* the typed join address text ("host", "host:port", "[ipv6]:port") split: the host into host (size bytes with its
   0), the port into port when the text names one; 1: an address, 0: none (nothing changed) */
int lnk_ParseAddress(const char *text, char *host, int size, int *port);

#endif
