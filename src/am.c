/* am.c -- The AI's building upgrade decisions and the callbacks of the AI decision table. */
#include "txt_views.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <windows.h>
#include "am.h"
#include "data_views.h"

/* full rebuild: the symbols whose original addresses the code above spells literally */
#include "cm_types.h"
/* ai_DecideBuildBusiness (0x498c70, byte) tests roundDeeds & AI_DEED_BUILT: the original's
   `test dword [edi+0x1c8], 0x1000000` at 0x498fc3. 0x1000000 is an absolute constant (as are
   0xffffff / 0xff0000) and must not be written as symbol arithmetic: `&txt_Keys + 0x181c0` spells
   it only while txt_Keys keeps its original address 0xfe7e40; our link puts it at 0x6d0448, so the
   sum was 0x6e8608 and the test read an unrelated bit. */

#define AI_REPAIR_KINDS                                                        \
  0x7c43b4 /* the building kinds ai_DecideRepairBuilding repairs (one bit per AIBLDPROTO.kind) */

#include "hst.h"
#include "poker.h"
#include "mission.h"
int ai_PlayerCountYear = -1; /* 0x5ffd1c */
int ai_NumPlayerChars = 0; /* 0x6f0470, number of characters of kind 5, 6, 7 */
extern char ai_aDataPathname[608];

#include "ls.h"
#include "gv.h"
#include "he.h"
#include "io_text.h"
#include "main.h"
#include "sv.h"
#include "tr.h"
#include "lc.h"
#include "f3gm.h"
#include "ahm.h"
#include "amt.h"
#include "anm.h"
#include "cm.h"
#include "d3_interface.h"
#include "d3_tools.h"
#include "d3_pose.h"
#include "menu.h"
#include "amt_ai.h"
/* clang-format off */
unsigned short util_Random(unsigned short n);  /* 0x42ec00, @original: tr.c defines it returning int; this unit's callers read the 16-bit result (mov si,ax / movzx): the original's units saw a 16-bit declaration */
/* clang-format on */
#define AI_CHAIN_BEATUP                                                        \
  0xf00500 /* the partner-chain flags (ai_PickPartnerChain) of action 0x18 "Verpruegeln" (ai_DecideBeatUp); the bits are not named yet */
#define AI_CHAIN_USEREPUTATION                                                 \
  0xf00500 /* the partner-chain flags of action 0x1c "UseObject (Ansehen)" (ai_DecideUseReputationObject), as AI_CHAIN_BEATUP; the bits are not named yet */
#define AI_CHAIN_MEAN                                                          \
  0xf00500 /* the partner-chain flags of action 0x21 "UseObject (Gemeinheit)" (ai_DecideUseMeanObject; | 0x800 for the good 0x29a, | 0x10000 for 0x177), as AI_CHAIN_BEATUP */
#define AI_CHAIN_SPY                                                           \
  0xf00500 /* the partner-chain flags of action 0x25 (spying, 0x49c570), as AI_CHAIN_BEATUP */
/* 0x48e070, the class 0x1e building of the character p (a master, kind 3 excepted) in *out: 2 it has
   one, 1 it is a master without one (kind 5, or kind 2 / 4 with rank above 6), 0 neither. It also recounts
   the characters of the player kinds 5 / 6 / 7 (ai_NumPlayerChars) once per ai_Clock.year. */

int ai_FindMasterBuilding(AICHAR *p, int *out) {
  int i, bld;

  if (ai_PlayerCountYear < ai_Clock.year) {
    ai_NumPlayerChars = 0;
    for (i = 0; i < 768; i++) {
      AICHAR *c = &ai_Chars[i];

      if (c->kind == AICHAR_PLAYER || c->kind == AICHAR_NETPLAYER || c->kind == AICHAR_COMPUTER)
        ai_NumPlayerChars++;
    }
    ai_PlayerCountYear = ai_Clock.year;
  }
  if (p->kind != AICHAR_CITIZEN) {
    bld = (int)gm_BuildQuery(2, 5, gt_DOMIZIL, 4, p->id);
    if (out)
      *out = bld;
    if (bld)
      return 2;
    if (p->kind == AICHAR_COMPUTER)
      return 1;
    if ((p->kind == AICHAR_MASTER || p->kind == AICHAR_FOUNDER) && p->titleLevel > 6)
      return 1;
  }
  return 0;
}
/* 0x48e120, decide of "Build Domizil" (0x40): the master's building needs an upgrade he can nearly pay */

