/* d3_vtx.c -- Mesh vertex animation: key-frame blend weights, vertex and normal transforms, env-map coordinates and
   bounding boxes. */
#include <math.h>
#include <windows.h>
#include "d3.h"
#include "d3_anim.h"
#include "d3_light.h"
#include "d3_vtx.h"
#include "bio.h"

/* d3_EnvMapCoords (was d3_pose.c: only 0x459300 calls it) works on the mesh surface (D3SURF / D3VERTEX); its
   prototypes there are for the other file. */
#include "d3_pose.h"
#include "d3_engine.h"
#include "ts_texture.h"
#include "d3_vec.h"
#include "cm.h"

/* 0x458e70, environment map coordinates of the vertices of a part that has a reflecting texture */
void d3_EnvMapCoords(D3OBJECT *obj, D3SURF *part) {
  D3MATRIX m;
  D3VECTOR4 b;
  D3VECTOR4 nv;
  int n, i;
  D3ANIMSLOT *slot;
  D3ANIMFRAME *fr;
  D3VERTEX *v;

  if (obj && part && part->mesh && (n = part->mesh->ntex) > 0) {
    for (i = 0; i < n; i++) {
      if (part->texHandles[i] && part->texHandles[i]->wrap)
        break;
    }
    if (i < n) {
      d3_WorldMatrix(obj, (obj->state & D3OF_NOCAMERA) ? 0 : d3_pCamera, 1, &m);
      slot = d3anim_GetMainSlot(part);
      if (slot && (fr = &slot->data->frames[slot->frame]) != 0) {
        v = part->keys;
        for (i = 0; i < part->nkeys; i++, v++) {
          if (v->used) {
            float d;

            b.x = ((float)fr->normals[i * 3] - 128.0f) * 0.007843138f;
            b.y = ((float)fr->normals[i * 3 + 1] - 128.0f) * 0.007843138f;
            b.z = ((float)fr->normals[i * 3 + 2] - 128.0f) * 0.007843138f;
            nv.x = (m._11 * b.x) + (m._21 * b.y) + (m._31 * b.z);
            nv.y = m._12 * b.x + m._22 * b.y + m._32 * b.z;
            nv.z = m._13 * b.x + m._23 * b.y + m._33 * b.z;
            d = (nv.x * v->x + nv.y * v->y + nv.z * v->z) * -2.0f;
            b.x = (d * nv.x) + v->x;
            b.y = d * nv.y + v->y;
            b.z = nv.z * d + v->z;
            d3_Normalize(&b.v);
            v->tu = (b.x + 1.0f) * 0.5f;
            v->tv = (b.y + 1.0f) * 0.5f;
          }
        }
        return;
      }
      v = part->keys;
      for (i = 0; i < part->nkeys; i++, v++) {
        if (v->used) {
          float d;

          nv.x = (m._11 * v->src->nx) + m._31 * v->src->nz + m._21 * v->src->ny;
          nv.y = (m._12 * v->src->nx) + m._32 * v->src->nz + m._22 * v->src->ny;
          nv.z = (m._13 * v->src->nx) + m._33 * v->src->nz + m._23 * v->src->ny;
          d = (nv.x * v->x + nv.y * v->y + nv.z * v->z) * -2.0f;
          b.x = d * nv.x + v->x;
          b.y = d * nv.y + v->y;
          b.z = nv.z * d + v->z;
          d3_Normalize(&b.v);
          v->tu = (b.x + 1.0f) * 0.5f;
          v->tv = (b.y + 1.0f) * 0.5f;
        }
      }
    }
  }
}

/* 0x4591a0, blend weights of the two key frames around the current time of an animation slot */

/* 0x4591a0, the blend weights of the two key frames around the current sub-frame time of a vertex animation
   slot s: *a the weight of its frame, *b of its nextFrame (flags bit 1 blends backwards and swaps them; at the
   animation's ends the cosine eases the weight towards the frame) */
void d3_AnimBlendWeights(D3ANIMSLOT *s, float *a, float *b) {
  D3ANIMDATA *d = s->data;
  int n;
  float t;
  float r;

  if (s->flags.b[1] & 2) {
    t = s->subFrame * (1.0f / d->frames[s->nextFrame].count);
    if (s->flags.b[1] & 4) {
      n = d->nframes;
      if (n <= 2 && !(0 < s->nextFrame)) {
        t = ((float)cos(t * 3.14159274f) + 1.0f) * 0.5f;
        t = 1.0f - t;
      } else if (!(0 < s->nextFrame)) {
        t = (float)cos(t * 1.5707964f);
        t = 1.0f - t;
      } else if (s->frame >= n - 1) {
        t = (float)cos((t + 1.0f) * 1.5707964f) + 1.0f;
        t = 1.0f - t;
      }
    }
    r = t - (1.0f / d->frames[s->nextFrame].count) * s->frameTime;
    t = 1.0f - r;
  } else {
    t = s->subFrame * (1.0f / d->frames[s->frame].count);
    if (s->flags.b[1] & 4) {
      n = d->nframes;
      if (n <= 2 && s->frame + 1 >= n - 1) {
        t = ((float)cos(t * 3.14159274f) + 1.0f) * 0.5f;
        t = 1.0f - t;
      } else if (s->nextFrame >= n - 1) {
        t = (float)cos((t + 1.0f) * 1.5707964f) + 1.0f;
        t = 1.0f - t;
      } else if (!(0 < s->frame)) {
        t = (float)cos(t * 1.5707964f);
        t = 1.0f - t;
      }
    }
    t = (1.0f / d->frames[s->frame].count) * s->frameTime + t;
    r = 1.0f - t;
  }
  *a = t;
  *b = r;
}

