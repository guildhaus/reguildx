struct D3PATH;
struct D3FLMAP;
struct SBSAMPLE;
struct SBBANK;
struct D3VECTOR;
struct D3FLMAP;
struct D3SM;
struct D3SURF;
/* ch.c -- characters ("ch_SetVisible(): invalid character", "ch_Create:Too many characters!"),
   original file name unknown. Starts at 0x402140 and continues past 0x4028a0. Field names unkXXX are
   byte offsets whose meaning is not known yet. Names are ours. */
#ifndef UNK_402140_H
#define UNK_402140_H
#include "d3.h" /* D3VECTOR / D3OBJECT / D3PATH / D3SCENE: the character record embeds them */
#include "world.h" /* CHACTION */
struct D3OBJECT;
struct PATHOUT;

/* the bodies' slots: the original's 768 for the bodies every machine has, then the port's for the bodies of this
   machine's own display (ch_Alloc), so that a shared body finds the same free slots on every machine */
#define CH_SHARED_MAX 768
#define CH_LOCAL_MAX 256
#define CH_MAX (CH_SHARED_MAX + CH_LOCAL_MAX)
/* a model's animation slots (D3SURF.slots), which a body's record holds by their index (CHANIMATION.slots) */
#define CH_ANIM_SLOTS 3

struct CHACTION;

/* the bodies' records (CHARACTER, its CHWALKSTATE and CHCONTACT) are world.h's, src/zig/world/body.zig: ch_Bodies the
   shared slots' (World), ch_LocalBodies this machine's own after them (View), a slot's record ch_BodyAt(slot) */
#ifndef WORLD_OPAQUE
_Static_assert(sizeof(ch_Bodies) / sizeof(ch_Bodies[0]) == CH_SHARED_MAX, "ch_Bodies");
_Static_assert(sizeof(ch_LocalBodies) / sizeof(ch_LocalBodies[0]) == CH_LOCAL_MAX, "ch_LocalBodies");
_Static_assert(sizeof(((CHANIMATION *)0)->slots) / sizeof(CHANIMCLOCK) == CH_ANIM_SLOTS, "CHANIMATION.slots");
/* the body in the slot, 0 when it is free: a record is a body while its id names its slot (ch_Alloc, ch_Delete) */
static inline WORLD_RO CHARACTER *ch_Listed(int slot) {
  return ch_BodyAt((unsigned int)slot)->id == slot ? ch_BodyAt((unsigned int)slot) : 0;
}
#endif
/* a body of this machine's own (ch_LocalBegin, ch_MakeLocal): its slot is after the shared ones. Its actions are its
   own */
#define CH_LOCAL(ch) (ch_BodySlot(ch) >= CH_SHARED_MAX)

/* this machine's drawing of a body (ch_Puppet), by the body's slot: View */
typedef struct CHPUPPET {
  unsigned short flags; /* the CHP_* bits below: ch_PFlag, ch_SetPFlag */
  /* the engine's objects and animations of the body, at the original's CHARACTER offsets */
  D3OBJECT *obj;                /* 0x34, the body: CH_OBJ */
  D3OBJECT *rightHand;          /* 0x64, the object in the right hand (ch_SetHandObject hand 2, ch_SetVisible) */
  D3OBJECT *leftHand;           /* 0x68, the object in the left hand (ch_SetHandObject hand 1) */
  D3OBJECT *headObject;         /* 0x6c, the object on the head (ch_SetHandObject hand 3) */
  struct D3ANIMSLOT *slot;      /* 0x70, current animation */
  struct D3ANIMSLOT *sitSlot;   /* 0x74, the sitting animation (ch_SetSitAnim), 0: none */
  D3PATH *turnAnim;             /* 0x78, the path animation a turn action created (CH_ANIM078) */
  struct D3ANIMSLOT *morph;     /* 0x7c, blend between two animations (ch_MorphName) */
  /* what morph was made of, which the record takes with the morph when the body's animations become the shared
     code's (ch.c ch_AdoptAnims): its clock steps by it */
  CHBLEND blend;
  struct D3ANIMDATA *next;      /* 0x80, animation to start next */
  signed char nextloops;        /* 0x84, the times next plays; a shared body's are its record's (ch_SetNext) */
  struct CHTRANSPORT *transport; /* 0x124, the transport object the body moves with (ch_AttachTransport) */
  D3OBJECT *lowPolyBody;        /* 0x22c, low-poly body */
  /* the original's CHARACTER 0x228, called by ch_Delete (sv_ShowBubble sets sv_ReleaseBubble) */
  void (*onDelete)(struct CHARACTER *ch);
  /* the body's texture set (gm_SelectModelVariant: the owner's id modulo the mesh's set count), selected again when
     the character changes scene */
  unsigned char texSet;
  int familySlot; /* the family-choose slot the character was placed at (0 .. 5, main_ChooseFamily), -1: not placed */
  /* the picture of the head this body shows (f3gm.c gm_ShowHeadIcon), 0: none chosen. The original wrote it into the
     owner's AICHAR.portrait */
  int portrait;
  int idle;    /* the idle animation this machine plays on the body (ch_Update): CH_IDLE_* */
  int unshown; /* the drawing hides the body (ch_Show), where CH_HIDDEN is its shared visibility */
  int ghost;   /* a stand-in that shows a body's walk out of the shown building, deleted when its actions are done */
  /* its record held its animations at the last ch_KeepAnims: else the record takes them from its model there */
  unsigned char animsKept;
  /* its place in this machine's order of creation, never repeated in the process: it ties ch_Order's names (a shared
     script's figures share a name, "hausbau_char_1", are created in the same order on every machine and take slots in
     another, evt.h evt_Share) and names its morph (ch_MorphName) */
  unsigned int birth;
  /* the event script the body runs, -1 none (evt_Stop clears it): the original's CHARACTER 0x28. The display's
     scripts set it, so it is each machine's; a shared handler only stops what it names */
  int scriptId;
  /* a building's interior as each machine's presentation (docs/simulation.md, interiors) */
  struct CHACTION *pres;   /* this machine's own actions of a body in a building, run while it has no shared one */
  struct CHACTION *parked; /* the shared code's walks in a building, which the shared queue does not step */
  /* a presentation action runs or ran on the body since it rested: it runs on presFlags and walk, copies of the
     body's CH_PRES_FLAGS bits and walk state, and presFading is the drawing's fade its end restores */
  int presOn;
  unsigned short presFlags;
  int presFading;
  CHWALKSTATE walk;
} CHPUPPET;
CHPUPPET *ch_Puppet(const CHARACTER *ch);
/* a body whose place becomes the shared code's (made, entering a scene, a fight's copy) takes its engine object's
   place and angles; from then on the shared code moves the body */
