/* ch.c -- Characters: animation slots and morphs, the action queue and its callbacks, path search and walking. */
#include "sdl3_string.h"
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "d3.h"
#include "d3_anim.h"
#include "d3_sm.h"
#include "path.h"
#include "ch.h"
#include "menu.h" /* d3_WorldVec */
#include "data_views.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_interface.h"
#include "d3_io_t.h"
#include "d3_light.h"
#include "d3_snd.h"
#include "d3_tools.h"
#include "d3_vec.h"
#include "err.h"
#include "f3gm.h"
#include "mem.h"
#include "sblib.h"
#include "tr.h"
#include "d3_pose.h"
#include "vfs.h"
#include "chc.h"
#include "anm.h" /* anm_Index */
#include "f3init.h" /* init_SceneKey */
#include "tb.h"         /* tb_GameTicks */
#include "netrec.h" /* ANIMTEST */
#include "netsum.h" /* the presentation's trace */
#include "crash.h"   /* crash_FindWord */
#include "cachecheck.h"
#include "animclock.h"

int ch_LastUpdate = -1; /* 0x5f1224 */
char ch_ShadowEnabled = 1; /* 0x5f122c */
/* 0x5f1230, the step sound sample name (a buffer: chc.c SetCharacterStepSample and lc.c strcpy into it) */
char ch_StepSample[0x60] = "normal_s";
float cm_SpeedFactor = 1.0f; /* 0x5f1290, 1.0 */
/* the port's: the original's cutscene set cm_SpeedFactor to 0.6 on the machines that show it, which slowed every
   walk there, the town's too; the town's walks are every machine's (docs/simulation.md, the fixed sim tick), so the
   cutscene's factor slows only the bodies outside the town (its scene's), 0 while no cutscene runs */
float ch_SceneSpeedFactor = 0.0f;

int ch_InTown(const CHARACTER *ch) { return ch->sceneKey == 0; }

D3SCENE *ch_Scene(const CHARACTER *ch) { return &d3_Scenes_afa5[ch_SceneSlot(ch->sceneKey)]; }

void ch_SetScene(CHARACTER *ch, D3SCENE *scene) {
  ch->sceneKey = ch_SceneKey(d3t_SceneIndex(scene));
  ch_AdoptPlace(ch);
}

void ch_HideForView(CHARACTER *ch) {
  if (!ch_InTown(ch))
    ch_Show(ch, 0);
}

float ch_WalkSpeedFactor(const CHARACTER *ch) {
  /* a fight's body (cmfight.c, flag 0x8000) walks on every machine, where the original's walked in its cutscene */
  if ch_Flag(ch, CH_FIGHT_BODY)
    return CM_SCENE_SPEED_FACTOR;
  if (ch_SceneSpeedFactor != 0.0f && !ch_InTown(ch))
    return ch_SceneSpeedFactor;
  return cm_SpeedFactor;
}
int ch_CurrentGroup =
    -1; /* 0x5f1294, the group of the building the player is in; -1 = none */
int ch_CurrentScriptGroup =
    -1; /* 0x5f1298, the script group that goes with it; -1 = none */
int ch_MorphTimeout =
    -1; /* 0x5f129c (-1), the D3ANIMSLOT.timeout of morphs in scene != 0 */
int ch_MotionTimeout = 2; /* 0x5f12a0 (2), the same for motions */
int ch_Enabled = 1;       /* 0x5f12a4 */
int ch_DirtyX0 = 256;     /* 0x5f12a8, changed ground rectangle */
int ch_DirtyZ0 = 256;     /* 0x5f12ac */

extern unsigned char ch_achPathnameBuf[1024];
/* cmfight.c / cmscene.c: a fight's own ground (ch_RestoreGround), its bodies' action callbacks and the frame
   callbacks of ch_ActionCallbacks */
int *cm_FightGround(const struct D3SM *hmap);
void cm_FightActionCB(struct CHACTION *a);
void cm_FallDownAction(struct CHACTION *a);
void cm_HitAction(struct CHACTION *a);
void cm_LayBombAction(struct CHACTION *a);
void cm_ThrowBombAction(struct CHACTION *a);
void cm_CheerAction(struct CHACTION *a);
void cm_PickUpAction(struct CHACTION *a);
void cm_SinkDownAction(struct CHACTION *a);
void cm_DuelShotAction(struct CHACTION *a);
extern int ch_arGround0[65536];
extern int ch_arGround1[65536];
extern CHFADE ch_Fades[16];
int ch_Time = 0;        /* 0x631054 */
char ch_MarkWalkErrors =
    0; /* 0x631058, when set, a failed walk animation marks the character's
          flags bit 8; a debug switch (no writer in the image, always 0) */
struct SBBANK *ch_SndLib = 0; /* 0x63105c, sound library for step sounds */
int ch_StepSounds = 0;        /* 0x631060 */
int ch_LowPoly = 0;           /* 0x631064 */
D3VECTOR ch_PathOffset = {0}; /* 0x631068, added to the last path cell */
int sv_PanelCartChar = 0;      /* 0x631078 */
int ch_DirtyX1 = 0;            /* 0x63107c */
int ch_DirtyZ1 = 0;            /* 0x631080 */
struct D3SCENE *ch_Saved0 = 0; /* 0x631084 */
D3SCENE *ch_Saved1 = 0;        /* 0x631088, the same for ch_arGround1 */
D3SM *ch_PathMap = 0;          /* 0x63108c */
/* 0x631090: the pooled "" (VC6's all-zero `??_C@_00A@?$AA@` COMDAT in .bss). ch.obj is the first object of the
   link that uses "", so LINK keeps ch's copy, after ch's .bss; every other unit's "" resolves to it. */
unsigned char
    ch_achPathnameBuf[1024]; /* 0x14686e0, the cells path_Find writes for ch_Path */
/* the port's: the bodies' drawings by their slot (the records are world.h's ch_Bodies and ch_LocalBodies, in place of
   the original's heap blocks and its list of them, 0x1468ae0: a slot's record is a body while its id names the slot,
   ch_Listed. A deleted one keeps what it held, as a freed block did, until its slot is taken again) */
static CHPUPPET ch_Puppets[CH_MAX];

CHPUPPET *ch_Puppet(const CHARACTER *ch) { return &ch_Puppets[ch_BodySlot(ch)]; }
PATHOUT
ch_Path; /* 0x14696e0, the result of a path search (xy = ch_achPathnameBuf, max 0x200); nothing of the
                  original reads 0x14696ec..0x1469700 */
CHACTDEF ch_ActDefinitionsTbl
    [64]; /* 0x1469700, the action types (ch_DeclareAction); the name of type m is also the
                   motion name ch_AttachMotion loads; ch_Open clears all 0x1300 bytes */
int ch_arGround0[65536]; /* 0x146aa00, ground types of d3_Scenes_afa5[0] */
int ch_arGround1[65536]; /* 0x14aaa20, ground types of the default scene */
CHFADE ch_Fades[16];   /* 0x14eaa20 */

/* 0x402140, creates the height map of the character's scene on first use (the same as ch_GetSceneHMap) */
struct D3SM *ch_GetHMap(CHARACTER *ch) { return ch_GetSceneHMap(ch_Scene(ch)); }
/* 0x402220, the same for a scene. The port's: built from the scene's own objects and terrain, which it selects for
   the build; the original selected it only to inflate it, and else built the map out of the selected scene's, the one
   this machine shows */

struct D3SM *ch_GetSceneHMap(D3SCENE *scene) {
  int cur = d3_CurrentScene;
  unsigned int flags = 0;
  unsigned int df;
  struct D3SM *h;

  if (!(h = scene->hmap)) {
    df = d3_SceneFlags;
    if (scene != d3_DefaultScene) {
      df = scene->sceneFlags;
      d3if_SelectScene(d3t_SceneIndex(scene), 1);
    }
    if (!scene->dirty && df) {
      flags = df & ~2;
      d3_InflateScene(flags);
    }
    h = scene->hmap = d3sm_Create(scene->map, scene->mapSize, 2);
    if (scene != &d3_Scenes_afa5[0] && h)
      ch_SaveGround(h);
    if (flags)
      d3_DeflateScene(flags);
    if (cur != d3_CurrentScene)
      d3if_SelectScene(cur, 1);
  }
  return h;
}
/* 0x4022e0, fades characters in or out over 50 time units */

void ch_UpdateFades(void) {
  int i;
  CHARACTER *ch;
  float a;
  D3TEXFLAGS f;

  for (i = 0; i < 16; i++) {
    ch = ch_Fades[i].ch;
    if (ch) {
      a = ((float)ch_Time - ch_Fades[i].start) * 0.02f;
      if (!ch_Fades[i].in)
        a = 1.0f - a;
      a = max(a, 0.0f);
      a = min(a, 1.0f);
      a *= 255.0f;
      memset(&f, 0, sizeof(f));
      f.b[2] &= 0xfe;
      f.b[0] = (unsigned char)a;
      if (a != 255.0f && a != 0.0f) {
        d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
        if (ch_Puppet(ch)->transport)
          d3_SetObjectAlpha(ch_Puppet(ch)->transport->obj, CH_OBJ(ch)->info, f);
      }
      if (a == 0.0f || a == 255.0f) {
        ch_SetPFlag(ch, CHP_FADING, 0);
        f.b[0] = 0xff;
        d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
        if (ch_Puppet(ch)->transport)
          d3_SetObjectAlpha(ch_Puppet(ch)->transport->obj, ch_Puppet(ch)->transport->obj->info, f);
        if (a == 0.0f)
          ch_Show(ch, 0);
        else if (a == 255.0f)
          ch_Show(ch, 1);
        ch_Fades[i].ch = 0;
      }
    }
  }
}
/* 0x402480, shows or hides a character and its objects (relights them when shown) */

void ch_SetVisible(CHARACTER *ch, int show) {
  if (ch && CH_OBJ(ch)) {
    ch_SetFlag(ch, CH_HIDDEN, !show);
    ch_Show(ch, show);
  } else
    err_Message("ch_SetVisible(): invalid character");
}

/* the port's: the drawing of ch_SetVisible without the shared visibility, for what one machine alone shows or hides
   (an interior, a fade-in beside the queue, a presentation's action) */
void ch_Show(CHARACTER *ch, int show) {
  if (ch && CH_OBJ(ch)) {
    d3if_ShowTree(CH_OBJ(ch), show);
    if (ch_Puppet(ch)->rightHand)
      d3if_Show(ch_Puppet(ch)->rightHand, show);
    if (show)
      d3_RelightObject(ch->obj);
    if (ch_Puppet(ch)->transport) {
      d3if_ShowTree(ch_Puppet(ch)->transport->obj, show);
      if (show)
        d3_RelightObject(ch->transport->obj);
    }
    if (ch_Puppet(ch)->lowPolyBody)
      d3if_Show(ch_Puppet(ch)->lowPolyBody, show);
    ch_Puppet(ch)->unshown = !show;
    ch_UpdateLowPoly(ch);
  }
}
/* 0x402540, inflates the models of a character and its parts (each not loaded yet) */

/* the TL's (ours: its calls taken out, the tests kept) compiles to a bare ret that /OPT:ICF folds into the empty
   functions' survivor; that its body is not empty in C shows in its callers, which keep the call (an empty one VC6
   drops) and keep eax / ecx over it (ch_ReleaseSit tl:0x405723) */
void ch_InflateModel(CHARACTER *ch) {
  if (!CH_OBJ(ch)->info)
    ; /* d3_InflateObject(ch->obj); */
  if (ch_Puppet(ch)->rightHand && !ch_Puppet(ch)->rightHand->info)
    ; /* d3_InflateObject(ch->rightHand); */
  if (ch_Puppet(ch)->transport && ch_Puppet(ch)->transport->obj && !ch_Puppet(ch)->transport->obj->info)
    ; /* d3_InflateObject(ch->transport->obj); */
  if (ch_Puppet(ch)->lowPolyBody && !ch_Puppet(ch)->lowPolyBody->info)
    ; /* d3_InflateObject(ch->lowPolyBody); */
}
/* 0x4025c0, moves a character to a position, puts it and its transport on the ground (relight: relight them) */

void ch_SetPos(CHARACTER *ch, D3VECTOR *pos, int relight) {
  ch_MoveBody(ch, pos);
  if (relight)
    d3_RelightObject(ch->obj);
  ch_PlaceOnGround(ch, 0);
  if (ch_Puppet(ch)->transport) {
    ch_PlaceTransport(ch, 0);
    if (relight)
      d3_RelightObject(ch->transport->obj);
  }
  if (ch_Puppet(ch)->lowPolyBody)
    ch_UpdateLowPoly(ch);
}
/* 0x402640, puts the character at the object's position, turned the way the object faces */

void ch_PlaceAtObject(CHARACTER *ch, D3OBJECT *obj) {
  D3VECTOR rot;
  D3VECTOR dir;
  D3VECTOR4 pos;

  if (ch) {
    d3_PointToWorld(obj, &obj->pos, &pos.v);
    rot.x = 0.0f;
    rot.y = 0.0f;
    rot.z = 0.0f;
    d3_DirToWorld(obj, &d3_ZAxis.v, &dir);
    rot.y = d3_VecAngle(&d3_ZAxis.v, &dir);
    ch_TurnBody(ch, &rot);
    ch_SetPos(ch, &pos.v, 1);
  }
}
/* 0x4026c0, characters in scene (-1: all scenes); all = 0 skips objects of type 1 */

int ch_Count(int scene, int all) {
  int i, n = 0;
  CHARACTER *ch;

  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (ch && (scene == -1 || ch_Scene(ch) == &d3_Scenes_afa5[scene]) &&
        (all || CH_OBJ(ch)->type != 1))
      n++;
  }
  return n;
}
/* the port's: ch_Count(0, 0) for shared code: the town's characters that are not hidden (ch_SetVisible). The body's
   type 1 that ch_Count reads is also the low-poly swap's (ch_UpdateLowPoly), by the camera's distance, so a count
   by it differed between machines */
int ch_CountVisibleInTown(void) {
  int i, n = 0;

  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) && ch_InTown(ch_Listed(i)) && !ch_Flag(ch_Listed(i), CH_HIDDEN))
      n++;
  return n;
}
/* 0x402720, the same, counting only characters at pos */

int ch_CountAt(int scene, int all, D3VECTOR *pos, float eps) {
  int i, n = 0;
  CHARACTER *ch;

  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (ch && (scene == -1 || ch_Scene(ch) == &d3_Scenes_afa5[scene]) &&
        (all || CH_OBJ(ch)->type != 1) && d3_VecEqual(ch_Pos(ch), pos, eps))
      n++;
  }
  return n;
}
/* 0x4027b0, gives the 3D object of every dirty character of the default scene the character's offset */

void ch_SyncObjectOffsets(void) {
  int i;
  CHARACTER *ch;

  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (ch && ch_Flag(ch, CH_DIRTY) && (ch_Scene(ch) == d3_DefaultScene || ch_Flag(ch, CH_FIGHT_BODY)))
      d3_SetObject078(CH_OBJ(ch), &d3_Origin.v);
  }
}
/* 0x402800, moves every dirty character of the default scene to its object position plus its offset and clears
   the dirty flag */

void ch_UpdatePositions(void) {
  int i;
  CHARACTER *ch;
  D3VECTOR4 pos;

  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    /* the port's: a fight's body (flag 0x8000) on every machine, the original's fight being the shown scene */
    if (ch && ch_Flag(ch, CH_DIRTY) && (ch_Scene(ch) == d3_DefaultScene || ch_Flag(ch, CH_FIGHT_BODY))) {
      /* the original added the body's offset, which nothing set: + 0 makes a -0 0 */
      pos.x = ch_Pos(ch)->x + 0.0f;
      pos.y = ch_Pos(ch)->y + 0.0f;
      pos.z = ch_Pos(ch)->z + 0.0f;
      /* the original read the queue head through a union as an animation's name, its byte 9: the count's second
         byte of the head action here */
      if (!CH_ACTIONS(ch) || (char)(CH_ACTIONS(ch)->count >> 8) != '-')
        ch_SetPos(ch, &pos.v, 0);
      ch_SetFlag(ch, CH_DIRTY, 0);
    }
  }
}
/* the port's: every free slot's generation (a body's, a walk path's) back to its start: a new game's and a load's
   references count the deletes of that game alone, alike on every machine, and not what the family screen and an
   earlier game deleted on this one. A reference a listed body still holds to a free slot is freed first, so that the
   slot's next body is none of its */
static void ch_FreeGone(CHARACTER_REF *ref) {
  if (*ref != WORLD_REF_NONE && ch_BodyOf(*ref) == 0)
    *ref = WORLD_REF_FREED;
}

void ch_ResetGenerations(void) {
  CHARACTER *ch;
  CHACTION *a;
  int i, k;

  for (i = 0; i < CH_MAX; i++)
    if ((ch = ch_Listed(i)) != 0)
      for (k = 0; k < 16; k++) {
        ch_FreeGone(&ch->walk.contacts[k].body);
        ch_FreeGone(&ch_Puppet(ch)->walk.contacts[k].body);
      }
  for (i = 0; i < CH_QUEUE + CH_PRES_QUEUE; i++) {
    a = i < CH_QUEUE ? &ch_Queue[i] : &ch_PresQueue[i - CH_QUEUE];
    if (a->inUse && (a->type == 0x2d || a->type == 0x3a))
      ch_FreeGone(&a->walk.target);
  }
  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) == 0)
      ch_BodyAt(i)->generation = 0;
  for (i = 0; i < CH_WALK_PATHS + CH_LOCAL_WALK_PATHS; i++)
    if (ch_WalkPathAt(i)->action == 0)
      ch_WalkPathAt(i)->generation = 0;
}

/* 0x4028a0, deletes a character: takes it out of the list and releases its objects; its record keeps what it held
   until its slot is taken again (1: deleted) */

int ch_Delete(CHARACTER *ch) {
  int i;
  int cur;

  if (ch) {
    if (ch_IsBody(ch)) {
      /* the port's: while the body is listed: its actions name it by its reference (ch_ActBody) */
      ch_ClearActions(ch);
      ch->id = -1;
      chc_ForgetCharacter(ch);
      ch_BodyRetire(ch);
      for (i = 0; i < 16; i++)
        if (ch_Fades[i].ch == ch)
          ch_Fades[i].ch = 0;
      if (CH_OBJ(ch)) {
        cur = -1;
        ch_ReleaseMorph(ch);
        if (d3_DefaultScene != ch_Scene(ch)) {
          cur = d3_CurrentScene;
          d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
        }
        if (ch_Puppet(ch)->onDelete)
          ch_Puppet(ch)->onDelete(ch);
        d3if_Delete(CH_OBJ(ch));
        CH_OBJ(ch) = 0;
        if (ch_Puppet(ch)->transport && ch_Puppet(ch)->transport->obj)
          d3if_Delete(ch_Puppet(ch)->transport->obj);
        if (ch_Puppet(ch)->lowPolyBody)
          d3if_Delete(ch_Puppet(ch)->lowPolyBody);
        if (cur != -1)
          d3if_SelectScene(cur, 1);
      }
      if (ch_Puppet(ch)->transport)
        ch_DetachTransport(ch);
      return 1;
    }
  }
  return 0;
}
int ch_IsBody(const CHARACTER *ch) {
  return ((ch >= ch_Bodies && ch < ch_Bodies + CH_SHARED_MAX) ||
          (ch >= ch_LocalBodies && ch < ch_LocalBodies + CH_LOCAL_MAX)) &&
         ch->id == (int)ch_BodySlot(ch);
}
static unsigned int ch_Births;

unsigned int ch_Birth(const CHARACTER *ch) { return ch_Puppet(ch)->birth; }

static int ch_LocalDepth;

/* an empty record in the slot, which keeps its generation */
static void ch_ClearRecord(CHARACTER *ch) {
  unsigned short g = ch->generation;

  memset(ch, 0, sizeof(CHARACTER));
  ch->generation = g;
}

void ch_LocalBegin(void) { ch_LocalDepth++; }

void ch_LocalEnd(void) { ch_LocalDepth--; }

/* 0x4029c0, allocates an empty character and takes the first free list slot (0 when the list is full). The port's: a
   body of this machine's display (ch_Display, ch_LocalBegin) takes the first free slot after CH_SHARED_MAX and is
   local, so that its stand-ins, scripts' figures and cutscenes' copies never take a slot a shared body would take, nor
   fill the list on one machine alone */

CHARACTER *ch_Alloc(void) {
  int local = ch_Display() || ch_LocalDepth > 0;
  int i = local ? CH_SHARED_MAX : 0;
  int end = local ? CH_MAX : CH_SHARED_MAX;
  CHARACTER *ch;

  for (; i < end && ch_Listed(i); i++)
    ;
  if (i < end) {
    ch = ch_BodyAt(i);
    ch_ClearRecord(ch);
    memset(&ch_Puppets[i], 0, sizeof(CHPUPPET));
    ch->id = i;
    ch_Puppet(ch)->birth = ++ch_Births;
    return ch;
  }
  err_Message("ch_Create:Too many characters!");
  return 0;
}
/* 0x402a30, allocates an empty character for the given id and puts it in that list slot (0 when the slot is taken) */

CHARACTER *ch_AllocAt(int id) {
  CHARACTER *ch = ch_BodyAt(id);

  if (ch_Listed(id))
    return 0;
  ch_ClearRecord(ch);
  memset(&ch_Puppets[id], 0, sizeof(CHPUPPET));
  ch->id = id;
  ch_Puppet(ch)->birth = ++ch_Births;
  return ch;
}
/* the first created body named name, this machine's own bodies (CH_LOCAL) only with local */
static CHARACTER *ch_FindNamed(const char *name, int local) {
  CHARACTER *found = 0;
  int i;

  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) && (local || !CH_LOCAL(ch_Listed(i))) && !strcmpi(CH_OBJ(ch_Listed(i))->name, name) &&
        (!found || ch_Birth(ch_Listed(i)) < ch_Birth(found)))
      found = ch_Listed(i);
  return found;
}
/* 0x402a70, finds the character whose object's name matches name (case-insensitive), 0 when none. The port's: the
   first created (CHPUPPET.birth), where the original's was the first by slot: a shared script's figures share a name
   (evt.h evt_Share). Shared code never finds a body of this machine's own: a shown fight's copies kept for its outro
   bear the names of a later fight's */

CHARACTER *ch_FindByName(char *name) { return ch_FindNamed(name, ch_Display()); }

/* 0x402ac0, finds the character whose object is obj, 0 when none */

CHARACTER *ch_FindByObject(D3OBJECT *obj) {
  int i;

  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) && CH_OBJ(ch_Listed(i)) == obj)
      return ch_Listed(i);
  return 0;
}
/* 0x402af0, 0/1 create the low-poly bodies, 2 deletes them */

void ch_SetLowPoly(unsigned char mode) {
  int cur = d3_CurrentScene;
  int i;
  CHARACTER *ch;

  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (ch) {
      d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
      if (mode == 2) {
        if (ch_Puppet(ch)->lowPolyBody) {
          d3t_ReleaseObjectTextures(ch_Puppet(ch)->lowPolyBody);
          d3if_Delete(ch_Puppet(ch)->lowPolyBody);
          ch_Puppet(ch)->lowPolyBody = 0;
        }
      } else if ((mode == 0 || mode == 1) && !ch_Puppet(ch)->lowPolyBody) {
        ch_UpdateLowPoly(ch);
      }
    }
  }
  ch_LowPoly = 2 - mode;
  d3if_SelectScene(cur, 1);
}

/* 0x402ba0, ch_Updatelowpoly: shows the body or the low-poly body and keeps the latter in sync */

void ch_UpdateLowPoly(CHARACTER *ch) {
  float dx, dy, dz;
  D3SURF *anim;
  D3ANIMSLOT *s;
  CHANIMFLAGS f;
  int lowPoly;
  char name[0x100];
  char path[0x100];
  char msg[0x200];

  if (!ch_Puppet(ch)->lowPolyBody)
    return;
  if (ch_LowPoly) {
    ch_Puppet(ch)->lowPolyBody->owner = CH_OBJ(ch)->owner;
    ch_Puppet(ch)->lowPolyBody->pickId = CH_OBJ(ch)->pickId;
    if (ch_PFlag(ch, CHP_LOW_POLY)) {
      if (CH_OBJ(ch)->type != 1)
        d3if_Show(CH_OBJ(ch), 0);
      if (ch_Puppet(ch)->lowPolyBody->type == 1) {
        d3if_Show(ch_Puppet(ch)->lowPolyBody, 1);
        d3_RelightObject(ch->lowPolyBody);
      }
      return;
    }
    if (ch_Scene(ch) == &d3_Scenes_afa5[0]) {
      lowPoly = 1;
      if (ch_LowPoly == 1 && d3_pCamera) {
        dx = d3_pCamera->pos.x - CH_OBJ(ch)->pos.x;
        dy = d3_pCamera->pos.y - CH_OBJ(ch)->pos.y;
        dz = d3_pCamera->pos.z - CH_OBJ(ch)->pos.z;
        if ((float)sqrt(dx * dx + dy * dy + dz * dz) < 1500.0f)
          lowPoly = 0;
      }
      if (lowPoly) {
        if (CH_OBJ(ch)->type != 1)
          d3if_Show(CH_OBJ(ch), 0);
        if ((ch->group == ch_CurrentGroup &&
             ch->scriptGroup == ch_CurrentScriptGroup) ||
            !ch->scriptGroup) {
          if (ch_Puppet(ch)->lowPolyBody->type == 1 && !ch_Puppet(ch)->unshown) {
            d3if_Show(ch_Puppet(ch)->lowPolyBody, 1);
            d3_RelightObject(ch->lowPolyBody);
          }
        } else if (ch_Puppet(ch)->lowPolyBody->type != 1)
          d3if_Show(ch_Puppet(ch)->lowPolyBody, 0);
        if (ch_Puppet(ch)->lowPolyBody->type != 1 && ch_Puppet(ch)->lowPolyBody->info &&
            !d3_VecEqual(&ch_Puppet(ch)->lowPolyBody->pos, &CH_OBJ(ch)->pos, 2.0f))
          d3_SetObjectPos(ch_Puppet(ch)->lowPolyBody, &CH_OBJ(ch)->pos);
        if (CH_OBJ(ch)->info &&
            !d3_VecEqual(&ch_Puppet(ch)->lowPolyBody->rotation, &CH_OBJ(ch)->rotation, 0.05f))
          d3_SetObjectRot(ch_Puppet(ch)->lowPolyBody, &CH_OBJ(ch)->rotation);
      } else {
        if (CH_OBJ(ch)->type == 1 && !ch_Puppet(ch)->unshown) {
          d3if_Show(CH_OBJ(ch), 1);
          d3_RelightObject(ch->obj);
        }
        if (ch_Puppet(ch)->lowPolyBody->type != 1)
          d3if_Show(ch_Puppet(ch)->lowPolyBody, 0);
      }
      anim = ch_Puppet(ch)->lowPolyBody->info;
      if (!anim || ch_PFlag(ch, CHP_LOW_POLY_ANIM_FAILED))
        return;
      s = ch_Puppet(ch)->slot;
      if (s && !anim->slots[0].data) {
        if (!strstr(s->data->name, "gehen") &&
            !strstr(ch_Puppet(ch)->slot->data->name, "karren_ziehen"))
          return;
        /* the original's low-poly name (CHARACTER 0x230) has no writer: it is empty */
        strcpy(path, "lowpolycharacter//gehen__LOW.baf");
        strcpy(name, "gehen__LOW.baf");
        vfs_ToSlashes(name);
        memset(&f, 0, sizeof(f));
        f.u.all = 0;
        f.b8 = 1;
        f.u.c.b1 = 8;
        f.u.c.b0 = 0;
        f.b = 0;
        f.a = 0;
        if (!d3_FindAnim(name))
          d3_LoadAnimStream(path, name, 1);
        s = d3anim_StartAnim(&ch_Puppet(ch)->lowPolyBody->material->surf[0], name, f.anim);
        if (!s) {
          sprintf(msg, "ch_Updatelowpoly(): Could not attach ani: %s", path);
          ch_SetPFlag(ch, CHP_LOW_POLY_ANIM_FAILED, 1);
          return;
        }
        ch_Puppet(ch)->lowPolyBody->info->slots[0].frame = ch_Puppet(ch)->slot->frame;
        s->timeout = -1;
        return;
      }
      if (!ch_Puppet(ch)->slot && anim->slots[0].data) {
        d3t_ReleaseObjectTextures(ch_Puppet(ch)->lowPolyBody);
        return;
      }
      if (ch_Puppet(ch)->slot && anim->slots[0].data)
        anim->slots[0].speed = ch_Puppet(ch)->slot->speed;
      return;
    }
    if ((ch->group == ch_CurrentGroup &&
         ch->scriptGroup == ch_CurrentScriptGroup) ||
        !ch->scriptGroup) {
      if (CH_OBJ(ch)->type == 1 && !ch_Puppet(ch)->unshown) {
        d3if_Show(CH_OBJ(ch), 1);
        d3_RelightObject(ch->obj);
      }
    } else if (CH_OBJ(ch)->type != 1)
      d3if_Show(CH_OBJ(ch), 0);
  } else if (CH_OBJ(ch)->type == 1 && !ch_Puppet(ch)->unshown) {
    d3if_Show(CH_OBJ(ch), 1);
    d3_RelightObject(ch->obj);
  }
  if (ch_Puppet(ch)->lowPolyBody->type != 1)
    d3if_Show(ch_Puppet(ch)->lowPolyBody, 0);
}
/* 0x403070, name is <...>_<body>[_<variant>] */

