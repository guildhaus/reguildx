/* d3_wr_io.c -- Scene file writer. */
#line 1 "D:\\develop\\Units\\d3\\d3_interface.c"
/* d3_interface.c -- "D:\develop\Units\d3\d3_interface.c" (string at 0x5fbd94): the engine's object API
   (creating, deleting, showing objects) and the scene switch. Starts at 0x446e10 (after the d3_fl TU,
   whose last function is d3fl_SetShift at 0x446dc0) and ends before 0x44a2c0 (the scene writer after it is
   d3_wr_io.c).
   Functions are kept in their original order. Names are ours.
   @named_by leaked
   @boundary plausible */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <ctype.h>
#include <windows.h>
#define d3_SetParent                                                           \
  d3_SetParent_void /* d3.h declares it void; it returns char */
#include "d3.h"
#undef d3_SetParent
#include "d3_vec.h"
#include "d3_engine.h"
#include "d3_d3d.h"
#include "d3_fl.h"
#include "d3_interface.h"
#include "d3_wr_io.h"
#include "bio.h"
#include "d3_light.h"
#include "data_views.h"
#include "f3init.h"
#include "ch.h"
#include "d3_int_io.h"
#include "d3_io_t.h"
#include "d3_par.h"
#include "d3_sky.h"
#include "d3_sm.h"
#include "d3_tools.h"
#include "d3s.h"
#include "err.h"
#include "f3gm.h"
#include "mem.h"
#include "ts_texture.h"
#include "d3_pose.h"

/* unit split: the declarations of d3_interface before the moved functions */
void err_Message(char *msg); /* 0x4222b0 */

/* unit split: the definitions of d3_interface the functions of d3_wr_io use */
extern D3OBJECT *d3if_MegaCam;

/* 0x44a2c0, writes obj (if it is saved: objectFlags bit 1), then its first saved child and its next saved
   sibling, recursively ("wr_object"); the mirror of rd_object (d3_int_io.c). Floats go out with bio_wr_i as
   their bit patterns (the ...Bits union members). */

/* the port's: d3_WriteObject writes what every machine has alike (a save's shared part, ls.c): the shown camera at
   the origin (its place is the local trailer's), a light as its first day-time key sets it, where its blend
   followed this machine's frames and the random phase of its lamp (sv.c sv_UpdateSkyPhase), and an object on a path
   (a windmill's sails) at the path's start: the path is at another place on each machine, or has ended on one,
   as its time ran in the frames of each machine's loading, before the turns (sv.c d3_ObjectsByTick); and an angle
   less its whole turns, which an ended path leaves as many as that machine's paths turned (d3_anim.c) */
char d3_SaveShared;

static float d3_LessTurns(float a) {
  const float circle = 6.2831855f;

  return a - circle * floorf(a / circle + 0.5f);
}

/* the path's start: its first key over the pose the path started from (d3_io_t.c d3_LoadObjectAnim), but not about
   an axis the keys turn: a path started again before the last one ended starts from where that one was, which is
   each machine's */
static void d3_PathStart(const D3PATH *p, D3VECTOR *pos, D3VECTOR *rot) {
  const D3PATHKEY *k0 = &p->keys[0];
  int axes = 0, i;

  for (i = 1; i < p->nkeys; i++)
    axes |= (p->keys[i].rot.x != k0->rot.x) | (p->keys[i].rot.y != k0->rot.y) << 1 |
            (p->keys[i].rot.z != k0->rot.z) << 2;
  pos->x = p->pos.x + k0->pos.x;
  pos->y = p->pos.y + k0->pos.y;
  pos->z = p->pos.z + k0->pos.z;
  rot->x = (axes & 1 ? 0.0f : p->rot.x) + k0->rot.x;
  rot->y = (axes & 2 ? 0.0f : p->rot.y) + k0->rot.y;
  rot->z = (axes & 4 ? 0.0f : p->rot.z) + k0->rot.z;
}

