/* chwalk.c -- Character actions and walking: the action queue, walking to objects and waypoints, walk animations and
   sounds. */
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
#include "chwalk.h"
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
#include "tb.h" /* tb_GameTicks */

extern int ch_LastUpdate;
extern char ch_ShadowEnabled;
extern char ch_StepSample[0x60];
extern float cm_SpeedFactor;
extern int ch_CurrentGroup;
extern int ch_CurrentScriptGroup;
extern int ch_MorphTimeout;
extern int ch_MotionTimeout;
extern int ch_Enabled;
extern int ch_DirtyX0;
extern int ch_DirtyZ0;

extern unsigned char ch_achPathnameBuf[1024];
extern int ch_arGround0[65536];
extern int ch_arGround1[65536];
extern CHFADE ch_Fades[16];
extern int ch_Time;
extern char ch_MarkWalkErrors;
extern struct SBBANK *ch_SndLib;
extern int ch_StepSounds;
extern int ch_LowPoly;
extern D3VECTOR ch_PathOffset;
extern int sv_PanelCartChar;
extern int ch_DirtyX1;
extern int ch_DirtyZ1;
extern struct D3SCENE *ch_Saved0;
extern D3SCENE *ch_Saved1;
extern D3SM *ch_PathMap;
extern unsigned char ch_achPathnameBuf[1024];
extern CHARACTER *ch_List[CH_MAX];
extern PATHOUT ch_Path;
extern CHACTDEF ch_ActDefinitionsTbl [64];
extern int ch_arGround0[65536];
extern int ch_arGround1[65536];
extern CHFADE ch_Fades[16];

/* 0x408ab0, plays a step sound for the ground type when the walk animation reaches a step frame */

void ch_WalkSound(CHACTION *a, int ground) {
  CHARACTER *ch = ch_ActBody(a);
  void *snd;
  char name[0x80];

  if (ch_Puppet(ch)->slot && ch_SndLib && d3_DefaultScene == ch_Scene(ch) &&
      ch_CurrentGroup == ch->group && ch_AnimFrame(ch, ch_Puppet(ch)->slot) != CH_STEP_FRAME(a)) {
    if (ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 4 || ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 12 ||
        ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 18 || ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 24) {
      if ((ch->kind & 1) && ch_StepSounds < 3 && d3t_SceneIndex(ch_Scene(ch))) {
        if (ch_Scene(ch)->map) {
          strcpy(name, "Normal_s");
          if (ground == 6 || ground == 11)
            strcpy(name, "Stein_s");
          else if (ground == 3)
            strcpy(name, "Erde_s");
          else if (ground == 4)
            strcpy(name, "Wiese_s");
          else if (ground == 8)
            strcpy(name, "Stein_s");
          else if (ground == 10)
            strcpy(name, "Pfuetze_s");
          snd = sb_GetSample(ch_SndLib, name);
        } else
          snd = sb_GetSample(ch_SndLib, ch_StepSample);
        if (snd) {
          d3snd_PlayAt(snd, CH_OBJ(ch), 40, 500.0f);
          ch_StepSounds++;
        }
      }
      CH_STEP_FRAME(a) = ch_AnimFrame(ch, ch_Puppet(ch)->slot);
    }
  }
}
/* 0x408cb0, starts the walk animation; its speed follows the cell size of the height map */

int ch_StartWalkAnim(CHACTION *a, D3SM *h) {
  CHARACTER *ch = ch_ActBody(a);
  float f;
  D3ANIMSLOT *s;
  D3ANIMDATA *ad;
  char name[0x60];

  ch_SetNext(ch, 0, 0);
  if (ch_Puppet(ch)->morph) {
    ch_MorphName(ch, name);
    ch_ReleaseAnim(ch, name);
    ad = d3_FindAnim(name);
    d3anim_Release(ad, 1);
    ch_Puppet(ch)->morph = 0;
  }
  ch_ReleaseAnims(ch);
  if (!CH_OBJ(ch)->info)
    ch_InflateModel(ch);
  if (ch_Puppet(ch)->transport)
    s = ch_AttachAni(ch, "bewegung/karren_ziehen", 1);
  else
    s = ch_AttachAni(ch, "bewegung/gehen", 1);
  if (!(ch_Puppet(ch)->slot = s)) {
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    if (CH_WALK_PATH(a)) {
      mem_Free(CH_WALK_PATH(a));
      CH_WALK_PATH(a) = 0;
    }
    ch_RemoveAction(a);
    return 0;
  }
  ch_SetAnimWord(ch, s, CH_ANIM_LOOPS, CH_ANIM_ONCE, 0);
  s = ch_Puppet(ch)->slot;
  ch_SetAnimWord(ch, s, CH_ANIM_ROOT, 3, 1);
  if (ch->kind & 8)
    ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 30.0f);
  else if (ch->kind & 0x10)
    ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 60.0f);
  else
    ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 15.0f);
  f = 50.0f / h->cell.x;
  f = min(2.0f, f);
  ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, ch_AnimRadius(ch, ch_Puppet(ch)->slot) * f);
  ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
  ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
  ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOP_AT);
  ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
  a->walk.started = 1;
  return 1;
}
/* 0x408e60, walk actions: avoids other characters, then takes the next path cell; 0 when the walk ends */

