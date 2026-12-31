/* d3_fl.c -- terrain ("floor") texture cache, allocation tag prefix "d3_fl:" (so probably d3_fl.c;
   no path string). Names are ours. */
#ifndef UNK_43EAB0_H
#define UNK_43EAB0_H
#include "d3_engine.h" /* D3CLIP / D3BGFPOLY / D3TRI */
#include "d3.h"        /* the D3 records and typedefs this header names */

typedef unsigned char *D3FLSRC
    [8]; /* source textures of the 8 tile types, 64x64 pixels of 4 bytes */

typedef struct D3FLTILES {   /* 0x30 bytes, the input of d3fl_Render */
  D3FLSRC *src;              /* 3 mip levels (64, 32, 16 pixels per tile) */
  int x, y;                  /* 0x04, tile position in the map */
  unsigned int texsize;      /* 0x0c, of the texture drawn into */
  unsigned int n;            /* 0x10, tiles per side */
  unsigned char tiles[5][5]; /* 0x14, (n + 1)^2 tile types */
  char pad2d[0x3];
} D3FLTILES;

typedef struct D3FLCACHE { /* 0x44 bytes, one cached terrain texture */
  struct TSTEXTURE *tex;
  unsigned int stamp; /* 0x04, d3_FrameCount (frame) of the last use */
  unsigned int size;  /* 0x08, tiles per side (1, 2 or 4) */
  int hash;           /* 0x0c, of the tile indices, + d3_CurrentScene */
  D3FLTILES t;        /* 0x10, what d3fl_Render draws */
  signed char flag;   /* 0x40 */
  char pad41[0x3];
} D3FLCACHE;

typedef struct
    D3FLUV { /* a texture coordinate of d3f_Jitter, 3 per triangle */
  float u, v;
} D3FLUV;
#define D3FL_2PI 6.2831855f

typedef void (*D3FLBLEND)(unsigned short *dst, unsigned long *w,
                          unsigned char **src, unsigned int n);

/* ---- terrain map (d3_Terrain, D3SCENE.map); layout as far as this file uses it ---- */

#define D3FL_WHITE                                                             \
  0xffffffL /* a tile vertex's (D3VERTEX) color: r = g = b = 255, alpha 0 */

typedef struct
    D3FLWREG { /* 0x14 bytes, a water row of a tile; the list ends with y < 0 */
  int idx;     /* first point */
  int y;
  int x0, x1;
  unsigned char flag; /* 0x10, the region (0xff: none yet); tl: unsigned (d3fl_WaterPoint's cmp with the -1 in al,
                         tl:0x434d71) */
  char pad11[0x3];
} D3FLWREG;

/* tl: the TL's tile (0x1f4 bytes; the TL's d3_fl loops step by 0x1f4, regions tl:0x7da0 = 0xa0 + 64 * 0x1f4) draws
   its ground as D3DX meshes, one pair per tile type (src/d3_fl.c, d3fl_BuildLayers), and its water from a vertex
   and an index buffer of its own (d3fl_PrepareWater, d3fl_DrawWater). Names are ours. */
typedef struct D3FLLAYER { /* 0x34 bytes, the meshes of one tile type in a tile */
  DWORD *blendAttr;  /* 0x00, "d3fl:BlendAttributes": a blend triangle's subset (1: drawn once more, added) */
  DWORD *uniqueVerts; /* 0x04, "d3fl:UniqueVertexIndices": per vertex its map index, alpha in the top byte */
  DWORD *blendVerts;  /* 0x08, "d3fl:BlendVertexIndices" */
  WORD *uniqueIdx;    /* 0x0c, "d3fl:UniqueIndices": the cells of this type alone */
  WORD *blendIdx;     /* 0x10, "d3fl:BlendIndices": the cells this type shares with others */
  struct ID3DXMesh *unique; /* 0x14, drawn opaque (d3fl_DrawTiles) */
  struct ID3DXMesh *blend;  /* 0x18, drawn blended by the vertices' alpha */
  int mode;           /* 0x1c, 1: the tile's base layer (its blend cells drawn opaque), 2: blended */
  unsigned int nUniqueVerts; /* 0x20 */
  unsigned int nBlendVerts;  /* 0x24 */
  unsigned int blendAdd;     /* 0x28, 1: blendAttr marks triangles of subset 1 (drawn added) */
  unsigned int nUniqueFaces; /* 0x2c */
  unsigned int nBlendFaces;  /* 0x30 */
} D3FLLAYER;

