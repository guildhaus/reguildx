/* cm.c -- The game messages exchanged with the server: message sizes, the send ring, the receive list, long messages
   and the message handlers. */
#include "sdl3_string.h"
#include "d2_types.h"
#include "txt_views.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "net.h"
#include "cm.h"
#include "ver.h"
#include "d2.h"
#include "d3.h"
#include "d3_tools.h"
#include "d3_quad.h"
#include "d3_light.h"
#include "di_input.h"
#include "evt.h"
#include "data_views.h"
#include "menu_types.h"
#include "menu.h" /* ai_UpdateWind */

/* the block at 0x936420 is 0x24 bytes: the count then the eight player states at +4 (one object, so the
   0x24-byte memset / memcpy in 0x4cd580 and 0x4cdxx cannot run over a neighbour that LINK placed there) */

#include "f3init.h"
#include "sv.h"
#include "ahm.h"
#include "ai.h"
#include "ch.h"
#include "d3_anim.h"
#include "d3_engine.h"
#include "d3_fl.h"
#include "d3_int_io.h"
#include "d3_interface.h"
#include "d3_io_a.h"
#include "d3_io_t.h"
#include "d3_sky.h"
#include "d3_sm.h"
#include "d3_vec.h"
#include "err.h"
#include "f3snd.h"
#include "io_text.h"
#include "ls.h"
#include "main.h"
#include "mem.h"
#include "msx.h"
#include "rd.h"
#include "sblib.h"
#include "tb.h"
#include "tr.h"
#include "d3_pose.h"
#include "sv_t.h"
#include "lc.h"
#include "shp.h"
#include "f3gm_types.h"
#include "f3gm.h"
#include "he.h"
#include "amt.h"
#include "am_types.h"
#include "mission.h"
#include "gv.h"
#include "poker.h"
#include "gfx.h"
#include "netsum.h" /* the port's checksum log */
#include "desync.h"
#include "aishared.h" /* the port's shared region */
#include "netrec.h" /* the port's record and replay */
#include "netstats.h" /* the port's network overview */
#include "pcmd.h"    /* the port's player commands as inputs */
#include "rt.h"
#include "crash.h" /* the port's crash record's test hooks */
#include "cachecheck.h"
#include "worldguard.h"
#include "testplay.h" /* the port's scripted test player */
#include "viewchaos.h"
#include "simrng.h" /* the port's simulation generator */
typedef struct
    CMCUTTYPEMSG { /* 0x7c bytes, the data of the system message 0x11 the original's 0x4e3830 sent */
  int party;       /* 0x00, the party's id (CMPARTY.id) */
  char text[0x78]; /* 0x04, "cut_type:%i" with the scene kind */
} CMCUTTYPEMSG;
typedef struct
    CMFIELD { /* the head of one field of a field block (G17FIELDS.buf); its values follow at 0x04 */
  signed char size;      /* 0x00, a value's size: 1, 2 or 4 bytes */
  signed char n;         /* 0x01, the values */
  unsigned short offset; /* 0x02, the field's offset in the record */
  int values[1];         /* 0x04, the values */
} CMFIELD;
typedef struct
    CMGRENADE {  /* 0x10 bytes, one of the 32 thrown bombs of a fight (cmfight.c CMFIGHTVIEW.grenades) */
  D3OBJECT *obj; /* the object "ob_BOMBE", 0 = a free slot */
  D3PATH *anim;  /* 0x04, its flight path (d3anim_CreatePath) */
  int x, y;      /* 0x08, the target cell */
} CMGRENADE;
/* the sequence number of the last own sync the server sent back (cm_SyncPending) */
static unsigned cm_SyncAnswered;

/* 0x4c3480, init of the message layer: chains the 0x2000 receive records into the free list, empties the queues,
   sets the 0x8000 send states to idle, points the net receive at cm_RecvMsg and says hello to the server
   (cm_SendHello / cm_WaitHello; the net is closed when no answer comes) */

void ai_InitStates(void) {
  int i;

  cm_LeftPlayerId = -1;
  ai_ResetHomes(); /* the port's (aishared.h) */
  for (i = 0; i < CM_RX_RECORDS; i++) {
    cm_RxPoolArr[i].type = CMMSG_NONE;
    if (i == 0)
      cm_RxPoolArr[i].prev = 0;
    else
      cm_RxPoolArr[i].prev = &cm_RxPoolArr[i - 1];
    if (i < CM_RX_RECORDS - 1)
      cm_RxPoolArr[i].next = &cm_RxPoolArr[i + 1];
    else
      cm_RxPoolArr[i].next = 0;
  }
  cm_FreeRecv = cm_RxPoolArr;
  cm_FifoRecv = 0;
  cm_RecvMsg.type = CMMSG_NONE;
  cm_TailSeqNo = 0;
  cm_SyncAnswered = 0;
  cm_SyncLate = 0;
  cm_SendFifo_ptr = 0;
  for (i = 0; i < CM_SEND_SLOTS; i++) {
    cm_TxStates_tbl[i].idx = -1;
    cm_TxStates_tbl[i].state = CM_SLOT_DONE;
  }
  net_Conn_rec.rx = (NETPKT *)&cm_RecvMsg;
  cm_SendHello();
  if (cm_WaitHello() != 0)
    net_Close();
  cm_nStepNextNet = d3_Time;
}
/* 0x4c3560, resets the message layer as ai_InitStates does, without the hello to the server: the receive records
   back on the free list, the queues empty, the send states idle */

void ai_ResetMessages(void) {
  int i;

  for (i = 0; i < CM_RX_RECORDS; i++) {
    cm_RxPoolArr[i].type = CMMSG_NONE;
    if (i == 0)
      cm_RxPoolArr[i].prev = 0;
    else
      cm_RxPoolArr[i].prev = &cm_RxPoolArr[i - 1];
    if (i < CM_RX_RECORDS - 1)
      cm_RxPoolArr[i].next = &cm_RxPoolArr[i + 1];
    else
      cm_RxPoolArr[i].next = 0;
  }
  cm_FreeRecv = cm_RxPoolArr;
  cm_FifoRecv = 0;
  cm_RecvMsg.type = CMMSG_NONE;
  cm_TailSeqNo = 0;
  cm_SyncAnswered = 0;
  cm_SyncLate = 0;
  cm_SendFifo_ptr = 0;
  for (i = 0; i < CM_SEND_SLOTS; i++) {
    cm_TxStates_tbl[i].idx = -1;
    cm_TxStates_tbl[i].state = CM_SLOT_DONE;
  }
}
/* 0x4c3600, sends message 3 (0xa03ef57c, 0). The port's: with this game's build and game data (ver.h) */

void cm_SendHello(void) {
  G17MSG m;

  m.type = CMMSG_HELLO;
  m.hello.magic = CM_HELLO_MAGIC;
  m.hello.lobbyId = 0;
  m.hello.value = 0;
  ver_Get(&m.hello.build, &m.hello.data);
  netsum_Trace("hello: build %016llx, data %016llx", m.hello.build, m.hello.data);
  cm_QueueSend(&m);
}
int cm_HelloOtherVersion;
/* 0x4c3630, waits for the answer to 0x4c3600; 1: none. The port's: 1 also when the session refused the game for
   another build or other game data than the host's (cm_HelloOtherVersion, which the caller shows) */

int cm_WaitHello(void) {
  G17MSG *m;

  cm_HelloOtherVersion = 0;
  m = cm_WaitMessage(CMMSG_HELLO, 0x165);
  if (m == 0)
    return 1;
  if (m->hello.magic != CM_HELLO_MAGIC)
    return 1;
  if (m->hello.value == CM_HELLO_OTHER_VERSION) {
    netsum_Trace("hello: refused, the host's build or game data differ (build %016llx, data %016llx)", m->hello.build,
                 m->hello.data);
    cm_HelloOtherVersion = 1;
    cm_FreeReceived(m);
    return 1;
  }
  cm_LobbyStart(m->hello.lobbyId, m->hello.value);
  cm_FreeReceived(m);
  return 0;
}
/* 0x4c3680, sends the queued messages one by one while the connection takes them (0 when the send is still busy);
   offline (no socket) they go straight into the receive list (cm_EnqueueReceived), 1: no free record. The port's:
   every game has a connection (single player its in-process session), so offline is only before any game: the
   engine's start, whose hello (main_OpenEngine's ai_InitStates) answers itself this way, and the menus */

int cm_FlushSendQueue(void) {
  /* the port's: the message the connection had no room for goes on its own too. The original's waited for another
     message to be queued: an upload's last block that met a full connection stayed here while its game waited for
     the server's fan-out, which waits for that block (ls_SendBlocks waits for an empty queue only) */
  if (cm_SendFifo_ptr == 0 && net_Conn_rec.tx != 0 && net_Conn_rec.s != INVALID_SOCKET)
    net_Send();
  if (cm_SendFifo_ptr != 0) {
    if (net_Conn_rec.s == INVALID_SOCKET) {
      while (1) {
        if (cm_EnqueueReceived(cm_SendFifo_ptr) != 0)
          return 1;
        cm_SendFifo_ptr = cm_SendFifo_ptr->next;
        if (cm_SendFifo_ptr == 0)
          break;
        cm_SendFifo_ptr->prev = 0;
      }
    } else {
      do {
        if (net_Conn_rec.tx != 0) {
          net_Send();
          if (net_Conn_rec.tx != 0)
            return 0;
        }
        net_Conn_rec.tx = (NETPKT *)cm_SendFifo_ptr;
        cm_SendFifo_ptr = cm_SendFifo_ptr->next;
        if (cm_SendFifo_ptr != 0)
          cm_SendFifo_ptr->prev = 0;
        net_Send();
      } while (cm_SendFifo_ptr != 0);
    }
  }
  return 0;
}
/* the port's: the frame nesting (sv_FrameNest) each slot was sent at and the group's. A message box or a wait inside
   a group runs frames, whose sends (a turn's, a question's answer, another window's) are no part of it: the original's
   group took them in, so that its state followed what those frames happened to send and whether that was refused */
static int cm_SentNest[CM_SEND_SLOTS];
static int cm_GroupNest;

/* 0x4c3720, queues cm_SplitMsg as parts of type 7 (0x80 bytes each); returns the seq of the first part */

int cm_QueueSplit(void) {
  G17MSG *m, *p, *last;
  unsigned int i;
  int first, off;

  if (cm_SplitLenMsg == 0)
    return 0;
  if (net_Conn_rec.closed != 0)
    return 0;
  last = 0;
  first = cm_TailSeqNo + 1;
  for (off = 0; off < cm_SplitLenMsg; off += CM_BLOCK) {
    cm_TailSeqNo++;
    i = cm_TailSeqNo & (CM_SEND_SLOTS - 1);
    cm_SentNest[i] = sv_FrameNest;
    m = &cm_SendRing[i];
    m->type = CMMSG_SPLIT;
    m->size = cm_MessageSize(m);
    memcpy(m->data, (unsigned char *)&cm_SplitMsg + off, CM_BLOCK);
    m->sender = 0;
    m->idx = i;
    m->seq = cm_TailSeqNo;
    m->next7 = 0;
    netrec_Sent(m); /* the port's record and replay (netrec.h) */
    if (last != 0)
      last->next7 = m->seq;
    last = m;
    cm_TxStates_tbl[i].state = CM_SLOT_PENDING;
    cm_TxStates_tbl[i].idx = i;
    if (cm_SendFifo_ptr != 0) {
      for (p = cm_SendFifo_ptr; p->next != 0; p = p->next)
        ;
      m->prev = p;
      p->next = m;
    } else {
      cm_SendFifo_ptr = m;
      m->prev = 0;
    }
    m->next = 0;
  }
  cm_SplitLenMsg = 0;
  return first;
}
/* 0x4c3850, 1 when every part of the split message m is in the receive queue (or m is a part itself / not split):
   follows the next7 chain from the first part, which holds the whole length, 0x7e bytes in it and 0x80 in each
   further part */

int cm_SplitComplete(G17MSG *m) {
  G17MSG *r, *p, *q;
  int n;

  if (m->type == CMMSG_SPLIT || m->next7 == 0)
    return 1;
  for (r = cm_FifoRecv; r != 0; r = r->next) {
    if (r->sender == m->sender && r->seq == m->next7) {
      for (n = 0x7e, p = r; n < r->splitLen; n += CM_BLOCK) {
        for (q = cm_FifoRecv; q != 0; q = q->next)
          if (q->sender == p->sender && q->seq == p->next7)
            break;
        if (q == 0)
          return 0;
        p = q;
      }
      return 1;
    }
  }
  return 0;
}
/* 0x4c38e0, joins the parts of the split message m into cm_LongMessage_arr and frees them; returns the length */

unsigned int cm_JoinSplit(G17MSG *m) {
  G17MSG *r, *p;
  int n;

  if (m->next7 == 0)
    return 0;
  for (r = cm_FifoRecv; r != 0; r = r->next)
    if (r->sender == m->sender && r->seq == m->next7) {
      m->next7 = 0;
      break;
    }
  if (r == 0)
    return 0;
  cm_LongMsgLenVar = r->splitLen;
  memcpy(cm_LongMessage_arr, r->data + 2, 0x7e);
  r->type = 0;
  for (n = 0x7e, p = r; n < (int)cm_LongMsgLenVar; n += CM_BLOCK) {
    for (r = cm_FifoRecv; r != 0; r = r->next)
      if (r->sender == p->sender && r->seq == p->next7)
        break;
    if (r == 0)
      return 0;
    p->next7 = 0;
    p = r;
    memcpy(cm_LongMessage_arr + n, p->data, CM_BLOCK);
    p->type = CMMSG_NONE;
  }
  r->next7 = 0;
  return cm_LongMsgLenVar;
}
static int cm_LastSent = -1; /* the port's: the slot of the last message queued that gets an answer (cm_AwaitSent) */

/* ---- the port's shared region (aishared.h): a send applied in place, held in its group or refused ----------- */

/* a group's messages a region holds until its end; a longer group is refused whole */
#define CM_SHARED_GROUP_MAX 64
#define CM_NO_GROUP (-1)

typedef struct CMSHAREDMSG {
  G17MSG m;
  int slot;
  unsigned short textLen; /* its long message (cm_SetLongMsg), 0 none */
  unsigned char text[sizeof(cm_SplitMsg.data)];
} CMSHAREDMSG;

static CMSHAREDMSG cm_SharedGroup[CM_SHARED_GROUP_MAX];
/* where the open group's messages start: a group's handlers can run regions of their own (an event's alloc) whose
   groups are held behind it while it is applied */
static int cm_SharedGroupBase;
static int cm_SharedGroupLen = CM_NO_GROUP;
static int cm_SharedGroupSlot;  /* its GROUP_BEGIN's */
static int cm_SharedGroupFails; /* a message it could not hold or must not apply: refused whole at its end */


/* the next sequence number's slot, without a message on the wire: its state at once, as the echo would set it, so
   that a wait for it (cm_AwaitSent) ends at once */
static int cm_TakeSlot(int state) {
  unsigned int i = (cm_TailSeqNo + 1) & (CM_SEND_SLOTS - 1);

  cm_TailSeqNo++;
  cm_SentNest[i] = sv_FrameNest;
  cm_TxStates_tbl[i].state = (unsigned char)state;
  cm_TxStates_tbl[i].kind = 0;
  cm_TxStates_tbl[i].idx = (int)i;
  cm_TxStates_tbl[i].ref = 0;
  cm_LastSent = (int)i;
  return (int)i;
}

/* the long message cm_SetLongMsg gave the send, consumed as the wire's parts would be; its length */
static unsigned short cm_TakeLongText(unsigned char *to) {
  unsigned short n = 0;

  if (cm_SplitLenMsg != 0) {
    n = cm_SplitMsg.len;
    if (to != 0)
      memcpy(to, cm_SplitMsg.data, n);
    cm_SplitLenMsg = 0;
  }
  return n;
}

/* the value a handler gives its message's slot (a hired or created character, a bought object): run in place it has
   s 0, so it keeps the value here (cm_KeepValue) for the region's slot (cm_SetHereSlot) */
static unsigned char cm_HereKind;
static void *cm_HereRef;

static void cm_KeepValue(int kind, void *ref) {
  cm_HereKind = (unsigned char)kind;
  cm_HereRef = ref;
}

/* sets the slot's value p of the kind: a World record's by its reference */
static void cm_SetSlotValue(G17STAT *s, int kind, void *p) {
  s->kind = (unsigned char)kind;
  if (kind == CM_SLOT_BUILDING)
    s->world = ai_BuildingRef(p);
  else if (kind == CM_SLOT_OBJECT)
    s->world = ai_ObjectRef(p);
  else if (kind == CM_SLOT_EVENT)
    s->world = he_EventRef(p);
  else if (kind == CM_SLOT_PARTY)
    s->world = cm_PartyRef(p);
  else
    s->ref = p;
}

/* m's check (check) or handler run here as another machine's message: its long message where cm_ExecCommands puts
   it, the region suspended, the queries' cursors and the long message of the code around it kept */
static int cm_RunHere(G17MSG *m, const unsigned char *text, unsigned short textLen, int check) {
  unsigned char outer[CM_LONG_MESSAGE_SIZE];
  unsigned int outerLen = cm_LongMsgLenVar;
  GMQUERIES q;
  AISHARED region;
  int r;

  memcpy(outer, cm_LongMessage_arr, sizeof(outer));
  memcpy(cm_LongMessage_arr, text, textLen);
  cm_LongMsgLenVar = textLen;
  gm_SaveQueries(&q);
  region = ai_SharedSuspend();
  m->size = cm_MessageSize(m);
  m->sender = CM_SENDER_SERVER;
  m->idx = CM_UNSEQUENCED;
  if (check)
    r = cm_Checks[m->type](m);
  else {
    netsum_TraceMsg("here", m);
    ai_CountApplied(m->type);
    cm_KeepValue(0, 0);
    r = cm_Handlers[m->type](m, 0);
  }
  ai_SharedEnd(region);
  gm_RestoreQueries(&q);
  memcpy(cm_LongMessage_arr, outer, sizeof(outer));
  cm_LongMsgLenVar = outerLen;
  return r;
}

/* a slot's state after its handler ran in place (r its result), with the value the handler kept, as an echo's; a
   refusal's kind too (cm_ExMakeGoods' missing inputs) */
static void cm_SetHereSlot(int slot, int r) {
  cm_TxStates_tbl[slot].state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
  cm_TxStates_tbl[slot].kind = cm_HereKind;
  if (r == 0)
    cm_SetSlotValue(&cm_TxStates_tbl[slot], cm_HereKind, cm_HereRef);
}

/* the group's end: every message checked against the state, then all applied in their order or none (as
   cm_CheckGroup and cm_ExecCommands on arrival); the end's slot */
static int cm_SharedGroupEnd(void) {
  int end = cm_TakeSlot(CM_SLOT_PENDING);
  int ok = cm_SharedGroupFails == 0;
  int base = cm_SharedGroupBase, n = cm_SharedGroupLen, begin = cm_SharedGroupSlot;
  int i, r;
  CMSHAREDMSG *g;

  cm_SharedGroupLen = CM_NO_GROUP;
  cm_SharedGroupBase = base + n;
  for (i = 0; ok && i < n; i++) {
    g = &cm_SharedGroup[base + i];
    if (cm_RunHere(&g->m, g->text, g->textLen, 1) != 0)
      ok = 0;
  }
  if (!ok)
    cm_KeepValue(0, 0);
  for (i = 0; i < n; i++) {
    g = &cm_SharedGroup[base + i];
    r = ok ? cm_RunHere(&g->m, g->text, g->textLen, 0) : 1;
    cm_SetHereSlot(g->slot, r);
  }
  cm_SharedGroupBase = base;
  cm_TxStates_tbl[begin].state = ok ? CM_SLOT_DONE : CM_SLOT_REFUSED;
  cm_TxStates_tbl[end].state = ok ? CM_SLOT_DONE : CM_SLOT_REFUSED;
  return end;
}

void cm_SharedClose(void) {
  if (cm_SharedGroupLen == CM_NO_GROUP)
    return;
  ai_SharedRefused("a group left open at the region's end", CMMSG_GROUP_BEGIN);
  cm_SharedGroupFails++;
  cm_SharedGroupEnd();
}

/* the kind of the event a send names: a long message's new record by its kind, a post's record, the record of the
   job a character leaves (0x47); -1 none */
static int cm_SendEvent(const G17MSG *src) {
  HEEVENT *e = 0;
  AICHAR *c;

  switch (src->type) {
  case CMMSG_LONG_MESSAGE:
    return cm_SplitLenMsg != 0 ? ((const AIMSG *)cm_SplitMsg.data)->type : -1;
  case CMMSG_SET_HE:
    e = he_EventById(src->setHE.id);
    break;
  case CMMSG_CHANGE_PLAYER_HE:
    /* a job freed under him reads as the cleared slot's kind 0 (he.c he_DetachFreedJob) */
    if ((c = gm_FindChar(src->clear.charId)) != 0 && c->job != WORLD_REF_NONE)
      return he_JobKind(c->job);
    break;
  default:
    return -1;
  }
  return e != 0 ? e->kind : -1;
}

/* a send inside a shared region: applied in place, held in its group, or refused (aishared.h). A type its sender
   applies by call (cm_CallHere) comes here only inside a group */
static int cm_SendShared(G17MSG *src) {
  CMSHAREDMSG *g;
  int k, slot, r;

  if (src->type == CMMSG_SYS)
    k = cm_SharedSysClass(src->data[0]);
  else
    k = cm_SharedClassOf(src->type, cm_SendEvent(src));
  if (k == CM_SHARED_EVENT || k == CM_SHARED_SESSION ||
      (k == CM_SHARED_BY_CALL && cm_SharedGroupLen == CM_NO_GROUP)) {
    ai_SharedRefused(k == CM_SHARED_EVENT     ? "a class c send refused"
                     : k == CM_SHARED_SESSION ? "a session message refused"
                                              : "a message its sender applies by call refused",
                     src->type);
    cm_TakeLongText(0);
    if (cm_SharedGroupLen != CM_NO_GROUP)
      cm_SharedGroupFails++;
    return cm_TakeSlot(CM_SLOT_REFUSED);
  }
  if (k == CM_SHARED_GROUP_BEGIN && cm_SharedGroupLen == CM_NO_GROUP) {
    cm_SharedGroupLen = 0;
    cm_SharedGroupFails = 0;
    cm_SharedGroupSlot = cm_TakeSlot(CM_SLOT_PENDING);
    return cm_SharedGroupSlot;
  }
  if (k == CM_SHARED_GROUP_END)
    return cm_SharedGroupLen != CM_NO_GROUP ? cm_SharedGroupEnd() : cm_TakeSlot(CM_SLOT_DONE);
  /* a message, or a GROUP_BEGIN inside a group, which its check passes (cm_CheckGroup) */
  if (cm_SharedGroupLen == CM_NO_GROUP) {
    unsigned char text[sizeof(cm_SplitMsg.data)];
    unsigned short n = cm_TakeLongText(text);
    G17MSG m = *src;

    slot = cm_TakeSlot(CM_SLOT_PENDING);
    r = cm_RunHere(&m, text, n, 0);
    cm_SetHereSlot(slot, r);
    return slot;
  }
  slot = cm_TakeSlot(CM_SLOT_PENDING);
  if (cm_SharedGroupBase + cm_SharedGroupLen == CM_SHARED_GROUP_MAX) {
    ai_SharedRefused("a group too long to hold", src->type);
    cm_TakeLongText(0);
    cm_SharedGroupFails++;
    return slot;
  }
  g = &cm_SharedGroup[cm_SharedGroupBase + cm_SharedGroupLen++];
  g->m = *src;
  g->slot = slot;
  g->textLen = cm_TakeLongText(g->text);
  return slot;
}

/* a send of type inside a shared region without its message: as cm_QueueSend's checks and cm_SendShared's apply in
   place (cm_RunHere), with apply(arg) as the handler. -2 where the send takes the message's way: outside a region, or
   inside a group the region holds */
static int cm_CallHere(int type, int (*apply)(void *), void *arg) {
  GMQUERIES q;
  AISHARED region;
  int slot, r;

  if (!ai_InShared() || cm_SharedGroupLen != CM_NO_GROUP)
    return -2;
  if (viewchaos_Acting == sv_FrameNest)
    netsum_Trace("viewchaos: sent a message of type %d", type);
  if (net_Conn_rec.closed != 0)
    return -1;
  cm_TakeLongText(0);
  slot = cm_TakeSlot(CM_SLOT_PENDING);
  gm_SaveQueries(&q);
  region = ai_SharedSuspend();
  ai_CountApplied(type);
  cm_KeepValue(0, 0);
  r = apply(arg);
  ai_SharedEnd(region);
  gm_RestoreQueries(&q);
  cm_SetHereSlot(slot, r);
  return slot;
}

static int cm_ApplyFieldValues(void *fields);
static int cm_ApplyRemoveGoods(int objId, int item);
static int cm_ApplyFieldDeltas(void *fields);
static int cm_ApplySetField(void *msg);
static int cm_ApplyFloatDelta(void *msg);
static int cm_ApplyRelations(void *msg);
static int cm_ApplyDesireDeltas(G17FIELDS *f);
static int cm_ApplyApDelta(const G17APDELTAMSG *a);
static int cm_ApplyAddSkill(const G17SKILLMSG *sk);
static int cm_ApplyCharModel(void *msg);
static int cm_ApplyLoadStatistics(void *data);
static int cm_ApplyUpdateSmoke(void *msg);
static int cm_ApplySkillsChanged(void *msg);
static int cm_ApplyDecisionValue(void *msg);
static int cm_ApplyHeldRounds(void *msg);
static int cm_ApplyAddStraftat(void *crime);
static int cm_ApplyRetireCrime(void *msg);
static int cm_ApplyProofExecuted(const G17PROOFMSG *p);
static int cm_ApplyDropEvidence(const G17DROPEVIDENCEMSG *d);
static int cm_ApplyDarkCorner(void *msg);
static int cm_ApplyHandOverCrimes(void *msg);
static int cm_HandOverCrimes(const G17HANDOVERMSG *h);
static int cm_ApplySpyReport(void *msg);
static int cm_ApplyApplication(void *app);
static int cm_ApplyOfficeMessage(void *office);
static int cm_ApplyCreateSermon(void *msg);
static int cm_CreateSermon(G17OBJMSG *g, AIOBJ **made);
static int cm_ApplyTableRequest(void *msg);
static int cm_ApplyOfficeSwap(void *trade);
static int cm_ApplyGraveOrder(void *order);
static int cm_ApplyGraveMove(void *move);
static int cm_ApplyRaiseDead(void *raise);
static int cm_ApplyCreateAlchemist(void *create);
static int cm_ApplyAlchemistOrder(void *order);
static int cm_AlchemistOrder(AHMORDER *o, int *done);
static int cm_RaiseDead(GVRAISE *r);
static int cm_CreateAlchemist(AHMCREATEMSG *c);
static int cm_ApplyMoveGoods(void *msg);
static int cm_ApplyMoveGoodsUnchecked(void *msg);
static int cm_ApplyMoveObject(void *msg);
static int cm_ApplyRemoveOwned(void *msg);
static int cm_ApplyGoodsDelta(const G17GOODSMSG *d);
static int cm_ApplySellObjekt(void *msg);
static int cm_MakeGoods(G17MAKEMSG *mk, G17STAT *s);
static int cm_ApplyMakeGoods(void *msg);
static int cm_ApplyDeleteObject(void *msg);
static int cm_ApplyOwnership(void *msg);
static int cm_ApplySetHome(void *msg);
static int cm_ApplyGebUpgrade(void *msg);
static int cm_ApplyBuildingDestroyed(void *msg);
static int cm_ApplyFreeObject(void *msg);
static int cm_ApplyCartState(void *msg);
static int cm_ApplyClearRoute(void *msg);
static int cm_ApplyCreateBuilding(void *msg);
static int cm_CreateGeb(G17GEBMSG *g, G17STAT *s);
static int cm_ApplyCreateGeb(void *msg);
static int cm_PlacePlant(G17PLANTMSG *pl, G17STAT *s);
static int cm_ApplySetPlant(void *msg);
static int cm_ChrWalkTo(G17WALKMSG *w, G17STAT *s);
static int cm_ApplyChrWalkTo(void *msg);
static int cm_ApplyChrWalkToDummy(void *msg);
static int cm_ApplyChrMoveToUniverse(void *msg);
static int cm_ApplyChrStop(void *msg);
static int cm_PlaceOnStage(G17STAGEMSG *st, G17STAT *s);
static int cm_ApplyPlaceOnStage(void *msg);
static int cm_ChrGotoBuilding(G17GOTOMSG *go, G17STAT *s);
static int cm_ApplyChrGotoBuilding(void *msg);
static int cm_ApplyChrUseGates(void *msg);
static int cm_ApplyChrAnim(void *msg);
static int cm_ApplyCharHalt(void *msg);
static int cm_ApplySetJob(void *msg);
static int cm_ApplyChrDelete(void *msg);
static int cm_ApplyLongMessage(void *arg);
static int cm_ApplySetHE(void *arg);
static int cm_ApplyChangePlayerHe(void *arg);
static int cm_LongMessageEvent(const unsigned char *text, G17STAT *s);
static int cm_SetHE(G17SETHEMSG *h, const unsigned char *tail, G17STAT *s);
static void cm_ChangePlayerHe(const G17CHARCLEARMSG *d);
static int cm_NewParty(const unsigned char *text, CMNEWPARTYMSG *d, G17STAT *s);
static int cm_ApplyNewParty(void *arg);
static int cm_ApplyLeaveParty(void *msg);
static int cm_ApplyMasterChange(void *msg);
static int cm_ApplyCancelParty(void *msg);
static int cm_ApplyCutsceneReady(void *msg);
static int cm_ApplyPartyPostpone(void *arg);
static int cm_CreateCharacter(G17CHARMSG *c, G17STAT *s);
static int cm_ApplyCreateCharacter(void *msg);
static int cm_TakeOverCharacter(G17TAKEOVERMSG *t, G17STAT *s);
static int cm_ApplyTakeOverCharacter(void *msg);
static int cm_Hire(G17HIREMSG *h, G17STAT *s);
static int cm_ApplyHire(void *msg);
static int cm_KillCharacter(G17KILLMSG *k, G17STAT *s);
static int cm_ApplyKillCharacter(void *msg);
static int cm_SpawnCharacter(G17SPAWNMSG *sp, G17STAT *s);
static int cm_ApplySpawnCharacter(void *msg);

int cm_InPlace(void) { return ai_InShared() && cm_SharedGroupLen == CM_NO_GROUP && net_Conn_rec.closed == 0; }

static int cm_Muted;

void cm_Mute(int on) { cm_Muted = on; }

/* 1 where a send of type is applied by its sender's call without a slot, which none of its callers reads (cm_InPlace):
   the pending long message consumed, the apply counted as in place */
static int cm_HereWithoutSlot(int type) {
  if (!cm_InPlace())
    return 0;
  cm_TakeLongText(0);
  ai_CountApplied(type);
  return 1;
}

/* the arguments of an apply whose send carries a long message (cm_SetLongMsg) */
typedef struct CMHERETEXT {
  G17MSG *m;
  unsigned char text[sizeof(cm_SplitMsg.data)];
} CMHERETEXT;

/* m's send inside a shared region, classified as cm_SendShared classifies it (the message of an event whose kind is
   not shared is refused there): apply(CMHERETEXT) through cm_CallHere, the send's long message in its text where
   cm_RunHere puts it, over the long message of the code around it. -2 where the send takes the message's way */
static int cm_CallHereText(G17MSG *m, int (*apply)(void *)) {
  CMHERETEXT t;

  if (!cm_InPlace() || cm_SharedClassOf(m->type, cm_SendEvent(m)) != CM_SHARED_BY_CALL)
    return -2;
  t.m = m;
  memcpy(t.text, cm_LongMessage_arr, sizeof(t.text));
  cm_TakeLongText(t.text);
  return cm_CallHere(m->type, apply, &t);
}

/* 0x4c39c0, queues a copy of src in the send ring; returns its slot, -1: closed, muted or the slot is still in use.
   The port's: inside a shared region applied in place (cm_SendShared) */

int cm_QueueSend(G17MSG *src) {
  G17MSG *m, *p;
  unsigned int i;
  int answered;

  if (viewchaos_Acting == sv_FrameNest)
    netsum_Trace("viewchaos: sent a message of type %d", src->type);
  if (net_Conn_rec.closed != 0 || cm_Muted)
    return -1;
  if (ai_InShared())
    return cm_SendShared(src);
  i = cm_TailSeqNo + 1;
  m = &cm_SendRing[i & (CM_SEND_SLOTS - 1)];
  i &= 0x7fff;
  if (net_Conn_rec.s != INVALID_SOCKET && (G17MSG *)net_Conn_rec.tx == m)
    return -1;
  for (p = cm_SendFifo_ptr; p != 0; p = p->next)
    if (p == m)
      return -1;
  cm_TailSeqNo++;
  *m = *src;
  m->size = cm_MessageSize(m);
  m->sender = 0;
  netsum_TraceMsg("send", m); /* the port's network trace (netsum.h) */
  m->idx = i;
  m->seq = cm_TailSeqNo;
  m->next7 = 0;
  netrec_Sent(m); /* the port's record and replay (netrec.h) */
  ai_CountSend(m->type);
  if (src->type == CMMSG_SYS && src->data[0] == CMSYS_SYNC)
    cm_LastSyncCount = m->seq;
  /* the server takes these, no answer comes: their slots are done at once, or a send group a frame queued one in
     (a message box's frames between cm_BeginSendGroup and cm_EndSendGroup) would wait for it until the ring wraps */
  answered = src->type != CMMSG_SYS ||
             (src->data[0] != CMSYS_TURN_DONE && src->data[0] != CMSYS_SOLO_CLOCK && src->data[0] != CMSYS_STATE_HASH &&
              src->data[0] != CMSYS_RESYNC_REQUEST && src->data[0] != CMSYS_RESYNC_READY &&
              src->data[0] != CMSYS_RESYNC_LATER && src->data[0] != CMSYS_RESYNC_DONE);
  if (answered)
    cm_LastSent = (int)i;
  cm_TxStates_tbl[i].state = answered ? CM_SLOT_PENDING : CM_SLOT_DONE;
  cm_TxStates_tbl[i].idx = i;
  cm_SentNest[i] = sv_FrameNest;
  p = cm_SendFifo_ptr;
  if (p != 0) {
    while (p->next != 0)
      p = p->next;
    m->prev = p;
    p->next = m;
  } else {
    cm_SendFifo_ptr = m;
    m->prev = 0;
  }
  m->next = 0;
  if (cm_SplitLenMsg != 0)
    m->next7 = cm_QueueSplit();
  return i;
}
/* 0x4c3ae0, the state of slot h, -1: no slot */

int cm_GetSlotState(int h) {
  if (h >= 0 && h < CM_SEND_SLOTS)
    return cm_TxStates_tbl[h].state;
  return -1;
}
/* 0x4c3b10, the value of slot h */

void *cm_GetSlotValue(int h) {
  G17STAT *s;

  if (h < 0 || h >= CM_SEND_SLOTS)
    return 0;
  s = &cm_TxStates_tbl[h];
  if (s->kind == CM_SLOT_BUILDING)
    return ai_BuildingOf(s->world);
  if (s->kind == CM_SLOT_OBJECT)
    return ai_ObjectOf(s->world);
  if (s->kind == CM_SLOT_EVENT)
    return he_EventOf(s->world);
  if (s->kind == CM_SLOT_PARTY)
    return cm_PartyOf(s->world);
  return s->ref;
}
/* 0x4c3b30, marks the start of a group of messages */