int ch_NextWaypoint(CHACTION *a, D3SM *h) {
  CHARACTER *ch = ch_ActBody(a);
  int n, r;
  float speed, f, dx, dy, dz;
  CHARACTER *others[16];

  /* the port's: a fight's body (flag 0x8000) too, which walks on every machine where the original's fight was the
     shown scene (cmfight.c) */
  if (ch_Walk(ch)->contactSteps < 1 && (ch->kind & 1) &&
      (!ch_Puppet(ch)->slot || !(ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY) & CH_ANIM_STOPPED)) &&
      (d3_DefaultScene == ch_Scene(ch) || ch_Scene(ch) == d3_Scenes_afa5 || ch_Flag(ch, CH_FIGHT_BODY))) {
    if ((n = ch_FindNear300(ch, others))) {
      r = ch_GetNewPath(ch, n, others);
      if (r > 0) {
        if (ch_Puppet(ch)->slot) {
          if (ch->kind & 8)
            speed = 30.0f;
          else if (ch->kind & 0x10)
            speed = 30.0f;
          else
            speed = 15.0f;
          if (ch_Scene(ch)->map)
            speed *= 3.0;
          f = 50.0f / h->cell.x;
          ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, speed * min(2.0f, f));
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOP_AT);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
          dx = ch_Pos(ch)->x - a->walk.end.x;
          dy = ch_Pos(ch)->y - a->walk.end.y;
          dz = ch_Pos(ch)->z - a->walk.end.z;
          f = (float)sqrt(dx * dx + dy * dy + dz * dz);
          a->walk.dist = f;
        }
      } else if (r == -1) {
        if (ch_Puppet(ch)->slot)
          ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, 0.01f);
        a->walk.retryAt = (int)tb_GameTicks;
        return 0;
      } else if (r == -2) {
        ch_StopAnim(ch);
        if (ch_MarkWalkErrors)
          ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
        if (CH_WALK_PATH(a)) {
          mem_Free(CH_WALK_PATH(a));
          CH_WALK_PATH(a) = 0;
        }
        ch_RemoveAction(a);
        return 0;
      }
    }
  }
  if (!a->walk.cur ||
      (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY) & CH_ANIM_STOPPED))) {
    if ((a->walk.flags & CH_WALK_TARGET) && a->walk.cur % 4 == 0 &&
        !d3_VecEqual(d3_WorldVec(&a->walk.tpos), ch_Pos(ch_BodyOf(a->walk.target)), 70.0f))
      ch_PathToTarget(a);
    a->walk.cur++;
    if (ch_Walk(ch)->contactSteps > 0 && !--ch_Walk(ch)->contactSteps)
      memset(ch_Walk(ch)->contacts, 0, sizeof ch_Walk(ch)->contacts);
    if (a->walk.cur >= a->walk.pathLen) {
      if (CH_WALK_PATH(a)) {
        mem_Free(CH_WALK_PATH(a));
        CH_WALK_PATH(a) = 0;
      }
      if (a->walk.flags & CH_WALK_DEST) {
        if (ch_Scene(ch) == d3_Scenes_afa5 && a->walk.retries > 4)
          a->walk.flags &= ~CH_WALK_DEST;
        if (!d3_VecEqual(ch_Pos(ch), d3_WorldVec(&a->walk.dest), 5.0f)) {
          a->walk.end.x = a->walk.dest.x;
          a->walk.end.y = a->walk.dest.y;
          a->walk.end.z = a->walk.dest.z;
          ch_SetAnimStop(ch, ch_Puppet(ch)->slot, a->walk.end.x, a->walk.end.y, a->walk.end.z);
          dx = ch_Pos(ch)->x - a->walk.end.x;
          dy = ch_Pos(ch)->y - a->walk.end.y;
          dz = ch_Pos(ch)->z - a->walk.end.z;
          a->walk.angle = -1.0f;
          f = (float)sqrt(dx * dx + dy * dy + dz * dz);
          a->walk.dist = f;
          ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 5.0f);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
          ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
          a->walk.retries++;
          return 0;
        }
        ch_MoveBody(ch, d3_WorldVec(&a->walk.dest));
        ch_PlaceOnGround(ch, 1);
      }
      ch_StopAnim(ch);
      if (ch_MarkWalkErrors)
        ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
      ch_RemoveAction(a);
      return 0;
    }
    d3sm_GetVertex(h, CH_WALK_PATH(a)[a->walk.cur].x,
                   CH_WALK_PATH(a)[a->walk.cur].z, d3_WorldVec(&a->walk.end));
    a->walk.end.x += ch_PathOffset.x;
    a->walk.end.y += ch_PathOffset.y;
    a->walk.end.z += ch_PathOffset.z;
    a->walk.angle = d3_YawTo(CH_OBJ(ch), d3_WorldVec(&a->walk.end));
    dx = ch_Pos(ch)->x - a->walk.end.x;
    dy = ch_Pos(ch)->y - a->walk.end.y;
    dz = ch_Pos(ch)->z - a->walk.end.z;
    f = (float)sqrt(dx * dx + dy * dy + dz * dz);
    a->walk.dist = f;
    if (ch_Puppet(ch)->slot) {
      if (a->walk.cur >= a->walk.pathLen - 1 && a->walk.pathLen > 1) {
        if (ch->kind & 8)
          speed = 24.0f;
        else if (ch->kind & 0x10)
          speed = 64.0f;
        else
          speed = 8.0f;
      } else {
        if (ch->kind & 8)
          speed = 45.0f;
        else if (ch->kind & 0x10)
          speed = 75.0f;
        else
          speed = 15.0f;
      }
      if (ch_Scene(ch)->map)
        speed *= 3.0;
      ch_SetAnimStop(ch, ch_Puppet(ch)->slot, a->walk.end.x, a->walk.end.y, a->walk.end.z);
      ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, speed);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
      ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
    }
  }
  return 1;
}
/* 0x4093d0, walk actions: turns the character towards the next path cell; a->walk.angle < 0 left,
   > 0 right; 0: checks that the character did not walk past the cell */

void ch_WalkRotate(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3OBJECT *o;
  float ang, r, step;
  double rot;
  D3VECTOR4 d, p;
  char buf[0x100];

  if (a->walk.angle < 0.0f) {
    o = CH_OBJ(ch);
    ang = d3_YawTo(o, d3_WorldVec(&a->walk.end));
    rot = ch_Rot(ch)->y;
    a->walk.angle = ang;
    if (!(ang <= 0.04 && ang >= -0.04)) {
      step = (ch_Time - ch_LastUpdate) / 1.1f;
      if (ch->kind & 8)
        step *= 0.4f;
      else if (ch->kind & 0x10)
        step *= 1.4f;
      if (fabs(ang) > 2.0943952f && !(ch->kind & 8))
        ch_Walk(ch)->speedScale = 0.4f;
      if (fabs(ang) > 1.5707964f)
        step *= 0.19999999f;
      else if (fabs(ang) > 1.0471976f)
        step *= 0.14f;
      else if (fabs(ang) > 0.5235988f)
        step *= 0.06f;
      else
        step *= 0.04f;
      r = rot - step;
      r = (float)fmod(r, 6.2831855f);
      if (r < 0.0)
        r += 6.2831855f;
      if (r < ang + ch_Rot(ch)->y) {
        r = ang + ch_Rot(ch)->y;
        a->walk.angle = 0.0f;
      }
    } else {
      r = ang + ch_Rot(ch)->y;
      a->walk.angle = 0.0f;
    }
    ch_TurnBodyXYZ(ch, ch_Rot(ch)->x, r, ch_Rot(ch)->z);
  } else if (a->walk.angle > 0.0f) {
    o = CH_OBJ(ch);
    ang = d3_YawTo(o, d3_WorldVec(&a->walk.end));
    rot = ch_Rot(ch)->y;
    a->walk.angle = ang;
    if (!(ang <= 0.04 && ang >= -0.04)) {
      step = (ch_Time - ch_LastUpdate) / 1.1f;
      if (ch->kind & 8)
        step *= 0.4f;
      else if (ch->kind & 0x10)
        step *= 0.8f;
      if (fabs(ang) > 2.0943952f && !(ch->kind & 8))
        ch_Walk(ch)->speedScale = 0.4f;
      if (fabs(ang) > 1.5707964f)
        step *= 0.19999999f;
      else if (fabs(ang) > 1.0471976f)
        step *= 0.14f;
      else if (fabs(ang) > 0.5235988f)
        step *= 0.06f;
      else
        step *= 0.04f;
      r = rot + step;
      r = (float)fmod(r, 6.2831855f);
      if (r < 0.0)
        r += 6.2831855f;
      if (r > ang + ch_Rot(ch)->y) {
        r = ang + ch_Rot(ch)->y;
        a->walk.angle = 0.0f;
      }
    } else {
      r = ang + ch_Rot(ch)->y;
      a->walk.angle = 0.0f;
    }
    ch_TurnBodyXYZ(ch, ch_Rot(ch)->x, r, ch_Rot(ch)->z);
  } else {
    p.x = ch_Pos(ch)->x;
    p.y = ch_Pos(ch)->y;
    p.z = ch_Pos(ch)->z;
    d.x = p.x - a->walk.end.x;
    d.y = p.y - a->walk.end.y;
    d.z = p.z - a->walk.end.z;
    if ((float)sqrt(d.x * d.x + d.y * d.y + d.z * d.z) > a->walk.dist * 1.4) {
      if (a->walk.cur >= a->walk.pathLen - 1)
        ch_SetPos(ch, d3_WorldVec(&a->walk.end), 0);
      if (ch_Puppet(ch)->slot)
        ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOPPED);
      sprintf(buf,
              "ch_WalkOnPathRotation(): Have missed my treshhold... %s [%f %f]",
              CH_OBJ(ch_ActBody(a))->name, a->walk.end.x, a->walk.end.z);
    }
  }
}
/* 0x4097d0, action callback 0x2d: walks along the path to the cell walk.x, walk.z in scene walk.scene */