int ch_CreateMesh(CHARACTER *ch, char *name, D3VECTOR *pos) {
  D3VECTOR4 rot = {{{0.0f, 0.0f, 0.0f}}, 0.0f};
  char buf[0x100];
  char msg[0x200];
  char *p, *q;

  if (!ch)
    return 0;
  CH_OBJ(ch) = d3_CreateObject(0, pos, &rot.v, name);
  ch_Puppet(ch)->scriptId = -1;
  if (!CH_OBJ(ch)) {
    sprintf(msg, "ch_CreateMesh(): Could not load 3D-Character: %s", name);
    return 0;
  }
  strcpy(buf, name);
  if ((p = strrchr(buf, '_'))) {
    p++;
    if ((q = strrchr(p, '_')))
      *q = 0;
    strcpy(ch->animSet, p);
    p[-1] = 0;
    strcpy(ch->modelStem, buf);
  } else
    strcpy(ch->animSet, "");
  ch_SetScene(ch, d3_DefaultScene);
  CH_OBJ(ch)->stateFlags |= D3OF_TRANSIENT;
  CH_OBJ(ch)->D3OF_SCENESAVED_B &= ~D3OF_SCENESAVED;
  CH_OBJ(ch)->kind = 2;
  CH_OBJ(ch)->mask = 1;
  CH_OBJ(ch)->flags &= ~D3OF_INQUAD;
  CH_OBJ(ch)->material->lightScale = 1.8f;
  ch->walkSpeed = 1.0f;
  ch->group = -1;
  ch->scriptGroup = -1;
  strcpy(ch->model, name);
  CH_OBJ(ch)->objectFlags |= D3OF_SHADOWCASTER;
  if (!d3t_SceneIndex(ch_Scene(ch)))
    CH_OBJ(ch)->flagBits.simpleShadow = ch_ShadowEnabled;
  else
    CH_OBJ(ch)->flagBits.simpleShadow = 0;
  CH_OBJ(ch)->pickId = 0x3000000;
  ch_PlaceOnGround(ch, 0);
  d3_RelightObject(ch->obj);
  d3_UpdateObject(CH_OBJ(ch), 1);
  ch->kind = 1;
  if (strstr(ch->model, "RATTE") || strstr(ch->model, "HUND") ||
      strstr(ch->model, "KATZE") || strstr(ch->model, "PFERD")) {
    ch->kind = 2;
    if (strstr(ch->model, "RATTE")) {
      CH_OBJ(ch)->flagBits.simpleShadow = 0;
      CH_OBJ(ch)->objectFlags &= ~D3OF_SHADOWCASTER;
    }
    if (strstr(ch->model, "PFERD")) {
      ch->kind |= 8;
      CH_OBJ(ch)->flagBits.simpleShadow = 0;
    }
  }
  ch_PreloadAnims(ch, 2, "bewegung/gehen", "stehen/stehen_newnoise");
  if (ch_LowPoly && ch_Puppet(ch)->lowPolyBody) {
    ch_LoadLowAnims(ch, 1, "gehen");
    ch_UpdateLowPoly(ch);
  }
  ch_SetPFlag(ch, CHP_IDLE_PENDING, 1);
  return 1;
}
/* 0x403390, allocates a character and builds its mesh from name at pos (deletes it, 0 when the mesh fails) */

CHARACTER *ch_Create(char *name, D3VECTOR *pos) {
  CHARACTER *ch = ch_Alloc();

  if (!ch_CreateMesh(ch, name, pos)) {
    ch_Delete(ch);
    return 0;
  }
  return ch;
}
/* 0x4033c0, ch_MoveCharacter2Universe */

int ch_MoveToScene(CHARACTER *ch, D3SCENE *scene) {
  char msg[0x100];

  if (ch && ch_Scene(ch) && scene && d3if_MoveObject(CH_OBJ(ch), ch_Scene(ch), scene)) {
    d3_SetObject078(CH_OBJ(ch), &d3_Origin.v);
    if (ch_Puppet(ch)->transport)
      d3if_MoveObject(ch_Puppet(ch)->transport->obj, ch_Scene(ch), scene);
    if (ch_Puppet(ch)->lowPolyBody)
      d3if_MoveObject(ch_Puppet(ch)->lowPolyBody, ch_Scene(ch), scene);
    ch_SetScene(ch, scene);
    if (!d3t_SceneIndex(scene))
      CH_OBJ(ch)->flagBits.simpleShadow = ch_ShadowEnabled;
    else
      CH_OBJ(ch)->flagBits.simpleShadow = 0;
    if (scene == d3_DefaultScene && !CH_OBJ(ch)->info) {
      sprintf(msg,
              "ch_MoveCharacter2Universe(): character deflated, will be "
              "inflated:%s",
              ch->modelStem);
      ch_InflateModel(ch);
    }
    return 1;
  }
  return 0;
}
static int ch_PlaceShared(const CHARACTER *ch);

static void ch_NoCart(CHARACTER *ch) {
  ch->anim.carting = 0;
  memset(&ch->anim.cart, 0, sizeof(ch->anim.cart));
}

/* the record's place of the body's cart where the shared code keeps the body's animations in the town, else 0: outside
   the town a cart's place is each machine's, as its body's (an interior's floor is loaded where it is shown). A cart
   that becomes the shared code's takes its engine object's place, as a body its place (ch_AdoptPlace) */
static CHCARTPLACE *ch_Cart(CHARACTER *ch) {
  const CHTRANSPORT *t = ch_Puppet(ch)->transport;
  CHANIMATION *a = &ch->anim;

  if (t == 0 || t->obj == 0 || !ch_InTown(ch) || !ch_PlaceShared(ch) || !CH_OBJ(ch) || !CH_OBJ(ch)->material)
    return 0;
  if (!a->carting) {
    a->carting = 1;
    a->cart.pos = d3_ToWorldVec(&t->obj->pos);
    a->cart.rot = d3_ToWorldVec(&t->obj->rotation);
    a->cart.bodyPos = d3_ToWorldVec(&t->pos);
  }
  return &a->cart;
}

/* 0x4034e0, puts obj 70 units behind the character. The port's: the body's place is the one a world update gives
   the matrix's translation row (d3_MatToWorld), where the original read the row as it stood: 0 after the body's
   last rotation (d3_MatFromAngles), as at every cart's creation, so the cart began 70 units behind the world's
   origin; the body's place only after a drawing or another world update, which each machine runs at its own frames */

CHTRANSPORT *ch_AttachTransport(CHARACTER *ch, D3OBJECT *obj) {
  CHTRANSPORT *t = mem_Alloc(sizeof(CHTRANSPORT), "ch:ch_AttachTransport");
  D3OBJECT *body = CH_OBJ(ch);
  const D3VECTOR *at = ch_Pos(ch);
  D3MATRIX m;
  D3VECTOR4 pos;
  CHCARTPLACE *c;

  ch_BodyMatrix(ch, &m);
  pos.x = 0.0f * m._11 + 0.0f * m._21 - 70.0f * m._31 + ((at->x - body->pivot.x) + body->posOffset.x);
  pos.y = 0.0f * m._12 + 0.0f * m._22 - 70.0f * m._32 + ((at->y - body->pivot.y) + body->posOffset.y);
  pos.z = 0.0f * m._13 + 0.0f * m._23 - 70.0f * m._33 + ((at->z - body->pivot.z) + body->posOffset.z);
  ch_Puppet(ch)->transport = t;
  t->away = 0;
  t->obj = obj;
  if ((c = ch_Cart(ch)) != 0) {
    c->pos = d3_ToWorldVec(&pos.v);
    c->rot = d3_ToWorldVec(ch_Rot(ch));
    c->bodyPos = d3_ToWorldVec(&t->pos);
  }
  d3_SetObjectPos(obj, c != 0 ? d3_WorldVec(&c->pos) : &pos.v);
  d3_SetObjectRot(obj, c != 0 ? d3_WorldVec(&c->rot) : ch_Rot(ch));
  obj->flags &= ~D3OF_INQUAD;
  obj->stateFlags = (obj->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
  obj->D3OF_SCENESAVED_B &= ~D3OF_SCENESAVED;
  return t;
}
/* 0x4035f0, frees the transport record of ch and clears its transport */

void ch_DetachTransport(CHARACTER *ch) {
  if (ch_Puppet(ch)->transport) {
    if (ch_Cart(ch) != 0)
      ch_NoCart(ch);
    mem_Free(ch_Puppet(ch)->transport);
    ch_Puppet(ch)->transport = 0;
  }
}
/* the cart's place and angles: its record's first, where it has one, and its engine object follows */
static void ch_SetCartPos(D3OBJECT *obj, CHCARTPLACE *c, const D3VECTOR *pos) {
  if (c != 0) {
    c->pos = d3_ToWorldVec(pos);
    pos = d3_WorldVec(&c->pos);
  }
  d3_SetObjectPos(obj, pos);
}

static void ch_SetCartRot(D3OBJECT *obj, CHCARTPLACE *c, const D3VECTOR *rot) {
  if (c != 0) {
    c->rot = d3_ToWorldVec(rot);
    rot = d3_WorldVec(&c->rot);
  }
  d3_SetObjectRot(obj, rot);
}

/* 0x403620, drags the transport behind the character and puts it on the ground. The port's: in the town the cart's
   place, its angles and the body's place at its last move are its record's (ch_Cart) */

void ch_PlaceTransport(CHARACTER *ch, char now) {
  D3VECTOR *at = ch_Pos(ch);
  D3SM *hmap = ch_GetHMap(ch);
  CHTRANSPORT *tr = ch_Puppet(ch)->transport;
  CHCARTPLACE *c;
  D3OBJECT *obj;
  D3VECTOR *pos, *angles, *last;
  D3MATRIX m;
  CHACTION *walk;
  int z, x;
  float h2;
  D3VECTOR4 v;
  D3VECTOR4 d;
  float len, k, dx, dy, dz, a;
  D3VECTOR rot;
  int t;
  float h;

  if (!tr)
    return;
  obj = tr->obj;
  c = ch_Cart(ch);
  pos = c != 0 ? d3_WorldVec(&c->pos) : &obj->pos;
  angles = c != 0 ? d3_WorldVec(&c->rot) : &obj->rotation;
  last = c != 0 ? d3_WorldVec(&c->bodyPos) : &tr->pos;
  /* the port's: a cart's place and turn in an interior, and its body's turn when it is back, differ between the
     machines that show the interior and the others; back in the town the cart starts 70 units behind the body,
     away from the town walk queued after its move (as ch_EnterTown turns the body), else on the town's z axis,
     and the step below turns it after the body */
  if (!ch_InTown(ch))
    tr->away = 1;
  else if (tr->away) {
    tr->away = 0;
    dx = 0.0f;
    dz = 1.0f;
    walk = CH_ACTIONS(ch);
    if (walk != 0 && walk->type == 0x33)
      walk = ch_ActNext(walk);
    for (; walk != 0 && walk->type != 0x33; walk = ch_ActNext(walk))
      if (walk->type == 0x2d && walk->walk.scene == D3_DEFAULT_SCENE) {
        if (d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap != 0) {
          d3sm_GetVertex(d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap, walk->walk.x, walk->walk.z, &d.v);
          len = (float)sqrt((d.x - at->x) * (d.x - at->x) + (d.z - at->z) * (d.z - at->z));
          if (len > 1.0f) {
            dx = (d.x - at->x) / len;
            dz = (d.z - at->z) / len;
          }
        }
        break;
      }
    v.x = at->x - 70.0f * dx;
    v.y = at->y;
    v.z = at->z - 70.0f * dz;
    ch_SetCartPos(obj, c, &v.v);
    rot.x = rot.y = rot.z = 0.0f;
    ch_SetCartRot(obj, c, &rot);
    last->x = at->x;
    last->y = at->y;
    last->z = at->z;
    tr->pos = *last;
    now = 1;
  }
  if (d3_VecEqual(at, last, 0.01f) && !now)
    return;
  if (c != 0)
    d3_MatFromAngles(angles, &m);
  else
    m = obj->matrix;
  v.x = CH_OBJ(ch)->posOffset.x + at->x;
  v.y = CH_OBJ(ch)->posOffset.y + at->y;
  v.z = CH_OBJ(ch)->posOffset.z + at->z;
  dx = v.x - last->x;
  dy = v.y - last->y;
  dz = v.z - last->z;
  len = (float)sqrt(dx * dx + dy * dy + dz * dz);
  v.x = 0.0f * m._11 + 0.0f * m._21 + len * m._31;
  v.y = 0.0f * m._12 + 0.0f * m._22 + len * m._32;
  v.z = 0.0f * m._13 + 0.0f * m._23 + len * m._33;
  d.x = v.x + pos->x;
  d.y = v.y + pos->y;
  d.z = v.z + pos->z;
  v.x = at->x - d.x;
  v.y = at->y - d.y;
  v.z = at->z - d.z;
  k = (float)(70.0f / (float)sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
  d.x = k * v.x;
  d.y = k * v.y;
  d.z = k * v.z;
  v.x = at->x - d.x;
  v.y = at->y - d.y;
  v.z = at->z - d.z;
  ch_SetCartPos(obj, c, &v.v);
  /* the engine object stands at the record's place and angles */
  a = -(6.2831855f - d3_YawTo(obj, at));
  rot.x = angles->x;
  rot.y = angles->y;
  rot.z = angles->z;
  rot.y += a;
  ch_SetCartRot(obj, c, &rot);
  if (d3_GetHeightAt(hmap, pos, &x, &z, &h)) {
    t = hmap->entries[hmap->size * z + x].type;
    if ((t == 0 || t == 0xd) && !ch_Scene(ch)->map)
      goto done;
    if (ch_Scene(ch)->map)
      map_Pick(ch_Scene(ch)->map, pos, CH_GROUND_LOD, &x, &z, &h2);
    if (t == 0 || t == 0xd || !(h2 - h < -5.0))
      h = h2;
    if (!d3t_SceneIndex(ch_Scene(ch)))
      h += 3.0f;
    if (c == 0)
      d3_DrawCapture(obj); /* the port's: before the direct write */
    if (now)
      pos->y = h;
    else
      pos->y = (h - pos->y) * 0.25f + pos->y;
  }
  ch_SetCartPos(obj, c, pos);
done:
  last->x = at->x;
  last->y = at->y;
  last->z = at->z;
  tr->pos = *last;
}
static int ch_WalkAnim(const char *anim);

/* 0x403950, loads and attaches action motion <motion> of the character's body (0 when it cannot be attached) */

D3ANIMSLOT *ch_AttachMotion(CHARACTER *ch, int motion) {
  CHANIMFLAGS f;
  D3ANIMSLOT *s = NULL; /* path is never empty */
  char name[0x110];
  char path[0x110];
  char msg[0x200];

  sprintf(path, "character/%s/%s_%s.baf", ch->animSet, ch_ActDefinitionsTbl[motion].name,
          ch->animSet);
  sprintf(name, "%s_%s", ch_ActDefinitionsTbl[motion].name, ch->animSet);
  vfs_ToSlashes(name);
  if (path[0]) {
    memset(&f, 0, sizeof(f));
    f.u.all = 0;
    f.b8 = 1;
    f.u.c.b1 = 0x18;
    f.u.c.b0 = 0;
    f.b = 0;
    f.a = 1;
    /* @original loaded every motion relative; the declared ones are walks and the turn, which ch_ActTurn loads
       itself. The cache keeps the first load's for every loader (ch_WalkAnim) */
    if (!d3_FindAnim(name))
      d3_LoadAnimStream(path, name, ch_WalkAnim(ch_ActDefinitionsTbl[motion].name));
    s = ch_StartAnim(ch, name, f.anim, 0);
    if (!s) {
      sprintf(msg, "ch_AttachMotion(): Could not attach ani: %s", path);
      return 0;
    }
  }
  if (!d3t_SceneIndex(ch_Scene(ch)))
    s->timeout = -1;
  else
    s->timeout = ch_MotionTimeout;
  return s;
}
/* 0x403ab0, 1 when the current animation has reached its last frame (last, or nframes when last is -1),
   or when bit 5 of its flags byte is set; 1 also when the character has neither a slot nor a next anim */

int ch_AnimDone(CHARACTER *ch) {
  D3ANIMSLOT *s = ch_Puppet(ch)->slot;
  int n;

  if (!ch_Puppet(ch)->slot && !ch_Puppet(ch)->next)
    return 1;
  if (!s)
    return 0;
  n = s->data->last != -1 ? s->data->last : s->data->nframes;
  if (ch_AnimFrame(ch, s) >= n)
    return 1;
  if (ch_AnimWord(ch, s, CH_ANIM_LOOPS) & CH_ANIM_FINISHED)
    return 1;
  return 0;
}
/* the port's: whether anim is a walk, whose animation loads with its root motion relative to the frames. The cache
   finds a name whatever its case and slashes, and its first load decides for every body of that model, so the test
   ignores them too: the original's ch_PreloadAnims tested the name before turning its slashes, ch_AttachAni by case,
   and a display script's PreloadAnimation of "bewegung\gehen" loaded the walk without it on its machine alone, whose
   bodies then walked the town's shared walks otherwise */
static int ch_WalkAnim(const char *anim) {
  char buf[0x40];

  snprintf(buf, sizeof(buf), "%s", anim);
  vfs_ToSlashes(buf);
  return !strcmpi(buf, "bewegung/gehen") || !strcmpi(buf, "bewegung/karren_ziehen");
}

/* 0x403b00, loads the animation the character switches to next (ch_CheckAniMorph) */

D3ANIMDATA *ch_SetNextAnim(CHARACTER *ch, char *anim, char loops) {
  int walk = 0;
  D3ANIMDATA *a;
  char name[0x110];
  char path[0x110];

  if (ch_Puppet(ch)->next)
    return 0;
  vfs_ToSlashes(anim);
  sprintf(path, "character/%s/%s_%s.baf", ch->animSet, anim, ch->animSet);
  sprintf(name, "%s_%s", anim, ch->animSet);
  vfs_ToSlashes(name);
  a = d3_FindAnim(name);
  walk = ch_WalkAnim(anim);
  if (!a)
    a = d3_LoadAnimStream(path, name, walk);
  ch_SetNext(ch, a, loops);
  if (!ch_Puppet(ch)->next)
    return 0;
  ch_Puppet(ch)->next->refs++;
  return ch_Puppet(ch)->next;
}
/* the port's: a morph's name by the character's birth, unique in the process. The original named it by the
   record's address, which a later character can have, in this game or in the next one of the same process: a morph
   still cached under that name made its ch_StopAnim skip the morph and the root motion, on that machine alone */
void ch_MorphName(const CHARACTER *ch, char *name) { sprintf(name, "morph_%u", ch_Birth(ch)); }
/* the port's: frees a morph that found no free slot. The original left it in the cache, unplayed, until a full
   cache dropped it, which each machine's frames decide; meanwhile ch_StopAnim, which finds it by its name, did
   nothing */
static void ch_DropMorph(const char *name) {
  D3ANIMDATA *a = d3_FindAnim((char *)name);

  if (a && a->refs == 0)
    d3anim_Release(a, 1);
}
/* the port's: the mesh a morph takes its points from. The original's was the surface the last drawing chose
   (D3OBJECT.info, by the camera's distance), and a model this machine never drew made no morph, while the morph's
   time delays the next animation and the turns and walk ends that wait for it; the first surface, which every loaded
   model has, stands in for a surface not drawn yet */
/* d3anim_CreateMorphAnim, which ENGINETEST's morph bit (netrec.h) makes fail on this machine */
static D3ANIMDATA *ch_CreateMorph(D3BGF *mesh, D3ANIMDATA *src, D3ANIMFRAME *frame, D3ANIMDATA *dst,
                                  D3ANIMFRAME *dframe, D3BGF *dmesh, char *name, int n) {
  if (netrec_EngineTest & NR_ENGINE_MORPH)
    return 0;
  return d3anim_CreateMorphAnim(mesh, src, frame, dst, dframe, dmesh, name, n);
}

static D3BGF *ch_MorphMesh(const D3OBJECT *obj) {
  if (obj->info)
    return obj->info->mesh;
  return obj->material ? obj->material->surf[0].mesh : 0;
}
static void ch_EndRoot(CHARACTER *ch, D3ANIMSLOT *s);
static CHANIMCLOCK *ch_Clock(const CHARACTER *ch, const D3ANIMSLOT *s);

/* the port's: what the blend was made of, in the record, which the load makes it again from (ch_PutAnims) */
static void ch_KeepBlend(CHARACTER *ch, const D3ANIMDATA *from, int fromFrame, const D3ANIMDATA *to, int toFrame,
                         int length) {
  CHBLEND *b = &ch->anim.blend;

  memset(b, 0, sizeof(*b));
  strncpy(b->from, from->name, sizeof(b->from) - 1);
  b->fromFrame = fromFrame;
  if (to != 0)
    strncpy(b->to, to->name, sizeof(b->to) - 1);
  b->toFrame = toFrame;
  b->length = length;
  ch_Puppet(ch)->blend = *b;
}
/* 0x403c10, ends the current animation, blending from its frame into a morph */

void ch_StopAnim(CHARACTER *ch) {
  D3OBJECT *obj = CH_OBJ(ch);
  CHANIMFLAGS f;
  char name[0x60];
  D3ANIMSLOT *s;
  D3BGF *mesh;

  if (ch_Puppet(ch)->slot) {
    ch_MorphName(ch, name);
    if (!d3_FindAnim(name)) {
      mesh = ch_MorphMesh(obj);
      if (!mesh && ch_InTown(ch))
        netsum_Trace("pres: step %u, ch_StopAnim: %s has no mesh, no morph", netsum_Steps(), obj->name);
      if (mesh && ch_CreateMorph(mesh, ch_Puppet(ch)->slot->data,
                                 &ch_Puppet(ch)->slot->data->frames[ch_AnimFrame(ch, ch_Puppet(ch)->slot)], 0,
                                 0, mesh,
                                 name, 4)) {
        f.u.all = 0;
        f.b8 = 1;
        f.u.c.b1 = 0x18;
        f.b = 0;
        f.a = 0;
        ch_Puppet(ch)->morph = ch_StartAnim(ch, name, f.anim, 4);
        if (ch_Puppet(ch)->morph) {
          if (!d3t_SceneIndex(ch_Scene(ch)))
            ch_Puppet(ch)->morph->timeout = -1;
          else
            ch_Puppet(ch)->morph->timeout = ch_MorphTimeout;
          ch_KeepBlend(ch, ch_Puppet(ch)->slot->data, ch_AnimFrame(ch, ch_Puppet(ch)->slot), 0, 0, 4);
        } else
          ch_DropMorph(name);
      }
      s = ch_Puppet(ch)->slot;
      ch_EndRoot(ch, s);
      ch_ReleaseAnim(ch, s->data->name);
      ch_Puppet(ch)->slot = 0;
    } else
      /* the morph's name is cached: the animation and its root motion stay, which no other machine need do alike */
      netsum_Trace("pres: step %u, ch_StopAnim finds %s cached for %s", netsum_Steps(), name, obj->name);
  }
}
/* 0x403d60, releases the character's morph animation (its texture and anim data) and clears it */

void ch_ReleaseMorph(CHARACTER *ch) {
  char name[0x60];
  D3ANIMDATA *a;

  if (ch_Puppet(ch)->morph) {
    ch_MorphName(ch, name);
    ch_ReleaseAnim(ch, name);
    a = d3_FindAnim(name);
    d3anim_Release(a, 1);
    ch_Puppet(ch)->morph = 0;
  }
}
/* the loops of the animation queued next: the record's where the shared code keeps the body's animations */
static int ch_NextLoops(const CHARACTER *ch) {
  return ch_PlaceShared(ch) && CH_OBJ(ch) && CH_OBJ(ch)->material ? ch->anim.nextLoops : ch_Puppet(ch)->nextloops;
}
/* 0x403dc0, ends a finished animation or morph and starts the next animation, blending into it */

void ch_CheckAniMorph(CHARACTER *ch) {
  int released = 0;
  D3OBJECT *obj;
  CHANIMFLAGS f;
  D3ANIMSLOT *s;
  char name[0x60];
  char msg[0x200];
  D3ANIMDATA *a;
  D3BGF *mesh;
  int n, i;
  signed char loops;

  s = ch_Puppet(ch)->slot;
  obj = CH_OBJ(ch);
  if (s && (ch_AnimWord(ch, s, CH_ANIM_LOOPS) & CH_ANIM_FINISHED) &&
      !(ch_AnimWord(ch, s, CH_ANIM_PLAY) & CH_ANIM_STOPPED) &&
      !ch_Flag(ch, CH_HOLD_ANIM)) {
    ch_EndRoot(ch, s);
    ch_ReleaseAnim(ch, s->data->name);
    ch_Puppet(ch)->slot = 0;
  }
  if (ch_Puppet(ch)->morph) {
    if (!(ch_AnimWord(ch, ch_Puppet(ch)->morph, CH_ANIM_LOOPS) & CH_ANIM_FINISHED))
      return;
    ch_MorphName(ch, name);
    ch_ReleaseAnim(ch, name);
    a = d3_FindAnim(name);
    d3anim_Release(a, 1);
    ch_Puppet(ch)->morph = 0;
    released = 1;
  }
  if (!ch_Puppet(ch)->next)
    return;
  if (!ch_Puppet(ch)->morph && ch_Puppet(ch)->slot) {
    s = ch_Puppet(ch)->slot;
    ch_MorphName(ch, name);
    a = ch_Puppet(ch)->slot->data;
    if (ch_Clock(ch, s) != 0) {
      i = anim_FirstFrame(ch, ch_Puppet(ch)->next->name);
      n = anim_BlendLength(ch, a->name, ch_AnimFrame(ch, s), ch_Puppet(ch)->next->name);
    } else {
      i = ch_Puppet(ch)->next->first != -1 ? ch_Puppet(ch)->next->first : 0;
      n = ch_Puppet(ch)->next->frames[i].time - a->frames[s->frame].time;
      n = (n + a->frames[a->nframes - 1].time) / 2;
      n = (int)(n + 0.5f);
    }
    if (d3_FindAnim(name))
      netsum_Trace("pres: step %u, ch_CheckAniMorph finds %s cached for %s", netsum_Steps(), name, obj->name);
    mesh = ch_MorphMesh(obj);
    if (!mesh && ch_InTown(ch))
      netsum_Trace("pres: step %u, ch_CheckAniMorph: %s has no mesh, no morph", netsum_Steps(), obj->name);
    if (mesh) {
      if (ch_CreateMorph(mesh, a,
                         &a->frames[ch_AnimFrame(ch, ch_Puppet(ch)->slot)], ch_Puppet(ch)->next,
                         &ch_Puppet(ch)->next->frames[i], 0, name, n)) {
        f.u.all = 0;
        f.b8 = 1;
        f.u.c.b1 = 0x18;
        f.b = 0;
        f.a = 0;
        ch_Puppet(ch)->morph = ch_StartAnim(ch, name, f.anim, n);
        if (ch_Puppet(ch)->morph) {
          if (!d3t_SceneIndex(ch_Scene(ch)))
            ch_Puppet(ch)->morph->timeout = -1;
          else
            ch_Puppet(ch)->morph->timeout = ch_MorphTimeout;
          ch_KeepBlend(ch, a, ch_AnimFrame(ch, s), ch_Puppet(ch)->next, i, n);
        } else
          ch_DropMorph(name);
      } else
        ch_Puppet(ch)->morph = 0;
    }
    ch_EndRoot(ch, s);
    ch_ReleaseAnim(ch, s->data->name);
    if (obj->info && obj->info->slots[0].data && obj->info->slots[1].data)
      err_Message("ch_CheckAniMorph(): huston we got a problem...");
    ch_Puppet(ch)->slot = 0;
    return;
  }
  if (!ch_Puppet(ch)->morph && !ch_Puppet(ch)->slot) {
    memset(&f, 0, sizeof(f));
    f.u.all = 0;
    f.u.c.b0 = 1;
    f.b8 = 1;
    loops = ch_NextLoops(ch);
    if (loops >= 1)
      f.u.c.b0 = loops;
    f.u.c.b1 = loops != 1 ? 8 : 0x18;
    ch_Puppet(ch)->next->refs--;
    f.b = 0;
    f.a = 0;
    /* @original reloaded it not relative: a walk that the cache had dropped then stepped otherwise (ch_WalkAnim) */
    if (!d3_FindAnim(ch_Puppet(ch)->next->name)) {
      sprintf(msg, "character/%s/%s.baf", ch->animSet, ch_Puppet(ch)->next->name);
      d3_LoadAnimStream(msg, ch_Puppet(ch)->next->name, ch_Puppet(ch)->next->relative);
    }
    ch_Puppet(ch)->slot =
        ch_StartAnim(ch, ch_Puppet(ch)->next->name, f.anim, 0);
    ch_Walk(ch)->lastActionFrame = -1;
    if (ch_Puppet(ch)->slot) {
      if (!d3t_SceneIndex(ch_Scene(ch)))
        ch_Puppet(ch)->slot->timeout = -1;
      else
        ch_Puppet(ch)->slot->timeout = ch_MotionTimeout;
      n = ch_Clock(ch, ch_Puppet(ch)->slot) != 0 ? anim_FirstFrame(ch, ch_Puppet(ch)->next->name)
                                                  : ch_Puppet(ch)->next->first;
      if (n != -1 && released) {
        ch_PutAnimFrame(ch, ch_Puppet(ch)->slot, n, n + 1);
        d3anim_PoseBones(CH_OBJ(ch));
      }
    } else
      sprintf(msg, "ch_CheckAniMorph(): Could not attach CurrentAnimStream: %s",
              ch_Puppet(ch)->next->name);
    ch_SetNext(ch, 0, 0);
  }
}
/* 0x404200, loads the named animations of the character once (and releases them again) */

void ch_PreloadAnims(CHARACTER *ch, int n, ...) {
  va_list ap;
  int i;
  char *anim;
  char walk;
  CHANIMFLAGS f;
  char name[0x100];
  char path[0x100];

  va_start(ap, n);
  for (i = 0; i < n; i++) {
    anim = va_arg(ap, char *);
    if (*anim) {
      walk = ch_WalkAnim(anim);
      sprintf(path, "character/%s/%s_%s.baf", ch->animSet, anim, ch->animSet);
      sprintf(name, "%s_%s", anim, ch->animSet);
      vfs_ToSlashes(name);
      if (!d3_FindAnim(name)) {
        d3_LoadAnimStream(path, name, walk);
        memset(&f, 0, sizeof(f));
        f.u.all = 0;
        f.b8 = 1;
        f.u.c.b1 = 0x18;
        f.u.c.b0 = 0;
        f.b = 0;
        f.a = 1;
        /* the engine's alone, not the record's: a slot started and released at once leaves nothing the shared code
           reads, and a shown building preloads its bodies' animations only on the machines that show it */
        d3anim_StartAnim(&CH_OBJ(ch)->material->surf[0], name, f.anim);
        d3_ReleaseTexture(&CH_OBJ(ch)->material->surf[0], name);
      }
    }
  }
  va_end(ap);
}

/* ---- 0x404360..0x405810 (worker ch2) ---- */

/* 0x404360, loads the low-poly animations name... of the model attached at unk22c */
void ch_LoadLowAnims(CHARACTER *ch, int n, ...) {
  char buf[256];
  char file[256];
  union {
    D3ANIMFLAGS anim;
    int words[3];
  } f;
  char *name;
  int i;
  D3ANIMDATA *r;
  va_list args;

  va_start(args, n);
  for (i = 0; i < n; i++) {
    name = va_arg(args, char *);
    if (*name) {
      /* the original's low-poly name (CHARACTER 0x230) has no writer: it is empty */
      sprintf(file, "lowpolycharacter//%s__LOW.baf", name);
      sprintf(buf, "%s__LOW.baf", name);
      vfs_ToSlashes(buf);
      r = d3_FindAnim(buf);
      memset(&f, 0, sizeof(f));
      f.words[0] = 0;
      f.anim.b[1] = 8;
      f.anim.b[8] |= 2;
      f.words[1] &= ~3;
      f.anim.b[0] = 0;
      if (!r)
        r = d3_LoadAnimStream(file, buf, 1);
      if (r) {
        d3anim_StartAnim(&ch_Puppet(ch)->lowPolyBody->material->surf[0], buf, f.anim);
        d3_ReleaseTexture(&ch_Puppet(ch)->lowPolyBody->material->surf[0], buf);
      }
    }
  }
}
/* 0x4044a0, starts the animation <model>_<name> on the character */

D3ANIMSLOT *ch_AttachAni(CHARACTER *ch, char *name, unsigned char loop) {
  char msg[512];
  char file[272];
  char buf[272];
  CHANIMFLAGS f;
  D3ANIMSLOT *s = 0;

  vfs_ToSlashes(name);
  sprintf(file, "character/%s/%s_%s.baf", ch->animSet, name, ch->animSet);
  sprintf(buf, "%s_%s", name, ch->animSet);
  vfs_ToSlashes(buf);
  if (*name) {
    memset(&f, 0, sizeof(f));
    f.u.all = 0;
    f.u.bits.f08 = loop;
    f.b8 = 1;
    f.u.c.b0 = 0;
    f.u.bits.f10 = 1;
    f.b = 1;
    f.a = 1;
    if (!d3_FindAnim(buf))
      d3_LoadAnimStream(file, buf, ch_WalkAnim(name));
    s = ch_StartAnim(ch, buf, f.anim, 0);
    if (!s) {
      sprintf(msg, "ch_AttachAni(): Could not attach ani: %s", name);
      return 0;
    }
    if (!d3t_SceneIndex(ch_Scene(ch)))
      s->timeout = -1;
    else
      s->timeout = ch_MotionTimeout;
  }
  ch_Puppet(ch)->slot = s;
  ch_Walk(ch)->lastActionFrame = -1;
  return s;
}
/* 0x404640, action callback: plays the action's animation */

int ch_ActAnim(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3ANIMSLOT *s;

  if (!ch_Puppet(ch)->slot && !a->count) {
    ch_Puppet(ch)->slot = ch_AttachMotion(ch, a->type);
    return a->started;
  }
  if (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS) & CH_ANIM_FINISHED)) {
    s = ch_Puppet(ch)->slot;
    ch_EndRoot(ch, s);
    if (!ch_Flag(ch, CH_HOLD_ANIM))
      ch_ReleaseAnim(ch, ch_Puppet(ch)->slot->data->name);
    ch_Puppet(ch)->slot = 0;
    return -1;
  }
  if (ch_Puppet(ch)->slot && a->stop) {
    s = ch_Puppet(ch)->slot;
    ch_EndRoot(ch, s);
    if (!ch_Flag(ch, CH_HOLD_ANIM))
      ch_ReleaseAnim(ch, ch_Puppet(ch)->slot->data->name);
    ch_Puppet(ch)->slot = 0;
    return -1;
  }
  if (!ch_Puppet(ch)->slot)
    return -1;
  return a->started;
}
/* 0x404760, returns the first free entry of the action queue ch_Queue, 0 when all are in use */

