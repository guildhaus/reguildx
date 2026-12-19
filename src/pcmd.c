/* pcmd.c -- The player's commands as inputs, the port's (include/pcmd.h): the issuing functions the interface (and
   the scripted test player, testplay.c) calls, and the handler every machine runs when a command arrives. The
   commands' logic is src/zig/pcmd.zig. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "ai.h"
#include "cm.h"
#include "netsum.h"
#include "pcmd.h"

/* the character of a human player with the netId, 0: none */
static AICHAR *pcmd_Player(int netId) {
  int i;

  for (i = 0; i < 0x300; i++)
    if (ai_Chars[i].id != 0xffff && (int)ai_Chars[i].netId == netId && AICHAR_IS_HUMAN(ai_Chars[i].kind))
      return &ai_Chars[i];
  return 0;
}

/* sends the command kind with n arguments; the send slot, -1: none */
static int pcmd_Send(int kind, const int *args, int n) {
  int a[0x7c / 4];

  if (ai_PlayerId == 0xffff)
    return -1;
  memset(a, 0, sizeof(a));
  a[PCMD_ARG_KIND] = kind;
  a[PCMD_ARG_ISSUER] = (int)ai_Chars[ai_PlayerId].netId;
  memcpy(&a[PCMD_ARG_FIRST], args, n * sizeof(int));
  return cm_SendExSysMessage(CMSYS_PLAYER_CMD, a);
}

int pcmd_SetLabour(AIBLD *bld, int wageRate, int workRate) {
  int a[3];

  if (bld == 0)
    return -1;
  a[0] = bld->id;
  a[1] = wageRate;
  a[2] = workRate;
  netsum_Trace("pcmd: issue labour building %d wage %d hours %d", bld->id, wageRate, workRate);
  return pcmd_Send(PCMD_LABOUR, a, 3);
}

/* PCMD_LABOUR: arg building id, wage, working hours */
static int pcmd_RunLabour(AICHAR *issuer, const int *a) {
  AIBLD *b;
  PCMDLABOUR cur, out;
  int changed;

  b = gm_FindBuildingById(a[0]);
  if (b == 0) {
    netsum_Trace("pcmd: labour by %u refused: no building %d", issuer->netId, a[0]);
    return CM_SLOT_REFUSED;
  }
  cur.wageRate = b->wageRate;
  cur.workRate = b->workRate;
  changed = pcmd_ApplyLabour(&cur, a[1], a[2], &out);
  b->wageRate = out.wageRate;
  b->workRate = out.workRate;
  netsum_Trace("pcmd: labour by %u building %d (type %u owner %u): wage %d -> %d, hours %d -> %d%s", issuer->netId,
               b->id, b->type, b->owner, cur.wageRate, out.wageRate, cur.workRate, out.workRate,
               changed ? "" : " (unchanged)");
  return CM_SLOT_DONE;
}

int pcmd_Arrived(const G17MSG *m) {
  int a[0x20 - PCMD_ARG_FIRST];
  AICHAR *issuer;
  int kind, i;

  kind = m->sys.arg[PCMD_ARG_KIND];
  for (i = 0; i < 0x20 - PCMD_ARG_FIRST; i++)
    a[i] = m->sys.arg[PCMD_ARG_FIRST + i]; /* unaligned in the message */
  issuer = pcmd_Player(m->sys.arg[PCMD_ARG_ISSUER]);
  if (issuer == 0) {
    netsum_Trace("pcmd: command %d refused: no player %d", kind, m->sys.arg[PCMD_ARG_ISSUER]);
    return CM_SLOT_REFUSED;
  }
  switch (kind) {
  case PCMD_LABOUR:
    return pcmd_RunLabour(issuer, a);
  }
  netsum_Trace("pcmd: unknown command %d by %u", kind, issuer->netId);
  return CM_SLOT_REFUSED;
}