void ch_ActWalk(CHACTION *a) {
  D3SM *h = ch_GetHMap(ch_ActBody(a));
  CHARACTER *ch = ch_ActBody(a);
  int ground;
  float f;
  char name[0x100];

  if (a->walk.flags & CH_WALK_ARRIVED) {
    if (!ch_Puppet(ch)->morph || (ch_AnimWord(ch, ch_Puppet(ch)->morph, CH_ANIM_LOOPS) & CH_ANIM_FINISHED))
      ch_RemoveAction(a);
    return;
  }
  if (a->stop) {
    sprintf(name, "%s_%s", "bewegung/gehen", ch->animSet);
    vfs_ToSlashes(name);
    if (ch_Puppet(ch)->slot)
      ch_ReleaseAnim(ch, (char *)ch_Puppet(ch)->slot->data);
    ch_Puppet(ch)->slot = 0;
    ch_FollowGround(a);
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    if (CH_WALK_PATH(a)) {
      mem_Free(CH_WALK_PATH(a));
      CH_WALK_PATH(a) = 0;
    }
    ch_RemoveAction(a);
    return;
  }
  if (a->walk.retryAt != -1) {
    if ((int)tb_GameTicks < a->walk.retryAt + 225)
      return;
    if (ch_Puppet(ch)->slot)
      ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, 1.0f);
    a->walk.retryAt = -1;
  }
  if (a->walk.flags & CH_WALK_RESTART) {
    a->walk.flags &= ~CH_WALK_RESTART;
    a->count = 0;
  }
  if (!a->count) {
    /* the port's: a shared walk in a building takes no time, as where its scene is not loaded (ch.c ch_PresQueue) */
    if (ch_Scene(ch)->dirty || ch_SharedInBuilding(a)) {
      ch_RemoveAction(a);
      return;
    }
    if (!ch_InitWalk(a, h))
      return;
  }
  if (a->walk.flags & CH_WALK_STOPANIM) {
    if (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS) & CH_ANIM_FINISHED)) {
      ch_ReleaseAnim(ch, (char *)ch_Puppet(ch)->slot->data);
      ch_EndTurn(ch);
      a->walk.flags &= ~CH_WALK_STOPANIM;
    } else if (ch_Puppet(ch)->slot)
      return;
    else
      a->walk.flags &= ~CH_WALK_STOPANIM;
  }
  if (!a->walk.started) {
    if (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS) & CH_ANIM_FINISHED)) {
      if (!ch_StartWalkAnim(a, h))
        return;
    } else if (!ch_Puppet(ch)->slot) {
      if (!ch_StartWalkAnim(a, h))
        return;
    }
  }
  if (!a->walk.started && !ch_Puppet(ch)->slot) {
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    if (CH_WALK_PATH(a)) {
      mem_Free(CH_WALK_PATH(a));
      CH_WALK_PATH(a) = 0;
    }
    ch_RemoveAction(a);
    return;
  }
  if (!a->walk.started && ch_Puppet(ch)->slot)
    return;
  ground = ch_FollowGround(a);
  ch_WalkSound(a, ground);
  if (ch_Walk(ch)->speedScale < 1.0)
    ch_Walk(ch)->speedScale += 0.01f;
  if (CH_WALK_PATH(a) && !ch_NextWaypoint(a, h))
    return;
  if (!CH_WALK_PATH(a) && (a->walk.flags & CH_WALK_DEST) && ch_Puppet(ch)->slot &&
      (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY) & CH_ANIM_STOPPED)) {
    ch_StopAnim(ch);
    if (ch_MarkWalkErrors)
      ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
    a->walk.flags |= CH_WALK_ARRIVED;
    ch_MoveBody(ch, d3_WorldVec(&a->walk.dest));
    /* the port's: forced by the body's own scene; the original's d3_CurrentScene is the scene this machine shows,
       which placed a town body differently on a machine that showed an interior */
    ch_PlaceOnGround(ch, !ch_InTown(ch));
    return;
  }
  ch_WalkRotate(a);
  if (ground && ground != 13 && ch_Puppet(ch)->slot) {
    f = 0.7f;
    if (ch->group == -1 && CH_OBJ(ch)->owner)
      f = ch_WalkSpeedFactor(ch);
    if (ch->kind & 8) {
      if (ground == 11 || ground == 6)
        ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, ch->walkSpeed * ch_Walk(ch)->speedScale * f * 1.9f);
      else
        ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, ch->walkSpeed * ch_Walk(ch)->speedScale * f * 1.7f);
    } else {
      if (ground == 11 || ground == 6)
        ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, ch->walkSpeed * ch_Walk(ch)->speedScale * f * 2.5f);
      else
        ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, ch->walkSpeed * ch_Walk(ch)->speedScale * f * 2.2f);
    }
  }
}
/* 0x409bd0, action callback 0x3a: walks along the cells of CH_WALK_PATH(a) (0x100 cells, filled by the caller;
   empty cells are skipped) to the cell walk.x, walk.z in scene walk.scene; both turn branches scale by
   0.19999999f (the original's constant is 0x3e4ccccc, not 0.2f) */