void ch_AdoptPlace(CHARACTER *ch);
/* the shared code moves or turns the body, and its engine object follows; the display's moves and a presentation's
   move the object alone */
void ch_MoveBody(CHARACTER *ch, const D3VECTOR *pos);
void ch_TurnBody(CHARACTER *ch, const D3VECTOR *rot);
void ch_TurnBodyXYZ(CHARACTER *ch, float x, float y, float z);
/* after the engine's step: the town's and the fights' bodies whose models have no animations (no material) take the
   place their objects' paths gave them; the others' root motion and turn moved the bodies (ch_MarkClocks) */
void ch_TakeMotion(void);
/* the shared bodies' records of their animations (CHARACTER.anim) where the shared code places them, else none:
   before and after each tick's step and at the minute, before its hash. The slots that are not the body's are none; a
   body whose animations become the shared code's takes its model's slots and path, and a cart that becomes the
   shared code's its object's place; a body without a cart in the town has none */
void ch_KeepAnims(void);
/* The shared code's starts and changes of a body's animations: where the shared code keeps the body's place, they
   write its record (CHARACTER.anim) first and the model's slot takes the record's values, to draw them; elsewhere
   they write the slot. The words of a slot's flags as the record keeps them: */
#define CH_ANIM_LOOPS 0 /* the loops left and the direction and loop bits (D3ANIMFLAGS b[0..3]) */
#define CH_ANIM_ROOT 1  /* the root motion (b[4..7]) */
#define CH_ANIM_PLAY 2  /* the play bits (b[8..11]) */
#define CH_ANIM_ONCE 0x1000u     /* CH_ANIM_LOOPS: b[1] 0x10 */
#define CH_ANIM_FINISHED 0x2000u /* CH_ANIM_LOOPS: b[1] 0x20, the animation ran out */
#define CH_ANIM_PLAYING 2u       /* CH_ANIM_PLAY: it plays */
#define CH_ANIM_STOP_AT 4u       /* CH_ANIM_PLAY: it stops within its stop radius of its stop place */
#define CH_ANIM_STOPPED 8u       /* CH_ANIM_PLAY: it stopped there */
/* the engine starts name in the first free slot of the body's model; the record takes the slot whole, as the engine
   leaves its stop place and radius from the slot's last use, and its frames from the motion table (animclock.h).
   blendLength: the ticks of the body's morph, which the record names "morph"; 0 another animation */
struct D3ANIMSLOT *ch_StartAnim(CHARACTER *ch, char *name, D3ANIMFLAGS f, int blendLength);
/* the engine releases every slot of the body's model that plays name */
void ch_ReleaseAnim(CHARACTER *ch, const char *name);
/* as d3t_ReleaseObjectTextures: every slot of the body's model */
void ch_ReleaseAnims(CHARACTER *ch);
/* pauses (on 0) or plays the slots of the body's model that play name */
void ch_PlayAnim(CHARACTER *ch, const char *name, int on);
unsigned int ch_AnimWord(const CHARACTER *ch, const struct D3ANIMSLOT *s, int w);
void ch_SetAnimWord(CHARACTER *ch, struct D3ANIMSLOT *s, int w, unsigned int clear, unsigned int set);
int ch_AnimFrame(const CHARACTER *ch, const struct D3ANIMSLOT *s);
float ch_AnimRadius(const CHARACTER *ch, const struct D3ANIMSLOT *s);
void ch_SetAnimSpeed(CHARACTER *ch, struct D3ANIMSLOT *s, float speed);
/* the place its root motion stops at, within the radius */
void ch_SetAnimStop(CHARACTER *ch, struct D3ANIMSLOT *s, float x, float y, float z);
void ch_SetAnimRadius(CHARACTER *ch, struct D3ANIMSLOT *s, float radius);
/* as d3anim_SetFrame: the frame (-1 the last) and its sub-frame and next frame */
void ch_SetAnimFrame(CHARACTER *ch, struct D3ANIMSLOT *s, int frame);
void ch_PutAnimFrame(CHARACTER *ch, struct D3ANIMSLOT *s, int frame, int nextFrame);
/* the animation the body starts when its current one ends, 0 none, and the times it plays */
void ch_SetNext(CHARACTER *ch, struct D3ANIMDATA *next, int loops);
/* the body's turn, a path of its model through 2 keys (d3anim_CreatePath): the record's clock first, the path takes
   it */
struct D3PATH *ch_StartTurn(CHARACTER *ch, D3ANIMFLAGS f, struct D3ANIMKEY *keys);
/* frees the path of the body's model, its turn */
void ch_EndTurn(CHARACTER *ch);
/* the body's turn has run out */
int ch_TurnEnded(CHARACTER *ch);
/* on: the shared bodies whose place the shared code keeps have their models' clocks stepped in their records by the
   objects' step that follows (d3anim_ClockStep); off after it */
void ch_MarkClocks(int on);
/* the first shared body whose place the shared code keeps and whose engine object does not stand at its place and
   angles, with the matrix the engine builds of them and no offset, else 0: the root motion moves the body as the
   engine moved the object, and the engine's functions the shared code calls on the object (d3_YawTo,
   d3_PointToWorld) read its transform (cachecheck.c) */
const CHARACTER *ch_ModelApart(void);
/* the first shared body whose place the shared code keeps with an animation of its clocks, or queued next, whose
   shape in the motion table differs from the engine's cache of it (animclock.h), its difference in *what, else 0: the
   table holds what the simulation's own loads put in the cache (cachecheck.c) */
const CHARACTER *ch_ShapeApart(const char **what);
/* a loaded body's engine slots from its record (CHARACTER.anim): each slot's animation started in its place with its
   clock, the body's animation, its sitting and the one queued after it. A blend's morph and a turn's path, made of
   what the record does not hold, are not made again: the next animation starts at once, a turn ends at its angles
   when its animation ends (ch_ActTurn) */
void ch_PutAnims(CHARACTER *ch);
/* the body's place and angles as the running code reads them: the body's where the shared code keeps them (the town,
   a fight), else its engine object's */