void d3_WriteObject(VFSFILE *f, D3OBJECT *obj) {
  static const D3VECTOR4 origin;
  const D3LIGHTKEY *k0;
  char buf[256];
  char *p;
  D3OBJECT *c;
  int type, i;
  int shared = d3_SaveShared && obj == d3if_MegaCam;
  const D3PATH *path = d3_SaveShared && obj->path != 0 && obj->path->nkeys > 0 ? obj->path : 0;
  D3VECTOR pos, rot;

  bio_wr_c(f, obj->flagBits.sceneSaved);
  if (obj->flagBits.sceneSaved) {
    type = obj->type;
    if (type == 1 && (type = obj->type0, obj->name[0] == '!'))
      bio_wr_s(f, obj->name + 1);
    else
      bio_wr_s(f, obj->name);
    bio_wr_i(f, (int)obj->owner);
    bio_wr_i(f, obj->kind);
    bio_wr_i(f, type);
    bio_wr_c(f, obj->type == 1);
    switch (type) {
    case 1:
    case 4:
      bio_wr_c(f, obj->bits.b7);
      bio_wr_c(f, 1); /* the TL has no b5 (normals) bit: d3_WriteObject tl:0x43e059 writes 1 */
      bio_wr_c(f, obj->flagBits.shadowCaster);
      bio_wr_c(f, obj->stateBits.transient);
      bio_wr_c(f, obj->stateBits.blocked);
      bio_wr_c(f, obj->stateBits.s5);
      bio_wr_c(f, obj->stateBits.s6);
      bio_wr_i(f, 0); /* ours: the TL's D3OBJECT has no meshMode (include/d3.h); d3_WriteObject is not matched */
      if (obj->material) {
        bio_wr_i(f, obj->material->nsurf);
        if (obj->material->nsurf > 0) {
          strcpy(buf, obj->material->surf[0].mesh->name);
          p = strrchr(buf, '_');
          if (p && strlen(p) == 2 && isdigit(p[1]))
            *p = 0;
          bio_wr_s(f, buf);
        }
      } else
        bio_wr_i(f, 0);
    case 2:
    case 3:
      pos = shared ? origin.v : obj->pos;
      rot = shared ? origin.v : obj->rotation;
      if (path != 0 && !shared)
        d3_PathStart(path, &pos, &rot);
      if (d3_SaveShared) {
        rot.x = d3_LessTurns(rot.x);
        rot.y = d3_LessTurns(rot.y);
        rot.z = d3_LessTurns(rot.z);
      }
      bio_wr_v3(f, &pos);
      bio_wr_v3(f, &rot);
      bio_wr_c(f, obj->flagBits.savedPose);
      if (obj->flagBits.savedPose) {
        bio_wr_v3(f, &obj->savedPos);
        bio_wr_v3(f, &obj->savedRot);
      }
      for (i = 0; i < 10; i++) {
        bio_wr_v3(f, &obj->views[i].pos);
        bio_wr_v3(f, &obj->views[i].dir);
      }
      break;
    case 0:
      bio_wr_c(f, obj->flagBits.savedPose);
      bio_wr_i(f, obj->radiusBits);
      bio_wr_v3(f, &obj->pos);
      bio_wr_v3(f, &obj->savedPos);
      bio_wr_v3(f, &obj->savedRot);
      break;
    case 5:
    case 6:
    case 7:
    case 8:
      bio_wr_c(f, 1); /* no b5 in the TL (above) */
      bio_wr_c(f, obj->flagBits.keepDir);
      if (d3_SaveShared && obj->light) {
        k0 = &obj->light->keys[0];
        bio_wr_i(f, k0->rangeBits);
        bio_wr_i(f, k0->intensityBits);
        bio_wr_i(f, k0->attenBits);
        bio_wr_v3(f, &k0->color);
        bio_wr_v3(f, &k0->pos);
        bio_wr_v3(f, &k0->rot);
      } else {
        bio_wr_i(f, obj->rangeBits);
        bio_wr_i(f, obj->powerBits);
        bio_wr_i(f, obj->attenBits);
        bio_wr_v3(f, &obj->lightColor);
        bio_wr_v3(f, &obj->pos);
        bio_wr_v3(f, &obj->rotation);
      }
      bio_wr_i(f, obj->light->flickerBits);
      bio_wr_i(f, obj->light->interval);
      for (i = 0; i < 7; i++) {
        bio_wr_i(f, obj->light->keys[i].rangeBits);
        bio_wr_i(f, obj->light->keys[i].intensityBits);
        bio_wr_i(f, obj->light->keys[i].attenBits);
        bio_wr_v3(f, &obj->light->keys[i].color);
        bio_wr_v3(f, &obj->light->keys[i].pos);
        bio_wr_v3(f, &obj->light->keys[i].rot);
        bio_wr_i(f, obj->light->keys[i].flickerBits);
        bio_wr_i(f, obj->light->keys[i].interval);
      }
      break;
    default:
      err_Message("Unknown Object-Type in wr_object()!");
    }
  }
  for (c = obj->child; c; c = c->next)
    if (c->D3OF_SCENESAVED_B & D3OF_SCENESAVED)
      break;
  bio_wr_c(f, c != 0);
  if (c)
    d3_WriteObject(f, c);
  for (c = obj->next; c; c = c->next)
    if ((c->state & 1) != 1 && (c->D3OF_SCENESAVED_B & D3OF_SCENESAVED))
      break;
  bio_wr_c(f, c != 0);
  if (c)
    d3_WriteObject(f, c);
  d3e_SaveEvents(f, obj->events);
}
/* 0x44a770, writes the terrain map of the scene */