void ch_ActWalkCells(CHACTION *a) {
  /* clang-format off */
    D3SM *h = ch_GetHMap(ch_ActBody(a));
    CHARACTER *ch = ch_ActBody(a);
    int x, z, i, n, ground, restart;
    CHPATHPT *pts, *pt;
    D3ANIMSLOT *s;
    D3OBJECT *o;
    float speed, f, ang, r, step, dx, dy, dz;
    double rot;
    D3VECTOR4 d, p;
    void *snd;
    D3ANIMDATA *ad;
    char name[0x100];
    char name2[0x80];

    if (a->walk.retryAt != -1) {
        if ((int)tb_GameTicks < a->walk.retryAt + 200)
            return;
        if (ch_Puppet(ch)->slot)
            ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, 1.0f);
        a->walk.retryAt = -1;
    }
    if (!a->count) {
        if (ch_Puppet(ch)->morph) {
            ch_MorphName(ch, name);
            ch_ReleaseAnim(ch, name);
            ad = d3_FindAnim(name);
            d3anim_Release(ad, 1);
            ch_Puppet(ch)->morph = 0;
        }
        ch_ReleaseAnims(ch);
        ch_Walk(ch)->speedScale = 1.0f;
        ch_SetNext(ch, 0, 0);
        ch_Puppet(ch)->morph = 0;
        ch_Puppet(ch)->slot = 0;
        ch_SetFlag(ch_ActBody(a), CH_WALKING, 0);
        CH_WALK_PATH(a) = 0;
        memset(ch_Walk(ch)->contacts, 0, sizeof ch_Walk(ch)->contacts);
        x = a->walk.x;
        z = a->walk.z;
        if (d3t_SceneIndex(ch_Scene(ch)) != a->walk.scene || ch_SharedInBuilding(a)) {
            ch_RemoveAction(a);
            return;
        }
        CH_WALK_PATH(a) = mem_Alloc(0x100 * sizeof(CHPATHPT), "ch_t:waypoints");
        if (!CH_WALK_PATH(a))
            __debugbreak();
        a->walk.pathLen = 0x100;
        a->walk.cur = 0;
        for (i = 0; i < 0x100; i++) {
            CH_WALK_PATH(a)[i].x = 0;
            CH_WALK_PATH(a)[i].z = 0;
        }
        d3sm_GetVertex(h, CH_WALK_PATH(a)[0].x, CH_WALK_PATH(a)[0].z, d3_WorldVec(&a->walk.end));
        d3sm_GetVertex(h, x, z, d3_WorldVec(&a->walk.end));
        a->walk.started = 0;
        return;
    }
    if (!a->walk.started) {
        /* @original tests ch->slot again after the finished test (`slot && finished`, else `!slot`): the
           single `!slot || finished` is other code */
        restart = 0;
        if (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS) & CH_ANIM_FINISHED))
            restart = 1;
        else if (!ch_Puppet(ch)->slot)
            restart = 1;
        if (restart) {
            ch_SetNext(ch, 0, 0);
            if (ch_Puppet(ch)->morph) {
                ch_MorphName(ch, name);
                ch_ReleaseAnim(ch, name);
                ad = d3_FindAnim(name);
                d3anim_Release(ad, 1);
                ch_Puppet(ch)->morph = 0;
            }
            ch_ReleaseAnims(ch);
            if (!CH_OBJ(ch)->info)
                ch_InflateModel(ch);
            if (ch_Puppet(ch)->transport)
                s = ch_AttachAni(ch, "bewegung/karren_ziehen", 1);
            else
                s = ch_AttachAni(ch, "bewegung/gehen", 1);
            if (!(ch_Puppet(ch)->slot = s)) {
                if (ch_MarkWalkErrors)
                    ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
                if (CH_WALK_PATH(a)) {
                    mem_Free(CH_WALK_PATH(a));
                    CH_WALK_PATH(a) = 0;
                }
                ch_RemoveAction(a);
                return;
            }
            ch_SetAnimWord(ch, s, CH_ANIM_LOOPS, CH_ANIM_ONCE, 0);
            s = ch_Puppet(ch)->slot;
            ch_SetAnimWord(ch, s, CH_ANIM_ROOT, 3, 1);
            ch_SetAnimStop(ch, ch_Puppet(ch)->slot, a->walk.end.x, a->walk.end.y, a->walk.end.z);
            if (ch->kind & 8)
                ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 30.0f);
            else if (ch->kind & 0x10)
                ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 60.0f);
            else
                ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, 15.0f);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOP_AT);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
            a->walk.started = 1;
        }
    }
    if (a->stop) {
        sprintf(name2, "%s_%s", "bewegung/gehen", ch_ActBody(a)->animSet);
        vfs_ToSlashes(name2);
        if (ch_Puppet(ch)->slot)
            ch_ReleaseAnim(ch, (char *)ch_Puppet(ch)->slot->data);
        ch_Puppet(ch)->slot = 0;
        ch_FollowGround(a);
        if (ch_MarkWalkErrors)
            ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
        if (CH_WALK_PATH(a)) {
            mem_Free(CH_WALK_PATH(a));
            CH_WALK_PATH(a) = 0;
        }
        ch_RemoveAction(a);
        return;
    }
    if (!a->walk.started && !ch_Puppet(ch)->slot) {
        if (ch_MarkWalkErrors)
            ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
        if (CH_WALK_PATH(a)) {
            mem_Free(CH_WALK_PATH(a));
            CH_WALK_PATH(a) = 0;
        }
        ch_RemoveAction(a);
        return;
    }
    if (!a->walk.started && ch_Puppet(ch)->slot)
        return;
    ground = ch_FollowGround(a);
    if (ch_Puppet(ch)->slot && ch_SndLib && d3_DefaultScene == ch_Scene(ch) && ch_CurrentGroup == ch->group
        && ch_AnimFrame(ch, ch_Puppet(ch)->slot) != CH_STEP_FRAME(a)) {
        if (ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 4 || ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 12
            || ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 18 || ch_AnimFrame(ch, ch_Puppet(ch)->slot) == 24) {
            if ((ch->kind & 1) && ch_StepSounds < 3 && d3t_SceneIndex(ch_Scene(ch))) {
                if (ch_Scene(ch)->map) {
                    strcpy(name, "Normal_s");
                    if (ground == 6 || ground == 11)
                        strcpy(name, "Stein_s");
                    else if (ground == 3)
                        strcpy(name, "Erde_s");
                    else if (ground == 4)
                        strcpy(name, "Wiese_s");
                    else if (ground == 8)
                        strcpy(name, "Stein_s");
                    else if (ground == 10)
                        strcpy(name, "Pfuetze_s");
                    snd = sb_GetSample(ch_SndLib, name);
                } else
                    snd = sb_GetSample(ch_SndLib, ch_StepSample);
                if (snd) {
                    d3snd_PlayAt(snd, CH_OBJ(ch), 40, 500.0f);
                    ch_StepSounds++;
                }
            }
            CH_STEP_FRAME(a) = ch_AnimFrame(ch, ch_Puppet(ch)->slot);
        }
    }
    if (ch_Walk(ch)->speedScale < 1.0)
        ch_Walk(ch)->speedScale += 0.01f;
    if (!a->walk.cur ||
      (ch_Puppet(ch)->slot && (ch_AnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY) & CH_ANIM_STOPPED))) {
        pts = CH_WALK_PATH(a);
        n = a->walk.cur + 1;
        if (!pts[n].x && !pts[n].z && n < a->walk.pathLen) {
            for (i = n, pt = &pts[n]; i < min(0x100, n + 32); i++, pt++) {
                if (pt->x || pt->z) {
                    a->walk.cur = i - 1;
                    goto next;
                }
            }
            if (i != n) {
                ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_PLAYING, 0);
                ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOPPED);
                ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, 0, CH_ANIM_FINISHED);
                return;
            }
        }