CHACTION *ch_GetFreeQueueEntry(void) {
  int i;

  for (i = 0; i < CH_QUEUE;)
    if (!ch_Queue[i++].inUse)
      break;
  if (i >= CH_QUEUE)
    return 0;
  return &ch_Queue[i - 1];
}

/* the port's (docs/simulation.md, interiors): a building's interior is each machine's presentation. Its scene is
   loaded only where it was shown, and there alone its walks took time, its display scripts queued actions on the
   shared bodies and its fades lasted. The shared queue steps none of them: a walk the shared code queues inside a
   building is parked (CHPUPPET.parked) and shown where the building is, the display's actions go to the body's
   presentation queue (CHPUPPET.pres), which runs while the shared one is empty and gives way to it, and the
   characters this machine's display creates take their actions from a pool of their own */
CHACTION ch_PresQueue[CH_PRES_QUEUE];
static int ch_PresDepth;

static CHACTION *ch_GetFreePresEntry(void) {
  int i;

  for (i = 0; i < CH_PRES_QUEUE; i++)
    if (!ch_PresQueue[i].inUse)
      return &ch_PresQueue[i];
  return 0;
}

static int ch_InPresPool(const CHACTION *a) {
  return a >= ch_PresQueue && a < ch_PresQueue + CH_PRES_QUEUE;
}

const CHACTCB ch_ActionCallbacks[CH_CB_COUNT] = {
    0,
    chc_AniSoundCB,
    chc_AniScriptCB,
    chc_AniScriptIntCB,
    cm_FallDownAction,
    cm_HitAction,
    cm_LayBombAction,
    cm_ThrowBombAction,
    cm_CheerAction,
    cm_PickUpAction,
    cm_SinkDownAction,
    cm_DuelShotAction,
};

D3OBJECT *ch_ActionObjects[CH_QUEUE + CH_PRES_QUEUE];
unsigned char ch_StepFrames[CH_QUEUE + CH_PRES_QUEUE];
unsigned char ch_SoundsMuted[CH_QUEUE + CH_PRES_QUEUE];

int ch_ActionSlot(const CHACTION *a) {
  return ch_InPresPool(a) ? CH_QUEUE + (int)(a - ch_PresQueue) : (int)(a - ch_Queue);
}

static CHACTION *ch_PoolOf(const CHACTION *a) { return ch_InPresPool(a) ? ch_PresQueue : ch_Queue; }

CHARACTER *ch_ActBody(const CHACTION *a) { return ch_BodyOf(a->body); }

CHACTION *ch_ActPrev(const CHACTION *a) { return a->prevSlot > 0 ? &ch_PoolOf(a)[a->prevSlot - 1] : 0; }

CHACTION *ch_ActNext(const CHACTION *a) { return a->nextSlot > 0 ? &ch_PoolOf(a)[a->nextSlot - 1] : 0; }

void ch_SetActBody(CHACTION *a, const CHARACTER *ch) { a->body = ch_BodyRef(ch); }

CHACTION *ch_Head(const CHARACTER *ch) {
  return ch->head == 0 ? 0 : ch->head <= CH_QUEUE ? &ch_Queue[ch->head - 1] : &ch_PresQueue[ch->head - 1 - CH_QUEUE];
}

void ch_SetHead(CHARACTER *ch, const CHACTION *a) { ch->head = a != 0 ? ch_ActionSlot(a) + 1 : 0; }

void ch_SetActPrev(CHACTION *a, const CHACTION *prev) {
  a->prevSlot = prev != 0 ? (int)(prev - ch_PoolOf(prev)) + 1 : 0;
}

void ch_SetActNext(CHACTION *a, const CHACTION *next) {
  a->nextSlot = next != 0 ? (int)(next - ch_PoolOf(next)) + 1 : 0;
}

/* a walk's: the other types' data hold other words where a walk's holds its path */
static int ch_HoldsPath(const CHACTION *a) { return a->type == 0x2d || a->type == 0x3a; }

CHPATHPT *ch_PathCells(const CHACTION *a) {
  CHWALKPATH *p = ch_HoldsPath(a) ? ch_WalkPathOf(a->walk.path) : 0;

  return p != 0 ? p->cells : 0;
}

void ch_DropWalkPath(CHACTION *a) {
  CHWALKPATH *p;

  if (!ch_HoldsPath(a))
    return;
  p = ch_WalkPathOf(a->walk.path);
  if (p != 0) {
    memset(p->cells, 0, sizeof(p->cells));
    p->action = 0;
    ch_WalkPathRetire(p);
  }
  a->walk.path = WORLD_REF_NONE;
}

/* the original's heap block of the path (mem_Alloc), which its walk took as a search that failed when there was none */
CHPATHPT *ch_TakeWalkPath(CHACTION *a) {
  int pres = ch_InPresPool(a);
  unsigned int i = pres ? CH_WALK_PATHS : 0;
  unsigned int end = pres ? CH_WALK_PATHS + CH_LOCAL_WALK_PATHS : CH_WALK_PATHS;
  CHWALKPATH *p;

  ch_DropWalkPath(a);
  for (; i < end && ch_WalkPathAt(i)->action != 0; i++)
    ;
  if (i == end) {
    netsum_Trace("walk: path pool full (%s)", pres ? "presentation" : "shared");
    return 0;
  }
  p = ch_WalkPathAt(i);
  p->action = (pres ? (int)(a - ch_PresQueue) : (int)(a - ch_Queue)) + 1;
  a->walk.path = ch_WalkPathRef(p);
  return p->cells;
}

int ch_IsInterior(int slot) { return slot > 0 && init_SceneKey(slot) >= INIT_SCENE_KEY_BUILDING; }

/* a move's or a walk-to-dummy's scene: a slot no key names (a fight's, a cutscene's) is kept below
   INIT_SCENE_KEY_NONE */
int ch_SceneKey(int slot) {
  int key;

  if (slot < 0)
    return INIT_SCENE_KEY_NONE;
  key = init_SceneKey(slot);
  return key == INIT_SCENE_KEY_NONE ? INIT_SCENE_KEY_NONE - 1 - slot : key;
}

int ch_SceneSlot(int key) { return key < INIT_SCENE_KEY_NONE ? INIT_SCENE_KEY_NONE - 1 - key : init_SceneSlot(key); }

void ch_KeyQueuedScene(CHACTION *a) {
  if (a->type == 0x33 || a->type == 0x39)
    a->queuedArgs[0] = ch_SceneKey(a->queuedArgs[0]);
}

int ch_Display(void) { return ch_PresDepth > 0 || (evt_Cur && !evt_IsShared(evt_Cur)); }

void ch_PresBegin(void) { ch_PresDepth++; }

void ch_PresEnd(void) { ch_PresDepth--; }

/* a shared body in a building: a fight's copies (flag 0x8000) run the fight's own walks */
static int ch_SharedInterior(const CHARACTER *ch) {
  return !CH_LOCAL(ch) && !ch_Flag(ch, CH_FIGHT_BODY) && ch_IsInterior(d3t_SceneIndex(ch_Scene(ch)));
}

static int ch_Routed(const CHARACTER *ch) { return ch_Display() && ch_SharedInterior(ch); }

/* the walks of a machine's own bodies and in a building are that machine's presentation, which meets the bodies as it
   draws them (ch_Show); the others' meet the shared visibility */
static int ch_HiddenToWalks(const CHARACTER *ch) {
  return CH_LOCAL(ch) || ch_SharedInterior(ch) ? ch_Puppet(ch)->unshown : ch_Flag(ch, CH_HIDDEN);
}

int ch_Busy(const CHARACTER *ch) { return CH_ACTIONS(ch) || (ch_Puppet(ch)->pres && ch_Display()); }

CHACTION *ch_ViewHead(CHARACTER *ch) { return ch_Routed(ch) ? ch_Puppet(ch)->pres : CH_ACTIONS(ch); }

/* the body whose step is presentation: its step in ch_Update while a presentation runs on it or it is a machine's own
   (CH_LOCAL), the presentation's action or its end. Another body's presentation is in its view then too, so
   that the presentation writes no body's shared state */
static CHARACTER *ch_PresRunning;

int ch_PresView(const CHARACTER *ch) { return ch_Puppet(ch)->presOn && (ch_PresRunning || ch_Display()); }

unsigned short ch_Flags(const CHARACTER *ch) {
  if (!ch_PresView(ch))
    return ch->flags;
  return (unsigned short)((ch->flags & ~CH_PRES_FLAGS) | (ch_Puppet(ch)->presFlags & CH_PRES_FLAGS));
}

void ch_SetFlags(CHARACTER *ch, unsigned short f, int on) {
  unsigned short *w = &ch_Puppet(ch)->presFlags;

  if (ch_PresView(ch) && (f & CH_PRES_FLAGS)) {
    *w = (unsigned short)(on ? *w | (f & CH_PRES_FLAGS) : *w & ~(f & CH_PRES_FLAGS));
    f &= (unsigned short)~CH_PRES_FLAGS;
  }
  ch->flags = (unsigned short)(on ? ch->flags | f : ch->flags & ~f);
}

CHWALKSTATE *ch_Walk(CHARACTER *ch) { return ch_PresView(ch) ? &ch_Puppet(ch)->walk : &ch->walk; }

/* a body whose place the shared code keeps: a shared one in the town or in a fight. A machine's own body and one in
   a building have the place of their engine object, which the presentation moves there */
static int ch_PlaceShared(const CHARACTER *ch) {
  return !CH_LOCAL(ch) && (ch_InTown(ch) || ch_Flag(ch, CH_FIGHT_BODY)) && !ch_PresView(ch);
}

D3VECTOR *ch_Pos(const CHARACTER *ch) { return ch_PlaceShared(ch) ? (D3VECTOR *)&ch->pos : &CH_OBJ(ch)->pos; }

D3VECTOR *ch_Rot(const CHARACTER *ch) { return ch_PlaceShared(ch) ? (D3VECTOR *)&ch->rot : &CH_OBJ(ch)->rotation; }

void ch_BodyMatrix(const CHARACTER *ch, D3MATRIX *m) {
  if (ch_PlaceShared(ch))
    d3_MatFromAngles(ch_Rot(ch), m);
  else
    *m = CH_OBJ(ch)->matrix;
}

/* the shared code's moves of the body are its record's: the display's and a presentation's stay the object's */
static int ch_MovesRecord(const CHARACTER *ch) {
  return ch_PlaceShared(ch) && !ch_PresRunning && !ch_Display() && CH_OBJ(ch);
}

void ch_AdoptPlace(CHARACTER *ch) {
  if (!ch_MovesRecord(ch))
    return;
  ch->pos = d3_ToWorldVec(&CH_OBJ(ch)->pos);
  ch->rot = d3_ToWorldVec(&CH_OBJ(ch)->rotation);
}

void ch_MoveBody(CHARACTER *ch, const D3VECTOR *pos) {
  if (!ch_MovesRecord(ch)) {
    d3_SetObjectPos(CH_OBJ(ch), pos);
    return;
  }
  ch->pos = d3_ToWorldVec(pos);
  ch_BodyMoved(ch);
}

void ch_TurnBody(CHARACTER *ch, const D3VECTOR *rot) {
  if (!ch_MovesRecord(ch)) {
    d3_SetObjectRot(CH_OBJ(ch), rot);
    return;
  }
  ch->rot = d3_ToWorldVec(rot);
  ch_BodyTurned(ch);
}

void ch_TurnBodyXYZ(CHARACTER *ch, float x, float y, float z) {
  D3VECTOR v;

  v.x = x;
  v.y = y;
  v.z = z;
  ch_TurnBody(ch, &v);
}

/* the root of ch's ended animation s goes to its frame, as the engine's step ends one (ch_EndClock) */
static void ch_EndRoot(CHARACTER *ch, D3ANIMSLOT *s) {
  if (!ch_MovesRecord(ch)) {
    if (!s->data->relative && (ch_AnimWord(ch, s, CH_ANIM_ROOT) & 3))
      d3anim_ApplyRootMotion(CH_OBJ(ch), s, 0, s->frame, 3);
    return;
  }
  anim_EndRoot(ch, s->data->name, ch_AnimWord(ch, s, CH_ANIM_ROOT), ch_AnimFrame(ch, s), ch);
}

void ch_TakeMotion(void) {
  int i;

  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) && ch_PlaceShared(ch_Listed(i)) && CH_OBJ(ch_Listed(i)) && !CH_OBJ(ch_Listed(i))->material) {
      ch_Listed(i)->pos = d3_ToWorldVec(&CH_OBJ(ch_Listed(i))->pos);
      ch_Listed(i)->rot = d3_ToWorldVec(&CH_OBJ(ch_Listed(i))->rotation);
    }
}

/* the clock cleared but for its stop place: only the shared code's walk sets it (ch_SetAnimStop, ch_SetAnimRadius),
   and the engine's start keeps a slot's, so the next walk started in the slot starts with it. The model's slot holds
   this machine's own too (a walk inside a building it shows), which the clock never takes */
static void ch_ClearClock(CHANIMCLOCK *c) {
  WVECTOR pos = c->stopPos;
  float radius = c->stopRadius;

  memset(c, 0, sizeof(*c));
  c->stopPos = pos;
  c->stopRadius = radius;
}

/* the record cleared but for its clocks' stop places (ch_ClearClock) */
static void ch_ClearAnims(CHANIMATION *a) {
  CHANIMCLOCK c[CH_ANIM_SLOTS];
  int i;

  memcpy(c, a->slots, sizeof(c));
  memset(a, 0, sizeof(*a));
  for (i = 0; i < CH_ANIM_SLOTS; i++) {
    a->slots[i].stopPos = c[i].stopPos;
    a->slots[i].stopRadius = c[i].stopRadius;
  }
}

/* the clock's stop place into the engine's slot */
static void ch_PutStop(D3ANIMSLOT *s, const CHANIMCLOCK *c) {
  s->stopPos.x = c->stopPos.x;
  s->stopPos.y = c->stopPos.y;
  s->stopPos.z = c->stopPos.z;
  s->stopRadius = c->stopRadius;
}

/* a morph's animation is named by the body's place in this machine's order of creation (ch_MorphName): the clock
   names it alike on every machine. The clock keeps its stop place (ch_ClearClock) */
static void ch_TakeClock(CHANIMCLOCK *c, const D3ANIMSLOT *s, int morph) {
  memset(c->name, 0, sizeof(c->name));
  if (s->data != 0)
    strncpy(c->name, morph ? "morph" : s->data->name, sizeof(c->name) - 1);
  c->frame = s->frame;
  c->nextFrame = s->nextFrame;
  c->subFrame = s->subFrame;
  c->lastFrame = s->lastFrame;
  c->lastSub = s->lastSub;
  c->frameTime = s->frameTime;
  c->speed = s->speed;
  c->weight = s->weight;
  c->fadeStart = s->fadeStart;
  c->fadeEnd = s->fadeEnd;
  c->fadeFrom = s->fadeFrom;
  c->fadeTo = s->fadeTo;
  c->flags = s->flagWord;
  c->rootFlags = s->rootFlags;
  memcpy(&c->playFlags, &s->flags.b[8], sizeof(c->playFlags));
}

_Static_assert(sizeof(((D3SURF *)0)->slots) / sizeof(D3ANIMSLOT) == CH_ANIM_SLOTS, "D3SURF.slots");

/* the slot + 1 of s among the body's model's, 0 none */
static unsigned char ch_SlotOf(const CHARACTER *ch, const D3ANIMSLOT *s) {
  const D3ANIMSLOT *first = CH_OBJ(ch)->material->surf[0].slots;

  if (s == 0)
    return 0;
  if (s < first || s >= first + CH_ANIM_SLOTS) {
    netsum_Trace("ch: step %u, %s's animation is in a slot of another model", netsum_Steps(), CH_OBJ(ch)->name);
    return 0;
  }
  return (unsigned char)(s - first + 1);
}

/* what the path of a turn was made of (ch_ActTurn's two keys, ch_PutAnims) */
static void ch_TakePath(CHTURNPATH *t, const D3PATH *path) {
  t->frames = path->keys[0].time / 3;
  memcpy(&t->endRot, &path->keys[1].rot, sizeof(t->endRot));
  memcpy(&t->pos, &path->pos, sizeof(t->pos));
  memcpy(&t->rot, &path->rot, sizeof(t->rot));
}

static void ch_TakeTurn(CHTURNCLOCK *t, const D3PATH *path) {
  t->key = path->key;
  t->next = path->next;
  t->time = path->time;
  t->frameTime = path->frameTime;
  t->speed = path->fadeEnd;
  memcpy(&t->flags, &path->flags.b[0], sizeof(t->flags));
  memcpy(&t->playFlags, &path->flags.b[8], sizeof(t->playFlags));
}

/* the bits of the slots whose animations are the body's: its animation, its morph and its sitting */
static unsigned char ch_ClockSlots(const CHARACTER *ch) {
  const CHPUPPET *p = ch_Puppet(ch);
  unsigned char m = 0;
  int k;

  if ((k = ch_SlotOf(ch, p->slot)) != 0)
    m |= 1 << (k - 1);
  if ((k = ch_SlotOf(ch, p->morph)) != 0)
    m |= 1 << (k - 1);
  if ((k = ch_SlotOf(ch, p->sitSlot)) != 0)
    m |= 1 << (k - 1);
  /* another path is the presentation's (a display script's) */
  if (CH_OBJ(ch)->path != 0 && CH_OBJ(ch)->path == p->turnAnim)
    m |= D3_CLOCK_PATH;
  return m;
}

/* the body's animations become the shared code's (made, entering the town, a fight's copy): the record takes its
   model's slots and the animation queued next, as ch_AdoptPlace the place */
static void ch_AdoptAnims(CHARACTER *ch) {
  const CHPUPPET *p = ch_Puppet(ch);
  CHANIMATION *a = &ch->anim;
  const D3ANIMSLOT *slots = CH_OBJ(ch)->material->surf[0].slots;
  int i;

  ch_ClearAnims(a);
  for (i = 0; i < CH_ANIM_SLOTS; i++)
    ch_TakeClock(&a->slots[i], &slots[i], &slots[i] == p->morph);
  if (p->morph != 0)
    a->blend = p->blend;
  if (p->next != 0) {
    strncpy(a->next, p->next->name, sizeof(a->next) - 1);
    a->nextLoops = p->nextloops;
  }
  if (CH_OBJ(ch)->path != 0) {
    a->turning = 1;
    ch_TakeTurn(&a->turn, CH_OBJ(ch)->path);
    ch_TakePath(&a->turnPath, CH_OBJ(ch)->path);
  }
}