typedef struct D3FLTREG { /* 0x14 bytes, the water triangles of one region in a tile's index buffer */
  int vmin;   /* lowest vertex index */
  int nverts; /* vertex index range */
  int start;  /* first index */
  int nprims;
  struct D3FLREGION *region;
} D3FLTREG;

typedef struct D3FLTILE {
  D3FLLAYER layers[8];                /* 0x000, by tile type */
  struct IDirect3DIndexBuffer8 *wib;  /* 0x1a0, the water triangles */
  struct IDirect3DVertexBuffer8 *wvb; /* 0x1a4, the water points (dynamic, filled by d3fl_DrawWater) */
  int nwtregs;        /* 0x1a8 */
  int nwpoints;       /* 0x1ac */
  int nwpolys;        /* 0x1b0 */
  D3FLTREG *wtregs;   /* 0x1b4, "d3fl:TileRegions" */
  D3FLWREG *wregions; /* 0x1b8 (map_Region tl:0x43a8ce reads map + 0x258) */
  signed char water;  /* 0x1bc */
  char pad1bd[0x3];
  D3VECTOR4 center;   /* 0x1c0 */
  int npoints;        /* 0x1d0 */
  int npolys;         /* 0x1d4 */
  float lodDistBias;  /* 0x1d8 */
  float centerDist;   /* 0x1dc */
  float zmin, zmax;   /* 0x1e0 */
  int lodDelay;       /* 0x1e8 */
  unsigned char hmin; /* 0x1ec */
  unsigned char hmax; /* 0x1ed */
  unsigned char lodLevel; /* 0x1ee (map_Pick tl:0x43a199 reads map + 0x28e) */
  signed char lod;        /* 0x1ef (d3fl_Invalidate tl:0x434bf8 sets map + 0x28f of each tile to -1) */
  signed char nextLod;    /* 0x1f0 */
  union {
    unsigned char clip; /* 0x1f1 */
    D3CLIP clipCode;
  };
  char pad1f2[0x2];
} D3FLTILE;

typedef struct D3FLREGION { /* 0x158 bytes, a water region */
  struct TSTEXTURE *tex;
  struct TSTEXTURE *tex2; /* 0x04 */
  D3TEXFLAGS flags;       /* 0x08 */
  union {
    float scrollSpeedU;   /* 0x0c, speed of the texture offset uOfs */
    int scrollSpeedUBits; /* 0x0c, the same bits as an int: the scene file writes it with bio_wr_i (d3_WriteMap) */
  };
  union {
    float scrollSpeedV;   /* 0x10, speed of the texture offset vOfs */
    int scrollSpeedVBits; /* 0x10, the same bits as an int (d3_WriteMap) */
  };
  union {
    float f14;   /* 0x14 */
    int f14Bits; /* 0x14, the same bits as an int (d3_WriteMap) */
  };
  float speed[4];      /* 0x18, of the wave phases */
  float amp[4];        /* 0x28, wave amplitudes */
  float wave[4][4][4]; /* 0x38, 16 wave vectors */
  float wavePhase[4];  /* 0x138, wave phases (mod 2 pi) */
  float uOfs; /* 0x148, texture offset u (mod 1), scrolled by scrollSpeedU */
  float vOfs; /* 0x14c, texture offset v (mod 1), scrolled by scrollSpeedV */
  unsigned long time; /* 0x150 */
  int water;          /* 0x154, water type, 0 = none */
} D3FLREGION;

