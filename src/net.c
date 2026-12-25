/* net.c -- the connection to the game server: connect, send, receive and statistics. */
#line 1 "D:\\develop\\units\\net\\net.c"
/* net.c -- D:\develop\units\net\net.c (leaked assert path).
   TCP connection to the game server over WinSock: non-blocking connect, packet receive/send state
   machine, per packet type statistics. Extent in GildeGold.exe: 0x424510..0x424f30.
   Functions are kept in their original order. Names are ours.
   The port's: the connection is the game stream over UDP (include/lnk.h; net_Conn_rec.s holds it, the exe is
   32-bit), read and written as the original's TCP socket.
   @named_by leaked
   @boundary plausible */
#include <stdio.h>
#include <stdint.h>
#include <SDL3_net/SDL_net.h>
#include "err.h"
#include "net.h"
#include "lnk.h"
#include "cm.h"
#ifdef REGUILD_TARGET_tl
#include "netsum.h" /* the port's checksum log: net_LogStats */
#include "netrec.h" /* the port's replay: the recording in place of the socket */
#include "srv.h"    /* the port's single player: its in-process session */
#endif

extern NETCONN net_Conn_rec;

static LNK *net_Link(void) { return (LNK *)(uintptr_t)net_Conn_rec.s; }

/* 0x424510, logs the network error as a fatal error (err_Log level 1). The port's: SDL3_net's text of the last error
   (SDL_GetError), where the original explained the Winsock code it was given */
void net_Error(void) {
  err_Log(__FILE__, __LINE__, (char *)SDL_GetError(), 1);
}
/* 0x4247e0, clears the network statistics: the per-packet-type table net_Stats and the received / sent packet and byte totals */

void net_ClearStats(void) {
  memset(net_Stats, 0, sizeof(net_Stats));
  net_RecvPackets = 0;
  net_RecvBytes = 0;
  net_SentPackets = 0;
  net_SentBytes = 0;
}
/* 0x424810, counts one received (recv != 0) or sent packet in net_Stats[pkt->type]: its packet count and byte count; a null packet, a type >= NET_TYPES or a size not above the type is ignored */

void net_Count(NETPKT *pkt, unsigned int size, char recv) {
  if (pkt) {
    if (size > pkt->type && pkt->type < NET_TYPES) {
      int k = recv ? 0 : 2;
      net_Stats[pkt->type].count[k]++;
      net_Stats[pkt->type].count[k + 1] += size;
    }
  }
}
#ifdef REGUILD_TARGET_tl
/* the port's: the network statistics (as net_PrintStats formats them) as notes in the checksum log (netsum.h), the
   packet types without traffic left out */
static void net_LogStats(void) {
  char buf[256];
  unsigned int i;

  if (!netsum_On())
    return;
  sprintf(buf, "net round: recv %u packets / %u bytes, sent %u packets / %u bytes",
          net_RecvPackets, net_RecvBytes, net_SentPackets, net_SentBytes);
  netsum_Note(buf);
  for (i = 0; i < NET_TYPES; i++) {
    if (net_Stats[i].recvpk == 0 && net_Stats[i].sentpk == 0)
      continue;
    sprintf(buf, "net type %u: recv %u packets / %u bytes, sent %u packets / %u bytes", i, net_Stats[i].recvpk,
            net_Stats[i].recvbytes, net_Stats[i].sentpk, net_Stats[i].sentbytes);
    netsum_Note(buf);
  }
}
#endif
/* 0x424860, formats the network statistics into buf: first the receive / send totals, then one line per packet type with its share in percent; every sprintf overwrites buf (nothing is printed here) */

void net_PrintStats(void) {
  char buf[256];
  unsigned int i;

  sprintf(buf, "Recv: %u Packets w/ %u bytes, Send: %u Packets w/ %u bytes",
          net_RecvPackets, net_RecvBytes, net_SentPackets, net_SentBytes);
  for (i = 0; i < NET_TYPES; i++)
    sprintf(
        buf,
        "%u. Recv: %u Packets (%02f%%) w/ %u bytes (%02f%%), Send: %u Packets "
        "(%02f%%) w/ %u bytes (%02f%%)",
        i, net_Stats[i].recvpk, (net_Stats[i].recvpk * 100.0) / net_RecvPackets,
        net_Stats[i].recvbytes,
        (net_Stats[i].recvbytes * 100.0) / net_RecvBytes, net_Stats[i].sentpk,
        (net_Stats[i].sentpk * 100.0) / net_SentPackets, net_Stats[i].sentbytes,
        (net_Stats[i].sentbytes * 100.0) / net_SentBytes);
#ifdef REGUILD_TARGET_tl
  net_LogStats();
#endif
}
/* 0x424990, opens a connection to host:port: clears the stats and the connection, starts the network library,
   resolves host (an IP literal or a name), connects and waits up to NET_CONNECT_MS for the connection; stores the
   connection and returns it on success, else INVALID_SOCKET. The port's: the game stream over UDP (lnk.h), where the
   original's was TCP */
