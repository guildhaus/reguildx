/* udp.c -- UDP broadcast to the local network and a scan for game servers (the port's: on SDL3_net). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <SDL3_net/SDL_net.h>
#include "udp.h"

/* the engine's clear (D3_ZERO_AT in d3.h) */
#define ZERO_AT(var, size) { memset((void *)(var), 0, (size)); }

/* the original's addresses: the limited broadcast, which Windows sends on its first interface, and any of this host.
   SDL3_net's own broadcast (a send to no address) goes to every interface's subnet, the loopback's included, and as
   IPv6 multicast: a host would be found once per interface, by addresses UDPSERVER.ip may not hold */
#define UDP_BROADCAST "255.255.255.255"
#define UDP_ANY "0.0.0.0"
#define UDP_IPV4_LEN 4
#define UDP_RESOLVE_MS -1 /* an IP literal resolves at once; SDL3_net's timeout without an end */

static NET_DatagramSocket *udp_Socket = NULL; /* 0x5f10f8 */
NET_Address *udp_Broadcast;                  /* 0x14eaae0 */
static Uint16 udp_Port;                      /* the port's: udp_Broadcast's port, which the original's sockaddr held */

/* the port's: the address of the IP literal ip, resolved; NULL when it is none */
static NET_Address *udp_Resolve(const char *ip) {
  NET_Address *a = NET_ResolveHostname(ip);

  if (a != NULL && NET_WaitUntilResolved(a, UDP_RESOLVE_MS) != NET_SUCCESS) {
    NET_UnrefAddress(a);
    a = NULL;
  }
  return a;
}

/* 0x401d50, opens the udp socket once (the network library, a broadcast datagram socket on any local port) and keeps
   the broadcast address for the game port; a failed socket leaves it closed. Nothing when udp_Socket is already
   open. */
void udp_Init(unsigned short port) {
  SDL_PropertiesID props;

  if (udp_Socket == NULL && NET_Init()) {
    props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
    udp_Socket = NET_CreateDatagramSocket(NULL, 0, props);
    SDL_DestroyProperties(props);
    if (udp_Socket == NULL) {
      NET_Quit();
      return;
    }
    udp_Broadcast = udp_Resolve(UDP_BROADCAST);
    udp_Port = port;
  }
}
/* 0x401e50, closes udp_Socket if it is open and marks it closed again */

void udp_Exit(void) {
  if (udp_Socket != NULL) {
    NET_UnrefAddress(udp_Broadcast);
    udp_Broadcast = NULL;
    NET_DestroyDatagramSocket(udp_Socket);
    udp_Socket = NULL;
    NET_Quit();
  }
}
/* 0x401e70, sends len bytes of buf to the broadcast address on the port udp_Init configured; does nothing while no socket is open */

void udp_Send(char *buf, int len) {
  if (udp_Socket != NULL && udp_Broadcast != NULL)
    NET_SendDatagram(udp_Socket, udp_Broadcast, udp_Port, buf, len);
}
/* the port's: the server record out of an announcement's len bytes, from ip (as udp_FindServers takes one, and a
   join by address its query's answer, lnk.h lnk_Query); 1: a game's record, 0: none */
int udp_TakeRecord(const void *buf, int len, const char *ip, UDPSERVER *out) {
  UDPPACKET pkt;

  ZERO_AT(&pkt, sizeof(pkt));
  memcpy(&pkt, buf, len < (int)sizeof(pkt) ? len : sizeof(pkt));
  if (len < 6 || pkt.magic != NETHDR_SIZE || (pkt.version != NETHDR_NEW && pkt.version != NETHDR_SAVED) ||
      pkt.type != NETHDR_TYPE || ip == NULL)
    return 0;
  ZERO_AT(out, sizeof(*out));
  SDL_strlcpy(out->ip, ip, sizeof(out->ip));
  if (pkt.version == NETHDR_NEW) {
    out->info.v1 = pkt.v1;
    out->flags = UDP_GAME_NEW;
  } else {
    out->info.v4 = pkt.v4;
    out->flags = UDP_GAME_SAVED;
  }
  return 1;
}
/* 0x401ea0, collects the servers that answer on port within timeout ms; returns their count. The port's: waits for
   the answers where the original polled its socket, and a server is its address and game port (NETHDR.port), where
   the original's was its address: two games hosted on one PC are two */