static void ch_KeepAnim(CHARACTER *ch) {
  CHPUPPET *p = ch_Puppet(ch);
  CHANIMATION *a = &ch->anim;
  unsigned char mine;
  int i;

  if (!ch_PlaceShared(ch) || !CH_OBJ(ch) || !CH_OBJ(ch)->material) {
    ch_ClearAnims(a);
    p->animsKept = 0;
    return;
  }
  if (!p->animsKept)
    ch_AdoptAnims(ch);
  p->animsKept = 1;
  /* the other slots are the presentation's (an idle animation, ch_StartIdle) */
  mine = ch_ClockSlots(ch);
  for (i = 0; i < CH_ANIM_SLOTS; i++)
    if (!(mine >> i & 1))
      ch_ClearClock(&a->slots[i]);
  a->main = ch_SlotOf(ch, p->slot);
  if (a->main != 0 && a->slots[a->main - 1].name[0] == 0)
    a->main = 0;
  a->morph = ch_SlotOf(ch, p->morph);
  /* an ended blend's source would stay in the record until the next, and a load, which adopts none, drops it */
  if (a->morph == 0)
    memset(&a->blend, 0, sizeof(a->blend));
  a->sit = ch_SlotOf(ch, p->sitSlot);
  if (ch_Cart(ch) == 0)
    ch_NoCart(ch);
}

void ch_KeepAnims(void) {
  int i;

  for (i = 0; i < CH_SHARED_MAX; i++)
    if (ch_Listed(i))
      ch_KeepAnim(ch_Listed(i));
}

/* the clock back into the engine's slot, which draws it and whose root motion reads it */
static void ch_PutClock(D3ANIMSLOT *s, const CHANIMCLOCK *c) {
  s->frame = c->frame;
  s->nextFrame = c->nextFrame;
  s->subFrame = c->subFrame;
  s->lastFrame = c->lastFrame;
  s->lastSub = c->lastSub;
  s->frameTime = c->frameTime;
  s->speed = c->speed;
  s->weight = c->weight;
  s->fadeStart = c->fadeStart;
  s->fadeEnd = c->fadeEnd;
  s->fadeFrom = c->fadeFrom;
  s->fadeTo = c->fadeTo;
  ch_PutStop(s, c);
  s->flagWord = c->flags;
  s->rootFlags = c->rootFlags;
  memcpy(&s->flags.b[8], &c->playFlags, sizeof(c->playFlags));
}

/* the animation named name of the body's set cached, loaded as the body's animations load: a walk's relative to its
   frames (ch_WalkAnim, by the name before its set) */
static int ch_CacheAnim(const CHARACTER *ch, const char *name) {
  char anim[0x40];
  char path[0x110];
  size_t n = strlen(name), k = strlen(ch->animSet);

  if (d3_FindAnim((char *)name))
    return 1;
  snprintf(anim, sizeof(anim), "%s", name);
  if (n > k && n - k < sizeof(anim) && anim[n - k - 1] == '_' && strcmp(anim + n - k, ch->animSet) == 0)
    anim[n - k - 1] = 0;
  snprintf(path, sizeof(path), "character/%s/%s.baf", ch->animSet, name);
  return d3_LoadAnimStream(path, (char *)name, ch_WalkAnim(anim)) != 0;
}

/* the blend the record's was made of, started in slot i, 0 when an animation it was made of is not found */
static D3ANIMSLOT *ch_PutBlend(CHARACTER *ch, int i) {
  const CHBLEND *b = &ch->anim.blend;
  D3BGF *mesh = ch_MorphMesh(CH_OBJ(ch));
  D3ANIMDATA *from, *to = 0;
  D3ANIMFLAGS none;
  D3ANIMSLOT *s;
  char name[0x60];

  if (mesh == 0 || b->from[0] == 0 || !ch_CacheAnim(ch, b->from) || (b->to[0] != 0 && !ch_CacheAnim(ch, b->to)))
    return 0;
  from = d3_FindAnim((char *)b->from);
  if (b->to[0] != 0)
    to = d3_FindAnim((char *)b->to);
  if (b->fromFrame < 0 || b->fromFrame >= from->nframes || (to != 0 && (b->toFrame < 0 || b->toFrame >= to->nframes)))
    return 0;
  ch_MorphName(ch, name);
  ch_DropMorph(name);
  if (!ch_CreateMorph(mesh, from, &from->frames[b->fromFrame], to, to != 0 ? &to->frames[b->toFrame] : 0,
                      to != 0 ? 0 : mesh, name, b->length))
    return 0;
  memset(&none, 0, sizeof(none));
  if ((s = d3anim_StartAnimAt(&CH_OBJ(ch)->material->surf[0], i, name, none)) == 0)
    ch_DropMorph(name);
  else
    ch_Puppet(ch)->blend = *b;
  return s;
}

static void ch_PutTurn(D3PATH *P, const CHTURNCLOCK *t);

/* the turn's path made again of what the record keeps of it, at the record's clock */
static void ch_PutPath(CHARACTER *ch) {
  const CHANIMATION *a = &ch->anim;
  D3ANIMFLAGS f;
  D3ANIMKEY keys[2];
  D3PATH *P;

  memset(&f, 0, sizeof(f));
  memcpy(&f.b[0], &a->turn.flags, sizeof(a->turn.flags));
  memcpy(&f.b[8], &a->turn.playFlags, sizeof(a->turn.playFlags));
  memset(keys, 0, sizeof(keys));
  keys[0].time = a->turnPath.frames;
  memcpy(&keys[1].rot, &a->turnPath.endRot, sizeof(a->turnPath.endRot));
  if ((P = d3anim_CreatePath(CH_OBJ(ch), f, 2, keys)) == 0)
    return;
  memcpy(&P->pos, &a->turnPath.pos, sizeof(P->pos));
  memcpy(&P->rot, &a->turnPath.rot, sizeof(P->rot));
  ch_PutTurn(P, &a->turn);
  ch_Puppet(ch)->turnAnim = P;
}

void ch_PutAnims(CHARACTER *ch) {
  CHPUPPET *p = ch_Puppet(ch);
  const CHANIMATION *a = &ch->anim;
  D3SURF *surf;
  D3ANIMSLOT *s;
  D3ANIMFLAGS none;
  int i;

  if (!CH_OBJ(ch) || !CH_OBJ(ch)->material)
    return;
  surf = &CH_OBJ(ch)->material->surf[0];
  memset(&none, 0, sizeof(none));
  for (i = 0; i < CH_ANIM_SLOTS; i++) {
    if (i + 1 == a->morph) {
      if ((s = ch_PutBlend(ch, i)) != 0) {
        ch_PutClock(s, &a->slots[i]);
        s->timeout = d3t_SceneIndex(ch_Scene(ch)) ? ch_MorphTimeout : -1;
        p->morph = s;
      }
      continue;
    }
    ch_PutStop(&surf->slots[i], &a->slots[i]);
    if (a->slots[i].name[0] == 0 || !ch_CacheAnim(ch, a->slots[i].name))
      continue;
    if ((s = d3anim_StartAnimAt(surf, i, (char *)a->slots[i].name, none)) == 0)
      continue;
    ch_PutClock(s, &a->slots[i]);
    s->timeout = d3t_SceneIndex(ch_Scene(ch)) ? ch_MotionTimeout : -1;
    if (i + 1 == a->main)
      p->slot = s;
    if (i + 1 == a->sit)
      p->sitSlot = s;
  }
  if (a->turning)
    ch_PutPath(ch);
  if (a->next[0] != 0 && ch_CacheAnim(ch, a->next))
    ch_SetNext(ch, d3_FindAnim((char *)a->next), a->nextLoops);
  if (p->next != 0)
    p->next->refs++;
  d3anim_PoseBones(CH_OBJ(ch));
}

/* the record's clock of slot s of the body's model where the shared code keeps the body's place, else 0 */
static CHANIMCLOCK *ch_Clock(const CHARACTER *ch, const D3ANIMSLOT *s) {
  const D3ANIMSLOT *first;

  if (s == 0 || !ch_PlaceShared(ch) || !CH_OBJ(ch) || !CH_OBJ(ch)->material)
    return 0;
  first = CH_OBJ(ch)->material->surf[0].slots;
  if (s < first || s >= first + CH_ANIM_SLOTS)
    return 0;
  return (CHANIMCLOCK *)&ch->anim.slots[s - first];
}

static unsigned int *ch_ClockWord(CHANIMCLOCK *c, int w) {
  return w == CH_ANIM_LOOPS ? &c->flags : w == CH_ANIM_ROOT ? &c->rootFlags : &c->playFlags;
}

static unsigned int ch_SlotWord(const D3ANIMSLOT *s, int w) {
  unsigned int v;

  memcpy(&v, &s->flags.b[4 * w], sizeof(v));
  return v;
}

static void ch_PutSlotWord(D3ANIMSLOT *s, int w, unsigned int v) { memcpy(&s->flags.b[4 * w], &v, sizeof(v)); }

D3ANIMSLOT *ch_StartAnim(CHARACTER *ch, char *name, D3ANIMFLAGS f, int blendLength) {
  D3ANIMSLOT *s = d3anim_StartAnim(&CH_OBJ(ch)->material->surf[0], name, f);
  CHANIMCLOCK *c = ch_Clock(ch, s);

  if (c != 0) {
    ch_TakeClock(c, s, blendLength != 0);
    anim_StartClock(ch, c, name, blendLength);
    ch_PutClock(s, c);
  }
  return s;
}

/* the record's slots of the animation name lose their name and play bit, as d3_ReleaseTexture releases every slot
   of that name */
static void ch_ReleaseClocks(CHARACTER *ch, const char *name) {
  const D3SURF *surf = &CH_OBJ(ch)->material->surf[0];
  CHANIMCLOCK *c;
  int i;

  for (i = 0; i < CH_ANIM_SLOTS; i++)
    if (surf->slots[i].data && !strcmp(name, surf->slots[i].data->name) && (c = ch_Clock(ch, &surf->slots[i])) != 0) {
      memset(c->name, 0, sizeof(c->name));
      c->playFlags &= ~CH_ANIM_PLAYING;
    }
}

void ch_ReleaseAnim(CHARACTER *ch, const char *name) {
  ch_ReleaseClocks(ch, name);
  d3_ReleaseTexture(&CH_OBJ(ch)->material->surf[0], name);
}

void ch_ReleaseAnims(CHARACTER *ch) {
  const D3SURF *surf = &CH_OBJ(ch)->material->surf[0];
  int i;

  for (i = 0; i < CH_ANIM_SLOTS; i++)
    if (surf->slots[i].data)
      ch_ReleaseAnim(ch, surf->slots[i].data->name);
}

void ch_PlayAnim(CHARACTER *ch, const char *name, int on) {
  D3SURF *surf = &CH_OBJ(ch)->material->surf[0];
  CHANIMCLOCK *c;
  int i;

  for (i = 0; i < CH_ANIM_SLOTS; i++)
    if (surf->slots[i].data && !strcmp(name, surf->slots[i].data->name) && (c = ch_Clock(ch, &surf->slots[i])) != 0)
      c->playFlags = on ? c->playFlags | CH_ANIM_PLAYING : c->playFlags & ~CH_ANIM_PLAYING;
  if (on)
    d3anim_PlayAnim(surf, (char *)name, 1);
  else
    d3anim_PauseAnim(surf, (char *)name);
}

unsigned int ch_AnimWord(const CHARACTER *ch, const D3ANIMSLOT *s, int w) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  return c != 0 ? *ch_ClockWord(c, w) : ch_SlotWord(s, w);
}

void ch_SetAnimWord(CHARACTER *ch, D3ANIMSLOT *s, int w, unsigned int clear, unsigned int set) {
  CHANIMCLOCK *c = ch_Clock(ch, s);
  unsigned int *v;

  if (c == 0) {
    ch_PutSlotWord(s, w, (ch_SlotWord(s, w) & ~clear) | set);
    return;
  }
  v = ch_ClockWord(c, w);
  *v = (*v & ~clear) | set;
  ch_PutSlotWord(s, w, *v);
}

int ch_AnimFrame(const CHARACTER *ch, const D3ANIMSLOT *s) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  return c != 0 ? c->frame : s->frame;
}

float ch_AnimRadius(const CHARACTER *ch, const D3ANIMSLOT *s) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  return c != 0 ? c->stopRadius : s->stopRadius;
}

void ch_SetAnimSpeed(CHARACTER *ch, D3ANIMSLOT *s, float speed) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  if (c != 0)
    c->speed = speed;
  s->speed = speed;
}

void ch_SetAnimStop(CHARACTER *ch, D3ANIMSLOT *s, float x, float y, float z) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  if (c != 0) {
    c->stopPos.x = x;
    c->stopPos.y = y;
    c->stopPos.z = z;
  }
  s->stopPos.x = x;
  s->stopPos.y = y;
  s->stopPos.z = z;
}

void ch_SetAnimRadius(CHARACTER *ch, D3ANIMSLOT *s, float radius) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  if (c != 0)
    c->stopRadius = radius;
  s->stopRadius = radius;
}

void ch_PutAnimFrame(CHARACTER *ch, D3ANIMSLOT *s, int frame, int nextFrame) {
  CHANIMCLOCK *c = ch_Clock(ch, s);

  if (c != 0) {
    c->frame = frame;
    c->nextFrame = nextFrame;
  }
  s->frame = frame;
  s->nextFrame = nextFrame;
}

void ch_SetAnimFrame(CHARACTER *ch, D3ANIMSLOT *s, int frame) {
  CHANIMCLOCK *c = ch_Clock(ch, s);
  const D3ANIMDATA *data;
  D3ANIMFLAGS f;
  int w;

  if (c == 0) {
    d3anim_SetFrame(CH_OBJ(ch), s, frame);
    return;
  }
  if (s == 0 || (data = s->data) == 0)
    return;
  for (w = CH_ANIM_LOOPS; w <= CH_ANIM_PLAY; w++)
    memcpy(&f.b[4 * w], ch_ClockWord(c, w), sizeof(unsigned int));
  if (frame >= data->last)
    frame = data->last - 1;
  if (frame < 0)
    frame = data->last - 1;
  c->subFrame = frame + 1 >= data->last ? data->frames[frame].count - 1 : 0;
  c->frame = frame;
  c->nextFrame = d3anim_NextFrame(f, frame, data->first, data->last, data->nframes);
  s->subFrame = c->subFrame;
  s->frame = c->frame;
  s->nextFrame = c->nextFrame;
  d3_UpdateObject(CH_OBJ(ch), 1);
}

void ch_SetNext(CHARACTER *ch, D3ANIMDATA *next, int loops) {
  ch_Puppet(ch)->next = next;
  ch_Puppet(ch)->nextloops = next != 0 ? (signed char)loops : 0;
  if (!ch_PlaceShared(ch) || !CH_OBJ(ch) || !CH_OBJ(ch)->material)
    return;
  memset(ch->anim.next, 0, sizeof(ch->anim.next));
  ch->anim.nextLoops = ch_Puppet(ch)->nextloops;
  if (next != 0)
    strncpy(ch->anim.next, next->name, sizeof(ch->anim.next) - 1);
}

/* the engine object of the body ctx follows its move or turn, to draw it */
void ch_BodyMoved(void *ctx) {
  CHARACTER *ch = ctx;

  d3_SetObjectPos(CH_OBJ(ch), d3_WorldVec(&ch->pos));
}

void ch_BodyTurned(void *ctx) {
  CHARACTER *ch = ctx;

  d3_SetObjectRot(CH_OBJ(ch), d3_WorldVec(&ch->rot));
}

void ch_TurnEndTangents(void *ctx) { d3path_FlattenEnd(ctx); }

void ch_TurnTangents(void *ctx) {
  D3PATH *P = ctx;

  d3path_Tangents(&P->keys[P->nkeys - 1], P->keys, &P->keys[1]);
}

/* the record's turn of the body where the shared code keeps its animations, else 0 */
static CHTURNCLOCK *ch_TurnClock(CHARACTER *ch) {
  return ch_PlaceShared(ch) && CH_OBJ(ch) && CH_OBJ(ch)->material ? &ch->anim.turn : 0;
}

static void ch_NoTurn(CHARACTER *ch) {
  ch->anim.turning = 0;
  memset(&ch->anim.turn, 0, sizeof(ch->anim.turn));
  memset(&ch->anim.turnPath, 0, sizeof(ch->anim.turnPath));
}

/* the clock into the engine's path, which places the body by it */
static void ch_PutTurn(D3PATH *P, const CHTURNCLOCK *t) {
  P->key = t->key;
  P->next = t->next;
  P->time = t->time;
  P->frameTime = t->frameTime;
  P->fadeEnd = t->speed;
  memcpy(&P->flags.b[0], &t->flags, sizeof(t->flags));
  memcpy(&P->flags.b[8], &t->playFlags, sizeof(t->playFlags));
}

D3PATH *ch_StartTurn(CHARACTER *ch, D3ANIMFLAGS f, D3ANIMKEY *keys) {
  CHTURNCLOCK *t = ch_TurnClock(ch);
  D3ANIMFLAGS g = f;
  D3PATH *P;

  if (t != 0) {
    /* d3anim_CreatePath's start of a path of 2 keys, whose last key's time is the first's, in ticks */
    g.b[1] &= ~0x20;
    g.b[8] = (g.b[8] & ~0x20) | 0x10;
    memset(t, 0, sizeof(*t));
    memcpy(&t->flags, &g.b[0], sizeof(t->flags));
    memcpy(&t->playFlags, &g.b[8], sizeof(t->playFlags));
    t->speed = 1.0f;
    if (g.b[1] & 2) {
      t->key = 1;
      t->time = keys[0].time * 3 - 1;
      t->next = d3anim_NextFrame(g, 1, 0, 1, 1);
    } else
      t->next = 1;
    ch->anim.turning = 1;
  }
  P = d3anim_CreatePath(CH_OBJ(ch), f, 2, keys);
  if (t != 0 && P != 0) {
    ch_PutTurn(P, t);
    ch_TakePath(&ch->anim.turnPath, P);
  } else if (t != 0)
    ch_NoTurn(ch);
  return P;
}

void ch_EndTurn(CHARACTER *ch) {
  if (ch_TurnClock(ch) != 0)
    ch_NoTurn(ch);
  d3anim_FreePath(CH_OBJ(ch));
  ch_Puppet(ch)->turnAnim = 0;
}

int ch_TurnEnded(CHARACTER *ch) {
  const CHTURNCLOCK *t = ch_TurnClock(ch);

  return t != 0 ? (t->flags >> 8 & 0x20) != 0 : (ch_Puppet(ch)->turnAnim->flags.b[1] & 0x20) != 0;
}

/* d3anim_TurnStep: the path of the body's model, its turn, stepped in its record after the engine placed the model
   by it */
static int ch_StepTurn(D3OBJECT *obj, float dt) {
  CHARACTER *ch = obj->clockOwner;
  D3PATH *P = obj->path;
  int r;

  r = anim_StepTurn(&ch->anim.turn, &P->keys[0].time, sizeof(D3PATHKEY), P->nkeys, dt, P);
  ch_PutTurn(P, &ch->anim.turn);
  /* the engine frees the path, which has no hold */
  if (r == 1)
    ch_NoTurn(ch);
  return r;
}

/* the animation slot s of the body's model plays, by which its clock has its shape (animclock.h): 0 the body's morph */
static const char *ch_ClockAnim(const CHARACTER *ch, const D3ANIMSLOT *s) {
  return s == ch_Puppet(ch)->morph ? 0 : s->data->name;
}

/* d3anim_ClockStep: slot j of the body's model stepped in its record, its root motion onto the body */
static int ch_StepClock(D3OBJECT *obj, int j, unsigned int now, unsigned int dt, int *endFrame) {
  CHARACTER *ch = obj->clockOwner;
  D3ANIMSLOT *s = &obj->material->surf[0].slots[j];
  CHANIMCLOCK *c = &ch->anim.slots[j];
  int r;

  r = anim_StepClock(ch, c, ch_ClockAnim(ch, s), now, dt, endFrame, ch);
  ch_PutClock(s, c);
  /* the engine's step releases the slot next, which has no hold */
  if (r == 1)
    ch_ReleaseClocks(ch, s->data->name);
  return r;
}

/* d3anim_ClockEnd: the ended animation of slot j moves the body's root to endFrame, where it is not relative */
static void ch_EndClock(D3OBJECT *obj, int j, int endFrame) {
  CHARACTER *ch = obj->clockOwner;

  anim_EndClock(ch, &ch->anim.slots[j], ch_ClockAnim(ch, &obj->material->surf[0].slots[j]), endFrame, ch);
}

/* d3anim_PlaceBody: the body's turn places it (its angles with rot), and its engine object follows */
static void ch_PlaceBody(D3OBJECT *obj, const D3VECTOR *v, int rot) {
  CHARACTER *ch = obj->clockOwner;

  if (rot) {
    ch->rot = d3_ToWorldVec(v);
    d3_SetObjectRot(obj, d3_WorldVec(&ch->rot));
  } else {
    ch->pos = d3_ToWorldVec(v);
    d3_SetObjectPos(obj, d3_WorldVec(&ch->pos));
  }
}

const CHARACTER *ch_ModelApart(void) {
  const CHARACTER *ch;
  const D3OBJECT *o;
  D3MATRIX m;
  int i;

  for (i = 0; i < CH_SHARED_MAX; i++) {
    if ((ch = ch_Listed(i)) == 0 || (o = CH_OBJ(ch)) == 0 || !ch_PlaceShared(ch))
      continue;
    d3_MatFromAngles(&o->rotation, &m);
    if (memcmp(&ch->pos, &o->pos, sizeof(ch->pos)) || memcmp(&ch->rot, &o->rotation, sizeof(ch->rot)) ||
        memcmp(&m._11, &o->matrix._11, 3 * sizeof(float)) || memcmp(&m._21, &o->matrix._21, 3 * sizeof(float)) ||
        memcmp(&m._31, &o->matrix._31, 3 * sizeof(float)) || o->posOffset.x != 0 || o->posOffset.y != 0 ||
        o->posOffset.z != 0)
      return ch;
  }
  return 0;
}

/* an animation as the engine's cache holds it */
static void ch_Cached(const D3ANIMDATA *data, ANIMCACHED *d) {
  d->times = &data->frames[0].time;
  d->counts = &data->frames[0].count;
  d->moves = (const WVECTOR *)&data->frames[0].move;
  d->turns = (const WVECTOR *)&data->frames[0].turn;
  d->stride = sizeof(D3ANIMFRAME);
  d->first = data->first;
  d->last = data->last;
  d->nframes = data->nframes;
  d->relative = data->relative;
}

const CHARACTER *ch_ShapeApart(const char **what) {
  const CHARACTER *ch;
  const D3ANIMSLOT *s;
  const D3ANIMDATA *next;
  ANIMCACHED d;
  unsigned char mine;
  int i, j;

  for (i = 0; i < CH_SHARED_MAX; i++) {
    if ((ch = ch_Listed(i)) == 0 || !CH_OBJ(ch) || !CH_OBJ(ch)->material || !ch_PlaceShared(ch))
      continue;
    mine = ch_ClockSlots(ch);
    for (j = 0; j < CH_ANIM_SLOTS; j++) {
      s = &CH_OBJ(ch)->material->surf[0].slots[j];
      if (!(mine >> j & 1) || s->data == 0)
        continue;
      ch_Cached(s->data, &d);
      if ((*what = anim_ShapeApart(ch, ch_ClockAnim(ch, s), &d)) != 0)
        return ch;
    }
    if ((next = ch_Puppet(ch)->next) != 0) {
      ch_Cached(next, &d);
      if ((*what = anim_ShapeApart(ch, next->name, &d)) != 0)
        return ch;
    }
  }
  return 0;
}

void ch_MarkClocks(int on) {
  CHARACTER *ch;
  int i;

  d3anim_ClockStep = ch_StepClock;
  d3anim_ClockEnd = ch_EndClock;
  d3anim_TurnStep = ch_StepTurn;
  d3anim_PlaceBody = ch_PlaceBody;
  if (on)
    ch_KeepAnims();
  for (i = 0; i < CH_SHARED_MAX; i++)
    if ((ch = ch_Listed(i)) != 0 && CH_OBJ(ch) && CH_OBJ(ch)->material) {
      CH_OBJ(ch)->clockOwner = on && ch_PlaceShared(ch) ? ch : 0;
      CH_OBJ(ch)->clockSlots = CH_OBJ(ch)->clockOwner ? ch_ClockSlots(ch) : 0;
    }
}

static D3OBJECT **ch_Hand(CHARACTER *ch, int i) {
  return i == 0 ? &ch_Puppet(ch)->leftHand : i == 1 ? &ch_Puppet(ch)->rightHand : &ch_Puppet(ch)->headObject;
}

const char *ch_SharedRightHand(const CHARACTER *ch) {
  return ch->hands[1];
}

static CHACTION *ch_ListHead(CHARACTER *ch, int list) {
  if (list == CH_LIST_PRES)
    return ch_Puppet(ch)->pres;
  if (list == CH_LIST_PARKED)
    return ch_Puppet(ch)->parked;
  return ch_Head(ch);
}

static void ch_SetListHead(CHARACTER *ch, int list, CHACTION *a) {
  if (list == CH_LIST_PRES)
    ch_Puppet(ch)->pres = a;
  else if (list == CH_LIST_PARKED)
    ch_Puppet(ch)->parked = a;
  else
    ch_SetHead(ch, a);
}

/* the action ch_Update runs on the body: the shared one, else its presentation's */
static CHACTION *ch_Running(CHARACTER *ch) { return CH_ACTIONS(ch) ? CH_ACTIONS(ch) : ch_Puppet(ch)->pres; }

static void ch_Unlink(CHACTION *a) {
  if (ch_ActPrev(a))
    ch_SetActNext(ch_ActPrev(a), ch_ActNext(a));
  else if (ch_ActBody(a))
    ch_SetListHead(ch_ActBody(a), a->queue, ch_ActNext(a));
  if (ch_ActNext(a))
    ch_SetActPrev(ch_ActNext(a), ch_ActPrev(a));
  ch_SetActPrev(a, 0);
  ch_SetActNext(a, 0);
}

static void ch_Append(CHARACTER *ch, int list, CHACTION *a) {
  CHACTION *head = ch_ListHead(ch, list), *p;

  ch_SetActBody(a, ch);
  a->queue = list;
  ch_SetActNext(a, 0);
  ch_SetActPrev(a, 0);
  if (!head) {
    ch_SetListHead(ch, list, a);
    return;
  }
  for (p = head; ch_ActNext(p); p = ch_ActNext(p))
    ;
  ch_SetActNext(p, a);
  ch_SetActPrev(a, p);
}

static void ch_FreeList(CHARACTER *ch, int list) {
  CHACTION *a;

  while ((a = ch_ListHead(ch, list))) {
    if ((a->type == '-' || a->type == 0x3a) && CH_WALK_PATH(a))
      ch_DropWalkPath(a);
    ch_RemoveAction(a);
  }
}

/* the scene changes of the shared queue before the action before (all of them for 0); *scene gets the body's
   scene at that point */
