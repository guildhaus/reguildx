/* The record and replay of a network game: see include/netrec.h for its use, its timing and the file. The
   port's own, for deterministic lockstep: a replay is the test that the simulation follows from the messages alone.

   The hooks are few and small: cm_ReceiveMessages counts the polls and records what it receives, cm_QueueSend
   records the sends, net.c's connect, receive and send use the recording in a replay, and main.c starts a
   replay as the recorded copy started (main_GameLoop leaves out the host's server). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <windows.h>
#include "cm.h"
#include "f3gm.h" /* GAME_HOST */
#include "net.h"
#include "netsum.h"
#include "netrec.h"

#define NR_MAGIC "RGXNREC1"
#define NR_VERSION 1
#define NR_MAXLEN ((int)offsetof(G17MSG, prev)) /* a message's bytes as the network carries them, at most */

enum { NR_OFF, NR_RECORD, NR_REPLAY };

static int nr_Mode;
static unsigned int nr_Polls; /* the polls since the connection (cm_ReceiveMessages while it is open) */

/* ---- the record ---------------------------------------------------------------------------------------------- */

static char nr_Cmd[1024];
static char nr_Path[MAX_PATH];
static FILE *nr_File;
static int nr_Started; /* the header is written (at the first message: then the game's flags and record are set) */
static int nr_Dirty;   /* records since the last flush */

static void nr_PutU32(unsigned int v) { fwrite(&v, 4, 1, nr_File); }

static void nr_Start(void) {
  unsigned int n;

  nr_Started = 1;
  nr_File = fopen(nr_Path, "wb");
  if (nr_File == 0) {
    netsum_Trace("netrec: cannot write %s", nr_Path);
    return;
  }
  fwrite(NR_MAGIC, 8, 1, nr_File);
  nr_PutU32(NR_VERSION);
  nr_PutU32((unsigned int)ai_GameFlags);
  nr_PutU32(ai_NumPlayers);
  nr_PutU32(sizeof(cm_GameNet));
  fwrite(&cm_GameNet, sizeof(cm_GameNet), 1, nr_File);
  n = (unsigned int)strlen(nr_Cmd);
  nr_PutU32(n);
  fwrite(nr_Cmd, n, 1, nr_File);
  netsum_Trace("netrec: records to %s (game flags 0x%x, %d players)", nr_Path, ai_GameFlags, ai_NumPlayers);
}

static void nr_Write(char kind, const void *msg) {
  const G17MSG *m = msg;
  unsigned short len = m->size;

  if (!nr_Started)
    nr_Start();
  if (nr_File == 0)
    return;
  if (len > NR_MAXLEN)
    len = NR_MAXLEN;
  fputc(kind, nr_File);
  nr_PutU32(nr_Polls);
  fwrite(&len, 2, 1, nr_File);
  fwrite(msg, len, 1, nr_File);
  nr_Dirty = 1;
}

/* ---- the replay ---------------------------------------------------------------------------------------------- */

typedef struct NRREC {
  unsigned int poll;
  unsigned short len;
  const unsigned char *data;
  /* a message of this machine's own, back from the server (a slot, not CM_UNSEQUENCED): the type and the count
     of the recorded send it answers, the n-th send of that type (-1: none recorded) */
  short ownType;
  int ownNth;
} NRREC;

/* the replay's own sends by type, in send order: their slots and sequence numbers, and whether an answer has
   been given to them (first: the first not answered yet) */
typedef struct NROWN {
  int *slot;
  unsigned int *seq;
  unsigned char *answered;
  int n, cap, first;
} NROWN;
static NROWN nr_Own[0x100];

/* the recorded sends by type, in send order (the replay's n-th send of a type is compared with the n-th recorded) */
typedef struct NRBYTYPE {
  const NRREC **rec;
  int n;
} NRBYTYPE;
static NRBYTYPE nr_SentByType[0x100];

static unsigned char *nr_Data; /* the whole file */
static NRREC *nr_Recv, *nr_Sent;
static int nr_NRecv, nr_NSent;
static int nr_RecvPos, nr_SentPos;
static unsigned int nr_GameFlags, nr_Players;
/* the comparison of the replay's own sends with the recorded ones */
static int nr_Sends, nr_SlotDiffs, nr_SizeDiffs, nr_ContentDiffs, nr_ExtraSends;
static int nr_Answers, nr_Remapped, nr_Unanswered; /* the answers to own sends, given to another slot, to none */
static int nr_ByContent;                          /* the answers matched to an own send by their content */