int udp_FindServers(unsigned short port, DWORD timeout, UDPSERVER *list, int max) {
  UDPSERVER rec;
  NET_Address *any;
  NET_DatagramSocket *s;
  NET_Datagram *d;
  SDL_PropertiesID props;
  const char *ip;
  DWORD start, elapsed;
  int n, i;

  start = timeGetTime();
  n = 0;
  if (max <= 0)
    return -2;
  ZERO_AT(list, max * sizeof(UDPSERVER));
  if (!NET_Init())
    return -1;
  /* IPv4 only, as the original: the announcements are, and UDPSERVER.ip holds no IPv6 address. Without the reuse,
     as the original: a second search on this PC fails instead of sharing the port */
  any = udp_Resolve(UDP_ANY);
  props = SDL_CreateProperties();
  SDL_SetBooleanProperty(props, NET_PROP_DATAGRAM_SOCKET_REUSEADDR_BOOLEAN, false);
  s = any != NULL ? NET_CreateDatagramSocket(any, port, props) : NULL;
  SDL_DestroyProperties(props);
  NET_UnrefAddress(any);
  if (s == NULL) {
    NET_Quit();
    return -1;
  }
  while ((elapsed = timeGetTime() - start) < timeout && n < max) {
    if (NET_WaitUntilInputAvailable((void **)&s, 1, (Sint32)(timeout - elapsed)) <= 0)
      continue;
    while (n < max && NET_ReceiveDatagram(s, &d) && d != NULL) {
      ip = NET_GetAddressString(d->addr);
      if (udp_TakeRecord(d->buf, d->buflen, ip, &rec)) {
        int found = 0;
        for (i = 0; i < n; i++) {
          if (!strcmp(list[i].ip, ip) && list[i].info.game.port == rec.info.game.port) {
            found = 1;
            break;
          }
        }
        if (!found)
          list[n++] = rec;
      }
      NET_DestroyDatagram(d);
    }
  }
  NET_DestroyDatagramSocket(s);
  NET_Quit();
  return n;
}
/* unlinked, removed by /OPT:REF: the first rand call of the game (LIBC's rand.obj, loaded after udp's fprintf,
   before ch's sprintf): a tag for a server query, random and different per socket. The body is ours; its size class (raw 16, 2 relocations) belongs to the /OPT:ICF survivor fit (notes/vc6-data.md, s19) */
int udp_Query(void) {
  return rand() + (int)(uintptr_t)udp_Socket;
}
/* unlinked, removed by /OPT:REF: IAT order (WS2_32: one import pulled after udp's WSAGetLastError and after this
   unit's first gethostbyname, before net's getsockopt; notes/vc6-data.md, s28). Which import (gethostname) and
   the body are ours: the addresses of this host (the port's: SDL3_net's, the IPv4 ones). Its size class
   (raw >= 96) belongs to the /OPT:ICF survivor fit */
int udp_LocalAddresses(unsigned long *out, int max) {
  NET_Address **addrs;
  const void *bytes;
  int i, len, n = 0;

  if (!NET_Init())
    return 0;
  addrs = NET_GetLocalAddresses(NULL);
  for (i = 0; addrs != NULL && addrs[i] != NULL && n < max; i++) {
    bytes = NET_GetAddressBytes(addrs[i], &len);
    if (bytes != NULL && len == UDP_IPV4_LEN)
      memcpy(&out[n++], bytes, UDP_IPV4_LEN);
  }
  NET_FreeLocalAddresses(addrs);
  NET_Quit();
  return n;
}