int ai_DecideBuildDomizil(int a, AICHAR *p, int b, AIARGX *o1, AIARGX *o2) {
  AIARGX s1 = {0}, s2 = {0};
  AIBLD *bld;
  int cost, lim, m, t;

  if (ai_FindMasterBuilding(p, (int *)&bld) && !b && (a == 0x40 || a == 0) &&
      !he_FindEvent(2, 0, HE_GEBAEUDE_BAUEN, 2, p->id)) {
    if (bld) {
      t = bld->type;
      if ((unsigned char)ai_BldProtos[t].level >= 3)
        return 0;
      if (he_BuildingMarks(bld, AIBLD_FL_UNBUILT | AIBLD_FL_UPGRADE))
        return 0;
      /* the port's: the kind, which ai_CanBuildType asks first; @original set the type and count only, so its master
         never upgraded his building (as the builder's well, ai_DecideMasterBuilder) */
      s2.kind = 5;
      s2.ref = t + 1;
      s2.arg = 1;
      s1.kind = 4;
      s1.ref = bld->id;
      s1.arg = 1;
      cost = (int)(gm_BuildingKindValue(t + 1) * 0.3f);
      if (!ai_CanBuildType(a, p, 0, &s2, &s1, 0))
        return 0;
      m = gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot);
      lim = (int)(m * 0.95f);
      if (lim < cost) {
        if ((float)(cost - lim) / cost < 0.25f) {
          o1->arg = cost - lim;
          o1->kind = 0x12;
          return ai_DecideTakeCredit(0x40, p, 0, o1, o2);
        }
        return 0;
      }
      *o1 = s2;
      *o2 = s1;
      goto ok;
    }
    s1.kind = 5;
    s1.ref = 0x4b;
    s1.arg = 1;
    if (!ai_CanBuildType(a, p, 0, &s1, &s2, 1))
      return 0;
    cost = gm_BuildingKindCost(p, s1.ref);
    m = gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot);
    lim = (int)(m * 0.95f);
    if (lim < cost) {
      if ((float)(cost - lim) / cost < 0.25f) {
        o1->arg = cost - lim;
        o1->kind = 0x12;
        return ai_DecideTakeCredit(0x40, p, 0, o1, o2);
      }
      return 0;
    }
    *o1 = s1;
    *o2 = s2;
    goto ok;
  }
  return 0;
ok:
  return 0x40;
}
/* 0x48e370, execute of action 0x40 "Build Domizil": on a building (kind 4) pays 0.3 of the value of the building
   kind s1->ref for the upgrade with message 0x1e, else builds (ai_ExecBuildBuilding). The port's: every
   machine runs it in the character pass's region; the upgrade's group and the construction apply in place */

int ai_ExecBuildDomizil(AICHAR *p, const AILEAF *v) {
  AIMSG msg;
  int value;

  if (v->build.form == AI_BUILD_UPGRADE) {
    memset(&msg, 0, sizeof(msg));
    msg.type = HE_GEB_UPGRADEN;
    msg.to = p->netId;
    msg.fromId = v->build.bld;
    msg.flags = 1;
    msg.time = ai_Clock;
    msg.arg[0] = v->build.bld;
    cm_BeginGroup("building_upgrade");
    value = gm_BuildingKindValue(v->build.type);
    cm_SendMoveGoods(-1, p->netId, ai_TownSlot, (int)(value * 0.3f));
    cm_SendLongMessage(&msg);
    cm_EndGroup("building_upgrade");
    return 0x40;
  }
  return ai_ExecBuildBuilding(p, &v->build) ? 0x40 : 0;
}
/* 0x48e470, the decide of the AI method "UseSecretRoom" (0x41): a character of kind 3 takes no part; a
   master (its class 0x1e building found by p->id) without the cabinet object 0x266 wants one built
   (ai_ChooseSubAction, 0.22 of the weight), else one of the four payment ways ai_DecideSecretRoom0 .. 3
   (chosen by util_Random(4)) pays; 0 when none applies. */

int ai_DecideSecretRoom(int a, AICHAR *p, int b, AIARGX *o1, AIARGX *o2) {
  AIARGX s1 = {0}, s2 = {0};
  AIBLD *bld;
  int r;

  if (p->kind == AICHAR_CITIZEN)
    return 0;
  if (b)
    return 0;
  if (a != 0x41 && a != 0)
    return 0;
  bld = gm_BuildQuery(2, 5, gt_DOMIZIL, 4, p->id);
  if (!bld)
    return 0;
  if (!gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_GEHEIMKABINETT)) {
    s1.kind = 2;
    s1.ref = 0x266;
    s1.arg = 1;
    s1.fvalue = 0.22f;
    s2.kind = 4;
    s2.ref = bld->id;
    s2.arg = 1;
    r = ai_ChooseSubAction(0x41, p->id, 1, &s1, &s2);
    if (r) {
      *o1 = s1;
      *o2 = s2;
    }
    return r;
  }
  if (he_EventOnBuilding(bld->id))
    return 0;
  switch (util_Random(4)) {
  case 0:
    r = ai_DecideSecretRoom0(p, &s1, &s2);
    break;
  case 1:
    r = ai_DecideSecretRoom1(p, &s1, &s2);
    break;
  case 2:
    r = ai_DecideSecretRoom2(p, &s1, &s2);
    break;
  case 3:
    r = ai_DecideSecretRoom3(p, &s1, &s2);
    break;
  default:
    return 0;
  }
  if (!r)
    return 0;
  *o1 = s1;
  *o2 = s2;
  o1->ref2 = bld->id;
  return 0x41;
}
/* 0x48e620, decide helper: a character to pay for the upgrade, level 0 */