static unsigned int nr_GetU32(const unsigned char *p) {
  return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

/* the replay cannot run without its recording (it would connect for real): ends the process, exit code 3 */
static void nr_Fail(const char *why) {
  char buf[400];

  sprintf(buf, "replay: %s: %s", nr_Path, why);
  netsum_Trace("%s", buf);
  OutputDebugStringA(buf);
  TerminateProcess(GetCurrentProcess(), 3);
}

static void nr_Load(void) {
  FILE *f;
  long size;
  const unsigned char *p, *end;
  unsigned int n;
  int i;
  short *slotType;
  int *slotNth;
  int typeCount[0x100];

  f = fopen(nr_Path, "rb");
  if (f == 0)
    nr_Fail("cannot open it");
  fseek(f, 0, SEEK_END);
  size = ftell(f);
  fseek(f, 0, SEEK_SET);
  nr_Data = malloc(size > 0 ? (size_t)size : 1);
  if (nr_Data == 0 || fread(nr_Data, 1, (size_t)size, f) != (size_t)size)
    nr_Fail("cannot read it");
  fclose(f);
  p = nr_Data;
  end = nr_Data + size;
  if (size < 28 || memcmp(p, NR_MAGIC, 8) != 0 || nr_GetU32(p + 8) != NR_VERSION)
    nr_Fail("not a recording of this version");
  nr_GameFlags = nr_GetU32(p + 12);
  nr_Players = nr_GetU32(p + 16);
  n = nr_GetU32(p + 20);
  p += 24;
  if (n != sizeof(cm_GameNet) || p + n + 4 > end)
    nr_Fail("its game record does not fit");
  memcpy(&cm_GameNet, p, n);
  p += n;
  n = nr_GetU32(p);
  p += 4 + n;
  if (p > end)
    nr_Fail("its header is cut off");
  /* the recorded sends' type and count by slot, while the records are indexed */
  slotType = malloc(sizeof(short) * CM_SEND_SLOTS);
  slotNth = malloc(sizeof(int) * CM_SEND_SLOTS);
  if (slotType == 0 || slotNth == 0)
    nr_Fail("no memory for its index");
  /* two passes: count, then index */
  for (i = 0; i < 2; i++) {
    const unsigned char *q = p;
    int nr = 0, ns = 0;

    while (q + 7 <= end) {
      unsigned short len = (unsigned short)(q[5] | (q[6] << 8));
      NRREC r;

      if (q + 7 + len > end)
        break; /* the last record, cut off when the recording copy was stopped */
      r.poll = nr_GetU32(q + 1);
      r.len = len;
      r.data = q + 7;
      r.ownType = -1;
      r.ownNth = -1;
      if (len >= 0x10 && i == 1) {
        int idx = ((const G17MSG *)r.data)->idx, type = r.data[0];

        if (q[0] == 'S' && idx >= 0) {
          slotType[idx & (CM_SEND_SLOTS - 1)] = (short)type;
          slotNth[idx & (CM_SEND_SLOTS - 1)] = typeCount[type]++;
        } else if (q[0] == 'R' && idx >= 0) {
          r.ownType = slotType[idx & (CM_SEND_SLOTS - 1)];
          r.ownNth = slotNth[idx & (CM_SEND_SLOTS - 1)];
        }
      }
      if (q[0] == 'R') {
        if (i == 1)
          nr_Recv[nr] = r;
        nr++;
      } else if (q[0] == 'S') {
        if (i == 1)
          nr_Sent[ns] = r;
        ns++;
      }
      q += 7 + len;
    }
    if (i == 0) {
      memset(typeCount, 0, sizeof(typeCount));
      for (n = 0; n < CM_SEND_SLOTS; n++)
        slotType[n] = -1;
      nr_NRecv = nr;
      nr_NSent = ns;
      nr_Recv = malloc(sizeof(NRREC) * (size_t)(nr + 1));
      nr_Sent = malloc(sizeof(NRREC) * (size_t)(ns + 1));
      if (nr_Recv == 0 || nr_Sent == 0)
        nr_Fail("no memory for its index");
    }
  }
  free(slotType);
  free(slotNth);
  for (n = 0; n < 0x100; n++) {
    nr_SentByType[n].rec = malloc(sizeof(NRREC *) * (size_t)(typeCount[n] + 1));
    if (nr_SentByType[n].rec == 0)
      nr_Fail("no memory for its index");
  }
  for (i = 0; i < nr_NSent; i++) {
    NRBYTYPE *t = &nr_SentByType[nr_Sent[i].data[0]];

    t->rec[t->n++] = &nr_Sent[i];
  }
  netsum_Trace("replay: %s: game flags 0x%x, %u players, %d messages received, %d sent, %u polls", nr_Path,
               nr_GameFlags, nr_Players, nr_NRecv, nr_NSent, nr_NRecv > 0 ? nr_Recv[nr_NRecv - 1].poll : 0);
}

/* the recording is used up: notes the comparison of the sends, ends the process (exit code 0) */
static void nr_End(void) {
  char buf[400];
  int i;

  sprintf(buf, "replay: the recording ends after %u polls, %d messages taken (%d of them answers to own sends: %d "
               "matched by content, %d given to another slot, %d to a spare one); own sends: %d recorded, %d made, %d "
               "beyond the recorded of their type, %d in another slot, %d of another size, %d with other content",
          nr_Polls, nr_RecvPos, nr_Answers, nr_ByContent, nr_Remapped, nr_Unanswered, nr_NSent, nr_Sends,
          nr_ExtraSends, nr_SlotDiffs, nr_SizeDiffs, nr_ContentDiffs);
  netsum_Note(buf);
  netsum_Trace("%s", buf);
  for (i = 0; i < 0x100; i++)
    if (nr_Own[i].n != nr_SentByType[i].n)
      netsum_Trace("replay: own sends of type 0x%02x: %d recorded, %d made", i, nr_SentByType[i].n, nr_Own[i].n);
  TerminateProcess(GetCurrentProcess(), 0);
}

/* ---- the interface ----------------------------------------------------------------------------------------------- */

/* the value of name=<value> in cmd (quoted or to the next blank), 0 when absent */
static int nr_Arg(const char *cmd, const char *name, char *out, int size) {
  const char *r = cmd;
  int n = (int)strlen(name), k = 0;
  char end = ' ';

  while ((r = strstr(r, name)) != 0) {
    if (r == cmd || r[-1] == ' ')
      break;
    r += n;
  }
  if (r == 0)
    return 0;
  r += n;
  if (*r == '"') {
    end = '"';
    r++;
  }
  for (; *r != 0 && *r != end && k < size - 1; r++)
    out[k++] = *r;
  out[k] = 0;
  return k > 0;
}

void netrec_Configure(const char *cmd) {
  strncpy(nr_Cmd, cmd, sizeof(nr_Cmd) - 1);
  if (nr_Arg(cmd, "REPLAY=", nr_Path, sizeof(nr_Path))) {
    nr_Mode = NR_REPLAY;
    nr_Load();
  } else if (strstr(cmd, "NETRECORD") != 0) {
    nr_Mode = NR_RECORD;
    if (!nr_Arg(cmd, "NETRECORD=", nr_Path, sizeof(nr_Path)))
      sprintf(nr_Path, "netrec-%lu.rec", (unsigned long)GetCurrentProcessId());
  }
}

int netrec_Replaying(void) { return nr_Mode == NR_REPLAY; }

int netrec_ReplayHost(void) {
  if (nr_Mode == NR_REPLAY && (nr_GameFlags & GAME_HOST) != 0)
    return (int)nr_Players;
  return 0;
}

void netrec_Poll(void) {
  if (nr_Mode == NR_OFF)
    return;
  nr_Polls++;
  if (nr_Mode == NR_RECORD) {
    /* once per poll: a copy that is stopped (netsim ends its games) loses at most the last poll's messages */
    if (nr_Dirty && nr_File != 0)
      fflush(nr_File);
    nr_Dirty = 0;
  } else if (nr_RecvPos >= nr_NRecv)
    nr_End();
}

void netrec_Received(const void *msg) {
  if (nr_Mode == NR_RECORD)
    nr_Write('R', msg);
}

/* notes the first of a kind of difference of the replay's own sends */
static void nr_SendDiff(int *count, const char *what, const G17MSG *m, int nth) {
  char buf[200];

  if ((*count)++ != 0)
    return;
  sprintf(buf, "replay: own send of type 0x%02x (the %d. of its type, slot %d, poll %u) first %s", m->type, nth + 1,
          m->idx, nr_Polls, what);
  netsum_Note(buf);
  netsum_Trace("%s", buf);
}

void netrec_Sent(const void *msg) {
  const G17MSG *m = msg, *r;
  NROWN *own;
  NRBYTYPE *t;
  int len, nth;

  /* the hello of the start (ai_InitStates before any connection) goes nowhere */
  if (NET_OFFLINE())
    return;
  if (nr_Mode == NR_RECORD) {
    nr_Write('S', msg);
    return;
  }
  if (nr_Mode != NR_REPLAY)
    return;
  nr_Sends++;
  own = &nr_Own[m->type];
  if (own->n == own->cap) {
    int cap = own->cap * 2 + 16;
    int *slot = realloc(own->slot, sizeof(int) * (size_t)cap);
    unsigned int *seq = slot != 0 ? realloc(own->seq, sizeof(unsigned int) * (size_t)cap) : 0;
    unsigned char *answered = seq != 0 ? realloc(own->answered, (size_t)cap) : 0;

    if (slot != 0)
      own->slot = slot;
    if (seq != 0)
      own->seq = seq;
    if (answered == 0)
      return;
    own->answered = answered;
    own->cap = cap;
  }
  nth = own->n;
  own->slot[nth] = m->idx;
  own->seq[nth] = m->seq;
  own->answered[nth] = 0;
  own->n++;
  t = &nr_SentByType[m->type];
  if (nth >= t->n) {
    nr_SendDiff(&nr_ExtraSends, "goes beyond the recorded sends of its type", m, nth);
    return;
  }
  r = (const G17MSG *)t->rec[nth]->data;
  if (r->idx != m->idx)
    nr_SendDiff(&nr_SlotDiffs, "takes another slot than recorded", m, nth);
  if (r->size != m->size) {
    nr_SendDiff(&nr_SizeDiffs, "differs in size", m, nth);
    return;
  }
  /* the content after the head; the senders build their messages on the stack, so unused bytes may differ too */
  len = m->size > NR_MAXLEN ? NR_MAXLEN : m->size;
  if (len > 0x10 && len <= t->rec[nth]->len && memcmp(r->data, m->data, (size_t)(len - 0x10)) != 0)
    nr_SendDiff(&nr_ContentDiffs, "differs in content", m, nth);
}

unsigned int netrec_Connect(void) {
  netsum_Trace("replay: connected to the recording");
  return 0x52504c59u; /* "RPLY": any value but INVALID_SOCKET (the game only tests that) */
}

/* the replay's own send an answer of the recording belongs to: the first not yet answered send of its type with
   the same content (in the send ring, while its slot holds it), else the n-th of its type as recorded, if not
   answered yet; -1: none. The server's handler may change a message before it sends it back (ids it resolves),
   so the content does not always match. */
static int nr_OwnSend(const NRREC *r) {
  NROWN *own;
  const G17MSG *a = (const G17MSG *)r->data, *q;
  int i, k, len;

  if (r->ownType < 0)
    return -1;
  own = &nr_Own[r->ownType];
  len = r->len > NR_MAXLEN ? NR_MAXLEN : r->len;
  for (i = own->first, k = 0; i < own->n && k < 64; i++) {
    if (own->answered[i])
      continue;
    k++;
    q = &cm_SendRing[own->slot[i] & (CM_SEND_SLOTS - 1)];
    if (q->seq == own->seq[i] && q->size == a->size && len > 0x10 &&
        memcmp(q->data, a->data, (size_t)(len - 0x10)) == 0) {
      nr_ByContent++;
      return i;
    }
  }
  if (r->ownNth < own->n && !own->answered[r->ownNth])
    return r->ownNth;
  return -1;
}

int netrec_Recv(void *rx) {
  const NRREC *r;
  G17MSG *m = rx;
  NROWN *own;
  int i, slot;

  if (nr_RecvPos >= nr_NRecv || nr_Recv[nr_RecvPos].poll > nr_Polls)
    return 0;
  r = &nr_Recv[nr_RecvPos++];
  memcpy(rx, r->data, r->len);
  /* an answer to an own send: to the slot of the replay's send it answers (the replay may send more or fewer of a
     type than the recording, its slots then differ). Without one, a spare slot far from the ones in use: the
     handler still sees its own message (a state record, s != 0: cm_ExLongMessage keeps an own event active), and
     no waiting send gets a state that is not its own */
  if (r->len >= 0x10 && m->idx != CM_UNSEQUENCED) {
    nr_Answers++;
    i = nr_OwnSend(r);
    if (i >= 0) {
      own = &nr_Own[r->ownType];
      own->answered[i] = 1;
      while (own->first < own->n && own->answered[own->first])
        own->first++;
      slot = own->slot[i];
      if (slot != m->idx)
        nr_Remapped++;
    } else {
      nr_Unanswered++;
      slot = (cm_TailSeqNo + CM_SEND_SLOTS / 2) & (CM_SEND_SLOTS - 1);
    }
    m->idx = slot;
  }
  return 1;
}

void netrec_Send(void) {
  net_Count(net_Conn_rec.tx, net_Conn_rec.tx->len, 0);
  net_SentBytes += net_Conn_rec.tx->len;
  net_Conn_rec.tx = NULL;
  net_Conn_rec.txlen = 0;
}