D3VECTOR *ch_Pos(const CHARACTER *ch);
D3VECTOR *ch_Rot(const CHARACTER *ch);
/* the rotation of the body's angles, as ch_Rot reads them: where they are the body's, as the engine builds it */
void ch_BodyMatrix(const CHARACTER *ch, D3MATRIX *m);
/* the scene slot of the body's scene key on this machine (ch_SceneSlot) */
D3SCENE *ch_Scene(const CHARACTER *ch);
void ch_SetScene(CHARACTER *ch, D3SCENE *scene);
#define CH_OBJ(ch) (ch_Puppet(ch)->obj)
/* CHARACTER.flags */
#define CH_DIRTY 0x0001     /* its position changed */
/* an action holds the current animation (ch_ActPlay looping until stopped, ch_ActSitDown, ch_ActPlayOnce):
   ch_CheckAniMorph does not end it when it finishes, ch_ActAnim keeps its texture, no idle animation is started */
#define CH_HOLD_ANIM 0x0002
/* its animation is paused (ch_PauseAnim); ch_Update leaves it alone. Shared: the pause messages of a fight and of
   single player's cutscene and a round's settling write it, no machine's view */
#define CH_PAUSED 0x0004
#define CH_WALKING 0x0008  /* a walk moves it */
#define CH_SITTING 0x0010
/* the shared visibility (ch_SetVisible); this machine's drawing is CHPUPPET.unshown (ch_Show) */
#define CH_HIDDEN 0x0020
#define CH_FLED 0x0400                 /* the fighter has fled: its escape flag is up (cm_PlantEscapeFlag) */
/* the original's idle animation in the body's slot: a save may hold it, nothing sets it */
#define CH_IDLE_ATTACHED 0x2000
#define CH_NOFADE 0x4000        /* fade-in pending (met another character) */
#define CH_FIGHT_BODY 0x8000    /* a fight's body (cmfight.c), which walks on every machine */
/* the bits a presentation action sets: while it runs on a body, the running code's are the puppet's (ch_PresView) */
#define CH_PRES_FLAGS (CH_HOLD_ANIM | CH_WALKING | CH_SITTING | CH_NOFADE)
/* the flags the running code sees and sets: the body's, with the presentation's CH_PRES_FLAGS bits in its view.
   Shared code reads and writes the body's alone */
unsigned short ch_Flags(const CHARACTER *ch);
void ch_SetFlags(CHARACTER *ch, unsigned short f, int on);
#define ch_Flag(ch, f) ((ch_Flags(ch) & (f)) != 0)
#define ch_SetFlag(ch, f, on) ch_SetFlags(ch, f, on)
/* CHPUPPET.flags, the drawing's: their bits are the ones the original kept in CHARACTER.flags */
#define CHP_LOW_POLY_ANIM_FAILED 0x0080 /* the low-poly animation could not be attached */
#define CHP_LOW_POLY 0x0200             /* the low-poly body is shown (chc_SetLowPoly) */
#define CHP_FADING 0x0040 /* the drawing fades (ch_ActFade, ch_ShowFadeIn): the selection's grey waits for its end */
/* the body may play its idle animation: ch_CreateMesh sets it (the original's ch_Update
   cleared it when the attach failed; the port's keeps that in CHPUPPET.idle) */
#define CHP_IDLE_PENDING 0x1000
#define CHP_FLAGS (CHP_LOW_POLY_ANIM_FAILED | CHP_LOW_POLY | CHP_IDLE_PENDING | CHP_FADING)
#define ch_PFlag(ch, f) ((ch_Puppet(ch)->flags & (f)) != 0)
#define ch_SetPFlag(ch, f, on) \
  (ch_Puppet(ch)->flags = (unsigned short)((on) ? ch_Puppet(ch)->flags | (f) : ch_Puppet(ch)->flags & ~(f)))
#define CH_IDLE_NONE 0
#define CH_IDLE_STAND 1 /* stehen/stehen_newnoise */
#define CH_IDLE_SIT 2   /* sitzend/sitz_newnoise */
#define CH_IDLE_NEVER -1 /* the body has no idle animation: not tried again */

typedef struct
    CHTRANSPORT { /* 0x18 bytes, what CHPUPPET.transport points to */
  D3OBJECT *obj;
  D3VECTOR pos; /* 0x04, character position at the last update */
  int unk10;
  /* 0x14, the port's (the original's spare word, written 0): 1 after a placement outside the town, whose place is
     each machine's (an interior's floor is loaded where it is shown); the next one in the town places it anew
     (ch_PlaceTransport) */
  int away;
} CHTRANSPORT;

typedef struct CHFADE { /* 12 bytes, 16 of them in ch_Fades */
  CHARACTER *ch;
  signed char in; /* 1: fade in, 0: fade out */
  int start;      /* 0x08, ch_Time when the fade started */
} CHFADE;

extern int ch_Time;                /* 0x631054 */
extern unsigned int d3_SceneFlags; /* 0x63349c */

int d3t_SceneIndex(D3SCENE *scene);                     /* 0x411be0 */
char d3_DeflateScene(unsigned int flags);               /* 0x43db30 */
char d3_InflateScene(unsigned int flags);               /* 0x43deb0 */
void d3_SetObject078(D3OBJECT *obj, const D3VECTOR *v); /* 0x43b820 */
char d3if_Show(struct D3OBJECT *obj, char show);        /* 0x4471b0 */
char d3if_ShowTree(D3OBJECT *obj, char show);           /* 0x447300 */
void d3_DirToWorld(struct D3OBJECT *obj, const struct D3VECTOR *in,
                   struct D3VECTOR *out);          /* 0x458810 */
float d3_VecAngle(const D3VECTOR *a, D3VECTOR *b); /* 0x4539f0 */
extern const D3VECTOR4 d3_ZAxis;                   /* 0x5ebb74, (0, 0, 1) */
struct D3SM *d3sm_Create(struct D3FLMAP *t, int size, int mask); /* 0x45eeb0 */
void err_Message(char *msg);                                     /* 0x4222b0 */
int d3t_ReleaseObjectTextures(D3OBJECT *obj);                    /* 0x411b70 */
int sv_ReturnZero(void);                                         /* 0x52a040 */
extern int ch_LowPoly; /* 0x631064, 2 - the ch_SetLowPoly mode */
struct D3OBJECT;
struct D3SCENE;
char d3if_MoveObject(
    struct D3OBJECT *obj, struct D3SCENE *from,
    struct D3SCENE *to);        /* 0x447fd0, moves obj to another scene */