static int ch_MovesBefore(CHARACTER *ch, CHACTION *before, int *scene) {
  CHACTION *p;
  int n = 0;

  *scene = d3t_SceneIndex(ch_Scene(ch));
  for (p = CH_ACTIONS(ch); p && p != before; p = ch_ActNext(p))
    if (p->type == 0x33) {
      n++;
      *scene = ch_SceneSlot(p->move.scene);
    } else if (p->type == 0x34) {
      n++;
      *scene = ch_SceneSlot(p->gate.scene);
    }
  return n;
}

/* a walk of the shared code inside a building: parked (CH_LIST_PARKED) where the scene is loaded and the walk could
   be shown, dropped else; never in the shared queue */
static int ch_ParksWalk(const CHARACTER *ch, unsigned int type, int scene) {
  return (type == 0x2d || type == 0x3a) && !CH_LOCAL(ch) && !ch_Flag(ch, CH_FIGHT_BODY) && ch_IsInterior(scene);
}

static CHACTION *ch_Park(CHARACTER *ch, CHACTION *before, unsigned int type, const int *args) {
  CHACTION *a;
  int scene, moves;

  if (type != 0x2d || d3_Scenes_afa5[args[2]].dirty)
    return 0;
  moves = ch_MovesBefore(ch, before, &scene);
  if (scene != args[2] || !(a = ch_GetFreePresEntry()))
    return 0;
  memset(a, 0, sizeof(*a));
  CH_STEP_FRAME(a) = 0;
  CH_SOUND_MUTED(a) = 0;
  a->inUse = 1;
  a->type = type;
  a->queuedArgs[0] = args[0];
  a->queuedArgs[1] = args[1];
  a->queuedArgs[2] = args[2];
  a->movesAhead = moves > 255 ? 255 : moves;
  a->presScene = args[2];
  ch_Append(ch, CH_LIST_PARKED, a);
  return a;
}

int ch_ActionList(const CHARACTER *ch) { return ch_Routed(ch) ? CH_LIST_PRES : CH_LIST_SHARED; }

int ch_ParksWalkOf(const CHARACTER *ch, unsigned int type, const int *args) {
  return ch_ParksWalk(ch, type, args[2]);
}

CHACTION *ch_ParkWalk(CHARACTER *ch, unsigned int type, const int *args) { return ch_Park(ch, 0, type, args); }

int ch_SharedInBuilding(const CHACTION *a) { return a->queue == CH_LIST_SHARED && ch_SharedInterior(ch_ActBody(a)); }

/* an action shows or hides its body: the shared queue's the body's visibility, the presentation's its drawing only */
void ch_ActShow(const CHACTION *a, int show) {
  if (a->queue == CH_LIST_SHARED)
    ch_SetVisible(ch_ActBody(a), show);
  else
    ch_Show(ch_ActBody(a), show);
}

CHACTION *ch_NewActionIn(CHARACTER *ch, int list) {
  CHACTION *a = list != CH_LIST_SHARED || CH_LOCAL(ch) ? ch_GetFreePresEntry() : ch_GetFreeQueueEntry();

  if (!a) {
    err_Message("ch_InsertAction(): Could not ch_GetFreeQueueEntry()");
    return 0;
  }
  memset(a, 0, sizeof(*a));
  CH_STEP_FRAME(a) = 0;
  CH_SOUND_MUTED(a) = 0;
  ch_Append(ch, list, a);
  if (list == CH_LIST_PRES)
    a->presScene = d3t_SceneIndex(ch_Scene(ch));
  ch_CheckQueue(ch, a);
  return a;
}

static void ch_StillNamed(const char *section, unsigned int offset) {
  netsum_Trace("ch: a body made local is still named at %s+0x%x", section, offset);
}

/* the body *ref becomes this machine's own (CH_LOCAL): its record moves to a slot after the shared ones
   (ch_Alloc), *ref and the names of it that ch keeps follow, and its actions move into the presentation's pool, a
   walk's path kept. Without a free local slot it stays where it is. A debug build traces a name of its old record
   left in the exe's data (crash.h crash_FindWord) */
void ch_MakeLocal(CHARACTER **ref) {
  CHARACTER *old = *ref, *ch;
  CHACTION *a, *b, *next;
  unsigned int from, to;
  unsigned short g;
  int i, k;

  if (CH_LOCAL(old))
    return;
  for (i = CH_SHARED_MAX; i < CH_MAX && ch_Listed(i); i++)
    ;
  if (i == CH_MAX)
    return;
  ch = ch_BodyAt(i);
  g = ch->generation;
  *ch = *old;
  ch->generation = g;
  ch_Puppets[i] = *ch_Puppet(old);
  from = ch_BodyRef(old);
  old->id = -1;
  ch_BodyRetire(old);
  ch->id = i;
  *ref = ch;
  to = ch_BodyRef(ch);
  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) != 0)
      for (k = 0; k < 16; k++) {
        if (ch_Listed(i)->walk.contacts[k].body == from)
          ch_Listed(i)->walk.contacts[k].body = to;
        if (ch_Puppet(ch_Listed(i))->walk.contacts[k].body == from)
          ch_Puppet(ch_Listed(i))->walk.contacts[k].body = to;
      }
  for (k = 0; k < 16; k++)
    if (ch_Fades[k].ch == old)
      ch_Fades[k].ch = ch;
  for (a = ch_Puppet(ch)->pres; a; a = ch_ActNext(a))
    ch_SetActBody(a, ch);
  for (a = ch_Puppet(ch)->parked; a; a = ch_ActNext(a))
    ch_SetActBody(a, ch);
  a = CH_ACTIONS(ch);
  ch_SetHead(ch, 0);
  for (; a; a = next) {
    next = ch_ActNext(a);
    if ((b = ch_GetFreePresEntry()) != 0) {
      *b = *a;
      if (ch_HoldsPath(b))
        b->walk.path = WORLD_REF_NONE;
      if (CH_WALK_PATH(a) != 0 && ch_TakeWalkPath(b) != 0)
        memcpy(CH_WALK_PATH(b), CH_WALK_PATH(a), CH_PATH_CELLS * sizeof(CHPATHPT));
      ch_DropWalkPath(a);
      CH_ACTION_OBJECT(b) = CH_ACTION_OBJECT(a);
      CH_STEP_FRAME(b) = CH_STEP_FRAME(a);
      CH_SOUND_MUTED(b) = CH_SOUND_MUTED(a);
      ch_Append(ch, CH_LIST_SHARED, b);
    } else
      ch_DropWalkPath(a);
    CH_ACTION_OBJECT(a) = 0;
    CH_STEP_FRAME(a) = 0;
    CH_SOUND_MUTED(a) = 0;
    memset(a, 0, sizeof(*a));
  }
  crash_FindWord((unsigned int)old, old, sizeof(*old), ch_StillNamed);
}

/* 0x4047a0, unlinks the action from its character's queue and frees it */

int ch_RemoveAction(CHACTION *a) {
  CHACTION *prev, *next;

  if (!a)
    return 0;
  if (!ch_ActNext(a) && ch_ActBody(a) && a == ch_ListHead(ch_ActBody(a), a->queue)) {
    ch_SetListHead(ch_ActBody(a), a->queue, 0);
  } else {
    prev = ch_ActPrev(a);
    if (prev)
      ch_SetActNext(prev, ch_ActNext(a));
    next = ch_ActNext(a);
    if (next)
      ch_SetActPrev(next, prev);
    if (!prev && ch_ActBody(a))
      ch_SetListHead(ch_ActBody(a), a->queue, next);
  }
  ch_DropWalkPath(a);
  CH_ACTION_OBJECT(a) = 0;
  CH_STEP_FRAME(a) = 0;
  CH_SOUND_MUTED(a) = 0;
  memset(a, 0, sizeof(*a));
  return 1;
}
/* 0x404810, removes every action of the character's queue, freeing the path of a walk action. The port's: and its
   presentation's */

int ch_ClearActions(CHARACTER *ch) {
  CHACTION *a;

  while ((a = CH_ACTIONS(ch))) {
    if (a->type == '-' && CH_WALK_PATH(a))
      ch_DropWalkPath(a);
    ch_RemoveAction(a);
  }
  ch_FreeList(ch, CH_LIST_PRES);
  ch_FreeList(ch, CH_LIST_PARKED);
  return 1;
}
/* 0x404860, consistency checks of the queue */

void ch_CheckQueue(CHARACTER *ch, CHACTION *a) {
  /* clang-format off */
    CHACTION *p;

    if (a != ch_ListHead(ch, a->queue)) {
        if (!ch_ActPrev(a))
            __debugbreak();
        if (ch_ActNext(a) && ch_ActPrev(ch_ActNext(a)) != a)
            __debugbreak();
    }
    for (p = ch_ListHead(ch, a->queue); p; p = ch_ActNext(p))
        if (ch_ActNext(p) && ch_ActBody(ch_ActNext(p)) != ch)
            __debugbreak();
  /* clang-format on */
}
/* 0x4048b0, queues action type before the action "before"; the action's arguments follow. The port's: in before's
   queue and pool; a shared walk inside a building is parked */

CHACTION *ch_InsertAction(CHARACTER *ch, CHACTION *before, unsigned int type,
                          ...) {
  int arg0;
  CHACTION *a, *prev;
  int i;
  int v[0x30];
  va_list args;

  if (!before)
    return 0;
  if (!ch_ActDefinitionsTbl[type].func) {
    arg0 = type;
    type = 0;
  }
  va_start(args, type);
  for (i = 0; i < ch_ActDefinitionsTbl[type].nargs; i++)
    v[i] = va_arg(args, int);
  va_end(args);
  if (before->queue == CH_LIST_SHARED && type == 0x2d && ch_ParksWalk(ch, type, v[2]))
    return ch_Park(ch, before, type, v);
  a = before->queue != CH_LIST_SHARED || ch_InPresPool(before) ? ch_GetFreePresEntry() : ch_GetFreeQueueEntry();
  if (!a) {
    err_Message("ch_InsertAction(): Could not ch_GetFreeQueueEntry()");
    return 0;
  }
  CH_STEP_FRAME(a) = 0;
  CH_SOUND_MUTED(a) = 0;
  a->queue = before->queue;
  a->presScene = before->presScene;
  prev = ch_ActPrev(before);
  ch_SetActPrev(before, a);
  ch_SetActPrev(a, prev);
  ch_SetActNext(a, before);
  if (prev)
    ch_SetActNext(prev, a);
  else
    ch_SetListHead(ch_ActBody(before), before->queue, a);
  a->inUse = 1;
  ch_SetActBody(a, ch);
  a->type = type;
  a->count = 0;
  for (i = 0; i < ch_ActDefinitionsTbl[a->type].nargs; i++)
    a->queuedArgs[i] = v[i];
  if (type == 0x33) {
    if ((!a->queuedArgs[0] && a->queuedArgs[1] != -1) || (a->queuedArgs[0] && a->queuedArgs[1] == -1)) {
      err_Message("ch_InsertAction(): move2universe: invalid combination of "
                  "ids and universeindex");
      ch_RemoveAction(a);
      return 0;
    }
  } else if (type == 0x2d) {
    if (a->queuedArgs[0] < 0 || a->queuedArgs[0] > 256 || a->queuedArgs[1] < 0 ||
        a->queuedArgs[1] > 256 || a->queuedArgs[2] < 0 || a->queuedArgs[2] > 64 ||
        d3_Scenes_afa5[a->queuedArgs[2]].dirty) {
      ch_RemoveAction(a);
      return 0;
    }
    if (ch_Scene(ch)->hmap && (a->queuedArgs[0] > d3_Scenes_afa5[a->queuedArgs[2]].mapSize ||
                            a->queuedArgs[1] > d3_Scenes_afa5[a->queuedArgs[2]].mapSize)) {
      ch_RemoveAction(before);
      return 0;
    }
  } else if (type == 0)
    a->queuedArgs[0] = arg0;
  ch_KeyQueuedScene(a);
  a->started = 0;
  ch_CheckQueue(ch, a);
  return a;
}
/* 0x404a80, puts the character on the ground (force: also when the ground type is 0 or 0xd); returns the ground
   type (0: none) */

int ch_PlaceOnGround(CHARACTER *ch, int force) {
  D3SM *h;
  D3VECTOR4 pos;
  int x, z;
  float y;
  int type;

  h = ch_GetHMap(ch);
  type = 0;
  if (h) {
    pos.x = ch_Pos(ch)->x;
    pos.y = ch_Pos(ch)->y;
    pos.z = ch_Pos(ch)->z;
    if (d3_GetHeightAt(h, &pos.v, &x, &z, &y)) {
      type = h->entries[h->size * z + x].type;
      if (force || (type != 0 && type != 0xd)) {
        if (ch_Scene(ch)->map)
          map_Pick(ch_Scene(ch)->map, &pos.v, CH_GROUND_LOD, &x, &z, &y);
        if (!d3t_SceneIndex(ch_Scene(ch)))
          pos.y = y + 3.0f;
        else
          pos.y = y;
        ch_MoveBody(ch, &pos.v);
      }
    }
  }
  return type;
}
/* 0x404b90, runs the first action of the queue */

static void ch_RunAction(CHARACTER *ch, CHACTION *a) {
  D3ANIMSLOT *s;

  if (a && ch_ActBody(a) && a->inUse) {
    ch_ActDefinitionsTbl[a->type].func(a);
    a->count++;
    if (a->callback && (s = ch_Puppet(ch)->slot) && !ch_Puppet(ch)->next &&
        CH_FRAME(ch) != (int)(ch_AnimWord(ch, s, CH_ANIM_LOOPS) & 0xff) && ch_AnimFrame(ch, s) >= a->callbackFrame) {
      cm_FightActionCB(a);
      CH_FRAME(ch) = (unsigned char)ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS);
    }
  }
}

int ch_UpdateAction(CHARACTER *ch) {
  CHACTION *a;
  D3ANIMSLOT *s;

  if (!CH_ACTIONS(ch))
    return 0;
  a = CH_ACTIONS(ch);
  if (a && ch_ActBody(a) && a->inUse) {
    ch_ActDefinitionsTbl[a->type].func(a);
    a->count++;
    if (a->callback && (s = ch_Puppet(ch)->slot) && !ch_Puppet(ch)->next &&
        CH_FRAME(ch) != (int)(ch_AnimWord(ch, s, CH_ANIM_LOOPS) & 0xff) && ch_AnimFrame(ch, s) >= a->callbackFrame) {
      cm_FightActionCB(a);
      CH_FRAME(ch) = (unsigned char)ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS);
    }
  }
  return 1;
}
/* 0x404c20, pauses (pause non-zero) or resumes the character's current animation slot */

void ch_PauseAnim(CHARACTER *ch, int pause) {
  if (CH_ACTIONS(ch) && ch_Puppet(ch)->slot) {
    if (pause) {
      ch_PlayAnim(ch, ch_Puppet(ch)->slot->data->name, 0);
      ch_SetFlag(ch, CH_PAUSED, 1);
    } else {
      ch_PlayAnim(ch, ch_Puppet(ch)->slot->data->name, 1);
      ch_SetFlag(ch, CH_PAUSED, 0);
    }
  }
}
/* 0x404c80, camera position and angles for view 0..3 relative to the character */

void ch_GetCamera(CHARACTER *ch, int view, D3VECTOR4 *pos, D3VECTOR *rot) {
  if (!ch)
    return;
  switch (view) {
  case 0:
    pos->x = -3.0f;
    pos->y = 63.0f;
    pos->z = 36.0f;
    rot->y = 3.1415927f;
    rot->x = 0.0f;
    rot->z = 0.0f;
    break;
  case 1:
    pos->x = -10.0f;
    pos->y = 63.0f;
    pos->z = -14.0f;
    rot->x = 0.08726647f;
    rot->y = 0.0f;
    rot->z = 0.0f;
    break;
  case 2:
    pos->x = 10.0f;
    pos->y = 63.0f;
    pos->z = -14.0f;
    rot->x = 0.08726647f;
    rot->y = 0.0f;
    rot->z = 0.0f;
    break;
  case 3:
    pos->x = 0.0f;
    pos->y = 65.0f;
    pos->z = 0.0f;
    rot->y = 0.0f;
    rot->x = 0.0f;
    rot->z = 0.0f;
    break;
  }
  /* the camera follows the body as this machine shows it */
  if ((ch_Puppet(ch)->presOn ? ch_Puppet(ch)->presFlags : ch->flags) & CH_SITTING)
    pos->y -= 15.0;
  d3_LocalToWorld(CH_OBJ(ch), &pos->v, &pos->v);
  rot->x += CH_OBJ(ch)->rotation.x;
  rot->y += CH_OBJ(ch)->rotation.y;
  rot->z += CH_OBJ(ch)->rotation.z;
}
/* 0x404d80, puts d3_pCamera at the character's view 0..3 (ch_GetCamera) */

void ch_SetCamera(CHARACTER *ch, int view) {
  D3VECTOR rot;
  D3VECTOR4 pos;

  ch_GetCamera(ch, view, &pos, &rot);
  d3_SetObjectRot(d3_pCamera, &rot);
  d3_SetObjectPos(d3_pCamera, &pos.v);
}
/* 0x404dd0, moves d3_pCamera over time to the character's view 0..3 (ch_GetCamera) */

void ch_MoveCamera(CHARACTER *ch, int view, int time) {
  D3VECTOR rot;
  D3VECTOR4 pos;

  if (ch) {
    ch_GetCamera(ch, view, &pos, &rot);
    d3anim_FreePath(d3_pCamera);
    d3t_CamMoving = 0;
    d3t_CamMove = 0;
    d3t_PlaceObjectV(d3_pCamera, &pos.v, &rot, time, 0x28);
  }
}
/* 0x404e40, a random number in 0..n-1 (0 when n is 0), the pick of ch_FindDummy */

int ch_Random(unsigned short n) {
  int r = 0;

  if (n)
    r = rand() % n;
  return r;
}
/* the port's: the map whose ground ch_arGround1 holds, ch_Saved1's when it was saved */
static D3SM *ch_Saved1Map;

/* 0x404e60, saves the ground types of a scene's height map. The port's: of any scene's but the town's and a fight's,
   into ch_arGround1, for the walks in it (ch_SetGroundDiamond); the original's was the shown scene's only
   (d3_DefaultScene, saved when this machine showed another scene, ch_Update), and a walk in another scene marked no
   ground around the bodies it met */

void ch_SaveGround(struct D3SM *hmap) {
  D3SM *h = hmap;
  int *buf;
  int i, j;

  if (d3_Scenes_afa5[0].hmap == hmap)
    buf = ch_arGround0;
  else if (cm_FightGround(hmap) != 0)
    return; /* the port's: a fight's, saved once as built (cmfight.c) */
  else {
    for (i = 0; i < D3_MAX_SCENES && d3_Scenes_afa5[i].hmap != hmap; i++)
      ;
    if (i == D3_MAX_SCENES || !hmap)
      return;
    ch_Saved1 = &d3_Scenes_afa5[i];
    ch_Saved1Map = hmap;
    buf = ch_arGround1;
  }
  for (i = 0; i < h->size; i++)
    for (j = 0; j < h->size; j++)
      buf[h->size * j + i] = h->entries[h->size * j + i].type;
}
/* the port's: the town's ground types as its height map was last built (f3init.c init_PrepareTownScene, cm.c
   CMSYS_REBUILD_HMAP), which ch_RestoreGround writes back after each path search. The original saved them again
   whenever the shown scene changed (ch_Update): a machine that showed an interior, a cutscene or a fight took the
   town's map as it then stood, the others kept their older save (the one taken while the town loads comes before
   init_PrepareTownScene's build), and their restores wrote the older ground into the town's map, so the walks
   parted */
void ch_SaveTownGround(void) {
  if (d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap) {
    ch_SaveGround(d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap);
    ch_Saved0 = &d3_Scenes_afa5[D3_DEFAULT_SCENE];
    cachecheck_TownBuilt();
  }
}

/* the town's ground as a load put the saved map (ls.c ls_PutTownGround), which its check takes as built */
void ch_TakeTownGround(void) {
  if (d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap) {
    ch_SaveGround(d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap);
    ch_Saved0 = &d3_Scenes_afa5[D3_DEFAULT_SCENE];
    cachecheck_TownLoaded();
  }
}
/* 0x404ed0, writes the saved ground types of the changed rectangle back into the height map */

void ch_RestoreGround(struct D3SM *hmap) {
  D3SM *h = hmap;
  int *buf;
  int i, j;

  if (d3_Scenes_afa5[0].hmap == hmap)
    buf = ch_arGround0;
  else if ((buf = cm_FightGround(hmap)) != 0)
    ;
  else if (hmap && ch_Saved1Map == hmap && ch_Saved1 && ch_Saved1->hmap == hmap)
    buf = ch_arGround1;
  else
    return;
  ch_DirtyX0 = max(0, ch_DirtyX0);
  if (h->size < ch_DirtyX1)
    ch_DirtyX1 = h->size;
  ch_DirtyZ0 = max(0, ch_DirtyZ0);
  if (h->size < ch_DirtyZ1)
    ch_DirtyZ1 = h->size;
  for (i = ch_DirtyX0; i < ch_DirtyX1; i++)
    for (j = ch_DirtyZ0; j < ch_DirtyZ1; j++)
      h->entries[h->size * j + i].type = buf[h->size * j + i];
  ch_DirtyX0 = h->size;
  ch_DirtyX1 = 0;
  ch_DirtyZ0 = h->size;
  ch_DirtyZ1 = 0;
}
/* 0x404fc0, sets the ground type of a diamond of radius r around (x, z) */

int ch_SetGroundDiamond(int x, int z, unsigned char scene, int type, int r) {
  D3SM *h;
  int i = 0;
  int d, xx, zz, x1, z1;

  h = d3_Scenes_afa5[scene].hmap;
  if (!h)
    return 0;
  /* the port's: any scene's map, whose ground is saved before its first mark (ch_SaveGround); the original's map
     check was the shown scene's (d3_DefaultScene) */
  if (d3_Scenes_afa5[0].hmap != h && cm_FightGround(h) == 0 &&
      (ch_Saved1Map != h || ch_Saved1 != &d3_Scenes_afa5[scene]))
    ch_SaveGround(h);
  for (; i < h->size; i++) {
    if (i >= r)
      break;
    z1 = min(h->size - 2, z + i);
    for (zz = max(1, z - i); zz <= z1; zz++) {
      d = i - abs(z - zz);
      x1 = min(h->size - 2, x + d);
      for (xx = max(1, x - d); xx <= x1; xx++)
        if (zz >= 1 && zz < h->size - 1 && xx >= 1 && xx < h->size - 1)
          h->entries[h->size * zz + xx].type = type;
    }
  }
  if (x - r < ch_DirtyX0)
    ch_DirtyX0 = x - r;
  if (x + r > ch_DirtyX1)
    ch_DirtyX1 = x + r + 1;
  if (z - r < ch_DirtyZ0)
    ch_DirtyZ0 = z - r;
  if (z + r > ch_DirtyZ1)
    ch_DirtyZ1 = z + r + 1;
  return 1;
}
unsigned int ch_TickKey;
int ch_TickStep;

/* lowbias32 (C. Wellons, "Hash function prospector"): a 32-bit integer hash */
#define CH_MIX_MUL1 0x7feb352du
#define CH_MIX_MUL2 0x846ca68bu
#define CH_FNV_BASIS 2166136261u
#define CH_FNV_PRIME 16777619u

unsigned int ch_Mix(unsigned int h) {
  h ^= h >> 16;
  h *= CH_MIX_MUL1;
  h ^= h >> 15;
  h *= CH_MIX_MUL2;
  h ^= h >> 16;
  return h;
}

/* the port's: a draw below n for the character's step at this tick, the same on every machine: a hash of its
   object's name ("sp_<netId>"), the tick (ch_TickKey) and the salt, so neither the order of the slots, which differs
   between machines, nor a local draw changes it (docs/simulation.md, the fixed sim tick) */
static unsigned short ch_TickRandom(const CHARACTER *ch, unsigned int salt, unsigned short n) {
  unsigned int h = CH_FNV_BASIS;
  const char *c;

  if (!n)
    return 0;
  for (c = CH_OBJ(ch)->name; *c; c++)
    h = (h ^ (unsigned char)*c) * CH_FNV_PRIME;
  return (unsigned short)(ch_Mix(h ^ ch_Mix(ch_TickKey ^ ch_Mix(salt))) % n);
}

/* the cells a crowded character steps aside by: 0..9 - 4 */
#define CH_NEAR_SPAN 10
#define CH_NEAR_BACK 4

/* 0x405160, a random free map vertex near pos. The port's: near the character ch in its own scene's map (the
   original's was the shown scene's, d3_DefaultScene), by a draw alike on every machine (ch_TickRandom): the
   original's rand() moved the town's idle characters apart differently on each machine */

int ch_RandomNear(CHARACTER *ch, D3VECTOR *out) {
  D3VECTOR *pos = ch_Pos(ch);
  D3SM *h = ch_GetHMap(ch);
  int x, z;
  float y;
  int nx, nz;

  if (!h)
    return 0;
  d3_GetHeightAt(h, pos, &x, &z, &y);
  nx = ch_TickRandom(ch, 0, CH_NEAR_SPAN) - CH_NEAR_BACK + x;
  nz = ch_TickRandom(ch, 1, CH_NEAR_SPAN) - CH_NEAR_BACK + z;
  if (h->size - 2 < nx)
    nx = h->size - 2;
  if (nx < 2)
    nx = 2;
  if (h->size - 2 < nz)
    nz = h->size - 2;
  if (nz < 2)
    nz = 2;
  if (ch_FindFreeCell(h, pos, pos, nx, nz, &nx, &nz, 600, 0))
    d3sm_GetVertex(h, nx, nz, out);
  else
    d3sm_GetVertex(h, x, z, out);
  return 1;
}
/* the port's: the bodies' slots in the order of their objects' names ("sp_<netId>"), the animals' by their records,
   other ties by their creation (CHPUPPET.birth), rebuilt by ch_Update for its step. A machine gives a new character
   the first free slot, and its own characters (a cutscene's) take slots too, so the slots of the shared ones come in
   another order on each machine; a character's step reads the steps of those before it (their walks, contacts and
   waits), and the neighbours (ch_FindNear) are taken up to 16 and in their order, so the step goes by this order on
   every machine */
static int ch_Order[CH_MAX];
static unsigned int ch_OrderBirth[CH_MAX];
static int ch_NOrder;

static int ch_OrderCmp(const void *a, const void *b) {
  int i = *(const int *)a, j = *(const int *)b;
  int r = strcmp(CH_OBJ(ch_Listed(i))->name, CH_OBJ(ch_Listed(j))->name);

  if (r == 0)
    r = anm_Index(ch_Listed(i)) - anm_Index(ch_Listed(j));
  if (r == 0 && ch_Birth(ch_Listed(i)) != ch_Birth(ch_Listed(j)))
    r = ch_Birth(ch_Listed(i)) < ch_Birth(ch_Listed(j)) ? -1 : 1;
  return r != 0 ? r : i - j;
}

static void ch_SortOrder(void) {
  int i;

  ch_NOrder = 0;
  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i))
      ch_Order[ch_NOrder++] = i;
  qsort(ch_Order, ch_NOrder, sizeof(ch_Order[0]), ch_OrderCmp);
  for (i = 0; i < ch_NOrder; i++)
    ch_OrderBirth[i] = ch_Birth(ch_Listed(ch_Order[i]));
}

int ch_OrderCount(void) { return ch_NOrder; }