typedef struct D3FLMAP {
  union {
    int size; /* 0x00, height map side */
              /* clang-format off */
        volatile int sizeFresh;     /* 0x00, size read anew: d3fl_LoadMap reloads it where VC6 would reuse the load
                                       (@original, two adjacent loads of [map] at 0x442580 / 0x442949) */
              /* clang-format on */
  };
  int n; /* 0x04, cells per tile side (x / n is the tile; d3s / d3_sm sample by tile) */
  int idxMask; /* 0x08, mask of a flat map index: size*size - 1 | size - 1 */
  unsigned int mask;     /* 0x0c, size - 1 */
  unsigned char *height; /* 0x10 */
  unsigned char *types;  /* 0x14, tile type per map point */
  unsigned char *water;  /* 0x18 */
  unsigned char *light;  /* 0x1c */
  void *lightofs;        /* 0x20, "d3_fl:LightOffset", 4 bytes per map point (tl: "d3fl:TexUVs", the texture
                            coordinates, 8 bytes per map point) */
  unsigned char *divide[3]; /* 0x24 */
  struct TSTEXTURE *tex[8]; /* tl:0x30, the tile types' textures (d3fl_LoadTexture, d3fl_DrawTiles); every later
                               field is 0x40 bytes nearer in the TL (orgx tl:0x50, scale tl:0x60, hscale tl:0x84) */
  /* 0x90..0xcc: the map transform, three axis vectors + origin (D3MATRIX rows; LoadMap writes the fields
     one by one): xAxis = map x in world space, zAxis = map y, yAxis = height */
  float orgx, orgy,
      orgz; /* 0x90, world position of map point (0, 0), height 0 */
  char pad9c[0x4];
  union {
    float scale;   /* 0xa0, world x per map x (xAxis.x) */
    int scaleBits; /* 0xa0, the same bits as an int: the scene file writes it with bio_wr_i (d3_WriteMap) */
  };
  float xAxisY, xAxisZ; /* 0xa4, xAxis.y / xAxis.z */
  char padac[0x4];
  float zAxisX, zAxisY; /* 0xb0, map y axis in world space */
  float negScale;       /* 0xb8, -scale (zAxis.z) */
  char padbc[0x4];
  float yAxisX; /* 0xc0, height axis in world space */
  union {
    float hscale;   /* 0xc4, world height per height unit (yAxis.y) */
    int hscaleBits; /* 0xc4, the same bits as an int (d3_WriteMap's bio_wr_i) */
  };
  float yAxisZ; /* 0xc8 */
  char padcc[0x4];
  float ambient[3]; /* 0xd0 */
  char paddc[0x4];
  D3FLTILE tiles[8][8];    /* 0xe0 */
  D3FLREGION *regions;     /* 0x19e0 */
  char name[0x40];         /* 0x19e4, D3FLDESC.name */
  char texname[0x40];      /* 0x1a24, D3FLDESC.texname */
  char typenames[8][0x40]; /* 0x1a64, texture names of the tile types */
  float lodDist2; /* 0x1c64, 20: distance above which a tile gets level 2 */
  float lodDist4; /* 0x1c68, 40: distance above which a tile gets level 4 */
  float jitter;  /* tl:0x802c, 0.05 (d3fl_MakeDivide): the texture coordinates' random offset inside a tile */
  float uvScale; /* tl:0x8030, 0.25: texture coordinates per map point */
  unsigned char
      watertype; /* 0x1c6c (tl: 0x8034), tile type of water ("WASSER"), 0xff = none */
  unsigned char nregions; /* 0x1c6d */
  unsigned char dirty : 1; /* 0x1c70 */
  unsigned char nolight : 1;
  unsigned char lod : 3;
  unsigned char : 3;
  unsigned char shift : 4; /* 0x1c71 (tl: 0x8037) */
  unsigned char : 4;
  /* tl: 0x8038 bytes (the TL's d3fl_LoadMap allocates 0x8038, tl:0x438591): the flag bytes tl:0x8036 / 0x8037
     follow nregions directly */
} D3FLMAP;

extern float
    d3fl_LightMargin; /* 0x633740, world units added to map->scale when a light's
                         ground radius is converted to map cells (d3fl_LightCB; no writer) */
char map_Pick(D3FLMAP *map, D3VECTOR *pos, char lod, int *x, int *y,
              float *h);         /* 0x4463b0 */