void vfs_ToSlashes(char *path); /* 0x42ed10 */
/* D3ANIMFLAGS as built for d3anim_StartAnim here: field-wise, so VC6 keeps the dword at 4 in a register */
typedef union CHANIMFLAGS {
  struct {
    union {
      int all;
      struct {
        unsigned char b0, b1, b2, b3;
      } c; /* b1: 0x10 loop, 0x08 (D3ANIMFLAGS.b[1]) */
      struct {
        unsigned char p0;
        unsigned char p8 : 3, f08 : 1, f10 : 1, p13 : 3;
      } bits; /* byte 1 bit-wise
(ch_AttachAni: f08 = the loop argument, f10 always set) */
    } u;
    unsigned int a : 1, b : 1, r : 30;    /* 0x04 */
    unsigned char a8 : 1, b8 : 1, r8 : 6; /* 0x08, b8 = D3ANIMSLOT.play */
  };
  D3ANIMFLAGS anim; /* the same 12 bytes as d3anim_StartAnim takes them */
} CHANIMFLAGS;
struct D3ANIMDATA *
d3_LoadAnimStream(char *name, char *file,
                  char unk); /* 0x44e4a0, loads an animation, d3_io_t.c */

float d3_YawTo(struct D3OBJECT *obj,
               const struct D3VECTOR *p); /* 0x448ac0, angle towards target */

extern char ch_ShadowEnabled; /* 0x5f122c */
extern char ch_StepSample
    [0x60]; /* 0x5f1230, the step sound sample name ("normal_s"; chc.c SetCharacterStepSample, lc.c reset it) */
extern int
    ch_CurrentGroup; /* 0x5f1294, the group of the building the player is in (sv.c / f3init.c
                        write it from the building record); -1 = none, ch_Reset sets both */
extern int
    ch_CurrentScriptGroup; /* 0x5f1298, the script group that goes with it; -1 = none */
extern int
    ch_MorphTimeout; /* 0x5f129c (-1), the D3ANIMSLOT.timeout of morphs in scene != 0 */
extern int ch_MotionTimeout; /* 0x5f12a0 (2), the same for motions */

struct D3SM *ch_GetHMap(CHARACTER *ch);                       /* 0x402140 */
struct D3SM *ch_GetSceneHMap(D3SCENE *scene);                 /* 0x402220 */
void ch_UpdateFades(void);                                    /* 0x4022e0 */
void ch_SetVisible(CHARACTER *ch, int show);                  /* 0x402480 */
void ch_Show(CHARACTER *ch, int show);
void ch_InflateModel(CHARACTER *ch);                          /* 0x402540 */
void ch_SetPos(CHARACTER *ch, D3VECTOR *pos, int relight);    /* 0x4025c0 */
void ch_PlaceAtObject(CHARACTER *ch, D3OBJECT *obj);          /* 0x402640 */
int ch_Count(int scene, int all);                             /* 0x4026c0 */
int ch_CountAt(int scene, int all, D3VECTOR *pos, float eps); /* 0x402720 */
int ch_CountVisibleInTown(void);
void ch_SyncObjectOffsets(void);                              /* 0x4027b0 */
void ch_UpdatePositions(void);                                /* 0x402800 */
int ch_Delete(CHARACTER *ch);                                 /* 0x4028a0 */
/* ch is a listed body's record: what the script commands asked of the heap (mem_IsValid) when the bodies were heap
   blocks */
int ch_IsBody(const CHARACTER *ch);
CHARACTER *ch_Alloc(void);                                    /* 0x4029c0 */
CHARACTER *ch_AllocAt(int id);                                /* 0x402a30 */
CHARACTER *ch_FindByName(char *name);                         /* 0x402a70 */
CHARACTER *ch_FindByObject(D3OBJECT *obj);                    /* 0x402ac0 */
void ch_SetLowPoly(unsigned char mode);                       /* 0x402af0 */
void ch_UpdateLowPoly(CHARACTER *ch); /* 0x402ba0, ch_Updatelowpoly */
int ch_CreateMesh(CHARACTER *ch, char *name, D3VECTOR *pos); /* 0x403070 */
CHARACTER *ch_Create(char *name, D3VECTOR *pos);             /* 0x403390 */
int ch_MoveToScene(CHARACTER *ch,
                   D3SCENE *scene); /* 0x4033c0, ch_MoveCharacter2Universe */
CHTRANSPORT *ch_AttachTransport(CHARACTER *ch, D3OBJECT *obj); /* 0x4034e0 */
void ch_DetachTransport(CHARACTER *ch);                        /* 0x4035f0 */
void ch_PlaceTransport(struct CHARACTER *ch, char now);        /* 0x403620 */
struct D3ANIMSLOT *ch_AttachMotion(CHARACTER *ch, int motion); /* 0x403950 */
int ch_AnimDone(CHARACTER *ch);                                /* 0x403ab0 */
struct D3ANIMDATA *ch_SetNextAnim(CHARACTER *ch, char *name,
                                  char loops);          /* 0x403b00 */
void ch_StopAnim(CHARACTER *ch);                        /* 0x403c10 */
void ch_ReleaseMorph(CHARACTER *ch);                    /* 0x403d60 */
void ch_CheckAniMorph(CHARACTER *ch);                   /* 0x403dc0 */
void ch_PreloadAnims(struct CHARACTER *ch, int n, ...); /* 0x404200 */
int ch_PlaceOnGround(CHARACTER *ch,
                     int force);       /* 0x404a80, puts the character on the
                                          ground (force: also when the ground
                                          type is 0 or 0xd); returns the ground
                                          type (0: none) */
void ch_SaveGround(struct D3SM *hmap); /* 0x404e60 */
void ch_SaveTownGround(void);           /* the port's: the town's built ground into ch_arGround0 (ch.c) */
void ch_TakeTownGround(void);           /* the port's: the same of a loaded map (ls.c ls_PutTownGround) */

/* ---- 0x404360..0x405810 (worker ch2): action queue, camera presets, ground map ---- */
struct D3OBJECT;
struct SBSAMPLE;
#include "d3_anim.h"
#include "d3_sm.h"

typedef struct CHACTION CHACTION;
typedef void (*CHACTFUNC)(CHACTION *a);
typedef void (*CHACTCB)(
    CHACTION *a); /* a frame callback (ch_ActionCallbacks) */