int ai_DecideSecretRoom0(AICHAR *p, AIARGX *s1, AIARGX *s2) {
  unsigned short cid;
  int flags, lim, cost, m;
  AICHAR *c;

  if (p->actionPoints < 0x10)
    return 0;
  flags = (0xf << 20) |
          (5 << 8); /* the partner flags 0xf00500 (bits 8, 10, 20..23) */
  if (!ai_PickPartnerChain(p, 1, &flags, 0, util_Random(0x20) + 25.0f, &cid))
    return 0;
  c = &ai_Chars[cid];
  m = gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot);
  lim = (int)(m * 0.25f);
  {
    int s1v = gm_GetWorth(p->id);
    cost = (int)((gm_GetWorth(c->id) + s1v) * 0.02f);
  }
  if (lim < cost)
    return 0;
  s2->arg = cost;
  s1->arg = 0;
  s2->ref2 = c->netId;
  s2->arg2 = 0;
  s1->arg2 = 0;
  return 1;
}
/* 0x48e730, decide helper: pay in three steps, level 1 */

int ai_DecideSecretRoom1(AICHAR *p, AIARGX *s1, AIARGX *s2) {
  unsigned short cid;
  int flags, t, sel, a[3];
  AICHAR *c;

  flags = (0xf << 20) |
          (5 << 8); /* the partner flags 0xf00500 (bits 8, 10, 20..23) */
  if (!ai_PickPartnerChain(p, 1, &flags, 0, util_Random(0x20) + 25.0f, &cid))
    return 0;
  c = &ai_Chars[cid];
  t = amt_GetKindLevel(c->officeKind) / 3 + 2;
  a[0] = t + 3;
  a[1] = t + 5;
  a[2] = t + 8;
  if (p->actionPoints >= a[2])
    sel = 2;
  else if (p->actionPoints >= a[1])
    sel = 1;
  else if (p->actionPoints >= a[0])
    sel = 0;
  else
    return 0;
  s1->arg = a[sel];
  s2->ref2 = c->netId;
  s2->arg2 = sel;
  s1->arg2 = 1;
  return 1;
}
/* 0x48e830, decide helper: pay in three steps, level 2 */

int ai_DecideSecretRoom2(AICHAR *p, AIARGX *s1, AIARGX *s2) {
  unsigned short cid;
  int flags, sel, sel2, sum, a[6];
  float f;
  AICHAR *c;

  flags = (0xf << 20) |
          (5 << 8); /* the partner flags 0xf00500 (bits 8, 10, 20..23) */
  if (!ai_PickPartnerChain(p, 1, &flags, 0, util_Random(0x20) + 32.0f, &cid))
    return 0;
  c = &ai_Chars[cid];
  f = (float)(amt_GetKindLevel(c->officeKind) / 3 + 2);
  a[0] = (int)f;
  a[1] = (int)(f * 1.5f);
  a[2] = (int)(f + f);
  if (p->actionPoints >= a[2])
    sel = 2;
  else if (p->actionPoints >= a[1])
    sel = 1;
  else if (p->actionPoints >= a[0])
    sel = 0;
  else
    return 0;
  gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot);
  sum = gm_GetWorth(p->id) + gm_GetWorth(c->id);
  a[3] = (int)(sum * 0.01f);
  a[4] = (int)(sum * 0.015f);
  a[5] = (int)(sum * 0.02f);
  if (sum >= a[2])
    sel2 = 2;
  else if (sum >= a[1])
    sel2 = 1;
  else if (sum >= a[0])
    sel2 = 0;
  else
    return 0;
  if (sel2 >= sel)
    sel2 = sel;
  s2->arg = a[sel2 + 3];
  s1->arg = a[sel2];
  s2->ref2 = c->netId;
  s2->arg2 = sel2;
  s1->arg2 = 2;
  return 1;
}
/* 0x48e9f0, decide helper: level 3, the master pays from his own purse */

int ai_DecideSecretRoom3(AICHAR *p, AIARGX *s1, AIARGX *s2) {
  int s, m, lim, sel, a[3];

  s = gm_GetWorth(p->id);
  m = gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot);
  lim = (int)(m * 0.25f);
  a[0] = (int)(s * 0.01f);
  a[1] = (int)(s * 0.015f);
  a[2] = (int)(s * 0.02f);
  if (lim > a[2])
    sel = 2;
  else if (lim > a[1])
    sel = 1;
  else if (lim > a[0])
    sel = 0;
  else
    return 0;
  s1->arg2 = 3;
  s2->arg2 = sel;
  s2->arg = a[sel];
  return 1;
}
/* 0x48eab0, execute of "UseSecretRoom" (0x41): the way to pay in s1->arg2 picks ai_ExecSecretRoom0..3. The ways
   0..2 take the partner the decide put in s2->ref2; @original looked him up by s1->ref2, the domizil's building id,
   found no character and never ran them. The port's:
   every machine runs it in the character pass's region (the building's walk from its stream), the
   payments and the secret room's event (flag 2) applied in place, no group with them in the original */

