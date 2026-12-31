/* The building-site record of rd's ai_Bauplaetze (0xf812e4, defined by f3init), for the units that read it without
   rd.h: types only, and the World's plant records. rd.h includes it. */
#ifndef RD_TYPES_H
#define RD_TYPES_H

typedef struct
    G15BK { /* 0x60 bytes, a building site (ai_Bauplaetze[ai_NSites]) */
  char name[0x40];  /* 0x00 */
  float x0, y0, z0; /* 0x40, the minimum corner */
  char pad4c[4];
  float x1, y1, z1; /* 0x50, the maximum corner */
  char pad5c[4];
} G15BK;
/* the port's: the building sites a town can have, one per site group of f3init.c init_LoadSiteScene's callers (each
   name recorded once), whatever the town's scene; the original grew a heap block per site */
#define AI_SITES 16

#include "world.h" /* G15PLANT, G15PLANTMAP, the World's */

#endif