/* CHACTION.walk.flags */
#define CH_WALK_TARGET                                                         \
  0x08 /* u.walk.target / u.walk.tname: follow that character */
#define CH_WALK_DEST                                                           \
  0x10 /* walk to u.walk.dest, then place the character there */
#define CH_WALK_RESTART 0x20 /* restart the walk animation on the next update */
#define CH_WALK_STOPANIM 0x40 /* release the walk animation before moving on */
#define CH_WALK_ARRIVED                                                        \
  0x80 /* the dest was reached: the action removes itself */

/* the cells of a walk along cells (0x3a, chwalk.c ch_ActWalkCells), which its messages fill (cm.c cm_ExWalkPath) */
#define CH_WALK_CELLS 0x100
/* CHACTION.callback: the frame callbacks (ch_AddActionCB), ch_ActionCallbacks */
enum {
  CH_CB_NONE,
  CH_CB_ANI_SOUND,
  CH_CB_ANI_SCRIPT,
  CH_CB_ANI_SCRIPT_INT,
  CH_CB_FALL_DOWN,
  CH_CB_HIT,
  CH_CB_LAY_BOMB,
  CH_CB_THROW_BOMB,
  CH_CB_CHEER,
  CH_CB_PICK_UP,
  CH_CB_SINK_DOWN,
  CH_CB_DUEL_SHOT,
  CH_CB_COUNT
};
extern const CHACTCB ch_ActionCallbacks[CH_CB_COUNT];


typedef struct CHACTDEF { /* 0x4c bytes, 64 of them in ch_ActDefinitionsTbl */
  CHACTFUNC func;
  signed char
      flags; /* 0x04, written 1 for every declared action; no reader in the drafted code
                (a guessed name, the original's role is unknown) */
  char name[0x43]; /* 0x05 */
  int nargs;       /* 0x48 */
} CHACTDEF;

/* CHARACTER fields that the declaration above does not name yet */
#define CH_FRAME(ch) (ch_Walk(ch)->lastActionFrame) /* last frame the action callback ran for */
/* clang-format off */
#define CH_ACTIONS(ch)  ch_Head(ch)                                 /* 0x128, queue head */
/* clang-format on */

#define CH_QUEUE 2000
/* the port's (docs/simulation.md, interiors): the queues of a character, CHACTION.list */
#define CH_LIST_SHARED 0 /* CHARACTER.actions */
#define CH_LIST_PRES 1   /* CHPUPPET.pres */
#define CH_LIST_PARKED 2 /* CHPUPPET.parked */
#define CH_PRES_QUEUE 2000
extern CHACTION ch_PresQueue[CH_PRES_QUEUE]; /* the presentation's actions and the local characters' */
/* the port's: a walk's path cells (walk.pathLen of them, CH_PATH_CELLS at most), a record of world.h's pool
   ch_WalkPaths for an action of ch_Queue, of ch_LocalWalkPaths for the presentation's, which the walk names
   (walk.path): searched at the walk's start alone; the walk steps along them and the other walkers' searches go round
   them. 0 none */
#define CH_PATH_CELLS 0x600
#define CH_WALK_PATHS 256
#define CH_LOCAL_WALK_PATHS 64
#ifndef WORLD_OPAQUE
_Static_assert(sizeof(((CHWALKPATH *)0)->cells) == CH_PATH_CELLS * sizeof(CHPATHPT), "CHWALKPATH.cells");
_Static_assert(sizeof(ch_WalkPaths) / sizeof(ch_WalkPaths[0]) == CH_WALK_PATHS, "ch_WalkPaths");
_Static_assert(sizeof(ch_LocalWalkPaths) / sizeof(ch_LocalWalkPaths[0]) == CH_LOCAL_WALK_PATHS, "ch_LocalWalkPaths");
#endif
CHPATHPT *ch_PathCells(const CHACTION *a);
#define CH_WALK_PATH(a) ch_PathCells(a)
/* a free path of the action's pool for its walk, its cells zero, in place of the one it held; 0 when the pool is full
   (traced), which the walk takes as a failed search */
CHPATHPT *ch_TakeWalkPath(CHACTION *a);
int ch_ActionSlot(const CHACTION *a);
/* the action's character, and its neighbours in the character's queue */
CHARACTER *ch_ActBody(const CHACTION *a);
CHACTION *ch_ActPrev(const CHACTION *a);
CHACTION *ch_ActNext(const CHACTION *a);
void ch_SetActBody(CHACTION *a, const CHARACTER *ch);
void ch_SetActPrev(CHACTION *a, const CHACTION *prev);
void ch_SetActNext(CHACTION *a, const CHACTION *next);
/* a body's reference is world.h's CHARACTER_REF (ch_BodyRef, ch_BodyOf): a delete retires it (ch_BodyRetire). A new
   game (ch_Reset) and a load (ch_DeleteAll) put the free slots' generations back to 0 */
void ch_ResetGenerations(void);
/* the first action of the body's shared queue, and the setting of it */
CHACTION *ch_Head(const CHARACTER *ch);
void ch_SetHead(CHARACTER *ch, const CHACTION *a);
/* the port's: the scene object an action names (the turn to an object 0x35, a fight's pick-up), by its slot: each
   machine's pointer, beside the action */
extern struct D3OBJECT *ch_ActionObjects[CH_QUEUE + CH_PRES_QUEUE];
#define CH_ACTION_OBJECT(a) (ch_ActionObjects[ch_ActionSlot(a)])
/* the port's: a walk's animation frame of its last step sound, by its slot: the sound plays only where the body is
   shown */
extern unsigned char ch_StepFrames[CH_QUEUE + CH_PRES_QUEUE];
#define CH_STEP_FRAME(a) (ch_StepFrames[ch_ActionSlot(a)])
/* the port's: whether this machine's display dropped the action's sound callback when it left the action's scene
   (ch_ClearSceneCallbacks), by its slot, beside the action */
extern unsigned char ch_SoundsMuted[CH_QUEUE + CH_PRES_QUEUE];
#define CH_SOUND_MUTED(a) (ch_SoundsMuted[ch_ActionSlot(a)])
/* queues the turn of ch to the object obj (0x35) */
CHACTION *ch_TurnToObject(CHARACTER *ch, struct D3OBJECT *obj);
/* frees the action's walk path */
void ch_DropWalkPath(CHACTION *a);
/* the scene slot is a building's or a room's (init_SceneKey), whose walks take no shared time */
int ch_IsInterior(int slot);
/* a move's (0x33), a gate's (0x34) and a walk-to-dummy's (0x39) scene is a key every machine gives alike
   (init_SceneKey), not the slot, which each machine's order of loaded scenes gives; the queuing (ch_UseGate for the
   gate) keys the slot it is given */
