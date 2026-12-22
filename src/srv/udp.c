/* udp.c -- The parts of src/udp.c that server.dll uses. */
/* server.dll's udp_Announce calls the Winsock functions directly (call to the import thunks, not through the IAT):
   the server build's udp.c declares them without dllimport, as WinSock 1.1's winsock.h does */
#include <winsock.h>
#include "udp.h"

/* server:0x10001130, broadcasts len 0x6a bytes of hdr (the server's NETHDR announcement) once on port: a datagram
   socket of its own with SO_BROADCAST, bound to the local address (port 0), closed again; udp_Init's setup without
   udp_Socket. Only server.dll has it (srv_Main calls it with port 12345) */
void udp_Announce(u_short port, void *hdr) {
  struct sockaddr_in local;
  struct sockaddr_in to;
  int on = 1;
  SOCKET s;

  s = socket(AF_INET, SOCK_DGRAM, 0);
  setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char *)&on, sizeof(on));
  local.sin_family = AF_INET;
  local.sin_addr.s_addr = htonl(INADDR_ANY);
  local.sin_port = htons(0);
  bind(s, (struct sockaddr *)&local, sizeof(local));
  to.sin_family = AF_INET;
  to.sin_addr.s_addr = htonl(INADDR_BROADCAST);
  to.sin_port = htons(port);
  sendto(s, hdr, NETHDR_SIZE, 0, (struct sockaddr *)&to, sizeof(to));
  closesocket(s);
}