#define NET_CONNECT_MS 8000 /* the original's 16 waits of 0.5 s for the socket to become writable */

unsigned int net_Connect(char *host, int port) {
  LNK *l;

  net_ClearStats();
  net_Conn_rec.s = INVALID_SOCKET;
  net_Conn_rec.rx = NULL;
  net_Conn_rec.tx = NULL;
  net_Conn_rec.rxlen = 0;
  net_Conn_rec.txlen = 0;
  net_Conn_rec.closed = 0;
  if (host == NULL)
    return INVALID_SOCKET;
#ifdef REGUILD_TARGET_tl
  if (netrec_Replaying())
    return net_Conn_rec.s = netrec_Connect();
#endif

  if (!net_WSAStarted) {
    if (!NET_Init()) {
      net_Error();
      return INVALID_SOCKET;
    }
    net_WSAStarted = 1;
  }
  l = lnk_Open(host, port, NET_CONNECT_MS);
  if (l == NULL) {
    net_Error();
    net_WSAStarted = 0;
    NET_Quit();
    return INVALID_SOCKET;
  }
  net_Conn_rec.s = (unsigned int)(uintptr_t)l;
  return net_Conn_rec.s;
}
#ifdef REGUILD_TARGET_tl
unsigned int net_ConnectSolo(void) {
  net_ClearStats();
  net_Conn_rec.s = INVALID_SOCKET;
  net_Conn_rec.rx = NULL;
  net_Conn_rec.tx = NULL;
  net_Conn_rec.rxlen = 0;
  net_Conn_rec.txlen = 0;
  net_Conn_rec.closed = 0;
  if (netrec_Replaying()) /* the recording is the session */
    return net_Conn_rec.s = netrec_Connect();
  if (srv_SoloOpen() != 0)
    net_Conn_rec.s = NET_SOLO_SOCKET;
  return net_Conn_rec.s;
}
#endif
/* 0x424c30, closes the connection if one is open and marks it closed; then ends the network library net_Connect
   started (net_WSAStarted) */

void net_Close(void) {
  if (net_Conn_rec.s != INVALID_SOCKET) {
#ifdef REGUILD_TARGET_tl
    netrec_Closed(); /* the port's LOCKSTEP ends with its connection (netrec.h) */
    if (net_Conn_rec.s == NET_SOLO_SOCKET) {
      srv_SoloClose();
      net_Conn_rec.s = INVALID_SOCKET;
      net_Conn_rec.closed = 1;
      return;
    }
#endif
#ifdef REGUILD_TARGET_tl
    if (!netrec_Replaying()) /* a replay's connection is the recording */
#endif
      lnk_Close(net_Link());
    net_Conn_rec.s = INVALID_SOCKET;
    net_Conn_rec.closed = 1;
  }
  if (net_WSAStarted) {
    net_WSAStarted = 0;
    NET_Quit();
  }
}
int net_WaitReadable(unsigned int ms) {
  if (net_Conn_rec.s == INVALID_SOCKET)
    return 1;
#ifdef REGUILD_TARGET_tl
  if (net_Conn_rec.s == NET_SOLO_SOCKET)
    return srv_SoloWait(ms);
#endif
  return lnk_Wait(net_Link(), ms);
}
/* 0x424c80, reads the current packet from the connection (first the 3-byte header in pieces, then the rest), counts
   it, checks the sequence (a gap logs "Lost a Command" and resyncs net_SequenceVar; the last sent Sync's count
   cm_LastSyncCount is tolerated) and hands the packet to net_Count; returns 1 when the connection is lost (its end or
   an error, logged, with Close), else 0 */

