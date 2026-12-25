/* miniupnpc's strings (its Makefile writes them from miniupnpcstrings.h.in): the HTTP and SSDP requests' user
   agent. miniupnpc 2.3.5, BSD-3-Clause, fetched by build.zig.zon (dependency miniupnpc). The OS is named without its
   version, which the requests need not tell the router. */
#ifndef MINIUPNPCSTRINGS_H_INCLUDED
#define MINIUPNPCSTRINGS_H_INCLUDED

#define OS_STRING "Windows"
#define MINIUPNPC_VERSION_STRING "2.3.5"

/* according to "UPnP Device Architecture 1.1", as the .in's default */
#define UPNP_VERSION_MAJOR 1
#define UPNP_VERSION_MINOR 1
#define UPNP_VERSION_STRING "UPnP/1.1"

#endif