/* 0x459ab0, transforms the 8 corners of the bounding box that follow the vertices of the mesh by the matrix m,
   from the corners of the source (no animation) or of the union of the boxes of the key frames in use.
   Returns the corners (0 if the mesh has no vertices). info is a D3SURF (d3_anim.h) here. */

/* tl:0x44b0d0, the TL's: the box's corners go to the surf's box (D3SURF tl:0x000, d3_DrawObjectCB reads them); a
   running animation's box covers both key frames of each slot (frame and nextFrame), else the stock object's box
   (D3BGF.box, d3iot_Finish). One final return (the two box loops in if / else): with a return in each arm VC6
   pushed esi in the prologue, the image pushes it after the nkeys guard (826 -> 36 bytes); writing through info
   and mat (no copies) is the same code.
   The box written through a pointer v (as the exe's copy writes the keys): the image sets the box pointer (`lea
   edx, [edi + 8]`, tl:0x44b32a / tl:0x44b3a4) before the corner pointer / the mesh box offset; indexing
   info->box[i] put them one instruction later (round 80). With v, e[0]'s parentheses below give the image's
   operand order (y, z, x; e[1] and e[2] x, z, y unparenthesised): a matching trick, not the original's spelling;
   every term order needs four (768 forms of the row, round 80), XFORM(v, &c[i], mat) is 29 bytes off. */
D3VERTEX *d3_GetBoxVerts(D3OBJECT *obj, D3SURF *info, D3MATRIX *mat) {
#define XFORM(d, s, m)                                                         \
  ((d)->x = ((s)->x) * (m)->_11 + ((s)->y) * (m)->_21 + ((s)->z) * (m)->_31 +  \
            (m)->_41,                                                          \
   (d)->y = ((s)->x) * (m)->_12 + ((s)->y) * (m)->_22 + ((s)->z) * (m)->_32 +  \
            (m)->_42,                                                          \
   (d)->z = ((s)->x) * (m)->_13 + ((s)->y) * (m)->_23 + ((s)->z) * (m)->_33 +  \
            (m)->_43)
  D3VECTOR4 mn, mx;
  D3VECTOR4 c[8];
  D3ANIMFRAME *fr;
  int i;
  D3VERTEX *v;

  (void)obj;
  if (info->nkeys == 0)
    return 0;
  if (info->active) {
    mn.x = 1e10f;
    mn.y = 1e10f;
    mn.z = 1e10f;
    mx.x = -1e10f;
    mx.y = -1e10f;
    mx.z = -1e10f;
    for (i = 0; i < 3; i++) {
      if (info->slots[i].data) {
        fr = &info->slots[i].data->frames[info->slots[i].frame];
        mn.x = min(mn.x, fr->min.x);
        mn.y = min(mn.y, fr->min.y);
        mn.z = min(mn.z, fr->min.z);
        mx.x = max(mx.x, fr->max.x);
        mx.y = max(mx.y, fr->max.y);
        mx.z = max(mx.z, fr->max.z);
        fr = &info->slots[i].data->frames[info->slots[i].nextFrame];
        mn.x = min(mn.x, fr->min.x);
        mn.y = min(mn.y, fr->min.y);
        mn.z = min(mn.z, fr->min.z);
        mx.x = max(mx.x, fr->max.x);
        mx.y = max(mx.y, fr->max.y);
        mx.z = max(mx.z, fr->max.z);
      }
    }
    c[0].x = mn.x;
    c[0].y = mn.y;
    c[0].z = mn.z;
    c[1].x = mx.x;
    c[1].y = mn.y;
    c[1].z = mn.z;
    c[2].x = mn.x;
    c[2].y = mx.y;
    c[2].z = mn.z;
    c[3].x = mx.x;
    c[3].y = mx.y;
    c[3].z = mn.z;
    c[4].x = mn.x;
    c[4].y = mn.y;
    c[4].z = mx.z;
    c[5].x = mx.x;
    c[5].y = mn.y;
    c[5].z = mx.z;
    c[6].x = mn.x;
    c[6].y = mx.y;
    c[6].z = mx.z;
    c[7].x = mx.x;
    c[7].y = mx.y;
    c[7].z = mx.z;
    v = info->box;
    for (i = 0; i < 8; i++, v++) {
      /* the corners written out; the parentheses are the matching trick (see above) */
      v->x = c[i].x * mat->_11 + (c[i].y) * (mat->_21) + (c[i].z) * mat->_31 + (mat->_41);
      v->y = c[i].x * mat->_12 + c[i].y * mat->_22 + c[i].z * mat->_32 + mat->_42;
      v->z = c[i].x * mat->_13 + c[i].y * mat->_23 + c[i].z * mat->_33 + mat->_43;
    }
  } else {
    v = info->box;
    for (i = 0; i < 8; i++, v++)
      XFORM(v, &info->mesh->box[i], mat);
  }
  return info->box;
#undef XFORM
}