int ai_ExecSecretRoom(AICHAR *p, const AILEAF *v) {
  switch (v->secret.way) {
  case 0:
    return ai_ExecSecretRoom0(p, &v->secret) ? 0x41 : 0;
  case 1:
    return ai_ExecSecretRoom1(p, &v->secret) ? 0x41 : 0;
  case 2:
    return ai_ExecSecretRoom2(p, &v->secret) ? 0x41 : 0;
  case 3:
    return ai_ExecSecretRoom3(p, &v->secret) ? 0x41 : 0;
  }
  return 0;
}
/* 0x48eb50, execute of "UseSecretRoom" (0x41), way 0: pays 16 and the amount of s2, message 0x99 to the partner of
   s2 */

int ai_ExecSecretRoom0(AICHAR *p, const AILEAFSECRET *s) {
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } m;
  AIMSG msg;
  AICHAR *c;
  int v;
  c = gm_FindChar(s->partner);
  if (!c)
    return 0;
  cm_SendMoveGoodsUnchecked(-1, p->netId, ai_TownSlot, s->money);
  gm_SendApDelta(p->netId, -16);
  memset(&msg, 0, sizeof(msg));
  msg.to = p->netId;
  msg.type = HE_GEHEIMRAUM;
  msg.fromId = s->partner;
  msg.time = ai_Clock;
  msg.flags = 2;
  msg.arg[2] = c->netId;
  msg.arg[3] = -1;
  msg.arg[1] = msg.fromId;
  msg.arg[4] = 4;
  msg.arg[5] = 0;
  if (ai_BuildingOf(c->residence))
    msg.arg[0] = ai_BuildingOf(c->residence)->id;
  else if (ai_BuildingOf(c->workplace))
    msg.arg[0] = ai_BuildingOf(c->workplace)->id;
  else {
    v = -1;
    m.s.lo = 0x7b4c4a0;
    m.s.hi = 0;
    ai_PickActionBuilding(c, 0, m.q, 0, 100.0f, &v);
    msg.arg[0] = v;
  }
  cm_SendLongMessage(&msg);
  return 1;
}
/* 0x48ec90, execute of "UseSecretRoom" (0x41), way 1: pays the amount of s1 in money, message 0x99 to the partner
   of s2 */

int ai_ExecSecretRoom1(AICHAR *p, const AILEAFSECRET *s) {
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } m;
  AIMSG msg;
  AICHAR *c;
  int v;

  c = gm_FindChar(s->partner);
  if (!c)
    return 0;
  gm_SendApDelta(p->netId, -(int)s->ap);
  memset(&msg, 0, sizeof(msg));
  msg.to = p->netId;
  msg.type = HE_GEHEIMRAUM;
  msg.fromId = s->partner;
  msg.time = ai_Clock;
  msg.flags = 2;
  msg.arg[2] = c->netId;
  msg.arg[1] = s->partner;
  msg.arg[3] = -1;
  msg.arg[4] = 1;
  msg.arg[5] = s->step;
  if (ai_BuildingOf(c->residence))
    msg.arg[0] = ai_BuildingOf(c->residence)->id;
  else if (ai_BuildingOf(c->workplace))
    msg.arg[0] = ai_BuildingOf(c->workplace)->id;
  else {
    v = -1;
    m.s.lo = 0x7b4c4a0;
    m.s.hi = 0;
    ai_PickActionBuilding(c, 0, m.q, 0, 100.0f, &v);
    msg.arg[0] = v;
  }
  cm_SendLongMessage(&msg);
  return 1;
}
/* 0x48edc0, execute of "UseSecretRoom" (0x41), way 2: pays the goods amount of s2 and the money of s1, message 0x99
   to the partner of s2 */