extern const D3VECTOR4 d3_ZAxis; /* 0x5ebb74, (0, 0, 1) */
extern float d3fl_Shade[1024];   /* 0xfb9940, sun shade by -cos(angle) * 1023 */
/* float to int in the current rounding mode (the original's fistp), as d3_FtoI in d3_engine.h */
static inline void d3fl_FtoI(int *dst, float f) {
  *dst = (int)lrintf(f);
}
static inline void d3fl_FtoI2(float f, int *dst) {
  *dst = (int)lrintf(f);
}
struct TSTEXTURE *tex_Find(char *name); /* 0x45f980, ts_texture.c  */
struct TSTEXTURE;
void tex_AddRef(struct TSTEXTURE *tex, char all); /* 0x4601b0, ts_texture.c */
/* Byte fill (as D3E_FILL in d3_engine.h). */
#define D3FL_FILL(dvar, val, size) { memset((void *)(dvar), (val), (size)); }
/* Copy (as D3_COPY_TO in d3_d3d.h). */
#define D3FL_COPY_TO(var, src, size) { memcpy((void *)(var), (src), (size)); }
/* The same with a plain variable as the source (d3fl_Draw's left and bottom edges). */
#define D3FL_COPY_CV(var, src, size) { memcpy((void *)(var), (void *)(src), (size)); }
extern unsigned int d3fl_Count; /* 0x633744 */
extern D3FLCACHE *d3fl_Cache;   /* 0x63374c */
extern unsigned char
    d3fl_DetailShift; /* 0x633750, 6 - log2(detail scale): 0x40 >> it gives d3fl_DetailScale */
extern char d3fl_Mips;    /* 0x63373c */
extern char
    d3fl_MapShift; /* 0x63373d, texture shift copied into D3FLMAP.shift (d3fl_Init argument) */
extern unsigned long
    d3fl_Width64[64 * 64]; /* 0xfbcd40, blend weights for 64 pixels per tile */
extern unsigned long d3fl_Width32[32 * 32]; /* 0xfbbd40 */
extern unsigned long d3fl_W16[16 * 16]; /* 0xfbb900 */
extern unsigned long
    d3fl_ColorTblArray[3][256];   /* 0xfbac60, 8-bit channel -> 16-bit pixel bits */
extern float d3f_Jitter[];  /* 0xfc0d60 */
extern float d3f_UV[2][8];  /* 0xfbb8a0 */
extern D3FLBLEND d3fl_Blend; /* 0x5fb970 */
extern unsigned int
    d3f_NTile; /* 0xfbb870, pixels per tile in the texture being drawn */
extern int d3fl_DstStride_val; /* 0xfbb874, bytes per texture row */
extern int d3fl_SourcePitchVal; /* 0xfbbd10, source bytes per row step */
extern int d3fl_SrcStepVal;  /* 0xfc0d40, source bytes per pixel step */
extern int d3fl_WStride;   /* 0xfc2560, weight bytes per row step */
void _m_empty(void);      /* MMX emms intrinsic (Processor Pack) */

void d3fl_Invalidate(D3FLMAP *map); /* 0x440140 */
struct TSTEXTURE;
struct TSTEXTURE *
tex_CreateHi(char *name, int size, D3TEXFLAGS flags, unsigned char f0,
             unsigned char f6a,
             char mips); /* 0x4613b0, ts_texture.c (TSFLAGS is D3TEXFLAGS) */

/* d3_fl.c functions used before their definition */
void d3fl_BlendC(unsigned short *dst, unsigned long *w, unsigned char **src,
                 unsigned int n); /* 0x43eab0 */
void d3fl_BlendMMX(unsigned short *dst, unsigned long *w, unsigned char **src,
                   unsigned int n);   /* 0x43ed70 */
void d3fl_MakeJitter(float *out);     /* 0x43f300 */
void d3fl_Flush(void);                /* 0x43f990 */
void d3fl_PrepareWater(D3FLMAP *map); /* 0x440360 */

/* ---- 0x441f50..0x4439e0 (worker map) ---- */
extern const char d3fl_Suffix
    [3][11]; /* 0x5ebaa8, "", "_high_1", "_high_2": source texture mip levels */