CHARACTER *ch_OrderAt(int k) {
  CHARACTER *ch = ch_Listed(ch_Order[k]);

  return ch != 0 && ch_Birth(ch) == ch_OrderBirth[k] ? ch : 0;
}

/* one object's part of a DRAWLOG line: its kind (w a walker's body, c its cart, a an animal), its character's name
   and birth, its tick's place, the place the last drawing drew it at, while a shadow of it is shown, the place
   that shadow was projected for and, a walker's, its main vertex animation's phase at the tick and as drawn */
static int ch_DrawLogObject(char *buf, int size, char kind, const CHARACTER *ch, D3OBJECT *obj) {
  D3VECTOR drawn, shadow;
  int n;

  d3_DrawnPoint(obj, &drawn);
  n = snprintf(buf, (size_t)size, " %c:%s#%u %.3f %.3f %.3f %.3f %.3f %.3f", kind, CH_OBJ(ch)->name, ch_Birth(ch),
               obj->pos.x + obj->posOffset.x, obj->pos.y + obj->posOffset.y, obj->pos.z + obj->posOffset.z, drawn.x,
               drawn.y, drawn.z);
  if (n < size && d3_DrawnShadow(obj, &shadow))
    n += snprintf(buf + n, (size_t)(size - n), " s %.3f %.3f %.3f", shadow.x, shadow.y, shadow.z);
  if (n < size && kind == 'w')
    n += d3_DrawnAnim(obj, buf + n, size - n);
  return n;
}

/* whether the last drawing culled obj */
static int ch_Culled(const D3OBJECT *obj) { return obj->material == 0 || (obj->material->flags & 0x40) != 0; }

int ch_DrawLog(char *buf, int size, int n) {
  /* an order of its own: ch_Order is the step's, which the neighbour searches between two steps read too */
  static int order[CH_MAX];
  int i, k, pass, len = 0, count = 0, walkers = n, carts = n, animals = n;
  const CHARACTER *ch;
  D3OBJECT *cart;

  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i))
      order[count++] = i;
  qsort(order, count, sizeof(order[0]), ch_OrderCmp);
  /* those on the screen first, whose drawing and shadows are seen */
  for (pass = 0; pass < 2; pass++)
    for (k = 0; k < count && len < size; k++) {
      ch = ch_Listed(order[k]);
      if (CH_OBJ(ch) == 0 || !ch_InTown(ch) || ch_Puppet(ch)->unshown)
        continue;
      if (anm_Index(ch) >= 0) {
        if (animals > 0 && ch_Culled(CH_OBJ(ch)) == pass) {
          len += ch_DrawLogObject(buf + len, size - len, 'a', ch, CH_OBJ(ch));
          animals--;
        }
        continue;
      }
      if (walkers > 0 && ch_Culled(CH_OBJ(ch)) == pass) {
        len += ch_DrawLogObject(buf + len, size - len, 'w', ch, CH_OBJ(ch));
        walkers--;
      }
      cart = ch_Puppet(ch)->transport ? ch_Puppet(ch)->transport->obj : 0;
      if (cart && carts > 0 && ch_Culled(cart) == pass && len < size) {
        len += ch_DrawLogObject(buf + len, size - len, 'c', ch, cart);
        carts--;
      }
    }
  return len < size ? len : size - 1;
}

/* the port's ANIMTEST=<n> (netrec.h): a full cache, and a display script that loads the bodies' walks and turns
   first and names them with backslashes, as the wedding's cutscene preloads "bewegung\\gehen" */
void ch_AnimTest(void) {
  static unsigned int frames;
  int i;
  CHARACTER *ch;

  if (netrec_AnimTest <= 0 || ++frames % (unsigned int)netrec_AnimTest)
    return;
  d3anim_PurgeUnused();
  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (ch && CH_OBJ(ch) && CH_OBJ(ch)->material && ch->animSet[0])
      ch_PreloadAnims(ch, 4, "bewegung\\gehen", "bewegung\\karren_ziehen", "bewegung\\dreh_90_rechts",
                      "bewegung\\dreh_90_links");
  }
}

/* the port's ENGINETEST=<bits> (netrec.h): the purge and the held slot of this machine's engine */
void ch_EngineTest(void) {
  CHANIMFLAGS f;
  D3SURF *surf;
  D3ANIMSLOT *s;
  CHARACTER *ch;
  int i;

  if (netrec_EngineTest & NR_ENGINE_PURGE)
    d3anim_PurgeUnused();
  if (!(netrec_EngineTest & NR_ENGINE_SLOT))
    return;
  memset(&f, 0, sizeof(f));
  f.b8 = 1;
  for (i = 0; i < CH_MAX; i++) {
    ch = ch_Listed(i);
    if (!ch || !CH_OBJ(ch) || !CH_OBJ(ch)->material)
      continue;
    surf = &CH_OBJ(ch)->material->surf[0];
    if (surf->slots[0].data && !surf->slots[CH_ANIM_SLOTS - 1].data &&
        (s = d3anim_StartAnimAt(surf, CH_ANIM_SLOTS - 1, surf->slots[0].data->name, f.anim)) != 0)
      s->timeout = -1;
  }
}

/* the port's: whether the walks step around o. The original took the characters whose body or low-poly body was
   shown, which the camera's distance (ch_UpdateLowPoly) and the group on screen decide on each machine; the
   shared walks take the ones not hidden (ch_SetVisible), as a near camera shows them. A shared body steps around
   the shared ones only and a machine's own around its own: a display script's figure in the town would otherwise
   turn a shared walk aside, make it wait or hold its fade (CH_NOFADE) on that machine alone */
static int ch_Obstacle(const CHARACTER *ch, const CHARACTER *o) {
  return !ch_HiddenToWalks(o) && CH_LOCAL(o) == CH_LOCAL(ch);
}

/* 0x405260, up to 16 other characters of the same scene within dist of ch */

int ch_FindNear(CHARACTER *ch, CHARACTER **out, float dist) {
  int k, n = 0;
  CHARACTER *o;

  for (k = 0; k < ch_NOrder; k++) {
    if (n >= 16)
      break;
    o = ch_Listed(ch_Order[k]);
    if (o && ch != o && ch_Scene(ch) == ch_Scene(o) && ch->group == o->group &&
        (!CH_ACTIONS(o) || CH_ACTIONS(o)->type != '-') && ch_Obstacle(ch, o) &&
        d3_VecEqual(ch_Pos(ch), ch_Pos(o), dist))
      out[n++] = o;
  }
  return n;
}
/* the port's: the idle animation as each machine's presentation. The original attached it as the body's slot
   (ch->slot, flags 0x2000) to an idle body in the shown interior that its last drawing did not cull: the slot,
   its root motion, a pause (ch_PauseAnim) and a morph out of it (ch_CheckAniMorph) then differed by machine. It
   runs in a slot of the mesh beside the shared ones, without root motion (the idles have none: their moves differ
   by float noise only), and goes before the body's own animations need a slot */
static const char *ch_IdleName(CHARACTER *ch, int idle, char *buf) {
  sprintf(buf, "%s_%s", idle == CH_IDLE_SIT ? "sitzend/sitz_newnoise" : "stehen/stehen_newnoise", ch->animSet);
  vfs_ToSlashes(buf);
  return buf;
}

static void ch_StartIdle(CHARACTER *ch) {
  int idle = ch_Flag(ch, CH_SITTING) ? CH_IDLE_SIT : CH_IDLE_STAND;
  char name[272];
  char file[272];
  CHANIMFLAGS f;
  D3ANIMSLOT *s;

  ch_IdleName(ch, idle, name);
  sprintf(file, "character/%s/%s_%s.baf", ch->animSet,
          idle == CH_IDLE_SIT ? "sitzend/sitz_newnoise" : "stehen/stehen_newnoise", ch->animSet);
  memset(&f, 0, sizeof(f));
  f.b8 = 1;
  if (!d3_FindAnim(name))
    d3_LoadAnimStream(file, name, 0);
  s = d3anim_StartAnim(&CH_OBJ(ch)->material->surf[0], name, f.anim);
  if (!s) {
    ch_Puppet(ch)->idle = CH_IDLE_NEVER;
    return;
  }
  s->timeout = d3t_SceneIndex(ch_Scene(ch)) ? ch_MotionTimeout : -1;
  ch_Puppet(ch)->idle = idle;
}

static void ch_EndIdle(CHARACTER *ch) {
  char name[272];

  ch_ReleaseAnim(ch, ch_IdleName(ch, ch_Puppet(ch)->idle, name));
  ch_Puppet(ch)->idle = CH_IDLE_NONE;
}

/* the port's presentation of a building's interior (docs/simulation.md, interiors; ch_PresQueue) */

int ch_ShownHere(const CHARACTER *ch) {
  return ch_CurrentGroup == ch->group && ch_CurrentScriptGroup == ch->scriptGroup;
}

/* fades the body in over 50 time units without an action (ch_UpdateFades) */
void ch_ShowFadeIn(CHARACTER *ch) {
  D3TEXFLAGS f;
  int i, k = -1;

  for (i = 0; i < 16; i++)
    if (ch_Fades[i].ch == ch || (k < 0 && !ch_Fades[i].ch))
      k = i;
  if (k < 0 || !CH_OBJ(ch)->info)
    return;
  ch_Fades[k].ch = ch;
  ch_Fades[k].in = 1;
  ch_Fades[k].start = ch_Time;
  ch_Show(ch, 1);
  memset(&f, 0, sizeof(f));
  f.b[0] = 1;
  d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
  ch_SetPFlag(ch, CHP_FADING, 1);
}

/* drops the presentation's actions and, when one ran, what it did to the body's animation, sitting, fade and hand
   objects, and its copies of the flags and walk state: the body is as it is where its building is not shown */
static void ch_PresStop(CHARACTER *ch) {
  D3ANIMSLOT *s = ch_Puppet(ch)->slot;
  CHARACTER *prev = ch_PresRunning;
  D3OBJECT *hand;
  int i;

  ch_PresRunning = ch;
  ch_FreeList(ch, CH_LIST_PRES);
  if (!ch_Puppet(ch)->presOn) {
    ch_PresRunning = prev;
    return;
  }
  if (s && s != ch_Puppet(ch)->sitSlot && s->data && CH_OBJ(ch)->material)
    ch_ReleaseAnim(ch, s->data->name);
  ch_Puppet(ch)->slot = 0;
  if (ch_Puppet(ch)->next) {
    ch_Puppet(ch)->next->refs--;
    ch_SetNext(ch, 0, 0);
  }
  ch_ReleaseMorph(ch);
  if (ch_Puppet(ch)->turnAnim)
    ch_EndTurn(ch);
  ch_ReleaseSit(ch);
  ch_SetPFlag(ch, CHP_FADING, ch_Puppet(ch)->presFading);
  ch_Puppet(ch)->presOn = 0;
  ch_PresRunning = prev;
  /* the hand objects the presentation took or dropped (ch_ActTakingObject), which a shared drop reads */
  for (i = 0; i < 3; i++) {
    hand = *ch_Hand(ch, i);
    if (strcmp(hand ? hand->name : "", ch->hands[i]))
      ch_SetHandObject(ch, i + 1, ch->hands[i][0] ? ch->hands[i] : 0);
  }
}

/* the presentation's next action, once the body rests from its shared ones; dropped when the body left its scene */
static void ch_UpdatePres(CHARACTER *ch) {
  CHPUPPET *p = ch_Puppet(ch);
  CHACTION *a = p->pres;
  CHARACTER *prev;

  if (a->presScene != d3t_SceneIndex(ch_Scene(ch))) {
    ch_PresStop(ch);
    return;
  }
  if (!p->presOn) {
    if (p->slot || p->next || p->morph || ch_Flag(ch, CH_HOLD_ANIM | CH_SITTING))
      return;
    p->presFlags = ch->flags & CH_PRES_FLAGS;
    p->presFading = ch_PFlag(ch, CHP_FADING);
    p->walk = ch->walk;
    p->presOn = 1;
  }
  prev = ch_PresRunning;
  ch_PresRunning = ch;
  ch_RunAction(ch, a);
  ch_PresRunning = prev;
}

/* the shared queue is done: the parked walks in the body's scene are shown on it, the others dropped */
static void ch_Unpark(CHARACTER *ch) {
  CHACTION *a;
  int scene = d3t_SceneIndex(ch_Scene(ch));

  while ((a = ch_Puppet(ch)->parked)) {
    if (a->movesAhead || a->walk.scene != scene || d3_Scenes_afa5[scene].dirty) {
      ch_RemoveAction(a);
      continue;
    }
    ch_Unlink(a);
    ch_Append(ch, CH_LIST_PRES, a);
  }
}

/* a shared move takes the body from the scene from to the scene to: the parked walks queued before it are a
   stand-in's in the shown building, which walks them from the body's place and fades out; the later ones count it */
void ch_LeaveScene(CHARACTER *ch, int from, int to) {
  CHACTION *a, *next, *walks = 0, *last = 0;
  CHARACTER *g;
  D3TEXFLAGS f;
  int cur, i;

  if (from == to) {
    for (a = ch_Puppet(ch)->parked; a; a = ch_ActNext(a))
      if (a->movesAhead)
        a->movesAhead--;
    return;
  }
  ch_PresStop(ch);
  /* a fade-in shown beside the queue ends here: its end shows the body, whose visibility the town's walks read */
  for (i = 0; i < 16; i++)
    if (ch_Fades[i].ch == ch) {
      ch_Fades[i].ch = 0;
      memset(&f, 0, sizeof(f));
      f.b[0] = 0xff;
      d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
      ch_SetPFlag(ch, CHP_FADING, 0);
    }
  for (a = ch_Puppet(ch)->parked; a; a = next) {
    next = ch_ActNext(a);
    if (a->movesAhead) {
      a->movesAhead--;
      continue;
    }
    if (a->walk.scene != from) {
      ch_RemoveAction(a);
      continue;
    }
    ch_Unlink(a);
    if (last)
      ch_SetActNext(last, a);
    else
      walks = a;
    ch_SetActPrev(a, last);
    last = a;
  }
  g = 0;
  if (!CH_LOCAL(ch) && ch_IsInterior(from) && !d3_Scenes_afa5[from].dirty && ch_ShownHere(ch) &&
      !ch_Puppet(ch)->unshown && CH_OBJ(ch)->info) {
    cur = d3_CurrentScene;
    d3if_SelectScene(from, 1);
    ch_LocalBegin();
    g = ch_Create(ch->model, ch_Pos(ch));
    ch_LocalEnd();
    d3if_SelectScene(cur, 1);
  }
  if (!g) {
    while ((a = walks)) {
      walks = ch_ActNext(a);
      a->queue = CH_LIST_SHARED;
      ch_SetActBody(a, 0);
      ch_SetActPrev(a, 0);
      ch_SetActNext(a, 0);
      ch_RemoveAction(a);
    }
    return;
  }
  ch_Puppet(g)->ghost = 1;
  _snprintf(CH_OBJ(g)->name, 0x3f, "ghost_%s", CH_OBJ(ch)->name);
  netsum_Trace("pres: step %u, %s leaves scene %d by a stand-in in slot %d", netsum_Steps(), CH_OBJ(ch)->name, from,
               g->id);
  g->group = ch->group;
  g->scriptGroup = ch->scriptGroup;
  g->walkSpeed = ch->walkSpeed;
  ch_Puppet(g)->texSet = ch_Puppet(ch)->texSet;
  d3if_SelectTextureSet(CH_OBJ(g), &CH_OBJ(g)->material->surf[0], ch_Puppet(g)->texSet, 1);
  d3_SetObjectRot(CH_OBJ(g), ch_Rot(ch));
  if (ch->handObject[0])
    ch_SetHandObject(g, 2, ch->handObject);
  while ((a = walks)) {
    walks = ch_ActNext(a);
    ch_Append(g, CH_LIST_SHARED, a);
  }
  ch_AddAction(g, 0x38, 0);
}

/* 0x405310, per frame: runs the characters' actions (the port's: per tick, in ch_Order's order) */

int ch_Update(void) {
  int i;
  CHACTION *act, *pres;
  CHPUPPET *p;
  D3SM *h;
  int x, z;
  float y;
  D3VECTOR4 pos;
  CHARACTER *found[32];
  int animal, k;
  unsigned int *prev = 0;

  ch_Time = d3_Time;
  ch_StepSounds = 0;
  if (!ch_Enabled)
    return 0;
  /* the port's: the town's ground once after ch_Reset, then at its map's builds (ch_SaveTownGround), another scene's
     at a walk's first mark in it (ch_SetGroundDiamond), not at a change of the shown scene */
  if (ch_Saved0 == 0)
    ch_SaveTownGround();
  ch_SortOrder();
  for (k = 0; k < ch_NOrder; k++) {
    i = ch_Order[k];
    if (ch_Listed(i) && !ch_Flag(ch_Listed(i), CH_PAUSED)) {
      /* the port's: an animal steps on the animals' generator (anm.c) and only in the tick's step: where the ticks
         run no steps (a LOCKSTEP game's lobby and loading) the frames would move it by each machine's own time */
      animal = anm_Index(ch_Listed(i)) >= 0;
      if (animal && !ch_TickStep)
        continue;
      if (animal)
        prev = anm_RngBegin();
      act = CH_ACTIONS(ch_Listed(i));
      p = ch_Puppet(ch_Listed(i));
      /* the presentation gives way to the shared actions, and shows the parked walks once they are done */
      if (act && p->presOn)
        ch_PresStop(ch_Listed(i));
      if (!act && p->parked)
        ch_Unpark(ch_Listed(i));
      ch_PresRunning = p->presOn || CH_LOCAL(ch_Listed(i)) ? ch_Listed(i) : 0;
      pres = p->pres;
      if (p->idle > 0 && (act || pres || p->slot || p->next || p->morph))
        ch_EndIdle(ch_Listed(i));
      ch_CheckAniMorph(ch_Listed(i));
      if (act) {
        ch_UpdateAction(ch_Listed(i));
      } else if (pres) {
        ch_UpdatePres(ch_Listed(i));
      } else if ((ch_Scene(ch_Listed(i)) == d3_DefaultScene || ch_InTown(ch_Listed(i))) &&
                 !ch_Flag(ch_Listed(i), CH_HOLD_ANIM | CH_SITTING) && !ch_HiddenToWalks(ch_Listed(i)) &&
                 !ch_Flag(ch_Listed(i), CH_FIGHT_BODY) && !p->transport) {
        /* the port's: the town's characters whatever scene this machine shows, in their own scene (the original's
           were the shown scene's only, d3_CurrentScene): the town's walks are every machine's */
        if (ch_FindNear(ch_Listed(i), found, 20.0f)) {
          h = ch_GetHMap(ch_Listed(i));
          ch_RandomNear(ch_Listed(i), &pos.v);
          if (d3_GetHeightAt(h, &pos.v, &x, &z, &y))
            ch_AddAction(ch_Listed(i), 0x2d, x, z, d3t_SceneIndex(ch_Scene(ch_Listed(i))));
        }
      } else
        ch_SetFlag(ch_Listed(i), CH_WALKING, 0);
      if (p->transport)
        ch_PlaceTransport(ch_Listed(i), 0);
      if (p->lowPolyBody)
        ch_UpdateLowPoly(ch_Listed(i));
      /* the original's test: the body in the shown interior, drawn (not culled) at the last drawing */
      if (!act && !pres && p->idle == CH_IDLE_NONE && d3_DefaultScene == ch_Scene(ch_Listed(i)) && d3_CurrentScene &&
          !p->slot && !p->next && !p->morph &&
          ch_PFlag(ch_Listed(i), CHP_IDLE_PENDING) && !ch_Flag(ch_Listed(i), CH_HOLD_ANIM) &&
          !(CH_OBJ(ch_Listed(i))->material->flags & 0x40))
        ch_StartIdle(ch_Listed(i));
      if (ch_Listed(i) && ch_Scene(ch_Listed(i)) != CH_OBJ(ch_Listed(i))->scene)
        err_Message("ch_Update(): invalid c->universe!");
      ch_PresRunning = 0;
      if (animal)
        anm_RngEnd(prev);
    }
  }
  for (i = 0; i < CH_MAX; i++)
    if (ch_Listed(i) && ch_Puppet(ch_Listed(i))->ghost && !CH_ACTIONS(ch_Listed(i)))
      ch_Delete(ch_Listed(i));
  ch_UpdateFades();
  ch_LastUpdate = d3_Time;
  return 1;
}
/* 0x405610, stops the current action and drops the queued ones */

int ch_StopActions(CHARACTER *ch) {
  CHACTION *a;

  if (!ch)
    return 0;
  /* the port's: the display stops the presentation's actions, the shared code the shared ones and the parked walks */
  if (!ch_Routed(ch))
    ch_FreeList(ch, CH_LIST_PARKED);
  a = ch_ViewHead(ch);
  if (!a)
    return 0;
  a->stop = 1;
  while (ch_ActNext(a))
    ch_RemoveAction(ch_ActNext(a));
  if ch_Flag(ch, CH_SITTING)
    ch_StandUp(ch, "sitzend/aufstehen");
  return 1;
}
/* 0x405670, declares an action type once: its function, name and argument count */

int ch_DeclareAction(int id, CHACTFUNC func, char flags, char *name,
                     int nargs) {
  if (id > 63)
    return 0;
  if (ch_ActDefinitionsTbl[id].func) {
    err_Message("ch_DeclareAction:Function already declared!");
    return 0;
  }
  ch_ActDefinitionsTbl[id].func = func;
  ch_ActDefinitionsTbl[id].flags = flags;
  ch_ActDefinitionsTbl[id].nargs = nargs;
  strcpy(ch_ActDefinitionsTbl[id].name, name);
  return 1;
}
/* 0x4056e0, action callback: plays the animation a->animName a->play.times times (-1: until stopped) */

void ch_ActPlay(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3ANIMSLOT *s;

  if (a->stop && (s = ch_Puppet(ch)->slot) && (ch_AnimWord(ch, s, CH_ANIM_LOOPS) & 0xff) > 2)
    ch_SetAnimWord(ch, s, CH_ANIM_LOOPS, 0xff, 2);
  if (!a->count) {
    if (a->play.times == -1)
      ch_SetFlag(ch, CH_HOLD_ANIM, 1);
    ch_SetNextAnim(ch, a->animName, max(1, a->play.times));
  } else if (a->stop || a->play.times != -1) {
    if (a->play.times == -1)
      ch_SetFlag(ch, CH_HOLD_ANIM, 0);
    if (ch_AnimDone(ch)) {
      ch_RemoveAction(a);
      ch_CheckAniMorph(ch);
    }
  }
  if (ch_Puppet(ch)->slot && a->play.speed != 0.0f)
    ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, a->play.speed);
}
/* 0x4057a0, queues the animation name n times */

int ch_QueueAnim(CHARACTER *ch, char *name, int n) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  a->play.times = n;
  ch_SetActBody(a, ch);
  a->count = 0;
  a->inUse = 1;
  a->type = 0x2e;
  a->play.speed = 1.0f;
  ch_SetActNext(a, 0);
  a->started = 0;
  strcpy(a->animName, name);
  return 1;
}

/* ---- 0x405810..0x406e40 (worker ch3) ---- */

/* 0x405810, queues the animation name n times at the given speed */
CHACTION *ch_QueueAnimSpeed(CHARACTER *ch, char *name, int n, float speed) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  a->play.times = n;
  a->inUse = 1;
  a->type = 0x2e;
  a->play.speed = 1.0f;
  ch_SetActNext(a, 0);
  a->started = 0;
  strcpy(a->animName, name);
  a->play.speed = speed;
  return a;
}
/* 0x405870, action callback: sits down with the animation a->animName. The port's: the first surface, where the
   animations run, stands in for a model not drawn yet, whose D3OBJECT.info the original read through */

void ch_ActSitDown(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  int cur;

  if (!a->count) {
    if (a->animName[0] && !(CH_OBJ(ch)->info ? CH_OBJ(ch)->info : &CH_OBJ(ch)->material->surf[0])->slots[0].data) {
      ch_SetFlag(ch, CH_HOLD_ANIM, 1);
      if (a->sit.atOnce & 1) {
        ch_Puppet(ch)->sitSlot = ch_Puppet(ch)->slot = ch_AttachAni(ch_ActBody(a), a->animName, 1);
        ch_SetAnimFrame(ch, ch_Puppet(ch)->slot, -1);
      } else
        ch_Puppet(ch)->sitSlot = ch_Puppet(ch)->slot = ch_AttachAni(ch_ActBody(a), a->animName, 1);
    }
    if (ch_Puppet(ch)->slot) {
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, 0xff, 1 | CH_ANIM_ONCE);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_ROOT, 3, 0);
    }
  } else if (ch_ActAnim(a) == -1) {
    cur = d3_CurrentScene;
    d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
    ch_SetFlag(ch_ActBody(a), CH_SITTING, 1);
    ch_SetFlag(ch_ActBody(a), CH_HOLD_ANIM, 0);
    d3if_SelectScene(cur, 1);
    ch_RemoveAction(a);
  }
}
/* 0x405970, queues the sit-down action (type 0x2f) with the animation name */

CHACTION *ch_SitDown(CHARACTER *ch, char *name) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  ch_SetActBody(a, ch);
  a->count = 0;
  a->inUse = 1;
  a->type = 0x2f;
  ch_SetActNext(a, 0);
  a->started = 0;
  strcpy(a->animName, name);
  return a;
}
/* 0x4059c0, drops the sitting animation */

void ch_ReleaseSit(CHARACTER *ch) {
  if ch_Flag(ch, CH_SITTING) {
    if (ch_Puppet(ch)->sitSlot) {
      if (!CH_OBJ(ch)->info)
        ch_InflateModel(ch);
      if (ch_Puppet(ch)->sitSlot->data)
        ch_ReleaseAnim(ch, ch_Puppet(ch)->sitSlot->data->name);
      ch_Puppet(ch)->sitSlot = 0;
    }
    ch_SetFlag(ch, CH_SITTING, 0);
  }
}
/* 0x405a20, action callback: stands up with the animation a->animName */

void ch_ActStandUp(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);

  if ((ch_Puppet(ch)->slot || ch_Puppet(ch)->morph) && !(a->started & 1)) {
    a->count = -1;
    return;
  }
  a->started |= 1;
  if (!a->count) {
    if (!ch_Flag(ch, CH_SITTING)) {
      ch_RemoveAction(a);
      return;
    }
    ch_Puppet(ch)->slot = ch_AttachAni(ch, a->animName, 1);
    if (!ch_Puppet(ch)->slot) {
      ch_RemoveAction(a);
      return;
    }
    ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, 0xff, 1 | CH_ANIM_ONCE);
    ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_ROOT, 3, 0);
  } else if (ch_ActAnim(a) == -1) {
    ch_ReleaseSit(ch);
    ch_RemoveAction(a);
  }
}
/* 0x405ad0, queues the stand-up action (type 0x30) for a sitting character; 0 if it is not seated */

int ch_StandUp(CHARACTER *ch, char *name) {
  CHACTION *a;

  if (!ch_Flag(ch, CH_SITTING))
    return 0;
  a = ch_NewAction(ch);
  if (!a)
    return 0;
  ch_SetActBody(a, ch);
  a->count = 0;
  a->inUse = 1;
  a->type = 0x30;
  ch_SetActNext(a, 0);
  a->started = 0;
  strcpy(a->animName, name);
  return 1;
}
/* 0x405b30, action callback: walks to the gate object a->gate.name in the action's target scene, then moves there */

