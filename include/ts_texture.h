/* ts_texture.c -- texture manager (D:\develop\Units\d3\ts_texture.c, allocation tags "d3_ts:...").
   Types and globals of the TU. Names are ours. */
#ifndef TS_TEXTURE_H
#define TS_TEXTURE_H
#include <windows.h> /* Win32 types */

#include "d3_types.h"
typedef D3TEXFLAGS
    TSFLAGS; /* tex_Load flags, passed by value: b[0] 0xff: slot from the front; b[2] 1: from
                the back, 4: animation frame */

/* One texture slot of the TL (the Direct3D 8 build): 0x70 bytes (tex_Init tl:0x450f90 allocates count * 0x70,
   ts_AllocSlot tl:0x451240 and tex_Find step 0x70). No software pixels, colour table, DirectDraw surface, stamp or
   cache: the slot holds the D3D8 texture (tex_Free tl:0x451030 releases tl:0x50) and the format it was loaded in
   (tex_Load tl:0x451560: DXT1, DXT3 when nomip; tex_SetFormat tl:0x452040). The bits lose hicolor: nomip / nocull /
   mirror / noscale one place lower (tex_Load sets tl:0x54 bit 2 from "_NM", 8 from opts bit 1, 0x10 from opts bit 6,
   0x20 from "_NS" or flags.b[2] 2; tex_Reload tl:0x451e40 reads noscale as 0x20). */
struct IDirect3DTexture8;
typedef struct TSTEXTURE { /* 0x70 bytes, d3_TexCount of them at tst_Textures */
  char name[0x40];
  int refs; /* 0x40, 0 = free slot */
  union {   /* 0x44 */
    int mask; /* size*size-1 | size-1; for an alias: index of the original */
    struct D3FLCACHE *
        cache; /* a "*fltx" ground cache texture: its cache record (d3fl_GetTexture) */
  };
  int group;                       /* 0x48, animation group, -1 = none */
  struct TSTEXTURE *src;           /* 0x4c, an alias's source (tex_CreateAlias tl:0x452190) */
  struct IDirect3DTexture8 *d3dtex; /* 0x50 */
  union {                          /* 0x54 */
    struct {
      unsigned char wrap : 1;    /* tex_Load opts bit 0 */
      unsigned char alias : 1;   /* shares the texture of tst_Textures[mask] */
      unsigned char nomip : 1;   /* name contains "_NM": no mipmaps */
      unsigned char nocull : 1;  /* tex_Load opts bit 1 */
      unsigned char mirror : 1;  /* tex_Load opts bit 6 (not for alpha textures) */
      unsigned char noscale : 1; /* name contains "_NS" (or flags.b[2] 2): not shrunk by d3_MipSkip */
    };
    unsigned char bits;
  };
  unsigned char f69 : 5; /* 0x55, the u scroll */
  unsigned char f6a : 5; /* 0x56, the v scroll */
  unsigned char pad57;
  TSFLAGS flags; /* 0x58, the flags tex_Load was called with */
  union {        /* 0x5c */
    int anim;
    struct {
      unsigned char frames;    /* 0x5c */
      unsigned char frame;     /* 0x5d */
      unsigned char speed : 4; /* 0x5e, index into d3_AnimDiv */
    };
  };
  int format;            /* 0x60, the D3DFORMAT of the texture */
  unsigned int size;     /* 0x64 */
  unsigned int origsize; /* 0x68 */
  unsigned int colorkey; /* 0x6c, flags.b[1] in each of the three colour bytes */
} TSTEXTURE;

/* Copy as D3_COPY (d3.h; the original's was inline asm), both operands pointer variables or `&global`. */
#define D3_COPY_AT(dvar, svar, size) { memcpy((void *)(dvar), (void *)(svar), (size)); }

typedef struct TSHICOL { /* 0x308 bytes, ts_HiColCount of them at ts_HighColour */
  unsigned short
      *tab; /* 0x8200 bytes: 64 shades of 256 colours, then the 256 colours */
  unsigned char rgb[0x100][3]; /* 0x004 */
  unsigned int free;           /* 0x304, unused palette entries */
} TSHICOL;

void tex_SetPalette(void *pal); /* 0x45fb30 */

/* declared in other units' headers before (moved to the owner) */
void tex_Exit(void); /* 0x45fd00 */
void tex_Init(int count, int mips);            /* tl:0x450f90 */
void tex_ReloadAll(void (*cb)(int, int, int)); /* tl:0x451f50 */
/* the TL's: tex_SetHiColor's place (d2_FillViewTextures), tex_Create's (d3s_CacheBind) */
char tex_SetFormat(TSTEXTURE *, int); /* tl:0x452040 */
TSTEXTURE *tex_Create(char *, int, int, int, TSFLAGS, unsigned char,
                      unsigned char, char); /* tl:0x452080 */
void ts_UpdateScroll(unsigned long time);                 /* 0x460cb0 */
char *tex_FindFile(char *name);                           /* 0x45f9f0 */

#endif