int net_Recv(void) {
  char buf[256];
  int n;
  NETPKT *cmd; /* the packet as the log texts name it (cmd->Count) */

  if (net_Conn_rec.s == INVALID_SOCKET)
    goto ret1;
  if (net_Conn_rec.rx == NULL)
    return 0;
#ifdef REGUILD_TARGET_tl
  if (netrec_Replaying()) {
    if (netrec_Recv(net_Conn_rec.rx) == 0)
      return 0;
    net_RecvBytes += net_Conn_rec.rx->len;
    net_Conn_rec.rxlen = net_Conn_rec.rx->len;
    goto complete;
  }
  if (net_Conn_rec.s == NET_SOLO_SOCKET) {
    n = srv_SoloRecv(net_Conn_rec.rx);
    if (n < 0)
      goto lost;
    if (n == 0)
      return 0;
    net_RecvBytes += net_Conn_rec.rx->len;
    net_Conn_rec.rxlen = net_Conn_rec.rx->len;
    goto complete;
  }
#endif
  if (net_Conn_rec.rxlen < NET_HEADLEN) {
    n = lnk_Read(net_Link(), (char *)net_Conn_rec.rx + net_Conn_rec.rxlen, NET_HEADLEN - net_Conn_rec.rxlen);
    if (n < 0)
      goto error;
    net_RecvBytes += n;
    net_Conn_rec.rxlen += n;
    if (net_Conn_rec.rxlen < NET_HEADLEN)
      return 0;
  }
  n = lnk_Read(net_Link(), (char *)net_Conn_rec.rx + net_Conn_rec.rxlen, net_Conn_rec.rx->len - net_Conn_rec.rxlen);
  if (n < 0) {
  error:
    net_Error();
#ifdef REGUILD_TARGET_tl
  lost:
#endif
    net_Close();
  ret1:
    return 1;
  }
  net_RecvBytes += n;
  net_Conn_rec.rxlen += n;
  if (net_Conn_rec.rxlen != net_Conn_rec.rx->len)
    return 0;
#ifdef REGUILD_TARGET_tl
complete:
#endif
  cmd = net_Conn_rec.rx;
  if (net_Conn_rec.rx->idx != CM_UNSEQUENCED) {
    if (net_Conn_rec.rx->seq != net_SequenceVar + 1) {
      if (net_Conn_rec.rx->seq == cm_LastSyncCount)
        sprintf(buf,
                "nt_Recv(): Received a Command with Count == cm_LastSyncCount, "
                "cmd->Count is %li, LastRequCnt is %li",
                cmd->seq, cm_LastSyncCount);
      else if (net_Conn_rec.rx->type == CMMSG_SYS && net_Conn_rec.rx->cmd == CMSYS_SYNC)
        sprintf(
            buf,
            "nt_Recv(): Received Sync, cmd->Count is %li, LastRequCnt is %li",
            cmd->seq, net_SequenceVar);
      else {
        sprintf(buf,
                "nt_Recv(): Lost a Command, cmd->Count is %li, "
                "nt_LastRequCount is %li",
                cmd->seq, net_SequenceVar);
        net_SequenceVar = net_Conn_rec.rx->seq;
      }
    } else
      net_SequenceVar = net_Conn_rec.rx->seq;
  }
  net_Count(net_Conn_rec.rx, net_Conn_rec.rxlen, 1);
  net_Conn_rec.rx = NULL;
  net_Conn_rec.rxlen = 0;
  return 0;
}
/* 0x424e70 */

int net_Send(void) {
  int n;

  if (net_Conn_rec.s == INVALID_SOCKET)
    return 1;
  if (!net_Conn_rec.tx)
    return 0;
#ifdef REGUILD_TARGET_tl
  if (netrec_Replaying()) {
    netrec_Send(); /* dropped: the recording holds what the server sent back */
    return 0;
  }
  if (net_Conn_rec.s == NET_SOLO_SOCKET) {
    if (srv_SoloSend(net_Conn_rec.tx, net_Conn_rec.tx->len) != 0) {
      net_Close();
      return 1;
    }
    net_SentBytes += net_Conn_rec.tx->len;
    net_Count(net_Conn_rec.tx, net_Conn_rec.tx->len, 0);
    net_Conn_rec.tx = NULL;
    net_Conn_rec.txlen = 0;
    return 0;
  }
#endif
  /* a packet the link has no room for waits here as the original's waited for a full socket, and cm's send ring
     fills as it did */
  n = lnk_Write(net_Link(), (char *)net_Conn_rec.tx + net_Conn_rec.txlen, net_Conn_rec.tx->len - net_Conn_rec.txlen);
  if (n == 0)
    return 0;
  if (n < 0) {
    net_Error();
    net_Close();
    return 1;
  }
  net_SentBytes += net_Conn_rec.tx->len - net_Conn_rec.txlen;
  net_Count(net_Conn_rec.tx, net_Conn_rec.tx->len, 0);
  net_Conn_rec.tx = NULL;
  net_Conn_rec.txlen = 0;
  return 0;
}

extern int net_SequenceVar;
extern NETSTAT net_Stats[NET_TYPES];
int net_WSAStarted = 0; /* 0x633160, server:0x10031234; the port's: net_Connect started SDL3_net (NET_Init) */
int net_UnreadBss[4] = {
    0}; /* 0x633164, server:0x10031238, no surviving instruction or pointer refers to it: data of functions /OPT:REF removed; size from the neighbours' addresses */
unsigned int net_RecvBytes = 0;   /* 0x633174, server:0x10031248 */
unsigned int net_RecvPackets = 0; /* 0x633178, server:0x1003124c */
unsigned int net_SentBytes = 0;   /* 0x63317c, server:0x10031250 */
unsigned int net_SentPackets = 0; /* 0x633180, server:0x10031254 */
int net_SequenceVar;                      /* 0x1460ac4, last received sequence number */
/* 0x1460ae0, the network connection (net.h's NETCONN, 0x14 bytes); the game code tests net_Conn_rec.s != -1 for "a
   network game is running" */
NETCONN
net_Conn_rec; /* 0x1460ae0, the network connection of a running network game */
NETSTAT net_Stats[NET_TYPES]; /* 0x1460b00 */
int ai_NetPlayer; /* 0x1460af4, the player index this client runs (the host sets it, cm.c message type 7) */