void ch_ActUsingGate(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  CHACTION *b;
  int cur, scene;
  D3OBJECT *obj;
  struct D3SM *h;
  int x, z;
  float y;
  D3VECTOR4 pos;
  char buf[0x200];

  if (a->count)
    return;
  cur = d3_CurrentScene;
  scene = d3t_SceneIndex(ch_Scene(ch));
  if (scene == ch_SceneSlot(a->gate.scene)) {
    ch_RemoveAction(a);
    return;
  }
  d3if_SelectScene(scene, 1);
  obj = d3_FindObject(0, 0x120, 0, a->gate.name);
  if (obj) {
    h = d3_Scenes_afa5[scene].hmap;
    d3_PointToWorld(obj, &obj->pos, &pos.v);
    if (d3_GetHeightAt(h, &pos.v, &x, &z, &y))
      ch_InsertAction(ch, a, 0x2d, x, z, scene);
    else
      sprintf(buf,
              "UsingGate: d3sm_3D2SuperMap() failed... scene:%s   object:%s",
              ch_Scene(ch)->name, obj->name);
  }
  d3if_SelectScene(cur, 1);
  /* the port's: a shared body's fade whatever its model's state here; in the town by its shared visibility, where
     its model's type follows the low-poly swap (ch_UpdateLowPoly, the camera's distance) */
  if (ch_SharedInterior(ch) || (ch_InTown(ch) ? !ch_Flag(ch, CH_HIDDEN) : CH_OBJ(ch)->type != 1))
    ch_InsertAction(ch, a, 0x38, 0);
  b = ch_InsertAction(ch, a, 0x33, ch_SceneSlot(a->gate.scene), a->gate.group, a->gate.scriptGroup);
  strcpy(b->move.spot, a->gate.spot);
  ch_InsertAction(ch, b, 0x38, 1);
  ch_RemoveAction(a);
}
/* 0x405cb0, queues a walk to the gate object and the move to the scene/group/scriptGroup it carries */

CHACTION *ch_UseGate(CHARACTER *ch, char *name, char *gate, int scene,
                     int group, int scriptGroup) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  a->inUse = 1;
  a->type = 0x34;
  strcpy(a->gate.spot, name);
  strcpy(a->gate.name, gate);
  a->gate.scene = ch_SceneKey(scene);
  a->gate.group = group;
  if (a->gate.scriptGroup == -1)
    err_Message("ch_UseGate: room_id == ID_NONE");
  a->gate.scriptGroup = scriptGroup;
  return a;
}
/* 0x405d40, action callback: plays a->animName and takes the object a->handObject.object at frame
   a->handObject.frame */

void ch_ActTakingObject(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  char buf[0x100];

  if (!a->count) {
    if (a->animName[0])
      ch_SetNextAnim(ch, a->animName, 1);
    else {
      ch_SetHandObject(ch, a->handObject.hand, a->handObject.object);
      ch_RemoveAction(a);
      return;
    }
  }
  if (a->handObject.frame != 99999999) {
    if (ch_Puppet(ch)->next)
      return;
    if (ch_Puppet(ch)->slot && ch_AnimFrame(ch, ch_Puppet(ch)->slot) >= a->handObject.frame) {
      ch_SetHandObject(ch_ActBody(a), a->handObject.hand, a->handObject.object);
      a->handObject.frame = 99999999;
    }
  }
  if (ch_Puppet(ch)->next)
    return;
  if (!ch_AnimDone(ch))
    return;
  if (a->handObject.frame != 99999999) {
    sprintf(buf,
            "ch_TakingObject(): object not taken yet (should be in frame:%i)!",
            a->handObject.frame);
    ch_SetHandObject(ch_ActBody(a), a->handObject.hand, a->handObject.object);
  }
  if (ch_Puppet(ch)->next)
    sprintf(buf, "ch_TakingObject(): c->NextAnim still valid %s!\n",
            ch_Puppet(ch)->next->name);
  ch_CheckAniMorph(ch);
  ch_RemoveAction(a);
}
/* 0x405e70, queues the take-object action (type 0x31): the animation name, and the object's model name */

int ch_TakeObject(CHARACTER *ch, char *name, D3OBJECT *obj, int frame) {
  CHACTION *a = ch_NewAction(ch);

  if (a) {
    ch_SetActBody(a, ch);
    a->handObject.frame = frame;
    a->count = 0;
    a->inUse = 1;
    a->type = 0x31;
    ch_SetActNext(a, 0);
    a->started = 0;
    a->handObject.hand = 2;
    strcpy(a->animName, name);
    if (obj && obj->material && obj->material->surf[0].mesh) {
      strcpy(a->handObject.object, obj->material->surf[0].mesh->name);
      return 1;
    }
    ch_RemoveAction(a);
  }
  return 0;
}
/* 0x405f10, queues the take-object action (type 0x31) for the left hand (handObject.hand = 1): the animation name
   and the object's model name */

int ch_TakeObject1(CHARACTER *ch, char *name, D3OBJECT *obj, int frame) {
  CHACTION *a = ch_NewAction(ch);

  if (a) {
    ch_SetActBody(a, ch);
    a->handObject.frame = frame;
    a->count = 0;
    a->inUse = 1;
    a->type = 0x31;
    ch_SetActNext(a, 0);
    a->started = 0;
    a->handObject.hand = 1;
    strcpy(a->animName, name);
    if (obj && obj->material && obj->material->surf[0].mesh) {
      strcpy(a->handObject.object, obj->material->surf[0].mesh->name);
      return 1;
    }
    ch_RemoveAction(a);
  }
  return 0;
}
/* 0x405fb0, action callback: plays a->animName and drops the object at frame a->handObject.frame */

void ch_ActDroppingObject(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  char buf[0x100];

  if (!a->count) {
    if (!ch_Puppet(ch)->rightHand) {
      ch_RemoveAction(a);
      return;
    }
    if (a->animName[0])
      ch_SetNextAnim(ch, a->animName, 1);
    if (ch_Puppet(ch)->next)
      return;
    ch_SetHandObject(ch_ActBody(a), a->handObject.hand, 0);
    ch_RemoveAction(a);
    a = 0;
  }
  if (!a)
    return;
  if (ch_Puppet(ch)->next)
    return;
  if (ch_Puppet(ch)->slot && ch_AnimFrame(ch, ch_Puppet(ch)->slot) >= a->handObject.frame) {
    ch_SetHandObject(ch_ActBody(a), a->handObject.hand, 0);
    a->handObject.frame = 99999999;
  }
  if (ch_Puppet(ch)->next)
    return;
  if (!ch_AnimDone(ch))
    return;
  if (a->handObject.frame != 99999999) {
    ch_SetHandObject(ch_ActBody(a), a->handObject.hand, 0);
    sprintf(
        buf,
        "ch_DroppingObject(): object not dropped yet (should be in frame:%i)!",
        a->handObject.frame);
  }
  ch_CheckAniMorph(ch);
  ch_RemoveAction(a);
}
/* 0x4060d0, queues the drop-object action (type 0x32) for the right hand (handObject.hand = 2): the animation name
   and the object's model name */

int ch_DropObject(CHARACTER *ch, char *name, char *obj, int frame) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  ch_SetActBody(a, ch);
  a->handObject.frame = frame;
  a->count = 0;
  a->inUse = 1;
  a->type = 0x32;
  ch_SetActNext(a, 0);
  a->started = 0;
  a->handObject.hand = 2;
  if (name)
    strcpy(a->animName, name);
  else
    a->animName[0] = 0;
  if (obj)
    strcpy(a->handObject.object, obj);
  else
    a->handObject.object[0] = 0;
  return 1;
}
/* 0x406170, queues the drop-object action (type 0x32) for the left hand (handObject.hand = 1): the animation name
   and the object's model name */

int ch_DropObject1(CHARACTER *ch, char *name, char *obj, int frame) {
  CHACTION *a = ch_NewAction(ch);

  if (!a)
    return 0;
  ch_SetActBody(a, ch);
  a->handObject.frame = frame;
  a->count = 0;
  a->inUse = 1;
  a->type = 0x32;
  ch_SetActNext(a, 0);
  a->started = 0;
  a->handObject.hand = 1;
  if (name)
    strcpy(a->animName, name);
  else
    a->animName[0] = 0;
  if (obj)
    strcpy(a->handObject.object, obj);
  else
    a->handObject.object[0] = 0;
  return 1;
}
CHACTION *ch_TurnToObject(CHARACTER *ch, D3OBJECT *obj) {
  CHACTION *a = ch_AddAction(ch, 0x35, 0);

  if (a != 0)
    CH_ACTION_OBJECT(a) = obj;
  return a;
}
/* 0x406210, action callback: turns towards the object (CH_ACTION_OBJECT) */

void ch_ActTurnTo(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3OBJECT *obj = CH_ACTION_OBJECT(a);
  float ang;
  D3VECTOR rot, from, to;
  D3VECTOR4 target;

  d3_PointToWorld(obj, &obj->pos, &target.v);
  rot.y = (ang = d3_YawTo(CH_OBJ(ch), &target.v));
  rot.x = 0.0f;
  rot.z = 0.0f;
  d3_UnwrapAngles(&rot, ch_Rot(ch), &from, &to);
  rot.x += ch_Rot(ch)->x;
  rot.y += ch_Rot(ch)->y;
  rot.z += ch_Rot(ch)->z;
  ch_InsertAction(ch, a, 7, (int)(ang * 57.295776f), 0);
  ch_RemoveAction(a);
}
/* 0x4062d0, action callback: plays a->animName once */

void ch_ActPlayOnce(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3ANIMSLOT *s;

  if (!a->count) {
    ch_Puppet(ch)->slot = ch_AttachAni(ch, a->animName, 1);
    if (ch_Puppet(ch)->slot) {
      ch_SetFlag(ch, CH_HOLD_ANIM, 1);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, 0xff, 1 | CH_ANIM_ONCE);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_ROOT, 3, 0);
    } else
      ch_RemoveAction(a);
  } else if ((s = ch_Puppet(ch)->slot) && (ch_AnimWord(ch, s, CH_ANIM_LOOPS) & CH_ANIM_FINISHED))
    ch_RemoveAction(a);
}
/* 0x406340, d3_ForEachObject callback: collects the dummy objects characters walk to */

char ch_FindDummyCB(D3OBJECT *obj, CHOBJLIST *list) {
  char names[15][0x40] = {"dummy_WAIT",
                          "dummy_FEGEN1",
                          "dummy_FEGEN2",
                          "dummy_FEGEN3",
                          "dummy_FEGEN4",
                          "dummy_PAUSE",
                          "dummy_PAUSE2",
                          /* @original no comma: one name no dummy has, and the last entry stays empty */
                          "dummy_AUSGANGdummy_LAUFEN1",
                          "dummy_LAUFEN2",
                          "dummy_LAUFEN3",
                          "dummy_LAUFEN4",
                          "dummy_STEHPLATZ_01",
                          "dummy_STEHPLATZ_02",
                          "dummy_STEHPLATZ_03"};
  int i;

  for (i = 0; i < 15; i++) {
    if (names[i][0] && strstr(obj->name, names[i])) {
      list->objs[list->n] = obj;
      list->n++;
      break;
    }
  }
  return list->n < 32;
}
/* 0x406790, a random dummy object of the default scene */

D3OBJECT *ch_FindDummy(void) {
  CHOBJLIST list;

  memset(&list, 0, sizeof(list));
  d3_ForEachObject(d3_DefaultScene, 0, 0x100, (D3OBJECTCB)ch_FindDummyCB,
                   &list);
  if (!list.n)
    return 0;
  return list.objs[(unsigned short)ch_Random((unsigned short)list.n)];
}

/* the port's: ch_FindDummy for the character's own walk (ch_ActWalk2RndDummy, queued by message handlers, also
   to the town), by its tick's draw (ch_TickRandom) instead of this machine's rand() */
D3OBJECT *ch_FindDummyFor(CHARACTER *ch) {
  CHOBJLIST list;

  memset(&list, 0, sizeof(list));
  d3_ForEachObject(d3_DefaultScene, 0, 0x100, (D3OBJECTCB)ch_FindDummyCB, &list);
  if (!list.n)
    return 0;
  return list.objs[ch_TickRandom(ch, 0, (unsigned short)list.n)];
}
/* the port's (docs/simulation.md, interiors) */

D3OBJECT *ch_SpotObject(CHARACTER *ch) {
  CHOBJLIST list;
  D3OBJECT *o;

  if (!ch->spotScene || ch->spotScene != init_SceneKey(d3t_SceneIndex(ch_Scene(ch))))
    return 0;
  if (ch->spot[0])
    o = d3_FindObject(0, 0x160, 0, ch->spot);
  else {
    memset(&list, 0, sizeof(list));
    d3_ForEachObject(d3_DefaultScene, 0, 0x100, (D3OBJECTCB)ch_FindDummyCB, &list);
    o = list.n ? list.objs[ch->spotKey % (unsigned int)list.n] : 0;
  }
  if (o)
    netsum_Trace("pres: step %u, %s's spot in scene 0x%x: %s", netsum_Steps(), CH_OBJ(ch)->name, ch->spotScene,
                 o->name);
  return o;
}

/* the presentation's walk of a body in its scene, loaded here, to its spot */
static void ch_WalkToSpot(CHARACTER *ch) {
  int cur = d3_CurrentScene;
  D3OBJECT *o;

  d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
  o = ch_SpotObject(ch);
  d3if_SelectScene(cur, 1);
  if (!o)
    return;
  ch_PresBegin();
  ch_WalkToObject(ch, o);
  ch_PresEnd();
}

/* the original's message 0x2f walked the body to the object, or queued 0x39 for a dummy drawn at its run, where the
   scene was loaded, as a walk after the moves the body had queued: the spot is the shared result, the walk the
   presentation, now or when the move arrives (ch_ActMove2Universe) */
void ch_SendToSpot(CHARACTER *ch, int scene, const char *name) {
  unsigned int h = CH_FNV_BASIS;
  const char *c;
  int at;

  ch_MovesBefore(ch, 0, &at);
  if (at != scene)
    return;
  memset(ch->spot, 0, sizeof ch->spot);
  strncpy(ch->spot, name, sizeof ch->spot - 1);
  for (c = CH_OBJ(ch)->name; *c; c++)
    h = (h ^ (unsigned char)*c) * CH_FNV_PRIME;
  ch->spotKey = name[0] ? 0 : ch_Mix(h ^ ch_Mix(tb_GameTicks));
  ch->spotScene = init_SceneKey(scene);
  if (at == d3t_SceneIndex(ch_Scene(ch)) && !d3_Scenes_afa5[scene].dirty) {
    ch_PresBegin();
    ch_StandUp(ch, "sitzend/aufstehen");
    ch_PresEnd();
    ch_WalkToSpot(ch);
  }
}

/* the port's: a body that comes into the town from another scene takes its turn and walk state from shared data
   alone. A building's interior is loaded only where it is shown, and there alone its walks and display scripts turn
   the body and change its walk's speed scale (positions inside buildings are each machine's): the original carried
   them into the town's walk. It faces the town walk queued after the move (a's next ones up to the next move), else
   the town's z axis */
static void ch_EnterTown(CHARACTER *ch, CHACTION *a) {
  D3SM *h = d3_Scenes_afa5[D3_DEFAULT_SCENE].hmap;
  CHACTION *w;
  D3VECTOR4 to;
  float dx, dz, yaw = 0.0f;

  for (w = ch_ActNext(a); w && w->type != 0x33; w = ch_ActNext(w))
    if (w->type == 0x2d && w->walk.scene == D3_DEFAULT_SCENE) {
      if (h) {
        d3sm_GetVertex(h, w->walk.x, w->walk.z, &to.v);
        dx = to.x - ch_Pos(ch)->x;
        dz = to.z - ch_Pos(ch)->z;
        /* a body's forward is its local z axis, the third row of d3_MatFromAngles: (-sin yaw, 0, cos yaw) */
        if (dx != 0.0f || dz != 0.0f)
          yaw = (float)atan2(-dx, dz);
        if (yaw < 0.0f)
          yaw += 6.2831855f;
      }
      break;
    }
  ch_TurnBodyXYZ(ch, 0.0f, yaw, 0.0f);
  ch_Walk(ch)->speedScale = 1.0f;
  ch_Walk(ch)->contactSteps = 0;
  memset(ch_Walk(ch)->contacts, 0, sizeof ch_Walk(ch)->contacts);
}
/* 0x4067f0, action callback: moves the character to scene a->move.scene (its group and script group there) */

void ch_ActMove2Universe(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  int cur;
  D3OBJECT *obj;
  D3VECTOR4 pos;
  char name[0x80];
  int scene = ch_SceneSlot(a->move.scene);
  int intoTown = scene == D3_DEFAULT_SCENE && !ch_InTown(ch);
  int shared, at;

  if (scene < 0) {
    err_Message("ch_Move2Universe(): Invalid universe (<0)!");
    ch_RemoveAction(a);
    return;
  }
  if ((!scene && a->move.group != -1) || (scene && a->move.group == -1)) {
    if (!scene && a->move.group != -1)
      err_Message(
          "ch_Move2Universe(): invalid combination of ids and universeindex "
          "(Action->Data[0]==0 && Action->Data[1]!=CH_ID_NONE)");
    else
      err_Message(
          "ch_Move2Universe(): invalid combination of ids and universeindex "
          "(Action->Data[0]!=0 && Action->Data[1]==CH_ID_NONE)");
    ch_RemoveAction(a);
    return;
  }
  if (a->queue == CH_LIST_SHARED)
    ch_LeaveScene(ch, d3t_SceneIndex(ch_Scene(ch)), scene);
  if (!ch_MoveToScene(ch, &d3_Scenes_afa5[scene])) {
    err_Message("ch_Move2Universe(): Could not change universe...");
    ch_RemoveAction(a);
    return;
  }
  cur = d3_CurrentScene;
  d3if_SelectScene(scene, 1);
  if (!scene && ch_CurrentGroup == ch->group)
    d3if_SelectTextureSet(CH_OBJ(ch), &CH_OBJ(ch)->material->surf[0], 0, 0);
  else if (ch_CurrentGroup == ch->group)
    d3if_SelectTextureSet(CH_OBJ(ch), &CH_OBJ(ch)->material->surf[0], ch_Puppet(ch)->texSet, 1);
  ch_ReleaseSit(ch);
  if (a->move.hasPos)
    ch_SetPos(ch, d3_WorldVec(&a->move.pos), 0);
  else {
    if (a->move.spot[0])
      strcpy(name, a->move.spot);
    else
      strcpy(name, "dummy_EINGANG");
    obj = d3_FindObject(0, 0x100, 0, name);
    if (!obj)
      obj = d3_FindObject(0, 0x100, 0, "dummy_EINGANG");
    if (!obj)
      obj = d3_FindObject(0, 0x100, 0, "dummy_EINGANG");
    if (obj) {
      d3_PointToWorld(obj, &obj->pos, &pos.v);
      ch_SetPos(ch, &pos.v, 0);
    }
  }
  if (intoTown)
    ch_EnterTown(ch, a);
  ch->group = a->move.group;
  ch->scriptGroup = a->move.scriptGroup;
  ch->loadPos.x = 0;
  ch->loadPos.y = 0;
  ch->loadPos.z = 0;
  ch_ActShow(a, 1);
  /* the port's: the drawing only, as the shown group is each machine's; not into the town */
  if (cur == scene && scene != D3_DEFAULT_SCENE) {
    if ((ch->group != -1 && ch_CurrentGroup != ch->group) ||
        (ch_CurrentScriptGroup != -1 && ch_CurrentScriptGroup != ch->scriptGroup))
      ch_Show(ch, 0);
  }
  if (ch_ActNext(a) && ch_ActNext(a)->type == 0x38)
    ch_ActShow(a, 0);
  d3if_SelectScene(cur, 1);
  shared = a->queue == CH_LIST_SHARED;
  ch_RemoveAction(a);
  /* the port's: the spot (ch_SendToSpot) is left behind when the body's moves end elsewhere, and walked to once it
     is reached */
  if (shared && ch->spotScene) {
    ch_MovesBefore(ch, 0, &at);
    if (ch->spotScene != init_SceneKey(at)) {
      memset(ch->spot, 0, sizeof ch->spot);
      ch->spotKey = 0;
      ch->spotScene = 0;
    } else if (at == d3t_SceneIndex(ch_Scene(ch)) && !ch_Scene(ch)->dirty)
      ch_WalkToSpot(ch);
  }
}
/* 0x406a70, keeps the character on the ground; returns the ground type under it */

int ch_FollowGround(CHACTION *a) {
  D3SM *h;
  CHARACTER *ch;
  int type;
  int x, z;
  float y, y2;
  D3VECTOR4 pos;

  h = ch_GetHMap(ch_ActBody(a));
  ch = ch_ActBody(a);
  type = 0;
  if (h) {
    pos.x = ch_Pos(ch)->x;
    pos.y = ch_Pos(ch)->y;
    pos.z = ch_Pos(ch)->z;
    if (d3_GetHeightAt(h, &pos.v, &x, &z, &y)) {
      type = h->entries[h->size * z + x].type;
      if ((type && type != 13) || ch_Scene(ch)->map) {
        if (ch_Scene(ch)->map) {
          map_Pick(ch_Scene(ch)->map, ch_Pos(ch), CH_GROUND_LOD, &x, &z, &y2);
          if (!type || type == 13 || !(y2 - y < -5.0))
            y = y2;
        }
        if (!d3t_SceneIndex(ch_Scene(ch)))
          y += 3.0f;
        pos.x = ch_Pos(ch)->x;
        pos.y = ch_Pos(ch)->y + (y - ch_Pos(ch)->y) * 0.25f;
        pos.z = ch_Pos(ch)->z;
        ch_MoveBody(ch, &pos.v);
      }
    }
  }
  return type;
}
/* 0x406bc0, every step-th point of path (always the first and the last) into out; returns the count */

int ch_ThinPath(CHARACTER *ch, PATHOUT *path, CHPATHPT *out, D3SM *map) {
  int n = 0;
  int i = 1;
  int step;
  int x, z;

  if (ch && (ch->kind & 0x10))
    step = 2;
  else {
    step = (int)(12.0f / map->cell.x + 0.5f);
    if (step < 1)
      step = 1;
  }
  for (; i < path->count; i += step) {
    x = path->xy[i * 2];
    z = path->xy[i * 2 + 1];
    out[n].x = x;
    out[n].z = z;
    n++;
  }
  if (i != path->count - 1) {
    out[n].x = path->xy[(path->count - 1) * 2];
    out[n].z = path->xy[(path->count - 1) * 2 + 1];
    n++;
  }
  return n;
}
/* 0x406c60, creates the object name in a hand of the character (name 0: removes it) */

void ch_SetHandObject(CHARACTER *ch, int hand, char *name) {
  D3OBJECT **slot = 0;
  int cur;
  D3VECTOR4 pos = {{{0.0f, 0.0f, 0.0f}}, 0.0f};
  D3VECTOR rot = {{{0.0f, 0.0f, 0.0f}}};

  if (hand == 1)
    slot = &ch_Puppet(ch)->leftHand;
  else if (hand == 2)
    slot = &ch_Puppet(ch)->rightHand;
  else if (hand == 3)
    slot = &ch_Puppet(ch)->headObject;
  /* a shared change while a presentation runs on the body (outside its view, ch_PresView) is the hand its end
     restores and the shared code reads (ch_SharedRightHand), as on a machine that does not show the body's building;
     a body no presentation runs on holds what it is given, whoever gives it */
  if (slot && ch_Puppet(ch)->presOn && !ch_PresView(ch))
    strncpy(ch->hands[hand - 1], name ? name : "", sizeof ch->hands[hand - 1] - 1);
  if (name) {
    cur = d3_CurrentScene;
    d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
    if (*slot) {
      d3if_Delete(*slot);
      *slot = 0;
    }
    *slot = d3_CreateObject(CH_OBJ(ch), &pos.v, &rot, name);
    if (!*slot) {
      d3if_SelectScene(cur, 1);
      goto held;
    }
    (*slot)->stateFlags |= D3OF_TRANSIENT;
    (*slot)->D3OF_SCENESAVED_B &= ~D3OF_SCENESAVED;
    (*slot)->flags &= ~D3OF_INQUAD;
    (*slot)->kind = 5;
    d3_RelightObject(*slot);
    if (hand == 1)
      d3_AttachToBone(*slot, "d3_LeftHand");
    else if (hand == 2)
      d3_AttachToBone(*slot, "d3_RightHand");
    else if (hand == 3)
      d3_AttachToBone(*slot, "d3_Head");
    d3if_SelectScene(cur, 1);
  } else {
    cur = d3_CurrentScene;
    d3if_SelectScene(d3t_SceneIndex(ch_Scene(ch)), 1);
    if (*slot) {
      d3if_Delete(*slot);
      *slot = 0;
    }
    d3if_SelectScene(cur, 1);
  }
held:
  if (slot && !ch_Puppet(ch)->presOn)
    strncpy(ch->hands[hand - 1], *slot ? (*slot)->name : "", sizeof ch->hands[hand - 1] - 1);
}

/* ---- 0x406e40..0x408690 (worker ch4) ---- */

/* 0x406e40, plays an animation action once and removes it when it fails */
void ch_ActAnimOnce(CHACTION *a) {
  if (ch_ActAnim(a) == -1)
    ch_RemoveAction(a);
}
/* 0x406e60, turn action: a->turn.degrees (turn.absolute: relative to the z axis), plays "dreh_90_*" and turns */

void ch_ActTurn(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  float angle;
  D3ANIMFLAGS f;
  D3ANIMSLOT *s;
  D3ANIMKEY keys[2];

  if ((ch_Puppet(ch)->slot || ch_Puppet(ch)->morph) && !a->turn.started) {
    a->count = -1;
    return;
  }
  if (!a->count) {
    angle = a->turn.degrees * 0.017453292f;
    if (a->turn.absolute) {
      D3VECTOR4 dir;

      d3_DirToWorld(CH_OBJ(ch), &d3_ZAxis.v, &dir.v);
      angle = -d3_VecAngle(&d3_ZAxis.v, &dir.v) - angle;
      if (angle > 3.1415927f)
        angle -= 6.2831855f;
      else if (angle < -3.1415927f)
        angle += 6.2831855f;
    } else {
      a->turn.rot.x = 0.0f;
      a->turn.rot.y = angle;
      a->turn.rot.z = 0.0f;
      a->turn.rot.x = ch_Rot(ch)->x;
      a->turn.rot.y = angle + ch_Rot(ch)->y;
      a->turn.rot.z = ch_Rot(ch)->z;
    }
    if (!(angle >= 0.2)) {
      if (angle < -0.2)
        ch_Puppet(ch)->slot = ch_AttachAni(ch_ActBody(a), "bewegung/dreh_90_rechts", 1);
    } else
      ch_Puppet(ch)->slot = ch_AttachAni(ch_ActBody(a), "bewegung/dreh_90_links", 1);
    a->turn.started = 1;
    if (ch_Puppet(ch)->slot) {
      D3VECTOR4 v;

      s = ch_Puppet(ch)->slot;
      v.y = s->data->frames[s->data->nframes - 1].turn.y;
      v.x = -s->data->frames[s->data->nframes - 1].turn.x;
      v.z = s->data->frames[s->data->nframes - 1].turn.z;
      memset(&f, 0, sizeof(f));
      f.b[1] |= 0x14;
      f.b[8] |= 2;
      keys[0].time = s->data->frames[s->data->nframes - 1].time - 30;
      keys[0].rot.x = 0.0f;
      keys[0].rot.y = 0.0f;
      keys[0].rot.z = 0.0f;
      keys[0].pos.x = 0.0f;
      keys[0].pos.y = 0.0f;
      keys[0].pos.z = 0.0f;
      keys[1].pos.x = 0.0f;
      keys[1].pos.y = 0.0f;
      keys[1].pos.z = 0.0f;
      v.y = angle - v.y;
      v.z = -v.z;
      f.b[1] |= 8;
      keys[1].rot.x = v.x;
      keys[1].rot.y = v.y;
      keys[1].rot.z = v.z;
      ch_Puppet(ch)->turnAnim = ch_StartTurn(ch, f, keys);
    } else {
      keys[0].time = 8;
      memset(&f, 0, sizeof(f));
      f.b[1] |= 0x14;
      f.b[8] |= 2;
      f.b[1] |= 8;
      keys[0].rot.x = 0.0f;
      keys[0].rot.y = 0.0f;
      keys[0].rot.z = 0.0f;
      keys[0].pos.x = 0.0f;
      keys[0].pos.y = 0.0f;
      keys[0].pos.z = 0.0f;
      keys[1].rot.x = 0.0f;
      keys[1].rot.z = 0.0f;
      keys[1].pos.x = 0.0f;
      keys[1].pos.y = 0.0f;
      keys[1].pos.z = 0.0f;
      keys[1].rot.y = angle;
      ch_Puppet(ch)->turnAnim = ch_StartTurn(ch, f, keys);
    }
    return;
  }
  if (ch_Puppet(ch)->turnAnim && ch_TurnEnded(ch)) {
    ch_EndTurn(ch);
    if (!ch_Puppet(ch)->slot) {
      ch_RemoveAction(a);
      a = 0;
    }
  }
  if (ch_Puppet(ch)->slot && ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS) & CH_ANIM_FINISHED) {
    ch_ReleaseAnim(ch, (char *)ch_Puppet(ch)->slot->data);
    ch_TurnBody(ch_ActBody(a), d3_WorldVec(&a->turn.rot));
    ch_EndTurn(ch);
    ch_RemoveAction(a);
  } else if (!ch_Puppet(ch)->slot && !ch_Puppet(ch)->turnAnim && a)
    ch_RemoveAction(a);
}
/* 0x407200, up to 16 other characters of the same scene within 300 units of ch */

