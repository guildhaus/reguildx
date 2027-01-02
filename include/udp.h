/* udp.c -- UDP broadcast and LAN server scan, original file name unknown.
   Extent in GildeGold.exe (inferred): 0x401d50..0x402140. Names are ours. */
#ifndef UNK_401D50_H
#define UNK_401D50_H

#include "udp_types.h" /* UDPINFO1 / UDPINFO4 / UDPPACKET / UDPSERVER */

void udp_Init(unsigned short port); /* 0x401d50 */
void udp_Exit(void);                /* 0x401e50 */
void udp_Send(char *buf, int len);  /* 0x401e70 */
int udp_FindServers(unsigned short port, unsigned long timeout,
                    struct UDPSERVER *list, int max); /* 0x401ea0 */
/* the port's LOOPBACK command line option (main.c): the sockets bind 127.0.0.1 instead of every interface, and the
   announcements and the ranking go to it instead of the broadcast address (the Zig server's and link's alike,
   src/zig/server/shell.zig Options.loopback), so that Windows' firewall does not ask for a copy that plays with others
   on this PC alone (tools/netsim.zig) */
extern int udp_Loopback;
/* the port's: the server record of an announcement's len bytes from ip; 1: one, 0: none */
int udp_TakeRecord(const void *buf, int len, const char *ip, struct UDPSERVER *out);

#endif