next:
        a->walk.cur++;
        if (a->walk.cur >= a->walk.pathLen) {
            ch_StopAnim(ch);
            if (ch_MarkWalkErrors)
                ch_SetFlag(ch_ActBody(a), CH_WALKING, 1);
            if (CH_WALK_PATH(a)) {
                mem_Free(CH_WALK_PATH(a));
                CH_WALK_PATH(a) = 0;
            }
            ch_RemoveAction(a);
            return;
        }
        d3sm_GetVertex(h, pts[a->walk.cur].x, pts[a->walk.cur].z, d3_WorldVec(&a->walk.end));
        a->walk.angle = d3_YawTo(CH_OBJ(ch), d3_WorldVec(&a->walk.end));
        dx = ch_Pos(ch)->x - a->walk.end.x;
        dy = ch_Pos(ch)->y - a->walk.end.y;
        dz = ch_Pos(ch)->z - a->walk.end.z;
        f = (float)sqrt(dx * dx + dy * dy + dz * dz);
        a->walk.dist = f;
        if (ch_Puppet(ch)->slot) {
            if (a->walk.cur >= a->walk.pathLen - 1 && a->walk.pathLen > 1) {
                if (ch->kind & 8)
                    speed = 24.0f;
                else if (ch->kind & 0x10)
                    speed = 45.0f;
                else
                    speed = 8.0f;
            } else {
                if (ch->kind & 8)
                    speed = 45.0f;
                else if (ch->kind & 0x10)
                    speed = 60.0f;
                else
                    speed = 15.0f;
            }
            if (ch_Scene(ch)->map)
                speed *= 3.0;
            ch_SetAnimStop(ch, ch_Puppet(ch)->slot, a->walk.end.x, a->walk.end.y, a->walk.end.z);
            ch_SetAnimRadius(ch, ch_Puppet(ch)->slot, speed);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_PLAYING);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, CH_ANIM_STOPPED, 0);
            ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_LOOPS, CH_ANIM_FINISHED, 0);
        }
    }
    if (a->walk.angle < 0.0f) {
        o = CH_OBJ(ch_ActBody(a));
        ang = d3_YawTo(o, d3_WorldVec(&a->walk.end));
        rot = ch_Rot(ch)->y;
        a->walk.angle = ang;
        if (!(ang <= 0.04 && ang >= -0.04)) {
            step = (ch_Time - ch_LastUpdate) / 1.1f;
            if (ch->kind & 8)
                step *= 0.4f;
            else if (ch->kind & 0x10)
                step *= 1.4f;
            if (fabs(ang) > 2.0943952f && !(ch->kind & 8))
                r = rot - step * 0.32f;
            else if (fabs(ang) > 1.5707964f)
                r = rot - step * 0.19999999f;
            else if (fabs(ang) > 1.0471976f)
                r = rot - step * 0.14f;
            else if (fabs(ang) > 0.5235988f)
                r = rot - step * 0.08f;
            else
                r = rot - step * 0.04f;
            r = (float)fmod(r, 6.2831855f);
            if (r < 0.0)
                r += 6.2831855f;
            if (r < ang + ch_Rot(ch)->y)
                r = ang + ch_Rot(ch)->y;
        } else {
            r = ang + ch_Rot(ch)->y;
            a->walk.angle = 0.0f;
        }
        ch_TurnBodyXYZ(ch, ch_Rot(ch)->x, r, ch_Rot(ch)->z);
    } else if (a->walk.angle > 0.0f) {
        o = CH_OBJ(ch_ActBody(a));
        ang = d3_YawTo(o, d3_WorldVec(&a->walk.end));
        rot = ch_Rot(ch)->y;
        a->walk.angle = ang;
        if (ang <= 0.04 && ang >= -0.04) {
            r = ang + ch_Rot(ch)->y;
            a->walk.angle = 0.0f;
        } else {
            step = (ch_Time - ch_LastUpdate) / 1.1f;
            if (ch->kind & 8)
                step *= 0.4f;
            else if (ch->kind & 0x10)
                step *= 1.4f;
            if (fabs(ang) > 2.0943952f && !(ch->kind & 8))
                r = rot - step * 0.32f;
            else if (fabs(ang) > 1.5707964f)
                r = rot + step * 0.19999999f;
            else if (fabs(ang) > 1.0471976f)
                r = rot + step * 0.14f;
            else if (fabs(ang) > 0.5235988f)
                r = rot + step * 0.08f;
            else
                r = rot + step * 0.04f;
            r = (float)fmod(r, 6.2831855f);
            if (r < 0.0)
                r += 6.2831855f;
            if (r > ang + ch_Rot(ch)->y)
                r = ang + ch_Rot(ch)->y;
        }
        ch_TurnBodyXYZ(ch, ch_Rot(ch)->x, r, ch_Rot(ch)->z);
    } else {
        p.x = ch_Pos(ch)->x;
        p.y = ch_Pos(ch)->y;
        p.z = ch_Pos(ch)->z;
        d.x = p.x - a->walk.end.x;
        d.y = p.y - a->walk.end.y;
        d.z = p.z - a->walk.end.z;
        if ((float)sqrt(d.x * d.x + d.y * d.y + d.z * d.z) > a->walk.dist * 1.2) {
            if (a->walk.cur >= a->walk.pathLen - 1)
                ch_SetPos(ch_ActBody(a), d3_WorldVec(&a->walk.end), 0);
            if (ch_Puppet(ch)->slot)
                ch_SetAnimWord(ch, ch_Puppet(ch)->slot, CH_ANIM_PLAY, 0, CH_ANIM_STOPPED);
            sprintf(name, "ch_WalkOnPath(): Have missed my treshhold... %s [%f %f]", CH_OBJ(ch_ActBody(a))->name,
                    a->walk.end.x, a->walk.end.z);
        }
    }
    if (ground && ground != 13 && ch_Puppet(ch)->slot) {
        f = 0.7f;
        if (ch->group == -1 && CH_OBJ(ch)->owner) {
            f = ch_WalkSpeedFactor(ch);
            if (!ch_Puppet(ch)->transport)
                f += 0.2f;
        }
        if (ch->kind & 8) {
            if (ground == 11 || ground == 6)
                ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, (f * ch->walkSpeed) * ch_Walk(ch)->speedScale * 1.9f);
            else
                ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, (f * ch->walkSpeed) * ch_Walk(ch)->speedScale * 1.7f);
        } else {
            if (ground == 11 || ground == 6)
                ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, (f * ch->walkSpeed) * ch_Walk(ch)->speedScale * 2.5f);
            else
                ch_SetAnimSpeed(ch, ch_Puppet(ch)->slot, (f * ch->walkSpeed) * ch_Walk(ch)->speedScale * 2.2f);
        }
    }
  /* clang-format on */
}

