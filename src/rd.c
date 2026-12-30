/* rd.c -- The vegetation map and roads. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "ai.h"
#include "anm.h"
#include "f3gm.h"
#include "d3.h"
#include "d3_light.h"
#include "data_views.h"
#include "d3_sm.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_interface.h"
#include "d3_vec.h"
#include "f3init.h"
#include "path.h"
#include "tr.h"
#include "d3_pose.h"
#include "lc.h"
#include "ch.h"

/* 0x4bc5a0, server:0x100139a0, the vegetation type with id type, 0 if none */

G15TREE *veg_FindType(int type) {
  int i;

  for (i = 0; veg_Types[i].id != 0; i++) {
    if (veg_Types[i].id == type)
      return &veg_Types[i];
  }
  return 0;
}
/* 0x4bc5f0, server:0x100139f0, the plant at cell x / z, 0 if none */

G15PLANT *veg_FindPlantAt(G15PLANT *p, int x, int z) {
  int i;

  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].x == x && p[i].z == z && p[i].growth != -1)
      return &p[i];
  }
  return 0;
}
/* 0x4bc640, the plant with 3D object obj, 0 if none */

G15PLANT *veg_FindPlantObject(G15PLANT *p, D3OBJECT *obj) {
  int i;

  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1 && *veg_Model(&p[i]) == obj)
      return &p[i];
  }
  return 0;
}
/* 0x4bc670, the plant with id id, 0 if none */

G15PLANT *veg_FindPlantId(G15PLANT *p, int id) {
  int i;

  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1 && p[i].id == id)
      return &p[i];
  }
  return 0;
}
/* 0x4bc6a0, server:0x10013a40, the plant whose area (size cells around it) covers cell x / z, 0 if none */

G15PLANT *veg_FindPlantArea(G15PLANT *p, int x, int z) {
  int i;
  int r;

  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1) {
      r = p[i].size / 2;
      if (x >= p[i].x - r && x <= p[i].x + r && z >= p[i].z - r &&
          z <= p[i].z + r)
        return &p[i];
    }
  }
  return 0;
}
/* 0x4bc710, server:0x10013ab0, 1 if a plant of size cells fits at x / z (a free record, no plant there or in the area) */

int veg_Fits(G15PLANT *p, int x, int z, int size) {
  int free;
  int i, j, k;

  free = 0;
  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth == -1)
      free = 1;
    else if (p[i].x == x && p[i].z == z)
      return 0;
  }
  if (!free)
    return 0;
  for (j = 0; j < size; j++) {
    for (k = 0; k < size; k++) {
      if (veg_FindPlantArea(p, x - size / 2 + k, z - size / 2 + j) != 0)
        return 0;
    }
  }
  return 1;
}
/* 0x4bc7c0, server:0x10013b60, sets the plant at x / z (a new record if none) to type (0 removes it); fall: autumn model
   @original the free-record search leaves with goto add and tests i >= 0x40 after the loop (always true there):
   that test puts the not-found return 0 after the pops as in the original */

G15PLANT *veg_SetPlant(G15PLANT *p, int x, int z, int type, int fall) {
  G15TREE *t;
  G15PLANT *q;
  int i;

  t = veg_FindType(type);
  if (p == 0)
    return 0;
  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].x == x && p[i].z == z && p[i].growth != -1)
      goto found;
  }
  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth == -1)
      goto add;
  }
  if (i >= VEG_PLACES)
    return 0;
add:
  p[i].id = veg_NextId++;
found:
  q = &p[i];
  q->tree = type;
  if (fall == 0) {
    q->fallId = -1;
    if (type != 0)
      q->growth = 1;
    else {
      q->growth = -1;
      if (*veg_Model(q) != 0) {
        d3if_Delete(*veg_Model(q));
        *veg_Model(q) = 0;
      }
    }
  } else {
    if (*veg_Model(q) != 0) {
      d3if_Delete(*veg_Model(q));
      *veg_Model(q) = 0;
    }
    veg_LoadModel(q, fall);
  }
  q->x = x;
  q->z = z;
  if (t != 0)
    q->size = t->size;
  else
    q->size = 0;
  return q;
}
/* 0x4bc8d0, the plants grow one state (their objects are rebuilt by 0x4bcb90) */

void veg_GrowPlants(G15PLANT *p) {
  int i;
  G15TREE *t;

  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1) {
      if (*veg_Model(&p[i]) != 0) {
        d3if_Delete(*veg_Model(&p[i]));
        *veg_Model(&p[i]) = 0;
      }
      t = veg_FindType(p[i].tree);
      if (t == 0)
        t = veg_FindType(p[i].tree);
      if (p[i].growth < t->lastState)
        p[i].growth++;
    }
  }
  veg_ShowPlants(p);
}
/* 0x4bc940, loads plant q's model ("%svegetation/" "*pfl_<type>_0<n>[_FALL].ogr"), names it "_ID<id>" and places it
   on the height map (origin + x * axisx + z * axisz + height * axisy). */