void d3fl_ReloadTextures(D3FLMAP *map); /* 0x442280 */
extern D3VECTOR4 d3fl_OrgRec; /* 0xfbbd30, map point (0, 0, 0) in world space */
extern D3VECTOR4 d3fl_AxisX_rec;  /* 0xfc0d50, world step per map x */
extern D3VECTOR4 d3fl_DirY;  /* 0xfbbd00, world step per height unit */
extern D3VECTOR4 d3fl_AxisZ;  /* 0xfbb8e0, world step per map y */
extern D3VERTEX d3fl_Box[8];  /* 0x6334b8, result of d3fl_TileBox */
typedef struct
    D3FLDESC { /* input of d3fl_LoadMap; null pointers / size <= 0 mean load from files */
  char name
      [0x40]; /* height map "boden/<name>.bmp", water map "boden/<name>_w.bmp" */
  unsigned char *height;   /* 0x40 */
  unsigned char *water;    /* 0x44 */
  char texname[0x40];      /* 0x48, tile type map "boden/<texname>.bmp" */
  unsigned char *types;    /* 0x88 */
  void *lightofs;          /* 0x8c */
  float scale;             /* 0x90, world units per map point */
  float hscale;            /* 0x94, world units per height unit */
  int nregions;            /* 0x98 */
  int size;                /* 0x9c, side of the in-memory maps */
  D3FLREGION *regions;     /* 0xa0 */
  char typenames[8][0x40]; /* 0xa4, floor textures */
} D3FLDESC;
/* Copy (as D3_COPY3 in d3_d3d.h) */
#define D3FL_COPY(dst, src, size) { memcpy((dst), (void *)(src), (size)); }
extern struct VFSDIR *vfs_Root;        /* 0x6333fc, vfs.zig */
D3FLMAP *d3fl_LoadMap(D3FLDESC *desc); /* 0x442390 */
struct TSTEXTURE *tex_GetFrame(
    int index,
    unsigned char
        frame); /* 0x460b00, ts_texture.c (d3_fl.c reads it through tex_GetFrameF) */
#ifndef DATA_VIEWS_H
extern const unsigned int
    d3_AnimDiv[11]; /* 0x5ebc64, ts_texture.c: indexed by speed - 1 */
#endif
extern D3VECTOR4 d3f_LightColor; /* 0xfbb860, color per light-map unit */
extern D3VECTOR4 d3fl_Ambient;  /* 0xfbbd20 */
extern D3VECTOR4
    d3f_SunColData; /* 0xfbb880, added where the light map has bit 7 */

/* ---- 0x4439e0..0x446990 (worker d3fl3) ---- */
int map_PickScreen(D3FLMAP *map, int x, int y, float r,
                   D3VECTOR *out);          /* 0x446750 */
int map_Region(D3FLMAP *map, int x, int y); /* 0x446910 */
struct TSTEXTURE;
struct TSTEXTURE *
tex_Prepare(struct TSTEXTURE *tex); /* 0x4614c0, ts_texture.c */

/* ---- 0x4439e0 (worker d3fl4) ---- */
typedef struct
    D3FLSPLIT { /* 12 bytes, D3FLTILE.split: a vertex added on a tile edge next to a finer tile */
  D3VERTEX *p;
  unsigned int x, y; /* map position */
} D3FLSPLIT;
extern D3VECTOR4 d3_AmbientColor; /* 0x5fcc78, ambient light color */
extern D3VECTOR4 d3_SunColor; /* tl:0x6619e4 (16 bytes before d3_Busy, as the TL's other engine vectors) */
void d3fl_Draw(D3FLMAP *map, char water); /* 0x4439e0 */

/* ---- 0x446990..0x446e10 (was unk_446990.h) ---- */
extern D3VECTOR4 d3engine_Frustum[5]; /* 0xfc2960, view ray directions (x, y, z, w) */
void d3fl_FreeTiles(D3FLMAP *map); /* 0x441db0 */
void d3fl_Inflate(D3FLMAP *map);   /* 0x441ea0 */
void d3fl_MakeLight(D3FLMAP *map); /* 0x441860 */

/* declared in other units' headers before (moved to the owner) */
void d3fl_MakeDivide(D3FLMAP *map);  /* 0x441300 */
/* the divide maps alone, which the simulation's ground heights read (map_Pick) */
void d3fl_Divide(D3FLMAP *map);
void d3fl_DivideInto(D3FLMAP *map, unsigned char *out[3]);
void d3fl_SetShift(D3FLMAP *map, unsigned char shift,
                   char light);                               /* 0x446dc0 */
void d3fl_Exit(void);                                         /* 0x43fed0 */
float d3fl_FarDist(D3FLMAP *map, D3VECTOR *pos, D3MATRIX *m); /* 0x446990 */
void d3fl_Init(char mips, char shift); /* tl:0x434990 */
void d3fl_SetMips(char on); /* 0x43f930 */
int d3fl_DrawLog(D3FLMAP *map, char *out); /* the port's: d3_DrawLogEffects's water */

#endif