/* ---- 0x40a900..0x40b8a0 (worker ch6) ---- */
/* The TU ends at 0x40b580; the script builtins after it are in evtc.c. */

/* 0x40a900, queues a walk to the object's position */
CHACTION *ch_WalkToObject(CHARACTER *ch, D3OBJECT *obj) {
  CHACTION *a = 0;
  struct D3SM *h;
  int x, z;
  float y;
  D3VECTOR4 pos;

  d3_PointToWorld(obj, &obj->pos, &pos.v);
  h = obj->scene->hmap;
  if (!h)
    h = ch_GetSceneHMap(obj->scene);
  if (d3_GetHeightAt(h, &pos.v, &x, &z, &y)) {
    a = ch_AddAction(ch, 0x2d, x, z, d3t_SceneIndex(obj->scene));
    if (a) {
      a->walk.flags |= CH_WALK_DEST;
      a->walk.dest.x = pos.x;
      a->walk.dest.y = pos.y;
      a->walk.dest.z = pos.z;
    }
  }
  return a;
}
/* 0x40a9c0, action callback 0x39: walks to a random dummy object if the character is in scene walkToDummy.scene */

void ch_ActWalk2RndDummy(CHACTION *a) {
  struct D3SM *h;
  int cur, scene;
  D3OBJECT *obj;
  CHACTION *w;
  int x, z;
  float y;
  D3VECTOR4 pos;

  if (!a->count) {
    h = ch_GetHMap(ch_ActBody(a));
    cur = d3_CurrentScene;
    scene = d3t_SceneIndex(ch_Scene(ch_ActBody(a)));
    if (scene != ch_SceneSlot(a->walkToDummy.scene)) {
      ch_RemoveAction(a);
      return;
    }
    d3if_SelectScene(scene, 1);
    obj = ch_FindDummyFor(ch_ActBody(a));
    if (obj && h) {
      d3_PointToWorld(obj, &obj->pos, &pos.v);
      if (d3_GetHeightAt(h, &pos.v, &x, &z, &y)) {
        w = ch_InsertAction(ch_ActBody(a), a, 0x2d, x, z, scene);
        if (w) {
          w->walk.flags |= CH_WALK_DEST;
          w->walk.dest.x = pos.x;
          w->walk.dest.y = pos.y;
          w->walk.dest.z = pos.z;
        }
      }
    }
    ch_RemoveAction(a);
    d3if_SelectScene(cur, 1);
  }
}
/* 0x40aaf0, queues a walk to the object, then a turn to the object's direction */

void ch_WalkToObjectTurn(CHARACTER *ch, D3OBJECT *obj) {
  struct D3SM *h;
  CHACTION *a;
  int x, z;
  float y, ang;
  D3VECTOR4 pos, dir;

  h = ch_GetHMap(ch);
  d3_PointToWorld(obj, &obj->pos, &pos.v);
  d3_DirToWorld(obj, &d3_ZAxis.v, &dir.v);
  ang = d3_VecAngle(&d3_ZAxis.v, &dir.v);
  if (d3_GetHeightAt(h, &pos.v, &x, &z, &y)) {
    a = ch_AddAction(ch, 0x2d, x, z, d3t_SceneIndex(obj->scene));
    if (a) {
      a->walk.flags |= CH_WALK_DEST;
      a->walk.dest.x = pos.x;
      a->walk.dest.y = pos.y;
      a->walk.dest.z = pos.z;
    }
    ch_AddAction(ch, 7, (int)(-ang * 180.0 / 3.1415927f), 1);
  }
}
/* 0x40abd0, action callback 0x37: shows (visibility.shown != 0) or hides the character */

void ch_ActSetVisible(CHACTION *a) {
  if (!a->count) {
    ch_ActShow(a, a->visibility.shown);
    ch_RemoveAction(a);
  }
}
/* 0x40ac00, action callback 0x38: fades the character in (fade.fadeIn != 0) or out over 50 time units. The port's: a
   character in the town fades over its time whatever this machine shows; the original's ended at once where the
   town was not on screen (another group current), so its walk went on earlier there than on the machines that
   showed the town, and its wait for a neighbour (0x3b) looked at the shown scene only. A model this machine has not
   drawn yet (no D3OBJECT.info) fades too, where the original's ended at once, and so does a fight's body (flag
   0x8000), whose fight runs on every machine, whatever building a machine shows */

