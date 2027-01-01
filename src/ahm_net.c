/* ahm_net.c -- Alchemists and their recipes: creation, values and talents, and their network messages. */
#include "txt_views.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ahm.h"
#include "ahm_net.h"
#include "ai_char.h"
#include "f3gm.h"
#include "vfs.h"
#include "he.h"
#include "ls.h"
#include "main.h"
#include "mem.h"
#include "tr.h"
#include "ai.h"


/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: the function masks its argument to 16 bits (0x42ec00: test si,si; and esi,0xffff) and the shuffler passes the count through mov cx,WORD PTR ds:0x6f0e28 (0x4eadd8), so this TU's callers were compiled against the 16-bit parameter and result; every calling unit declares it so) */
/* clang-format on */

/* 0x4ec490, posts the type 99 message (0x4c6170) that makes the alchemist building o (kind 0x1e) create its owner
   character from the candidate s: o's id, the candidate's talents, age and good as a prototype entry, his name
   indexes firstName / familyName and the +8 of the recipe entry of his good (ahm_FindRecipe); -1 when there is no
   such recipe entry */

int ahm_SendCreateAlchemist(AIBLD *o, const AHMCANDIDATE *s) {
  AIBLD *obj = o;
  AHMGRID *g;
  AHMCREATEMSG m;

  g = ahm_FindRecipe(s->good);
  if (g == 0)
    return -1;
  m.building = obj->id;
  memset(&m.proto, 0, sizeof(m.proto));
  m.proto.plr.attr[0] = s->creativity;
  m.proto.plr.attr[1] = s->craft;
  m.proto.plr.attr[2] = s->knowledge;
  m.proto.plr.attr[3] = s->reason;
  m.proto.plr.attr[4] = s->age;
  m.proto.plr.id = s->good;
  m.firstName = s->firstName;
  m.familyName = s->familyName;
  m.value = g->rcp.b;
  return cm_SendCreateAlchemist(&m);
}

#define AHM_ZERO6(m) memset(m, 0, 24)

/* 0x4ec500, server:0x1000b0d0, creates the alchemist character for the alchemist building m->building (kind 0x1e) from the creation message m: the first free slot
   of ai_Chars (or one of kind 0xf), its start values, the age and the four skills of the player prototype, the names m->x / m->y, the relations
   to all others random -0x20 .. 0x1f; the building's record ("ahm_AllocAhmInfo") gets the character, the talents and the first recipe with its
   value, and the building's place object (kind 6) is emptied and gets the recipe's good. Returns the character id or 0xffff. */