int ch_SceneKey(int slot);
int ch_SceneSlot(int key);
void ch_KeyQueuedScene(struct CHACTION *a);
/* the running code is this machine's display: a script that is not shared, or ch_PresBegin's */
int ch_Display(void);
void ch_PresBegin(void);
void ch_PresEnd(void);
/* the character has actions the running code waits for: the shared ones, and in the display its presentation's */
int ch_Busy(const CHARACTER *ch);
/* the head of the queue the running code acts on: the presentation's for the display's, else the shared one */
CHACTION *ch_ViewHead(CHARACTER *ch);
/* the running code is a presentation's on the body: one runs on it, and the code is the display's or a presentation
   step's (ch_PresRunning). It then reads and writes the puppet's copies of the walk state and CH_PRES_FLAGS */
int ch_PresView(const CHARACTER *ch);
/* the walk state the running code works on: the puppet's copy in the presentation's view, else the body's */
CHWALKSTATE *ch_Walk(CHARACTER *ch);
/* the name of the object in the body's right hand without what its presentation changed, "" none */
const char *ch_SharedRightHand(const CHARACTER *ch);
/* the queue a new action of ch goes to (CH_LIST_*), and a cleared entry appended to it from its pool */
int ch_ActionList(const CHARACTER *ch);
CHACTION *ch_NewActionIn(CHARACTER *ch, int list);
/* a walk (type, args) of the shared code in a building, parked instead (0 where it cannot be shown) */
int ch_ParksWalkOf(const CHARACTER *ch, unsigned int type, const int *args);
CHACTION *ch_ParkWalk(CHARACTER *ch, unsigned int type, const int *args);
/* a shared action of a shared body in a building: its walk or fade takes no time */
int ch_SharedInBuilding(const CHACTION *a);
void ch_ActShow(const CHACTION *a, int show);
/* this machine shows the body's building and room */
int ch_ShownHere(const CHARACTER *ch);
void ch_ShowFadeIn(CHARACTER *ch);
/* a shared move takes the body from the scene from to the scene to (ch_ActMove2Universe) */
void ch_LeaveScene(CHARACTER *ch, int from, int to);
/* the bodies created until ch_LocalEnd are this machine's own (a cutscene's copies): CH_LOCAL, a slot after
   the shared ones (ch_Alloc) */
void ch_LocalBegin(void);
void ch_LocalEnd(void);
/* a body made shared becomes this machine's own, as if made between ch_LocalBegin and ch_LocalEnd: its record moves
   to a local slot, *ref with it */
void ch_MakeLocal(CHARACTER **ref);
/* the shared code sends the body to the object name ("" a dummy drawn) of the building's or room's scene slot (message
   0x2f): its spot on every machine, and where the scene is loaded and the body in it the walk there as presentation */
void ch_SendToSpot(CHARACTER *ch, int scene, const char *name);
/* the object of the body's spot in the selected scene, which must be the body's, 0 none */
struct D3OBJECT *ch_SpotObject(CHARACTER *ch);

extern CHACTDEF ch_ActDefinitionsTbl[64]; /* 0x1469700 */
extern int ch_arGround0[];        /* 0x146aa00, ground types of d3_Scenes_afa5[0] */
extern int ch_arGround1[];  /* 0x14aaa20, ground types of the default scene */
extern int ch_DirtyX0;    /* 0x5f12a8, changed ground rectangle */
extern int ch_DirtyZ0;    /* 0x5f12ac */
extern int ch_DirtyX1;    /* 0x63107c */
extern int ch_DirtyZ1;    /* 0x631080 */
extern int d3t_CamMoving; /* 0x6310e4 */
extern struct D3PATH
    *d3t_CamMove; /* 0x6310e8, the running camera animation (d3_tools.c) */

char d3sm_GetVertex(struct D3SM *h, int x, int z,
                    struct D3VECTOR *out); /* 0x45f100 */
char map_Pick(struct D3FLMAP *map, struct D3VECTOR *pos, char lod, int *x,
              int *y, float *h); /* 0x4463b0 */
/* the port's: the walks put a body on the ground by the finest terrain mesh (map_Pick's lod 0). The original took
   the mesh at the tile's current level of detail (lod 1), which follows this machine's camera, so a shared body stood
   at another height on each machine; far from the camera its feet may now sit slightly off the coarser drawn ground */
#define CH_GROUND_LOD 0
int d3t_PlaceObjectV(struct D3OBJECT *camera, struct D3VECTOR *pos,
                     struct D3VECTOR *dir, int unk, char flags); /* 0x411860 */

void ch_LoadLowAnims(CHARACTER *ch, int n, ...); /* 0x404360 */
struct D3ANIMSLOT *ch_AttachAni(CHARACTER *ch, char *name,
                                unsigned char loop); /* 0x4044a0 */
int ch_ActAnim(CHACTION *a);                         /* 0x404640 */
CHACTION *ch_GetFreeQueueEntry(void);                /* 0x404760 */
int ch_RemoveAction(CHACTION *a);                    /* 0x4047a0 */
int ch_ClearActions(CHARACTER *ch);                  /* 0x404810 */
void ch_CheckQueue(CHARACTER *ch, CHACTION *a);      /* 0x404860 */
CHACTION *ch_InsertAction(CHARACTER *ch, CHACTION *before, unsigned int type,
                          ...);              /* 0x4048b0 */
int ch_UpdateAction(CHARACTER *ch);          /* 0x404b90 */
void ch_PauseAnim(CHARACTER *ch, int pause); /* 0x404c20 */
void ch_GetCamera(CHARACTER *ch, int view, D3VECTOR4 *pos,
                  D3VECTOR *rot);                      /* 0x404c80 */
void ch_SetCamera(CHARACTER *ch, int view);            /* 0x404d80 */
void ch_MoveCamera(CHARACTER *ch, int view, int time); /* 0x404dd0 */
int ch_Random(unsigned short n);                       /* 0x404e40 */
void ch_RestoreGround(struct D3SM *hmap);              /* 0x404ed0 */
int ch_SetGroundDiamond(int x, int z, unsigned char scene, int type,
                        int r);                              /* 0x404fc0 */