int ch_FindNear300(CHARACTER *ch, CHARACTER **out) {
  int k, n = 0;
  CHARACTER *o;

  for (k = 0; k < ch_NOrder; k++) {
    if (n >= 16)
      break;
    o = ch_Listed(ch_Order[k]);
    if (o && ch != o && ch_Scene(ch) == ch_Scene(o) && ch->group == o->group && ch_Obstacle(ch, o) &&
        d3_VecEqual(ch_Pos(ch), ch_Pos(o), 300.0f))
      out[n++] = o;
  }
  return n;
}
/* 0x4072a0, finds a walkable cell (type not 0 or 0xd) near x/z, searching rings of growing radius up to max;
   flags & 1 or 0x10: the one with the shortest way from -> cell -> to (0x10: x/z itself if walkable) */

char ch_FindFreeCell(D3SM *h, D3VECTOR *from, D3VECTOR *to, int x, int z,
                     int *px, int *pz, int max, int flags) {
  int r = 0;
  float best = 1e11f;
  D3VECTOR4
  p[3]; /* from, to (or the vertex of x/z), the candidate cell's vertex */
  int t, d, zi, xi, zmax, xmax, z1, x1;
  float dist, dx, dy, dz;

  if (h && h->entries && px && pz) {
    if (flags & 0x10) {
      t = h->entries[h->size * z + x].type;
      if (t && t != 0xd) {
        *px = x;
        *pz = z;
        return 1;
      }
      p[1].x = to->x;
      p[1].y = to->y;
      p[1].z = to->z;
      p[0].x = from->x;
      p[0].y = from->y;
      p[0].z = from->z;
    } else {
      d3sm_GetVertex(h, x, z, &p[1].v);
      p[0].x = from->x;
      p[0].y = from->y;
      p[0].z = from->z;
    }
    *px = -1;
    *pz = -1;
    if (!(flags & 1) && !(flags & 0x10)) {
      for (; r < h->size; r++) {
        if (r >= max)
          break;
        zmax = min(h->size - 1, r + z);
        for (zi = max(1, z - r); zi <= zmax; zi++) {
          d = r - abs(z - zi);
          xmax = min(h->size - 1, d + x);
          for (xi = max(0, x - d); xi <= xmax; xi++) {
            if (zi >= 0 && zi < h->size && xi >= 0 && xi < h->size &&
                (t = h->entries[h->size * zi + xi].type) && t != 0xd) {
              *px = xi;
              *pz = zi;
              return 1;
            }
          }
        }
      }
    } else {
      for (; r < h->size; r++) {
        if (r >= max)
          break;
        z1 = min(h->size - 1, r + z);
        for (zi = max(1, z - r); zi <= z1; zi++) {
          d = r - abs(z - zi);
          x1 = min(h->size - 1, d + x);
          for (xi = max(0, x - d); xi <= x1; xi++) {
            if (zi >= 0 && zi < h->size && xi >= 0 && xi < h->size &&
                (t = h->entries[h->size * zi + xi].type) && t != 0xd &&
                d3sm_GetVertex(h, xi, zi, &p[2].v)) {
              dx = p[0].x - p[2].x;
              dy = p[0].y - p[2].y;
              dz = p[0].z - p[2].z;
              dist = (float)sqrt(dx * dx + dy * dy + dz * dz);
              dx = p[1].x - p[2].x;
              dy = p[1].y - p[2].y;
              dz = p[1].z - p[2].z;
              dist += (float)sqrt(dx * dx + dy * dy + dz * dz);
              if (dist < best) {
                best = dist;
                *px = xi;
                *pz = zi;
              }
            }
          }
        }
      }
    }
    if (*px != -1 || *pz != -1)
      return 1;
    *px = x;
    *pz = z;
  }
  return 0;
}
/* 0x407690, allocates the path map's origin / cell-size node (0x14 bytes, "ch_map") */

void *ch_MapAlloc(float cellSize) {
  CHMAPNODE *p = mem_Alloc(sizeof(CHMAPNODE), "ch_map");

  p->cellSize = cellSize;
  return p;
}
/* 0x4076b0, frees a path map node allocated by ch_MapAlloc */

void ch_MapFree(void *p) { mem_Free(p); }
/* 0x4076c0, copies the vector src to dst */

void ch_CopyVec(D3VECTOR *dst, D3VECTOR *src) {
  dst->x = src->x;
  dst->y = src->y;
  dst->z = src->z;
}
/* 0x4076e0, height map cell nearest to pos */

int ch_PosToCell(D3SM *h, D3VECTOR *pos, int *x, int *z) {
  D3VECTOR4 d;
  float f;

  d.x = pos->x - h->origin.x;
  d.z = pos->z - h->origin.z;
  f = 1.0f / h->cell.x;
  d.x *= f;
  d.z *= f;
  *x = (int)(d.x + 0.5);
  *z = (int)(d.z + 0.5);
  return 1;
}
/* 0x407740, converts cell x/z of map h to the cell of map to */

int ch_CellToCell(D3SM *h, int x, int z, D3SM *to, int *px, int *pz) {
  D3VECTOR4 v;

  if (d3sm_GetVertex(h, x, z, &v.v)) {
    ch_PosToCell(to, &v.v, px, pz);
    return 1;
  }
  return 0;
}
/* 0x407790, the character's cells in ch_PathMap (transport, body, the next path cells), then a corner
   cell for each diagonal step */

int ch_GetWaypoints(D3SM *h, CHARACTER *ch, CHWAYPT *out) {
  CHACTION *a;
  CHWAYPT *start = out;
  CHWAYPT *p;
  int x, z, i, n;
  CHPATHPT *c;

  a = ch_Running(ch);
  if (ch_Puppet(ch)->transport) {
    ch_PosToCell(ch_PathMap, &ch_Puppet(ch)->transport->obj->pos, &out->x, &out->z);
    out->flags = 8;
    out++;
  }
  ch_PosToCell(ch_PathMap, ch_Pos(ch), &x, &z);
  out->x = x;
  out->z = z;
  out->flags = 1;
  out++;
  if (a && a->type == '-' && CH_WALK_PATH(a) && a->walk.retryAt == -1) {
    i = a->walk.cur;
    if (ch_Puppet(ch)->transport)
      n = 2;
    else
      n = 1;
    n += i;
    for (; i < n && i < a->walk.pathLen; i++) {
      c = &CH_WALK_PATH(a)[i];
      ch_CellToCell(h, c->x, c->z, ch_PathMap, &out->x, &out->z);
      out->flags = 2;
      out++;
    }
  }
  out->flags = 0;
  for (p = start; p->flags; p++) {
    if (p->flags & 4 || !p[1].flags || p[1].flags & 4)
      break;
    if (p[1].x > p->x && p[1].z < p->z) {
      out->flags = p->flags | 4;
      out->x = p->x + 1;
      out->z = p->z;
      out++;
      out->flags = p->flags | 4;
      out->x = p->x;
      out->z = p->z - 1;
      out++;
    } else if (p[1].x > p->x && p[1].z > p->z) {
      out->flags = p->flags | 4;
      out->x = p->x + 1;
      out->z = p->z;
      out++;
      out->flags = p->flags | 4;
      out->x = p->x;
      out->z = p->z + 1;
      out++;
    } else if (p[1].x < p->x && p[1].z > p->z) {
      out->flags = p->flags | 4;
      out->x = p->x - 1;
      out->z = p->z;
      out++;
      out->flags = p->flags | 4;
      out->x = p->x;
      out->z = p->z + 1;
      out++;
    } else if (p[1].x < p->x && p[1].z < p->z) {
      out->flags = p->flags | 4;
      out->x = p->x - 1;
      out->z = p->z;
      out++;
      out->flags = p->flags | 4;
      out->x = p->x;
      out->z = p->z - 1;
      out++;
    }
  }
  out->flags = 0;
  return 1;
}
/* 0x4079b0, walk actions: checks the next path cells against the nearby characters others[0..n-1] and,
   if one blocks the way, marks them in the ground map and searches a new path around them ("ch:GetNewPath"
   is the mem_Alloc tag). Returns the new path length, 0 nothing to do, -1 failed, -2 no way around. */

int ch_GetNewPath(CHARACTER *ch, int n, CHARACTER **others) {
  /* @original m, the free cell search range in steps, has an initialiser that leaves no code: both uses set it
     first. The declaration is the local's first reference, in front of steps, and C2 orders the operands of
     steps * m by that (notes/vc6-matching.md, "Operand order of commutative ops"): mov ebx,[steps]; imul
     ebx,eax. Without it the product is formed in m's register. */
  int res = 0, m = 2;
  CHACTION *a = ch_Running(ch);
  int scene = d3t_SceneIndex(ch_Scene(ch));
  D3SM *h;
  int steps, cx, cz, tx, tz, bx, bz, gx, gz;
  int i, j, k, r, e, last, nrest;
  float y, d, dx, dy, dz;
  CHACTION *oa;
  CHWAYPT wp[32];
  CHPATHPT *p;
  CHPATHPT rest[0x400];

  if (a->type != '-')
    return -1;
  h = ch_GetHMap(ch);
  ch_CopyVec(&ch_PathMap->origin.v, &h->origin.v);
  steps = (int)(50.0f / h->cell.x + 0.5);
  if (steps > 10)
    steps = 10;
  k = a->walk.cur;
  /* the port's: the body's scene; the original indexed from the selected scene (d3_DefaultScene[scene]) */
  if (d3_Scenes_afa5[scene].map)
    ch_PathMap->cell.x = 60.0f;
  else
    ch_PathMap->cell.x = 60.0f;
  p = &CH_WALK_PATH(a)[k];
  ch_CellToCell(h, p->x, p->z, ch_PathMap, &cx, &cz);
  if (ch_Puppet(ch)->transport)
    ch_PosToCell(ch_PathMap, &ch_Puppet(ch)->transport->obj->pos, &tx, &tz);
  ch_PosToCell(ch_PathMap, ch_Pos(ch), &bx, &bz);
  for (i = 0; i < n; i++) {
    if (res & 1)
      break;
    oa = ch_Running(others[i]);
    for (k = 0; k < 16; k++)
      if (ch_Walk(ch)->contacts[k].body == ch_BodyRef(others[i]) && ch_Walk(ch)->contacts[k].flags & 1)
        break;
    ch_GetWaypoints(h, others[i], wp);
    for (j = 0; j < 32; j++) {
      if (!wp[j].flags)
        break;
      if (wp[j].flags & 2) {
        if (wp[j].x == cx && wp[j].z == cz) {
          res = 1;
          break;
        }
        continue;
      } else if (wp[j].flags & 1) {
        if (wp[j].x == bx && wp[j].z == bz) {
          res = 5;
          break;
        }
        if (wp[j].x == cx && wp[j].z == cz) {
          if (!oa || oa->type != '-' || oa->walk.retryAt != -1) {
            res = 5;
            break;
          }
          for (k = 0; k < 16 && ch_Walk(ch)->contacts[k].body; k++)
            if (ch_Walk(others[i])->contacts[k].body == ch_BodyRef(ch) &&
                ch_Walk(others[i])->contacts[k].flags & 2)
              goto linked;
          dx = ch_Pos(ch)->x - ch_Pos(others[i])->x;
          dy = ch_Pos(ch)->y - ch_Pos(others[i])->y;
          dz = ch_Pos(ch)->z - ch_Pos(others[i])->z;
          d = sqrt(dx * dx + dy * dy + dz * dz);
          ch_Walk(ch)->speedScale = d = (float)(d * 0.01f) * 0.5f;
          ch_Walk(ch)->speedScale = min(1.0f, d);
          res = 2;
          break;
        linked:
          res = 1;
          break;
        }
        if (oa && oa->type == '-' && oa->walk.retryAt == -1)
          continue;
        if (wp[j].x == tx && wp[j].z == tz) {
          res = 1;
          break;
        }
      } else if (wp[j].flags & 8) {
        if (wp[j].x == cx && wp[j].z == cz) {
          if (!oa || oa->type != '-' || oa->walk.retryAt != -1) {
            res = 5;
            break;
          }
          for (k = 0; k < 16 && ch_Walk(ch)->contacts[k].body; k++)
            if (ch_Walk(others[i])->contacts[k].body == ch_BodyRef(ch) &&
                ch_Walk(others[i])->contacts[k].flags & 2) {
              res = 1;
              goto next;
            }
          dx = ch_Pos(ch)->x - ch_Puppet(others[i])->transport->obj->pos.x;
          dy = ch_Pos(ch)->y - ch_Puppet(others[i])->transport->obj->pos.y;
          dz = ch_Pos(ch)->z - ch_Puppet(others[i])->transport->obj->pos.z;
          d = sqrt(dx * dx + dy * dy + dz * dz);
          ch_Walk(ch)->speedScale = d = (float)(d * 0.01f) * 0.5f;
          ch_Walk(ch)->speedScale = min(1.0f, d);
          res = 2;
        } else if (wp[j].x == tx && wp[j].z == tz) {
          res = 1;
          break;
        }
      }
    next:;
    }
  }
  if (res) {
    memset(ch_Walk(ch)->contacts, 0, 16 * sizeof(CHCONTACT));
    for (i = 0; i < n; i++) {
      ch_Walk(ch)->contacts[i].body = ch_BodyRef(others[i]);
      ch_Walk(ch)->contacts[i].flags = res;
    }
    if (res & 1) {
      int sx, sz, fx, fz, len; /* the start cell, a free cell, the thinned path's length */

      if (ch_Walk(ch)->speedScale < 0.5)
        ch_Walk(ch)->speedScale = 0.5f;
      for (i = 0; i < n; i++) {
        oa = ch_Running(others[i]);
        if (oa && oa->type == '-' && CH_WALK_PATH(oa) &&
            oa->walk.retryAt == -1) {
          r = steps;
          if (r > 3)
            r = 3;
          if (ch_Puppet(others[i])->transport)
            e = max(1, oa->walk.cur - 2);
          else
            e = max(1, oa->walk.cur);
          for (k = e; k < e + 2 && k < oa->walk.pathLen; k++) {
            gx = CH_WALK_PATH(oa)[k].x;
            gz = CH_WALK_PATH(oa)[k].z;
            if (k == oa->walk.pathLen - 1)
              ch_SetGroundDiamond(gx, gz, scene, 0xd, r);
            else
              ch_SetGroundDiamond(gx, gz, scene, 1, r);
          }
        }
      }
      for (i = 0; i < n; i++) {
        oa = ch_Running(others[i]);
        if (oa && oa->type == '-' && CH_WALK_PATH(oa) &&
            oa->walk.retryAt == -1) {
          if (d3_GetHeightAt(h, ch_Pos(others[i]), &gx, &gz, &y))
            ch_SetGroundDiamond(gx, gz, scene, 0, steps);
          if (ch_Puppet(others[i])->transport &&
              d3_GetHeightAt(h, &ch_Puppet(others[i])->transport->obj->pos, &gx, &gz, &y))
            ch_SetGroundDiamond(gx, gz, scene, 0, steps * 2);
        } else {
          if (d3_GetHeightAt(h, ch_Pos(others[i]), &gx, &gz, &y)) {
            r = min(9, steps);
            if (oa && oa->walk.retryAt != -1)
              ch_SetGroundDiamond(gx, gz, scene, 0, r);
            else
              ch_SetGroundDiamond(gx, gz, scene, 0xd, r);
          }
          if (ch_Puppet(others[i])->transport &&
              d3_GetHeightAt(h, &ch_Puppet(others[i])->transport->obj->pos, &gx, &gz, &y))
            ch_SetGroundDiamond(gx, gz, scene, 0xd, steps * 2);
        }
      }
      a = ch_Running(ch);
      if (d3_GetHeightAt(h, ch_Pos(ch_ActBody(a)), &sx, &sz, &y)) {
        last = min(a->walk.cur + 16, a->walk.pathLen - 1);
        nrest = 0;
        for (k = last + 1; k < a->walk.pathLen; k++) {
          rest[k - last - 1].x = CH_WALK_PATH(a)[k].x;
          rest[k - last - 1].z = CH_WALK_PATH(a)[k].z;
          nrest++;
        }
        gx = CH_WALK_PATH(a)[last].x;
        gz = CH_WALK_PATH(a)[last].z;
        /* the port's: the body's scene's terrain; the original's d3_Terrain was the selected scene's, the shown one
           where the shared walks step, which only there was the body's */
        m = ch_Scene(ch) == d3_Scenes_afa5 || ch_Scene(ch)->map ? 5 : 2;
        if (!ch_FindFreeCell(h, ch_Pos(ch), d3_WorldVec(&a->walk.dest), gx, gz, &fx,
                             &fz, steps * m, a->walk.flags | 1)) {
          ch_RestoreGround(h);
          return -1;
        }
        gx = fx;
        gz = fz;
        ch_Path.xy = ch_achPathnameBuf;
        ch_Path.max = 0x200;
        if (h->entries[h->size * sz + sx].type == 0xd) {
          m = ch_Scene(ch) == d3_Scenes_afa5 || ch_Scene(ch)->map ? 5 : 2;
          if (ch_FindFreeCell(h, ch_Pos(ch), d3_WorldVec(&a->walk.dest), sx, sz, &fx,
                              &fz, steps * m, a->walk.flags | 1)) {
            sx = fx;
            sz = fz;
          }
        }
        if (path_Find(&ch_Path, h, sx, sz, gx, gz, ch->pathType) == 0xffff) {
          ch_RestoreGround(h);
          return -1;
        }
        /* the port's: into the walk's own path, whose rest is kept in rest, where the original took a new block */
        memset(CH_WALK_PATH(a), 0, CH_PATH_CELLS * sizeof(CHPATHPT));
        len = ch_ThinPath(ch, &ch_Path, CH_WALK_PATH(a), h);
        for (k = 0; k < nrest; k++) {
          CH_WALK_PATH(a)[len + k].x = rest[k].x;
          CH_WALK_PATH(a)[len + k].z = rest[k].z;
        }
        a->walk.pathLen = len + nrest;
        a->walk.cur = 0;
        gx = CH_WALK_PATH(a)[a->walk.pathLen - 1].x;
        gz = CH_WALK_PATH(a)[a->walk.pathLen - 1].z;
        d3sm_GetVertex(h, gx, gz, d3_WorldVec(&a->walk.end));
        a->walk.end.x += ch_PathOffset.x;
        a->walk.end.y += ch_PathOffset.y;
        a->walk.end.z += ch_PathOffset.z;
        if (a->walk.pathLen >= 2 &&
            CH_WALK_PATH(a)[a->walk.pathLen - 1].x ==
                CH_WALK_PATH(a)[a->walk.pathLen - 2].x &&
            CH_WALK_PATH(a)[a->walk.pathLen - 1].z ==
                CH_WALK_PATH(a)[a->walk.pathLen - 2].z)
          a->walk.pathLen--;
        ch_RestoreGround(h);
        ch_Walk(ch)->contactSteps = 4;
        if (sx == gx && sz == gz)
          return -2;
        return len;
      }
      /* the port's: the marks written back here too. The original left them in the map until a later restore, and
         the dirty rectangle is one for every map: an interior's search on the machine that shows it reset it, and
         the town's marks stayed there alone */
      ch_RestoreGround(h);
    }
  }
  return 0;
}
/* 0x408490, walk actions: finds a path from the character to the target character ("ch:GetNewPath"?) */

int ch_PathToTarget(CHACTION *a) {
  /* clang-format off */
    CHARACTER *ch = ch_ActBody(a);
    D3SM *h = ch_GetHMap(ch);
    int cx, cz, gx, gz, ox, oz;
    float y;
    CHARACTER *t;

    if (!d3_GetHeightAt(h, ch_Pos(ch_ActBody(a)), &cx, &cz, &y))
        return 0;
    if (!d3_GetHeightAt(h, ch_Pos(ch_BodyOf(a->walk.target)), &gx, &gz, &y))
        return 0;
    if (cx < 1)
        cx = 1;
    else if (cx > h->size - 2)
        cx = h->size - 2;
    if (cz < 1)
        cz = 1;
    else if (cz > h->size - 2)
        cz = h->size - 2;
    d3sm_FindGround(h, cx, cz, &ox, &oz);
    cx = ox;
    cz = oz;
    ch_FindFreeCell(h, ch_Pos(ch), d3_WorldVec(&a->walk.dest), gx, gz, &ox, &oz, 4, 0);
    gx = ox;
    gz = oz;
    ch_Path.xy = ch_achPathnameBuf;
    ch_Path.max = 0x200;
    if (path_Find(&ch_Path, h, cx, cz, gx, gz, ch->pathType) == 0xffff)
        return 0;
    if (!ch_TakeWalkPath(a))
        return 0;
    a->walk.pathLen = ch_ThinPath(ch, &ch_Path, CH_WALK_PATH(a), h);
    t = ch_BodyOf(a->walk.target);
    a->walk.cur = 0;
    a->walk.tpos.x = ch_Pos(t)->x;
    a->walk.tpos.y = ch_Pos(t)->y;
    a->walk.tpos.z = ch_Pos(t)->z;
    return 1;
  /* clang-format on */
}

/* ---- 0x408690..0x40a900 (worker ch5) ---- */

/* 0x408690, walk actions: drops the current animation and finds the path to the cell a->walk.x, a->walk.z in scene
   a->walk.scene */
int ch_InitWalk(CHACTION *a, D3SM *h) {
  CHARACTER *ch = ch_ActBody(a);
  int x, z, gx, gz, ox, oz; /* g: the target cell, o: the free cell found */
  float y;
  D3ANIMDATA *ad;
  char name[0x60];

  if (ch_Puppet(ch)->morph) {
    ch_MorphName(ch, name);
    ch_ReleaseAnim(ch, name);
    ad = d3_FindAnim(name);
    d3anim_Release(ad, 1);
    ch_Puppet(ch)->morph = 0;
  }
  ch_ReleaseAnims(ch);
  ch_SetNext(ch, 0, 0);
  ch_Puppet(ch)->morph = 0;
  ch_Puppet(ch)->slot = 0;
  ch_Walk(ch)->speedScale = 1.0f;
  ch_SetFlag(ch_ActBody(a), CH_WALKING, 0);
  ch_DropWalkPath(a);
  a->walk.started = 0;
  a->walk.retryAt = -1;
  memset(ch_Walk(ch)->contacts, 0, sizeof ch_Walk(ch)->contacts);
  gx = a->walk.x;
  gz = a->walk.z;
  if (d3t_SceneIndex(ch_Scene(ch)) != a->walk.scene) {
    ch_RemoveAction(a);
    return 0;
  }
  if (a->walk.flags & CH_WALK_TARGET)
    a->walk.target = ch_BodyRef(ch_FindNamed(a->walk.tname, CH_LOCAL(ch_ActBody(a)) || ch_Display()));
  if (!d3_GetHeightAt(h, ch_Pos(ch_ActBody(a)), &x, &z, &y)) {
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    ch_DropWalkPath(a);
    ch_RemoveAction(a);
    return 0;
  }
  if (x < 1)
    x = 1;
  else if (x > h->size - 2)
    x = h->size - 2;
  if (z < 1)
    z = 1;
  else if (z > h->size - 2)
    z = h->size - 2;
  if (ch->kind & 4)
    a->walk.flags &= ~CH_WALK_DEST;
  if (a->walk.flags & CH_WALK_DEST)
    ch_FindFreeCell(h, ch_Pos(ch), d3_WorldVec(&a->walk.dest), gx, gz, &ox, &oz,
                    8, a->walk.flags);
  else
    ch_FindFreeCell(h, ch_Pos(ch), ch_Pos(ch), gx, gz, &ox, &oz,
                    8, a->walk.flags);
  ch_Path.xy = ch_achPathnameBuf;
  ch_Path.max = 0x200;
  if (path_Find(&ch_Path, h, x, z, ox, oz, ch->pathType) == 0xffff) {
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    ch_DropWalkPath(a);
    ch_RemoveAction(a);
    return 0;
  }
  if (!ch_TakeWalkPath(a)) {
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    ch_RemoveAction(a);
    return 0;
  }
  a->walk.pathLen = ch_ThinPath(ch, &ch_Path, CH_WALK_PATH(a), h);
  a->walk.cur = 0;
  d3sm_GetVertex(h, CH_WALK_PATH(a)[0].x, CH_WALK_PATH(a)[0].z, d3_WorldVec(&a->walk.end));
  a->walk.end.x += ch_PathOffset.x;
  a->walk.end.y += ch_PathOffset.y;
  a->walk.end.z += ch_PathOffset.z;
  if (a->walk.flags & CH_WALK_TARGET) {
    a->walk.tpos.x = ch_BodyOf(a->walk.target)->loadPos.x;
    a->walk.tpos.y = ch_BodyOf(a->walk.target)->loadPos.y;
    a->walk.tpos.z = ch_BodyOf(a->walk.target)->loadPos.z;
  } else {
    d3sm_GetVertex(h, ox, oz, d3_WorldVec(&a->walk.tpos));
    a->walk.end.x += ch_PathOffset.x; /* sic: end, not tpos */
    a->walk.end.y += ch_PathOffset.y;
    a->walk.end.z += ch_PathOffset.z;
    if ((a->walk.flags & CH_WALK_DEST) &&
        !d3_VecEqual(d3_WorldVec(&a->walk.tpos), d3_WorldVec(&a->walk.dest), 30.0f)) {
      a->walk.dest.x = a->walk.tpos.x;
      a->walk.dest.y = a->walk.tpos.y;
      a->walk.dest.z = a->walk.tpos.z;
    }
  }
  a->walk.started = 0;
  return 1;
}