void ch_ActFade(CHACTION *a) {
  CHARACTER *ch = ch_ActBody(a);
  D3TEXFLAGS f;
  float t;
  CHARACTER *others[32];
  D3TEXFLAGS g;

  if (!a->count) {
    /* the port's: a shared body's fade in a building ends at once on every machine, with the visibility it has where
       the building is not shown; where it is, a fade-in is shown beside the queue (ch_ShowFadeIn) and a fade-out by
       the stand-in of its move (ch_LeaveScene) */
    if (ch_SharedInBuilding(a)) {
      if (CH_OBJ(ch)->info && ch_ShownHere(ch)) {
        ch_SetFlag(ch, CH_HIDDEN, ch->group != -1 || !a->fade.fadeIn);
        if (a->fade.fadeIn)
          ch_ShowFadeIn(ch);
      } else
        ch_SetVisible(ch, ch->group == -1 && a->fade.fadeIn);
      goto done;
    }
    if (!CH_OBJ(ch)->material)
      goto done;
    if ((ch_CurrentGroup != ch->group || ch_CurrentScriptGroup != ch->scriptGroup) && !ch_InTown(ch) &&
        !ch_Flag(ch, CH_FIGHT_BODY)) {
      ch_ActShow(a, ch->group == -1 && a->fade.fadeIn);
      goto done;
    }
    ch_ActShow(a, 1);
    memset(&g, 0, sizeof(g));
    g.b[2] &= 0xfe;
    g.b[0] = 0xff;
    d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, g);
    if (ch_Puppet(ch)->transport)
      d3_SetObjectAlpha(ch_Puppet(ch)->transport->obj, ch_Puppet(ch)->transport->obj->info, g);
    if (ch_Puppet(ch)->lowPolyBody)
      d3_SetObjectAlpha(ch_Puppet(ch)->lowPolyBody, ch_Puppet(ch)->lowPolyBody->info, g);
    a->fade.start = (float)((int)tb_GameTicks - 1);
    ch_SetFlag(ch, CH_NOFADE, 0);
    ch_SetPFlag(ch, CHP_FADING, 1);
  }
  t = a->fade.fadeIn ? ((float)(int)tb_GameTicks - a->fade.start) * 0.02f
                 : 1.0f - ((float)(int)tb_GameTicks - a->fade.start) * 0.02f;
  if (!(t > 0.0f))
    t = 0.0f;
  else if (!(t < 1.0f))
    t = 1.0f;
  if ((ch_Scene(ch) == d3_DefaultScene || ch_InTown(ch) || ch_Flag(ch, CH_FIGHT_BODY)) && a->fade.fadeIn &&
      !ch_Flag(ch, CH_NOFADE) && t < 0.1 &&
      ch_FindNear(ch, others, 30.0f)) {
    a->fade.start = (float)((int)tb_GameTicks - 1);
    ch_SetFlag(others[0], CH_NOFADE, 1);
    ch_InsertAction(ch, a, 0x3b, 75);
    return;
  }
  t *= 255.0f;
  memset(&f, 0, sizeof(f));
  f.b[2] &= 0xfe;
  f.b[0] = (unsigned char)t;
  if (t != 255.0f && t != 0.0f) {
    d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
    if (ch_Puppet(ch)->transport)
      d3_SetObjectAlpha(ch_Puppet(ch)->transport->obj, ch_Puppet(ch)->transport->obj->info, f);
    if (ch_Puppet(ch)->lowPolyBody)
      d3_SetObjectAlpha(ch_Puppet(ch)->lowPolyBody, ch_Puppet(ch)->lowPolyBody->info, f);
  }
  if (t == 0.0f || t == 255.0f) {
    ch_SetPFlag(ch, CHP_FADING, 0);
    f.b[2] &= 0xfe;
    f.b[0] = 0xff;
    d3_SetObjectAlpha(CH_OBJ(ch), CH_OBJ(ch)->info, f);
    if (ch_Puppet(ch)->transport)
      d3_SetObjectAlpha(ch_Puppet(ch)->transport->obj, ch_Puppet(ch)->transport->obj->info, f);
    if (ch_Puppet(ch)->lowPolyBody)
      d3_SetObjectAlpha(ch_Puppet(ch)->lowPolyBody, ch_Puppet(ch)->lowPolyBody->info, f);
    if (t == 0.0f)
      ch_ActShow(a, 0);
    else if (t == 255.0f)
      ch_ActShow(a, 1);
  done:
    ch_RemoveAction(a);
  }
}
/* 0x40af50, action callback 0x3b: waits wait.length milliseconds */

void ch_ActWait(CHACTION *a) {
  if (!a->count)
    a->wait.start = (int)tb_GameTicks;
  if (tb_GameTicks > (unsigned)(a->wait.start + a->wait.length) || a->stop)
    ch_RemoveAction(a);
}
/* 0x40af90, drops the character's current group and its script group (-1: none) and the two saved
   scenes; main_StartGame calls it when it starts a game. The port's: and the free slots' generations */

void ch_Reset(void) {
  ch_CurrentScriptGroup = ch_CurrentGroup = -1;
  ch_Saved1 = ch_Saved0 = 0;
  ch_ResetGenerations();
}
/* 0x40afb0, clears the action pools and declares the actions */

int ch_Open(void) {
  memset(ch_Queue, 0, sizeof(ch_Queue));
  memset(ch_PresQueue, 0, sizeof(ch_PresQueue));
  memset(ch_ActDefinitionsTbl, 0, sizeof(ch_ActDefinitionsTbl));
  memset(ch_List, 0, sizeof(ch_List));
  ch_DeclareAction(7, ch_ActTurn, 1, "bewegung/dreh_90_rechts", 2);
  ch_DeclareAction(0, ch_ActAnimOnce, 1, "", 0);
  ch_DeclareAction(0x17, ch_ActPlay, 1, "", 0);
  ch_DeclareAction(0x2d, ch_ActWalk, 1, "bewegung/gehen", 3);
  ch_DeclareAction(0x3a, ch_ActWalkCells, 1, "bewegung/gehen", 3);
  ch_DeclareAction(0x39, ch_ActWalk2RndDummy, 1, "", 1);
  ch_DeclareAction(0x2e, ch_ActPlay, 1, "", 1);
  ch_DeclareAction(0x2f, ch_ActSitDown, 1, "", 0);
  ch_DeclareAction(0x30, ch_ActStandUp, 1, "", 0);
  ch_DeclareAction(0x31, ch_ActTakingObject, 1, "", 0);
  ch_DeclareAction(0x32, ch_ActDroppingObject, 1, "", 0);
  ch_DeclareAction(0x33, ch_ActMove2Universe, 1, "", 3);
  ch_DeclareAction(0x35, ch_ActTurnTo, 1, "", 1);
  ch_DeclareAction(0x36, ch_ActPlayOnce, 1, "", 0);
  ch_DeclareAction(0x37, ch_ActSetVisible, 1, "", 1);
  ch_DeclareAction(0x38, ch_ActFade, 1, "", 1);
  ch_DeclareAction(0x3b, ch_ActWait, 1, "", 1);
  ch_DeclareAction(0x34, ch_ActUsingGate, 1, "", 5);
  memset(ch_Fades, 0, sizeof(ch_Fades));
  ch_PathMap = ch_MapAlloc(60.0f);
  return 1;
}
/* 0x40b1a0, frees the walk paths and the characters and clears the action pools */