int ahm_CreateAlchemist(AHMCREATEMSG *m) {
  AIBLD *o;
  AICHAR *c;
  AIOBJ *g;
  AIOBJ *place;
  AHMREC *rec;
  int n, i, j;
  float v;

  gm_FindById(&o, 0, 0, m->building);
  if (o == 0)
    return 0xffff;
  if (ai_BldProtos[o->type].kind != gt_DOMIZIL)
    return 0xffff;
  for (n = 0; n < 0x300; n++)
    if (ai_Chars[n].id == 0xffff)
      break;
  if (n == 0x300) {
    for (n = 0; n < 0x300; n++)
      if (ai_Chars[n].kind == AICHAR_DEAD)
        break;
    if (n == 0x300)
      return 0xffff;
  }
  if (ai_Chars[n].kind == AICHAR_DEAD)
    ai_CharCount--;
  c = &ai_Chars[n];
  memset(c, 0, sizeof(AICHAR));
  AI_SCENE(c) = 0;
  AI_SELECTED(c) = 0;
  ai_CharObjects[n] = 0;
  ai_Chars[n].netId = -1;
  ai_Chars[n].id = 0xffff;
  for (i = 0; i < 8; i++)
    ai_Chars[n].relatives[i] = -1;
  c->residence = ai_BuildingRef(o);
  c->workplace = ai_BuildingRef(o);
  ai_CharCount++;
  c->id = (unsigned short)n;
  c->netId = ai_Ids.nextObjectId;
  c->kind = AICHAR_WORKER;
  c->avatarId = 0;
  c->feudRival = -1;
  c->feudStep = 0;
  c->feudLength = 0;
  c->warActionMask = 0;
  c->actionMask = 1;
  ai_Ids.nextObjectId++;
  c->moneyDesireRate = 1.0f;
  c->lifeState = 100;
  c->age = m->proto.plr.attr[4];
  c->professionTitle = 0x52;
  c->officeKind = 0;
  c->staffKind = 0;
  c->ownName[0] = 0;
  c->apPerRoundShown = 4;
  c->actionPoints = 0;
  c->titleLevel = 1;
  c->portrait = -1;
  c->partyId = -1;
  c->familyId = 0x7fff;
  for (i = 0; i < 5; i++)
    c->skills[i] = (unsigned char)(util_Random(0x40) + 0x54);
  c->sex = 0;
  strcpy(c->firstName, txt_Ptrs[TXT_AHM_VN_BEGIN + m->firstName]);
  strcpy(c->familyName, txt_Ptrs[TXT_AHM_NN_BEGIN + m->familyName]);
  c->vitality = 1000.0f;
  v = util_RandomSq();
  c->adultAge = 12.0f;
  c->vitalityLoss = v * 7.0f + 30.0f - 2.0f;
  c->birthVitality = c->vitality * 0.33f + (float)util_Random((int)(c->vitality * 0.2f)) -
            c->vitality * 0.1f;
  c->adultVitality = c->vitality;
  for (j = 0; j < 0x300; j++) {
    ai_Opinions[j][c->id] = (signed char)util_Random(0x40) - 0x20;
    ai_OpinionMemory[j][c->id] = 0;
    ai_Opinions[c->id][j] = (signed char)util_Random(0x40) - 0x20;
    ai_OpinionMemory[c->id][j] = 0;
  }
  g = gm_Query(AI_BLD_OBJECTS(o), 1, 0, ob_ALCHIMISTENKAMMER);
  gm_PlaceOnStage(c->netId, o->id, g != 0 ? g->objId : -1, 0, 0);
  gm_ChooseHeadIcon(c);
  rec = ahm_Record(o);
  if (rec == 0) {
    rec = ahm_AllocRecord();
    o->alchemist = ahm_AlchemistRef(rec);
  }
  ahm_ClearRecord(rec);
  rec->alchemist = c->netId;
  rec->contentment = ((float)m->proto.plr.attr[3] * 0.003968254f + 1.0f) * 0.5f;
  rec->talents[0] = m->proto.plr.attr[0];
  rec->talents[1] = m->proto.plr.attr[1];
  rec->talents[2] = m->proto.plr.attr[2];
  rec->talents[3] = m->proto.plr.attr[3];
  rec->recipes[0].good = m->proto.plr.id;
  place = gm_Query(AI_BLD_OBJECTS(o), 2, 6, 0, ob_POTENTIAL);
  if (place != 0) {
    while (AI_OBJ_LINKS(place)->list != 0)
      gm_RemoveObject(&AI_OBJ_LINKS(place)->list, AI_OBJ_LINKS(place)->list->proto);
  }
  rec->recipes[0].progress = m->value;
  if (place != 0)
    gm_AddObjekt(place->objId, m->proto.plr.id, 2);
  gm_RefreshGoodsLists(ai_TownSlot);
  c->standing |= AI_STANDING_ALCHEMIST;
  return c->id;
}
/* 0x4ec940, the message 'SsCa' (cm_SendCommand) of the character c with the id and the value v clamped to 0 .. 1; -1 when c has no object (0x4eaad0) */

int ahm_SendSetTalent(AICHAR *c, int id, float v) {
  AHMORDER m;

  if (ahm_HasRecord(c) == 0)
    return -1;
  AHM_ZERO6(&m);
  m.charId = c->netId;
  m.tag = AHM_CMD_SET_TALENT;
  m.id = id;
  m.value.f = min(max(v, 0.0f), 1.0f);
  return cm_SendCommand(&m);
}
/* 0x4eca00, server:0x1000b4a0, the 'SsCa' handler: sets the talent m->id (0 .. 3) of the record rec (+8 .. +0xb) to the value m->value.f times 252 (the inverse of 0x4eab20); 0 for
   another number */

int ahm_SetTalent(AHMORDER *m, AHMREC *rec) {
  AHMREC *r = rec;

  switch (m->id) {
  case 0:
    r->talents[0] = (char)(int)(m->value.f * 252.0f);
    return 1;
  case 1:
    r->talents[1] = (char)(int)(m->value.f * 252.0f);
    return 1;
  case 2:
    r->talents[2] = (char)(int)(m->value.f * 252.0f);
    return 1;
  case 3:
    r->talents[3] = (char)(int)(m->value.f * 252.0f);
    return 1;
  default:
    return 0;
  }
}
/* 0x4ecaa0, the message 'Rdaa' (cm_SendCommand) of the character c with the table entry of id: its id and +8; -1 when c has no object or no room for a recipe (0x4eac20) or the entry does not exist */