int ai_ExecSecretRoom2(AICHAR *p, const AILEAFSECRET *s) {
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } m;
  AIMSG msg;
  AICHAR *c;
  int v;

  c = gm_FindChar(s->partner);
  if (!c)
    return 0;
  cm_SendMoveGoodsUnchecked(-1, p->netId, ai_TownSlot, s->money);
  gm_SendApDelta(p->netId, -(int)s->ap);
  memset(&msg, 0, sizeof(msg));
  msg.to = p->netId;
  msg.type = HE_GEHEIMRAUM;
  msg.fromId = s->partner;
  msg.time = ai_Clock;
  msg.flags = 2;
  msg.arg[2] = c->netId;
  msg.arg[1] = s->partner;
  msg.arg[3] = -1;
  msg.arg[4] = 2;
  msg.arg[5] = s->step;
  if (ai_BuildingOf(c->residence))
    msg.arg[0] = ai_BuildingOf(c->residence)->id;
  else if (ai_BuildingOf(c->workplace))
    msg.arg[0] = ai_BuildingOf(c->workplace)->id;
  else {
    v = -1;
    m.s.lo = 0x7b4c4a0;
    m.s.hi = 0;
    ai_PickActionBuilding(c, 0, m.q, 0, 100.0f, &v);
    msg.arg[0] = v;
  }
  cm_SendLongMessage(&msg);
  return 1;
}
/* 0x48ef10, execute of "UseSecretRoom" (0x41), way 3: pays the goods amount of s2, message 0x99 to no character (ch -1), building by ai_PickActionBuilding */

int ai_ExecSecretRoom3(AICHAR *p, const AILEAFSECRET *s) {
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } m;
  AIMSG msg;
  int v;

  cm_SendMoveGoodsUnchecked(-1, p->netId, ai_TownSlot, s->money);
  memset(&msg, 0, sizeof(msg));
  msg.to = p->netId;
  msg.fromId = s->domizil;
  msg.time = ai_Clock;
  msg.arg[5] = s->step;
  msg.type = HE_GEHEIMRAUM;
  msg.flags = 2;
  msg.arg[2] = -1;
  msg.arg[3] = -1;
  msg.arg[4] = 3;
  v = -1;
  msg.arg[1] = msg.fromId;
  m.s.lo = 0x7b4c4a0;
  m.s.hi = 0;
  ai_PickActionBuilding(p, 0, m.q, 0, 100.0f, &v);
  msg.arg[0] = v;
  cm_SendLongMessage(&msg);
  return 1;
}
/* 0x48f010, decide kind 0x42: a master without a second level object wants one, or a building to pair
   with his own */

int ai_DecideCannonTower(int a, AICHAR *p, int b, AIARGX *o1, AIARGX *o2) {
  AIARGX s1 = {0}, s2 = {0};
  AIBLD *bld, *b2;
  int r, v;
  union {
    struct {
      unsigned int lo, hi;
    } s;
    __int64 q;
  } m;

  (void)b;
  if (p->kind == AICHAR_CITIZEN)
    return 0;
  if (a != 0x42 && a != 0)
    return 0;
  bld = gm_BuildQuery(2, 5, gt_DOMIZIL, 4, p->id);
  if (!bld)
    return 0;
  if (!gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 0, ob_KANONENTURM)) {
    s1.kind = 2;
    s1.ref = 0x256;
    s1.arg = 1;
    s1.fvalue = 0.22f;
    s2.kind = 4;
    s2.ref = bld->id;
    s2.arg = 1;
    r = ai_ChooseSubAction(0x42, p->id, 1, &s1, &s2);
    if (r) {
      *o1 = s1;
      *o2 = s2;
    }
    return r;
  }
  /* @original tests a bit nothing sets (flags1cc 0x80000000) and sets another nothing reads (flags1e8 0x80000000):
     the request repeats */
  if (!gv_FindEffect(bld->id)) {
    gv_RequestEffectLoad(bld);
    return 0;
  }
  m.s.lo = 0xe07c43b4;
  m.s.hi = 1;
  if (!ai_PickActionBuilding(p, 6, m.q, 0, (float)(util_Random(0x20) + 0x20),
                             &v))
    return 0;
  gm_FindById(&b2, 0, 0, v);
  if (!b2)
    return 0;
  if (!ai_AimCannon(p, bld, b2))
    return 0;
  o1->kind = 4;
  o1->ref = bld->id;
  o2->kind = 4;
  o2->ref = b2->id;
  return 0x42;
}
/* 0x48f1e0, execute of "UseCannonTower" (0x42): fires the shot from the building of s1->ref at the one of s2->ref.
   The port's: every machine runs it in the character pass's region (the scatter from its stream), the
   payment and the accusation applied in place, the balls started in place (gv.c gv_FireShots) */

int ai_ExecCannonTower(AICHAR *p, const AILEAF *v) {
  AIBLD *x, *y;

  if (v->cannon.form != AI_FORM_CANNON)
    return 0;
  gm_FindById(&x, 0, 0, v->cannon.own);
  if (!x)
    return 0;
  gm_FindById(&y, 0, 0, v->cannon.target);
  if (!y)
    return 0;
  return ai_FireCannon(p, x) ? 0x42 : 0;
}
/* 0x48f250, finds the building of a character: 2 found, 1 it has none but needs one, 0 nothing to do */

