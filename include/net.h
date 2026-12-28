/* net.c (D:\develop\units\net\net.c): TCP connection to the game server over WinSock (the port's: the game
   stream over UDP, lnk.h).
   Extent in GildeGold.exe: 0x424510..0x424f30. Names are ours. */
#ifndef NET_H
#define NET_H

#pragma pack(push, 1)
typedef struct NETPKT { /* packet header; len is unaligned */
  unsigned char type;   /* 0x00, < NET_TYPES */
  unsigned short len;   /* 0x01, whole packet in bytes */
  unsigned char pad03;
  int idx; /* 0x04, its slot in the send ring (cm.h's G17MSG.idx), -1: not sequenced */
  int seq; /* 0x08 */
  int pad0c;
  unsigned char cmd; /* 0x10 */
} NETPKT;
#pragma pack(pop)

typedef struct NETCONN { /* 0x1460ae0 */
  unsigned int s; /* SOCKET (winsock: u_int); INVALID_SOCKET (~0) when closed. The port's: the game stream's
                     LNK * (lnk.h), NET_SOLO_SOCKET or a replay's (netrec_Connect) */
  NETPKT *rx;     /* 0x04, packet being received */
  NETPKT *tx;     /* 0x08, packet being sent */
  unsigned short rxlen; /* 0x0c, bytes received so far */
  unsigned short txlen; /* 0x0e, bytes sent so far */
  int closed;           /* 0x10 */
} NETCONN;

#define NET_TYPES 0x6a  /* cm_types.h's CMMSG_COUNT */
#define NET_HEADLEN 3
#define NET_DEFAULT_PORT 7531 /* 0x1d6b, game.ini's Network/Port (the server's Config/Port) when unset */   /* NETPKT.type and .len: read first, they give the rest's length */

typedef struct NETSTAT { /* per packet type */
  union {
    struct {
      unsigned int recvpk, recvbytes, sentpk, sentbytes;
    };
    unsigned int count
        [4]; /* the same four by index: net_Count adds to [0] / [1] or [2] / [3] */
  };
} NETSTAT;

extern NETCONN net_Conn_rec;   /* 0x1460ae0 */
/* the connection is open (a plain -1 as the original: (unsigned int)-1 changes VC6's register choices in ai.c and
   main.c). The port's: every game has one (single player its in-process session); without one is before any game
   (the engine's start, the menus), a network game whose connection failed or was lost, and the lobby's end */
#define NET_ONLINE() (net_Conn_rec.s != -1)
#define NET_OFFLINE() (net_Conn_rec.s == -1)
/* the port's: net_Conn_rec.s of single player's connection to its in-process session (net_ConnectSolo), no socket:
   SDL3_net's sockets are aligned allocations */
#define NET_SOLO_SOCKET 0xfffffffeu
extern int net_SequenceVar;        /* 0x1460ac4, last received sequence number */
extern int net_WSAStarted; /* 0x633160 */
extern unsigned int net_RecvPackets; /* 0x633178 */
extern unsigned int net_RecvBytes;   /* 0x633174 */
extern unsigned int net_SentPackets; /* 0x633180 */
extern unsigned int net_SentBytes;   /* 0x63317c */
extern NETSTAT net_Stats[NET_TYPES]; /* 0x1460b00 */

void net_Error(void);                                      /* 0x424510, SDL_GetError's text */
void net_ClearStats(void);                                 /* 0x4247e0 */
void net_Count(NETPKT *pkt, unsigned int size, char recv); /* 0x424810 */
void net_PrintStats(void);                                 /* 0x424860 */
unsigned int net_Connect(char *host, int port); /* 0x424990, the SOCKET */
void net_Close(void);                           /* 0x424c30 */
/* the port's: single player connects to a session core of its own, in process (srv.h srv_SoloOpen): the network
   game's path without sockets (docs/network.md, the in-process transport); the socket NET_SOLO_SOCKET, else
   INVALID_SOCKET */
unsigned int net_ConnectSolo(void);
int net_Recv(void); /* 0x424c80, 1 = connection lost */
int net_Send(void); /* 0x424e70, 1 = connection lost */
/* the port's network overview (netstats.h): the game stream's figures into out (lnk.h lnk_Stats); 1 connected, 0
   lost, -1 no link (none open, single player's session, a replay's recording) */
struct LNKSTATS;
int net_LinkStats(struct LNKSTATS *out);
/* the port's: waits up to ms for the connection to have bytes to read (LOCKSTEP's wait, netrec.c); nonzero when it
   has, or when it failed (the next receive tells) */
int net_WaitReadable(unsigned int ms);

#endif