int ahm_SendAddRecipe(AICHAR *c, int id) {
  AHMGRID *g;
  AHMORDER m;

  if (ahm_HasRecord(c) == 0)
    return -1;
  if (ahm_HasRoomForRecipe(c) == 0)
    return -1;
  g = ahm_FindRecipe(id);
  if (g == 0)
    return -1;
  AHM_ZERO6(&m);
  m.charId = c->netId;
  m.tag = AHM_CMD_ADD_RECIPE;
  m.id = g->rcp.id;
  m.value.i = g->w[2];
  return cm_SendCommand(&m);
}
/* 0x4ecb30, server:0x1000b540, puts the order m (+8 the id, +0x10 the value) into the first free entry of the record rec (6 pairs at +0xc) of the object o (+0x5d the list); 0 when all are in use */

int ahm_AddRecipe(AHMORDER *m, AHMREC *rec, AIBLD *o) {
  AIBLD *obj = o;
  AHMREC *r = rec;
  int i;
  AIOBJ *sp;
  AHMRECIPE *q;

  q = r->recipes;
  i = 0;
  do {
    if (q->good == 0) {
      sp = gm_Query(AI_BLD_OBJECTS(obj), 2, 6, 0, ob_POTENTIAL);
      r->recipes[i].good = m->id;
      r->recipes[i].progress = m->value.f;
      if (sp != 0)
        gm_AddObjekt(sp->objId, m->id, 2);
      gm_RefreshGoodsLists(ai_TownSlot);
      return 1;
    }
    i++;
    q++;
  } while (i < 6);
  return 0;
}
/* 0x4ecbc0, server:0x1000b5d0, removes the recipe of the id m->id from the record rec and from the list of the object o; 0 when there is none */

int ahm_RemoveRecipe(AHMORDER *m, AHMREC *rec, AIBLD *o) {
  AIBLD *obj = o;
  AHMREC *r = rec;
  int i;
  AIOBJ *sp;
  AHMRECIPE *q;

  q = r->recipes;
  i = 0;
  do {
    if (q->good == m->id) {
      sp = gm_Query(AI_BLD_OBJECTS(obj), 2, 6, 0, ob_POTENTIAL);
      if (sp != 0)
        gm_RemoveObject(&AI_OBJ_LINKS(sp)->list, m->id);
      r->recipes[i].good = 0;
      r->recipes[i].progress = 0.0f;
      return 1;
    }
    i++;
    q++;
  } while (i < 6);
  return 0;
}
/* 0x4ecc30, the message 'cRSa' (0x4c61b0) of the character c for the recipe id with the value v clamped to 0 .. 1; -1 when c has no object or no such recipe (0x4eabe0) */

int ahm_SendSetRecipeProgress(AICHAR *c, int id, float v) {
  AHMORDER m;

  if (ahm_HasRecord(c) == 0)
    return -1;
  if (ahm_OwnRecipeOf(c, id) == 0)
    return -1;
  AHM_ZERO6(&m);
  m.charId = c->netId;
  m.tag = AHM_CMD_SET_RECIPE;
  m.id = id;
  m.value.f = min(max(v, 0.0f), 1.0f);
  return cm_SendCommand(&m);
}
/* 0x4ecd10, server:0x1000b640, the 'cRSa' handler: sets the progress of the recipe m->id in the record rec to m->value.f; 0 when there is none */

int ahm_SetRecipeProgress(AHMORDER *m, AHMREC *rec) {
  AHMREC *r = rec;
  int i;

  for (i = 0; i < 6; i++) {
    if (r->recipes[i].good == m->id) {
      r->recipes[i].progress = m->value.f;
      return 1;
    }
  }
  return 0;
}
/* 0x4ecd50, the message 'SmSa' (0x4c61b0) of the character c with the value v; -1 when c has no object */

int ahm_SendAddContentment(AICHAR *c, float v) {
  AHMORDER m;

  if (ahm_HasRecord(c) == 0)
    return -1;
  AHM_ZERO6(&m);
  m.tag = AHM_CMD_ADD_CONTENTMENT;
  m.charId = c->netId;
  m.value.f = v;
  return cm_SendCommand(&m);
}
/* 0x4ecdb0, server:0x1000b680, the 'SmSa' handler: adds m->value.f to the contentment of the record rec, clamped to 0 .. 1 (the windows.h min / max macros on the sum in a local; the 0.0f / 1.0f are the pooled literals ai_FloatZero / ai_FloatOne) */