void veg_LoadModel(G15PLANT *q, int fall) {
  G15TREE *t;
  int n;
  D3OBJECT *o;
  D3FLMAP *tr;
  D3VECTOR4 pos;
  char path[0x100];
  char buf[0x100];

  t = veg_FindType(q->tree);
  if (fall == 0) {
    n = q->growth / t->states;
    if (n < 1)
      n = 1;
    sprintf(path, "%svegetation/*pfl_%s_0%i.ogr", ai_aDataPathname, t->name, n);
  } else {
    n = q->growth / t->states;
    if (n < 1)
      n = 1;
    sprintf(path, "%svegetation/*pfl_%s_0%i_FALL.ogr", ai_aDataPathname, t->name, n);
  }
  o = d3_LoadGroup(path, 0, 0);
  if (o == 0) {
    sprintf(buf, "init_SetPflanzenMap(): Could not load 3D-Objekt-roup '%s'...",
            path);
    err_Message(buf);
    return;
  }
  *veg_Model(q) = o;
  sprintf(buf, "_ID%i", q->id);
  strcat(o->name, buf);
  o->mask = 1;
  tr = d3_Terrain;
  if (tr != 0) {
    pos.x = tr->orgx;
    pos.y = tr->orgy;
    pos.z = tr->orgz;
    /* @original each product parenthesised (as a vector-add macro writes it): one more node per product
       for VC6's block scheduler, which keeps the last statement ahead of the call's pushes */
    pos.x += (q->x * tr->scale);
    pos.y += (q->x * tr->xAxisY);
    pos.z += (q->x * tr->xAxisZ);
    pos.x += (q->z * tr->zAxisX);
    pos.y += (q->z * tr->zAxisY);
    pos.z += (q->z * tr->negScale);
    pos.x += (tr->height[q->z * tr->size + q->x] * tr->yAxisX);
    pos.y += (tr->height[q->z * tr->size + q->x] * tr->hscale);
    pos.z += (tr->height[q->z * tr->size + q->x] * tr->yAxisZ);
    d3_SetObjectPos(o, &pos.v);
  }
  d3_RelightObjects(o);
}
/* 0x4bcb90, shows the plants (loading missing models) */

void veg_ShowPlants(G15PLANT *p) {
  int i;

  if (p == 0)
    return;
  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1) {
      if (*veg_Model(&p[i]) == 0) {
        veg_LoadModel(&p[i], 0);
        if (*veg_Model(&p[i]) == 0)
          continue;
      }
      d3if_ShowTree(*veg_Model(&p[i]), 1);
    }
  }
}
/* 0x4bcbe0, hides the plants */

void veg_HidePlants(G15PLANT *p) {
  int i;

  if (p == 0)
    return;
  for (i = 0; i < VEG_PLACES; i++) {
    if (p[i].growth != -1 && *veg_Model(&p[i]) != 0)
      d3if_ShowTree(*veg_Model(&p[i]), 0);
  }
}

G15TREE veg_Types[] = {{ob_KIEFER, "TANNE", 3, 1, 4, 0},
                       {ob_BUCHE, "BUCHE", 5, 1, 4, 0},
                       {ob_EICHE, "EICHE", 5, 2, 8, 0},
                       {0, "", 0, 1, 0, 0}}; /* 0x602860, server:0x1002aac0 */
int veg_NextId = 0;                          /* 0x6f0748, server:0x10031ffc, the next plant id */

/* the plants' models, each machine's: by the place's map and index in gm_PlantMaps */
static D3OBJECT *veg_Models[sizeof(gm_PlantMaps) / sizeof(gm_PlantMaps[0])][VEG_PLACES];

G15PLANT *veg_Plants(const AIBLD *b) {
  G15PLANTMAP *m;

  if (b == 0 || b->type != gb_WALDSTUECK)
    return 0;
  m = gm_PlantMapOf(b->plantMap);
  return m != 0 ? m->plants : 0;
}

D3OBJECT **veg_Model(const G15PLANT *p) {
  size_t k = (size_t)((const char *)p - (const char *)gm_PlantMaps), map = k / sizeof(G15PLANTMAP);

  return &veg_Models[map][p - gm_PlantMaps[map].plants];
}

G15PLANTMAP *veg_AllocMap(void) {
  size_t i;
  int j;

  for (i = 0; i < sizeof(gm_PlantMaps) / sizeof(gm_PlantMaps[0]); i++)
    if (!gm_PlantMaps[i].used) {
      gm_PlantMaps[i].used = 1;
      for (j = 0; j < VEG_PLACES; j++) {
        gm_PlantMaps[i].plants[j].growth = -1;
        veg_Models[i][j] = 0;
      }
      return &gm_PlantMaps[i];
    }
  return 0;
}

void veg_FreeMap(AIBLD *b) {
  G15PLANTMAP *m = gm_PlantMapOf(b->plantMap);

  if (m != 0) {
    m->used = 0;
    gm_PlantMapRetire(m);
  }
  b->plantMap = WORLD_REF_NONE;
}