void d3_WriteMap(VFSFILE *f, D3FLMAP *map) {
  int i;
  void *lofs;

  bio_wr_s(f, map->name);
  if (map->name[0]) {
    bio_wr_i(f, map->size);
    bio_wr_array(f, map->size, map->size, map->height);
    /* tl:0x43e47f: the TL's map holds texture coordinates there (d3fl:TexUVs); the file keeps its light offsets
       block, written from a fresh buffer of the same size ("!d3:LOfs", tl:0x625628, the string after this unit's
       wr_object text) that nothing fills */
    lofs = mem_Alloc(map->size * map->size * 4, "!d3:LOfs");
    bio_wr_array(f, map->size << 2, map->size, lofs);
    mem_Free(lofs);
    bio_wr_c(f, map->water != 0);
    if (map->water) {
      bio_wr_i(f, map->nregions);
      if (map->nregions > 0)
        bio_wr_array(f, map->size, map->size, map->water);
      for (i = 0; i < map->nregions; i++) {
        if (map->regions[i].tex) {
          bio_wr_s(f, map->regions[i].tex->name);
          bio_wr_c(f, 0);
          bio_wr_c(f, map->regions[i].tex->speed); /* tl:0x43e529, the slot's animation speed (0x5e) */
          bio_wr_c(f, map->regions[i].tex->bits & 1);
        } else {
          bio_wr_s(f, "");
          bio_wr_c(f, 0);
          bio_wr_c(f, 0);
          bio_wr_c(f, 0);
        }
        bio_wr_c(f, map->regions[i].flags.b[0]);
        bio_wr_c(f, map->regions[i].flags.b[1]);
        bio_wr_c(f, map->regions[i].flags.b[2] & 1);
        bio_wr_c(f, map->regions[i].flags.b[2] >> 1 & 1);
        bio_wr_i(f, map->regions[i].f14Bits);
        bio_wr_i(f, map->regions[i].scrollSpeedUBits);
        bio_wr_i(f, map->regions[i].scrollSpeedVBits);
        bio_wr_v4(f, map->regions[i].speed);
        bio_wr_v4(f, map->regions[i].amp);
        bio_wr_i(f, map->regions[i].water);
      }
    }
  } else
    bio_wr_c(f, 0);
  bio_wr_s(f, map->texname);
  if (map->texname[0])
    bio_wr_array(f, map->size, map->size, map->types);
  for (i = 0; i < 8; i++)
    bio_wr_s(f, map->typenames[i]);
  bio_wr_i(f, map->scaleBits);
  bio_wr_i(f, map->hscaleBits);
  bio_wr_v3(f, &map->orgx);
}
/* 0x44a9e0, maps a scene file version (d3_SaveScene writes 0x3a6c00bb) to a format level 0 / 4 / 6 / 7;
   presumably used by the scene loader after this range */