int ai_FindOwnBuilding(AICHAR *p, AIBLD **out) {
  AIBLD *b;

  if (p->kind != AICHAR_CITIZEN) {
    b = gm_BuildQuery(2, 5, gt_STATUE, 4, p->id);
    if (out)
      *out = b;
    if (b)
      return 2;
    if (p->kind == AICHAR_COMPUTER)
      return 1;
    if ((p->kind == AICHAR_MASTER || p->kind == AICHAR_FOUNDER) && p->titleLevel > 6)
      return 1;
  }
  return 0;
}
/* 0x48f2b0, decide of action 0x43 "BuildSculpture": upgrades the own building (type + 1, level below 3) or builds type 0x54 on a plot; short of money (below half the inventory) by less than a quarter, it takes a credit (ai_DecideTakeCredit) */

int ai_DecideBuildSculpture(int a, AICHAR *p, int b, AIARG *o1, AIARG *o2) {
  struct {
    AIARG s1, s2;
  } L = {0};
  AIBLD *bl;
  int v, lim, t;

  if (!ai_FindOwnBuilding(p, &bl) || b)
    return 0;
  if (a != 0x43 && a != 0)
    return 0;
  if (he_FindEvent(2, 0, HE_GEBAEUDE_BAUEN, 2, p->id))
    return 0;
  if (bl) {
    if ((unsigned char)ai_BldProtos[bl->type].level >= 3 || he_BuildingMarks(bl, AIBLD_FL_UNBUILT | AIBLD_FL_UPGRADE))
      return 0;
    t = bl->type + 1;
    /* the port's: the kind, as ai_DecideBuildDomizil */
    L.s2.kind = 5;
    L.s2.ref = t;
    L.s2.arg = 1;
    L.s1.kind = 4;
    L.s1.ref = bl->id;
    L.s1.arg = 1;
    v = (int)(gm_BuildingKindValue(t) * 0.3f);
    if (!ai_CanBuildType(a, p, 0, &L.s2, &L.s1, 0))
      return 0;
    lim = (int)(gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot) * 0.5f);
    if (lim < v) {
      if ((float)(v - lim) / v < 0.25f) {
        o1->arg = v - lim;
        o1->kind = 0x12;
        return ai_DecideTakeCredit(0x43, p, 0, o1, o2);
      }
      return 0;
    }
    *o1 = L.s2;
    *o2 = L.s1;
  } else {
    L.s1.kind = 5;
    L.s1.ref = 0x54;
    L.s1.arg = 1;
    if (!ai_CanBuildType(a, p, 0, &L.s1, &L.s2, 1))
      return 0;
    v = gm_BuildingKindCost(p, L.s1.ref);
    lim = (int)(gm_SumListAmounts(AI_CHAR_OBJECTS(p), ai_TownSlot) * 0.5f);
    if (lim < v) {
      if ((float)(v - lim) / v < 0.25f) {
        o1->arg = v - lim;
        o1->kind = 0x12;
        return ai_DecideTakeCredit(0x43, p, 0, o1, o2);
      }
      return 0;
    }
    *o1 = L.s1;
    *o2 = L.s2;
  }
  return 0x43;
}
/* 0x48f500, execute of action 0x43. The port's: every machine runs it in the character pass's region;
   the upgrade's group and the construction apply in place */

int ai_ExecBuildSculpture(AICHAR *p, const AILEAF *v) {
  AIMSG msg;
  int value;

  if (v->build.form == AI_BUILD_UPGRADE) {
    memset(&msg, 0, sizeof(msg));
    msg.type = HE_GEB_UPGRADEN;
    msg.to = p->netId;
    msg.fromId = v->build.bld;
    msg.flags = 1;
    msg.time = ai_Clock;
    msg.arg[0] = v->build.bld;
    cm_BeginGroup("building_upgrade");
    value = gm_BuildingKindValue(v->build.type);
    cm_SendMoveGoods(-1, p->netId, ai_TownSlot, (int)(value * 0.3f));
    cm_SendLongMessage(&msg);
    cm_EndGroup("building_upgrade");
    return 0x43;
  }
  return ai_ExecBuildBuilding(p, &v->build) ? 0x43 : 0;
}
/* 0x48f600, decide of action 0x48 "UseAlchemistryItems": of the 15 alchemy items 0x2b8..0x2c6 the character holds, uses a random usable one (on a partner chain for the first six, on a building for the seventh), or wants a random missing one bought (year 20+, rank above 4, one year in eight) */