void cm_BeginSendGroup(void) {
  cm_FirstSeqGroup = cm_TailSeqNo + 1;
  cm_GroupNest = sv_FrameNest;
}
/* 0x4c3b40, marks its end */

void cm_EndSendGroup(void) { cm_GroupEndSeqNo = cm_TailSeqNo + 1; }
/* 0x4c3b50, the state of the group: 1 done, 0 pending, -1 one failed */

int cm_SendGroupState(void) {
  int ret;
  unsigned int s;

  ret = 1;
  if (cm_FirstSeqGroup != cm_GroupEndSeqNo) {
    for (s = cm_FirstSeqGroup; s < cm_GroupEndSeqNo; s++) {
      if (cm_SentNest[s & (CM_SEND_SLOTS - 1)] > cm_GroupNest)
        continue;
      if (cm_TxStates_tbl[s & (CM_SEND_SLOTS - 1)].state == CM_SLOT_PENDING) {
        ret = 0;
        break;
      }
      if (cm_TxStates_tbl[s & (CM_SEND_SLOTS - 1)].state == CM_SLOT_REFUSED)
        ret = -1;
    }
  }
  return ret;
}

int cm_Awaiting;

void cm_AwaitStep(unsigned mask) {
  /* the port's detector: a region's sends are applied at once, so nothing there needs a wait, whose frames would
     run the game inside the AI's pass */
  if (ai_InShared())
    ai_SharedRefused("a wait for an answer", -1);
  if (netrec_Budgeted()) {
    cm_Awaiting++;
    sv_RunFrame(0, mask | SV_FRAME_NET);
    cm_Awaiting--;
  } else
    sv_PumpNet();
}

int cm_AwaitSlot(int h, unsigned mask) {
  while (cm_GetSlotState(h) == CM_SLOT_PENDING)
    cm_AwaitStep(mask);
  return cm_GetSlotState(h);
}

int cm_AwaitGroup(unsigned mask) {
  int state;

  while ((state = cm_SendGroupState()) == 0)
    cm_AwaitStep(mask);
  return state;
}

int cm_AwaitSent(unsigned mask) { return cm_AwaitSlot(cm_LastSent, mask); }

unsigned cm_SyncLate;

unsigned cm_SendSync(void *msg) {
  if (cm_SendExSysMessage(CMSYS_SYNC, msg) < 0)
    return 0;
  return (unsigned)cm_LastSyncCount;
}

int cm_SyncPending(unsigned seq) {
  return seq != 0 && net_Conn_rec.closed == 0 && (int)(seq - cm_SyncAnswered) > 0;
}

void cm_SyncLateNames(char *out, int size) {
  const AICHAR *c;
  int k, n = 0;

  out[0] = 0;
  for (k = 0; k < AI_HOME_SLOTS; k++) {
    if ((cm_SyncLate & (1u << k)) == 0 || ai_HomeChars[k] == -1 || (c = gm_FindChar(ai_HomeChars[k])) == 0)
      continue;
    n += snprintf(out + n, (size_t)(size - n), "%s%s %s", n != 0 ? ", " : "", c->firstName, c->familyName);
    if (n >= size)
      break;
  }
}

static unsigned cm_DayBarrier;
static void (*cm_DayBarrierTurn)(void);

unsigned cm_SendDayBarrier(void (*turn)(void)) {
  cm_DayBarrierTurn = turn;
  cm_DayBarrier = cm_SendSync(0);
  return cm_DayBarrier;
}

void cm_PumpSends(void) {
  if (netrec_Budgeted())
    cm_FlushSendQueue();
  else
    sv_PumpNet();
}
/* 0x4c3ba0, starts a field block about object o (id) */

void cm_BeginFieldBlock(const void *o, int id) {
  AIBLD *a;
  AIOBJ *b;
  AICHAR *c;

  cm_stFieldBlock.id = id;
  cm_stFieldBlock.n = 0;
  memset(cm_stFieldBlock.buf, 0, sizeof(cm_stFieldBlock.buf));
  cm_FldBlockLength = 0;
  if (gm_FindById(&a, &b, &c, id) != 0)
    cm_FieldObject = o;
}
/* 0x4c3c00, adds n values of size bytes at field as differences to the object's values
   @original as cm_AddFieldValue: the loops walk the parameter v itself (likely VC6's cast-as-lvalue
   `*((T *)v)++`, written through the union q) and the object through its own pointer o; indexed loops let
   VC6 fuse the three pointers into one base with two differences */

int cm_AddFieldDelta(unsigned char size, unsigned char n, unsigned short field,
                     const void *v) {
  union {
    unsigned char *b;
    unsigned short *w;
    short *s;
    int *i;
  } p; /* the entry: size, n, field, the deltas */
  union {
    const void *v;
    const unsigned char *b;
    const short *s;
    const int *i;
  } q; /* the caller's values */
  union {
    const unsigned char *b;
    const short *s;
    const int *i;
  } o; /* the object's values */
  unsigned int i, len;

  if (size != 1 && size != 2 && size != 4)
    return 1;
  len = n * size + cm_FldBlockLength + 4;
  if (len >= 0x77)
    return 1;
  p.b = &cm_stFieldBlock.buf[cm_FldBlockLength];
  cm_stFieldBlock.n++;
  cm_FldBlockLength = len;
  *p.b++ = size;
  *p.b++ = n;
  *p.w++ = field;
  o.b = (const unsigned char *)cm_FieldObject + field;
  switch (size) {
  case 1:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.b++ = *q.b++ - *o.b++;
      v = q.v;
    }
    break;
  case 2:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.s++ = *q.s++ - *o.s++;
      v = q.v;
    }
    break;
  case 4:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.i++ = *q.i++ - *o.i++;
      v = q.v;
    }
    break;
  }
  return 0;
}
/* 0x4c3d00, adds n values of size bytes at field (a plain copy) */

int cm_AddFieldValues(unsigned char size, unsigned char n, unsigned short field,
                      void *v) {
  union {
    unsigned char *b;
    unsigned short *w;
  } p; /* the entry: size, n (bytes), field (a word) */
  unsigned int len;

  if (size != 1 && size != 2 && size != 4)
    return 1;
  len = size * n + 4 + cm_FldBlockLength;
  if (len >= 0x77)
    return 1;
  p.b = &cm_stFieldBlock.buf[cm_FldBlockLength];
  cm_FldBlockLength = len;
  cm_stFieldBlock.n++;
  *p.b++ = size;
  *p.b++ = n;
  *p.w = field;
  memcpy(p.b + 2, v, size * n);
  return 0;
}
/* 0x4c3d90, as 0x4c3d00, value by value
   @original the copies walk the parameter v itself (likely VC6's cast-as-lvalue `*((T *)v)++`, which our checker
   does not parse; written through the union q): v is loaded after each loop's guard, where a typed local
   pointer per case loads it before the guard */

int cm_AddFieldValue(unsigned char size, unsigned char n, unsigned short field,
                     const void *v) {
  union {
    unsigned char *b;
    unsigned short *w;
    short *s;
    int *i;
  } p; /* the entry: size, n, field, the values */
  union {
    const void *v;
    const unsigned char *b;
    const short *s;
    const int *i;
  } q; /* the caller's values */
  unsigned int i, len;

  if (size != 1 && size != 2 && size != 4)
    return 1;
  len = n * size + cm_FldBlockLength + 4;
  if (len >= 0x77)
    return 1;
  p.b = &cm_stFieldBlock.buf[cm_FldBlockLength];
  cm_stFieldBlock.n++;
  cm_FldBlockLength = len;
  *p.b++ = size;
  *p.b++ = n;
  *p.w++ = field;
  switch (size) {
  case 1:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.b++ = *q.b++;
      v = q.v;
    }
    break;
  case 2:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.s++ = *q.s++;
      v = q.v;
    }
    break;
  case 4:
    for (i = 0; i < n; i++) {
      q.v = v;
      *p.i++ = *q.i++;
      v = q.v;
    }
    break;
  }
  return 0;
}
/* 0x4c3e70, starts the second field block about the character p (its netId) */

void ai_BeginDesireBlock(struct AICHAR *p) {
  ai_DesireBlock.id = p->netId;
  ai_DesireBlock.n = 0;
  memset(ai_DesireBlock.buf, 0, sizeof(ai_DesireBlock.buf));
  ai_DesireBlockLength = 0;
  ai_DesireBlockChar = p;
}
/* 0x4c3eb0, adds the pair (k, v) to the second field block */

int ai_AddDesireDelta(int k, float v) {
  union {
    unsigned char *b;
    float *f;
  } p; /* the pair: the kind (a byte), the delta */
  unsigned int len;

  len = ai_DesireBlockLength + 5;
  if (len >= 0x77)
    return 1;
  p.b = &ai_DesireBlock.buf[ai_DesireBlockLength];
  ai_DesireBlockLength = len;
  ai_DesireBlock.n++;
  *p.b++ = k;
  *p.f = v;
  return 0;
}
/* 0x4c3ef0, sets cm_SpeedLevel (0..4) through message 0x12 */

void cm_SetSpeedLevel(unsigned int v) {
  int buf[CMSYS_ARGS];

  if (v >= 4)
    v = 4;
  if (v != cm_SpeedLevel) {
    buf[0] = v;
    cm_SendExSysMessage(CMSYS_SPEED, buf);
  }
}
/* 0x4c3f20, raises cm_SpeedLevel */

void cm_RaiseSpeedLevel(void) {
  int buf[CMSYS_ARGS];

  if (cm_SpeedLevel < 4) {
    buf[0] = cm_SpeedLevel + 1;
    cm_SendExSysMessage(CMSYS_SPEED, buf);
  }
}
/* 0x4c3f50, lowers cm_SpeedLevel */

void cm_LowerSpeedLevel(void) {
  int buf[CMSYS_ARGS];

  if (cm_SpeedLevel > 0) {
    buf[0] = cm_SpeedLevel - 1;
    cm_SendExSysMessage(CMSYS_SPEED, buf);
  }
}
/* 0x4c3f80, returns the speed level cm_SpeedLevel (unsigned: he_MoveReaper converts it as one) */

unsigned int cm_GetSpeedLevel(void) { return cm_SpeedLevel; }
/* 0x4c3f90, message 0x13 with the player's id; its slot (the original's eax, which ai_OptionsMenu awaits) */

int cm_SendPlayerId(void) {
  int buf[CMSYS_ARGS];

  buf[0] = ai_Chars[ai_PlayerId].netId;
  return cm_SendExSysMessage(CMSYS_PLAYER_LEFT, buf);
}
/* 0x4c3fd0, receives the waiting messages into the receive list; 1: no free record */

int(cm_ReceiveMessages)(void) {
  if (net_Conn_rec.s != INVALID_SOCKET) {
    netrec_Poll(); /* the port's record and replay (netrec.h) */
    if (net_Conn_rec.rx != 0) {
      net_Recv();
      if (net_Conn_rec.rx != 0) {
        netrec_AwaitMessage(); /* the port's: a loop that waits for a message does not spin (netrec.h) */
        return 0;
      }
    }
    do {
      cm_RecvCount++;
      netsum_TraceMsg("recv", &cm_RecvMsg); /* the port's network trace (netsum.h) */
      netrec_Received(&cm_RecvMsg);         /* the port's record (netrec.h) */
      if (cm_EnqueueReceived(&cm_RecvMsg) != 0)
        return 1;
      net_Conn_rec.rx = (NETPKT *)&cm_RecvMsg;
      net_Recv();
    } while (net_Conn_rec.rx == 0);
  }
  return 0;
}
/* 0x4c4030, waits up to timeout ms for a message of type type */

G17MSG *(cm_WaitMessage)(unsigned char type, int timeout) {
  G17MSG *m;
  unsigned int end;

  end = d3_Time + timeout;
  while (d3_Time < end) {
    cm_FlushSendQueue();
    (cm_ReceiveMessages)();
    /* the port's: without a connection nothing polls (netrec_Poll), and the clock moves only on the game's thread */
    if (net_Conn_rec.s == INVALID_SOCKET)
      netrec_Unconnected();
    for (m = cm_FifoRecv; m != 0; m = m->next)
      if (m->type == type)
        return m;
  }
  return 0;
}
/* 0x4c4080, appends a copy of src to the receive list; 1: no free record (closes the connection) */

int cm_EnqueueReceived(G17MSG *src) {
  G17MSG *m, *p;

  m = cm_FreeRecv;
  if (m == 0) {
    if (net_Conn_rec.s != INVALID_SOCKET)
      net_Close();
    return 1;
  }
  cm_FreeRecv = cm_FreeRecv->next;
  *m = *src;
  m->size = cm_MessageSize(m);
  if (cm_FifoRecv != 0) {
    for (p = cm_FifoRecv; p->next != 0; p = p->next)
      ;
    m->prev = p;
    m->next = 0;
    p->next = m;
  } else {
    m->prev = 0;
    m->next = 0;
    cm_FifoRecv = m;
  }
  return 0;
}
/* 0x4c4130, takes m out of the receive list and frees it */

void cm_FreeReceived(G17MSG *m) {
  if (m->prev != 0)
    m->prev->next = m->next;
  else
    cm_FifoRecv = m->next;
  if (m->next != 0)
    m->next->prev = m->prev;
  m->prev = 0;
  m->next = cm_FreeRecv;
  cm_FreeRecv = m;
}
/* 0x4c4190, "cm_ExecCommand": runs the received messages (groups 5..6 checked first by 0x4c43c0), frees them;
   when the connection is closed, fails all of them. The port's: in their order, a split message still missing parts
   holds the rest */

int cm_ExecCommands(void) {
  G17MSG *m, *t, *next, *grp;
  G17STAT *s;
  int ok, i;
  unsigned int pointType, pointSender, pointSeq, pointSub;

  if (net_Conn_rec.closed != 0) {
    while (cm_FifoRecv != 0) {
      m = cm_FifoRecv;
      if (m->idx != CM_UNSEQUENCED) {
        s = &cm_TxStates_tbl[m->idx & (CM_SEND_SLOTS - 1)];
        s->state = CM_SLOT_REFUSED;
        s->kind = 0;
        s->ref = 0;
      }
      cm_FreeReceived(m);
    }
    for (i = 0; i < CM_SEND_SLOTS; i++)
      cm_TxStates_tbl[i].state = CM_SLOT_REFUSED;
    if (ai_GameOver == 0) {
      netsum_Trace("net: connection lost");
      ai_GameOver = 1;
      sv_PopTo(main_GameLoop);
    }
  }
  grp = 0;
  for (m = cm_FifoRecv; m != 0; m = next) {
    if (netrec_Held(m)) /* the port's LOCKSTEP: an input runs at the next turn (netrec.h) */
      break;
    t = m;
    next = m->next;
    ok = 1;
    if (grp == 0) {
      if (m->type == CMMSG_GROUP_BEGIN)
        grp = m;
    } else if (m->type == CMMSG_GROUP_END) {
      if (cm_CheckGroup(grp) == 0)
        ok = 0;
      t = grp;
      next = grp->next;
      grp = 0;
    }
    if (grp != 0)
      ok = 0;
    /* the port's: the server may relay another connection's messages between a message and its parts. The
       original skipped the message and ran those first, so whether it ran before or after them (before or after a
       minute's step: an event, a draw) depended on the poll its parts came in; now it holds them, as a group does */
    if (t->type != CMMSG_SPLIT && ok && cm_SplitComplete(t) == 0)
      break;
    if (t->type != CMMSG_SPLIT && ok) {
      if (t == cm_FifoRecv) {
        cm_FifoRecv = next;
      } else {
        t->prev->next = t->next;
        if (t->next != 0)
          t->next->prev = t->prev;
      }
      t->prev = 0;
      t->next = cm_FreeRecv;
      cm_FreeRecv = t;
      cm_JoinSplit(t);
      netrec_Run(t);
      if (t->type < CMMSG_COUNT) {
        if (t->idx == CM_UNSEQUENCED) {
          s = 0;
        } else {
          s = &cm_TxStates_tbl[t->idx & (CM_SEND_SLOTS - 1)];
          s->state = CM_SLOT_REFUSED;
          s->kind = 0;
          s->ref = 0;
          if (t->seq != cm_LastReqCount + 1) {
            if (t->seq == (unsigned int)cm_LastSyncCount) {
              char buf[0x100];
              sprintf(buf,
                      "cm_ExecCommand(): Received a Command with Count == "
                      "cm_LastSyncCount, cmd->Count is %u, LastRequCnt is %u",
                      t->seq, cm_LastReqCount);
            } else if (t->type == CMMSG_SYS && t->data[0] == CMSYS_SYNC) {
              char buf[0x100];
              sprintf(buf,
                      "cm_ExecCommand(): Received Sync, cmd->Count is %u, "
                      "LastRequCnt is %u",
                      t->seq, cm_LastReqCount);
            } else {
              char buf[0x100];
              sprintf(buf,
                      "cm_ExecCommand(): Lost a Command, cmd->Count is %u, "
                      "cm_LastRequCount is %u",
                      t->seq, cm_LastReqCount);
              cm_LastReqCount = t->seq;
            }
          } else {
            cm_LastReqCount = t->seq;
          }
        }
        /* the port's STEPSUM= (netsum.h), off unless given: the message named before its handler may free it */
        pointType = t->type;
        pointSender = t->sender;
        pointSeq = t->seq;
        pointSub = t->data[0];
        cm_Handlers[t->type](t, s);
        netsum_Point((int)pointType, pointSender, pointSeq, pointSub);
      }
    }
  }
  return 0;
}
/* 0x4c43c0, checks the messages of the group grp (5 .. 6): all pass: 1 at both ends, else 2 for all */

int cm_CheckGroup(G17MSG *grp) {
  G17MSG *p;
  int ok;

  ok = 1;
  p = grp->next;
  while (ok && p->type != CMMSG_GROUP_END) {
    if (cm_Checks[p->type](p) != 0)
      ok = 0;
    p = p->next;
  }
  if (ok) {
    grp->type = CMMSG_GROUP_OK;
    for (p = grp; p->type != CMMSG_GROUP_END; p = p->next)
      ;
    p->type = CMMSG_GROUP_OK;
    return 1;
  }
  for (p = grp; p->type != CMMSG_GROUP_END; p = p->next)
    p->type = CMMSG_REFUSED;
  p->type = CMMSG_REFUSED;
  return 1;
}
/* 0x4c4450, resolves the ids -2 / -3 / -4 (the last character, building and object a message created).
   The port's: a network game resolves them here too, as single player does; the original's server resolved them by
   the sender's last creation (srv_Conns lastCharId ...) and wrote the id into the message. The senders name them in
   the group of the creation (f3init.c), which every machine runs with no other sender's message in between, so both
   give the same id; only the fight's daggers (cmfight.c) name a character no message of the group created */

int cm_ResolveId(int id) {
  if (id == -2)
    return cm_LastCharId;
  if (id == -3)
    return cm_LastBuildingId;
  if (id == -4)
    id = cm_LastObjectId;
  return id;
}
/* the port's: the seed of a creation's message, drawn by its handler on every machine alike (simrng.h) in the range
   of rand(), where the original's server (and single player) drew it */
static int cm_DrawSeed(void) { return simrng_Random(RAND_MAX + 1); }
/* 0x4c4480, sets the long message (sent as parts with the next message); 0: one is pending or too long */

int cm_SetLongMsg(unsigned short len, void *p) {
  if (cm_SplitLenMsg != 0)
    return 0;
  if (len > 0x3fe)
    return 0;
  cm_SplitMsg.len = len;
  memcpy(cm_SplitMsg.data, p, len);
  cm_SplitLenMsg = len + 2;
  return 1;
}
/* 0x4c44d0, message 8: sends the size of the load buffer that the blocks of message 9 follow (the handler
   of type 8 allocates it, "cm_LoadBuf") */

void cm_SendLoadSize(int size) {
  G17MSG m;

  m.type = CMMSG_LOAD_SIZE;
  m.load.size = size;
  cm_QueueSend(&m);
}
/* 0x4c4500, message 9: sends one 0x80-byte block of the load buffer (the handler of type 9 appends it);
   returns the send slot of 0x4c39c0, -1 when the ring is full (the ls.c caller tests that) */

int cm_SendLoadBlock(void *p) {
  G17MSG m;

  m.type = CMMSG_LOAD_BLOCK;
  memcpy(m.data, p, CM_BLOCK);
  return cm_QueueSend(&m);
}
/* 0x4c4540, message 5: starts a group */

void cm_BeginGroup(const char *s) {
  G17MSG m;

  m.type = CMMSG_GROUP_BEGIN;
  strncpy((char *)m.data, s, 0x80);
  cm_QueueSend(&m);
}
/* 0x4c4580, message 6: ends a group; returns the queue slot of the message (cm_QueueSend; ai_ExchangeWindow waits on it) */

int cm_EndGroup(const char *s) {
  G17MSG m;

  m.type = CMMSG_GROUP_END;
  strncpy((char *)m.data, s, 0x80);
  return cm_QueueSend(&m);
}
/* 0x4c45c0, message 10: creates a building of the kind for the owner character's id, -1 none */