int ahm_AddContentment(AHMORDER *m, AHMREC *rec) {
  AHMREC *r = rec;
  float f;

  f = m->value.f + r->contentment;
  f = min(max(f, 0.0f), 1.0f);
  r->contentment = f;
  return 1;
}
/* 0x4ece10, the message 'ErFi' (cm_SendCommand) of the character c; -1 when c has no object */

int ahm_SendDelete(AICHAR *c) {
  AHMORDER m;

  if (ahm_HasRecord(c) == 0)
    return -1;
  AHM_ZERO6(&m);
  m.tag = AHM_CMD_DELETE;
  m.charId = c->netId;
  return cm_SendCommand(&m);
}
/* 0x4ece60, server:0x1000b6e0, the 'ErFi' handler (the order m unread): deletes the alchemist of the record rec (+0 the character id): clears its object pointers, removes the recipes from the list of the object o, zeroes the record; 0 when the character is gone */

int ahm_DeleteAlchemist(AHMORDER *m, AHMREC *rec, AIBLD *o) {
  AICHAR *c;
  AIOBJ *sp;
  AHMRECIPE *q;
  int i;

  (void)m;
  c = gm_FindChar(rec->alchemist);
  if (c != 0) {
    sp = gm_Query(AI_BLD_OBJECTS(o), 2, 6, 0, ob_POTENTIAL);
    c->residence = WORLD_REF_NONE;
    c->workplace = WORLD_REF_NONE;
    q = rec->recipes;
    for (i = 6; i != 0; i--) {
      if (q->good != 0) {
        if (sp != 0)
          gm_RemoveObject(&AI_OBJ_LINKS(sp)->list, q->good);
        q->good = 0;
        q->progress = 0.0f;
      }
      q++;
    }
    ahm_ClearRecord(rec);
    gm_KillSpieler(c->id, 1);
    return 1;
  }
  return 0;
}
/* 0x4ecf10, writes the record of the object o (+0x65; a blank one with id -1 when it has none) to the file f: id (4), float (4), 4 talents (1 each), 6 recipes (2 x 4); 1 when all was written */

int ahm_WriteRecord(void *f, AIBLD *o) {
  AIBLD *obj = o;
  AHMREC *r;
  AHMREC blank;
  int i;

  r = ahm_Record(obj);
  memset(&blank, 0, sizeof(blank));
  blank.alchemist = -1;
  if (r == 0)
    r = &blank;
  if (vfs_fwrite(&r->alchemist, sizeof(r->alchemist), 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&r->contentment, sizeof(r->contentment), 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&r->talents[0], 1, 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&r->talents[1], 1, 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&r->talents[2], 1, 1, f) <= 0)
    return 0;
  if (vfs_fwrite(&r->talents[3], 1, 1, f) <= 0)
    return 0;
  for (i = 0; i < 6; i++) {
    if (vfs_fwrite(&r->recipes[i].good, sizeof(r->recipes[i].good), 1, f) <= 0)
      return 0;
    if (vfs_fwrite(&r->recipes[i].progress, sizeof(r->recipes[i].progress), 1, f) <= 0)
      return 0;
  }
  return 1;
}
/* 0x4ed040, server:0x1000b790, reads the record of 0x4ecf10 from the file f into the record of the residence o
   (ahm_AllocRecord when it has none); 1 when all was read */

int ahm_ReadRecord(void *f, AIBLD *o) {
  AIBLD *obj = o;
  AHMREC rec, *r;
  int i;

  if (ls_Read(&rec.alchemist, sizeof(rec.alchemist), 1, f) == 0)
    return 0;
  if (ls_Read(&rec.contentment, sizeof(rec.contentment), 1, f) == 0)
    return 0;
  if (ls_Read(&rec.talents[0], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&rec.talents[1], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&rec.talents[2], 1, 1, f) == 0)
    return 0;
  if (ls_Read(&rec.talents[3], 1, 1, f) == 0)
    return 0;
  for (i = 0; i < 6; i++) {
    if (ls_Read(&rec.recipes[i].good, sizeof(rec.recipes[i].good), 1, f) == 0)
      return 0;
    if (ls_Read(&rec.recipes[i].progress, sizeof(rec.recipes[i].progress), 1, f) == 0)
      return 0;
  }
  r = ahm_Record(obj);
  if (r == 0) {
    r = ahm_AllocRecord();
    if (r == 0)
      return 0;
    obj->alchemist = ahm_AlchemistRef(r);
  }
  ahm_ClearRecord(r);
  r->alchemist = rec.alchemist;
  r->contentment = rec.contentment;
  memcpy(r->talents, rec.talents, sizeof(r->talents));
  memcpy(r->recipes, rec.recipes, sizeof(r->recipes));
  return 1;
}