int ai_DecideUseAlchemyItems(int a, AICHAR *p, int b, AIARG *o1, AIARG *o2) {
  G9REC rec[15];
  int st[3];
  int r;

  if (b || (a != 0x48 && a != 0))
    goto fail;
  memset(rec, 0, sizeof(rec));
  rec[0].item = ob_TRAUMGIFT;
  rec[1].item = ob_BRODEM_DER_VERGESSLICHKEIT;
  rec[2].item = ob_BRODEM_DER_BERSERKERWUT;
  rec[3].item = ob_DUFT_DER_BLINDEN_EIFERSUCHT;
  rec[4].item = ob_LAEHMUNGSGIFT;
  rec[5].item = ob_ANGSTGIFT;
  rec[6].item = ob_BRODEM_DER_FAEULNIS;
  rec[7].item = ob_SCHLAFTRUNK;
  rec[8].item = ob_ANTIDOT;
  rec[9].item = ob_MAGISCHE_TINTE;
  rec[10].item = ob_TRUNK_DES_7_SINNS;
  rec[11].item = ob_TRUNK_DER_ARBEITSFREUDE;
  rec[12].item = ob_DUFT_DER_MANIPULATION;
  rec[13].item = ob_DUFT_DER_WILLFAEHRIGKEIT;
  rec[14].item = ob_WAFFENGIFT;
  ai_FindWantedItems(p, 15, rec, st);
  if (st[0] == 6 && !st[2])
    goto fail;
  if (st[1] == 15)
    goto fail;
  if (st[0] < 6) {
    if (!st[2]) {
      if (ai_Clock.year < 0x14)
        goto fail;
      if (p->titleLevel <= 4)
        goto fail;
      if (ai_Clock.year % 8 != (unsigned int)p->netId % 8)
        goto fail;
      if (p->roundDeeds & AI_DEED_ALCHEMY_USED)
        goto fail;
      r = util_Random(15);
      while (rec[r].value)
        r = (r + 1) % 15;
      o1->kind = 2;
      o1->arg = 1;
      o1->ref = rec[r].item;
      o1->fvalue = 0.05f;
      o1->arg2 = 1;
      o2->kind = 0;
      return 0x48;
    }
  } else if (!st[2])
    goto fail;
  r = util_Random(15);
  while (rec[r].value < 1)
    r = (r + 1) % 15;
  o1->kind = 1;
  o1->arg = 1;
  o1->ref = rec[r].entryId;
  o1->fvalue = 0.05f;
  o1->arg2 = 3;
  o2->kind = 0;
  o2->ref = -1;
  o2->arg = -1;
  if (r < 6) {
    unsigned short id;
    int flags;

    flags = (0xf << 20) |
            (5 << 8); /* the partner flags 0xf00500 (bits 8, 10, 20..23) */
    if (!ai_PickPartnerChain(p, 1, &flags, 0, util_Random(0x20) + 10.0f, &id))
      goto fail;
    o2->kind = 7;
    o2->ref = ai_Chars[id].netId;
    o2->arg = -1;
    o2->arg2 = 0x48;
    return 0x48;
  }
  if (r == 6) {
    int out;
    LARGE_INTEGER mask;

    mask.LowPart = 0xa0744380;
    mask.HighPart = 1;
    out = -1;
    if (ai_FeudRival) {
      ai_PickActionBuilding(ai_FeudRival, 4, mask.QuadPart, 0, 100.0f, &out);
      if (out != -1)
        goto done;
    }
    if (!ai_PickActionBuilding(p, 6, mask.QuadPart, 0,
                               util_Random(0x20) + 16.0f, &out))
      goto fail;
  done:
    o2->kind = 4;
    o2->ref = out;
    o2->arg = -1;
    o2->arg2 = 0x48;
    return 0x48;
  }
  if (r == 7 && p->actionPoints < 3)
    goto fail;
  o2->arg2 = 0x48;
  return 0x48;
fail:
  return 0;
}
/* 0x48f990, execute of "UseAlchemistryItems" (0x48): sells the item, or uses it on s2->ref; when it took
   effect, the action's short-term weight w3[0] becomes w1[0] times the good's effect weight (g[3], the
   Domizil record's +0xc), minus half when it backfired; 0x48 when sold, 0x1c (the mood change) when used, else 0 */

int ai_ExecUseAlchemyItems(AICHAR *p, const AILEAF *v) {
  AIBLD *bl;
  AIOBJ *o, *q;
  G9DOMIZIL *g;
  G8USE u;

  if (v->use.form == AI_USE_BUY || v->use.form == AI_USE_STORE) {
    if (v->use.form == AI_USE_BUY) {
      cm_SendExSellObject(p->netId, -1, v->use.item, 1, ai_TownSlot, 0);
      cm_SendSetField(p->netId, AI_FIELD(AICHAR, roundDeeds), 4, AI_DEED_ALCHEMY_USED, 0);
      return 0x48;
    }
    if (v->use.form == AI_USE_STORE) {
      bl = gm_BuildQuery(2, 1, v->use.domizil, 5, gt_DOMIZIL);
      if (bl) {
        o = gm_Query(AI_BLD_OBJECTS(bl), 2, 6, 0, ob_LAGERFLAECHE);
        if (o) {
          q = gm_Query(AI_OBJ_LINKS(o)->list, 2, 6, 0, v->use.item);
          if (q && q->count > 1) {
            cm_SendExSellObject(p->netId, o->objId, v->use.item, 1, ai_TownSlot,
                                0);
            return 0x48;
          }
        }
      }
    }
  } else if (v->use.form == AI_USE_ITEM) {
    o = gm_Query(AI_CHAR_OBJECTS(p), 1, 1, v->use.item);
    if (!o)
      return 0;
    g = ai_FindUsableGood(o->proto);
    if (g) {
      u.obj = o;
      u.target = v->use.target;
      u.arg = v->use.targetArg;
      u.effect = 0;
      u.handled = 0;
      if (ai_UseGood(p, &u) == 1) {
        if (u.effect == 1) {
          ai_Actions[0x48].w3[0].w = ai_Actions[0x48].w1[0].w * g->weight;
          return 0x1c;
        }
        if (u.effect == -1)
          ai_Actions[0x48].w3[0].w =
              ai_Actions[0x48].w1[0].w * g->weight * -0.5f;
        return 0x1c;
      }
    }
  }
  return 0;
}
/* 0x48fb70, registers five actions (0x40..0x43, 0x48) */