int ch_RandomNear(CHARACTER *ch, D3VECTOR *out);             /* 0x405160 (the port's: by the character) */
extern unsigned int ch_TickKey; /* the port's: the tick's key of the characters' shared draws (sv_SimTick) */
extern int ch_TickStep; /* the port's: nonzero while ch_Update runs as the tick's step (sv_SimTick) */
unsigned int ch_Mix(unsigned int h); /* the port's: a 32-bit integer hash */
unsigned int ch_Birth(const CHARACTER *ch); /* the port's: CHPUPPET.birth */
/* the port's: the characters in the order of the last step (ch_Update's): their count, and the k-th, 0 when it was
   deleted since or its slot holds another */
int ch_OrderCount(void);
CHARACTER *ch_OrderAt(int k);
/* the port's: the cache name of ch's morph animation into name (16 bytes or more) */
void ch_MorphName(const CHARACTER *ch, char *name);
/* the port's DRAWLOG= (netrec.h): the first n of the town's shown walkers in the step's order into buf, their first
   n carts and the first n animals, those the last drawing put on the screen first, each
   " <kind>:<name>#<birth> <tick x y z> <drawn x y z>" (kind w a walker, c its cart, a an animal; the tick's place,
   offsets included, and the place the last drawing drew, d3_DrawnPoint) and " s <x y z>" while a shadow of it is
   shown (d3_DrawnShadow); the length written */
int ch_DrawLog(char *buf, int size, int n);
/* the port's ANIMTEST= (netrec.h), each frame */
void ch_AnimTest(void);
/* the port's ENGINETEST= (netrec.h), each frame */
void ch_EngineTest(void);
int ch_FindNear(CHARACTER *ch, CHARACTER **out, float dist); /* 0x405260 */
int ch_Update(void);                                         /* 0x405310 */
int ch_StopActions(CHARACTER *ch);                           /* 0x405610 */
int ch_DeclareAction(int id, CHACTFUNC func, char unk, char *name,
                     int nargs);                    /* 0x405670 */
void ch_ActPlay(CHACTION *a);                       /* 0x4056e0 */
int ch_QueueAnim(CHARACTER *ch, char *name, int n); /* 0x4057a0 */

extern int ch_StepSounds;  /* 0x631060 */
extern int ch_Enabled;     /* 0x5f12a4 */
extern D3SCENE *ch_Saved0; /* 0x631084, scene whose ground ch_arGround0 holds; the port's: the town once saved */
extern D3SCENE *ch_Saved1; /* 0x631088, the same for ch_arGround1 */
extern int ch_LastUpdate;  /* 0x5f1224 */

char ch_FindFreeCell(struct D3SM *h, struct D3VECTOR *from, struct D3VECTOR *to,
                     int x, int z, int *px, int *pz, int max,
                     int flags); /* 0x4072a0, see ch4 block */

/* ---- 0x405810..0x406e40 (worker ch3): sit / stand / gate / take / drop actions ---- */

CHACTION *ch_QueueAnimSpeed(CHARACTER *ch, char *name, int n,
                            float speed);        /* 0x405810 */
void ch_ActSitDown(CHACTION *a);                 /* 0x405870 */
CHACTION *ch_SitDown(CHARACTER *ch, char *name); /* 0x405970 */
void ch_ReleaseSit(CHARACTER *ch);               /* 0x4059c0 */
void ch_ActStandUp(CHACTION *a);                 /* 0x405a20 */
int ch_StandUp(CHARACTER *ch, char *name);       /* 0x405ad0 */
void ch_ActUsingGate(CHACTION *a);               /* 0x405b30 */
CHACTION *ch_UseGate(CHARACTER *ch, char *name, char *gate, int room,
                     int unk174, int unk178); /* 0x405cb0 */
void ch_ActTakingObject(CHACTION *a);         /* 0x405d40 */
int ch_TakeObject(CHARACTER *ch, char *name, D3OBJECT *obj,
                  int frame); /* 0x405e70 */
int ch_TakeObject1(CHARACTER *ch, char *name, D3OBJECT *obj,
                   int frame);          /* 0x405f10 */
void ch_ActDroppingObject(CHACTION *a); /* 0x405fb0 */
int ch_DropObject(CHARACTER *ch, char *name, char *obj,
                  int frame); /* 0x4060d0 */
int ch_DropObject1(CHARACTER *ch, char *name, char *obj,
                   int frame);    /* 0x406170 */
void ch_ActTurnTo(CHACTION *a);   /* 0x406210 */
void ch_ActPlayOnce(CHACTION *a); /* 0x4062d0 */

typedef struct CHOBJLIST { /* filled by ch_FindDummyCB */
  D3OBJECT *objs[32];
  int n; /* 0x80 */
} CHOBJLIST;
char ch_FindDummyCB(D3OBJECT *obj, CHOBJLIST *list); /* 0x406340 */
D3OBJECT *ch_FindDummy(void);                        /* 0x406790 */
D3OBJECT *ch_FindDummyFor(CHARACTER *ch); /* the port's: ch_FindDummy by a draw alike on every machine */
void ch_ActMove2Universe(CHACTION *a);               /* 0x4067f0 */
int ch_FollowGround(CHACTION *a);                    /* 0x406a70 */

int ch_ThinPath(CHARACTER *ch, struct PATHOUT *path, CHPATHPT *out,
                struct D3SM *map); /* 0x406bc0 */
void ch_SetHandObject(CHARACTER *ch, int hand,
                      char *name); /* 0x406c60, 1 left, 2 right, 3 head */

char d3if_SelectTextureSet(struct D3OBJECT *obj, struct D3SURF *surf,
                           unsigned char set, char reload); /* 0x446f30 */
char d3_AttachToBone(D3OBJECT *obj, char *name);            /* 0x43d6c0 */

/* ---- 0x406e40..0x408690 (worker ch4): turning, path search helpers ---- */
typedef struct
    CHMAPNODE { /* 0x14 bytes, "ch_map": the path map's origin and cell size */
  D3VECTOR4 origin; /* 0x00 */
  float cellSize;   /* 0x10, cell size x */
} CHMAPNODE;