int cm_SendCreateBuilding(unsigned char kind, int owner, short flags) {
  G17MSG m;
  int slot;

  m.type = CMMSG_CREATE_BUILDING;
  if (kind == 0)
    return -1;
  m.build.kind = kind;
  m.build.owner = owner;
  m.build.flags = flags;
  memset(m.build.block, 0, sizeof(m.build.block));
  m.build.hasBlock = 0;
  slot = cm_CallHere(CMMSG_CREATE_BUILDING, cm_ApplyCreateBuilding, &m.build);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4650, message 0xb */

int cm_SendCreateCharacter(unsigned char type, int parent1, int parent2, unsigned short age,
                           int bldId, unsigned char job, unsigned char title,
                           unsigned char a8) {
  G17MSG m;
  int slot;

  m.type = CMMSG_CREATE_CHARACTER;
  m.chr.type = type;
  m.chr.parent1 = parent1;
  m.chr.parent2 = parent2;
  m.chr.age = age;
  m.chr.bldId = bldId;
  m.chr.job = job;
  m.chr.title = title;
  m.chr.a8 = a8;
  slot = cm_CallHere(CMMSG_CREATE_CHARACTER, cm_ApplyCreateCharacter, &m.chr);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c46d0, message 0xc: creates a named character (the player's, init_StartNetworkGame) with its parents, age, job, coat of arms, sex, faith and names */

int cm_SendCreateNamedCharacter(int parent1, int parent2, short age, unsigned char job, int coat,
                     unsigned char sex, unsigned char faith, const char *first,
                     const char *family) {
  G17MSG m;

  m.type = CMMSG_CREATE_NAMED_CHARACTER;
  m.named.parent1 = parent1;
  m.named.parent2 = parent2;
  m.named.age = age;
  m.named.job = job;
  m.named.crestPicture = coat;
  m.named.a8 = sex;
  m.named.faith = faith;
  strncpy(m.named.first, first, sizeof(m.named.first));
  strncpy(m.named.family, family, sizeof(m.named.family));
  return cm_QueueSend(&m);
}
/* 0x4c4770, message 0xd */

void cm_SendTakeOverCharacter(int taker, int taken) {
  G17MSG m;

  /* the port's: the heir a death's family tree picks is that party's answer (cmscene.c cm_ResolveDeath) */
  if (cm_TakeOverAnswered(taken))
    return;
  m.type = CMMSG_TAKE_OVER_CHARACTER;
  m.takeover.taker = taker;
  m.takeover.taken = taken;
  if (cm_CallHere(CMMSG_TAKE_OVER_CHARACTER, cm_ApplyTakeOverCharacter, &m.takeover) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c47b0, message 0xe: deletes the object id (its callers pass the whole AIOBJ.objId; the message carries its low
   16 bits) */

void cm_SendDeleteObject(int objectId) {
  G17MSG m;

  m.type = CMMSG_DELETE_OBJECT;
  m.del.objectId = (unsigned short)objectId;
  if (cm_CallHere(CMMSG_DELETE_OBJECT, cm_ApplyDeleteObject, &m.del) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c47e0, message 0xf: moves d of the goods / money of player c from a to b (-1: none); returns its send slot (cm_GetSlotState) */

int cm_SendMoveGoods(int from, int to, unsigned char town, int amount) {
  G17MSG m;
  int slot;

  m.moveGoods.from = from;
  m.moveGoods.to = to;
  m.type = CMMSG_MOVE_GOODS;
  m.moveGoods.town = town;
  m.moveGoods.amount = amount;
  slot = cm_CallHere(CMMSG_MOVE_GOODS, cm_ApplyMoveGoods, &m.moveGoods);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4830, message 0x10; returns the send slot (cm_QueueSend) */

int cm_SendMoveGoodsUnchecked(int from, int to, unsigned char town, int amount) {
  G17MSG m;
  int slot;

  m.moveGoods.from = from;
  m.moveGoods.to = to;
  m.type = CMMSG_MOVE_GOODS_UNCHECKED;
  m.moveGoods.town = town;
  m.moveGoods.amount = amount;
  slot = cm_CallHere(CMMSG_MOVE_GOODS_UNCHECKED, cm_ApplyMoveGoodsUnchecked, &m.moveGoods);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4880, message 0x11; returns the message's slot handle (gm_SyncMarket waits on it) */

int cm_SendExSellObject(int buyer, int seller, int item, int count, unsigned char town, int price) {
  G17MSG m;
  int slot;

  m.type = CMMSG_SELL_OBJEKT;
  m.sell.buyer = buyer;
  m.sell.seller = seller;
  m.sell.item = item;
  m.sell.town = town;
  m.sell.count = count;
  m.sell.price = price;
  slot = cm_CallHere(CMMSG_SELL_OBJEKT, cm_ApplySellObjekt, &m);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c48e0, message 0x12: produce goods; returns the send slot (cm_QueueSend) */

int cm_SendMakeGoods(int objId, int item, int runs) {
  G17MSG m;
  int slot;

  m.make.objId = objId;
  m.type = CMMSG_MAKE_GOODS;
  m.make.item = item;
  m.make.runs = runs;
  slot = cm_CallHere(CMMSG_MAKE_GOODS, cm_ApplyMakeGoods, &m.make);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4920, message 0x13: the cart route; returns the send slot (cm_QueueSend) */

int cm_SendCartRoute(int to, int from, int objId) {
  G17MSG m;
  int slot;

  m.move.to = to;
  m.type = CMMSG_MOVE_OBJECT;
  m.move.from = from;
  m.move.objId = objId;
  slot = cm_CallHere(CMMSG_MOVE_OBJECT, cm_ApplyMoveObject, &m.move);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4960, message 0x14 */

void cm_SendRemoveGoods(int objId, int item) {
  G17MSG m;
  GMQUERIES q;

  /* no caller reads the slot: applied here without one, the callers' query cursors kept */
  if (cm_InPlace()) {
    cm_TakeLongText(0);
    gm_SaveQueries(&q);
    cm_ApplyRemoveGoods(cm_ResolveId(objId), item);
    gm_RestoreQueries(&q);
    return;
  }
  m.type = CMMSG_REMOVE_GOODS;
  m.removeGoods.objId = objId;
  m.removeGoods.item = item;
  cm_QueueSend(&m);
}
/* 0x4c49a0, message 0x16: the field block (deltas); returns the send slot (cm_QueueSend) */

int cm_SendFieldDeltas(void) {
  G17MSG m;
  int slot;

  m.type = CMMSG_FIELD_DELTAS;
  memcpy(m.data, &cm_stFieldBlock, sizeof(G17FIELDS));
  slot = cm_CallHere(CMMSG_FIELD_DELTAS, cm_ApplyFieldDeltas, &m.fields);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c49e0, message 0x17: the field block (values); returns the cm slot of the send (cm_QueueSend) */

int cm_SendFieldValues(void) {
  G17MSG m;
  G17FIELDS f = cm_stFieldBlock;
  int slot = cm_CallHere(CMMSG_FIELD_VALUES, cm_ApplyFieldValues, &f);

  if (slot != -2)
    return slot;
  m.type = CMMSG_FIELD_VALUES;
  memcpy(m.data, &cm_stFieldBlock, sizeof(G17FIELDS));
  return cm_QueueSend(&m);
}
/* 0x4c4a20, message 0x18: the second field block */

void ai_SendDesireBlock(void) {
  G17MSG m;

  m.type = CMMSG_DESIRE_DELTAS;
  memcpy(m.data, &ai_DesireBlock, sizeof(G17FIELDS));
  if (cm_HereWithoutSlot(CMMSG_DESIRE_DELTAS)) {
    cm_ApplyDesireDeltas(&m.fields);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c4a60, message 0x19 */

int cm_SendSetField(int objId, int offset, int size, int set, int clear) {
  G17MSG m;
  int slot;

  m.setField.objId = objId;
  m.setField.offset = offset;
  m.setField.size = size;
  m.type = CMMSG_SET_FIELD;
  m.setField.set = set;
  m.setField.clear = clear;
  slot = cm_CallHere(CMMSG_SET_FIELD, cm_ApplySetField, &m.setField);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4ac0, sends message 0x1a: adds delta to the float field at the offset field of the character with the netId id */

int cm_SendFloatDelta(int id, int field, float delta) {
  G17MSG m;
  int slot;

  m.floatDelta.id = id;
  m.type = CMMSG_FLOAT_DELTA;
  m.floatDelta.field = field;
  m.floatDelta.delta = delta;
  slot = cm_CallHere(CMMSG_FLOAT_DELTA, cm_ApplyFloatDelta, &m.floatDelta);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4b00, sends message 0x1b: the viewer's opinion of the subject (netIds) changes by delta, by the kind of change
   (cm_ExRelations), with the difficulty values; returns the send slot (cm_QueueSend) */

int cm_SendRelations(int subject, int viewer, int delta, int kind) {
  G17MSG m;
  int slot;

  m.rel.subject = subject;
  m.rel.viewer = viewer;
  m.type = CMMSG_RELATIONS;
  m.rel.delta = delta;
  m.rel.kind = kind;
  m.rel.scale = ai_DifficultyScale;
  m.rel.level = (int)ai_DifficultyValue;
  slot = cm_CallHere(CMMSG_RELATIONS, cm_ApplyRelations, &m.rel);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4b70, message 0x1c: msg (0xf8 bytes, AIMSG) as a long message; zeros at 0x38..0x57 become -1 */

int cm_SendLongMessage(AIMSG *msg) {
  G17MSG m;
  int i, slot;

  m.type = CMMSG_LONG_MESSAGE;
  for (i = 0; i < 8; i++)
    if (msg->ids[i] == 0)
      msg->ids[i] = -1;
  cm_SetLongMsg(0xf8, msg);
  slot = cm_CallHereText(&m, cm_ApplyLongMessage);
  if (slot != -2)
    return slot;
  /* the port's: the slot returned (callers keep it: lc.c, he_b.c ...), where the original fell off its end with
     cm_QueueSend's result in eax */
  return cm_QueueSend(&m);
}
/* 0x4c4bc0, message 0x1c with len extra bytes after msg (0xf8 bytes) */

int cm_SendLongMessageText(AIMSG *msg, unsigned int len, void *extra) {
  G17MSG m;
  char *buf;
  int slot;

  m.type = CMMSG_LONG_MESSAGE;
  if (gm_FindChar(msg->to) == 0)
    return -1;
  buf = mem_Alloc(len + 0xf8, "tmp");
  memcpy(buf, msg, 0xf8);
  memcpy(buf + 0xf8, extra, len);
  cm_SetLongMsg(len + 0xf8, buf);
  mem_Free(buf);
  slot = cm_CallHereText(&m, cm_ApplyLongMessage);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4c60, message 0x1d about p (three AITIMEs, its name from cm_EventNames); p + 0xac as the long message.
   Returns cm_QueueSend's result (the callers' slot; the key is pushed as an int and stored as a byte) */

int cm_SendExSetHE(int kind, HEEVENT *p) {
  G17MSG m;
  HEEVENT *ev;
  int slot;

  ev = p;
  m.type = CMMSG_SET_HE;
  m.setHE.id = ev->id;
  m.setHE.start = ev->start;
  m.setHE.end = ev->end;
  m.setHE.workClock = ev->workClock;
  m.setHE.kind = kind;
  strcpy(m.setHE.name, cm_EventNames[(unsigned char)ev->kind]);
  cm_SetLongMsg(0xa0, ev->tail);
  slot = cm_CallHereText(&m, cm_ApplySetHE);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4d40, message 0x1e with the time t; -1: t is not valid (0x4fe210) */

int cm_SendTime(AITIME *t) {
  G17MSG m;

  if (gm_CompareTime(t, &ai_Clock) == 0)
    return -1;
  m.type = CMMSG_TIME;
  m.time = *t;
  return cm_QueueSend(&m);
}
/* 0x4c4db0, sends message 0x20 (the extended system message, handled by cm_ExSysMessage): sub type id and 0x7c bytes of msg */

int cm_SendExSysMessage(unsigned char id, void *msg) {
  G17MSG m;
  int slot;

  m.type = CMMSG_SYS;
  m.data[0] = id;
  if (msg != 0)
    memcpy(&m.data[1], msg, CMSYS_ARGS * sizeof(int));
  /* a party's postponement is the one system message a region applies in place (aishared.zig sysClass) */
  if (id == CMSYS_PARTY_POSTPONE) {
    slot = cm_CallHere(CMMSG_SYS, cm_ApplyPartyPostpone, &m);
    if (slot != -2)
      return slot;
  }
  return cm_QueueSend(&m);
}
/* 0x4c4e00, message 0x21: has the server kill the character netId (mode 1, or gm_MayRemoveChar's 0 to keep it) */

void cm_SendKillCharacter(int netId, int mode) {
  G17MSG m;

  m.type = CMMSG_KILL_CHARACTER;
  m.kill.netId = netId;
  m.kill.mode = mode;
  if (cm_CallHere(CMMSG_KILL_CHARACTER, cm_ApplyKillCharacter, &m.kill) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c4e40, sends message 0x22, a new crime: the CRIME record p (0x2d bytes) with the id ai_Ids.nextCrimeId, the state 1 and a random seed; the send's result */

int cm_SendCrime(void *crime) {
  G17MSG m;
  int slot;

  m.type = CMMSG_ADD_STRAFTAT;
  memcpy(&m.crime, crime, sizeof(CRIME));
  m.crime.id = ai_Ids.nextCrimeId;
  m.crime.state = 1;
  m.crime.seed = rand();
  slot = cm_CallHere(CMMSG_ADD_STRAFTAT, cm_ApplyAddStraftat, &m.crime);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4e90, sends message 0x23 (crime id a, force b: retire the crime record, cm_ExRetireCrime); the send slot of cm_QueueSend */

int cm_SendRetireCrime(int id, int force) {
  G17MSG m;
  int slot;

  m.type = CMMSG_RETIRE_CRIME;
  m.retireCrime.id = id;
  m.retireCrime.force = force;
  slot = cm_CallHere(CMMSG_RETIRE_CRIME, cm_ApplyRetireCrime, &m.retireCrime);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4ed0, message 0x24: the proof pair (the crime id, the character's netId) into ai_Evidence */

void cm_SendProofExecuted(int id, int netId) {
  G17MSG m;

  m.type = CMMSG_PROOF_EXECUTED;
  m.proof.netId = netId;
  m.proof.id = id;
  if (cm_HereWithoutSlot(CMMSG_PROOF_EXECUTED)) {
    cm_ApplyProofExecuted(&m.proof);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c4f10, message 0x25: drops the proof pair (the crime id, the character's netId) from ai_Evidence */

void cm_SendDropEvidence(int id, int netId, int value) {
  G17MSG m;

  m.dropEvidence.netId = netId;
  m.type = CMMSG_DROP_EVIDENCE;
  m.dropEvidence.id = id;
  m.dropEvidence.value = value;
  if (cm_HereWithoutSlot(CMMSG_DROP_EVIDENCE)) {
    cm_ApplyDropEvidence(&m.dropEvidence);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c4fa0, message 0x27: p (a CMPARTY) as the long message */

int cm_SendNewParty(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_NEW_PARTY;
  cm_SetLongMsg(sizeof(CMPARTY), p);
  slot = cm_CallHereText(&m, cm_ApplyNewParty);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c4fd0, message 0x2a: removes the member netId from the scene party partyId (cm_RemovePartyMember) */

int cm_SendLeaveParty(int partyId, int member) {
  G17MSG m;
  int slot;

  m.type = CMMSG_LEAVE_PARTY;
  m.leaveParty.partyId = partyId;
  m.leaveParty.member = member;
  slot = cm_CallHere(CMMSG_LEAVE_PARTY, cm_ApplyLeaveParty, &m.leaveParty);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5010, message 0x2b: asks to remove the entry `entry` from the holder's object list (objId -1: the
   holder's own list) - cm_ExRemoveOwned; returns its send slot */

int cm_SendMoveObject(int holder, int objId, int entry) {
  G17MSG m;
  int slot;

  m.type = CMMSG_REMOVE_OWNED;
  m.remove.holder = holder;
  m.remove.objId = objId;
  m.remove.entry = entry;
  slot = cm_CallHere(CMMSG_REMOVE_OWNED, cm_ApplyRemoveOwned, &m.remove);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5050, message 0x2c: sets the plant of the type at the cell (x, z) of the building's vegetation map (fall: its fall model,
   under the id fallId; a later message without fall and that id puts it back); returns the send slot */

int cm_SetPlant(int bldId, unsigned char x, unsigned char z, int type,
                unsigned char fall, int fallId) {
  G17MSG m;
  int slot;

  m.type = CMMSG_SET_PLANT;
  m.plant.bldId = bldId;
  m.plant.x = x;
  m.plant.z = z;
  m.plant.type = type;
  m.plant.fall = fall;
  m.plant.fallId = fallId;
  slot = cm_CallHere(CMMSG_SET_PLANT, cm_ApplySetPlant, &m.plant);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c50b0, message 0x2d: creates an object of kind 0x1b5 in the building owner, its +0x1c set to value;
   returns the send slot */

int cm_SendCreateSermon(int owner, G17B7 value) {
  G17MSG m;
  int slot;

  m.type = CMMSG_CREATE_SERMON;
  m.obj.value = value;
  m.obj.owner = owner;
  slot = cm_CallHere(CMMSG_CREATE_SERMON, cm_ApplyCreateSermon, &m.obj);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5100, message 0x2e: the character netId ("sp_<netId>") walks to the cell (x, z) in scene (0: the
   current one) - handler 0x4c97c0. The port's: the message names the scene by its key (init_SceneKey), as the
   slot of a building's scene is this machine's own */

void cm_SendChrWalkTo(int netId, int x, int z, int scene) {
  G17MSG m;

  m.type = CMMSG_CHR_WALK_TO;
  m.walk.netId = netId;
  m.walk.x = x;
  m.walk.z = z;
  m.walk.scene = init_SceneKey(scene);
  if (cm_CallHere(CMMSG_CHR_WALK_TO, cm_ApplyChrWalkTo, &m.walk) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5150, message 0x2f: the character netId walks to the object `name` of the building bldId (objId: the
   object instance, -1: none) and sits down - handler 0x4c9830 */

void cm_RequestChrMove(int netId, int bldId, int objId, const char *name) {
  G17MSG m;

  m.type = CMMSG_CHR_WALK_TO_DUMMY;
  m.place.netId = netId;
  m.place.bldId = bldId;
  m.place.objId = objId;
  strcpy(m.place.name, name);
  if (cm_CallHere(CMMSG_CHR_WALK_TO_DUMMY, cm_ApplyChrWalkToDummy, &m.place) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c51b0, message 0x30: sends the character netId to the building bldId / room objId of the universe (the
   dummy name is the scene object it walks to, < 0x20 characters) - handler 0x4c99b0 */

void cm_RequestChrMoveToUniverse(int netId, int bldId, int objId,
                                 const char *name) {
  G17MSG m;

  m.type = CMMSG_CHR_MOVE_TO_UNIVERSE;
  m.place.netId = netId;
  m.place.bldId = bldId;
  m.place.objId = objId;
  if (strlen(name) < 0x20)
    strcpy(m.place.name, name);
  else
    err_Message("cm_RequestChrMoveToUniverse(): dummyname is too long...");
  if (cm_CallHere(CMMSG_CHR_MOVE_TO_UNIVERSE, cm_ApplyChrMoveToUniverse, &m.place) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5230, sends message 0x31: its handler (0x4c9c10) stops the actions of the person "sp_<charId>" */

void cm_SendChrStop(int charId) {
  G17MSG m;

  m.type = CMMSG_CHR_STOP;
  m.stop.charId = charId;
  if (cm_CallHere(CMMSG_CHR_STOP, cm_ApplyChrStop, &m.stop) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5260, message 0x33: the cart (object id) stopped (state 0) or on the road (state 1) - handler 0x4c9d00 */

void cm_SendCartState(int cartId, int state) {
  G17MSG m;

  m.type = CMMSG_CART_STATE;
  m.cart.cartId = cartId;
  m.cart.state = state;
  if (cm_CallHere(CMMSG_CART_STATE, cm_ApplyCartState, &m.cart) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c52a0, sends message 0x34: its handler (0x4c9d80) places character charId on the stage at building bldId (object objId,
   gm_PlaceOnStage); returns the queue handle (cm_QueueSend) */

int cm_SendPlaceOnStage(int charId, int bldId, int objId) {
  G17MSG m;
  int slot;

  m.type = CMMSG_PLACE_ON_STAGE;
  m.stage.charId = charId;
  m.stage.bldId = bldId;
  m.stage.objId = objId;
  slot = cm_CallHere(CMMSG_PLACE_ON_STAGE, cm_ApplyPlaceOnStage, &m.stage);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* a walk to a building without a room given goes to its main room (a country site's outside room), else to none */
static void cm_GotoRoom(G17GOTOMSG *go) {
  AIBLD *b;
  AIOBJ *o = 0;

  if (go->noObject != 0 || go->objId != -1)
    return;
  b = gm_FindBuildingById(go->bldId);
  if (b != 0) {
    if (gm_IsCountrySite(b) != 0)
      o = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
    else
      o = gm_GetGebaeudeHauptraum(b);
  }
  if (o != 0)
    go->objId = o->objId;
  else
    go->noObject = 1;
}

/* 0x4c52e0, message 0x35 about character id and building bld; c -1 and not f: the building's object (or -1, flag 1) */

int cm_SendChrGotoBuilding(int charId, int bld, int objId, const char *s, int noObject,
                           const char *reason) {
  G17MSG m;
  int slot;
  AICHAR *ch;

  m.type = CMMSG_CHR_GOTO_BUILDING;
  m.go.charId = charId;
  m.go.bldId = bld;
  m.go.objId = objId;
  m.go.noObject = (unsigned char)noObject;
  if (reason != 0)
    strncpy(m.go.reason, reason, 0x1f);
  else
    m.go.reason[0] = 0;
  if (s != 0)
    strcpy(m.go.text, s);
  else
    m.go.text[0] = 0;
  ch = gm_FindChar(charId);
  if (ch != 0 && ch->lifeState == 0)
    return -1;
  cm_GotoRoom(&m.go);
  slot = cm_CallHere(CMMSG_CHR_GOTO_BUILDING, cm_ApplyChrGotoBuilding, &m.go);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5410, message 0x37: the character charId plays the animation name count times - handler 0x4caa20 */

void cm_SendChrAnim(int charId, const char *name, int count) {
  G17MSG m;

  m.type = CMMSG_CHR_ANIM;
  m.anim.charId = charId;
  m.anim.count = count;
  strncpy(m.anim.name, name, 0x2f);
  if (cm_CallHere(CMMSG_CHR_ANIM, cm_ApplyChrAnim, &m.anim) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5460, sends message 0x36: its handler (0x4ca8a0) lets the person "sp_<charId>" use the gates of building bldId
   (room object objId) */

void cm_SendChrUseGates(int charId, int bldId, int objId) {
  G17MSG m;

  m.type = CMMSG_CHR_USE_GATES;
  m.gate.charId = charId;
  m.gate.bldId = bldId;
  m.gate.objId = objId;
  if (cm_CallHere(CMMSG_CHR_USE_GATES, cm_ApplyChrUseGates, &m.gate) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c54a0, message 0x38: the building bldId gets the owner ownerId with the master masterId - handler 0x4caaa0 */

int cm_SendOwnership(int bldId, int masterId, int ownerId) {
  G17MSG m;
  int slot;

  m.type = CMMSG_OWNERSHIP;
  m.owner.bldId = bldId;
  m.owner.masterId = masterId;
  m.owner.ownerId = ownerId;
  slot = cm_CallHere(CMMSG_OWNERSHIP, cm_ApplyOwnership, &m.owner);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c54e0, sends the message 0x3a with a building id (he_RunUpgrade, when the building event 0x1e ends; reasoned:
   the upgrade is done) */

void cm_SendUpgradeDone(int bldId) {
  G17MSG m;

  m.type = CMMSG_GEB_UPGRADE;
  m.upgrade.bldId = bldId;
  if (cm_CallHere(CMMSG_GEB_UPGRADE, cm_ApplyGebUpgrade, &m.upgrade) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5510, message 0x3b: the building bldId is destroyed - handler 0x4cb100 */

void cm_SendBuildingDestroyed(int bldId) {
  G17MSG m;

  m.type = CMMSG_BUILDING_DESTROYED;
  m.destroy.bldId = bldId;
  if (cm_CallHere(CMMSG_BUILDING_DESTROYED, cm_ApplyBuildingDestroyed, &m.destroy) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5540, message 0x39 (b first) */

void cm_SendBoss(int charId, int bldId) {
  G17MSG m;

  m.type = CMMSG_SET_HOME;
  m.home.charId = charId;
  m.home.bldId = bldId;
  if (cm_CallHere(CMMSG_SET_HOME, cm_ApplySetHome, &m.home) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5580, message 0x3c */

int cm_SendHandOverCrimes(int owner, int culprit, int state, int hand) {
  G17MSG m;
  int slot;

  m.type = CMMSG_HAND_OVER_CRIMES;
  m.handOver.owner = owner;
  m.handOver.culprit = culprit;
  m.handOver.state = state;
  m.handOver.hand = hand;
  slot = cm_CallHere(CMMSG_HAND_OVER_CRIMES, cm_ApplyHandOverCrimes, &m.handOver);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c55d0, message 0x3d: hires a character of kind b for the building p (the applicant for title c / job d,
   else a new one) with a home. The port's: the handler chooses the applicant and the home (cm_ExHire); the
   original chose them here (gm_FindApplicant, gm_FindHome) and sent their ids */

int cm_SendHire(AIBLD *bld, unsigned char kind, int title, int job) {
  G17MSG m;
  int slot;

  m.type = CMMSG_HIRE;
  if (bld == 0)
    return -1;
  m.hire.bldId = bld->id;
  m.hire.charId = -1;
  m.hire.homeId = -1;
  m.hire.kind = kind;
  m.hire.title = (unsigned char)title;
  m.hire.job = (unsigned char)job;
  slot = cm_CallHere(CMMSG_HIRE, cm_ApplyHire, &m.hire);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5690, message 0x3e: the character a and a text, the model name it takes (reasoned guess: its one caller,
   gm_DailyCharacters, sends "stallbursche_MANN" / "magd_FRAU" by the sex when a character comes of age) */

void cm_SendCharModel(int charId, const char *s) {
  G17MSG m;

  m.model.charId = charId;
  m.type = CMMSG_CHAR_MODEL;
  strcpy(m.model.name, s);
  if (cm_CallHere(CMMSG_CHAR_MODEL, cm_ApplyCharModel, &m.model) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c56d0, message 0x3f: k and the goods record p */

void cm_SendGoodsRecord(void *p, unsigned char k) {
  G17MSG m;

  m.type = CMMSG_GOODS_RECORD;
  m.data[0] = k;
  memcpy(&m.data[1], p, sizeof(GMSTOCK));
  cm_QueueSend(&m);
}
/* 0x4c5710, message 0x40: the differences of the goods record p to the player k's own record of the same item
   (gm_FindGoods), the deltas its handler 0x4cb730 adds */

void cm_SendGoodsDelta(GMSTOCK *p, unsigned char town) {
  G17MSG m;
  GMSTOCK t;
  GMSTOCK *o;

  o = gm_FindGoods(town, p->item);
  m.type = CMMSG_GOODS_DELTA;
  t = *p;
  t.demand -= o->demand;
  t.currentDemand -= o->currentDemand;
  t.demandCarry -= o->demandCarry;
  t.price -= o->price;
  m.goods.town = town;
  m.goods.item = p->item;
  m.goods.demand = t.demand;
  m.goods.currentDemand = t.currentDemand;
  m.goods.demandCarry = t.demandCarry;
  m.goods.price = t.price;
  if (cm_HereWithoutSlot(CMMSG_GOODS_DELTA)) {
    cm_ApplyGoodsDelta(&m.goods);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c5800, message 0x41 (0x3a bytes of p) */

void cm_SendLoadStatistics(void *p) {
  G17MSG m;

  m.type = CMMSG_LOAD_STATISTICS;
  memcpy(m.data, p, 0x3a);
  if (cm_CallHere(CMMSG_LOAD_STATISTICS, cm_ApplyLoadStatistics, m.data) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5840, message 0x42 */

void cm_SendUpdateSmoke(int bldId) {
  G17MSG m;
  GMQUERIES q;

  m.type = CMMSG_UPDATE_SMOKE;
  m.smoke.bldId = bldId;
  /* the smoke is each machine's view (AIBLDVIEW, a script on the presentation generator), and its callers test the
     view's smoke, so the count of these sends differs by machine: shown here without a slot or the region's steps */
  if (cm_InPlace()) {
    cm_TakeLongText(0);
    gm_SaveQueries(&q);
    cm_ApplyUpdateSmoke(&m.smoke);
    gm_RestoreQueries(&q);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c5870, queues the message 0x43 with a character's netId (sent after its skills were raised: he_RunTraining,
   the trial step picks of lc; reasoned, the receiver not read) */

void cm_SendSkillsChanged(int charId) {
  G17MSG m;

  m.type = CMMSG_SKILLS_CHANGED;
  m.skills.charId = charId;
  if (cm_CallHere(CMMSG_SKILLS_CHANGED, cm_ApplySkillsChanged, &m.skills) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c58a0, message 0x44: sends the office application (the int id, the two office bytes and the kind of p, G17B7) and returns the
   send slot of 0x4c39c0 */

int cm_SendApplication(AMTAPP *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_APPLICATION;
  m.app = *p;
  slot = cm_CallHere(CMMSG_APPLICATION, cm_ApplyApplication, &m.app);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c58e0, message 0x45: sends the 15-byte office record p (amt_SendOfficeMessage's AMTMSG; the int id, the two character ids, the
   kind and the code) and returns the send slot of 0x4c39c0 */

int cm_SendOfficeRecord(AMTMSG *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_OFFICE_MESSAGE;
  m.office = *p;
  slot = cm_CallHere(CMMSG_OFFICE_MESSAGE, cm_ApplyOfficeMessage, &m.office);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5930, sends message 0x46, an AI decision record's new value (the 9 bytes of p, a GVDECMSG of gv_SetTableRecord); the send's result */

int cm_SendDecisionValue(GVDECMSG *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_DECISION_VALUE;
  m.decision = *p;
  slot = cm_CallHere(CMMSG_DECISION_VALUE, cm_ApplyDecisionValue, &m.decision);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5970, sends message 0x47 (character a, b, c); the event handlers send (a, 0, 0) before they walk a character away (reasoned: clears what it is doing) */

void cm_SendCharClear(int charId, struct AIOBJ *room, int spare) {
  G17MSG m;

  m.clear.charId = charId;
  m.type = CMMSG_CHANGE_PLAYER_HE;
  m.clear.room = room;
  m.clear.spare = spare;
  if (cm_CallHereText(&m, cm_ApplyChangePlayerHe) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c59b0, sends message 0x48: its handler (0x4cb9b0) gives the character id the job (gm_SetJob) */

void cm_SendSetJob(int charId, int job) {
  G17MSG m;

  m.type = CMMSG_SET_JOB;
  m.setJob.charId = charId;
  m.setJob.job = (unsigned char)job;
  if (cm_CallHere(CMMSG_SET_JOB, cm_ApplySetJob, &m.setJob) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c59f0, message 0x49 with a text: spawns a character; returns the send slot (cm_QueueSend) */

int cm_SendSpawnCharacter(unsigned char kind, int bldId, int objId, unsigned char job,
                          unsigned char title, int item, const char *s) {
  G17MSG m;
  int slot;

  m.spawn.kind = kind;
  m.spawn.bldId = bldId;
  m.spawn.objId = objId;
  m.spawn.job = job;
  m.type = CMMSG_SPAWN_CHARACTER;
  m.spawn.title = title;
  m.spawn.item = item;
  strcpy(m.spawn.text, s);
  slot = cm_CallHere(CMMSG_SPAWN_CHARACTER, cm_ApplySpawnCharacter, &m.spawn);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5a70, message 0x4a */

void cm_SendFreeObject(int objId) {
  G17MSG m;

  m.type = CMMSG_FREE_OBJECT;
  m.freeObject.objId = objId;
  if (cm_CallHere(CMMSG_FREE_OBJECT, cm_ApplyFreeObject, &m.freeObject) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5aa0, message 0x4b (0x80 bytes of p) */

void cm_SendChat(void *p) {
  G17MSG m;

  m.type = CMMSG_CHAT;
  memcpy(m.data, p, 0x80);
  cm_QueueSend(&m);
}
/* 0x4c5ae0, "cm_RequestCreateGeb": message 0x4c, a building of kind for the character owner at pos with the
   rotation rot; -1 for kind 0 */

int cm_RequestCreateGeb(int owner, int kind, D3VECTOR4 *pos, int *rot) {
  G17MSG m;
  int slot;
  char buf[0x100];
  int i;

  m.type = CMMSG_CREATE_GEB;
  if (kind == 0)
    return -1;
  m.geb.owner = owner;
  m.geb.kind = (unsigned char)kind;
  m.geb.pos = *pos;
  for (i = 0; i < 3; i++)
    ((int *)&m.geb.rot)[i] = rot[i];
  sprintf(buf, "cm_RequestCreateGeb(): pos %f   %f   %f", pos->x, pos->y,
          pos->z);
  slot = cm_CallHere(CMMSG_CREATE_GEB, cm_ApplyCreateGeb, &m.geb);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5b90, sends message 0x4d (character a); the event handlers send it before they walk a character away (reasoned: halts it) */

void cm_SendCharHalt(int charId) {
  G17MSG m;

  m.type = CMMSG_CHAR_HALT;
  m.halt.charId = charId;
  if (cm_CallHere(CMMSG_CHAR_HALT, cm_ApplyCharHalt, &m.halt) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5bc0, message 0x4e with two texts */

int cm_SendObjCell(const char *s, int x, int z, const char *s2) {
  G17MSG m;

  m.type = CMMSG_OBJ_CELL;
  strcpy(m.objCell.name, s);
  m.objCell.x = x;
  m.objCell.z = z;
  if (s2 != 0)
    strcpy(m.objCell.name2, s2);
  else
    m.objCell.name2[0] = 0;
  return cm_FightLocal ? cm_FightQueue(&m) : cm_QueueSend(&m);
}
/* 0x4c5c40, message 0x50 (0x2c bytes of p, the id cm_RunningParty->id). p is the entry's address passed as an integer:
   the callers' entry locals count as escaped in the original (cm_FightFrame copies into its entry before the pointer
   loads behind it; cm_RunCutOrders orders three stores to m the same way), which a pointer parameter of this body
   does not give (VC6 knows a function defined above does not let p escape) */

int cm_SendFightOrder(int playerId, CMFIGHTORDER *entry) {
  G17MSG m;

  m.type = CMMSG_FIGHT_ORDER;
  m.cutEntry.memberId = playerId;
  m.cutEntry.fightId = cm_Fight->sim.partyId; /* the port's: the shared fight's, which a machine need not show */
  memcpy(&m.cutEntry.entry, entry, sizeof(m.cutEntry.entry));
  return cm_FightLocal ? cm_FightQueue(&m) : cm_QueueSend(&m);
}
/* 0x4c5ca0, message 0x51, as 0x4c5c40 */

int cm_SendFightOrderUpdate(int playerId, CMFIGHTORDER *entry) {
  G17MSG m;

  m.type = CMMSG_FIGHT_ORDER_UPDATE;
  m.cutEntry.memberId = playerId;
  m.cutEntry.fightId = cm_Fight->sim.partyId; /* the port's: the shared fight's, which a machine need not show */
  memcpy(&m.cutEntry.entry, entry, sizeof(m.cutEntry.entry));
  return cm_FightLocal ? cm_FightQueue(&m) : cm_QueueSend(&m);
}
/* 0x4c5d40, message 0x53 (0x14 bytes of p) */

void cm_SendScriptMessage(void *p) {
  G17MSG m;

  m.type = CMMSG_DARK_CORNER;
  memcpy(m.data, p, 0x14);
  if (cm_CallHere(CMMSG_DARK_CORNER, cm_ApplyDarkCorner, &m.script) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5d80, sends message 0x54, the table request p (a G17TABLEMSG); returns the slot cm_QueueSend gives it
   (ai_StammtischJoinWindow waits on it with cm_GetSlotState) */

int cm_SendTableRequest(G17TABLEMSG *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_TABLE_REQUEST;
  m.table = *p;
  slot = cm_CallHere(CMMSG_TABLE_REQUEST, cm_ApplyTableRequest, &m.table);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5dc0, message 0x55: the command cmd of the fighter slot f of the current fight, with the position and rotation
   of the fighter c's body and its health; for an attack (2) also the target's current health */

int cm_SendFightCommand(AICHAR *c, int cmd, CMFIGHTORDER *f) {
  G17MSG m;
  D3OBJECT *b;
  AICHAR *t;

  m.fight.fight = cm_Fight->sim.partyId;
  m.type = CMMSG_FIGHT_COMMAND;
  m.fight.cmd = (unsigned char)cmd;
  m.fight.slot = *f;
  if (c != 0 && AI_SCENE(c) != 0) {
    b = CH_OBJ(AI_SCENE(c));
    m.fight.pos.x = b->pos.x;
    m.fight.pos.y = b->pos.y;
    m.fight.pos.z = b->pos.z;
    m.fight.rot.x = b->rotation.x;
    m.fight.rot.y = b->rotation.y;
    m.fight.rot.z = b->rotation.z;
    m.fight.health = c->healthOffset;
    if (cmd == 2) {
      t = cm_FindFighter(m.fight.slot.stateArg);
      if (t != 0)
        m.fight.slot.targetHealth = t->healthOffset;
    }
  }
  return cm_FightLocal ? cm_FightQueue(&m) : cm_QueueSend(&m);
}
/* 0x4c5ec0, sends message 0x57: its handler (0x4cc920) deletes the scene character (+0x184) of character a */

void cm_SendChrDelete(int charId) {
  G17MSG m;

  m.type = CMMSG_CHR_DELETE;
  m.chrDelete.charId = charId;
  if (cm_CallHere(CMMSG_CHR_DELETE, cm_ApplyChrDelete, &m.chrDelete) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5ef0, sends message 0x58, the cancel of party a: its handler (0x4cc980) ends the group cm_PartyById finds */

void cm_SendCancelParty(int partyId) {
  G17MSG m;

  m.type = CMMSG_CANCEL_PARTY;
  m.cancelParty.partyId = partyId;
  if (cm_CallHere(CMMSG_CANCEL_PARTY, cm_ApplyCancelParty, &m.cancelParty) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5f20, message 0x59 (0x48 bytes of p) */

int cm_SendCutsceneReady(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_CUTSCENE_READY;
  memcpy(m.data, p, 0x48);
  slot = cm_CallHere(CMMSG_CUTSCENE_READY, cm_ApplyCutsceneReady, &m);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c5f60, sends message 0x5a: the action point delta b of character a (its handler 0x4ccaa0 adds it to +0x194,
   clamped 0..0x32) */

void cm_SendApDelta(int charId, int delta) {
  G17MSG m;

  m.type = CMMSG_AP_DELTA;
  m.apDelta.charId = charId;
  m.apDelta.delta = delta;
  if (cm_HereWithoutSlot(CMMSG_AP_DELTA)) {
    cm_ApplyApDelta(&m.apDelta);
    return;
  }
  cm_QueueSend(&m);
}
/* the port's: adds v to b's round takings on every machine. An event that books its takings runs on one machine
   (the one of the owner, of the attacking player), so its own += left the other machines' roundIncome behind */

void cm_SendRoundIncome(AIBLD *b, int v) {
  cm_BeginFieldBlock(b, b->id);
  cm_AddFieldValues(4, 1, (unsigned short)AI_FIELD(AIBLD, roundIncome), &v); /* with 0x16: added */
  cm_SendFieldDeltas();
}
/* the port's: adds v to the bank b's round interest on every machine. Only the copy of a loan event on the machine
   that made the loan charges it (he_RunKredit, HEEVENT.opts 2), so its own += left the other machines behind */

void cm_SendRoundInterest(AIBLD *b, int v) {
  cm_BeginFieldBlock(b, b->id);
  cm_AddFieldValues(4, 1, (unsigned short)AI_FIELD(AIBLD, roundInterest), &v); /* with 0x16: added */
  cm_SendFieldDeltas();
}
/* 0x4c5fa0, sends message 0x5b: the heldRounds delta b of character a, with amt_ClearOfficesIfAll's all flag c
   (its handler 0x4ccb10 adds b to heldRounds, clamped 0..0xff) */

void cm_SendHeldRounds(int charId, int delta, int all) {
  G17MSG m;

  m.heldRounds.charId = charId;
  m.type = CMMSG_HELD_ROUNDS;
  m.heldRounds.delta = delta;
  m.heldRounds.all = all;
  if (cm_CallHere(CMMSG_HELD_ROUNDS, cm_ApplyHeldRounds, &m.heldRounds) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c5fe0, sends message 0x5c, the office-swap request p (an AMTTRADE, built by amt_SendOfficeSwap); returns the
   slot cm_QueueSend gives it (lc.c's counter-espionage wrapper 0x5cb1e0 waits on it) */

int cm_SendTradeMessage(AMTTRADE *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_OFFICE_SWAP;
  m.trade = *p;
  slot = cm_CallHere(CMMSG_OFFICE_SWAP, cm_ApplyOfficeSwap, &m.trade);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c6020, sends message 0x5d: the delta c of the skill index b of character a (its handler 0x4ccc20 applies it) */

void cm_SendAddSkill(int charId, int skill, int delta) {
  G17MSG m;

  m.skill.charId = charId;
  m.type = CMMSG_ADD_SKILL;
  m.skill.skill = skill;
  m.skill.delta = delta;
  if (cm_HereWithoutSlot(CMMSG_ADD_SKILL)) {
    cm_ApplyAddSkill(&m.skill);
    return;
  }
  cm_QueueSend(&m);
}
/* 0x4c6060, sends message 0x5e: the spy report p of building o (its handler 0x4ccce0 sets the job record 0xca of
   the building from it; o's id goes at data +4) */

void cm_SendSpyReport(AIBLD *o, HESPYREPORT *p) {
  G17MSG m;

  m.spy.bldId = o->id;
  m.type = CMMSG_SPY_REPORT;
  m.spy.rep = *p;
  if (cm_CallHere(CMMSG_SPY_REPORT, cm_ApplySpyReport, &m.spy) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c60b0, message 0x60 (0x1f bytes of p) */

int cm_SendGraveOrder(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_GRAVE_ORDER;
  memcpy(m.data, p, 0x1f);
  slot = cm_CallHere(CMMSG_GRAVE_ORDER, cm_ApplyGraveOrder, &m.graveOrder);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c60f0, message 0x61 (0x19 bytes of p), the slot handle cm_QueueSend returns */

int cm_SendGraveMove(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_GRAVE_MOVE;
  memcpy(m.data, p, 0x19);
  slot = cm_CallHere(CMMSG_GRAVE_MOVE, cm_ApplyGraveMove, &m.graveMove);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c6130, message 0x62 (0x19 bytes of p) */

int cm_SendRaiseDead(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_RAISE_DEAD;
  memcpy(m.data, p, 0x19);
  slot = cm_CallHere(CMMSG_RAISE_DEAD, cm_ApplyRaiseDead, &m.raiseDead);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c6170, message 99 (0x24 bytes of p) */

int cm_SendCreateAlchemist(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_CREATE_ALCHEMIST;
  memcpy(m.data, p, 0x24);
  slot = cm_CallHere(CMMSG_CREATE_ALCHEMIST, cm_ApplyCreateAlchemist, &m.ahmCreate);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c61b0, message 100 (0x18 bytes of p) */

int cm_SendCommand(void *p) {
  G17MSG m;
  int slot;

  m.type = CMMSG_ALCHEMIST_ORDER;
  memcpy(m.data, p, 0x18);
  slot = cm_CallHere(CMMSG_ALCHEMIST_ORDER, cm_ApplyAlchemistOrder, &m.ahmOrder);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c61f0, sends message 0x65: the master of party p becomes the character q (its netId; its handler 0x4cd130
   sets the party record's host); returns the message's send slot (cm_QueueSend) */

int cm_SendMasterChange(CMPARTY *p, AICHAR *q) {
  G17MSG m;
  int slot;

  m.type = CMMSG_MASTER_CHANGE;
  m.master.partyId = p->id;
  m.master.masterId = q->netId;
  slot = cm_CallHere(CMMSG_MASTER_CHANGE, cm_ApplyMasterChange, &m.master);
  if (slot != -2)
    return slot;
  return cm_QueueSend(&m);
}
/* 0x4c6230, message 0x66 'nCTa' (reserve an effect, the id at p[1]); returns what cm_QueueSend returns */

int cm_SendEffectLoad(int *p) {
  G17MSG m;

  m.type = CMMSG_EFFECT;
  m.effect.tag = p[0];
  m.effect.effectId = p[1];
  return cm_QueueSend(&m);
}
/* 0x4c6260, sends message 0x67, the 0x80 bytes of p: cannon balls fired at a building (GVSHOTMSG, gv.c gv_SendShots; the receiver
   starts them in the effect slot, gv.c 0x4eee00); returns what cm_QueueSend returns */

int cm_SendShots(void *p) {
  G17MSG m;

  m.type = CMMSG_SHOTS;
  memcpy(m.data, p, 0x80);
  return cm_QueueSend(&m);
}
/* 0x4c62a0, message 0x68: the route points pts (RTPOINT, next at +0x3c) of the cart o as the long message */

void cm_SendSetRoute(AIOBJ *o, RTPOINT *pts) {
  G17MSG m;
  RTPOINT buf[8];
  RTPOINT *next;
  int i, n;

  n = rt_PointCount(pts);
  m.type = CMMSG_SET_ROUTE;
  m.route.objId = o->objId;
  m.route.count = n;
  for (i = 0; i < n; i++) {
    next = pts->next;
    buf[i] = *pts;
    pts = next;
  }
  cm_SetLongMsg(m.route.count << 6, (char *)buf);
  cm_QueueSend(&m);
}
/* 0x4c6320, message 0x69: the cart o's id (its handler 0x4cd2f0 frees its route) */

void cm_SendClearRoute(AIOBJ *o) {
  G17MSG m;

  m.type = CMMSG_CLEAR_ROUTE;
  m.route.objId = o->objId;
  if (cm_CallHere(CMMSG_CLEAR_ROUTE, cm_ApplyClearRoute, &m.route) != -2)
    return;
  cm_QueueSend(&m);
}
/* 0x4c6350, check of message 0xf: 1 when the holder of its to id has less money (the currency of player
   m->moveGoods.town) than the amount it moves */

int cm_CheckMoveGoods(G17MSG *m) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ **list;

  if (m->moveGoods.to != -1) {
    m->moveGoods.to = cm_ResolveId(m->moveGoods.to);
    if (gm_FindById(&b, &o, &c, m->moveGoods.to) == 0)
      return 1;
    if (b != 0)
      list = &AI_BLD_OBJECTS(b);
    else if (o != 0)
      list = &AI_OBJ_LINKS(o)->list;
    else
      list = &AI_CHAR_OBJECTS(c);
    if (gm_SumSlotAmounts(*list, m->moveGoods.town) - m->moveGoods.amount < 0)
      return 1;
  }
  return 0;
}
/* 0x4c63e0, check of message 0x11 (trade): 1 if the seller lacks the goods or the money, the buyer lacks room or
   cannot pay */

int cm_CheckSellObject(G17MSG *m) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  AIOBJ *p;
  AICHAR *r;
  AIOBJ **list;
  AIBLD
  *bb; /* the buyer's building: its own slot in the original, not b again */

  if (m->sell.seller != -1) {
    m->sell.seller = cm_ResolveId(m->sell.seller);
    if (gm_FindById(&b, &o, &c, m->sell.seller) == 0)
      return 1;
    if (b != 0)
      list = &AI_BLD_OBJECTS(b);
    else if (o != 0)
      list = &AI_OBJ_LINKS(o)->list;
    else
      list = &AI_CHAR_OBJECTS(c);
    p = gm_Query(*list, 1, 0, m->sell.item);
    if (p == 0)
      return 1;
    if (p->count < m->sell.count)
      return 1;
  }
  if (m->sell.buyer != -1) {
    m->sell.buyer = cm_ResolveId(m->sell.buyer);
    if (gm_FindById(&bb, &o, &c, m->sell.buyer) == 0)
      return 1;
    if (bb != 0) {
      if (bb->owner != 0xffff)
        r = &ai_Chars[bb->owner];
      else
        r = 0;
    } else if (o != 0) {
      if (o->proto == ob_LAGERFLAECHE || o->proto == ob_LAGERFLAECHE_ALLGEMEIN ||
          o->proto == ob_LAGERFLAECHE_TRANSPORT) {
        if (gm_FreeCapacity(o, m->sell.item, m->sell.count) < m->sell.count)
          return 1;
      }
      r = gm_ObjectBuildingOwner(o);
    } else {
      if (gm_TakeableCount(c, m->sell.item, m->sell.count) < m->sell.count)
        return 1;
      r = c;
    }
    if (m->sell.price != 0 && r != 0) {
      if (gm_SumSlotAmounts(AI_CHAR_OBJECTS(r), m->sell.town) <
          m->sell.count * m->sell.price)
        return 1;
    }
  }
  return 0;
}
/* 0x4c65b0, check of message 0x16 (field deltas): 1 when a field of the object is its id or its partner (+0x5c) and
   that partner's own partner is another character */

int cm_CheckFieldDeltas(G17MSG *m) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  char *base, *a;
  union {
    unsigned char *b;
    unsigned short *w;
    short *s;
    int *i;
  } p;
  AICHAR *r;
  unsigned int i, j, n;
  int size, id;

  m->fields.id = cm_ResolveId(m->fields.id);
  if (gm_FindById(&b, &o, &c, m->fields.id) == 0)
    return 1;
  if (b != 0)
    base = (char *)b;
  else if (o != 0)
    base = (char *)o;
  else
    base = (char *)c;
  p.b = m->fields.buf;
  for (i = 0; i < m->fields.n; i++) {
    size = (signed char)*p.b++;
    n = (signed char)*p.b++;
    a = base + *p.w++;
    if (c != 0) {
      if (a == (char *)&c->netId)
        return 1;
      if (a == (char *)&c->relatives[0]) {
        id = *p.i + c->relatives[0];
        r = gm_FindChar(id);
        if (r == 0)
          return 1;
        if (r->relatives[0] != -1 && r->relatives[0] != (int)c->netId)
          return 1;
      }
    }
    switch (size) {
    case 1:
      for (j = 0; j < n; j++)
        p.b++;
      break;
    case 2:
      for (j = 0; j < n; j++)
        p.s++;
      break;
    case 4:
      for (j = 0; j < n; j++)
        p.i++;
      break;
    }
  }
  return 0;
}
/* 0x4c66c0, check of message 0x19: 1 when it sets flag 0x800000 of field 0x1c8 of a character that has it */

int cm_CheckSetField(G17MSG *m) {
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;
  char *base;

  m->setField.objId = cm_ResolveId(m->setField.objId);
  if (gm_FindById(&b, &o, &c, m->setField.objId) == 0)
    return 1;
  if (b != 0)
    base = (char *)b;
  else if (o != 0)
    base = (char *)o;
  else
    base = (char *)c;
  if (c != 0 && base + m->setField.offset == (char *)&c->standing &&
      (m->setField.set & AI_STANDING_KEPT) && (c->standing & AI_STANDING_KEPT))
    return 1;
  return 0;
}
/* 0x4c6750, check of message 0x38 (ownership): 1 (rejected) unless the building it hands over has the
   AIBLD_FL_FOR_SALE, the mark the sale sets around cm_SendOwnership (he.c 0x55af70's theft mark too) */

int cm_CheckOwnership(G17MSG *m) {
  AIBLD *b;

  b = gm_BuildQuery(1, 1, m->owner.bldId);
  if (b != 0 && (b->marks & AIBLD_FL_FOR_SALE))
    return 0;
  return 1;
}
/* 0x4c6780, check of message 0x44 (office application): 1 when amt_CheckApplication accepts it */

int cm_CheckApplication(G17MSG *m) {
  return amt_CheckApplication(&m->app) == 0;
}
/* 0x4c67a0, check of message 0x45 (office record): 1 when amt_CheckOfficeMessage accepts it */

int cm_CheckOfficeMessage(G17MSG *m) {
  return amt_CheckOfficeMessage(&m->office) == 0;
}
/* 0x4c67c0, check of message 0x53 for a tavern's dark corner (the kind 0x12c object of building data[8]): 1
   (rejected) when 'cler' comes within a year of the corner's last reset, or when 'buy ' names none of its three
   offers; 0 when it may go through; 1 for any other sub-command */

int cm_CheckDarkCorner(G17MSG *m) {
  AIBLD *b;
  AIOBJ *o;
  int i;

  if (m->script.op == 'cler') {
    b = gm_BuildQuery(1, 1, m->script.bldId);
    if (b != 0) {
      o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_DUNKLE_ECKE);
      if (o != 0)
        return ai_Clock.year - o->corner.orderYear <= 1;
    }
  } else if (m->script.op == 'buy ') {
    b = gm_BuildQuery(1, 1, m->script.bldId);
    if (b != 0) {
      o = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_DUNKLE_ECKE);
      if (o != 0) {
        for (i = 0; i < 3; i++)
          if (o->corner.evidence[i] == m->script.offer)
            return 0;
      }
    }
  }
  return 1;
}
/* 0x4c6870, check of message 0x54 on the table (object kind 0x12d) of the building bldId: 0 when 'join' finds a free
   seat and the character not seated yet, when 'leav' finds the character seated, when 'cler' finds no table or the
   building's owner gone (dead, the player, or kind 0xf); else 1 */

int cm_CheckTableRequest(G17MSG *m) {
  AIBLD *b;
  AIOBJ *t;
  AICHAR *c;
  int i;
  unsigned short k;

  if (m->table.op == 'join') {
    b = gm_BuildQuery(1, 1, m->table.bldId);
    if (b != 0 && (t = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH)) != 0) {
      for (i = 0; i < 4; i++)
        if (t->seats[i] == m->table.charId)
          return 1;
      for (i = 0; i < 4; i++)
        if (t->seats[i] == -1)
          break;
      if (i < 4)
        return 0;
    }
  } else if (m->table.op == 'leav') {
    b = gm_BuildQuery(1, 1, m->table.bldId);
    if (b != 0 && (t = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH)) != 0) {
      for (i = 0; i < 4; i++)
        if (t->seats[i] == m->table.charId)
          break;
      if (i < 4)
        return 0;
    }
  } else if (m->table.op == 'cler' &&
             (b = gm_BuildQuery(1, 1, m->table.bldId)) != 0) {
    k = b->owner;
    if (k != 0xffff) {
      c = &ai_Chars[k];
      if (c != 0 && c != ai_TownChar() && c->lifeState != 0 && c->kind != AICHAR_DEAD)
        return 1;
    }
    return gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH) == 0;
  }
  return 1;
}
/* 0x4c69c0, check of message 0x59 (the party may start its cutscene): 1 (rejected) when one of its 16 members
   is a player character (kind 6 / 7) already in another scene party; 1 when the party id is -1, else 0 */

int cm_CheckCutsceneReady(G17MSG *m) {
  AICHAR *c;
  int i;

  if (m->ready.partyId == -1)
    return 1;
  for (i = 0; i < 0x10; i++) {
    c = gm_FindChar(m->ready.members[i]);
    if (c != 0 && ai_IsHuman(c) && c->partyId != -1 &&
        c->partyId != m->ready.partyId)
      return 1;
  }
  return 0;
}
/* 0x4c6a20, the handler of the message types that carry no command (0 the empty slot, 3 hello, 5 group begin, 6
   group end, 7 a part of a split message): nothing to do, s->state = CM_SLOT_DONE; 1 for any other type */

int cm_ExNothing(G17MSG *m, G17STAT *s) {
  if (m->type != CMMSG_NONE && m->type != CMMSG_GROUP_BEGIN && m->type != CMMSG_GROUP_END && m->type != CMMSG_SPLIT) {
    return 1;
  }
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c6a50, the handler of message type 1 (the mark cm_CheckGroup puts on a group whose checks all passed):
   nothing to do, s->state = 1 */

int cm_ExGroupPassed(G17MSG *m, G17STAT *s) {
  (void)m;
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c6a60, the handler of message type 4: ORs its first byte into cm_NetFlags (the flags of the session) */

int cm_ExNetFlags(G17MSG *m, G17STAT *s) {
  cm_NetFlags |= m->data[0];
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c6a90, handler of type 8: allocates the load buffer */

int cm_ExLoadSize(G17MSG *m, G17STAT *s) {
  cm_dwLoadSize = m->load.size;
  cm_LoadBuf = mem_Alloc(cm_dwLoadSize, "cm_LoadBuf");
  cm_LoadReceived = 0;
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c6ad0, handler of type 9: appends 0x80 bytes to the load buffer */

int cm_ExLoadBlock(G17MSG *m, G17STAT *s) {
  memcpy(cm_LoadBuf + cm_LoadReceived, m->data, CM_BLOCK);
  cm_LoadReceived += CM_BLOCK;
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* the port's resync (desync.h): the host's state after CMSYS_RESYNC, into cm_LoadBuf as at the start (cm_ExLoadSize,
   cm_ExLoadBlock). No turn follows them until the load, so they never run as messages (netrec_Held) */
void cm_TakeLoadBlocks(void) {
  G17MSG *m, *next;

  for (m = cm_FifoRecv; m != 0; m = next) {
    next = m->next;
    if (m->type == CMMSG_LOAD_SIZE)
      cm_ExLoadSize(m, 0);
    else if (m->type == CMMSG_LOAD_BLOCK && cm_LoadBuf != 0 && cm_LoadReceived < cm_dwLoadSize)
      cm_ExLoadBlock(m, 0);
    else
      continue;
    cm_FreeReceived(m);
  }
}
/* 0x4c6b20, handler of type 10: creates the building the message names (its kind, owner and flags), the owner
   character resolved by id */

int cm_ExCreateBuilding(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyCreateBuilding(&m->build);

  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    cm_SetSlotValue(s, CM_SLOT_BUILDING, cm_HereRef);
  }
  return r;
}

/* the building made the slot's value (cm_KeepValue); 1: none made */
static int cm_ApplyCreateBuilding(void *msg) {
  G17BUILDMSG *g = msg;
  AIBLD *b;
  unsigned short k;
  int id;

  if (g->owner == -1) {
    k = 0xffff;
  } else {
    id = cm_ResolveId(g->owner);
    g->owner = id;
    for (k = 0; k < 0x300; k++)
      if (ai_Chars[k].id != 0xffff && (int)ai_Chars[k].netId == id)
        break;
    if (k >= 0x300)
      return 1;
  }
  b = gm_CreateBuilding(g->kind, k);
  if (b == 0)
    return 1;
  cm_LastBuildingId = b->id;
  b->marks = g->flags;
  cm_KeepValue(CM_SLOT_BUILDING, b);
  return 0;
}
/* 0x4c6bf0, handler of type 0xb: creates the character of the message (gm_CreateCharacter) in the building bldId,
   the random generator seeded with its seed; the new character is cm_LastCharId and s's value */

int cm_ExCreateCharacter(G17MSG *m, G17STAT *s) { return cm_CreateCharacter(&m->chr, s); }

static int cm_CreateCharacter(G17CHARMSG *c, G17STAT *s) {
  struct AIBLD *b;
  unsigned int k;

  c->seed = cm_DrawSeed();
  util_Seed(c->seed);
  if (c->bldId == -1) {
    b = 0;
  } else {
    c->bldId = cm_ResolveId(c->bldId);
    b = gm_BuildQuery(1, 1, c->bldId);
    if (b == 0)
      return 1;
  }
  k = gm_CreateCharacter(c->type, c->parent1, c->parent2,
                         c->age, b, c->job, c->title, c->a8);
  if (k == 0xffff)
    return 1;
  cm_LastCharId = ai_Chars[k].netId;
  cm_KeepValue(1, &ai_Chars[k]);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = &ai_Chars[k];
  }
  return 0;
}

static int cm_ApplyCreateCharacter(void *msg) { return cm_CreateCharacter(msg, 0); }
/* 0x4c6cd0, handler of type 0xc: creates a named character (gm_CreateCharacter, AICHAR_HUMAN; with s, our own
   message, this machine's: ai_LocalHuman) with its first and family name; a player character's record and its
   relatives[1] get the family name too. The generator is seeded with the message's dword at 0x12 (inside age / job /
   crestPicture), not with its seed: as the original does */

int cm_ExCreateNamedCharacter(G17MSG *m, G17STAT *s) {
  AICHAR *c;
  AIPLAYERREC *t;
  AICHAR *r;
  unsigned int k;

  util_Seed(*(int *)((char *)&m->named.crestPicture + 3));
  k = gm_CreateCharacter(AICHAR_HUMAN, m->named.parent1, m->named.parent2, m->named.age,
                         0, m->named.job, 0, m->named.a8);
  if (k == 0xffff)
    return 1;
  if (s != 0)
    ai_LocalHuman = (int)ai_Chars[k].netId;
  cm_LastCharId = ai_Chars[k].netId;
  strncpy(ai_Chars[k].firstName, m->named.first, sizeof(ai_Chars[k].firstName));
  c = &ai_Chars[k];
  t = gm_PlayerRecord(c);
  if (t != 0) {
    t->familyId = ai_Chars[k].familyId;
    strncpy(t->familyName, m->named.family, sizeof(t->familyName));
    strncpy(ai_Chars[k].familyName, m->named.family, sizeof(ai_Chars[k].familyName));
    r = gm_FindChar(ai_Chars[k].relatives[1]);
    if (r != 0)
      strncpy(r->familyName, m->named.family, sizeof(r->familyName));
    gm_PlayerViews[t - gm_PlayerRecords].camAngle = -1.0f; /* the server has no camera */
  }
  ai_Chars[k].crestPicture = m->named.crestPicture;
  ai_Chars[k].faith = m->named.faith;
  /* the port's: the human of the sender's player index, every machine's table alike (aishared.h) */
  ai_SetHomeChar(m->sender, (int)ai_Chars[k].netId);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = c;
  }
  return 0;
}
/* 0x4c6e10, handler of type 0xd: the character taker takes over the character taken (gm_TakeOverCharacter); with s,
   a grave entry the taken one holds (gv_FindHeldEntry) is ordered buried, and s's value is the taker's record. The
   port's (docs/simulation.md, seam B): every machine buries it in place (gv_Bury) where the issuer sent the order, from
   the graveyards every machine shares; in the takeover's apply, not when the order came back */

int cm_ExTakeOverCharacter(G17MSG *m, G17STAT *s) { return cm_TakeOverCharacter(&m->takeover, s); }

static int cm_TakeOverCharacter(G17TAKEOVERMSG *t, G17STAT *s) {
  AICHAR *c;
  AIBLD *y;
  GVENTRY *x;
  int k;

  k = gm_TakeOverCharacter(t->taker, t->taken);
  if (k >= 0) {
    c = gm_FindChar(t->taken);
    if (gv_FindHeldEntry(c, &y, &x) != 0) /* y the graveyard building, x the entry (gv.h GVENTRY, its size first) */
      gv_Bury(c, y, x->size, (unsigned char)gv_EntryIndex(gv_Yard(y), x));
  }
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    if (k >= 0) {
      s->kind = 1;
      s->ref = &ai_Chars[k];
    } else {
      s->kind = 0;
      s->ref = 0;
    }
  }
  return 0;
}

static int cm_ApplyTakeOverCharacter(void *msg) { return cm_TakeOverCharacter(msg, 0); }
/* 0x4c6ec0, handler of type 0xe: removes what the message's object id names (its building freed, its character
   killed) */

int cm_ExDeleteObject(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyDeleteObject(&m->del);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the object's building freed or its character killed; 1 when none, or an object */
static int cm_ApplyDeleteObject(void *msg) {
  G17DELETEMSG *d = msg;
  AIBLD *b;
  AIOBJ *o;
  AICHAR *c;

  d->objectId = (unsigned short)cm_ResolveId(d->objectId);
  if (gm_FindById(&b, &o, &c, d->objectId) == 0)
    return 1;
  if (b != 0) {
    if (gm_FreeBuilding(b) != 0)
      return 1;
  } else {
    if (o != 0)
      return 1;
    gm_KillSpieler(c->id, 1);
  }
  return 0;
}
/* 0x4c6f60, handler of type 0xf: takes the amount of the player's money good from the to holder (the payer
   cm_CheckMoveGoods checks) and adds it to the from holder, -1: none */

int cm_ExMoveGoods(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyMoveGoods(&m->moveGoods);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the money moved; 1 when a holder is unknown or cannot pay */
static int cm_ApplyMoveGoods(void *msg) {
  G17MOVEGOODSMSG *g = msg;

  if (g->to != -1) {
    g->to = cm_ResolveId(g->to);
    if (gm_TakeObjekt(g->to,
                      ai_Towns[g->town].moneyGood,
                      g->amount) == 0)
      return 1;
  }
  if (g->from != -1) {
    g->from = cm_ResolveId(g->from);
    if (gm_AddObjekt(g->from,
                     ai_Towns[g->town].moneyGood,
                     g->amount) == 0)
      return 1;
  }
  return 0;
}
/* 0x4c7010, handler of type 0x10: as cm_ExMoveGoods (takes the player's money good from the to holder and adds
   it to the from holder) but unchecked: gm_AddNegative / gm_AddObjekt, no failure */

int cm_ExMoveGoodsUnchecked(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyMoveGoodsUnchecked(&m->moveGoods);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

static int cm_ApplyMoveGoodsUnchecked(void *msg) {
  G17MOVEGOODSMSG *g = msg;

  if (g->to != -1) {
    g->to = cm_ResolveId(g->to);
    gm_AddNegative(g->to,
                   ai_Towns[g->town].moneyGood,
                   g->amount);
  }
  if (g->from != -1) {
    g->from = cm_ResolveId(g->from);
    gm_AddObjekt(g->from,
                 ai_Towns[g->town].moneyGood,
                 g->amount);
  }
  return 0;
}
/* 0x4c70b0, handler of type 0x11, "cm_ExSellObjekt": moves count of the goods item from the seller (a building's,
   an object's or a character's list, gm_FindById) to the buyer; with a price, the buyer pays count * price in the
   money good of the town slot to the seller (gm_TakeObjekt / gm_AddObjekt) and both book it. A store (an object of
   kind 0x2a / 0x116) of the own player character gives the status text of its building and a sound */

int cm_ExSellObjekt(G17MSG *m, G17STAT *s) {
  int r = cm_ApplySellObjekt(m);

  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    if (m->sell.buyer != -1)
      cm_SetSlotValue(s, CM_SLOT_OBJECT, cm_HereRef);
  }
  return r;
}

/* the sale of the message at msg, as the handler says; the object bought the slot's value (cm_KeepValue) */
static int cm_ApplySellObjekt(void *msg) {
  G17MSG *m = msg;
  AICHAR *r1;
  AIOBJ *y;
  AIOBJ *o2;
  AIOBJ *ys;
  AIOBJ *y2;
  AIBLD *x2;
  AICHAR *z;
  AIBLD *x1;
  AIOBJ **p;
  AIOBJ *o;
  AICHAR *r2;
  AIOBJ **q;
  AICHAR *from;
  char buf[0x200];

  from = 0;
  r1 = 0;
  y = 0;
  o2 = 0;
  ys = 0;
  y2 = 0;
  p = 0;
  x1 = 0;
  x2 = 0;
  z = 0;
  o = 0;
  r2 = 0;
  if (m->sell.seller != -1) {
    m->sell.seller = cm_ResolveId(m->sell.seller);
    if (gm_FindById(&x1, &y, &z, m->sell.seller) == 0)
      return 1;
    if (x1 != 0) {
      p = &AI_BLD_OBJECTS(x1);
      if (x1->owner != 0xffff)
        r1 = &ai_Chars[x1->owner];
      else
        r1 = 0;
    } else if (y != 0) {
      if (y->proto == ob_LAGERFLAECHE || y->proto == ob_IMPORTLAGER || y->proto == ob_EXPORTLAGER ||
          y->proto == ob_LAGERFLAECHE_ALLGEMEIN || y->proto == ob_LAGERFLAECHE_TRANSPORT)
        ys = y;
      p = &AI_OBJ_LINKS(y)->list;
      r1 = gm_ObjectBuildingOwner(y);
      if (r1 == 0)
        return 1;
    } else {
      r1 = z;
      from = z;
      p = &AI_CHAR_OBJECTS(z);
    }
    o = gm_Query(*p, 1, 0, m->sell.item);
    if (o == 0) {
      sprintf(
          buf,
          "cm_ExSellObjekt(): Object not found: ObjProt:%i Menge:%i CmdCnt:",
          m->sell.item, m->sell.count);
      return 1;
    }
    if (ys != 0 && gm_ListAmount(ys, o) < m->sell.count) {
      sprintf(buf,
              "cm_ExSellObjekt() Not enough Objekts at source: ObjProt:%i "
              "Menge:%i CmdCnt:%i",
              m->sell.item, m->sell.count, m->seq);
      return 1;
    }
    if (o->count < m->sell.count) {
      sprintf(buf,
              "cm_ExSellObjekt() Not enough Objekts at source: ObjProt:%i "
              "Menge:%i CmdCnt:%i",
              m->sell.item, m->sell.count, m->seq);
      return 1;
    }
    if (m->sell.price != 0 && r1 != 0)
      gm_SumSlotAmounts(AI_CHAR_OBJECTS(r1), m->sell.town);
  }
  if (m->sell.buyer != -1) {
    m->sell.buyer = cm_ResolveId(m->sell.buyer);
    if (gm_FindById(&x2, &y, &z, m->sell.buyer) == 0)
      return 1;
    if (x2 != 0) {
      q = &AI_BLD_OBJECTS(x2);
      if (x2->owner != 0xffff)
        r2 = &ai_Chars[x2->owner];
      else
        r2 = 0;
    } else if (y != 0) {
      if (y->proto == ob_LAGERFLAECHE || y->proto == ob_IMPORTLAGER || y->proto == ob_EXPORTLAGER ||
          y->proto == ob_LAGERFLAECHE_ALLGEMEIN)
        y2 = y;
      if ((y2 != 0 || y->proto == ob_LAGERFLAECHE_TRANSPORT) &&
          gm_FreeCapacity(y, m->sell.item, m->sell.count) < m->sell.count)
        return 1;
      q = &AI_OBJ_LINKS(y)->list;
      r2 = gm_ObjectBuildingOwner(y);
    } else {
      q = &AI_CHAR_OBJECTS(z);
      r2 = z;
    }
    if (ai_ObjProtos[m->sell.item].type == 0x1d)
      o2 = 0;
    else
      o2 = gm_Query(*q, 1, 0, m->sell.item);
    if (m->sell.price != 0 && r2 != 0) {
      if (gm_SumSlotAmounts(AI_CHAR_OBJECTS(r2), m->sell.town) <
          m->sell.count * m->sell.price)
        return 1;
    }
  }
  if (ys != 0 && r2 != 0) {
    if (gm_ObjectBuildingOwner(o) != r2 && o->reserve != 0) {
      if (gm_ListAmount(ys, o) -
              ((unsigned int)(gm_ListStock(ys, o->proto) * o->reserve) / AI_GOODS_RESERVE_QUARTERS) <
          (unsigned int)m->sell.count)
        return 1;
    }
  }
  if (r2 != 0 && x2 == 0 && y2 == 0 && y == 0) {
    m->sell.count = gm_TakeableCount(r2, m->sell.item, m->sell.count);
    if (m->sell.count == 0)
      return 1;
  }
  if (m->sell.seller != -1) {
    o->count -= m->sell.count;
    if (o->count <= 0) {
      if (ai_ObjProtos[m->sell.item].type != 2 && ai_ObjProtos[m->sell.item].type != 6)
        gm_RemoveObject(p, m->sell.item);
      else if (x1 != 0)
        gm_RemoveObjectFromBuilding(x1, m->sell.item);
      else
        return 1;
    }
    if (m->sell.price != 0) {
      gm_AddObjekt(r1->netId, ai_Towns[m->sell.town].moneyGood,
                   m->sell.count * m->sell.price);
      if (ys != 0 && ys->proto == ob_IMPORTLAGER)
        r1->kontorOtherDirection += m->sell.count * m->sell.price;
      else if (ys != 0 && ys->proto == ob_EXPORTLAGER)
        r1->kontorOwnDirection += m->sell.count * m->sell.price;
      else
        r1->earnings += m->sell.count * m->sell.price;
    }
  }
  if (m->sell.buyer != -1) {
    if (o2 != 0) {
      o2->count += m->sell.count;
    } else if (ai_ObjProtos[m->sell.item].type == 2 ||
               ai_ObjProtos[m->sell.item].type == 6) {
      if (x2 != 0) {
        o2 = gm_AllocRaum(x2, m->sell.item);
        if (o2 == 0)
          return 1;
      } else
        return 1;
    } else {
      const AIOBJPROTO *gd;

      o2 = gm_CreateObject(m->sell.buyer, m->sell.item, m->sell.count);
      if (o2 == 0)
        return 1;
      if (y2 == 0) {
        /* @original: the plain object is booked here and jumps past the shared booking below; VC6 merges this
           copy into it after allocation, but its scratch pick sets the registers of everything behind it */
        cm_LastObjectId = o2->objId;
        goto price;
      }
      gd = &ai_ObjProtos[m->sell.item];
      o2->count++;
      if ((gd->type == 0x17 || gd->type == 0x25) &&
          (y2->proto == ob_LAGERFLAECHE || y2->proto == ob_LAGERFLAECHE_ALLGEMEIN) && r2 != 0 &&
          ai_IsHuman(r2))
        o2->reserve = AI_GOODS_RESERVE_QUARTERS;
    }
    cm_LastObjectId = o2->objId;
  price:
    if (m->sell.price != 0 && r2 != 0) {
      gm_TakeObjekt(r2->netId, ai_Towns[m->sell.town].moneyGood,
                    m->sell.count * m->sell.price);
      if (y2 != 0 && y2->proto == ob_IMPORTLAGER)
        r2->kontorOwnDirection += m->sell.count * m->sell.price;
      else if (y2 != 0 && y2->proto == ob_EXPORTLAGER)
        r2->kontorOtherDirection += m->sell.count * m->sell.price;
      else
        r2->goodsBought += m->sell.count * m->sell.price;
    }
  }
  if (ys != 0 && (ys->proto == ob_LAGERFLAECHE || ys->proto == ob_LAGERFLAECHE_ALLGEMEIN) && r1 != 0 &&
      m->sell.price != 0 && r1->id == ai_PlayerId) {
    x1 = gm_FindBuildingById(ys->heldBy);
    if (x1 != 0) {
      txt_Format(buf, TXT_FEEDBACK_VERKAUF_IN_BETRIEB, x1->type * 14 + TXT_GEB_KEIN_GEBAEUDE_NAME,
                 m->sell.price);
      sv_SetStatusText(buf);
      sb_PlaySample(0, "RollenKurz_s_01", 1, 0x3f, 0x7f, 0, 0);
    }
  }
  /* the port's: a character's hand shows the weapon he holds now, on every machine. The original's senders showed it
     on their own machine (the equipment window, ai_EquipWindow) or not at all (the master's arming,
     ai_MeisterBewaffnen, the fight's weapon loss, cm_DiscardWeapons) */
  if (ai_FindWeaponRecord(m->sell.item) != 0) {
    if (from != 0)
      cm_UpdateHandObject(from);
    if (m->sell.buyer != -1 && z != 0)
      cm_UpdateHandObject(z);
  }
  if (m->sell.buyer != -1)
    cm_KeepValue(CM_SLOT_OBJECT, o2);
  return 0;
}
/* 0x4c78c0, handler of type 0x12: the workshop object y (kind 0x2a / 0x116, its building's owner r) makes up to
   m->make.runs runs of the item: as many as each input (AIOBJPROTO.in, AIOBJPROTO.need of it per run) in y's list and
   the room for the output allow (state kind 8: none); the inputs leave y's list (an emptied one is removed), the
   output joins it (a new object: kind 6 of the state when that fails; one
   more in a store 0x2a; reserve AI_GOODS_RESERVE_QUARTERS for the goods kinds 0x17 / 0x25 of an owner of kind 6 / 7);
   its price value goes to the building's round sum and the owner's AIPLAYERREC.madeValue */

int cm_ExMakeGoods(G17MSG *m, G17STAT *s) { return cm_MakeGoods(&m->make, s); }

/* the goods made as the handler says, its slot s (0 in place: a refusal's kind kept, cm_KeepValue) */
static int cm_MakeGoods(G17MAKEMSG *mk, G17STAT *s) {
  AIOBJ *y;
  const AIOBJPROTO *g;
  int n;
  AICHAR *r;
  const unsigned short *pp;
  AIOBJ *o;
  AIBLD *b;
  AIPLAYERREC *f;
  int i, v;

  mk->objId = cm_ResolveId(mk->objId);
  if (gm_FindById(0, &y, 0, mk->objId) == 0)
    return 1;
  if (y->proto != ob_LAGERFLAECHE && y->proto != ob_LAGERFLAECHE_ALLGEMEIN)
    return 1;
  r = gm_ObjectBuildingOwner(y);
  if (r == 0)
    return 1;
  g = &ai_ObjProtos[mk->item];
  n = mk->runs;
  pp = g->need;
  for (i = 4; i != 0; i--, pp++) {
    if (pp[4] != 0) {
      o = gm_Query(AI_OBJ_LINKS(y)->list, 1, 0, pp[4]);
      if (o != 0) {
        if (n >= gm_ListAmount(y, o) / *pp)
          n = gm_ListAmount(y, o) / *pp;
      } else {
        n = 0;
      }
    }
  }
  v = gm_FreeCapacity(y, mk->item, g->batch * n) / g->batch;
  if (n >= v)
    n = v;
  if (n == 0) {
    cm_KeepValue(8, 0); /* the port's: in place (cm_RunHere) the refusal's kind goes to the region's slot */
    if (s != 0)
      s->kind = 8;
    return 1;
  }
  for (i = 0; i < 4; i++) {
    if (g->in[i] != 0) {
      o = gm_Query(AI_OBJ_LINKS(y)->list, 1, 0, g->in[i]);
      if (o == 0) {
        cm_KeepValue(8, 0);
        if (s != 0)
          s->kind = 8;
        return 1;
      }
      o->count -= g->need[i] * n;
      if (o->count == 0)
        gm_RemoveObject(&AI_OBJ_LINKS(y)->list, g->in[i]);
    }
  }
  o = gm_Query(AI_OBJ_LINKS(y)->list, 1, 0, mk->item);
  if (o != 0) {
    o->count += g->batch * n;
  } else {
    o = gm_CreateObject(y->objId, mk->item, g->batch * n);
    if (o == 0) {
      cm_KeepValue(6, 0);
      if (s != 0)
        s->kind = 6;
      return 1;
    }
    if (y->proto == ob_LAGERFLAECHE)
      o->count++;
    if ((g->type == 0x17 || g->type == 0x25) &&
        (y->proto == ob_LAGERFLAECHE || y->proto == ob_LAGERFLAECHE_ALLGEMEIN) && ai_IsHuman(r))
      o->reserve = AI_GOODS_RESERVE_QUARTERS;
  }
  v = (int)(gm_ItemPrice(mk->item, 100) * n);
  b = gm_ObjectBuilding(y);
  if (b != 0)
    b->roundIncome += v;
  f = gm_PlayerRecord(r);
  if (f != 0)
    f->madeValue += v;
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    if (mk->objId != -1)
      cm_SetSlotValue(s, CM_SLOT_OBJECT, o);
  }
  return 0;
}

static int cm_ApplyMakeGoods(void *msg) { return cm_MakeGoods(msg, 0); }
/* 0x4c7c30, handler of type 0x13: moves the object m->move.objId from the list of the holder m->move.from (a
   building's, an object's or a character's, gm_FindById) to the front of the list of m->move.to and makes that its
   owner; 1 when a holder or the object is not found */

int cm_ExMoveObject(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyMoveObject(&m->move);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1 when a holder or the object is not found */
static int cm_ApplyMoveObject(void *msg) {
  G17MOVEMSG *v = msg;
  AIBLD *x;
  AIOBJ *y;
  AICHAR *z;
  AIOBJ **from;
  AIOBJ **to;
  AIOBJ *prev;

  v->from = cm_ResolveId(v->from);
  if (gm_FindById(&x, &y, &z, v->from) == 0)
    return 1;
  if (x != 0)
    from = &AI_BLD_OBJECTS(x);
  else if (y != 0)
    from = &AI_OBJ_LINKS(y)->list;
  else
    from = &AI_CHAR_OBJECTS(z);
  v->to = cm_ResolveId(v->to);
  if (gm_FindById(&x, &y, &z, v->to) == 0)
    return 1;
  if (x != 0)
    to = &AI_BLD_OBJECTS(x);
  else if (y != 0)
    to = &AI_OBJ_LINKS(y)->list;
  else
    to = &AI_CHAR_OBJECTS(z);
  v->objId = cm_ResolveId(v->objId);
  prev = 0;
  for (y = *from; y != 0; y = AI_OBJ_LINKS(y)->next) {
    if (y->objId == v->objId) {
      if (prev == 0)
        *from = AI_OBJ_LINKS(y)->next;
      else
        AI_OBJ_LINKS(prev)->next = AI_OBJ_LINKS(y)->next;
      break;
    }
    prev = y;
  }
  if (y == 0)
    return 1;
  y->heldBy = v->to;
  AI_OBJ_LINKS(y)->next = *to;
  *to = y;
  return 0;
}
/* 0x4c7d80, handler of type 0x14: removes the message's item from the workshop object's list when the list
   holds exactly one of it */

int cm_ExRemoveGoods(G17MSG *m, G17STAT *s) {
  int r;

  m->removeGoods.objId = cm_ResolveId(m->removeGoods.objId);
  r = cm_ApplyRemoveGoods(m->removeGoods.objId, m->removeGoods.item);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* item removed from the list of the store object objId when the list holds exactly one of it; 1: not so */
static int cm_ApplyRemoveGoods(int objId, int item) {
  AIOBJ *y;
  AIOBJ *o;

  if (gm_FindById(0, &y, 0, objId) == 0)
    return 1;
  if (y->proto != ob_LAGERFLAECHE && y->proto != ob_LAGERFLAECHE_ALLGEMEIN)
    return 1;
  o = gm_Query(AI_OBJ_LINKS(y)->list, 1, 0, item);
  if (o == 0)
    return 1;
  if (o->count != 1)
    return 1;
  gm_RemoveObject(&AI_OBJ_LINKS(y)->list, item);
  return 0;
}
/* 0x4c7e20, handler of type 0x15: creates an object of the message's item in the holder and copies its 0x1f-byte
   kind data into it */

int cm_ExCreateObject(G17MSG *m, G17STAT *s) {
  AIOBJ *o;

  m->createObj.holder = cm_ResolveId(m->createObj.holder);
  o = gm_CreateObject(m->createObj.holder, m->createObj.item, 1);
  if (o == 0)
    return 1;
  cm_LastObjectId = o->objId;
  memcpy(o->kindData, m->createObj.block, sizeof(o->kindData));
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c7e90, handler of type 0x16 (cm_SendFieldDeltas): adds the field block's deltas to the object m->fields.id (a
   building, an object or a character, gm_FindById): per field (its head: a signed size byte, a count byte, an unsigned short offset) its count of byte,
   short or int values onto the object's bytes at the offset (another size is skipped) */

int cm_ExFieldDeltas(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyFieldDeltas(&m->fields);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the deltas of the field block at fields added, its id resolved in it when found; 1: no such object */
static int cm_ApplyFieldDeltas(void *fields) {
  G17FIELDS *f = fields;
  AIBLD *x;
  AIOBJ *y;
  AICHAR *z;
  char *base;
  union {
    char *b;
    short *s;
    int *i;
  } d;
  union {
    unsigned char *b;
    unsigned short *w;
    short *s;
    int *i;
  } p;
  unsigned int i, j, n;
  int size, id, off;

  id = cm_ResolveId(f->id);
  if (gm_FindById(&x, &y, &z, id) == 0)
    return 1;
  f->id = id;
  if (x != 0)
    base = (char *)x;
  else if (y != 0)
    base = (char *)y;
  else
    base = (char *)z;
  p.b = f->buf;
  for (i = 0; i < f->n; i++) {
    size = (signed char)*p.b++;
    n = (signed char)*p.b++;
    off = *p.w++;
    d.b = base + off;
    switch (size) {
    case 1:
      for (j = 0; j < n; j++)
        *d.b++ += *p.b++;
      break;
    case 2:
      for (j = 0; j < n; j++)
        *d.s++ += *p.s++;
      break;
    case 4:
      for (j = 0; j < n; j++)
        *d.i++ += *p.i++;
      break;
    }
  }
  return 0;
}
/* 0x4c7f70, handler of type 0x17 (cm_SendFieldValues): writes the field block's values to the object m->fields.id (a
   building, an object or a character, gm_FindById): per field (its head: a signed size byte, a count byte, an unsigned
   short offset) its count of byte, short or int values over the object's bytes at the offset (another size is skipped) */

int cm_ExFieldValues(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyFieldValues(&m->fields);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the values of the field block at fields written, its id resolved in it; 1: no such object */
static int cm_ApplyFieldValues(void *fields) {
  G17FIELDS *f = fields;
  AIBLD *x;
  AIOBJ *y;
  AICHAR *z;
  char *base;
  union {
    char *b;
    short *s;
    int *i;
  } d;
  union {
    unsigned char *b;
    unsigned short *w;
    short *s;
    int *i;
  } p;
  unsigned int i, j, n;
  int size;

  f->id = cm_ResolveId(f->id);
  if (gm_FindById(&x, &y, &z, f->id) == 0)
    return 1;
  if (x != 0)
    base = (char *)x;
  else if (y != 0)
    base = (char *)y;
  else
    base = (char *)z;
  p.b = f->buf;
  for (i = 0; i < f->n; i++) {
    size = (signed char)*p.b++;
    n = (signed char)*p.b++;
    d.b = base + *p.w++;
    switch (size) {
    case 1:
      for (j = 0; j < n; j++)
        *d.b++ = *p.b++;
      break;
    case 2:
      for (j = 0; j < n; j++)
        *d.s++ = *p.s++;
      break;
    case 4:
      for (j = 0; j < n; j++)
        *d.i++ = *p.i++;
      break;
    }
  }
  return 0;
}
/* 0x4c8050, handler of type 0x18: adds the (k, value) pairs of the field block (a k byte, a float each) to the
   character m->fields.id's desires[k].value, each kept in 0..1000 */

int cm_ExDesireDeltas(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyDesireDeltas(&m->fields);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the (k, value) pairs of the field block f added to its character's desires, its id resolved in it; 1: no such
   character */
static int cm_ApplyDesireDeltas(G17FIELDS *f) {
  AICHAR *chr;
  union {
    unsigned char *b;
    float *f;
  } p;
  unsigned int i, k;

  f->id = cm_ResolveId(f->id);
  if (gm_FindById(0, 0, &chr, f->id) == 0)
    return 1;
  p.b = f->buf;
  for (i = 0; i < f->n; i++) {
    k = *p.b++;
    chr->desires[k].value = *p.f++ + chr->desires[k].value;
    chr->desires[k].value = min(max(0.0, chr->desires[k].value), 1000.0);
  }
  return 0;
}
/* 0x4c8110, handler of type 0x19: clears the bits clear of the field at offset (size bytes: 1, 2 or 4) of the object
   objId, then sets the bits set; the message's state goes 1 */

int cm_ExSetField(G17MSG *m, G17STAT *s) {
  int r = cm_ApplySetField(&m->setField);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the field of msg (a G17SETFIELDMSG) cleared and set, its object id resolved in it; 1: no such object */
static int cm_ApplySetField(void *msg) {
  G17SETFIELDMSG *f = msg;
  AIBLD *x;
  AIOBJ *y;
  AICHAR *z;
  union {
    char *c;
    unsigned char *b;
    unsigned short *w;
    int *i;
  } a;

  f->objId = cm_ResolveId(f->objId);
  if (gm_FindById(&x, &y, &z, f->objId) == 0)
    return 1;
  a.c = (char *)x;
  if (a.c == 0) {
    a.c = (char *)y;
    if (a.c == 0)
      a.c = (char *)z;
  }
  a.c += f->offset;
  switch (f->size) {
  case 1:
    *a.b &= ~(unsigned char)f->clear;
    *a.b |= (unsigned char)f->set;
    break;
  case 2:
    *a.w &= ~(unsigned short)f->clear;
    *a.w |= (unsigned short)f->set;
    break;
  case 4:
    *a.i &= ~f->clear;
    *a.i |= f->set;
    break;
  }
  return 0;
}
/* 0x4c81d0, handler of type 0x1a: adds the message's delta to the float field at offset of the object id (a
   building, an object or a character, gm_FindById); the message's state goes 1 */

int cm_ExFloatDelta(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyFloatDelta(&m->floatDelta);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the delta of msg (a G17FLOATDELTAMSG) added to its float field, its id resolved in it; 1: no such object */
static int cm_ApplyFloatDelta(void *msg) {
  G17FLOATDELTAMSG *d = msg;
  AIBLD *x;
  AIOBJ *y;
  AICHAR *z;
  union {
    char *c;
    float *f;
  } a;

  d->id = cm_ResolveId(d->id);
  if (gm_FindById(&x, &y, &z, d->id) == 0)
    return 1;
  a.c = (char *)z;
  if (a.c == 0) {
    a.c = (char *)y;
    if (a.c == 0)
      a.c = (char *)x;
  }
  a.c += d->field;
  *a.f += d->delta;
  return 0;
}
/* 0x4c8240, handler of type 0x1b (cm_SendRelations): changes the opinions ai_Opinions and their memory
   ai_OpinionMemory, both [subject][viewer], of the viewer m->rel.viewer of the subject m->rel.subject (netIds);
   kind 4 drifts every opinion towards 0 by the level (the higher, the narrower the band left alone), 3 scales the
   viewer's memory of every character but its feud rival by scale, 0..2 add delta to the viewer's opinion of the
   subject (1 adds the new opinion to the memory as well, halved for a delta of 0 or more; 2 clears the memory); each
   kept in -0x7f..0x7f */

int cm_ExRelations(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyRelations(&m->rel);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the opinion change of msg (a G17RELMSG), its ids resolved in it; 1: no such viewer or subject */
static int cm_ApplyRelations(void *msg) {
  G17RELMSG *rel = msg;
  int subject, viewer, kind, i, j, v, hi, lo, dn, dp;
  unsigned int n, vi, si;

  subject = cm_ResolveId(rel->subject);
  rel->subject = subject;
  viewer = cm_ResolveId(rel->viewer);
  kind = rel->kind;
  rel->viewer = viewer;
  if (kind == 4) {
    n = min(max(rel->level, 0), 4);
    if (n == 4) {
      hi = 0x28;
      lo = -0x73;
      dn = -0x14;
      dp = 3;
    } else if (n == 3) {
      hi = 0x37;
      lo = -0x69;
      dn = -0x10;
      dp = 5;
    } else if (n == 2) {
      hi = 0x46;
      lo = -0x5f;
      dn = -0xc;
      dp = 7;
    } else if (n == 1) {
      hi = 0x55;
      lo = -0x55;
      dn = -8;
      dp = 9;
    } else {
      hi = 100;
      lo = -0x4b;
      dn = -5;
      dp = 0xb;
    }
    for (i = 0; i < 0x300; i++) {
      for (j = 0; j < 0x300; j++) {
        v = ai_Opinions[i][j];
        if (i != j && ai_Chars[i].id != 0xffff && ai_Chars[j].id != 0xffff) {
          if (v > hi)
            v += dn;
          else if (v < lo)
            v += dp;
          v = min(max(v, -0x7f), 0x7f);
          ai_Opinions[i][j] = (signed char)v;
        }
      }
    }
  } else {
    for (vi = 0; vi < 0x300; vi++)
      if ((int)ai_Chars[vi].netId == viewer)
        break;
    if (vi >= 0x300 || ai_Chars[vi].id == 0xffff)
      return 1;
    if (kind == 3) {
      v = ai_Chars[vi].feudRival;
      for (j = 0; j < 0x300; j++)
        if ((int)ai_Chars[j].netId != v)
          ai_OpinionMemory[j][vi] =
              (signed char)(int)(ai_OpinionMemory[j][vi] * rel->scale);
    } else {
      for (si = 0; si < 0x300; si++)
        if ((int)ai_Chars[si].netId == subject)
          break;
      if (si >= 0x300 || ai_Chars[si].id == 0xffff)
        return 1;
      if (kind == 2) {
        v = ai_Opinions[si][vi];
        ai_OpinionMemory[si][vi] = 0;
        v += rel->delta;
        v = min(max(-0x7f, v), 0x7f);
        ai_Opinions[si][vi] = (signed char)v;
      } else if (kind == 1) {
        v = ai_Opinions[si][vi] + rel->delta;
        v = min(max(-0x7f, v), 0x7f);
        ai_Opinions[si][vi] = (signed char)v;
        if (rel->delta >= 0)
          v /= 2;
        v += ai_OpinionMemory[si][vi];
        ai_OpinionMemory[si][vi] = (signed char)min(max(-0x7f, v), 0x7f);
      } else if (kind == 0) {
        v = ai_Opinions[si][vi] + rel->delta;
        v = min(max(-0x7f, v), 0x7f);
        ai_Opinions[si][vi] = (signed char)v;
      }
    }
  }
  return 0;
}
/* 0x4c85c0, handler of type 0x1c: creates the job / message box of the long message (AIMSG, 0xf8 bytes copied
   from cm_LongMessage_arr) and its texts (after it in cm_LongMessage_arr); in a network game an event of flag 1 only
   on its target's machine. The port's: the body of the handler but for the event id (cm_ExLongMessage), the message
   and its texts given, so that he_Notice makes the event of a message it does not send. Every machine makes the same
   records: a shared kind's without the flags 1, 2 and 4, and of the kinds that are not shared, each machine's display
   (the news boxes, the reaper), flag 1's only where its target plays. The original made a computer's flag 1 record on
   the machine that sent its message alone and turned the flag 2 (post when due) into 4 on the others: an active copy
   and its passive ones, of the errands (he_errand.h), the crews and every other simulation event */

static int cm_MakeLongMessageEvent(AIMSG msg, const char *t1, G17STAT *s) {
  AICHAR *c;
  HEEVENT *ev;
  const char *t2;

  c = gm_FindChar(msg.to);
  if (he_KindShared(msg.type))
    msg.flags &= ~HE_OPT_COPY_MARKS;
  /* a computer's news box, which its alloc frees at once (he_c.c he_AllocMessageBox), is not made either */
  if ((msg.flags & HE_OPT_TARGET_ONLY) && (c == 0 || !ai_IsLocalPlayer(c)))
    return 1;
  if (msg.type == HE_MESSAGEBOX && he_IsMessageKindFiltered(msg.arg[0]) != 0)
    return 0;
  ev = he_CreateEvent(&msg);
  if (ev == 0)
    return 1;
  if (ev->kind == HE_MESSAGEBOX) {
    if (ev->messageBox.flags & 0x10) {
      t2 = t1 + strlen(t1) + 1;
      he_Text(ev)->text = mem_Alloc(strlen(t1) + strlen(t2) + 2, "messagebox");
      strcpy(he_Text(ev)->text, t1);
      strcpy(he_Text(ev)->text + strlen(t1) + 1, t2);
      he_Text(ev)->size = strlen(t2) + strlen(t1) + 2;
    } else {
      he_Text(ev)->text = mem_Alloc(strlen(t1) + 1, "messagebox");
      strcpy(he_Text(ev)->text, t1);
      he_Text(ev)->size = strlen(he_Text(ev)->text) + 1;
    }
  }
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    cm_SetSlotValue(s, CM_SLOT_EVENT, ev);
  } else if (he_KindShared(ev->kind))
    cm_KeepValue(CM_SLOT_EVENT, ev); /* made in place (cm_RunHere): the slot's value, as the echo's */
  return 0;
}
/* the port's: every machine counts one event id for every event message, whether it makes the event or not (flag 1:
   only on its target's machine; a filtered message box), so that a shared event has the same id everywhere and the
   counter stays shared; the original's clients adopted the server's count of these messages (nextEventId). The
   ids the event's alloc counted for the events it made in place (a shared kind's message, a notice) stay counted:
   the count set back to its own would give the next event one of theirs */
void cm_CountEventId(int id) {
  if (ai_Ids.nextEventId < id + 1)
    ai_Ids.nextEventId = id + 1;
}

int cm_ExLongMessage(G17MSG *m, G17STAT *s) {
  (void)m;
  return cm_LongMessageEvent(cm_LongMessage_arr, s);
}

/* the event of the long message text (an AIMSG, its texts after it), its id counted */
static int cm_LongMessageEvent(const unsigned char *text, G17STAT *s) {
  int id = ai_Ids.nextEventId;
  AIMSG msg;
  int r;

  memcpy(&msg, text, sizeof msg);
  r = cm_MakeLongMessageEvent(msg, (const char *)&text[sizeof msg], s);
  cm_CountEventId(id);
  return r;
}

static int cm_ApplyLongMessage(void *arg) { return cm_LongMessageEvent(((CMHERETEXT *)arg)->text, 0); }
/* the port's: as another machine's message (s 0), so that every machine applies the same rule to it */

int cm_MakeNoticeEvent(AIMSG *msg, const char *texts) {
  int id = ai_Ids.nextEventId;
  int r = cm_MakeLongMessageEvent(*msg, texts, 0);

  cm_CountEventId(id);
  return r;
}
/* 0x4c87a0, handler of type 0x1d ("cm_ExSetHE"): sets the start, end and workClock times, the stage and the argument
   block of the event whose id the message names */

int cm_ExSetHE(G17MSG *m, G17STAT *s) { return cm_SetHE(&m->setHE, cm_LongMessage_arr, s); }

/* the event's times, stage and tail (the long message's first 0xa0 bytes) */
static int cm_SetHE(G17SETHEMSG *h, const unsigned char *tail, G17STAT *s) {
  char buf[0x100];
  HEEVENT *ev;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = CM_SLOT_EVENT;
    s->ref = 0;
  }
  ev = he_FindEvent(1, 1, h->id);
  if (ev == 0) {
    sprintf(buf, "cm_ExSetHE(): He not found. id:%i name:%s", h->id,
            h->name);
    return 1;
  }
  ev->start = h->start;
  ev->end = h->end;
  ev->workClock = h->workClock;
  ev->stage = (signed char)h->kind;
  memcpy(ev->tail, tail, sizeof(ev->tail));
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    cm_SetSlotValue(s, CM_SLOT_EVENT, ev);
  }
  return 0;
}

static int cm_ApplySetHE(void *arg) {
  CMHERETEXT *t = arg;

  return cm_SetHE(&t->m->setHE, t->text, 0);
}
/* the port's desync check (docs/lockstep.md): the minute's state hash to the server, which compares the
   players' (src/zig/server/session.zig) */
static void cm_SendStateHash(unsigned long long hash) {
  int args[CMSYS_ARGS];

  memset(args, 0, sizeof(args));
  args[CMSYS_HASH_YEAR] = ai_Clock.year;
  args[CMSYS_HASH_HOUR] = ai_Clock.hour;
  args[CMSYS_HASH_MIN] = ai_Clock.min;
  args[CMSYS_HASH_LOW] = (int)(unsigned int)hash;
  args[CMSYS_HASH_HIGH] = (int)(unsigned int)(hash >> 32);
  cm_SendExSysMessage(CMSYS_STATE_HASH, args);
}

/* cm_ExChat's rule: the log is cleared once it holds more than this many lines */
#define CM_CHAT_LOG_LINES 5

int cm_GamesApart = 0;

/* the port's: CMSYS_DESYNC's handler, the server's verdict on the players' state hashes of a minute: a line in the
   chat log, which the quick chat strip shows for a moment and the chat console keeps */
static void cm_DesyncArrived(const int *arg) {
  char line[0x80];
  const char *p;
  int n = 0;

  if (arg[CMSYS_DESYNC_APART] != 0)
    sprintf(line, "Desync ab %02d:%02d (Jahr %d): Die Spiele sind nicht mehr gleich.", arg[CMSYS_HASH_HOUR],
            arg[CMSYS_HASH_MIN], arg[CMSYS_HASH_YEAR]);
  else
    sprintf(line, "Die Spiele sind ab %02d:%02d (Jahr %d) wieder gleich.", arg[CMSYS_HASH_HOUR],
            arg[CMSYS_HASH_MIN], arg[CMSYS_HASH_YEAR]);
  if (arg[CMSYS_DESYNC_APART] != 0)
    cm_GamesApart = 1;
  netsum_Trace("desync: shown: %s", line);
  netstats_Desync(arg[CMSYS_DESYNC_APART], arg[CMSYS_HASH_YEAR], arg[CMSYS_HASH_HOUR], arg[CMSYS_HASH_MIN]);
  desync_Arrived(arg[CMSYS_DESYNC_APART], arg[CMSYS_HASH_YEAR], arg[CMSYS_HASH_HOUR], arg[CMSYS_HASH_MIN]);
  netsum_Note(line);
  for (p = strstr(cm_ChatLogList, "$A"); p != 0; p = strstr(p + 2, "$A"))
    n++;
  if (n > CM_CHAT_LOG_LINES)
    cm_ChatLogList[0] = 0;
  strcat(cm_ChatLogList, line);
  strcat(cm_ChatLogList, "$A");
  sv_ChatTime = d3_Time;
}

/* 0x4c88a0, handler of type 0x1e: the server's game time (an AITIME); when it is later than ours, the clock moves
   on and the world's steps run (events, the rating base, the characters, the goods reserves, the master carts) */

/* the port's: a network save is written at the message point its request runs at, or while a fight is built at the
   first minute without one, the same on every machine: the original wrote it at each machine's next game frame and
   saved during no fight, its fight's state being its machines' alone (docs/saves.md) */
static void cm_ReleaseSave(void) {
  char file[0x40];

  if (cm_RequestedSaveName[0] == 0)
    return;
  if (cm_FightsRunning()) {
    netsum_Trace("save: %s held, a fight runs", cm_RequestedSaveName);
    return;
  }
  if (cm_RequestedSaveSlot == 1)
    strcpy(file, "QUICKSAVE");
  else if (cm_RequestedSaveSlot == 0)
    strcpy(file, "AUTOSAVE");
  else
    sprintf(file, "GILDE_SAVEGAME_%i", cm_RequestedSaveSlot);
  ai_SaveNetworkGame(file, cm_RequestedSaveName);
  cm_RequestedSaveName[0] = 0;
}

int cm_ExTime(G17MSG *m, G17STAT *s) {
  int part;

  if (gm_CompareTime(&ai_Clock, &m->time) < 0) {
    ai_Clock = m->time;
    /* the port's: the minute's state hash (netsum.h) for the desync check, and the checksum log's line when it is
       on: the state as the messages before this one in the server's order left it */
    ch_KeepAnims();
    cm_SendStateHash(netsum_Minute());
    netrec_DropMinute(); /* the port's DROP= test (netrec.h), off unless given */
    main_RejoinMinute(); /* the port's REJOIN= test (main.h), off unless given */
    tp_Minute(); /* the port's scripted test player (testplay.h), off unless TESTPLAYER= */
    crash_Minute(); /* the port's CRASHTEST= / CRASHSTACK= (crash.h) */
    /* the port's: the wind (shot.c) by the minute it now shows, here on every machine at the minute's message point;
       sv_RunFrame updated it every frame, whose first frame after the minute differed between the machines */
    ai_UpdateWind();
    cachecheck_Minute();
    worldguard_Minute();
    memset(&ai_Watch, 0, sizeof(ai_Watch));
    /* the port's: the masters, on every machine before the events run (ai.c ai_RunSharedMasters); the original ran
       each on its machine after ai_UpdateDesires */
    if (cm_RunCharacters) {
      part = ai_PartBegin(AI_PART_MASTERS);
      ai_RunSharedMasters();
      ai_PartEnd(part);
    }
    if (cm_RunEvents) {
      he_MakeTownDay(); /* the port's: the day's town routines, at its first minute (he.h he_TownDayBegins) */
      he_RunEvents();
      he_UpdateCartSpeeds();
    }
    /* the port's: the parties' adoption, ready and check (cmscene.c), which the original's owner made per frame */
    cm_DecideParties();
    if (cm_RunRating) {
      ord_AdvanceRatingBase();
      if (ai_Clock.min % 6 == 0)
        gm_CountCharacters();
    }
    if (cm_RunCharacters)
      ai_UpdateDesires();
    if (cm_RunCharacters) {
      part = ai_PartBegin(AI_PART_CHARS);
      ai_UpdateCharacters();
      ai_PartEnd(part);
    }
    lc_UpdateGoodsReserves();
    sv_MarkMasterCarts();
    cm_ReleaseSave();
    ls_SnapshotMinute(); /* the port's SNAPSHOTTEST= (ls.h), off unless given */
  }
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4c8990, handler of type 0x1f: the game is over, back to the main loop (reasoned: the server's end-of-game
   message, the same pop as ai_QuitGame and the closed connection) */

int cm_ExGameOver(G17MSG *m, G17STAT *s) {
  (void)m;
  sv_PopTo(main_GameLoop);
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
void cm_ShowBuildingScene(int bld, int obj) {
  AIBLD *b;
  AIOBJ *o;

  b = gm_BuildQuery(1, 1, bld);
  if (b == 0)
    return;
  o = gm_Query(AI_BLD_OBJECTS(b), 1, 1, obj);
  if (o != 0)
    init_ShowBuildingScene(b, o->proto);
  else
    init_ShowBuildingScene(b, ob_AUSSEN_RAUM);
}
void cm_RebuildTownGround(void) {
  int save = d3_CurrentScene;

  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  d3sm_Build(d3_DefaultScene->hmap, d3_Terrain);
  d3if_SelectScene(save, 1);
  ch_SaveTownGround();
}
extern int ai_PermsDirty; /* sv.c: the panel's building permissions are out of date */
/* 0x4c89b0, handler of type 0x20, the system message, on a copy of it by its kind: 0 seeds the random numbers and
   sets up the weather (the port rolls it in place, main.c main_EndRound, and has no kind 0), 2 the day end request
   (and the net flags 8 / 0x10), 3 sets the game clock (with the clock update off), 4 shows a building's scene, 5
   seeds, 6 the number of players, 7 the net player, 8 / 10 take / end the mission partner (2 in the state when it is
   not ours), 9 the mission mode, 12 rebuilds the default scene's height map, 13 colours the banners, 15 a save
   request, 16 a save acknowledgement, 17 counts a notice, 18 sets the game speed (0..4), 19 the player who left, 20
   a pending election; the state 1 (2: refused) */

int cm_ExSysMessage(G17MSG *m, G17STAT *s) {
  int ret = 1;
  unsigned char kind;
  int i, k;

  {
    G17MSG msg = *m;

    kind = msg.sys.kind;
    switch (kind) {
    case CMSYS_DAY_END:
      cm_DayEndRequest = 1;
      if (msg.sys.arg[0] != 0)
        cm_NetFlags = (cm_NetFlags & ~CM_NET_NOT_MASTER) | CM_NET_MASTER;
      else
        cm_NetFlags = (cm_NetFlags & ~CM_NET_MASTER) | CM_NET_NOT_MASTER;
      main_CloseRoundFigures(); /* the port's: before the round begins, the loaded game's first day's too */
      main_DayEndArrived(); /* the port's: the round's begin, here on every machine alike */
      break;
    case CMSYS_CLOCK:
      /* the original switched its clock update off around these writes, which its timer thread ran, and set the
         update's copy of the clock (ai_TimeCopyRec) too: both are gone (sv.c sv_SetClockOff) */
      ai_Clock.year = ((AITIME *)msg.sys.arg)->year;
      ai_Clock.sec = ((AITIME *)msg.sys.arg)->sec;
      ai_Clock.min = ((AITIME *)msg.sys.arg)->min;
      ai_Clock.hour = ((AITIME *)msg.sys.arg)->hour;
      break;
    case CMSYS_BUILDING_SCENE:
      cm_ShowBuildingScene(msg.sys.arg[CMSYS_SCENE_BLD], msg.sys.arg[CMSYS_SCENE_OBJ]);
      break;
    case CMSYS_SEED:
      util_Seed(msg.sys.arg[0]);
      break;
    case CMSYS_GAME_SEED:
      util_Seed(msg.sys.arg[0]);
      simrng_Seed(msg.sys.arg[0]);
      ahm_StartWalk();
      for (k = 0; k < INIT_RIVALS; k++)
        init_Rivals[k] = msg.sys.arg[CMSYS_SEED_RIVALS + k];
      break;
    case CMSYS_NET_PLAYER:
      ai_NetPlayer = msg.sys.arg[CMSYS_NET_PLAYER_INDEX];
      /* the port's: the game's flags are the host's, alike on every machine (the session's) */
      tp_SetupsOn = (msg.sys.arg[CMSYS_NET_PLAYER_FLAGS] & CM_GAME_TEST_SETUPS) != 0;
      netsum_ExactPositions = (msg.sys.arg[CMSYS_NET_PLAYER_FLAGS] & CM_GAME_EXACT_POSITIONS) != 0;
      break;
    case CMSYS_NUM_PLAYERS:
      ai_NumPlayers = *(unsigned char *)msg.sys.arg;
      break;
    case CMSYS_MISSION_PARTNER:
      if (ai_MissionPartner == -1) {
        k = msg.sys.arg[0];
        if (gm_FindChar(k) != 0) {
          ai_MissionPartner = k;
          break;
        }
      }
      ret = 2;
      break;
    case CMSYS_MISSION_MODE:
      ai_MissionMode = *(unsigned char *)msg.sys.arg;
      ai_nSeedMission = msg.sys.arg[CMSYS_MISSION_SEED];
      simrng_Seed(ai_nSeedMission); /* the port's: the host's seed, on every machine (simrng.zig) */
      ahm_StartWalk();
      for (k = 0; k < INIT_RIVALS; k++)
        init_Rivals[k] = msg.sys.arg[CMSYS_SEED_RIVALS + k];
      break;
    case CMSYS_MISSION_END: /* an older recording's: a mission's end is the player command mission_end */
      ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_REBUILD_HMAP:
      cm_RebuildTownGround();
      break;
    case CMSYS_BANNERS:
      sv_ColourBanners(msg.sys.arg[0]);
      break;
    case CMSYS_SAVE_REQUEST:
      /* the autosave's slot 0, the quicksave's 1 and the save window's 2 .. 15 (menu.c ai_SaveNameWindow); any
         other would name a file GILDE_SAVEGAME_<slot> that no window lists */
      if (msg.sys.arg[0] < 0 || msg.sys.arg[0] >= CM_SAVE_SLOTS) {
        netsum_Trace("save: slot %d refused", msg.sys.arg[0]);
        ret = CM_SLOT_REFUSED;
        break;
      }
      cm_RequestedSaveSlot = msg.sys.arg[0];
      i = 0;
      do
        cm_RequestedSaveName[i] = ((char *)&msg.sys.arg[1])[i];
      while (((char *)&msg.sys.arg[1])[i++] != 0 && i < 0x40);
      cm_RequestedSaveName[0x3f] = 0;
      cm_ReleaseSave();
      break;
    case CMSYS_SAVE_ACK:
      for (i = 0; i < 8; i++) {
        if (cm_SaveAcks[i][0] == -1) {
          cm_SaveAcks[i][0] = msg.sys.arg[CMSYS_SAVE_ACK_CHAR];
          cm_SaveAcks[i][1] = msg.sys.arg[CMSYS_SAVE_ACK_HASH];
          break;
        }
      }
      ai_NetSaveAcked(msg.sys.arg[CMSYS_SAVE_ACK_CHAR], (unsigned int)msg.sys.arg[CMSYS_SAVE_ACK_HASH]);
      break;
    case CMSYS_PARTY_NOTICE: /* an older recording's: the parties run shared, their scenes are no barrier */
      ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_SPEED:
      k = m->sys.arg[0];
      if (k >= 4)
        k = 4;
      cm_SpeedLevel = k;
      cm_SpeedTick = cm_SpeedTicks[k];
      sv_SetStatusText(txt_Ptrs[TXT_OPTIONEN_STUFEN_SPEED_IN_GAME + k]);
      ai_ApplyOptions();
      break;
    case CMSYS_PLAYER_LEFT:
      cm_LeftPlayerId = msg.sys.arg[CMSYS_PLAYER_LEFT_CHAR];
      /* the port's: the session's own for a lost connection names its player index only */
      if (cm_LeftPlayerId == CMSYS_PLAYER_LEFT_LOST && msg.sender < AI_HOME_SLOTS && ai_HomeChars[msg.sender] != -1)
        cm_LeftPlayerId = ai_HomeChars[msg.sender];
      ai_HomeLeft(msg.sender); /* the port's: its player index no home any more (aishared.h) */
      netsum_Trace("cm: player index %d left (character %d)", msg.sender, cm_LeftPlayerId);
      break;
    case CMSYS_ELECTION:
      hmt_SetPendingElection(msg.sys.arg[0]);
      break;
    case CMSYS_PARTY_POSTPONE: /* the port's */
      if (cm_ApplyPartyPostpone(&msg) != 0)
        ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_PARTY_END: /* an older recording's: every party ends in its shared run */
      ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_PARTY_ANSWER: /* the port's */
      if (cm_PartyAnswerArrived(msg.sys.arg) == 0)
        ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_FIGHT_READY: /* the port's: an older recording's, which the fight's shared start replaced */
      ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_FIGHT_PAUSE: /* the port's */
      if (cm_FightPauseArrived(msg.sys.arg) == 0)
        ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_RESYNC_CLOSE: /* the port's */
      desync_ResyncClose();
      break;
    case CMSYS_RESYNC: /* the port's */
      desync_ResyncStop();
      break;
    case CMSYS_SCENE_PAUSE: /* the port's */
      if (cm_ScenePauseArrived(msg.sys.arg) == 0)
        ret = CM_SLOT_REFUSED;
      break;
    case CMSYS_SYNC:
      /* the port's: the server answers each machine with its own sync alone, every one at the same turn's start; a
         sync carries no arguments, so its sequence number names the barrier */
      if (s != 0) {
        cm_SyncAnswered = m->seq;
        cm_SyncLate = 0;
        if (cm_DayBarrier != 0 && m->seq == cm_DayBarrier) {
          cm_DayBarrier = 0;
          cm_DayBarrierTurn();
        }
      }
      break;
    case CMSYS_SYNC_LATE: /* the port's */
      cm_SyncLate = (unsigned)msg.sys.arg[CMSYS_SYNC_LATE_INDEXES];
      netsum_Trace("sync: waits for the player indexes %x", cm_SyncLate);
      break;
    case CMSYS_DESYNC: /* the port's */
      cm_DesyncArrived(msg.sys.arg);
      break;
    case CMSYS_PLAYER_CMD: /* the port's: a player's command, run by every machine (pcmd.h) */
      ret = pcmd_Arrived(&msg.sys);
      /* the port's: a command may change what the player may do (a profession, as gm_SetJob marks it), so the
         panel's building permissions are recomputed (sv_HandleRightClick) */
      if (ret == CM_SLOT_DONE)
        ai_PermsDirty = 1;
      break;
    }
  }
  {
    char buf[0x80];

    sprintf(buf, "cm_ExSysMessage() type: %i", kind);
  }
  if (s != 0) {
    s->kind = 0;
    s->state = ret;
    s->ref = 0;
  }
  /* the port's: run in place (cm_RunHere) the slot's state comes from the result; the original returned 0 */
  return ret == CM_SLOT_REFUSED;
}

/* msg the whole system message */
static int cm_ApplyPartyPostpone(void *msg) { return cm_PartyPostponeArrived(((G17MSG *)msg)->sys.arg) == 0; }
/* 0x4c8de0, handler of type 0x21: kills the character the message names (its netId) with its mode
   (cm_SendKillCharacter), after stopping the event script it runs. The port's: he leaves his job in place
   (sv_SetJobHere), where the original's sv_MoveToGroup sent the job kind from every machine that ran it */

int cm_ExKillCharacter(G17MSG *m, G17STAT *s) { return cm_KillCharacter(&m->kill, s); }

static int cm_KillCharacter(G17KILLMSG *k, G17STAT *s) {
  int ok = 0;
  AICHAR *c;

  if (s != 0)
    s->state = CM_SLOT_REFUSED;
  c = gm_FindChar(k->netId);
  if (c != 0) {
    ok = 1;
    sv_SetJobHere(c->id, 0);
    if (AI_SCENE(c) != 0 && ch_Puppet(AI_SCENE(c))->scriptId != -1)
      evt_Stop(evt_FindById(ch_Puppet(AI_SCENE(c))->scriptId));
    gm_KillSpieler(c->id, k->mode);
  }
  if (s != 0 && ok)
    s->state = CM_SLOT_DONE;
  return 0;
}

static int cm_ApplyKillCharacter(void *msg) { return cm_KillCharacter(msg, 0); }
/* 0x4c8e70, handler of type 0x22, "cm_ExAddStraftat": stores the crime m->crime in a free slot of ai_Crimes under a
   new id (the server's when connected, else the next of ai_Ids.nextCrimeId; the port's: the next one on every machine
   alike, the counter is shared); a culprit of kind 6 counts mission event
   0x17; without a place the victim's building (residence, else workplace) is it; the culprit's grid cells around the
   place get an amount (ord_AddGridAmount); every job 0x18 about the culprit gets the evidence, its character told (with
   a state; the port's: on every machine, a he_Notice); the state 1, kind 6, the record; -1 when ai_Crimes is full */

int cm_ExAddStraftat(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyAddStraftat(&m->crime);

  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 6;
    s->ref = cm_HereRef;
  }
  return r;
}

/* the crime stored as the handler's comment says, its record the slot's value (cm_KeepValue); -1 when ai_Crimes is
   full */
static int cm_ApplyAddStraftat(void *crime) {
  const CRIME *cr = crime;
  char buf[0x200];
  CRIME *rec;
  AICHAR *c;
  AIBLD *b;
  HEEVENT *j;
  int slot, place;
  int x, y;
  D3VECTOR4 pos; /* the engine pads its vectors to 16 bytes */

  ai_Ids.nextCrimeId = ai_Ids.nextCrimeId + 1;
  slot = gv_FreeCrimeSlot();
  if (slot != -1) {
    c = gm_FindChar(cr->culprit);
    if (c != 0 && ai_IsHuman(c))
      ai_CountMissionEvent(c, 0x17);
    rec = &ai_Crimes[slot];
    *rec = *cr;
    rec->id = ai_Ids.nextCrimeId;
    sprintf(
        buf,
        "cm_ExAddStraftat(): Executed---- st_id = %i, taeter = %i, opfer = %i",
        ai_Ids.nextCrimeId, cr->culprit, cr->victim);
    place = cr->place;
    if (place == -1) {
      c = gm_FindChar(cr->victim);
      if (c != 0) {
        if (ai_BuildingOf(c->residence) != 0)
          place = ai_BuildingOf(c->residence)->id;
        else if (ai_BuildingOf(c->workplace) != 0)
          place = ai_BuildingOf(c->workplace)->id;
        else
          util_Seed(cr->seed);
      } else
        util_Seed(cr->seed);
    }
    ord_AddGridAmount(place, cr->law, &x, &y);
    gm_FindById(&b, 0, 0, place);
    if (b == 0)
      ord_RandomCellPoint(x, y, &pos.v);
    else if (AI_BLD_VIEW(b)->object != 0) {
      pos.x = AI_BLD_VIEW(b)->object->pos.x;
      pos.y = AI_BLD_VIEW(b)->object->pos.y;
      pos.z = AI_BLD_VIEW(b)->object->pos.z;
    }
    /* the port's: by the spyings' ids, the same on every machine, where the original walked its record slots: the
       news (he_Notice counts event ids) and the evidence's first refusal follow the walk */
    for (j = he_FindKindById(HE_SPIONAGE); j != 0; j = he_NextEvent()) {
      if (j->spying.victim == ai_Crimes[slot].culprit) {
        if (gv_AddEvidence(rec->id, ai_Chars[j->charId].netId) == 0)
          break;
        c = gm_FindChar(j->spying.victim);
        if (c != 0)
          ai_NotifyPlayerOfChar(c, &ai_Chars[j->charId]);
      }
    }
    cm_KeepValue(6, rec);
    return 0;
  }
  return -1;
}
/* 0x4c9090, handler of type 0x23: retires the crime the message names (cm_SendRetireCrime), force: even while it
   counts down; gv_RetireCrime's result 1 / 2 / 3 (it stays / is handed over / no such record) is returned as is */

int cm_ExRetireCrime(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyRetireCrime(&m->retireCrime);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

static int cm_ApplyRetireCrime(void *msg) {
  const G17RETIRECRIMEMSG *c = msg;

  switch (gv_RetireCrime(c->id, c->force)) {
  case 1:
    return 1;
  case 2:
    return 2;
  case 3:
    return 3;
  }
  return 0;
}
/* 0x4c90d0, message 0x24: stores the proof pair (the crime id, the character's netId) in ai_Evidence */

int cm_ExProofExecuted(G17MSG *m, G17STAT *s) {
  cm_ApplyProofExecuted(&m->proof);
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}

static int cm_ApplyProofExecuted(const G17PROOFMSG *p) {
  int i;

  i = gv_EvidenceSlot(p->netId, p->id);
  if (i > -1) {
    ai_Evidence[i].holder = p->netId;
    ai_Evidence[i].crime = p->id;
  }
  return 0;
}
/* 0x4c9110, message 0x25: drops the proof pair (the crime id, the character's netId) from ai_Evidence */

int cm_ExDropEvidence(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyDropEvidence(&m->dropEvidence);

  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1: no such pair */
static int cm_ApplyDropEvidence(const G17DROPEVIDENCEMSG *d) {
  int i;

  for (i = 0; i < 0x800; i++) {
    if (ai_Evidence[i].holder == d->netId && ai_Evidence[i].crime == d->id) {
      ai_Evidence[i].holder = -1;
      ai_Evidence[i].crime = -1;
      return 0;
    }
  }
  return 1;
}
/* 0x4c9170, handler of type 0x26, "cm_ExMemberState" (0x4c4f50's, no sender in the port): the joined long message
   (a CMMEMBERSTATE) becomes the member state of m->cut.memberId when it belongs to the current fight; 1
   when the player has no record */

int cm_ExMemberState(G17MSG *m, G17STAT *s) {
  char buf[0x100];
  int i;

  for (i = 0; i < 16; i++) {
    if (cm_MemberStates[i].memberId == m->cut.memberId) {
      if (cm_RunningParty != 0 && cm_RunningParty->id == m->cut.fightId) {
        memcpy(&cm_MemberStates[i], cm_LongMessage_arr, sizeof(CMMEMBERSTATE));
        cm_MemberStates[i].textShown = 0;
        sprintf(buf,
                "cm_ExMemberState: PlayerId:%i Valid:%i  Ready:%i  Time:%lu",
                cm_MemberStates[i].memberId, cm_MemberStates[i].valid,
                cm_MemberStates[i].ready, d3_Time);
      }
      break;
    }
  }
  if (i >= 16) {
    if (cm_RunningParty != 0 && cm_RunningParty->id == m->cut.fightId)
      sprintf(buf,
              "cm_ExMemberState(): io-buffer has not been written, because "
              "player not found (player id %i)",
              m->cut.memberId);
    return 1;
  }
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 8;
    s->ref = &cm_MemberStates[i];
  }
  return 0;
}
/* 0x4c9280, message 0x27: adds the joined party record (cm_LongMessage_arr, a CMPARTY) as a new scene party, with the
   party id and the random seed the message carries. The port's: the next party id of every machine's own counter and
   a seed drawn by the handler (cm_DrawSeed), as the object ids and the creations' seeds (B2): the original's clients
   took both from the message, where its server wrote them, and the port's server relays it as sent. With every
   party record in use no party is made and the message refused; the original went on to read the missing record */

int cm_ExNewParty(G17MSG *m, G17STAT *s) { return cm_NewParty(cm_LongMessage_arr, &m->newParty, s); }

/* the party of the long message text, d its message's seed */
static int cm_NewParty(const unsigned char *text, CMNEWPARTYMSG *d, G17STAT *s) {
  char buf[sizeof(CMPARTY)];
  CMPARTY *o;
  int ret = 0;

  memcpy(buf, text, sizeof(buf));
  d->seed = cm_DrawSeed();
  o = cm_AllocParty(buf);
  if (o != 0) {
    if (ai_GameFlags & GAME_NETWORK)
      o->flags |= 0x80;
    o->seed = d->seed;
    if (s != 0) {
      s->state = CM_SLOT_DONE;
      cm_SetSlotValue(s, CM_SLOT_PARTY, o);
    } else
      cm_KeepValue(CM_SLOT_PARTY, o); /* made in place (cm_RunHere): the slot's value, as the echo's */
    if (o->kind == 5 && (int)ai_Chars[ai_PlayerId].netId != o->members[0] && !(ai_GameFlags & GAME_NETWORK))
      o->flags &= 0x7f;
  } else
    ret = 1;
  ai_Ids.nextPartyId++;
  return ret;
}

static int cm_ApplyNewParty(void *arg) {
  CMHERETEXT *t = arg;

  return cm_NewParty(t->text, &t->m->newParty, 0);
}
/* the handler of the numbers that nothing sends, kept so that no other shifts: the original's cutscene alloc 0x28
   (0x4c9340), party member 0x29 (0x4c93b0) and fighter's damage 0x52 (0x4cc330); refused */

int cm_ExRefused(G17MSG *m, G17STAT *s) {
  (void)m;
  if (s != 0)
    s->state = CM_SLOT_REFUSED;
  return 1;
}
/* 0x4c9400, message 0x2a: removes the member netId (data[4]) from the scene party data[0] */

int cm_ExLeaveParty(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyLeaveParty(&m->leaveParty);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

static int cm_ApplyLeaveParty(void *msg) {
  G17PARTYMSG *l = msg;

  if (cm_PartyById(l->partyId) == 0)
    return 1;
  if (cm_RemovePartyMember(l->partyId, l->member) == 0)
    return 1;
  return 0;
}
/* 0x4c9450, handler of type 0x2b: removes from the holder data[0] (gm_FindById: a building, a character or an
   object) the entry m->remove.entry (gm_RemoveOwned) - from a building's object list, or with an objId from the
   list of its object of that id; -2 when the building has no such object, -1 when the holder is unknown, else
   gm_RemoveOwned's non-0 result; 0 and the state 1 when removed (the state 2 before) */

int cm_ExRemoveOwned(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0)
    s->state = CM_SLOT_REFUSED;
  r = cm_ApplyRemoveOwned(&m->remove);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the entry removed; -1, -2 or gm_RemoveOwned's result as the handler returns */
static int cm_ApplyRemoveOwned(void *msg) {
  const G17REMOVEMSG *v = msg;
  AIBLD *bld;
  AIOBJ *obj;
  AICHAR *chr;
  int r;

  gm_FindById(&bld, &obj, &chr, v->holder);
  if (bld != 0) {
    if (v->objId == -1)
      r = gm_RemoveOwned(&AI_BLD_OBJECTS(bld), v->entry);
    else {
      obj = gm_Query(AI_BLD_OBJECTS(bld), 2, 6, 1, v->objId);
      if (obj != 0)
        r = gm_RemoveOwned(&AI_OBJ_LINKS(obj)->list, v->entry);
      else
        return -2;
    }
    if (r != 0)
      return r;
  } else if (chr != 0) {
    r = gm_RemoveOwned(&AI_CHAR_OBJECTS(chr), v->entry);
    if (r != 0)
      return r;
  } else if (obj != 0) {
    r = gm_RemoveOwned(&AI_OBJ_LINKS(obj)->list, v->entry);
    if (r != 0)
      return r;
  } else
    return -1;
  return 0;
}
/* 0x4c9520, handler of type 0x2c: sets the plant m->plant at its cell of the building's vegetation map (in the
   building's scene, veg_SetPlant) when the type fits there (with fall always), stamping the building and the
   fallId; with fall a plant already felled by another (fallId != -1) refuses (1); without fall and with a fallId
   the plant felled with that id is put back (its object rebuilt, fallId -1). The state 1 (2: nothing set), kind
   5, the plant */

int cm_ExSetPlant(G17MSG *m, G17STAT *s) { return cm_PlacePlant(&m->plant, s); }

/* the plant set as the handler says, its slot s (0 in place: no value, as without a slot) */
static int cm_PlacePlant(G17PLANTMSG *pl, G17STAT *s) {
  char r = 2;
  int fits = 0;
  int save = d3_CurrentScene;
  PLANT *o = 0;
  AIBLD *b;
  G15TREE *t;

  b = gm_BuildQuery(1, 1, pl->bldId);
  if (b != 0) {
    t = veg_FindType(pl->type);
    if (t != 0 && pl->fall == 0) {
      if (veg_Fits(veg_Plants(b), pl->x, pl->z, t->size) != 0)
        fits = 1;
    } else
      fits = 1;
    if (pl->fall != 0) {
      o = veg_FindPlantAt(veg_Plants(b), pl->x, pl->z);
      if (o != 0 && o->fallId != -1)
        return 1;
    } else if (pl->fallId != -1) {
      o = veg_FindPlantAt(veg_Plants(b), pl->x, pl->z);
      if (o != 0 && o->fallId == pl->fallId) {
        d3if_SelectScene(
            init_BuildingUniverse[(unsigned char)ai_BldProtos[b->type].kind], 1);
        d3if_Delete(*veg_Model(o));
        *veg_Model(o) = 0;
        veg_LoadModel(o, 0);
        o->fallId = -1;
        d3if_SelectScene(save, 1);
      }
      if (s != 0) {
        s->ref = o;
        s->state = CM_SLOT_DONE;
        s->kind = 5;
      }
      return 0;
    }
    if (fits != 0) {
      d3if_SelectScene(
          init_BuildingUniverse[(unsigned char)ai_BldProtos[b->type].kind], 1);
      o = veg_SetPlant(veg_Plants(b), pl->x, pl->z, pl->type,
                       pl->fall);
      d3if_SelectScene(save, 1);
    }
    if (o != 0) {
      r = 1;
      if (pl->fall != 0)
        o->fallId = pl->fallId;
    }
  }
  if (s != 0) {
    s->state = r;
    s->kind = 5;
    s->ref = o;
  }
  return 0;
}

static int cm_ApplySetPlant(void *msg) { return cm_PlacePlant(msg, 0); }
/* 0x4c9740, message 0x2d: creates the church's sermon object (kind 0x1b5) in the building owner (data[4], resolved
   by cm_ResolveId), copies the sermon settings (data[8], AISERMON) into it and sets it 0x40 percent full */

int cm_ExCreateSermon(G17MSG *m, G17STAT *s) {
  AIOBJ *o;
  int r = cm_CreateSermon(&m->obj, &o);

  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    cm_SetSlotValue(s, CM_SLOT_OBJECT, o);
  }
  return r;
}

/* in place the slot gets no value, as the handler gave it none without s */
static int cm_ApplyCreateSermon(void *msg) {
  AIOBJ *o;

  return cm_CreateSermon(msg, &o);
}

/* the sermon object made at *made; 1: none made */
static int cm_CreateSermon(G17OBJMSG *g, AIOBJ **made) {
  AIOBJ *o;
  int k;

  k = cm_ResolveId(g->owner);
  g->owner = k;
  o = gm_CreateObject(k, ob_THEMA_PREDIGT, 1);
  if (o == 0)
    return 1;
  cm_LastObjectId = o->objId;
  o->fill = 0x40;
  o->sermon = g->value.sermon;
  o->sermon.enabled = 0;
  *made = o;
  return 0;
}
/* 0x4c97c0, message 0x2e: the character sp_<netId> (data[0]) gets the action 0x2d to walk to the cell (x, z) in the
   scene (data[4], data[8], data[0xc]) */

int cm_ExChrWalkTo(G17MSG *m, G17STAT *s) { return cm_ChrWalkTo(&m->walk, s); }

/* its slot s refused only where the body is found; in place s is 0 and the slot done */
static int cm_ChrWalkTo(G17WALKMSG *w, G17STAT *s) {
  char buf[0x80];
  CHARACTER *p;

  sprintf(buf, "sp_%i", w->netId);
  p = ch_FindByName(buf);
  if (p != 0) {
    /* the port's: the key back to this machine's slot; a scene it never reserved (-1) drops the walk
       (ch_InsertAction), as one not loaded here */
    ch_AddAction(p, 0x2d, w->x, w->z, init_SceneSlot(w->scene));
    if (s != 0) {
      s->state = CM_SLOT_REFUSED;
      s->kind = 0;
      s->ref = 0;
    }
  }
  return 0;
}

static int cm_ApplyChrWalkTo(void *msg) { return cm_ChrWalkTo(msg, 0); }
/* 0x4c9830, handler of message 0x2f (cm_RequestChrMove): the character "sp_<netId>" walks to the object `name`
   (objId: the object instance, -1: none) of the building bldId and sits down, or gets the action 0x39 */

int cm_ExChrWalkToDummy(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrWalkToDummy(&m->place);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrWalkToDummy(void *msg) {
  G17CHRPLACEMSG *pl = msg;
  char buf[0x80];
  CHARACTER *p;
  D3OBJECT *o;
  int i = 0;
  AIOBJ *obj = 0;
  AIBLD *b = 0;
  int save;

  sprintf(buf, "sp_%i", pl->netId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  if (pl->objId != -1)
    obj = gm_FindObjectInst(pl->objId);
  else
    b = gm_FindBuildingById(pl->bldId);
  save = d3_CurrentScene;
  if (pl->objId != -1)
    i = init_ObjectSceneUniverse(obj);
  else if (pl->bldId != -1)
    i = init_BuildingSceneUniverse(b);
  else
    i = 0;
  if (i == -1)
    return 2;
  /* the port's: in a building the shared result is the body's spot there (ch.c ch_SendToSpot), the walk each
     machine's presentation; the result is the one of the machines that have not loaded the scene */
  if (ch_IsInterior(i) && !ch_Flag(p, CH_FIGHT_BODY)) {
    ch_SendToSpot(p, i, pl->name);
    return 3;
  }
  if (d3_Scenes_afa5[i].dirty != 0)
    return 3;
  if (pl->name[0] != 0) {
    d3if_SelectScene(i, 1);
    o = d3_FindObject(0, 0x160, 0, pl->name);
    d3if_SelectScene(save, 1);
    if (o != 0) {
      ch_StandUp(p, "sitzend/aufstehen");
      ch_WalkToObject(p, o);
    }
  } else {
    o = 0;
    ch_StandUp(p, "sitzend/aufstehen");
    ch_AddAction(p, 0x39, i);
  }
  if (pl->name[0] != 0 && o == 0)
    return 4;
  return 0;
}
/* 0x4c99b0, handler of message 0x30 (cm_RequestChrMoveToUniverse): the character "sp_<netId>" is sent to the
   building bldId / room objId with the action 0x33 (a move to the object `name`, or to the building's door) */

int cm_ExChrMoveToUniverse(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrMoveToUniverse(&m->place);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrMoveToUniverse(void *msg) {
  G17CHRPLACEMSG *pl = msg;
  char buf[0x80];
  CHARACTER *p;
  AIBLD *b = 0;
  AIOBJ *q = 0;
  CHACTION *r;
  AICHAR *c;
  D3OBJECT *o;
  int x = -1;
  int k, v, save;

  sprintf(buf, "sp_%i", pl->netId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  if (pl->bldId != -1) {
    b = gm_BuildQuery(1, 1, pl->bldId);
    if (b == 0)
      return 2;
  }
  if (pl->objId != -1) {
    q = gm_Query(AI_BLD_OBJECTS(b), 1, 1, pl->objId);
    if (q == 0)
      return 3;
  }
  if (q != 0 && q->proto != ob_AUSSEN_RAUM)
    k = init_ObjectSceneUniverse(q);
  else if (b != 0 && gm_IsCountrySite(b) != 0) {
    k = init_BuildingSceneUniverse(b);
    q = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
  } else
    k = 0;
  if (k >= 0) {
    v = -1;
    if (q != 0)
      v = q->objId;
    if (b != 0)
      x = b->id;
    if (k != 0) {
      c = gm_FindChar(pl->netId);
      if (c != 0)
        gm_SelectModelVariant(c);
    }
    ch_AddAction(p, 0x38, 0);
    if (k != 0) {
      r = ch_AddAction(p, 0x33, k, x, v);
      if (r != 0)
        strcpy(r->move.spot, pl->name);
    } else if (AI_BLD_VIEW(b)->object != 0) {
      r = ch_AddAction(p, 0x33, 0, -1, -1);
      if (r != 0) {
        save = d3_CurrentScene;
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        o = d3_FindObject(AI_BLD_VIEW(b)->object, 0x100, 0, pl->name);
        if (o != 0) {
          d3_PointToWorld(o, &o->pos, d3_WorldVec(&r->move.pos));
          r->move.hasPos = 1;
        } else
          strcpy(r->move.spot, pl->name);
        d3if_SelectScene(save, 1);
      }
    }
    ch_AddAction(p, 0x38, 1);
  }
  return 0;
}
/* 0x4c9c10, handler of message 0x31 (cm_SendChrStop): stops the actions of the character "sp_<charId>" */

int cm_ExChrStop(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrStop(&m->stop);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrStop(void *msg) {
  G17CHARIDMSG *st = msg;
  char buf[0x80];
  CHARACTER *p;

  sprintf(buf, "sp_%i", st->charId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 2;
  ch_StopActions(p);
  return 0;
}
/* 0x4c9c80, handler of message 0x32: puts the character "sp_<charId>" at the position pos */

int cm_ExChrSetPos(G17MSG *m, G17STAT *s) {
  char buf[0x80];
  CHARACTER *p;
  CMPOSMSG *d;

  d = &m->chrPos;
  sprintf(buf, "sp_%i", d->charId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  ch_SetPos(p, &d->pos, 1);
  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}
/* 0x4c9d00, handler of message 0x33 (cm_SendCartState): the cart "sp_<cartId>" gets the action 0x38 with state */

int cm_ExCartState(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyCartState(&m->cart);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* 1: no such cart body */
static int cm_ApplyCartState(void *msg) {
  const G17CARTSTATEMSG *c = msg;
  char buf[0x80];
  CHARACTER *p;

  sprintf(buf, "sp_%i", c->cartId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  ch_AddAction(p, 0x38, c->state);
  return 0;
}
/* 0x4c9d80, handler of message 0x34 (cm_SendPlaceOnStage): places the character charId on the stage of the
   building bldId / room objId (gm_PlaceOnStage) */

int cm_ExPlaceOnStage(G17MSG *m, G17STAT *s) { return cm_PlaceOnStage(&m->stage, s); }

/* its slot s holds the body placed; in place s is 0 and the slot has no value, as the message had none */
static int cm_PlaceOnStage(G17STAGEMSG *st, G17STAT *s) {
  CHARACTER *o;

  o = gm_PlaceOnStage(st->charId, st->bldId, st->objId, 0, 0);
  if (o == 0)
    return 1;
  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 7;
    s->ref = o;
  }
  return 0;
}

static int cm_ApplyPlaceOnStage(void *msg) { return cm_PlaceOnStage(msg, 0); }

/* 0x4c9dc0, handler of message 0x35 ("cm_ExChrGotoBuilding"): sends the character "sp_<charId>" from the building
   it is in (group) to the building bldId and its room objId, queueing the actions on the way: out of a home
   building through the gate of its room (ch_UseGate) and its transporter, out of another building through its
   door ("dummy_EINGANG"), a walk (0x2d) to the door ("dummy_TUER") of the target, the scene change 0x33 between
   two 0x38 actions, then the room's gate or the sit-down 0x39. Each action gets the message's reason. */
int cm_ExChrGotoBuilding(G17MSG *m, G17STAT *s) { return cm_ChrGotoBuilding(&m->go, s); }

/* its slot s holds the body where the whole walk is queued; in place s is 0 and the slot has no value */
static int cm_ChrGotoBuilding(G17GOTOMSG *go, G17STAT *s) {
  char buf[0x80];
  char gate[0x80];
  D3VECTOR4
  v; /* the engine's padded vector (the original's frame holds 16 bytes) */
  int x, z;
  float y;
  CHARACTER *p;
  AIBLD *from, *to, *cb;
  AIOBJ *q, *q2;
  D3OBJECT *o;
  CHACTION *r;
  D3SM *hm;
  int save, scene, k, i;
  const AIOBJPROTO *g;

  cb = 0;
  o = 0;
  sprintf(buf, "sp_%i", go->charId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  from = gm_BuildQuery(1, 0, gb_TRANSPORT_STADT);
  if (go->bldId != -1) {
    to = gm_BuildQuery(1, 1, go->bldId);
    if (to == 0)
      return 1;
  } else if (go->bldId == -1)
    to = from;
  if (p->group != -1)
    cb = gm_BuildQuery(1, 1, p->group);
  save = d3_CurrentScene;
  if (cb == 0 || gm_IsCountrySite(cb) == 0) {
    if (p->group != from->id && p->group != -1) {
      scene = d3t_SceneIndex(ch_Scene(p));
      if (scene < 0)
        return 0;
      d3if_SelectScene(scene, 1);
      ch_StandUp(p, "sitzend/aufstehen");
      o = d3_FindObject(0, 0x100, 0, "dummy_EINGANG");
      if (o != 0) {
        hm = d3_Scenes_afa5[scene].hmap;
        d3_PointToWorld(o, &o->pos, &v.v);
        if (d3_GetHeightAt(hm, &v.v, &x, &z, &y) != 0) {
          r = ch_AddAction(p, 0x2d, x, z, scene);
        }
      }
      ch_AddAction(p, 0x38, 0);
      r = ch_AddAction(p, 0x33, 0, -1, -1);
      ch_AddAction(p, 0x38, 1);
      if (r != 0) {
        strcpy(r->move.spot, "dummy_TUER");
        if (cb != 0) {
          o = d3_FindObject(AI_BLD_VIEW(cb)->object, 0x100, 0, "dummy_TUER");
          if (o != 0)
            d3_PointToWorld(o, &o->pos, &v.v);
          else if (AI_BLD_VIEW(cb)->object != 0)
            d3_PointToWorld(AI_BLD_VIEW(cb)->object, &AI_BLD_VIEW(cb)->object->pos, &v.v);
          else
            err_Message("cm_ExChrGotoBuilding(): start->D3Object is NULL!");
          r->move.hasPos = 1;
          r->move.pos.x = v.x;
          r->move.pos.y = v.y;
          r->move.pos.z = v.z;
        }
      }
    }
  } else {
    scene = d3t_SceneIndex(ch_Scene(p));
    d3if_SelectScene(scene, 1);
    if (scene < 0)
      return 0;
    if (p->scriptGroup != -1) {
      q = gm_Query(AI_BLD_OBJECTS(cb), 1, 1, p->scriptGroup);
      if (q != 0 && q->proto != ob_AUSSEN_RAUM) {
        g = &ai_ObjProtos[q->proto];
        sprintf(gate, "dummy_gate_ob_%s", gm_UpperName(g->name));
        q2 = gm_Query(AI_BLD_OBJECTS(cb), 1, 0, ob_AUSSEN_RAUM);
        k = init_BuildingSceneUniverse(cb);
        if (k >= 0 && q2 != 0) {
          ch_StandUp(p, "sitzend/aufstehen");
          r = ch_UseGate(p, gate, "dummy_gate_ob_AUSSEN_RAUM", k, cb->id,
                         q2->objId);
        }
      }
    }
    if (to->id != cb->id) {
      k = init_BuildingSceneUniverse(cb);
      if (k < 0)
        return 0;
      d3if_SelectScene(k, 1);
      o = d3_FindObject(0, 0x100, 0, "dummy_TRANSPORTER_ENTRY");
      if (o != 0) {
        hm = d3_Scenes_afa5[k].hmap;
        d3_PointToWorld(o, &o->pos, &v.v);
        if (d3_GetHeightAt(hm, &v.v, &x, &z, &y) != 0) {
          r = ch_AddAction(p, 0x2d, x, z, k);
        }
      }
      ch_AddAction(p, 0x38, 0);
      r = ch_AddAction(p, 0x33, 0, -1, -1);
      ch_AddAction(p, 0x38, 1);
      if (r == 0) {
        d3if_SelectScene(save, 1);
        return 1;
      }
      if (AI_BLD_VIEW(cb)->object != 0) {
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        o = d3_FindObject(AI_BLD_VIEW(cb)->object, 0x100, 0, "dummy_TUER");
        if (o == 0)
          o = d3_FindObjectNoCase(AI_BLD_VIEW(to)->object, 0x100, 0, "dummy_TUER");
        if (o != 0)
          d3_PointToWorld(o, &o->pos, &v.v);
        else
          d3_PointToWorld(AI_BLD_VIEW(cb)->object, &AI_BLD_VIEW(cb)->object->pos, &v.v);
        r->move.pos.x = v.x;
        r->move.pos.y = v.y;
        r->move.pos.z = v.z;
        r->move.hasPos = 1;
      }
    }
  }
  if (gm_IsCountrySite(to) == 0) {
    d3if_SelectScene(D3_DEFAULT_SCENE, 1);
    if (go->text[0] != 0)
      o = d3_FindObject(0, 0x100, 0, go->text);
    else if (AI_BLD_VIEW(to)->object != 0) {
      if (ch_Puppet(p)->transport != 0)
        o = he_SharedTransporter(AI_BLD_VIEW(to)->object);
      else {
        o = d3_FindObject(AI_BLD_VIEW(to)->object, 0x100, 0, "dummy_TUER");
        if (o == 0)
          o = d3_FindObjectNoCase(AI_BLD_VIEW(to)->object, 0x100, 0, "dummy_TUER");
      }
      if (o == 0)
        o = AI_BLD_VIEW(to)->object;
    }
    if (o != 0) {
      hm = d3_Scenes_afa5[0].hmap;
      d3_PointToWorld(o, &o->pos, &v.v);
      if (d3_GetHeightAt(hm, &v.v, &x, &z, &y) != 0) {
        r = ch_AddAction(p, 0x2d, x, z, 0);
      }
    }
    if (go->noObject == 0) {
      if (go->objId != -1)
        i = init_ObjectSceneUniverse(gm_Query(AI_BLD_OBJECTS(to), 1, 1, go->objId));
      else
        i = 0;
      if (i >= 0) {
        if (go->objId == -1)
          err_Message("cm_ExChrGotoBuilding(): invalid room-id (cm_ID_NONE)");
        else if (gm_Query(AI_BLD_OBJECTS(to), 1, 1, go->objId) == 0)
          err_Message("cm_ExChrGotoBuilding(): invalid room-id (raum==NULL)");
        ch_AddAction(p, 0x38, 0);
        r = ch_AddAction(p, 0x33, i, to->id, go->objId);
        ch_AddAction(p, 0x38, 1);
      } else
        err_Message("cm_ExChrGotoBuilding(): Could not find universe...");
      r = ch_AddAction(p, 0x39, i);
    }
  } else {
    if (to->id != p->group) {
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      o = d3_FindObject(AI_BLD_VIEW(to)->object, 0x100, 0, "dummy_TUER");
      if (o == 0)
        o = d3_FindObjectNoCase(AI_BLD_VIEW(to)->object, 0x100, 0, "dummy_TUER");
      if (o != 0) {
        hm = d3_Scenes_afa5[0].hmap;
        d3_PointToWorld(o, &o->pos, &v.v);
        if (d3_GetHeightAt(hm, &v.v, &x, &z, &y) != 0) {
          r = ch_AddAction(p, 0x2d, x, z, 0);
        }
      }
    }
    if (go->noObject == 0) {
      q = gm_Query(AI_BLD_OBJECTS(to), 1, 1, go->objId);
      if (q == 0)
        q = gm_Query(AI_BLD_OBJECTS(to), 1, 0, ob_AUSSEN_RAUM);
      if (q == 0) {
        i = init_BuildingSceneUniverse(to);
        if (i >= 0) {
          ch_AddAction(p, 0x38, 0);
          r = ch_AddAction(p, 0x33, i, to->id, -1);
          if (r != 0) {
            strcpy(r->move.spot, "dummy_TRANSPORTER");
          }
          ch_AddAction(p, 0x38, 1);
        }
      } else if (q->proto == ob_AUSSEN_RAUM) {
        if (to->id != p->group) {
          k = init_BuildingSceneUniverse(to);
          if (k < 0)
            return 0;
          ch_AddAction(p, 0x38, 0);
          r = ch_AddAction(p, 0x33, k, to->id, q->objId);
          if (r != 0) {
            strcpy(r->move.spot, "dummy_TRANSPORTER_ENTRY");
          }
          ch_AddAction(p, 0x38, 1);
          d3if_SelectScene(k, 1);
          if (ch_Puppet(p)->transport != 0)
            o = d3_FindObject(0, 0x100, 0, "dummy_TRANSPORTER");
          else
            o = d3_FindObject(0, 0x100, 0, "dummy_EINGANG");
          if (o != 0) {
            hm = d3_Scenes_afa5[k].hmap;
            d3_PointToWorld(o, &o->pos, &v.v);
            if (d3_GetHeightAt(hm, &v.v, &x, &z, &y) != 0) {
              r = ch_AddAction(p, 0x2d, x, z, k);
            }
          }
        }
      } else {
        i = init_ObjectSceneUniverse(q);
        g = &ai_ObjProtos[q->proto];
        sprintf(gate, "dummy_gate_ob_%s", gm_UpperName(g->name));
        if (cb != 0) {
          r = ch_UseGate(p, "dummy_EINGANG", gate, i, cb->id, q->objId);
        }
      }
    }
  }
  d3if_SelectScene(save, 1);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 7;
    s->ref = p;
  }
  return 0;
}

static int cm_ApplyChrGotoBuilding(void *msg) { return cm_ChrGotoBuilding(msg, 0); }
/* 0x4ca8a0, handler of message 0x36 (cm_SendChrUseGates): the character "sp_<charId>" goes from the room it is in
   (scriptGroup, else the building's main room 0xfd) through the gates "dummy_gate_ob_<goods name>" to the room objId
   of building bldId, through "dummy_gate_ob_AUSSEN_RAUM" when that is the main room */
int cm_ExChrUseGates(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrUseGates(&m->gate);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrUseGates(void *msg) {
  G17GATEMSG *gt = msg;
  char buf[0x80];
  char gate[0x80];
  char gate2[0x80];
  CHARACTER *p;
  AIBLD *b;
  AIOBJ *q, *r;
  const AIOBJPROTO *g;
  int k;

  sprintf(buf, "sp_%i", gt->charId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 1;
  b = gm_BuildQuery(1, 1, gt->bldId);
  q = gm_Query(AI_BLD_OBJECTS(b), 1, 1, gt->objId);
  if (p->scriptGroup != -1)
    r = gm_Query(AI_BLD_OBJECTS(b), 1, 1, p->scriptGroup);
  else
    r = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_AUSSEN_RAUM);
  if (q->proto == ob_AUSSEN_RAUM) {
    k = init_BuildingSceneUniverse(b);
    sprintf(gate2, "dummy_gate_ob_AUSSEN_RAUM");
  } else {
    g = &ai_ObjProtos[q->proto];
    k = init_ObjectSceneUniverse(q);
    sprintf(gate2, "dummy_gate_ob_%s", gm_UpperName(g->name));
  }
  g = &ai_ObjProtos[r->proto];
  sprintf(gate, "dummy_gate_ob_%s", gm_UpperName(g->name));
  if (k >= 0)
    ch_UseGate(p, gate, gate2, k, b->id, q->objId);
  return 0;
}
/* 0x4caa20, handler of message 0x37 (cm_SendChrAnim): queues the animation name on the character "sp_<charId>"
   count times */

int cm_ExChrAnim(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrAnim(&m->anim);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrAnim(void *msg) {
  G17ANIMMSG *a = msg;
  char buf[0x80];
  CHARACTER *p;

  sprintf(buf, "sp_%i", a->charId);
  p = ch_FindByName(buf);
  if (p == 0)
    return 2;
  ch_QueueAnim(p, a->name, a->count);
  return 0;
}
/* 0x4caaa0, handler of message 0x38 (cm_SendOwnership): hands the building bldId to the owner ownerId with the
   master masterId (gm_AssignBuilding). An id of -1 passes the checks as no character: the port hands
   gm_AssignBuilding AI_NO_CHAR for it, which for the owner keeps the owner and sets the master only (he_RunBuyBuilding
   sends -1 when the building's owner is not its master); the decompiled body read the id through the null */

int cm_ExOwnership(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyOwnership(&m->owner);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* 1 or 2 when the building or a character is unknown */
static int cm_ApplyOwnership(void *msg) {
  const G17OWNERMSG *o = msg;
  AIBLD *b;
  AICHAR *c1, *c2;

  b = gm_BuildQuery(1, 1, o->bldId);
  if (b == 0)
    return 1;
  c1 = gm_FindChar(o->ownerId);
  if (c1 == 0 && o->ownerId != -1)
    return 1;
  c2 = gm_FindChar(o->masterId);
  if (c2 == 0 && o->masterId != -1)
    return 2;
  gm_AssignBuilding(b, c2 != 0 ? c2->id : AI_NO_CHAR, c1 != 0 ? c1->id : AI_NO_CHAR);
  return 0;
}
/* 0x4cab40, handler of message 0x39 (cm_SendBoss): the building bldId becomes the home (residence) of the character
   charId (-1: none); a home building (AIBLDPROTO.kind 1) counts its residents up to the capacity of its ord kind record
   (fails when full), the former home counts one down */
int cm_ExSetHome(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplySetHome(&m->home);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* 1 when the building or the character is unknown or the home is full */
static int cm_ApplySetHome(void *msg) {
  const G17HOMEMSG *h = msg;
  ORDKIND kind;
  AIBLD *b, *o;
  AICHAR *c;

  b = gm_BuildQuery(1, 1, h->bldId);
  if (b == 0)
    return 1;
  c = gm_FindChar(h->charId);
  if (c == 0 && h->charId != -1)
    return 1;
  if (ai_BldProtos[b->type].kind == gt_PERSONALWOHNUNG) {
    ord_GetKindRecord(b->type, &kind);
    if (b->residents >= kind.residents)
      return 1;
    b->residents++;
  }
  o = ai_BuildingOf(c->residence);
  if (o != 0) {
    if (ai_BldProtos[o->type].kind == gt_PERSONALWOHNUNG && o->residents > 0)
      o->residents--;
  }
  c->residence = ai_BuildingRef(b);
  return 0;
}
/* 0x4cac40, handler of message 0x3a ("cm_ExGebUpgrade"): the building bldId goes one level up (its type is the next of
   its line, refused at the line's maxLevel) and half way to a level of 100; capacities and stock follow its new type,
   a graveyard grows. Its model "<data>gebaeude/" "*gb_<NAME>[_A.._C].ogr" (_A / _B by the owner's sex for type 0x21)
   is loaded in the town scene and replaces the old object at its place and heading, with the upgrade effect
   script, the hooks, banners, the season's textures, torches, lights and a restarted chimney smoke. */
int cm_ExGebUpgrade(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyGebUpgrade(&m->upgrade);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* 1 when the building is unknown or at its highest level */
static int cm_ApplyGebUpgrade(void *msg) {
  const G17UPGRADEMSG *u = msg;
  char name[0x80];
  char path[0x104];
  char found[0x100];
  D3VECTOR4 v;
  D3VECTOR rot;
  D3VECTOR dir;
  AIBLD *b;
  const AIBLDPROTO *t;
  D3OBJECT *o;
  EVTSCRIPT *sc;
  int i, save, season, size;

  b = gm_BuildQuery(1, 1, u->bldId);
  if (b == 0)
    return 1;
  t = &ai_BldProtos[b->type];
  if (t->level >= t->maxLevel) {
    err_Message("cm_ExSetGebUpgrade(): already highest level");
    return 1;
  }
  b->type++;
  b->condition = b->condition + (100 - b->condition) / 2;
  gm_SetCapacities(b);
  gm_StockBuildingObjects(b);
  if (t->kind == gt_FRIEDHOF)
    gv_GrowGraveyard(b);
  strcpy(name, "gb_");
  strcat(name, ai_BldProtos[b->type].name);
  strupr(name + 2);
  for (i = 0; i < 4; i++) {
    if (t->kind == gt_STATUE) {
      if (ai_Chars[b->owner].sex == 1)
        sprintf(path, "%sgebaeude/*%s_A.ogr", ai_aDataPathname, name);
      else
        sprintf(path, "%sgebaeude/*%s_B.ogr", ai_aDataPathname, name);
    } else if (i != 0)
      sprintf(path, "%sgebaeude/*%s_%c.ogr", ai_aDataPathname, name,
              (char)(i + 0x40));
    else
      sprintf(path, "%sgebaeude/*%s.ogr", ai_aDataPathname, name);
    if (vfs_GetPath(path, vfs_Root, vfs_Root, found) != 0) {
      save = d3_CurrentScene;
      d3if_SelectScene(D3_DEFAULT_SCENE, 1);
      d3_PointToWorld(AI_BLD_VIEW(b)->object, &AI_BLD_VIEW(b)->object->pos, &v.v);
      o = d3_LoadGroup(path, 0, 0);
      if (o == 0) {
        sprintf(name,
                "cm_ExGebUpgrade(): Could not load 3D-Object-Group '%s'...",
                path);
        err_Message(name);
      } else {
        float radius, key;

        d3_DirToWorld(AI_BLD_VIEW(b)->object, &d3_ZAxis.v, &dir);
        rot.x = 0;
        rot.y = 0;
        rot.z = 0;
        rot.y = d3_VecAngle(&d3_ZAxis.v, &dir);
        d3_SetObjectPos(o, &v.v);
        d3_SetObjectRot(o, &rot);
        ai_DropObjectAt(o, &v.v);
        if (d3_QuadTree != 0)
          d3q_RemoveObject(AI_BLD_VIEW(b)->object, d3_QuadTree);
        d3if_Delete(AI_BLD_VIEW(b)->object);
        if (o->material != 0) {
          if (d3t_GetBoundingSphere(o, d3_pCamera, &v.v, &radius) != 0) {
            size = (int)(radius * 1.8);
            sc = evt_Load("Effekte/geb_upgrade.esc");
            if (sc != 0) {
              evt_RunScriptArgs(sc, 6, (int)v.x, (int)v.y, (int)v.z,
                                (int)radius, size, o);
              sc->group = 0;
            }
          }
        }
        init_HookObject(o, b, 2);
        sv_CreateBanners(b);
        if (AI_BLD_VIEW(b)->object != 0) {
          season = gm_ClockSeason(&ai_Clock);
          if (season == 1)
            init_TextureSet = 1;
          else if (season == 0)
            init_TextureSet = 0;
          else if (season == 2)
            init_TextureSet = 2;
          else if (season == 3)
            init_TextureSet = 3;
          init_TextureSetHook(AI_BLD_VIEW(b)->object);
          d3_ForEachObject2(d3_DefaultScene, AI_BLD_VIEW(b)->object, 0x2c0,
                            init_StripTorches);
          key = (float)sv_DayPhase + sv_DayPhaseFrac;
          d3_ForEachObject(d3_DefaultScene, AI_BLD_VIEW(b)->object, 0x21e,
                           (D3OBJECTCB)d3_SetLightKeyCB, &key);
          d3_RelightObjects(b->object);
          if (AI_BLD_VIEW(b)->smokeEffect != -1) {
            sc = evt_FindById(AI_BLD_VIEW(b)->smokeEffect);
            if (sc != 0)
              evt_Stop(sc);
            AI_BLD_VIEW(b)->smokeEffect = -1;
            sv_UpdateChimneySmoke(b);
          }
        }
      }
      d3if_SelectScene(save, 1);
      break;
    }
  }
  gm_RefreshGoodsLists(ai_TownSlot);
  return 0;
}
/* 0x4cb100, message 0x3b (cm_SendBuildingDestroyed): destroys the building m->destroy.bldId - frees its carts,
   drops it from every character whose bld it is, deletes its scene object, stops its chimney smoke effect, then
   frees the building record */

int cm_ExBuildingDestroyed(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyBuildingDestroyed(&m->destroy);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* the port's: a cart of another building parked in the destroyed building b goes back to its building's list with
   its load and drives home, as a transport's cart does (he_c.c he_TransportToHome); the original freed it with b's
   list, the owner's cart lost and its man left standing. Without its building it is freed with b's list */
static void cm_SendCartHome(AIOBJ *cart, const AIBLD *b) {
  const AIBLD *home = gm_FindBuildingById(cart->cart.buildingId);
  G17MOVEMSG move;
  G17CHARIDMSG stop;
  G17GOTOMSG go;

  if (home == 0)
    return;
  move.to = home->id;
  move.from = b->id;
  move.objId = cart->objId;
  if (cm_ApplyMoveObject(&move) != 0)
    return;
  stop.charId = cart->objId;
  cm_ApplyChrStop(&stop);
  memset(&go, 0, sizeof(go));
  go.charId = cart->objId;
  go.bldId = home->id;
  go.objId = -1;
  strcpy(go.reason, "GebAbreissen");
  cm_GotoRoom(&go);
  cm_ChrGotoBuilding(&go, 0);
}

/* 1: no such building */
static int cm_ApplyBuildingDestroyed(void *msg) {
  const G17BLDMSG *d = msg;
  int save = d3_CurrentScene;
  AIBLD *b;
  AIOBJ *o, *next;
  int i;
  EVTSCRIPT *sc;

  b = gm_BuildQuery(1, 1, d->bldId);
  if (b == 0)
    return 1;
  if (b == sv_PickedObject)
    sv_ResetSelection();
  for (o = AI_BLD_OBJECTS(b); o != 0; o = next) {
    next = AI_OBJ_LINKS(o)->next;
    if (ai_ObjProtos[o->proto].type == 0x1d && o->cart.buildingId != b->id)
      cm_SendCartHome(o, b);
  }
  for (o = gm_Query(0, 2, 7, 4, 0x1d); o != 0; o = gm_QueryNext()) {
    if (o->cart.buildingId == b->id)
      gm_FreeObject(o);
  }
  for (i = 0; i < AI_MAX_CHARS; i++) {
    if (ai_BuildingOf(ai_Chars[i].workplace) == b)
      ai_Chars[i].workplace = WORLD_REF_NONE;
  }
  d3if_SelectScene(D3_DEFAULT_SCENE, 1);
  if (d3_QuadTree != 0)
    d3q_RemoveObject(AI_BLD_VIEW(b)->object, d3_QuadTree);
  d3if_Delete(AI_BLD_VIEW(b)->object);
  if (AI_BLD_VIEW(b)->smokeEffect != -1) {
    sc = evt_FindById(AI_BLD_VIEW(b)->smokeEffect);
    if (sc != 0)
      evt_Stop(sc);
    AI_BLD_VIEW(b)->smokeEffect = -1;
  }
  d3if_SelectScene(save, 1);
  gm_FreeBuilding(b);
  return 0;
}
/* 0x4cb210, message 0x3c (cm_SendHandOverCrimes): hands the crimes over (or reopens them); the state is 2 unless
   gv_HandOverCrimes reports crimes, then 1 */

int cm_ExHandOverCrimes(G17MSG *m, G17STAT *s) {
  char r = 2;

  if (cm_HandOverCrimes(&m->handOver) > 0)
    r = 1;
  if (s != 0) {
    s->state = r;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}

/* gv_HandOverCrimes' count of the crimes */
static int cm_HandOverCrimes(const G17HANDOVERMSG *h) {
  return gv_HandOverCrimes(h->owner, h->culprit, h->state, h->hand);
}

/* 0 whatever the count, as the handler returns */
static int cm_ApplyHandOverCrimes(void *msg) {
  cm_HandOverCrimes(msg);
  return 0;
}
/* 0x4cb250, handler of message 0x3d (cm_SendHire): hires a character for the building bldId: the applicant charId
   (a new one of the kind, title and job when it has none or already works), placed in its home's (homeId, else the
   applicant's own) or the building's main room. A worker of the titles 1 / 2 / 0xf / 0x10 / 0x13 / 0x14 gets the
   item 0x154 when it holds no weapon, the others drop the weapon they hold; it works in the building from now,
   moves into the home, gets the building's work settings (and its budget with a job) and a fresh job.
   The port's: the applicant and the home are chosen here, as the original's sender chose them (gm_FindApplicant;
   gm_FindHome for one without a home of its own, or for the new one), so that every machine chooses them alike, in
   the server's order: the sender's choice marked the applicant (AI_DEED_HIRED) and drew for the home on its machine
   alone until the message came, and two senders could choose the same applicant */
int cm_ExHire(G17MSG *m, G17STAT *s) { return cm_Hire(&m->hire, s); }

static int cm_Hire(G17HIREMSG *h, G17STAT *s) {
  AIBLD *b, *home = 0;
  AICHAR *c;
  AIOBJ *t;
  AIWEAPON *w;
  unsigned char title;

  h->seed = cm_DrawSeed();
  util_Seed(h->seed);
  b = gm_BuildQuery(1, 1, h->bldId);
  if (b == 0)
    return 1;
  c = gm_FindApplicant(b, h->title, h->job);
  if (c == 0)
    home = gm_FindHome(AI_NO_CHAR, b);
  else if (ai_BuildingOf(c->residence) == 0)
    home = gm_FindHome(c->id, b);
  else
    home = ai_BuildingOf(c->residence);
  if (c == 0 || ai_BuildingOf(c->workplace) != 0)
    c = gm_SpawnCharacter(6, h->kind, 0x12, h->job, h->title,
                          home);
  if (c == 0) {
    if (s != 0) {
      s->state = CM_SLOT_REFUSED;
      s->kind = 1;
      s->ref = 0;
    }
    return 2;
  }
  if (h->title != 0)
    c->staffKind = h->title;
  if (h->job != 0)
    c->professionTitle = h->job;
  else
    c->professionTitle = 0;
  c->kind = h->kind;
  if (AI_SCENE(c) == 0) {
    if (home != 0) {
      t = gm_HomeObject(home);
      if (t != 0 && t->objId != -1)
        gm_PlaceOnStage(c->netId, home->id, t->objId, 0, 0);
    } else {
      t = gm_BuildingMainObject(b);
      if (t != 0 && t->objId != -1)
        gm_PlaceOnStage(c->netId, b->id, t->objId, 0, 0);
    }
  }
  title = h->title;
  if (title != 2 && title != 1 && title != 0x10 && title != 0xf &&
      title != 0x14 && title != 0x13) {
    w = cm_CharWeapon(c);
    if (w->id != 0) {
      gm_TakeObjekt(c->netId, w->id, 1);
      cm_UpdateHandObject(c);
    }
  } else {
    w = cm_CharWeapon(c);
    if (w->id == 0) {
      gm_CreateObject(c->netId, ob_DOLCH, 1);
      cm_UpdateHandObject(c);
    }
  }
  c->workplace = ai_BuildingRef(b);
  if (home != 0)
    gm_MoveIntoHome(c, home);
  c->jobDays = 0;
  c->roundDeeds &= ~AI_DEED_HIRED;
  ai_ResetJob(c);
  c->workSet = b->workSet;
  if (h->job != 0)
    c->workSet.budget = b->budget;
  cm_KeepValue(1, c);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = c;
  }
  return 0;
}

static int cm_ApplyHire(void *msg) { return cm_Hire(msg, 0); }

/* 0x4cb4a0, handler of message 0x3e (cm_SendCharModel): the character charId gets the model "<body>_<name>": a new
   scene object at the old one's place and angles (its name, owner and pick id kept), relit and marked as a
   character's body; the model's text after its last '_' goes to the body name, the text before it to the full
   name (an empty body name without a '_'; the second strrchr searches past the last '_' and finds none) */

int cm_ExCharModel(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyCharModel(&m->model);

  if (r == 0 && s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 1;
    s->ref = gm_FindChar(m->model.charId);
  }
  return r;
}

/* the model of msg (a G17MODELMSG) given to its character's body; 1: no such character, body or model */
static int cm_ApplyCharModel(void *msg) {
  G17MODELMSG *md = msg;
  char buf[0x100];
  D3VECTOR rot;
  D3VECTOR4
  pos; /* the engine's padded vector (the original's frame holds 16 bytes) */
  AICHAR *c;
  D3OBJECT *t;
  void *owner;
  CHARACTER *ch;
  char *p, *q;
  int save;

  c = gm_FindChar(md->charId);
  if (c == 0 || AI_SCENE(c) == 0)
    return 1;
  save = d3_CurrentScene;
  d3if_SelectScene(d3t_SceneIndex(ch_Scene(AI_SCENE(c))), 1);
  ch = AI_SCENE(c);
  pos.x = ch_Pos(ch)->x;
  pos.y = ch_Pos(ch)->y;
  pos.z = ch_Pos(ch)->z;
  rot.x = ch_Rot(ch)->x;
  rot.y = ch_Rot(ch)->y;
  rot.z = ch_Rot(ch)->z;
  owner = CH_OBJ(ch)->owner;
  t = d3_CreateObject(0, &pos.v, &rot, md->name);
  if (t != 0) {
    strcpy(t->name, CH_OBJ(AI_SCENE(c))->name);
    strcpy(AI_SCENE(c)->model, md->name);
    d3if_Delete(CH_OBJ(AI_SCENE(c)));
    CH_OBJ(AI_SCENE(c)) = t;
    CH_OBJ(AI_SCENE(c))->owner = owner;
    CH_OBJ(AI_SCENE(c))->pickId = 0x3000000;
    d3_RelightObject(c->scene->obj);
    CH_OBJ(AI_SCENE(c))->stateFlags = (CH_OBJ(AI_SCENE(c))->stateFlags & ~D3OF_TRANSIENT2) | D3OF_TRANSIENT1;
    CH_OBJ(AI_SCENE(c))->kind = 2;
    strcpy(buf, md->name);
    p = strrchr(buf, '_');
    if (p != 0) {
      p++;
      q = strrchr(p, '_');
      if (q != 0)
        *q = 0;
      strcpy(AI_SCENE(c)->animSet, p);
      p[-1] = 0;
      strcpy(AI_SCENE(c)->modelStem, buf);
    } else
      strcpy(AI_SCENE(c)->animSet, "");
    d3if_SelectScene(save, 1);
    return 0;
  }
  d3if_SelectScene(save, 1);
  return 1;
}
/* 0x4cb6e0, message 0x3f (cm_SendGoodsRecord): replaces the goods record of the message's player and item
   (gm_FindGoods) by the record that follows the player byte */

int cm_ExGoodsRecord(G17MSG *m, G17STAT *s) {
  GMSTOCK *r;

  r = gm_FindGoods(m->goods.town, m->goods.item);
  if (r == 0)
    return 1;
  memcpy(r, &m->data[1], sizeof(GMSTOCK));
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cb730, message 0x40 (cm_SendGoodsDelta): adds the four floats of the message to
   the goods record (gm_FindGoods) of its player and item */

int cm_ExGoodsDelta(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyGoodsDelta(&m->goods);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* the deltas added to the town's goods record; 1: no such record */
static int cm_ApplyGoodsDelta(const G17GOODSMSG *d) {
  GMSTOCK *g;

  g = gm_FindGoods(d->town, d->item);
  if (g == 0)
    return 1;
  g->demand += d->demand;
  g->currentDemand += d->currentDemand;
  g->demandCarry += d->demandCarry;
  g->price += d->price;
  return 0;
}
/* 0x4cb7c0, message 0x41 (cm_SendLoadStatistics): restores the statistics record from the message's 0x3a-byte payload */

int cm_ExLoadStatistics(G17MSG *m, G17STAT *s) {
  cm_ApplyLoadStatistics(&m->data[0]);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cb7f0, message 0x42 (cm_SendUpdateSmoke): restarts the chimney smoke of the building m->smoke.bldId when it
   is no home and has a scene object */

int cm_ExUpdateSmoke(G17MSG *m, G17STAT *s) {
  cm_ApplyUpdateSmoke(&m->smoke);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cb850, message 0x43 (cm_SendSkillsChanged): shows the objects of the building (residence) of the character whose
   skills were raised */

int cm_ExSkillsChanged(G17MSG *m, G17STAT *s) {
  cm_ApplySkillsChanged(&m->skills);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}

static int cm_ApplyLoadStatistics(void *data) {
  ord_LoadStatistics(data);
  return 0;
}

/* the chimney smoke of msg's (a G17BLDMSG's) building restarted when it is no home and has a scene object */
static int cm_ApplyUpdateSmoke(void *msg) {
  AIBLD *b;

  b = gm_BuildQuery(1, 1, ((G17BLDMSG *)msg)->bldId);
  if (b != 0 && AI_BLD_VIEW(b)->object != 0 && gm_IsCountrySite(b) == 0)
    sv_UpdateChimneySmoke(b);
  return 0;
}

/* the objects of the residence of msg's (a G17CHARIDMSG's) character shown */
static int cm_ApplySkillsChanged(void *msg) {
  AICHAR *c;

  c = gm_FindChar(((G17CHARIDMSG *)msg)->charId);
  if (c != 0 && ai_BuildingOf(c->residence) != 0)
    gm_ShowBuildingObjects(ai_BuildingOf(c->residence));
  return 0;
}
/* 0x4cb890, message 0x44 (cm_SendApplication): accepts the office application (amt_AcceptApplication); the state
   is 2 when it failed, 1 when it was accepted, and the handler returns 1 on a failure */

int cm_ExApplication(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyApplication(&m->app);

  if (s != 0) {
    s->kind = 0;
    s->state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
    s->ref = 0;
  }
  return r;
}

/* 1 when it failed */
static int cm_ApplyApplication(void *app) { return amt_AcceptApplication(app) == 0; }
/* 0x4cb8d0, message 0x45 (cm_SendOfficeRecord): executes the office message (amt_ExecuteOfficeMessage); the state is 2
   when it failed, 1 when it went through, and the handler returns 1 on a failure */

int cm_ExOfficeMessage(G17MSG *m, G17STAT *s) {
  int r = cm_ApplyOfficeMessage(&m->office);

  if (s != 0) {
    s->kind = 0;
    s->state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
    s->ref = 0;
  }
  return r;
}

/* 1 when it failed */
static int cm_ApplyOfficeMessage(void *office) { return amt_ExecuteOfficeMessage(office) == 0; }
/* 0x4cb910, message 0x46 (cm_SendDecisionValue): stores the decision record's new value (gv_OnDecisionValue); the
   state is 2 when the record was bad, 1 when it was stored, and the handler returns 0 */

int cm_ExDecisionValue(G17MSG *m, G17STAT *s) {
  int r;

  r = gv_OnDecisionValue(&m->decision);
  if (s != 0) {
    s->state = (r == 0) + 1;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}

/* 0 whatever gv_OnDecisionValue gives, as the handler returns */
static int cm_ApplyDecisionValue(void *msg) {
  gv_OnDecisionValue(msg);
  return 0;
}
/* 0x4cb940, message 0x47 (cm_SendCharClear): moves the character out of its group (sv_MoveToGroup) to the
   message's room, unless its id is 0xffff; an id gm_FindChar does not find is an error. The port's: he leaves his
   job in place (sv_SetJobHere), as cm_ExKillCharacter's, where sv_MoveToGroup sent the job kind from every machine
   that ran it; the room every sender gives is 0 (a pointer, not a thing a message can carry) */

int cm_ExChangePlayerHe(G17MSG *m, G17STAT *s) {
  cm_ChangePlayerHe(&m->clear);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}

static void cm_ChangePlayerHe(const G17CHARCLEARMSG *d) {
  AICHAR *c;

  c = gm_FindChar(d->charId);
  if (c == 0)
    err_Message("cm_ExChangePlayerHe(): invalid sp->id");
  if (c->id != 0xffff)
    sv_SetJobHere(c->id, 0);
}

static int cm_ApplyChangePlayerHe(void *arg) {
  cm_ChangePlayerHe(&((CMHERETEXT *)arg)->m->clear);
  return 0;
}
/* 0x4cb9b0, message 0x48 (cm_SendSetJob): gives the character the job (gm_SetJob) and chooses its head icon;
   an id gm_FindChar does not find returns 1 */

int cm_ExSetJob(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplySetJob(&m->setJob);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplySetJob(void *msg) {
  G17SETJOBMSG *j = msg;
  AICHAR *c;

  c = gm_FindChar(j->charId);
  if (c == 0)
    return 1;
  gm_SetJob(c->id, j->job);
  gm_ChooseHeadIcon(c);
  return 0;
}
/* 0x4cba10, handler of message 0x49 (sent by 0x4c59f0, he.c's spy "SPIONAGE"): creates a character of the kind with
   job and title (gm_CreateCharacter) at the building bldId (an id cm_ResolveId maps; -1: none), in its room objId
   (-1: none), without a workplace, as kind 0xd, holding the item; cm_LastCharId is its id. The port's: in place it
   keeps the character for the region's slot, as a hire does (the plague's carriers, he_person.c he_BeginPlague) */
int cm_ExSpawnCharacter(G17MSG *m, G17STAT *s) { return cm_SpawnCharacter(&m->spawn, s); }

static int cm_SpawnCharacter(G17SPAWNMSG *sp, G17STAT *s) {
  AIBLD *b;
  AIOBJ *t;
  int id, k;

  sp->seed = cm_DrawSeed();
  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 1;
    s->ref = 0;
  }
  util_Seed(sp->seed);
  if (sp->bldId == -1)
    b = 0;
  else {
    k = cm_ResolveId(sp->bldId);
    sp->bldId = k;
    b = gm_BuildQuery(1, 1, k);
    if (b == 0)
      return 1;
  }
  id = gm_CreateCharacter(sp->kind, -1, -1, 0x14, 0, sp->job,
                          sp->title, 0);
  if (id == 0xffff)
    return 1;
  if (sp->objId != -1 && (t = gm_FindObjectInst(sp->objId)) != 0)
    gm_PlaceOnStage(ai_Chars[id].netId, b->id, t->objId, 0, 0);
  else
    gm_PlaceOnStage(ai_Chars[id].netId, b->id, -1, 0, 0);
  ai_Chars[id].workplace = WORLD_REF_NONE;
  ai_Chars[id].kind = AICHAR_SPAWNED;
  if (sp->item != 0) {
    gm_CreateObject(ai_Chars[id].netId, sp->item, 1);
    cm_UpdateHandObject(&ai_Chars[id]);
  }
  cm_LastCharId = ai_Chars[id].netId;
  cm_KeepValue(1, &ai_Chars[id]);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = &ai_Chars[id];
  }
  return 0;
}

static int cm_ApplySpawnCharacter(void *msg) { return cm_SpawnCharacter(msg, 0); }
/* 0x4cbb90, message 0x4a (cm_SendFreeObject): frees the object gm_FindObjectInst finds; an object it does not
   find returns 1 */

int cm_ExFreeObject(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyFreeObject(&m->freeObject);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

/* 1: no such object */
static int cm_ApplyFreeObject(void *msg) {
  const G17OBJIDMSG *o = msg;
  AIOBJ *t;

  t = gm_FindObjectInst(o->objId);
  if (t == 0)
    return 1;
  gm_FreeObject(t);
  return 0;
}
/* 0x4cbbd0, handler of message 0x4b (cm_SendChat): the chat text is appended to cm_ChatLogList (cleared first once it
   holds more than 5 "$A" line breaks) when the player's character is among the 8 receivers or the message is our
   own (s != 0); sv_ChatTime notes when */
int cm_ExChat(G17MSG *m, G17STAT *s) {
  char *p;
  int n = 0;
  int found = 0;
  int i;

  p = strstr(cm_ChatLogList, "$A");
  if (p != 0) {
    do {
      p += 2;
      n++;
      p = strstr(p, "$A");
    } while (p != 0);
    if (n > 5)
      cm_ChatLogList[0] = 0;
  }
  for (i = 0; i < 8; i++) {
    if (m->chat.to[i] == (int)ai_Chars[ai_PlayerId].netId) {
      found = 1;
      break;
    }
  }
  if (s != 0 || found) {
    strcat(cm_ChatLogList, m->chat.text);
    sv_ChatTime = d3_Time;
    if (s != 0) {
      s->state = CM_SLOT_DONE;
      s->kind = 0;
      s->ref = 0;
    }
  }
  return 0;
}
/* 0x4cbca0, handler of message 0x4c, "cm_ExCreateGeb": creates a building of kind m->geb.kind for the character
   m->geb.owner (gm_CreateBuilding), finds its model "<data>gebaeude/" "*<NAME>.ogr" or "*<NAME>_A .. _C.ogr" in the
   VFS, loads it into scene 0 at m->geb.pos / m->geb.rot, drops it onto the ground, hooks it to the building record
   and removes the "vg_" objects (d3_ForEachObject over the default scene with ai_VgFilter) under the building's
   construction site (lc_GetGebaeudeBauplatz); banners and the road follow. s (when given) gets the building
   (state 1, kind 2). Returns 1 when the character or the building is missing, else 0 */

int cm_ExCreateGeb(G17MSG *m, G17STAT *s) { return cm_CreateGeb(&m->geb, s); }

/* the building made as the handler says, its slot s (0 in place: no value, as without a slot) */
static int cm_CreateGeb(G17GEBMSG *g, G17STAT *s) {
  char tmp[0x80];
  char path[MAX_PATH];
  char text[0x100];
  char found[MAX_PATH];
  AIBUILDSITE site;
  AIVGLIST list;
  D3VECTOR4 pos;
  AIBLD *b;
  AICHAR *c;
  D3OBJECT *o;
  int scene, i;

  c = gm_FindChar(g->owner);
  if (c == 0)
    return 1;
  b = gm_CreateBuilding(g->kind, c->id);
  if (b == 0)
    return 1;
  cm_LastBuildingId = b->id;
  {
    char name[MAX_PATH];

    strcpy(name, "gb_");
    strcat(name, ai_BldProtos[b->type].name);
    strupr(name + 2);
    for (i = 0; i < 4; i++) {
      if (i != 0)
        sprintf(path, "%sgebaeude/*%s_%c.ogr", ai_aDataPathname, name,
                (char)(i + 0x40));
      else
        sprintf(path, "%sgebaeude/*%s.ogr", ai_aDataPathname, name);
      if (vfs_GetPath(path, vfs_Root, vfs_Root, found) != 0) {
        scene = d3_CurrentScene;
        d3if_SelectScene(D3_DEFAULT_SCENE, 1);
        pos.x = g->pos.x;
        pos.y = g->pos.y;
        pos.z = g->pos.z;
        o = d3_LoadGroup(path, 0, 0);
        if (o == 0) {
          sprintf(name,
                  "cm_ExCreateGeb(): Could not load 3D-Object-Group '%s'...",
                  path);
        } else {
          memset(&site, 0, sizeof(site));
          d3_SetObjectPos(o, &pos.v);
          d3_SetObjectRot(o, &g->rot);
          ai_DropObjectAt(o, &pos.v);
          init_HookObject(o, b, 2);
          ai_BuildingName(b->type, tmp);
          strcpy(site.name, tmp);
          sprintf(name, "cm_ExCreateGeb(): bauplatze name:%s", tmp);
          if (lc_GetGebaeudeBauplatz(&site, b) != 0) {
            memset(&list, 0, sizeof(list));
            d3_ForEachObject(d3_DefaultScene, site.object, 0x2c0, ai_VgFilter,
                             &list);
            for (i = 0; i < list.count; i++) {
              if (d3_QuadTree != 0)
                d3q_RemoveObject(list.objs[i], d3_QuadTree);
              sprintf(text, "cm_ExCreateGeb(): killing objectptr: %s",
                      list.objs[i]->name);
              sprintf(text, "cm_ExCreateGeb(): killing objectname: %s",
                      list.objs[i]->name);
              d3if_Delete(list.objs[i]);
            }
          } else
            err_Message(
                "cm_ExCreateGeb(): could not lc_GetGebaeudeBauplatz()...");
          sv_CreateBanners(b);
          rd_BuildRoad(AI_BLD_VIEW(b)->object, b->type);
        }
        d3if_SelectScene(scene, 1);
        break;
      }
    }
  }
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    cm_SetSlotValue(s, CM_SLOT_BUILDING, b);
  }
  return 0;
}

static int cm_ApplyCreateGeb(void *msg) { return cm_CreateGeb(msg, 0); }
/* 0x4cbff0, message 0x4d (cm_SendCharHalt): stops the event script the character's model runs; an id
   gm_FindChar does not find returns 1 */

int cm_ExCharHalt(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyCharHalt(&m->halt);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyCharHalt(void *msg) {
  G17CHARIDMSG *h = msg;
  AICHAR *c;
  CHARACTER *g;

  c = gm_FindChar(h->charId);
  if (c == 0)
    return 1;
  g = AI_SCENE(c);
  if (g != 0 && ch_Puppet(g)->scriptId != -1)
    evt_Stop(evt_FindById(ch_Puppet(g)->scriptId));
  return 0;
}
/* 0x4cc050, message 0x4e (cm_SendObjCell): walks the character name (data[0]) to the cell x / z and, when the
   message names a second object, targets it by name; with a stat record the walk (0x2d) is queued, else the
   action 0x3a */

int cm_ExObjCell(G17MSG *m, G17STAT *s) {
  CHARACTER *p, *q = 0;
  CHACTION *r;

  p = ch_FindByName(m->objCell.name);
  if (p == 0)
    return 1;
  if (m->objCell.name[0] != 0)
    q = ch_FindByName(m->objCell.name2);
  if (s != 0) {
    r = ch_AddAction(p, 0x2d, m->objCell.x, m->objCell.z,
                     d3t_SceneIndex(ch_Scene(p)));
    /* the port's: none for a walk in a building that this machine cannot show (ch.c ch_PresQueue) */
    if (r != 0) {
      r->walk.flags |= 2; /* 0x2: the walk names its target (no reader names the bit) */
      if (q != 0) {
        strcpy(r->walk.tname, m->objCell.name2);
        r->walk.flags |= CH_WALK_TARGET;
      }
    }
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
    return 0;
  }
  ch_AddAction(p, 0x3a, m->objCell.x, m->objCell.z, d3t_SceneIndex(ch_Scene(p)));
  return 0;
}
/* 0x4cc110, message 0x4f (no sender in the sources; reasoned: the path cells of a walk): writes up to two cells
   of the named character's walk action 0x3a into its path, from the cell "from" up to "to"; 1 when the name is
   not found, 2 when the character runs no 0x3a action. The port's: "to" at most the path's cells (CH_WALK_CELLS)
   and no cell before the first, which the original wrote unchecked */

int cm_ExWalkPath(G17MSG *m, G17STAT *s) {
  CHARACTER *p;
  CHACTION *a;
  int idx, i;

  p = ch_FindByName(m->walkPath.name);
  if (p == 0)
    return 1;
  a = CH_ACTIONS(p);
  if (a == 0 || a->type != 0x3a)
    return 2;
  i = 0;
  if (CH_WALK_PATH(a) != 0) {
    a->walk.pathLen = m->walkPath.to < CH_WALK_CELLS ? m->walkPath.to : CH_WALK_CELLS;
    idx = m->walkPath.from;
    for (; i < 2 && idx < a->walk.pathLen; i++, idx++)
      if (idx >= 0) {
        CH_WALK_PATH(a)[idx].x = m->walkPath.cells[i * 2];
        CH_WALK_PATH(a)[idx].z = m->walkPath.cells[i * 2 + 1];
      }
  }
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cc1b0, handler of message 0x50: when the message's fight is our player's party, the entry m->cutEntry.entry is
   stored into the member state of m->cutEntry.memberId, in the slot of its character (a fighter or any
   character; cm_FightOrderSlot finds or takes the slot); an entry of state 0 frees the slot again (charId -1). Returns
   1 for a message of another fight, else 0. The port's: our player's party is the one he is a member of here
   (cm_PartyIsOurs); the original's was his link (AICHAR.partyId), which its day end wrote on this machine alone */

int cm_ExFightOrder(G17MSG *m, G17STAT *s) {
  CMMEMBERSTATE *rec;
  CMFIGHTORDER *r;
  AICHAR *c;
  int i, was, scene;

  if ((was = cm_FightEnterParty(m->cutEntry.fightId, &scene)) == -1)
    return 1;
  for (i = 0; i < 16; i++) {
    if (cm_Fight->orders[i].memberId == m->cutEntry.memberId) {
      rec = &cm_Fight->orders[i];
      c = cm_FindFighter(m->cutEntry.entry.charId);
      if (c == 0)
        c = gm_FindChar(m->cutEntry.entry.charId);
      if (c != 0) {
        r = cm_FightOrderSlot(rec, c);
        *r = m->cutEntry.entry;
        if (r->state == 0)
          r->charId = -1;
      }
      break;
    }
  }
  cm_FightLeaveParty(was, scene);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 8;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cc270, handler of message 0x51: as cm_ExFightOrder (0x50), but the entry of the character (a fighter) in the
   member state of m->cutEntry.memberId is overwritten only when it is in the message's state (and, in
   state 2, has its stateArg). Returns 1 for a message of another fight, else 0 */

int cm_ExFightOrderUpdate(G17MSG *m, G17STAT *s) {
  CMFIGHTORDER *r;
  int i, was, scene;

  if ((was = cm_FightEnterParty(m->cutEntry.fightId, &scene)) == -1)
    return 1;
  for (i = 0; i < 16; i++) {
    if (cm_Fight->orders[i].memberId == m->cutEntry.memberId) {
      r = cm_FightOrderSlot(&cm_Fight->orders[i],
                          cm_FindFighter(m->cutEntry.entry.charId));
      if (r->state == m->cutEntry.entry.state) {
        if (r->state != 2 || r->stateArg == m->cutEntry.entry.stateArg)
          *r = m->cutEntry.entry;
      }
      break;
    }
  }
  cm_FightLeaveParty(was, scene);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 8;
    s->ref = 0;
  }
  return 0;
}
/* 0x4cc390, handler of message 0x53 for a tavern's dark corner (the execute side of cm_CheckDarkCorner): 'cler'
   resets the three evidence offers and the year of the corner's kind 0x12c object in building m->script.bldId,
   'buy ' clears the offer m->script.offer (and tells the owner, ai_ShowPurchaseNews); s->state is 1 when done,
   2 (refused) when the command is, and 1 is returned then */

int cm_ExDarkCorner(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyDarkCorner(&m->script);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1 when the command is refused */
static int cm_ApplyDarkCorner(void *msg) {
  const G17SCRIPTMSG *g = msg;
  AIBLD *b;
  AIOBJ *q;
  AICHAR *c;
  int i, k;

  if (g->op == 'cler') {
    b = gm_BuildQuery(1, 1, g->bldId);
    if (b == 0)
      return 1;
    q = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_DUNKLE_ECKE);
    if (q == 0)
      return 1;
    if (ai_Clock.year - q->corner.orderYear > 1) {
      q->corner.evidence[0] = -1;
      q->corner.evidence[1] = -1;
      q->corner.evidence[2] = -1;
      q->corner.orderYear = ai_Clock.year - 1;
    } else
      return 1;
  } else if (g->op == 'buy ') {
    c = gm_FindChar(g->netId);
    if (c == 0)
      return 1;
    b = gm_BuildQuery(1, 1, g->bldId);
    if (b == 0)
      return 1;
    q = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_DUNKLE_ECKE);
    if (q == 0)
      return 1;
    k = g->offer;
    for (i = 0; i < 3; i++) {
      if (q->corner.evidence[i] == k)
        break;
    }
    if (i >= 3)
      return 1;
    q->corner.evidence[i] = -1;
    /* the port's: on every machine (ai_ShowPurchaseNews' he_Notice), where the owner's machine sent it */
    if (b->owner != AI_NO_CHAR)
      ai_ShowPurchaseNews(c, &ai_Chars[b->owner], b, g->price);
  }
  return 0;
}
/* 0x4cc510, handler of message 0x54 (cm_SendTableRequest): the seats of the table (object kind 0x12d) in the
   building m->table.bldId: 'join' seats the character m->table.charId in the first free seat (not twice), 'leav'
   frees its seat, 'cler' frees it everywhere (refused while the building's owner is another living character not of
   kind 0xf); the inn meeting script he_StammtischCommand hears of it when s is given (the port's: on every machine,
   its news notices, as a computer's request is applied in place on every machine). s->state is 2
   (refused) unless the request is carried out; returns 1 when refused, 0 when done */

int cm_ExTableRequest(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyTableRequest(&m->table);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1 when the request is refused */
static int cm_ApplyTableRequest(void *msg) {
  const G17TABLEMSG *t = msg;
  AIBLD *b;
  AIOBJ *q;
  AICHAR *ch;
  int i, j;

  if (t->op == 'join') {
    b = gm_BuildQuery(1, 1, t->bldId);
    if (b == 0)
      return 1;
    q = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH);
    if (q == 0)
      return 1;
    for (i = 0; i < 4; i++) {
      if (q->seats[i] == t->charId)
        return 1;
    }
    for (j = 0; j < 4; j++) {
      if (q->seats[j] == -1)
        break;
    }
    if (j >= 4)
      return 1;
    he_StammtischCommand(t->op, b, q, t->charId);
    q->seats[j] = t->charId;
    return 0;
  }
  if (t->op == 'leav') {
    b = gm_BuildQuery(1, 1, t->bldId);
    if (b == 0)
      return 1;
    q = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH);
    if (q == 0)
      return 1;
    for (j = 0; j < 4; j++) {
      if (q->seats[j] == t->charId)
        break;
    }
    if (j >= 4)
      return 1;
    he_StammtischCommand(t->op, b, q, t->charId);
    q->seats[j] = -1;
    return 0;
  }
  if (t->op == 'cler') {
    b = gm_BuildQuery(1, 1, t->bldId);
    if (b == 0)
      return 1;
    if (b->owner != 0xffff) {
      ch = &ai_Chars[b->owner];
      if (ch != 0 && (char *)ch != (char *)ai_TownChar() && ch->lifeState != 0 &&
          ch->kind != AICHAR_DEAD)
        return 1;
    }
    q = gm_Query(AI_BLD_OBJECTS(b), 2, 6, 0, ob_STAMMTISCH);
    if (q == 0)
      return 1;
    he_StammtischCommand(t->op, b, q, t->charId);
    for (j = 0; j < 4; j++) {
      if (q->seats[j] == t->charId)
        q->seats[j] = -1;
    }
    return 0;
  }
  return 1;
}
/* 0x4cc720, moves the body of the fighter c (its model's body object) to pos and turns it to rot, each only when it
   is not already within 8.0 of it, and stores v in c->healthOffset (the fight message's field at 0x21) */

void cm_PlaceFighter(AICHAR *c, D3VECTOR *pos, D3VECTOR *rot, int v) {
  if (c != 0 && AI_SCENE(c) != 0) {
    if (d3_VecEqual(ch_Pos(AI_SCENE(c)), pos, 8.0f) == 0)
      ch_MoveBody(AI_SCENE(c), pos);
    if (d3_VecEqual(ch_Rot(AI_SCENE(c)), rot, 8.0f) == 0)
      ch_TurnBody(AI_SCENE(c), rot);
    c->healthOffset = v;
  }
}
/* 0x4cc7b0, handler of message 0x55 (cm_SendFightCommand): runs the command m->fight.cmd of the fighter
   m->fight.slot.id in the current fight (only when the message is for our fight), at the position, rotation and
   health the message carries. The port's: no machine sends it any more, the fight's simulation runs its commands
   where it makes them (cm_RunFightCommand) */

int cm_ExFightCommand(G17MSG *m, G17STAT *s) {
  AICHAR *c;
  int was, scene;

  if ((was = cm_FightEnterParty(m->fight.fight, &scene)) == -1)
    return 1;
  c = cm_FindFighter(m->fight.slot.charId);
  if (c != 0 && c->lifeState != 0 && (m->fight.cmd == 2 || m->fight.cmd == 6 || m->fight.cmd == 3))
    cm_PlaceFighter(c, &m->fight.pos, &m->fight.rot, m->fight.health);
  cm_RunFightCommand(m->fight.cmd, &m->fight.slot);
  cm_FightLeaveParty(was, scene);
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 8;
    s->ref = 0;
  }
  return 0;
}
/* the port's: the command cmd of the fighter slot (message 0x55's switch, cm_ExFightCommand), where the fight's
   simulation makes it: every machine's bodies stand alike, so nothing is placed */
void cm_RunFightCommand(int cmd, CMFIGHTORDER *slot) {
  AICHAR *c;

  c = cm_FindFighter(slot->charId);
  if (cmd != 7 && (c == 0 || c->lifeState == 0))
    return;
  switch (cmd) {
  case 2: /* attack */
    cm_FighterAct(slot);
    break;
  case 6: /* stop */
    cm_FightSlotStop(slot);
    break;
  case 1: /* cheer */
    cm_FightSlotCheer(slot);
    break;
  case 4: /* pick up the object at its place */
    cm_FightSlotPickUp(slot);
    break;
  case 5: /* put down the object it carries */
    cm_FightSlotPutDown(slot);
    break;
  case 7: /* the winner so far */
    cm_FightSlotWinner(slot);
    break;
  case 3: /* escape */
    cm_PlantEscapeFlag(slot);
    break;
  }
}
/* the port's: the fight's own messages of one step of its simulation (cm_FightLocal), applied at its end. At most
   three of each fighter's entries a step: past the room a message is dropped, on every machine alike */
#define CM_FIGHT_QUEUE 0x400
static G17MSG cm_FightQueued[CM_FIGHT_QUEUE];
static int cm_FightQueuedN;
int cm_FightLocal;

/* -1, cm_QueueSend's for no slot: the order then waits for no slot (cm_RunCutOrders) */
int cm_FightQueue(G17MSG *m) {
  if (cm_FightQueuedN < CM_FIGHT_QUEUE)
    cm_FightQueued[cm_FightQueuedN++] = *m;
  return -1;
}
/* the queued messages in their order, as their handlers would, and those they queue in turn after them. A walk
   (message 0x4e) is the sender's, which in the original was the fight owner's: the owner's walk on every machine */
void cm_FightFlush(void) {
  G17STAT own;
  G17MSG *m;
  int i;

  for (i = 0; i < cm_FightQueuedN; i++) {
    m = &cm_FightQueued[i];
    switch (m->type) {
    case CMMSG_FIGHT_ORDER:
      cm_ExFightOrder(m, 0);
      break;
    case CMMSG_FIGHT_ORDER_UPDATE:
      cm_ExFightOrderUpdate(m, 0);
      break;
    case CMMSG_OBJ_CELL:
      cm_ExObjCell(m, &own);
      break;
    case CMMSG_FIGHT_COMMAND:
      if (cm_FightIsShared(m->fight.fight))
        cm_RunFightCommand(m->fight.cmd, &m->fight.slot);
      break;
    }
  }
  cm_FightQueuedN = 0;
}
/* 0x4cc8e0, handler of message 0x56 (0x4c5e80's, no sender in the port): hands the message record to
   ord_HandleMessageRecord ('init' / 'set ' copy it into ord_Disasters, 'dsbl' / 'enbl' toggle its enabled flag); 1
   when refused */

int cm_ExMessageRecord(G17MSG *m, G17STAT *s) {
  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  if (ord_HandleMessageRecord(&m->record) == 0)
    return 1;
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4cc920, handler of message 0x57 (cm_SendChrDelete): deletes the scene character of the character
   m->chrDelete.charId and clears its body (AI_SCENE); s->state is 1 when deleted, 2 (refused) and 1 returned when
   the character or its scene character is missing */

int cm_ExChrDelete(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyChrDelete(&m->chrDelete);
  if (s != 0) {
    s->state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyChrDelete(void *msg) {
  G17CHARIDMSG *d = msg;
  AICHAR *c;

  c = gm_FindChar(d->charId);
  if (c != 0 && AI_SCENE(c) != 0) {
    ch_Delete(AI_SCENE(c));
    AI_SCENE(c) = 0;
    return 0;
  }
  return 1;
}
/* 0x4cc980, handler of message 0x58 (cm_SendCancelParty): ends the party m->cancelParty.partyId: clears the
   AICHAR.partyId of each of its members (the link back to the record's id) and clears the record (cm_EndParty);
   s->state is 1 */

int cm_ExCancelParty(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyCancelParty(&m->cancelParty);
  if (r == 0 && s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyCancelParty(void *msg) { return cm_EndParty(((G17PARTYIDMSG *)msg)->partyId) == 0; }
/* 0x4cca10, handler of message 0x59 (cm_SendCutsceneReady): marks the party m->ready.partyId ready (CMPARTY.ready)
   and sets its 16 members' AICHAR.partyId to it; s->state is 2 (refused) when the check refuses, 1 when done */

int cm_ExCutsceneReady(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyCutsceneReady(m);
  if (s != 0) {
    s->state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
    if (r == 0) {
      s->kind = 0;
      s->ref = 0;
    }
  }
  return r;
}

/* msg the whole message, as its check takes it */
static int cm_ApplyCutsceneReady(void *msg) {
  G17MSG *m = msg;
  CMPARTY *q;
  AICHAR *c;
  int i;

  if (cm_CheckCutsceneReady(m) != 0)
    return 1;
  q = cm_PartyById(m->ready.partyId);
  if (q != 0)
    q->ready = 1;
  for (i = 0; i < 16; i++) {
    c = gm_FindChar(m->ready.members[i]);
    if (c != 0)
      c->partyId = m->ready.partyId;
  }
  return 0;
}
/* 0x4ccaa0, handler of message 0x5a (cm_SendApDelta): adds m->apDelta.delta to the AICHAR.actionPoints of the character
   m->apDelta.charId, kept in 0 .. AI_ACTION_POINTS_MAX; s->state is 1 when done, 2 (refused) and 1 returned when it
   is missing */

int cm_ExApDelta(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyApDelta(&m->apDelta);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* a's delta added to its character's action points, kept in 0 .. AI_ACTION_POINTS_MAX; 1: no such character */
static int cm_ApplyApDelta(const G17APDELTAMSG *a) {
  AICHAR *c;
  int v;

  c = gm_FindChar(a->charId);
  if (c == 0)
    return 1;
  v = a->delta + c->actionPoints;
  v = v < 0 ? 0 : v;
  if (v >= AI_ACTION_POINTS_MAX)
    v = AI_ACTION_POINTS_MAX;
  c->actionPoints = v;
  return 0;
}
/* 0x4ccb10, handler of message 0x5b (cm_SendHeldRounds): adds m->heldRounds.delta to the AICHAR.heldRounds of the
   character m->heldRounds.charId, kept in 0 .. 0xff; for our own character in a running game it pops to the game
   frame, and m->heldRounds.all goes to amt_ClearOfficesIfAll */

int cm_ExHeldRounds(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyHeldRounds(&m->heldRounds);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* the delta of msg (a G17HELDROUNDSMSG) added to its character's held rounds, as the handler; 1: no such character */
static int cm_ApplyHeldRounds(void *msg) {
  G17HELDROUNDSMSG *h = msg;
  AICHAR *c;
  int v;

  c = gm_FindChar(h->charId);
  if (c == 0)
    return 1;
  v = c->heldRounds + h->delta;
  v = v < 0 ? 0 : v;
  c->heldRounds = v >= 0xff ? 0xff : v;
  c->heldRounds = c->heldRounds > 0 ? c->heldRounds : 0;
  if (c->id == ai_PlayerId && ai_GameState != 0 && c->heldRounds > 0)
    sv_PopTo(ai_GameFrame);
  amt_ClearOfficesIfAll(c, h->all);
  return 0;
}
/* 0x4ccbd0, handler of message 0x5c, the office-swap request m->trade (an AMTTRADE, sent by amt_SendOfficeSwap): sets
   s->state 2 and executes the swap with amt_ExecuteSwapMessage, s->state 1 when it went through; returns 1 when the
   swap was refused (no such character, office or money), else 0 */

int cm_ExOfficeSwap(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyOfficeSwap(&m->trade);
  if (s != 0 && r == 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1 when the swap was refused */
static int cm_ApplyOfficeSwap(void *trade) { return amt_ExecuteSwapMessage(trade) == 0; }
/* 0x4ccc20, handler of message 0x5d: adds data[8] to the skill data[4] (0 .. 4, AICHAR.skills) of the character
   data[0], clamped to 0 .. 252. s->state is 2 (refused) for an unknown character or skill (returns 1), else 1 */

int cm_ExAddSkill(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyAddSkill(&m->skill);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* sk's delta added to its character's skill, clamped to 0 .. 252; 1: no such character or skill */
static int cm_ApplyAddSkill(const G17SKILLMSG *sk) {
  AICHAR *c;
  int k;
  float f;

  c = gm_FindChar(sk->charId);
  if (c == 0)
    return 1;
  k = sk->skill;
  if (k < 0 || k > 4)
    return 1;
  k = c->skills[k] + sk->delta;
  f = (float)k;
  /* MAX(MIN(f, 252), 0) as macros expand it: the MIN is evaluated again for the result */
  f = (f < 252.0f ? f : 252.0f) > 0.0f ? (f < 252.0f ? f : 252.0f) : 0.0f;
  c->skills[sk->skill] = (unsigned char)f;
  return 0;
}

/* 0x4ccce0, handler of message 0x5e, the spy report m->spy (a HESPYREPORT, sent by cm_SendSpyReport) on the building
   m->spy.bldId: stores it in the report object 0xca of that building (a new one when it has none yet, m->spy.objId
   being the server's ai_Ids.nextObjectId in the original; the port's counts on every machine), the building it reports
   on being m->spy.rep.bld; s->state 2, then 1; returns 1 when either building is missing, else 0 */

int cm_ExSpyReport(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplySpyReport(&m->spy);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 1 when either building is missing */
static int cm_ApplySpyReport(void *msg) {
  const G17SPYMSG *g = msg;
  AIBLD *a, *b;
  AIOBJ *q;
  AIOBJ *r;
  int v;

  a = gm_FindBuildingById(g->rep.bld);
  if (a == 0)
    return 1;
  b = gm_FindBuildingById(g->bldId);
  if (b == 0)
    return 1;
  q = gm_Query(AI_BLD_OBJECTS(b), 1, 0, ob_WEIHPLAKETTE_1);
  while (q != 0) {
    if (q->report.bld == a->id)
      goto found;
    q = gm_QueryNext();
  }
  q = gm_CreateObject(b->id, ob_WEIHPLAKETTE_1, 1);
  if (q == 0)
    return 1;
  cm_LastObjectId = q->objId;
found:
  r = q;
  r->report.when = g->rep.when;
  r->report.bld = g->rep.bld;
  r->report.goodsValue = g->rep.goodsValue;
  r->report.burglaryProtection = g->rep.burglaryProtection;
  r->report.know = r->report.know + g->rep.know;
  if (r->report.know > 0x64)
    v = 0x64;
  else
    v = r->report.know;
  r->report.know = v;
  return 0;
}
/* 0x4cce00, the handler table's entry for message 0x5f, the network lobby: the body is cm_ExLobby (0x4cd870), which
   VC6 reaches with a tail jump */

int cm_ExLobbyMessage(G17MSG *m, G17STAT *s) {
  return cm_ExLobby(m, s);
}
/* 0x4cce10, handler of message 0x60, the grave order m->data (a GVORDER): in a net game its objId is the server's
   ai_Ids.nextObjectId, otherwise its seed is filled with rand() (read by none of them; the port's leaves both: every
   machine counts the ids, and the dead draw from simrng.h); the order's type 0 .. 6 picks gv_BuryCharacter ..
   gv_AddNewDead (gv.h); returns their result, -1 for an unknown type; s->state 2, then 1 when the order succeeded */

int cm_ExGraveOrder(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyGraveOrder(&m->graveOrder);
  if (s != 0 && r == 0)
    s->state = CM_SLOT_DONE;
  return r;
}

static int cm_ApplyGraveOrder(void *order) {
  GVORDER *o = order;
  int r;

  switch (o->type) {
  case 0:
    r = gv_BuryCharacter((int *)o);
    break;
  case 1:
    r = gv_ReserveGrave(o);
    break;
  case 2:
    r = gv_ExtendGrave(o);
    break;
  case 3:
    r = gv_SetGraveHolder(o);
    break;
  case 4:
    r = gv_OpenSize(o);
    break;
  case 5:
    r = gv_AdjustEntry(o);
    break;
  case 6:
    r = gv_AddNewDead(o);
    break;
  default:
    return -1;
  }
  return r;
}
/* 0x4cced0, handler of message 0x61, the grave move m->data (a GVMOVE): moves the dead of one grave size to another
   with gv_MoveGrave; s->state 2, then 1 when the move went through; returns gv_MoveGrave's result */

int cm_ExGraveMove(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyGraveMove(&m->graveMove);
  if (s != 0 && r == 0)
    s->state = CM_SLOT_DONE;
  return r;
}

static int cm_ApplyGraveMove(void *move) { return gv_MoveGrave(move); }
/* 0x4ccf10, handler of message 0x62, the raising of a dead person m->data (a GVRAISE): in a net game its objId is the
   server's ai_Ids.nextObjectId, otherwise its seed is filled with rand() (the port's: on every machine, cm_DrawSeed)
   and seeds util_Random; gv_RaiseDead raises the
   character, whose AICHAR pointer goes to s->value (s->state 2, then 1; kind 1); returns -1 when gv_RaiseDead found
   no grave or free slot (0xffff), else 0 */

int cm_ExRaiseDead(G17MSG *m, G17STAT *s) {
  int id;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  id = cm_RaiseDead(&m->raiseDead);
  if (id == 0xffff)
    return -1;
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = &ai_Chars[id];
  }
  return 0;
}

/* the raised character's index, 0xffff none */
static int cm_RaiseDead(GVRAISE *r) {
  r->seed = cm_DrawSeed();
  util_Seed(r->seed);
  return gv_RaiseDead(r);
}

/* in place the slot gets no value, as the handler gave it none without s */
static int cm_ApplyRaiseDead(void *raise) { return cm_RaiseDead(raise) == 0xffff ? -1 : 0; }
/* 0x4ccf90, handler of message 99, the alchemist creation m->data (an AHMCREATEMSG): in a net game its charId is the
   server's ai_Ids.nextObjectId, otherwise its seed is filled with rand() (the port's: on every machine, cm_DrawSeed)
   and seeds util_Random; ahm_CreateAlchemist makes
   the alchemist, whose AICHAR pointer goes to s->value (s->state 2, then 1; kind 1); returns -1 when no character was
   made (0xffff), else 0 */

int cm_ExCreateAlchemist(G17MSG *m, G17STAT *s) {
  int id;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  id = cm_CreateAlchemist(&m->ahmCreate);
  if (id == 0xffff)
    return -1;
  if (s != 0) {
    s->state = CM_SLOT_DONE;
    s->kind = 1;
    s->ref = &ai_Chars[id];
  }
  return 0;
}

/* the alchemist's character index, 0xffff none */
static int cm_CreateAlchemist(AHMCREATEMSG *c) {
  int id;

  c->seed = cm_DrawSeed();
  util_Seed(c->seed);
  id = ahm_CreateAlchemist(c);
  if (id != 0xffff)
    ahm_ClearHiredStep(c);
  return id;
}

/* in place the slot gets no value, as the handler gave it none without s */
static int cm_ApplyCreateAlchemist(void *create) { return cm_CreateAlchemist(create) == 0xffff ? -1 : 0; }
/* 0x4cd010, handler of message 0x64 (the alchemist orders, AHMORDER): the command o->tag ('SmSa' add value,
   'ErFi' delete, 'SsCa' set share, 'cRSa' set a place's value, 'Rdaa' add a place, 'Rdsa' remove a place) is applied
   to the alchemist record of the character o->charId's building. Returns -1 for an unknown character, -2 when it has
   no alchemist record, -3 for an unknown command, else 0; s->state is 1 when the command succeeded, else 2 */

int cm_ExAlchemistOrder(G17MSG *m, G17STAT *s) {
  int r, done;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_AlchemistOrder(&m->ahmOrder, &done);
  if (s != 0 && r == 0 && done)
    s->state = CM_SLOT_DONE;
  return r;
}

/* 0 also where the command did nothing, as the handler returns */
static int cm_ApplyAlchemistOrder(void *order) {
  int done;

  return cm_AlchemistOrder(order, &done);
}

/* the command o applied, *done whether it did something (0 returned); -1 .. -3 as the handler returns */
static int cm_AlchemistOrder(AHMORDER *o, int *done) {
  AICHAR *c;
  AIBLD *g;
  int r;

  c = gm_FindChar(o->charId);
  if (c == 0)
    return -1;
  if (ahm_HasRecord(c) == 0)
    return -2;
  switch ((unsigned int)o->tag) {
  case AHM_CMD_ADD_CONTENTMENT:
    r = ahm_AddContentment(o, ahm_Record(ai_BuildingOf(c->workplace)));
    break;
  case AHM_CMD_DELETE:
    g = ai_BuildingOf(c->workplace);
    r = ahm_DeleteAlchemist(o, ahm_Record(g), g);
    break;
  case AHM_CMD_SET_TALENT:
    r = ahm_SetTalent(o, ahm_Record(ai_BuildingOf(c->workplace)));
    break;
  case AHM_CMD_SET_RECIPE:
    r = ahm_SetRecipeProgress(o, ahm_Record(ai_BuildingOf(c->workplace)));
    break;
  case AHM_CMD_ADD_RECIPE:
    g = ai_BuildingOf(c->workplace);
    r = ahm_AddRecipe(o, ahm_Record(g), g);
    break;
  case AHM_CMD_REMOVE_RECIPE:
    g = ai_BuildingOf(c->workplace);
    r = ahm_RemoveRecipe(o, ahm_Record(g), g);
    break;
  default:
    return -3;
  }
  *done = r != 0;
  return 0;
}
/* 0x4cd130, handler of message 0x65, the master change m->master (a G17MASTERMSG): the party m->master.partyId gets
   the character m->master.masterId as its host (CMPARTY.host); s->state 2, then 1; returns 1 when the party is gone */

int cm_ExMasterChange(G17MSG *m, G17STAT *s) {
  int r;

  r = cm_ApplyMasterChange(&m->master);
  if (s != 0) {
    s->state = r == 0 ? CM_SLOT_DONE : CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  return r;
}

static int cm_ApplyMasterChange(void *msg) {
  G17MASTERMSG *h = msg;
  CMPARTY *q;

  q = cm_PartyById(h->partyId);
  if (q == 0)
    return 1;
  q->host = h->masterId;
  /* the port's: a cutscene runs on a copy of its record (cmscene.c cm_RunParty), which sees the change as the
     original's record did */
  if ((q = cm_RunningCopy(h->partyId)) != 0)
    q->host = h->masterId;
  return 0;
}
/* 0x4cd180, handler of message 0x66: 'nCTa' reserves the effect m->effect.effectId, 'nCTd' stops it;
   s->state 2, then 1 when the effect call succeeds; returns -1 on a failed or unknown tag */

int cm_ExEffect(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  if (m->effect.tag == 'aTCn')
    r = gv_ReserveEffect(m->effect.effectId);
  else if (m->effect.tag == 'dTCn')
    r = gv_StopEffect(m->effect.effectId);
  else
    return -1;
  if (s != 0 && r != 0)
    s->state = CM_SLOT_DONE;
  if (r != 0)
    return 0;
  return -1;
}
/* 0x4cd1e0, handler of message 0x67: starts the received cannon ball (GVSHOTMSG, the message data) in its effect
   slot; s->state 2, then 1 when the shot started; returns -1 without a slot or a free part */

int cm_ExShots(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = gv_StartShot(&m->shots);
  if (s != 0 && r != 0)
    s->state = CM_SLOT_DONE;
  if (r != 0)
    return 0;
  return -1;
}
/* 0x4cd220, handler of type 0x68: the route points (RTPOINT, m->route.count of them) of the joined message become
   the route of the cart m->route.objId (rt_SetRoute) */

int cm_ExSetRoute(G17MSG *m, G17STAT *s) {
  RTPOINT pts[9];
  AIOBJ *cart;
  int n;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  cart = gm_FindObjectInst(m->route.objId);
  if (cart == 0)
    return -1;
  n = m->route.count;
  memcpy(pts, cm_LongMessage_arr, n * sizeof(RTPOINT));
  if (rt_SetRoute(cart, pts, n) == 0)
    return -1;
  if (s != 0)
    s->state = CM_SLOT_DONE;
  return 0;
}
/* 0x4cd2f0, handler of message 0x69 (cm_SendClearRoute): frees the route of the cart m->route.objId
   (rt_FreeRoute); s->state 2, then 1; returns -1 when the object is gone */

int cm_ExClearRoute(G17MSG *m, G17STAT *s) {
  int r;

  if (s != 0) {
    s->state = CM_SLOT_REFUSED;
    s->kind = 0;
    s->ref = 0;
  }
  r = cm_ApplyClearRoute(&m->route);
  if (r == 0 && s != 0)
    s->state = CM_SLOT_DONE;
  return r;
}

/* -1: no such cart */
static int cm_ApplyClearRoute(void *msg) {
  const G17ROUTEMSG *r = msg;
  AIOBJ *q;

  q = gm_FindObjectInst(r->objId);
  if (q == 0)
    return -1;
  rt_FreeRoute(q);
  return 0;
}

/* unit split: the declarations that moved to cmfight (copies: drop what cm does not use) */

extern char cm_ChatLogList[2048];
extern int cm_SaveAcks[8][2];
extern int cm_VariantsDuel[128];
extern unsigned short cm_DisabledObjsArr[768];
extern CMKIND cm_KindsArr[12];
extern char cm_SceneState[1152];
extern struct D3OBJECT *cm_PointList[32];
extern int cm_CharInfoWindows[32];
extern unsigned int cm_LobbyLst[9];
extern unsigned char cm_LongMessage_arr[CM_LONG_MESSAGE_SIZE];
unsigned int cm_SpeedLevel = 2; /* 0x60bd84, = 2 (0..4) */
int cm_LastCharId = -1;         /* 0x60bd88, = -1 */
int cm_LastBuildingId = -1;     /* 0x60bd8c, = -1 */
int cm_LastObjectId = -1;       /* 0x60bd90, = -1 */
int cm_LeftPlayerId = -1;       /* 0x60bd94, = -1 */
int cm_ExAccept(
    G17MSG *m,
    G17STAT *
        s); /* the unlinked handler of type 2 at the end (ai_AlwaysTrue in the exe; the server's follows cm_ExNothing) */
int cm_CheckNothing(
    G17MSG *m); /* the unlinked check at the end (sv_ReturnZero in the exe) */
int (*cm_Handlers[0x6a])(G17MSG *m, G17STAT *s) = {
    cm_ExNothing,
    cm_ExGroupPassed,
    cm_ExAccept,
    cm_ExNothing,
    cm_ExNetFlags,
    cm_ExNothing,
    cm_ExNothing,
    cm_ExNothing,
    cm_ExLoadSize,
    cm_ExLoadBlock,
    cm_ExCreateBuilding,
    cm_ExCreateCharacter,
    cm_ExCreateNamedCharacter,
    cm_ExTakeOverCharacter,
    cm_ExDeleteObject,
    cm_ExMoveGoods,
    cm_ExMoveGoodsUnchecked,
    cm_ExSellObjekt,
    cm_ExMakeGoods,
    cm_ExMoveObject,
    cm_ExRemoveGoods,
    cm_ExCreateObject,
    cm_ExFieldDeltas,
    cm_ExFieldValues,
    cm_ExDesireDeltas,
    cm_ExSetField,
    cm_ExFloatDelta,
    cm_ExRelations,
    cm_ExLongMessage,
    cm_ExSetHE,
    cm_ExTime,
    cm_ExGameOver,
    cm_ExSysMessage,
    cm_ExKillCharacter,
    cm_ExAddStraftat,
    cm_ExRetireCrime,
    cm_ExProofExecuted,
    cm_ExDropEvidence,
    cm_ExMemberState,
    cm_ExNewParty,
    cm_ExRefused,
    cm_ExRefused,
    cm_ExLeaveParty,
    cm_ExRemoveOwned,
    cm_ExSetPlant,
    cm_ExCreateSermon,
    cm_ExChrWalkTo,
    cm_ExChrWalkToDummy,
    cm_ExChrMoveToUniverse,
    cm_ExChrStop,
    cm_ExChrSetPos,
    cm_ExCartState,
    cm_ExPlaceOnStage,
    cm_ExChrGotoBuilding,
    cm_ExChrUseGates,
    cm_ExChrAnim,
    cm_ExOwnership,
    cm_ExSetHome,
    cm_ExGebUpgrade,
    cm_ExBuildingDestroyed,
    cm_ExHandOverCrimes,
    cm_ExHire,
    cm_ExCharModel,
    cm_ExGoodsRecord,
    cm_ExGoodsDelta,
    cm_ExLoadStatistics,
    cm_ExUpdateSmoke,
    cm_ExSkillsChanged,
    cm_ExApplication,
    cm_ExOfficeMessage,
    cm_ExDecisionValue,
    cm_ExChangePlayerHe,
    cm_ExSetJob,
    cm_ExSpawnCharacter,
    cm_ExFreeObject,
    cm_ExChat,
    cm_ExCreateGeb,
    cm_ExCharHalt,
    cm_ExObjCell,
    cm_ExWalkPath,
    cm_ExFightOrder,
    cm_ExFightOrderUpdate,
    cm_ExRefused,
    cm_ExDarkCorner,
    cm_ExTableRequest,
    cm_ExFightCommand,
    cm_ExMessageRecord,
    cm_ExChrDelete,
    cm_ExCancelParty,
    cm_ExCutsceneReady,
    cm_ExApDelta,
    cm_ExHeldRounds,
    cm_ExOfficeSwap,
    cm_ExAddSkill,
    cm_ExSpyReport,
    cm_ExLobbyMessage,
    cm_ExGraveOrder,
    cm_ExGraveMove,
    cm_ExRaiseDead,
    cm_ExCreateAlchemist,
    cm_ExAlchemistOrder,
    cm_ExMasterChange,
    cm_ExEffect,
    cm_ExShots,
    cm_ExSetRoute,
    cm_ExClearRoute}; /* 0x60bd98, the handler of each message type */
int (*cm_Checks[0x6a])(G17MSG *m) = {
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckMoveGoods,     cm_CheckNothing,     cm_CheckSellObject,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckFieldDeltas, cm_CheckNothing,
    cm_CheckNothing,       cm_CheckSetField,    cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckOwnership,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckApplication,
    cm_CheckOfficeMessage, cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckDarkCorner,
    cm_CheckTableRequest,  cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckCutsceneReady,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing,       cm_CheckNothing,     cm_CheckNothing,
    cm_CheckNothing};      /* 0x60bf40, the check of each type (groups 5..6) */
int cm_RecvCount = 0;      /* 0x6f0cd0, received messages */
G17MSG cm_RxPoolArr[CM_RX_RECORDS]; /* 0x9367e0, the free receive records */
int cm_LastSyncCount;       /* 0xa687e0, "cm_LastSyncCount" (net.h) */
int cm_nStepNextNet;         /* 0xa687e4, d3_Time of the start */
CMSPLITBUF
cm_SplitMsg; /* 0xa68800, a long message to split (cm_SplitLenMsg bytes) */
G17MSG *cm_FreeRecv;           /* 0xa68c00, the free list */
unsigned int cm_GroupEndSeqNo;   /* 0xa68c04 */
int cm_FldBlockLength;          /* 0xa68c08, bytes used in cm_stFieldBlock.buf */
G17FIELDS cm_stFieldBlock;       /* 0xa68c20 */
G17FIELDS ai_DesireBlock;        /* 0xa68ca0 */
unsigned int cm_LastReqCount; /* 0xa68d1c, "cm_LastRequCount" */
int ai_DesireBlockLength;           /* 0xa68d20, bytes used in ai_DesireBlock.buf */
G17MSG *cm_FifoRecv;          /* 0xa68d24, the received messages */
const char *cm_FieldObject; /* 0xa68d2c, the object of the field block (fields are offsets into it) */
int cm_SplitLenMsg; /* 0xa68d30, length of cm_SplitMsg */
struct AICHAR *
    ai_DesireBlockChar; /* 0xa68d34, the character ai_BeginDesireBlock builds the block for */
unsigned char cm_LongMessage_arr[CM_LONG_MESSAGE_SIZE]; /* 0xa68d40, a joined long message */
G17MSG cm_SendRing[CM_SEND_SLOTS];     /* 0xa69140, the send ring */
char *cm_LoadBuf;               /* 0xf31140, the load buffer ("cm_LoadBuf") */
int cm_DayEndRequest;           /* 0xf31144 */
G17STAT cm_TxStates_tbl[CM_SEND_SLOTS];  /* 0xf31160 */
G17MSG *cm_SendFifo_ptr;           /* 0xf81160, the messages to send */
unsigned int cm_LongMsgLenVar;     /* 0xf81164, length of cm_LongMessage_arr */
G17MSG cm_RecvMsg;              /* 0xf81180, the message being received */
unsigned int cm_FirstSeqGroup;  /* 0xf8121c */
unsigned
    cm_dwLoadSize; /* 0xa68d28, the received bytes and the expected length (compared unsigned */
int cm_TailSeqNo;           /* 0xf81168 .. */
unsigned cm_LoadReceived; /* 0xf81220 */

/* unlinked: the handler of message type 2, which returns 1; LINK folds it (/OPT:ICF) into
   ai_AlwaysTrue, 0x4a8c10, where the original's cm_Handlers[2] points */
int cm_ExAccept(G17MSG *m, G17STAT *s) {
  (void)m;
  (void)s;
  return 1;
}

/* unlinked: the check of the message types without one, which returns 0; LINK folds it (/OPT:ICF) into
   sv_ReturnZero, 0x52a040, where the original's cm_Checks entries point */
int cm_CheckNothing(G17MSG *m) {
  (void)m;
  return 0;
}