int ai_RegisterBuildingActions(int a) {
  AIACT act;

  AI_ZERO(&act, sizeof(act));
  act.id = 0x40;
  strcpy(act.name, "Build Domizil");
  act.eval = ai_EvalDesireWeights;
  act.decide = ai_DecideBuildDomizil;
  act.exec = ai_ExecBuildDomizil;
  act.flags = 0x1c3;
  if (!am_RegisterMethod(&act, a))
    return 0;
  AI_ZERO(&act, sizeof(act));
  act.id = 0x41;
  strcpy(act.name, "UseSecretRoom");
  act.eval = ai_EvalDesireWeights;
  act.decide = ai_DecideSecretRoom;
  act.exec = ai_ExecSecretRoom;
  act.flags = 0x1c3;
  if (!am_RegisterMethod(&act, a))
    return 0;
  AI_ZERO(&act, sizeof(act));
  act.id = 0x42;
  strcpy(act.name, "UseCannonTower");
  act.eval = ai_EvalDesireWeights;
  act.decide = ai_DecideCannonTower;
  act.exec = ai_ExecCannonTower;
  act.flags = 0x1c1;
  if (!am_RegisterMethod(&act, a))
    return 0;
  AI_ZERO(&act, sizeof(act));
  act.id = 0x43;
  strcpy(act.name, "BuildSculpture");
  act.eval = ai_EvalDesireWeights;
  act.decide = ai_DecideBuildSculpture;
  act.exec = ai_ExecBuildSculpture;
  act.flags = 3;
  if (!am_RegisterMethod(&act, a))
    return 0;
  AI_ZERO(&act, sizeof(act));
  act.id = 0x48;
  strcpy(act.name, "UseAlchemistryItems");
  act.eval = ai_EvalDesireWeights;
  act.decide = ai_DecideUseAlchemyItems;
  act.exec = ai_ExecUseAlchemyItems;
  act.flags = 0x1c3;
  return am_RegisterMethod(&act, a) != 0;
}

/* unit split: the declarations that moved to amr (copies: drop what am does not use) */
#undef AM_WRITE
#undef AM_READ

/* unlinked: the "Use Seance" decide callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040,
   which is where the original's reference in ai_RegisterGraveActions points */
int ai_SeanceDecide(int a, AICHAR *p, int f, AIARG *o1, AIARG *o2) {
  (void)a;
  (void)p;
  (void)f;
  (void)o1;
  (void)o2;
  return 0;
}
/* unlinked: the "Use Seance" execute callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040,
   which is where the original's reference in ai_RegisterGraveActions points */
int ai_SeanceExec(AICHAR *p, const AILEAF *v) {
  (void)p;
  (void)v;
  return 0;
}
/* unlinked: the "Objekt kaufen (AP)" decide callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040;
   two distinct symbols, as the original stores both callbacks as immediates (one symbol is loaded once into eax) */
int ai_BuyObjectApDecide(int a, AICHAR *p, int f, AIARG *o1, AIARG *o2) {
  (void)a;
  (void)p;
  (void)f;
  (void)o1;
  (void)o2;
  return 0;
}
/* unlinked: the "Objekt kaufen (AP)" execute callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040 */
int ai_BuyObjectApExec(AICHAR *p, const AILEAF *v) {
  (void)p;
  (void)v;
  return 0;
}
/* unlinked: the "Betrieb upgraden (AP)" decide callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040;
   two distinct symbols, as the original stores both callbacks as immediates (one symbol is loaded once into eax) */
int ai_UpgradeBusinessApDecide(int a, AICHAR *p, int f, AIARG *o1, AIARG *o2) {
  (void)a;
  (void)p;
  (void)f;
  (void)o1;
  (void)o2;
  return 0;
}
/* unlinked: the "Betrieb upgraden (AP)" execute callback returns 0; LINK folds it (/OPT:ICF) into sv_ReturnZero, 0x52a040 */
int ai_UpgradeBusinessApExec(AICHAR *p, const AILEAF *v) {
  (void)p;
  (void)v;
  return 0;
}