void ch_Close(void) {
  int i;

  if (ch_PathMap)
    ch_MapFree(ch_PathMap);
  for (i = 0; i < CH_QUEUE; i++) {
    if (ch_Queue[i].type == '-' && CH_WALK_PATH(&ch_Queue[i])) {
      CHPATHPT **p = &CH_WALK_PATH(&ch_Queue[i]);

      mem_Free(*p);
      *p = 0;
    }
  }
  for (i = 0; i < CH_PRES_QUEUE; i++)
    if ((ch_PresQueue[i].type == '-' || ch_PresQueue[i].type == 0x3a) && CH_WALK_PATH(&ch_PresQueue[i])) {
      mem_Free(CH_WALK_PATH(&ch_PresQueue[i]));
      CH_WALK_PATH(&ch_PresQueue[i]) = 0;
    }
  for (i = 0; i < CH_MAX; i++)
    if (ch_List[i])
      ch_Delete(ch_List[i]);
  memset(ch_Queue, 0, sizeof(ch_Queue));
  memset(ch_PresQueue, 0, sizeof(ch_PresQueue));
}
/* 0x40b240, deletes every live character and empties ch_List (ls_LoadGame clears the old game with it). The port's:
   the slots' generations start again */

void ch_DeleteAll(void) {
  int i;

  for (i = 0; i < CH_MAX; i++) {
    if (ch_List[i]) {
      ch_Delete(ch_List[i]);
      ch_List[i] = 0;
    }
  }
  ch_ResetGenerations();
}
/* 0x40b270, a cleared queue entry appended to the character's queue */

CHACTION *ch_NewAction(CHARACTER *ch) { return ch_NewActionIn(ch, ch_ActionList(ch)); }
/* 0x40b2f0, appends action type to the character's queue; the action's arguments follow */

CHACTION *ch_AddAction(CHARACTER *ch, unsigned int type, ...) {
  /* clang-format off */
    CHACTION *a;
    int i, list;
    int v[0x30];
    va_list args;

    if (!ch)
        return 0;
    if (!ch_ActDefinitionsTbl[type].func)
        type = 0;
    va_start(args, type);
    for (i = 0; i < ch_ActDefinitionsTbl[type].nargs; i++)
        v[i] = va_arg(args, int);
    va_end(args);
    list = ch_ActionList(ch);
    if (list == CH_LIST_SHARED && ch_ParksWalkOf(ch, type, v))
        return ch_ParkWalk(ch, type, v);
    a = ch_NewActionIn(ch, list);
    if (!a)
        return 0;
    a->inUse = 1;
    a->type = type;
    ch_SetActBody(a, ch);
    a->count = 0;
    for (i = 0; i < ch_ActDefinitionsTbl[a->type].nargs; i++)
        a->queuedArgs[i] = v[i];
    ch_KeyQueuedScene(a);
    ch_SetActNext(a, 0);
    a->started = 0;
    if (type == 0x33) {
        if (a->queuedArgs[1] != -1 && a->queuedArgs[2] == -1)
            __debugbreak();
        if ((!a->queuedArgs[0] && a->queuedArgs[1] != -1) || (a->queuedArgs[0] && a->queuedArgs[1] == -1)) {
            ch_RemoveAction(a);
            return 0;
        }
    }
    ch_CheckQueue(ch, a);
    if (ch_ActDefinitionsTbl[a->type].func == ch_ActAnimOnce)
        a->queuedArgs[0] = a->type;
    return a;
  /* clang-format on */
}
/* 0x40b400, like ch_AddAction, with the callback (CH_CB_*) called at the animation frame "frame"; no queue check */

CHACTION *ch_AddActionCB(CHARACTER *ch, int callback, unsigned char frame,
                         unsigned int type, ...) {
  CHACTION *a;
  int i;
  va_list args;

  if (!ch)
    return 0;
  if (!ch_ActDefinitionsTbl[type].func)
    type = 0;
  a = ch_NewAction(ch);
  if (!a)
    return 0;
  a->inUse = 1;
  a->type = type;
  ch_SetActBody(a, ch);
  a->count = 0;
  va_start(args, type);
  for (i = 0; i < ch_ActDefinitionsTbl[a->type].nargs; i++)
    a->queuedArgs[i] = va_arg(args, int);
  ch_KeyQueuedScene(a);
  ch_SetActNext(a, 0);
  a->started = 0;
  a->callback = callback;
  a->callbackFrame = frame;
  if (ch_ActDefinitionsTbl[a->type].func == ch_ActAnimOnce)
    a->queuedArgs[0] = a->type;
  return a;
}
/* 0x40b4d0, drops the frame callbacks of all actions of characters in the scene. The port's: a shared action keeps
   its callback, which runs alike on every machine whatever each shows; this machine's display only mutes its sound,
   as the original's drop did */

void ch_ClearSceneCallbacks(D3SCENE *scene) {
  int i;

  for (i = 0; i < CH_QUEUE; i++) {
    if (ch_Queue[i].type && ch_Queue[i].inUse && ch_ActBody(&ch_Queue[i]) &&
        ch_Scene(ch_ActBody(&ch_Queue[i])) == scene && ch_Queue[i].callback == CH_CB_ANI_SOUND)
      CH_SOUND_MUTED(&ch_Queue[i]) = 1;
  }
  for (i = 0; i < CH_PRES_QUEUE; i++) {
    if (ch_PresQueue[i].inUse && ch_ActBody(&ch_PresQueue[i]) && ch_Scene(ch_ActBody(&ch_PresQueue[i])) == scene &&
        ch_PresQueue[i].callback)
      ch_PresQueue[i].callback = CH_CB_NONE;
  }
}
/* 0x40b530, attaches the sitting animation at its last frame */

void ch_SetSitAnim(CHARACTER *ch, char *name) {
  D3ANIMSLOT *s;

  ch_Puppet(ch)->sitSlot = s = ch_AttachAni(ch, name, 1);
  ch_Puppet(ch)->slot = 0;
  if (s) {
    ch_SetAnimFrame(ch, s, -1);
    ch_SetAnimWord(ch, s, CH_ANIM_LOOPS, 0xff, 1 | CH_ANIM_ONCE);
    ch_SetAnimWord(ch, s, CH_ANIM_ROOT, 3, 0); /* the sit animation must not move the character */
  }
}
