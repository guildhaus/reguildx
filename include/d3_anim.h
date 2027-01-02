struct D3VECTOR4;
/* d3_anim.c types: vertex animations ("d3_anim_CalculateAnimNormals" allocation tags).
   Field names unkXXX are byte offsets whose meaning is not known yet. */
#ifndef D3_ANIM_H
#define D3_ANIM_H
#include "d3.h" /* the D3 records and typedefs this header names */

typedef struct
    D3ANIMFRAME { /* 0xc0 bytes, one key frame of a vertex animation */
  int time; /* 0x00, start time of the frame (ch_CheckAniMorph blends over half the gap) */
  int count;      /* 0x04, the time to the next frame (* 3 after loading) */
  D3VECTOR base;  /* 0x08, packed positions: base + byte * scale */
  D3VECTOR scale; /* 0x14 */
  D3VECTOR move;  /* 0x20, root motion of the whole segment (position) */
  D3VECTOR turn;  /* 0x2c, (angles) */
  float radius;   /* 0x38, mesh radius minus the frame's extent */
  D3VECTOR min;   /* 0x3c, bounding box */
  D3VECTOR max;   /* 0x48 */
  struct {
    D3VECTOR pos, rot;
  } bone[4];              /* 0x54, skeleton animations: bone transforms */
  unsigned char *packed;  /* 0xb4, 3 bytes per vertex */
  unsigned char *normals; /* 0xb8, 3 bytes per vertex */
  D3VECTOR *
      pos; /* 0xbc, 12 bytes per vertex (the loader's points, freed after packing) */
} D3ANIMFRAME;

typedef struct D3ANIMDATA D3ANIMDATA;
struct
    D3ANIMDATA { /* 0x16c bytes, cached animation (LRU list); d3_LoadBinaryAnimStream reads a
                    stream file ("tp_veranimstream") into it */
  union {
    char name
        [0x140]; /* the name in the first 0x40 bytes, the bone names after it (D3ANIM_BONENAME) */
    struct {
      char namePad[0x40];
      char boneNames
          [4]
          [0x40]; /* 0x040, the skeleton's bone names (the stream's link names, tag 0x38) */
    };
  };
  int nverts;  /* 0x140 */
  int nbones;  /* 0x144, skeleton animations: bone names follow the name */
  int nframes; /* 0x148 */
  int refs;    /* 0x14c */
  int first; /* 0x150, first frame of the animation range (the stream's chunks 0x29 / 0x2a, d3_LoadBinaryAnimStream) */
  int last;  /* 0x154, last frame, -1: nframes */
  unsigned int lastuse; /* 0x158, d3_FrameCount at the last use */
  D3ANIMFRAME *frames;  /* 0x15c */
  D3ANIMDATA *next;     /* 0x160 */
  D3ANIMDATA *prev;     /* 0x164 */
  signed char normals;  /* 0x168, normals calculated */
  signed char
      relative; /* 0x169, points relative to the frame position (d3_LoadBinaryAnimStream's relative) */
  char pad16a[0x2];
};

int d3anim_GetSize(D3ANIMDATA *a);                            /* 0x434a80 */
char d3anim_Purge(int limit, int size);                       /* 0x434af0 */
void d3anim_Release(D3ANIMDATA *a, char now);                 /* 0x434b70 */
void d3anim_PurgeUnused(void);
float d3anim_MaxRadius(D3VECTOR4 *v, int n);                  /* 0x434d00 */
void d3anim_CalculateAnimNormals(D3ANIMDATA *a, D3BGF *mesh); /* 0x434d60 */

int d3anim_NextFrame(D3ANIMFLAGS f, int frame, int a, int b,
                     int c);          /* 0x4324e0 */
char d3anim_MapBones(D3OBJECT *obj);  /* 0x4319e0 */
void d3anim_PoseBones(D3OBJECT *obj); /* 0x431ae0 */

/* Object path animations: D3PATH / D3PATHKEY in d3.h (D3ANIMKEY there is the same key as d3anim_CreatePath takes it). */
/* The copy as D3_COPY (d3.h). */
#define D3PATH_COPY(dst, src, size) { memcpy((dst), (void *)(src), (size)); }

void d3path_Tangents(D3PATHKEY *k0, D3PATHKEY *k1,
                     D3PATHKEY *k2); /* 0x432530 */
void d3path_Init(D3PATH *p);         /* 0x433b50 */

/* ---- round 3 (worker d3_left) ---- */
#define D3ANIM_BONENAME(a, i)                                                  \
  ((a)->name + 0x40 * ((i) + 1)) /* bone names follow the name */
D3ANIMDATA *d3anim_CreateMorphAnim(D3BGF *mesh, D3ANIMDATA *src,
                                   D3ANIMFRAME *frame, D3ANIMDATA *dst,
                                   D3ANIMFRAME *dframe, D3BGF *dmesh,
                                   char *name, int n); /* 0x433f80 */

/* declared in other units' headers before (moved to the owner) */
void d3anim_ApplyRootMotion(D3OBJECT *obj, D3ANIMSLOT *s, int from, int to,
                            int flags);                        /* 0x4315c0 */
void d3anim_PauseAnim(D3SURF *ctl, char *name);                /* 0x435810 */
void d3anim_PlayAnim(D3SURF *ctl, char *name, char on);        /* 0x435870 */
void d3anim_SetFrame(D3OBJECT *obj, D3ANIMSLOT *s, int frame); /* 0x435950 */
void d3anim_ApplyMotionTo(D3OBJECT *obj, D3ANIMSLOT *s, int sub, int frame, int flags); /* tl:0x42aa40 */
void d3anim_RootPosAt(D3OBJECT *obj, D3ANIMSLOT *s, int frame, int sub, D3VECTOR *out); /* tl:0x42b480 */
char d3anim_TickObject(D3OBJECT *obj, void *ctx);      /* the port's (the fixed sim tick) */
/* the port's: steps slot j of the first surface of obj, whose clockOwner is set, by dt ticks at now (ch.c
   ch_StepClock), its root motion onto the owner's place, which obj follows; *endFrame as the engine's step keeps it.
   0 playing, 1 ended (the root to *endFrame by d3anim_ClockEnd, the slot to free), 2 ended and kept */
extern int (*d3anim_ClockStep)(D3OBJECT *obj, int j, unsigned int now, unsigned int dt, int *endFrame);
/* the port's: the ended animation of slot j moves the owner's root to endFrame where it is not relative (ch.c
   ch_EndClock) */
extern void (*d3anim_ClockEnd)(D3OBJECT *obj, int j, int endFrame);
/* the port's: obj's path, its owner's turn, places the owner at v, its angles with rot; obj follows (ch.c
   ch_PlaceBody) */
extern void (*d3anim_PlaceBody)(D3OBJECT *obj, const D3VECTOR *v, int rot);
/* the port's: steps the path of obj, whose clockSlots has D3_CLOCK_PATH, by dt ticks (ch.c ch_StepTurn): 0 playing,
   1 ended (placed at its end, the path to free), 2 ended and kept (placed at its end) */
extern int (*d3anim_TurnStep)(D3OBJECT *obj, float dt);
/* the port's: the tangents into a path's last key flattened, once a path that plays once nears its end */
void d3path_FlattenEnd(D3PATH *P);
void d3anim_StepCamera(D3OBJECT *obj, float dt);       /* the port's: the camera by the frame's time */
char d3anim_AnimateTexture(D3OBJECT *obj, void *ctx); /* the port's */

#endif