int d3_SceneVersion(unsigned int version) {
  if (version >= 0x3a6c00ba)
    return 7;
  if (version >= 0x3a6c00a5)
    return 6;
  return version < 0x3a6c00a1 ? 0 : 4;
}
/* the port's: shared, a group's head that writes no more than that it is not saved, nor any object or event after
   it: the display's own (a gfx info's model, he.c he_CreateGfxObject, a body) are such heads, made on one machine */
static int d3_SavesNothing(const D3OBJECT *obj) {
  const D3OBJECT *c;

  if (!d3_SaveShared || obj->flagBits.sceneSaved || obj->events != 0)
    return 0;
  for (c = obj->child; c; c = c->next)
    if (c->D3OF_SCENESAVED_B & D3OF_SCENESAVED)
      return 0;
  for (c = obj->next; c; c = c->next)
    if ((c->state & 1) != 1 && (c->D3OF_SCENESAVED_B & D3OF_SCENESAVED))
      return 0;
  return 1;
}
/* 0x44aa10, writes the scene (into f, or into the new file name) */

void d3_SaveScene(char *name, VFSFILE *f) {
  VFSFILE *out;
  D3OBJECT *o;
  int i, k, n;

  out = f;
  if (f || (out = vfs_Tfopen(name, "wb", vfs_Root))) {
    bio_wr_i(out, 0x3a6c00bb);
    bio_wr_s(out, d3if_MegaCam->name);
    bio_wr_f(out, 0.0f); /* tl:0x43e736: the TL has no grey level (no software lighting); the field stays, 0 */
    /* the port's: shared, the day's light as its first set sets it, as the lights' (d3_WriteObject): the blend
       between the sets followed each machine's frames (d3_SetLightSet) */
    bio_wr_v3(out, d3_SaveShared ? &d3i_Levels_arr[0].amb : &d3_AmbientColor);
    bio_wr_v3(out, d3_SaveShared ? &d3i_Levels_arr[0].sun : &d3_SunColor);
    bio_wr_i(out, d3_DefaultScene->mapSize);
    bio_wr_i(out, d3_SaveShared ? (int)d3i_Levels_arr[0].fog[0].col.col : (int)d3_fog_color.col);
    bio_wr_f(out, d3_SaveShared ? d3i_Levels_arr[0].fog[0].start : d3_FogBegin1);
    bio_wr_f(out, d3_SaveShared ? d3i_Levels_arr[0].fog[0].end : d3_FogEnd2_ay6);
    for (k = 0; k < 7; k++) {
      bio_wr_v3(out, &d3i_Levels_arr[k].amb);
      bio_wr_v3(out, &d3i_Levels_arr[k].sun);
      for (i = 0; i < 6; i++) {
        bio_wr_i(out, d3i_Levels_arr[k].fog[i].col.col);
        bio_wr_f(out, d3i_Levels_arr[k].fog[i].start);
        bio_wr_f(out, d3i_Levels_arr[k].fog[i].end);
      }
    }
    n = 0;
    for (o = d3_TopFirst; o != &d3engine_ObjEnd; o = d3_NextGroup(o))
      n += !d3_SavesNothing(o);
    bio_wr_i(out, n);
    for (o = d3_TopFirst; o != &d3engine_ObjEnd; o = d3_NextGroup(o))
      if (!d3_SavesNothing(o))
        d3_WriteObject(out, o);
    bio_wr_c(out, d3_Terrain != 0);
    if (d3_Terrain)
      d3_WriteMap(out, d3_Terrain);
    d3e_SaveEvents(out, d3_DefaultScene->events);
    if (!f)
      vfs_fclose(out);
  }
}
