/* d3_d3d.c types and globals (Direct3D 6 device, render states, textures; the TL's src/d3_d3d.c on Direct3D 8).
   Names in the D3DCHECK call texts are original (d3d_Device, d3d_UsedCard, dd_DD, ...); the rest are ours.
   Field names unkXXX are byte offsets whose meaning is not known yet. */
#ifndef D3_D3D_H
#define D3_D3D_H
#include "d3.h"       /* D3RECT and the D3 records */
#include "d3_types.h" /* D3COLOR */
#include <windows.h>  /* Win32 types */

/* Copies with the other operand shapes of the original's inline asm (D3_COPY in d3.h): a pointer variable or
   `&global` as the destination. */
#define D3_COPY_TO(var, src, size) { memcpy((void *)(var), (src), (size)); }

/* Same with both operands expressions. */
#define D3_COPY3(dst, src, size) { memcpy((dst), (src), (size)); }


/* the TL's (src/d3_d3d.c): Direct3D 8, its render options and viewport */
#include <d3d8.h>

typedef struct D3DCONFIG { /* 8 bytes (d3d_SetConfig copies 8 into d3d_Cfg) */
  unsigned char antialias : 1;
  unsigned char filter : 1; /* bit 1, bilinear (d3d_SetConfig) */
  unsigned char shadows
      : 3; /* bits 2 .. 4: object shadows on (d3_Render tests 0x1c, tl:0x433b9e; d3_ApplyGraphicsOptions
              stores the count's > 0 there, tl:0x4325f9) */
  unsigned char unk5 : 3;
  char pad01[3];
  int fillmode; /* 0x04 */
} D3DCONFIG;

extern D3DCONFIG d3d_Cfg; /* tl:0xff7ad0 */
extern D3DVIEWPORT8 d3d_Viewport; /* tl:0xff7ae0 */

#endif