void ch_ActAnimOnce(CHACTION *a);                   /* 0x406e40 */
int ch_FindNear300(CHARACTER *ch, CHARACTER **out); /* 0x407200 */
/* ch_FindFreeCell 0x4072a0 is declared above (ch2 block) */
void *ch_MapAlloc(float cellSize);                        /* 0x407690 */
void ch_MapFree(void *p);                                 /* 0x4076b0 */
void ch_CopyVec(D3VECTOR *dst, D3VECTOR *src);            /* 0x4076c0 */
int ch_PosToCell(D3SM *h, D3VECTOR *pos, int *x, int *z); /* 0x4076e0 */
int ch_CellToCell(D3SM *h, int x, int z, D3SM *to, int *px,
                  int *pz); /* 0x407740 */
typedef struct CHWAYPT {    /* 12 bytes; a list ends with flags == 0 */
  int x, z;                 /* cell in ch_PathMap */
  int flags; /* 1 character, 2 path cell, 8 transport, 4 inserted corner */
} CHWAYPT;
extern D3SM *ch_PathMap;                                   /* 0x63108c */
int ch_GetWaypoints(D3SM *h, CHARACTER *ch, CHWAYPT *out); /* 0x407790 */
extern struct PATHOUT ch_Path;                             /* 0x14696e0 */
extern unsigned char ch_achPathnameBuf[];                         /* 0x14686e0 */
/* 0x406bc0 is ch3's ch_ThinPath; ch4 calls it with a PATHOUT / byte buffer / D3SM */
int ch_PathToTarget(CHACTION *a); /* 0x408490 */
extern D3VECTOR ch_PathOffset; /* 0x631068, added to the last path cell */
int ch_GetNewPath(CHARACTER *ch, int n, CHARACTER **others); /* 0x4079b0 */
typedef struct
    CHKEYFLAGS { /* D3ANIMFLAGS as built for d3anim_CreatePath by ch_ActTurn */
  union {
    int all;
    struct {
      unsigned char b0, b1, b2, b3;
    } c;
    struct {
      unsigned char p0;
      unsigned char p8 : 2, f04 : 1, f08 : 1, f10 : 1, p13 : 3;
    } bits;
  } u;
  int mid; /* 0x04 */
  union {
    int all;
    struct {
      unsigned char a8 : 1, b8 : 1, r8 : 6;
    } c;
  } w; /* 0x08 */
} CHKEYFLAGS;
#define CH_LASTFRAME(ch)                                                       \
  (CH_SLOT(ch)->data->frames[CH_SLOT(ch)->data->nframes - 1])
void ch_ActTurn(CHACTION *a); /* 0x406e60 */

/* ---- 0x408690..0x40a900 (worker ch5): walking along a path ---- */

extern char
    ch_MarkWalkErrors; /* 0x631058, marks a failed walk animation on the character (a debug switch, always 0) */
extern struct SBBANK *ch_SndLib; /* 0x63105c, sound library for step sounds */
struct SBSAMPLE *sb_GetSample(struct SBBANK *bank, char *name); /* 0x426030 */
int d3snd_PlayAt(struct SBSAMPLE *snd, struct D3OBJECT *obj, int volume,
                 float range); /* 0x417e30 */

int ch_InitWalk(CHACTION *a, D3SM *h);      /* 0x408690 */
void ch_WalkSound(CHACTION *a, int ground); /* 0x408ab0 */
int ch_StartWalkAnim(CHACTION *a, D3SM *h); /* 0x408cb0 */
int ch_NextWaypoint(CHACTION *a, D3SM *h);  /* 0x408e60 */
void ch_WalkRotate(CHACTION *a);            /* 0x4093d0 */
extern float cm_SpeedFactor;                /* 0x5f1290, 1.0 */
extern float ch_SceneSpeedFactor;           /* the port's: a running cutscene's walk speed factor, 0 for none */
float ch_WalkSpeedFactor(const CHARACTER *ch); /* the port's: cm_SpeedFactor, or the cutscene's off the town */
/* the original's cm_SpeedFactor while a cutscene runs: its characters walk slowly (ch_SceneSpeedFactor) */
#define CM_SCENE_SPEED_FACTOR 0.6f
/* the port's: the character is in the town's scene, whose walks every machine steps alike (docs/simulation.md, the
   fixed sim tick); the other scenes are each machine's display */
int ch_InTown(const CHARACTER *ch);
/* the port's: hides the body for what this machine shows (the people of the building it shows), but not in the town,
   where a body's visibility is shared: the town's walks step around the shown bodies and start a shown idle one's step
   aside (ch_Update) on every machine alike */
void ch_HideForView(CHARACTER *ch);
void ch_ActWalk(CHACTION *a);               /* 0x4097d0, action 0x2d */
void ch_ActWalkCells(CHACTION *a);          /* 0x409bd0, action 0x3a */

/* ---- 0x40a900..0x40b8a0 (worker ch6): walk-to helpers, fade/wait actions, open/close, action queue ---- */
/* the TU ends at 0x40b580 (script builtins follow, src/game/evtc.c) */
/* clang-format off */
/* clang-format on */

CHACTION *ch_WalkToObject(CHARACTER *ch, D3OBJECT *obj);       /* 0x40a900 */
void ch_ActWalk2RndDummy(CHACTION *a);                         /* 0x40a9c0 */
void ch_WalkToObjectTurn(CHARACTER *ch, D3OBJECT *obj);        /* 0x40aaf0 */
void ch_ActSetVisible(CHACTION *a);                            /* 0x40abd0 */
void ch_ActFade(CHACTION *a);                                  /* 0x40ac00 */
void ch_ActWait(CHACTION *a);                                  /* 0x40af50 */
void ch_Reset(void);                                           /* 0x40af90 */
int ch_Open(void);                                             /* 0x40afb0 */
void ch_Close(void);                                           /* 0x40b1a0 */
void ch_DeleteAll(void);                                       /* 0x40b240 */
CHACTION *ch_NewAction(CHARACTER *ch);                         /* 0x40b270 */
CHACTION *ch_AddAction(CHARACTER *ch, unsigned int type, ...); /* 0x40b2f0 */
struct CHACTION *ch_AddActionCB(struct CHARACTER *ch, int callback,
                                unsigned char frame, unsigned int type,
                                ...);          /* 0x40b400 */
void ch_ClearSceneCallbacks(D3SCENE *scene);   /* 0x40b4d0 */
void ch_SetSitAnim(CHARACTER *ch, char *name); /* 0x40b530 */
/* the ch2 block declares these two under their addresses */

#endif
