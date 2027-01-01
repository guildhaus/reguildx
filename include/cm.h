struct GVRAISE;
struct D3PARTSYS;
struct D3COLOR;
struct D3FLMAP;
struct D3SM;
struct AMTAPP;
struct AMTMSG;
struct CHACTION;
struct CHARACTER;
struct GMSTOCK;
struct D3BGF;
struct D3TRAIN;
struct G15PLANT;
struct SBBANK;
struct SBSAMPLE;
struct AITIME;
struct D2FADE;
struct AMTOFFICE;
struct D2SURF;
struct D2BANK;
struct AMTKIND;
struct D3SKY;
struct D3SKYLAYER;
struct D3VECTOR;
struct D3OBJECT;
struct D3QNODE;
struct D3SURF;
/* Declarations of cm.c (0x4c3180..): the game messages sent to / received from the server (net.c): message
   sizes by type, the send ring, the receive list, split long messages (type 7), field blocks. Its .data block starts at
   0x60bd80 (0x302, 2, -1 globals, the handler table 0x60bd98). Names are ours. */
#ifndef CM_H
#define CM_H
#include "portable.h" /* intptr_t: a text id or a string in one parameter */
struct AICHAR;
struct D3FLMAP;
typedef struct G18POP {
  float t;
  int v;
  int h;
  struct AICHAR *c;
  int kind;
} G18POP; /* 0x14 bytes, a floating number: its rise left (t), the value, the screen text, the character, the kind */
typedef struct
    CMPORTRAIT { /* 0x20 bytes, a portrait box of a selected fighter (cm_arPortraits, built by 0x4cfc10) */
  int portrait; /* 0x00, the portrait picture object (a click toggles D2OBJ.checked: the selection) */
  int frame;    /* 0x04, the frame picture object (0x5da) */
  int win;      /* 0x08, the box window, -1: the box is unused */
  int unused0c; /* 0x0c, set to -1 only */
  int text;     /* 0x10, the name and health text */
  int weaponPic;    /* 0x14, the weapon picture (goods picture id + 0xdf) */
  int countText;    /* 0x18, the count left of the weapon item (kind 1 / 2) */
  struct AICHAR *c; /* 0x1c, the character */
} CMPORTRAIT;
typedef struct G18LOG {
  char text[0x40];
  char name[0x24];
  int to;
  int id;
} G18LOG; /* 0x6c bytes, a lobby chat line: the text, the sender's name, the receiver (0: everybody), the sender */

#include "d2_types.h" /* D2OBJ (d2_Objs); outside the packed region below */
#pragma pack(push, 1)
#include "cm_types.h" /* G17MSG, G17STAT, CRIME */
#include "rt_types.h" /* RTPOINT */
#pragma pack(pop)
#include "netrec.h" /* NETREC_AT: the poll's call site */

typedef char ai_AssertG17MSG[sizeof(G17MSG) == 0x99 ? 1 : -1];

typedef struct
    CMSPLITBUF { /* the long message cm_SplitMsg (cm_SetLongMsg fills it, cm_QueueSplit sends
                    it as parts of type 7): the whole length, then its bytes */
  unsigned short len;        /* 0x00, cm_SplitLenMsg - 2 */
  unsigned char data[0x3fe]; /* 0x02 */
} CMSPLITBUF;

extern G17MSG cm_RxPoolArr[CM_RX_RECORDS]; /* 0x9367e0, the free receive records */
extern int cm_nStepNextNet;         /* 0xa687e4, d3_Time of the start */
extern CMSPLITBUF
    cm_SplitMsg; /* 0xa68800, a long message to split (cm_SplitLenMsg bytes) */
extern G17MSG *cm_FreeRecv;         /* 0xa68c00, the free list */
extern unsigned int cm_GroupEndSeqNo; /* 0xa68c04 */
extern int cm_FldBlockLength;    /* 0xa68c08, bytes used in cm_stFieldBlock.buf */
extern G17FIELDS cm_stFieldBlock; /* 0xa68c20 */
extern G17FIELDS ai_DesireBlock;  /* 0xa68ca0 */
extern int ai_DesireBlockLength;     /* 0xa68d20, bytes used in ai_DesireBlock.buf */
extern G17MSG *cm_FifoRecv;    /* 0xa68d24, the received messages */
extern char *
    cm_FieldObject; /* 0xa68d2c, the object of the field block (fields are offsets into it) */
extern int cm_SplitLenMsg;              /* 0xa68d30, length of cm_SplitMsg */
extern struct AICHAR *ai_DesireBlockChar; /* 0xa68d34 */
#define CM_LONG_MESSAGE_SIZE 0x400
extern unsigned char cm_LongMessage_arr[CM_LONG_MESSAGE_SIZE]; /* 0xa68d40, a joined long message */
extern G17MSG cm_SendRing[CM_SEND_SLOTS];      /* 0xa69140, the send ring */
extern G17STAT cm_TxStates_tbl[CM_SEND_SLOTS];   /* 0xf31160 */
extern G17MSG *cm_SendFifo_ptr;            /* 0xf81160, the messages to send */
extern unsigned int cm_LongMsgLenVar;      /* 0xf81164, length of cm_LongMessage_arr */
extern int cm_TailSeqNo;                  /* 0xf81168, the last sequence number */
extern G17MSG cm_RecvMsg;             /* 0xf81180, the message being received */
extern unsigned int cm_FirstSeqGroup; /* 0xf8121c */
extern unsigned int cm_SpeedLevel;    /* 0x60bd84, = 2 (0..4) */
extern int cm_LastCharId;             /* 0x60bd88, = -1 */
extern int cm_LastBuildingId;         /* 0x60bd8c, = -1 */
extern int cm_LastObjectId;           /* 0x60bd90, = -1 */
extern int cm_LeftPlayerId;           /* 0x60bd94, = -1 */
extern int (*cm_Handlers[0x6a])(
    G17MSG *m, G17STAT *s); /* 0x60bd98, the handler of each message type */
/* the port's gate of seam B (docs/simulation.md): every machine runs a message's handler, and its slot s is set
   only on the machine that issued the message, so a follow-up that needs that machine's local state is sent under
   it alone */
#define cm_IsIssuer(s) ((s) != 0)
/* the port's gate of seam B for the day end's steps every machine runs: this machine is the day's master
   (CM_NET_MASTER; single player's session makes its one machine the master) */
int cm_IsDayMaster(void);
extern int (*cm_Checks[0x6a])(
    G17MSG *m); /* 0x60bf40, the check of each type (groups 5..6) */
extern unsigned int cm_LastReqCount; /* 0xa68d1c, "cm_LastRequCount" */
extern int cm_LastSyncCount;          /* 0xa687e0, "cm_LastSyncCount" (net.h) */
extern int ai_GameOver;               /* 0x6f259c */
extern float ai_DifficultyValue;      /* 0x5fef04 */
extern float ai_DifficultyScale;      /* 0x5fef08 */
extern int cm_RecvCount;              /* 0x6f0cd0, received messages */
extern unsigned short ai_PlayerId;    /* 0x6f25b8, the player */
extern volatile unsigned long d3_Time; /* 0x6333cc */
extern char cm_EventNames[][0x20];     /* 0x625820, names ("HE_NULL", ..) */
#include "ai_types.h"                  /* AITIME */
#include "ai_bld.h"                    /* AIBLD */

#pragma pack(push, 1)
typedef struct G17B9 {
  char b[9];
} G17B9;
typedef struct G17B10 {
  char b[10];
} G17B10;
typedef struct G17B12 {
  char b[12];
} G17B12;
typedef struct G17B15 {
  char b[15];
} G17B15;
#pragma pack(pop)

int gm_FindById(struct AIBLD **bld, struct AIOBJ **obj, struct AICHAR **chr,
                int id);            /* 0x4fea50, out: three object views */
void main_GameLoop(int ctl);        /* 0x53bb20 */
struct AICHAR *gm_FindChar(int id); /* 0x505df0, ai.h: AICHAR * */
int gm_CompareTime(const AITIME *a, const AITIME *b); /* 0x4fe210 */
struct AIBLD *gm_FindBuildingById(int id); /* 0x502020, ai.h: AIBLD * */
int gm_IsCountrySite(struct AIBLD *bld);      /* 0x502520 */
struct AIOBJ *
gm_GetGebaeudeHauptraum(struct AIBLD *bld);     /* 0x501ce0, ai.h: AIOBJ * */
struct AIOBJ *gm_Query(void *list, int n, ...); /* 0x4ffe90, ai.h: AIOBJ * */
struct AICHAR;
struct AIBLD;
struct AICHAR *gm_FindApplicant(struct AIBLD *o, unsigned title,
                                unsigned job); /* 0x4fda70 */
struct AIBLD;
struct AIBLD *gm_FindHome(int unused, struct AIBLD *o); /* 0x4fd820 */
struct GMSTOCK *gm_FindGoods(int p, unsigned id);       /* 0x4ffc40 */
extern CMPARTY
    *cm_RunningParty; /* 0x6f0d90, the scene party running (cm_ExecCutscene) */
int gm_SumSlotAmounts(void *list, unsigned char i);        /* 0x508660 */
int gm_FreeCapacity(struct AIOBJ *l, int item, int max);   /* 0x50ab80 */
struct AICHAR *gm_ObjectBuildingOwner(struct AIOBJ *o);    /* 0x50a050 */
int gm_TakeableCount(struct AICHAR *p, int item, int max); /* 0x50ad70 */
struct AIBLD *gm_BuildQuery(int n, ...);      /* 0x501190, ai.h: AIBLD * */
int amt_CheckApplication(struct AMTAPP *m);   /* 0x4e6360 */
int amt_CheckOfficeMessage(struct AMTMSG *m); /* 0x4e6710 */
int he_IsMessageKindFiltered(int id);               /* 0x575640 */
struct HEEVENT *he_CreateEvent(struct AIMSG *msg);    /* 0x53e040, AIMSG * */
struct HEEVENT *he_FindEvent(int n, ...); /* 0x53e400, ai.h: HEEVENT * */
struct AIBLD *gm_CreateBuilding(unsigned char kind,
                                unsigned short owner); /* 0x501580 */
struct AIBLD;
unsigned short gm_CreateCharacter(int type, int a2, int a3, unsigned short a4,
                                  struct AIBLD *a5, unsigned a6, int a7,
                                  int a8); /* 0x507690 */
struct AIPLAYERREC;
struct AIPLAYERREC *gm_PlayerRecord(struct AICHAR *ch); /* 0x506430 */
unsigned gm_TakeOverCharacter(int a, int b);      /* 0x5064d0 */
int gv_FindHeldEntry(void *a, struct AIBLD **o,
                     struct GVENTRY **e); /* 0x4f2540 */
struct GVYARD;
struct GVENTRY;
int gv_EntryIndex(struct GVYARD *g, struct GVENTRY *e); /* 0x4ef6b0 */
int gv_OrderBury(struct AICHAR *ch, struct AIBLD *o, int v,
                 int b);                     /* 0x4f01d0 */
int gv_Bury(struct AICHAR *ch, struct AIBLD *o, int v, int b); /* the port's: gv_OrderBury applied in place */
int gm_FreeBuilding(struct AIBLD *b);        /* 0x5012e0 */
void gm_KillSpieler(int c, int mode);        /* 0x503c60 */
int gm_TakeObjekt(int id, int good, int n);  /* 0x500a40 */
int gm_AddObjekt(int id, int proto, int n);  /* 0x500970, hmt.h: void * n */
int gm_AddNegative(int id, int good, int n); /* 0x500ae0 */
int gm_ListAmount(struct AIOBJ *l, struct AIOBJ *o);      /* 0x50aaf0 */
int gm_ListStock(struct AIOBJ *l, int item);              /* 0x50ab50 */
int gm_RemoveObject(struct AIOBJ **list, unsigned item);  /* 0x4ffff0 */
int gm_RemoveObjectFromBuilding(struct AIBLD *b, int id); /* 0x503480 */
struct AIOBJ *gm_AllocRaum(struct AIBLD *b, unsigned n);  /* 0x5031b0 */
/* 0x500190 */
void txt_Format(char *buf, intptr_t id, ...); /* 0x5176d0 */
struct SBSAMPLE *sb_PlaySample(struct SBBANK *bank, char *name, int loops,
                               int pan, int volume, int fade,
                               int delay);        /* 0x426fa0, sblib.c */
float gm_ItemPrice(int item, unsigned char n);    /* 0x5087f0 */
struct AIBLD *gm_ObjectBuilding(struct AIOBJ *o); /* 0x50a0f0 */
void util_Seed(unsigned int seed);                /* 0x42ec90, tr.c */
extern int cm_NetFlags;                           /* 0x6f2594, flags */
extern unsigned cm_dwLoadSize;     /* 0xa68d28, size of the load buffer */
extern char *cm_LoadBuf;         /* 0xf31140, the load buffer ("cm_LoadBuf") */
extern unsigned cm_LoadReceived; /* 0xf81220, bytes in it */

/* 0x4c3180, the size in bytes of the game message m by its type: the port's is the server's table (src/zig/server/
   srv_c.zig, frame.zig), the one the server checks every message against */
int cm_MessageSize(G17MSG *m);
void ai_InitStates(void);                 /* 0x4c3480 */
void ai_ResetMessages(void);              /* 0x4c3560 */
void cm_SendHello(void);                  /* 0x4c3600 */
int cm_WaitHello(void);                   /* 0x4c3630 */
int cm_FlushSendQueue(void);              /* 0x4c3680 */
int cm_QueueSplit(void);                  /* 0x4c3720 */
int cm_SplitComplete(G17MSG *m);          /* 0x4c3850 */
unsigned int cm_JoinSplit(G17MSG *m);     /* 0x4c38e0 */
int cm_QueueSend(G17MSG *src);            /* 0x4c39c0 */
/* the port's (aishared.h): a region's end refuses a group left open */
void cm_SharedClose(void);
int cm_GetSlotState(int h);               /* 0x4c3ae0 */
void *cm_GetSlotValue(int h);             /* 0x4c3b10 */
void cm_BeginSendGroup(void);             /* 0x4c3b30 */
void cm_EndSendGroup(void);               /* 0x4c3b40 */
int cm_SendGroupState(void);              /* 0x4c3b50 */
/* The port's waits for an answer to this machine's own messages (docs/network.md, waits for an own message):
   inside the server's turns (netrec_Budgeted) each step is a frame with the given mask and the network
   (sv_RunFrame(0, mask | SV_FRAME_NET), the original's own idiom: cabinet.c waits with SV_FRAME_WAIT's frames), so
   that every tick the wait takes runs its steps in a frame and the next turn runs as it comes; outside them (the
   lobby, the loading) a poll, sv_PumpNet, as the original's loops. A frame of the wait registers no screen, so it
   never ends one: like the original's frame waits, the wait goes on until the answer is in. */
void cm_AwaitStep(unsigned mask);
/* the port's: nonzero while a frame of such a wait runs (netrec.c's count of the frames' ticks) */
extern int cm_Awaiting;
/* until slot h's answer is in: its state then (CM_SLOT_DONE, CM_SLOT_REFUSED; CM_SLOT_NONE at once for no slot) */
int cm_AwaitSlot(int h, unsigned mask);
/* until the group's answers are in (cm_SendGroupState): 1 all done, -1 one refused */
int cm_AwaitGroup(unsigned mask);
/* until the answer to the last message this machine queued is in, and with it the answers to all before it (the
   server sends a machine's messages back in their order); its state */
int cm_AwaitSent(unsigned mask);
/* The port's: between these, each message this machine sends that the server sends back runs here from a copy, as its
   echo would, at the next receive, and the server's echo is dropped (docs/network.md, the start): the host's new-game
   setup, which then waits no round trip for its own messages. It holds only while no other game's message can come
   in between: Begin waits for the answers to the messages before it, and the server holds the other games' messages
   of the start until the host's first SYNC (session.zig `startOrder`). */
void cm_EchoHereBegin(void);
void cm_EchoHereEnd(void);
/* the original's pump between bursts of sends in the day end's steps (sv_PumpNet), which kept the send queue short;
   inside the turns it only sends: the answers wait for the next turn anyway, and a poll there takes no ticks */
void cm_PumpSends(void);
/* the port's: a barrier, a sync (CMSYS_SYNC) the server sends back once every machine still playing sent one: its
   sequence number, 0 when it was not sent. A wait goes by the number, not the send slot, which the sends during a long
   wait take again (CM_SEND_SLOTS) */
unsigned cm_SendSync(void *msg);
/* nonzero until the barrier seq is answered, or the connection is lost */
int cm_SyncPending(unsigned seq);
/* the port's: the players a barrier waits for, by their player index bits (CMSYS_SYNC_LATE), 0 none */
extern unsigned cm_SyncLate;
/* the names of the players cm_SyncLate names into out, ", " between them */
void cm_SyncLateNames(char *out, int size);
/* the port's: a day's barrier (docs/simulation.md, the day's turn), a sync whose answer runs turn on arrival (main.c
   main_DayTurn); its sequence number */
unsigned cm_SendDayBarrier(void (*turn)(void));
void cm_BeginFieldBlock(void *o, int id); /* 0x4c3ba0 */
int cm_AddFieldDelta(unsigned char size, unsigned char n, unsigned short field,
                     void *v); /* 0x4c3c00 */
int cm_AddFieldValues(unsigned char size, unsigned char n, unsigned short field,
                      void *v); /* 0x4c3d00 */
int cm_AddFieldValue(unsigned char size, unsigned char n, unsigned short field,
                     void *v);                           /* 0x4c3d90 */
void ai_BeginDesireBlock(struct AICHAR *p);                /* 0x4c3e70 */
int ai_AddDesireDelta(int k, float v);                     /* 0x4c3eb0 */
void cm_SetSpeedLevel(unsigned int v);                   /* 0x4c3ef0 */
void cm_RaiseSpeedLevel(void);                           /* 0x4c3f20 */
void cm_LowerSpeedLevel(void);                           /* 0x4c3f50 */
unsigned int cm_GetSpeedLevel(void);                     /* 0x4c3f80 */
int cm_SendPlayerId(void);                               /* 0x4c3f90 */
int cm_ReceiveMessages(void);                            /* 0x4c3fd0 */
G17MSG *cm_WaitMessage(unsigned char type, int timeout); /* 0x4c4030 */
/* the port's: the call sites of the polls for netrec's detector (netrec.h) */
#define cm_ReceiveMessages() NETREC_AT(cm_ReceiveMessages())
#define cm_WaitMessage(type, timeout) NETREC_AT(cm_WaitMessage(type, timeout))
int cm_EnqueueReceived(G17MSG *src);                     /* 0x4c4080 */
void cm_FreeReceived(G17MSG *m);                         /* 0x4c4130 */
int cm_ExecCommands(void);                      /* 0x4c4190, "cm_ExecCommand" */
int cm_CheckGroup(G17MSG *grp);                 /* 0x4c43c0 */
int cm_ResolveId(int id);                       /* 0x4c4450 */
int cm_SetLongMsg(unsigned short len, void *p); /* 0x4c4480 */
void cm_SendLoadSize(int size);                    /* 0x4c44d0 */
int cm_SendLoadBlock(void *p);                  /* 0x4c4500 */
void cm_BeginGroup(const char *s);              /* 0x4c4540 */
int cm_EndGroup(const char *s);                 /* 0x4c4580 */
int cm_SendCreateBuilding(unsigned char kind, int owner, short flags); /* 0x4c45c0 */
int cm_SendCreateCharacter(unsigned char type, int parent1, int parent2, unsigned short age,
                           int bldId, unsigned char job, unsigned char title,
                           unsigned char a8); /* 0x4c4650 */
int cm_SendCreateNamedCharacter(int parent1, int parent2, short age, unsigned char job, int coat,
                     unsigned char sex, unsigned char faith, const char *first,
                     const char *family);                       /* 0x4c46d0 */
void cm_SendTakeOverCharacter(int taker, int taken);                /* 0x4c4770 */
void cm_SendDeleteObject(int objectId);                           /* 0x4c47b0 */
int cm_SendMoveGoods(int from, int to, unsigned char town, int amount); /* 0x4c47e0 */
int cm_SendMoveGoodsUnchecked(int from, int to, unsigned char town,
                              int amount); /* 0x4c4830 */
int cm_SendExSellObject(int buyer, int seller, int item, int count, unsigned char town,
                        int price);            /* 0x4c4880 */
int cm_SendMakeGoods(int objId, int item, int runs); /* 0x4c48e0 */
int cm_SendCartRoute(int to, int from, int objId); /* 0x4c4920 */
void cm_SendRemoveGoods(int objId, int item);     /* 0x4c4960 */
int cm_SendFieldDeltas(void);              /* 0x4c49a0 */
int cm_SendFieldValues(void); /* 0x4c49e0, returns the cm slot of the send */
void ai_SendDesireBlock(void);  /* 0x4c4a20 */
int cm_SendSetField(int objId, int offset, int size, int set, int clear); /* 0x4c4a60 */
int cm_SendFloatDelta(int id, int field, float delta);  /* 0x4c4ac0 */
int cm_SendRelations(int subject, int viewer, int delta, int kind);       /* 0x4c4b00 */
struct AIMSG;
int cm_SendLongMessage(
    struct AIMSG *msg); /* 0x4c4b70, AIMSG (am.h, 0xf8 bytes) */
int cm_SendLongMessageText(struct AIMSG *msg, unsigned int len,
                           void *extra);                /* 0x4c4bc0 */
int cm_SendExSetHE(int kind, struct HEEVENT *p);             /* 0x4c4c60 */
int cm_SendTime(AITIME *t);                             /* 0x4c4d40 */
int cm_SendExSysMessage(unsigned char id, void *msg);   /* 0x4c4db0 */
/* the port's: CMSYS_BUILDING_SCENE's effect, the building bld's scene shown anew at its room obj (an objId; none:
   its outer room): each machine's display, which shared code shows in place */
void cm_ShowBuildingScene(int bld, int obj);
/* the port's: CMSYS_REBUILD_HMAP's effect, the town's height map built anew from the objects it shows, which shared
   code runs in place on every machine */
void cm_RebuildTownGround(void);
void cm_SendKillCharacter(int a, int b);                /* 0x4c4e00 */
int cm_SendCrime(void *crime);                              /* 0x4c4e40 */
int cm_SendRetireCrime(int a, int b);                   /* 0x4c4e90 */
void cm_SendProofExecuted(int a, int b);                /* 0x4c4ed0 */
void cm_SendDropEvidence(int id, int netId, int value); /* 0x4c4f10 */
int cm_SendNewParty(void *p);   /* 0x4c4fa0 */
int cm_SendLeaveParty(
    int partyId, int member); /* 0x4c4fd0, its send slot (cm_GetSlotState) */
int cm_SendMoveObject(int holder, int objId, int entry); /* 0x4c5010 */
int cm_SetPlant(int bldId, unsigned char x, unsigned char z, int type,
                unsigned char fall, int fallId);   /* 0x4c5050, the send slot */
int cm_SendCreateSermon(int owner, G17B7 value);      /* 0x4c50b0 */
void cm_SendChrWalkTo(int a, int b, int c, int d); /* 0x4c5100 */
void cm_RequestChrMove(int a, int b, int c, const char *s); /* 0x4c5150 */
void cm_RequestChrMoveToUniverse(
    int a, int b, int c,
    const char *s);         /* 0x4c51b0, "cm_RequestChrMoveToUniverse" */
void cm_SendChrStop(int a); /* 0x4c5230 */
void cm_SendCartState(int a, int b);          /* 0x4c5260 */
int cm_SendPlaceOnStage(int a, int b, int c); /* 0x4c52a0 */
int cm_SendChrGotoBuilding(int charId, int bld, int objId, const char *s, int noObject,
                           const char *reason);            /* 0x4c52e0 */
void cm_SendChrAnim(int a, const char *s, int c);      /* 0x4c5410 */
void cm_SendChrUseGates(int a, int b, int c);          /* 0x4c5460 */
int cm_SendOwnership(int a, int b, int c);             /* 0x4c54a0 */
void cm_SendUpgradeDone(int a);                        /* 0x4c54e0 */
void cm_SendBuildingDestroyed(int a);                  /* 0x4c5510 */
void cm_SendBoss(int charId, int bldId);                        /* 0x4c5540 */
int cm_SendHandOverCrimes(int owner, int culprit, int state, int hand); /* 0x4c5580 */
int cm_SendHire(struct AIBLD *bld, unsigned char kind, int title,
                     int job);                                /* 0x4c55d0 */
void cm_SendCharModel(int charId, const char *s);                /* 0x4c5690 */
void cm_SendGoodsRecord(void *p, unsigned char k);          /* 0x4c56d0 */
void cm_SendGoodsDelta(struct GMSTOCK *p, unsigned char town); /* 0x4c5710 */
void cm_SendLoadStatistics(void *p);                             /* 0x4c5800 */
void cm_SendUpdateSmoke(int bldId);                             /* 0x4c5840 */
void cm_SendSkillsChanged(int charId);                           /* 0x4c5870 */
int cm_SendApplication(AMTAPP *p);                          /* 0x4c58a0 */
int cm_SendOfficeRecord(AMTMSG *p);                         /* 0x4c58e0 */
int cm_SendDecisionValue(GVDECMSG *p);                      /* 0x4c5930 */
void cm_SendCharClear(int charId, struct AIOBJ *room, int spare);    /* 0x4c5970 */
void cm_SendSetJob(int charId, int job);                        /* 0x4c59b0 */
int cm_SendSpawnCharacter(unsigned char kind, int bldId, int objId, unsigned char job,
                          unsigned char title, int item, const char *s); /* 0x4c59f0 */
void cm_SendFreeObject(int objId);                                    /* 0x4c5a70 */
void cm_SendChat(void *p);                                        /* 0x4c5aa0 */
int cm_RequestCreateGeb(int owner, int kind, D3VECTOR4 *pos,
                        int *rot); /* 0x4c5ae0, "cm_RequestCreateGeb" */
void cm_SendCharHalt(int charId);       /* 0x4c5b90 */
int cm_SendObjCell(const char *s, int x, int z, const char *s2); /* 0x4c5bc0 */
int cm_SendFightOrder(int playerId, struct CMFIGHTORDER *entry);                /* 0x4c5c40 */
int cm_SendFightOrderUpdate(int playerId, struct CMFIGHTORDER *entry);          /* 0x4c5ca0 */
void cm_SendScriptMessage(void *p);                              /* 0x4c5d40 */
int cm_SendTableRequest(G17TABLEMSG *p);                         /* 0x4c5d80 */
int cm_SendFightCommand(struct AICHAR *c, int cmd,
                        CMFIGHTORDER *f); /* 0x4c5dc0 */
struct ORDINITMSG;
void cm_SendChrDelete(int charId);                /* 0x4c5ec0 */
void cm_SendCancelParty(int partyId);              /* 0x4c5ef0 */
int cm_SendCutsceneReady(
    void *p); /* 0x4c5f20, its send slot (cm_GetSlotState) */
void cm_SendApDelta(int charId, int delta);            /* 0x4c5f60 */
/* the port's: adds v to the building's round takings (AIBLD.roundIncome) on every machine, a field delta */
void cm_SendRoundIncome(AIBLD *b, int v);
/* the port's: adds v to a bank's round interest (AIBLD.roundInterest) on every machine, a field delta */
void cm_SendRoundInterest(AIBLD *b, int v);
void cm_SendHeldRounds(int charId, int delta, int all);      /* 0x4c5fa0 */
int cm_SendTradeMessage(AMTTRADE *p);            /* 0x4c5fe0 */
void cm_SendAddSkill(int charId, int skill, int delta);       /* 0x4c6020 */
void cm_SendSpyReport(AIBLD *o, HESPYREPORT *p); /* 0x4c6060 */
int cm_SendGraveOrder(void *p);                  /* 0x4c60b0 */
int cm_SendGraveMove(void *p);                   /* 0x4c60f0 */
int cm_SendRaiseDead(void *p);                   /* 0x4c6130 */
int cm_SendCreateAlchemist(void *p);             /* 0x4c6170 */
int cm_SendCommand(void *p);                     /* 0x4c61b0 */
int cm_SendMasterChange(
    CMPARTY *p,
    struct AICHAR *q);         /* 0x4c61f0, returns the message's send slot */
int cm_SendEffectLoad(int *p); /* 0x4c6230 */
int cm_SendShots(void *p);     /* 0x4c6260 */
void cm_SendSetRoute(AIOBJ *o,
                     RTPOINT *pts);      /* 0x4c62a0, rt.c's route points */
void cm_SendClearRoute(AIOBJ *o);        /* 0x4c6320 */
int cm_CheckMoveGoods(G17MSG *m);        /* 0x4c6350, check of 0xf */
int cm_CheckSellObject(G17MSG *m);       /* 0x4c63e0, check of 0x11 */
int cm_CheckFieldDeltas(G17MSG *m);      /* 0x4c65b0, check of 0x16 */
int cm_CheckSetField(G17MSG *m);         /* 0x4c66c0, check of 0x19 */
int cm_CheckOwnership(G17MSG *m);        /* 0x4c6750, check of 0x38 */
int cm_CheckApplication(G17MSG *m);      /* 0x4c6780, check of 0x44 */
int cm_CheckOfficeMessage(G17MSG *m);    /* 0x4c67a0, check of 0x45 */
int cm_CheckDarkCorner(G17MSG *m);       /* 0x4c67c0, check of 0x53 */
int cm_CheckTableRequest(G17MSG *m);     /* 0x4c6870, check of 0x54 */
int cm_CheckCutsceneReady(G17MSG *m);    /* 0x4c69c0, check of 0x59 */
int cm_ExNothing(G17MSG *m, G17STAT *s); /* 0x4c6a20, handler of 0, 3, 5..7 */
int cm_ExGroupPassed(G17MSG *m, G17STAT *s); /* 0x4c6a50, handler of 1 */
int cm_ExNetFlags(G17MSG *m, G17STAT *s);    /* 0x4c6a60, handler of 4 */
int cm_ExLoadSize(
    G17MSG *m, G17STAT *s); /* 0x4c6a90, handler of 8: starts a load buffer */
int cm_ExLoadBlock(G17MSG *m,
                   G17STAT *s); /* 0x4c6ad0, handler of 9: appends to it */
int cm_ExCreateBuilding(G17MSG *m, G17STAT *s);  /* 0x4c6b20, handler of 10 */
int cm_ExCreateCharacter(G17MSG *m, G17STAT *s); /* 0x4c6bf0, handler of 0xb */
int cm_ExCreateNamedCharacter(G17MSG *m,
                              G17STAT *s); /* 0x4c6cd0, handler of 0xc */
int cm_ExTakeOverCharacter(G17MSG *m,
                           G17STAT *s);       /* 0x4c6e10, handler of 0xd */
int cm_ExDeleteObject(G17MSG *m, G17STAT *s); /* 0x4c6ec0, handler of 0xe */
int cm_ExMoveGoods(G17MSG *m, G17STAT *s);    /* 0x4c6f60, handler of 0xf */
int cm_ExMoveGoodsUnchecked(G17MSG *m,
                            G17STAT *s); /* 0x4c7010, handler of 0x10 */
int cm_ExSellObjekt(
    G17MSG *m, G17STAT *s); /* 0x4c70b0, handler of 0x11, "cm_ExSellObjekt" */
int cm_ExMakeGoods(G17MSG *m, G17STAT *s);    /* 0x4c78c0, handler of 0x12 */
int cm_ExMoveObject(G17MSG *m, G17STAT *s);   /* 0x4c7c30, handler of 0x13 */
int cm_ExRemoveGoods(G17MSG *m, G17STAT *s);  /* 0x4c7d80, handler of 0x14 */
int cm_ExCreateObject(G17MSG *m, G17STAT *s); /* 0x4c7e20, handler of 0x15 */
int cm_ExFieldDeltas(G17MSG *m, G17STAT *s);  /* 0x4c7e90, handler of 0x16 */
int cm_ExFieldValues(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c7f70, handler of 0x17: writes the field block's values to the object */
int cm_ExDesireDeltas(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c8050, handler of 0x18: adds deltas to a character's desire values */
int cm_ExSetField(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c8110, handler of 0x19: clears and sets bits of one field of an object */
int cm_ExFloatDelta(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c81d0, handler of 0x1a: adds a delta to a float field of an object */
int cm_ExRelations(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c8240, handler of 0x1b: changes the relations between two characters */
int cm_ExLongMessage(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c85c0, handler of 0x1c: creates the event of a long message and its texts */
/* the port's: makes the event of the long message msg with its texts (after the first's NUL the second) here, as a
   message from another machine, and counts one event id (he_Notice); cm_ExLongMessage's result: 1 when the event is
   another machine's */
int cm_MakeNoticeEvent(struct AIMSG *msg, const char *texts);
/* the port's: after an event message that began at the event id `id`: that one id counted, made or not */
void cm_CountEventId(int id);
int cm_ExSetHE(
    G17MSG *m,
    G17STAT *
        s); /* 0x4c87a0, handler of 0x1d: sets an event's times, stage and argument block */
struct RTPOINT;
int rt_PointCount(struct RTPOINT *p); /* 0x4bdaa0, rt.h */

extern int ai_NetPlayer;                       /* 0x1460af4 */
void ai_UpdateDesires(void);                     /* 0x47da80 */
void ai_UpdateCharacters(void);                /* 0x47e560 */
void ai_SetFirstMission(int owner, int type);  /* 0x4b3bd0 */
struct CMPARTY *cm_PartyById(
    int id); /* 0x4e50a0, the used party with the id: its record, 0 without */
struct CMPARTY *cm_AllocParty(void *src);   /* 0x4e5150 */
int cm_RemovePartyMember(int id, int who); /* 0x4e5210 */
/* the port's: the parties' shared lifetime (cmscene.c) */
int cm_EndParty(int id);                        /* ends the party id here: 0 when there is none */
/* the port's: whether this machine runs the party's cutscene once its hour has come (cmscene.c cm_RunsHere) */
void cm_SetRunsHere(const struct CMPARTY *p);
int cm_PartyRunsHere(const struct CMPARTY *p);
int cm_PartyPostponeArrived(const int *arg);    /* CMSYS_PARTY_POSTPONE's handler: 0 when the party is gone */
int cm_PartyAnswerArrived(const int *arg);      /* CMSYS_PARTY_ANSWER's: 0 when the run is not open */
int cm_TakeOverAnswered(int taken); /* 1: a death's family tree picked the heir taken, its party's answer */
int cm_RunsShared(const struct CMPARTY *p);      /* 1 when the party resolves in place on every machine */
/* the words of a shared run's own state: a kind that asks in phases (the trial, the auction) keeps there what it
   settled in those before */
#define CM_RUN_STATE_WORDS 32
/* a party's shared run as netsum hashes it: the tick its answers are taken until, the answer slots it waits for and
   those done, a bit each, the answers, the phase open, the party's generator between the phases and the kind's
   state */
typedef struct CMRUNSTATE {
  unsigned deadline, asked, answered;
  int answers[16];
  int phase;
  unsigned rnd;
  int state[CM_RUN_STATE_WORDS];
} CMRUNSTATE;
/* the shared run's stage of the party p (0 none), and its state when it has one */
int cm_PartyRunStage(const struct CMPARTY *p, CMRUNSTATE *s);
/* the tick's step of the shared runs (sv.c sv_SimTick): a run that asks ends when its humans are done or its
   deadline has passed */
void cm_PartyRunsTick(void);
/* 1 while the run of a party that asks (the council, a trial, a birth, a death, an auction) is open: single player's
   clock stands then
   (netrec.c), as the original's stood in its cutscenes */
int cm_PartyRunsHold(void);
/* the shared runs in a save (ls.c's game state block): per party record its id, stage and answers, in a block of
   its own the tick deadline, the slots asked and those done, and in a third the phase, the generator and the kind's
   state (0 at a load: from a save without them) */
#define CM_PARTY_RUN_WORDS 22
#define CM_RUN_TICK_WORDS 3
#define CM_RUN_PHASE_WORDS (2 + CM_RUN_STATE_WORDS)
void cm_SavePartyRuns(int w[CM_PARTY_RECORDS][CM_PARTY_RUN_WORDS], unsigned t[CM_PARTY_RECORDS][CM_RUN_TICK_WORDS],
                      int s[CM_PARTY_RECORDS][CM_RUN_PHASE_WORDS]);
void cm_LoadPartyRuns(const int w[CM_PARTY_RECORDS][CM_PARTY_RUN_WORDS],
                      const unsigned t[CM_PARTY_RECORDS][CM_RUN_TICK_WORDS],
                      const int s[CM_PARTY_RECORDS][CM_RUN_PHASE_WORDS]);
/* 1 while this machine owes the party p's cutscene after its end (netsum, local), else 0 */
int cm_PartyStageHere(const struct CMPARTY *p);
/* the outcome of the fight of the party record slot, until another party takes the record (cmfight.c): 0 none, else
   its head (party, winner, loot, the counts of the health pairs and of the weapons lost, the end's choice and value),
   the pairs (netId, health added) and the netIds whose weapons were lost */
int cm_FightOutcome(int slot, int *head, const int **health, const int **lost);
struct CMPARTY *cm_RunningCopy(int id);          /* the copy the party id's cutscene runs on here, 0 without */
/* 1 when this machine's player is a member of the party id: of the cutscene running here, else of the shared
   record while none runs. A machine's own part of a party's cutscene (its readies, its cut entries) goes by it, not
   by the player's link (AICHAR.partyId), which the party's messages write on every machine */
int cm_PartyIsOurs(int id);
void ord_AddGridAmount(int who, unsigned char kind, int *px,
                       int *py);  /* 0x4f8460, gv.h (ord.c) */
void ord_AdvanceRatingBase(void); /* 0x4f9c00, ord.c */
void gm_CountCharacters(void);    /* 0x4fdfd0 */
struct HEEVENT *he_NextEvent(void); /* 0x53e300 */
void ai_NotifyPlayerOfChar(struct AICHAR *cRec,
                           struct AICHAR *pRec); /* 0x5a9170 */
void lc_UpdateGoodsReserves(void);               /* 0x5ba750 */
void ai_ApplyOptions(void);                      /* 0x5d5e90 */
extern const int cm_SpeedTicks[]; /* 0x5edc10, the server's (src/zig/server/srv_c.zig), the ms of a game minute per
                                     speed level */
extern int cm_SpeedTick;          /* 0x60bd80, srv_c.zig's */
extern int
    cm_RunCharacters; /* 0x624570, 1: a later server time also updates the characters (cm_ExTime) */
extern int
    cm_RunRating; /* 0x624574, 1: a later server time also advances the rating base */
extern int
    cm_RunEvents; /* 0x624578, 1: a later server time also runs the event handlers */
extern int
    ai_MissionPartner; /* 0x6248a0, the netId of the other player in a network mission (-1 none; set by message 8, cleared by 10) */
extern struct D3FLMAP
    *d3_Terrain;             /* 0x633738, d3_fl.c: the current terrain map */
extern int ai_TradeMsgCount; /* 0x6f046c */
extern int ai_GameFlags;     /* 0x6f23f8 */
extern int cm_RequestedSaveSlot;    /* 0x6f25c8 */
#define CM_SAVE_SLOTS 0x10 /* the port's: the save slots a network save request may name, the window's last 15 */
extern char cm_RequestedSaveName[]; /* 0x6f25d0 */
extern unsigned int
    ai_nSeedMission; /* 0x75e120, the random seed of the missions (as mission.h) */
#define CM_SAVE_ACKS 8 /* cm_SaveAcks' slots */
extern int cm_SaveAcks[][2]; /* 0x76fa20 */
extern CMMEMBERSTATE cm_MemberStates[16]; /* 0x92cae0, the cutscene (fight) records */
extern int cm_DayEndRequest;      /* 0xf31144 */
struct D3SM;
struct D3FLMAP;
void d3sm_Build(
    struct D3SM *h,
    struct D3FLMAP
        *t); /* 0x45e620, d3_sm.c: void d3sm_Build(D3SM *, D3FLMAP *) */
void hmt_SetPendingElection(int v); /* 0x4ad1b0 */

struct CHACTION *ch_AddAction(struct CHARACTER *ch, unsigned int type,
                              ...);     /* 0x40b2f0, ch.h ch_AddAction */
struct G15TREE *veg_FindType(int type); /* 0x4bc5a0 */
int veg_Fits(struct G15PLANT *p, int x, int z, int size); /* 0x4bc710 */
void gm_SelectModelVariant(
    struct AICHAR *o); /* 0x4fb5a0, f3gm.c: the model variant of the object o */
struct CHARACTER *gm_PlaceOnStage(int id, int a, int b, struct D3VECTOR *p,
                                  struct D3VECTOR *ori); /* 0x4fbd10 */
struct AIOBJ *gm_FindObjectInst(int id);                 /* 0x4fe980 */
int gm_RemoveOwned(struct AIOBJ **list, int id);         /* 0x5000c0, f3gm.h */
#ifndef DATA_VIEWS_H
extern char init_SceneDirty[]; /* 0xfd7f75 */
#endif

char d3_SetLightKeyCB(struct D3OBJECT *obj, float *time); /* 0x449da0 */
struct GVYARD *gv_GrowGraveyard(struct AIBLD *o);         /* 0x4eff50 */
void gm_RefreshGoodsLists(unsigned p);                    /* 0x4ff190 */
void gm_AssignBuilding(struct AIBLD *b, unsigned master,
                       unsigned own); /* 0x502b60 */
void ai_DropObjectAt(struct D3OBJECT *obj,
                     struct D3VECTOR *target); /* 0x58feb0 */
extern const struct D3VECTOR4 d3_ZAxis; /* 0x5ebb74, (0, 0, 1), d3_vec.c */
extern struct VFSDIR *vfs_Root;         /* 0x6333fc */
extern char ai_aDataPathname[];              /* 0x75dca0 */

void ai_ResetJob(struct AICHAR *c);                      /* 0x47e940 */
void gm_MoveIntoHome(struct AICHAR *c, struct AIBLD *b); /* 0x4fda10 */
struct AIOBJ *gm_HomeObject(struct AIBLD *b);            /* 0x4fdc10 */
struct AICHAR *gm_SpawnCharacter(unsigned char flags, int p2, int p3,
                                 unsigned char p4, unsigned char p5,
                                 struct AIBLD *p6);   /* 0x4fddb0 */
struct AIOBJ *gm_QueryNext(void);                     /* 0x4ffcc0 */
struct AIOBJ *gm_BuildingMainObject(struct AIBLD *b); /* 0x501b50 */
void gm_FreeObject(struct AIOBJ *obj);                /* 0x5034b0 */
extern struct AIBLD *sv_PickedObject;               /* 0x75ec60 */
typedef struct G17B16 {
  char b[16];
} G17B16;

void ord_LoadStatistics(void *p);         /* 0x4f9020 */
void gm_ChooseHeadIcon(struct AICHAR *c); /* 0x4fb890 */
void gm_SetJob(int i, unsigned n);        /* 0x504790 */

extern char cm_ChatLogList[]; /* 0x75fba0 */
/* the port's: nonzero once the server has said that the games differ (CMSYS_DESYNC), on every machine at the same
   message; it stays set, as a game that agrees again may still differ where the hash does not look */
extern int cm_GamesApart;

void cm_PlaceFighter(struct AICHAR *c, struct D3VECTOR *pos,
                     struct D3VECTOR *rot, int v); /* 0x4cc720 */
void ai_ShowPurchaseNews(struct AICHAR *buyer, struct AICHAR *ownerRec,
                         struct AIBLD *bld, int value); /* 0x5a8c50 */

void cm_FighterAct(
    CMFIGHTORDER *f); /* 0x4d6ba0, the action of one fighter (message 0x55) */
void cm_FightSlotStop(CMFIGHTORDER *f);    /* 0x4d6f60 */
void cm_FightSlotCheer(CMFIGHTORDER *f);   /* 0x4d6f90 */
void cm_FightSlotPickUp(CMFIGHTORDER *f);  /* 0x4d7000 */
void cm_FightSlotPutDown(CMFIGHTORDER *f); /* 0x4d70a0 */
void cm_FightSlotWinner(CMFIGHTORDER *f);  /* 0x4d7150 */
int cm_Attack(CMMEMBERSTATE *rec, struct AICHAR *c,
              struct AICHAR *g);                /* 0x4d7360 */
int ai_InventoryHas(struct AICHAR *ch, int id); /* 0x5ba6b0 */
void cm_PlantEscapeFlag(CMFIGHTORDER *f);         /* 0x4d7190 */
void cm_ClearParty(int id);                     /* 0x4e5180 */
void ai_GameFrame(void);                        /* 0x591520 */

unsigned gv_RaiseDead(struct GVRAISE *m); /* 0x4f1200 */

void rt_FreePoints(RTPOINT *p);     /* 0x4bd9e0, rt.h */
RTPOINT *rt_CopyPoints(RTPOINT *p); /* 0x4bda00, rt.h */

CMLOBBYPLAYER *cm_LobbyRecord(int id);            /* 0x4cd380 */
void cm_LobbyAddChat(int id, int to, char *text); /* 0x4cd3c0 */
void cm_LobbyAddNote(const char *name, const char *text); /* the port's: a line of this game's own */
G18LOG *cm_LobbyChatFirst(void);                  /* 0x4cd480 */
G18LOG *cm_LobbyChatNextLine(void);               /* 0x4cd4c0 */
void cm_LobbyClearChat(void);                     /* 0x4cd500 */
int cm_LobbyAllReady(void);                       /* 0x4cd510 */
void cm_LobbyStart(
    int lobbyId,
    int value); /* 0x4cd580, opens the lobby from the hello answer */
unsigned int *cm_LobbyPlayerList(void); /* 0x4cd5d0 */
CMLOBBYPLAYER *cm_LobbyFindPlayer(
    int id); /* 0x4cd5e0, the lobby record of the player id, else a free one; 0 for id 0 */
CMLOBBYPLAYER *cm_LobbyMyPlayer(void);             /* 0x4cd5f0 */
int *cm_LobbyState(void);                          /* 0x4cd600 */
int cm_LobbyRequestList(void);                     /* 0x4cd610 */
int cm_LobbySetReady(int v);                       /* 0x4cd650 */
int cm_LobbyLeave(void);                           /* 0x4cd6a0 */
int cm_LobbySendChat(int to, char *text);          /* 0x4cd6e0 */
int cm_LobbyJoin(CMLOBBYPLAYER *p);                /* 0x4cd760 */
int cm_LobbyUpdatePlayer(CMLOBBYPLAYER *p);        /* 0x4cd7c0 */
int cm_LobbyRequestPlayer(int id);                 /* 0x4cd820 */
int cm_ExLobby(G17MSG *m, G17STAT *s);             /* 0x4cd870 */
AIWEAPON *ai_FindWeaponRecord(int id);             /* 0x4cd9d0 */
AIWEAPON *cm_CharWeaponAny(struct AICHAR *c);      /* 0x4cda00 */
AIWEAPON *cm_CharWeapon(struct AICHAR *c);         /* 0x4cda50 */
struct AIOBJ *cm_CharWeaponItem(struct AICHAR *c); /* 0x4cdac0 */
void cm_DiscardWeapons(struct AICHAR *c);          /* 0x4cdb20 */
char cm_FightWeaponLoss(struct AICHAR *c);         /* 0x4cdb80 */
float cm_FightStrength(struct AICHAR *c);          /* 0x4cdcf0 */
void cm_UpdateHandObject(struct AICHAR *c);        /* 0x4cde20 */
struct CMMEMBERSTATE;
struct CMFIGHTORDER;
struct CMFIGHTORDER *cm_FightOrderSlot(struct CMMEMBERSTATE *rec,
                                   struct AICHAR *c);         /* 0x4cdf00 */
struct CMFIGHTORDER *cm_FighterOrder(struct AICHAR *c);        /* 0x4cdf80 */
int cm_CellUsable(int x, int y);                              /* 0x4cdfe0 */
int cm_FindNearCell(int a, int b, int *ox, int *oy);          /* 0x4ce040 */
struct AICHAR *cm_FindFighter(int id);                        /* 0x4ce130 */
int ai_LedSelectBits(int idx, struct AICHAR *c);              /* 0x4ce170 */
float cm_CharObjDistXZ(struct AICHAR *c, struct D3OBJECT *o); /* 0x4ce1b0 */
float cm_CharCellDistXZ(struct AICHAR *c, int x, int y);      /* 0x4ce200 */
int cm_OtherSide(struct AICHAR *a, struct AICHAR *b);     /* 0x4ce270 */
int cm_Unseen(struct AICHAR *c); /* the port's: the shadow dagger's holder hidden from the other side */
int cm_Gone(struct AICHAR *c);   /* the port's: the fighter left the fight (his cheer hid him) */
struct CMBOMB *cm_LayBomb(struct D3VECTOR *p);                /* 0x4ce290 */
char d3sm_GetVertex(struct D3SM *h, int x, int z,
                    struct D3VECTOR *out);      /* 0x45f100, d3_sm.c */
float gm_HealthRatio(struct AICHAR *c);         /* 0x4fc8e0, f3gm.h */
float gm_GetSkill(struct AICHAR *c, int skill); /* 0x504ec0 */
int he_ShowNews(int pid, int fl, char *text, int unused, int ev,
                char *text2);         /* 0x53dda0 */
extern AIWEAPON ai_WeaponRecords[10]; /* 0x60c7c0 */
extern int cm_LobbyChatCount;         /* 0x6f0cd8 */
extern int cm_LobbyChatPos;           /* 0x6f0cdc */
extern int gm_AllowAll;               /* 0x6f2448 */
extern G18LOG cm_LobbyChat[15];       /* 0x935da0 */
extern int cm_ChatNxtLobby;          /* 0x9363f4 */
typedef struct CMLOBBYSTATE {
  int open;      /* 0x00, the lobby is open (cm_LobbyStart) */
  int changed;   /* 0x04, a lobby message came in (cm_ExLobby) */
  int closed;    /* 0x08, the lobby was closed (message 0x5f kind 3) */
  int unread[2]; /* 0x0c, no surviving code reads them */
} CMLOBBYSTATE;
extern CMLOBBYSTATE cm_LobbyStateFlags; /* 0x936400 */
extern unsigned int cm_LobbyLst
    []; /* 0x936420, the count then the eight player states (0x24 bytes) */
extern UDPSERVER cm_GameNet; /* 0x936460, the network game */
extern CMLOBBYPLAYER
    cm_LobbyPlayersArr[8]; /* 0x9364e0, the eight lobby player records */
extern CMJOIN
    cm_JoinChar; /* 0x9367a0, the joined character of a saved game (main_JoinNetworkGame) */
extern int
    cm_LobbyPlayerId; /* 0x9367d0, this player's lobby id (G17HELLOMSG.lobbyId) */
extern int
    cm_LobbyHelloValue; /* 0x9367d4, the hello answer's second value (G17HELLOMSG.value) */
/* the port's: the last hello was refused for another build or other game data than the host's (cm_WaitHello) */
extern int cm_HelloOtherVersion;

struct CMGRENADE *cm_ThrowGrenade(struct D3VECTOR *p, int x,
                                  int y); /* 0x4ce5d0 */
unsigned int cm_CutRandom(unsigned int n); /* 0x4e52f0, a random number below n */
/* the port's: the leader of the side id (AICHAR.sideId, CMFIGHT.attacker), 0 none */
struct AICHAR *cm_SideLeader(unsigned int side);
/* the port's: the leader of the side id (AICHAR.sideId, CMFIGHT.attacker), 0 none */
struct AICHAR *cm_SideLeader(unsigned int side);
/* the port's: the leader a fighter copy's side names (AICHAR.sideId), 0 none */
struct AICHAR *cm_SideOf(const struct AICHAR *c);
/* the port's: the sideId of the side the leader leads, AI_SIDE_NONE for none */
unsigned int cm_SideId(const struct AICHAR *leader);
/* the port's: whether the fighter copy c carries a ware */
int cm_FighterCarries(const struct AICHAR *c);
/* the port's: the body of the fighter copy c (AI_SCENE), 0 for a record that is no fighter copy */
struct CHARACTER **cm_FighterScene(const struct AICHAR *c);
unsigned char *cm_FighterSelected(const struct AICHAR *c);
extern struct SBBANK *cm_BombSounds; /* 0x6f0d14 */

void *cm_ObjectOwner(struct D3OBJECT *c);                       /* 0x4ceb70 */
void cm_WaitEventStop(int id);                                  /* 0x4ceb80 */
void cm_OpenCharInfoWin(struct CMMEMBERSTATE *a, struct AICHAR *c); /* 0x4cec30 */
void cm_UpdateCharInfoWins(struct CMMEMBERSTATE *a);                /* 0x4ced80 */
struct D3OBJECT;
struct D3RECT;
char d3if_ScreenBox(struct D3OBJECT *obj, struct D3RECT *r); /* 0x4486e0 */
int d2_WinOpenPic(int x, int y, int pic, int win);       /* 0x4731d0 */
void d2_SetObjValue(int obj, ...);                           /* 0x475cb0 */
extern int d2_LastWindow;                                    /* 0x6ed938 */
extern int cm_SkipEvents;                                    /* 0x6f0d8c */
extern int cm_CharInfoWindows[];                                /* 0x935d20 */

void cm_ShowDamage(struct AICHAR *c, int v, int kind); /* 0x4cedc0 */
void cm_UpdateDamagePops(void);                        /* 0x4cee20 */
void cm_InitDamagePops(void);                          /* 0x4cef80 */
void cm_ClearDamagePops(void);                         /* 0x4cefa0 */
void d2_MoveObj(int x, int y, int obj);            /* 0x46cda0 */
int d2_CreateScreenText(int x, int y, char *text); /* 0x473860 */
void d2_CloseView(int view);                           /* 0x4758f0 */
extern int cm_FightView;                               /* 0x60cb60 */
extern G18POP cm_DamagePops_arr[16];                       /* 0x9304c0 */

char d3if_ShowTree(struct D3OBJECT *obj, char show); /* 0x447300 */
extern int cm_FightOwner;                            /* 0x60cb5c */
extern struct AICHAR *
    cm_CutChar; /* 0x6f0d74, the character the player commands in the running cut scene */

void cm_DrawScrollArrows(void); /* 0x4cf370 */
int d2_DrawShape(int x, int y, D2SURF *surf, struct D2BANK *pic, int i); /* tl:0x46bb70 */
void d2_SetClipRect(int x0, int y0, int x1, int y1); /* 0x47cb40 */
extern const struct D3VECTOR4 d3_Origin; /* 0x5ebba4, (0, 0, 0), d3_vec.c */
extern float d2_ScreenScale;             /* 0x5fe708 */
extern struct D2SURF
    *d2_ScreenSurf;      /* 0x6ed924, the screen surface (d2.c defines it) */
/* dwords (tl:0xfe58f0 / 0xfe58f4, read with mov / fild dword) */
extern int d2_ScreenHVar; /* 0xfb9070 */
extern int d2_ScreenWidth; /* 0xfb9072 */

struct D3OBJECT *d3if_Pick(float x, float y, int mask, int one); /* 0x448630 */
struct D3SM;
char d3sm_Pick(struct D3SM *h, int sx, int sy, int *px, int *pz); /* 0x45f2b0 */
char d3if_Show(struct D3OBJECT *obj, char show);                  /* 0x4471b0 */
extern int cm_SelectedCount;                                      /* 0x6f0d08 */
extern struct D3OBJECT *cm_HoverObject;                           /* 0x6f0ce0 */
extern struct D3OBJECT *cm_PickMarker;                            /* 0x6f0cf0 */
extern struct D3OBJECT *ai_PickedObject;                          /* 0x6f22e8 */
extern struct AICHAR *ai_PickedChar;                              /* 0x6f22f8 */

void d2_SetObjText(int obj, char *text);    /* 0x4734d0 */
void d2_ScaleObject(int obj, int a);        /* 0x475e80 */
void d2_AddPointerItem(int id, int amount); /* 0x476b90 */
void d2_ClearPointerItems(void);            /* 0x476c70 */
extern int d2_ClickId;                    /* 0xf8a668 */
/* d2.h's D2CLICK_TEXT (the text link click id) for the units that see d2_ClickId only here (a macro, no
   declaration) */
#ifndef D2CLICK_TEXT
#define D2CLICK_TEXT 2
#endif
extern CMPORTRAIT cm_arPortraits[6];          /* 0x930400 */
extern D2OBJ *d2_Objs_ptr; /* 0xf8f080, 0x2ec bytes each (d2.c) */

int d2_CreateWinText(int x, int y, char *text, int win); /* 0x473650 */

struct SBSAMPLE *snd_QueueVoice(int id, struct SBBANK *bank, char *text,
                                int var, unsigned int delay); /* 0x4c27d0 */
extern struct D3OBJECT *ai_ClickedObject;                     /* 0x6f22e4 */
extern struct SBBANK *cm_AttackerClickVoices;                 /* 0x6f0d24 */
extern struct SBBANK *cm_DefenderClickVoices;                 /* 0x6f0d28 */

int cm_OrderAttack(struct CMMEMBERSTATE *rec, struct AICHAR *c, struct AICHAR *tgt,
                   int x, int z); /* 0x4cffd0 */
char d3_GetHeightAt(struct D3SM *h, struct D3VECTOR *pos, int *px, int *pz,
                    float *py); /* 0x45f170 */

int cm_OrderEscape(struct CMMEMBERSTATE *rec, struct AICHAR *c,
                   struct D3OBJECT *tgt); /* 0x4d0200 */

int cm_OrderConquer(struct CMMEMBERSTATE *rec, struct AICHAR *c,
                    struct D3OBJECT *tgt); /* 0x4d02d0 */
int cm_OrderWare(struct CMMEMBERSTATE *rec, struct AICHAR *c,
                 struct D3OBJECT *tgt); /* 0x4d0380 */

int cm_OrderToBestCell(struct CMMEMBERSTATE *rec, struct AICHAR *c); /* 0x4d0460 */
void cm_OrderWait(struct CMMEMBERSTATE *rec, struct AICHAR *c);      /* 0x4d0520 */
int cm_BestCellNear(struct AICHAR *c, int cx, int cy, int r, int *ox,
                    int *oy); /* 0x4d2170 */

char cm_OrderClick(struct CMMEMBERSTATE *rec, struct AICHAR *c); /* 0x4d0570 */

void cm_FightMouse(struct CMMEMBERSTATE *rec); /* 0x4d0740 */
struct SBSAMPLE *snd_PlayVoice(int id, struct SBBANK *bank, char *text,
                               int var); /* 0x4c2760 */
char d3if_SelectTextureSet(struct D3OBJECT *obj, struct D3SURF *surf,
                           unsigned char set, char reload); /* 0x446f30 */
extern struct SBBANK *cm_AttackerOrderVoices;               /* 0x6f0d34 */
extern struct SBBANK *cm_DefenderOrderVoices;               /* 0x6f0d38 */

void cm_ClearMarks(void);                          /* 0x4d08c0 */
struct AICHAR *cm_AddFighter(int id, char *dummy); /* 0x4d0920 */

void cm_CollectSceneChars(void);                          /* 0x4d0a30 */
char cm_CreateDummyFlag(struct D3OBJECT *obj, void *ctx); /* 0x4d0a80 */

int cm_FreeNetIdSlot(int *a); /* 0x4d0cd0 */
void ai_ArmGateGuards(
    CMPARTY *rec,
    unsigned char
        kind); /* 0x4d0cf0, arms the guards of the town gate event (the kind 0xb characters ai_KindBChars) */
void cm_ClearKind3MaskCB(struct D3OBJECT *o); /* 0x4d0f80 */
float gm_AddHealth(unsigned short id, int d); /* 0x4fca40 */

void cm_SetupFightScene(
    CMPARTY *rec); /* 0x4d0fa0, sets up the fight scene of a fight record */
struct SBBANK *snd_LoadVoiceBank(char *name, int a); /* 0x4c2830 */
void cm_LoadEventScene(
    char *
        name); /* 0x4e2e60, loads the scene file name into a free scene and fades it in */
void cm_ApplySeason(void);                    /* 0x4e3650 */
void d3sky_Init(struct D3SKY *s, char build); /* 0x45d690 */
struct D3SM *d3sm_Create(struct D3FLMAP *t, int size,
                         int mask); /* 0x45eeb0, d3_sm.h */
void gm_ShuffledBytes(unsigned char n, unsigned char *out); /* 0x505be0 */
int gm_BuildingSkill(
    struct AIBLD *b, unsigned k,
    int flag); /* 0x5092e0, f3gm.h (not includable here, cm.c lead comment) */
extern struct SBBANK *cm_FightSounds;          /* 0x6f0d0c */
extern struct SBBANK *cm_CrossbowSounds;       /* 0x6f0d10 */
extern struct SBBANK *cm_DaggerSounds;         /* 0x6f0d18 */
extern struct SBBANK *cm_PistolSounds;         /* 0x6f0d1c */
extern struct SBBANK *cm_SwordSounds;          /* 0x6f0d20 */
extern struct SBBANK *cm_AttackerAttackVoices; /* 0x6f0d2c */
extern struct SBBANK *cm_DefenderAttackVoices; /* 0x6f0d30 */
extern struct SBBANK *cm_AttackerTauntVoices;  /* 0x6f0d3c */
extern struct SBBANK *cm_DefenderTauntVoices;  /* 0x6f0d40 */
extern struct SBBANK *cm_AttackerPainVoices;   /* 0x6f0d44 */
extern struct SBBANK *cm_DefenderPainVoices;   /* 0x6f0d48 */

void cm_PlaceFighters(
    int *ids,
    char *
        side); /* 0x4d1c20, places the fighters of one side of the fight at their dummies */
void cm_FadeToBlack(void);           /* 0x4e3060 */
void cm_LeaveEventScene(void);      /* 0x4e30c0 */
void d2_CopyCaption(char *caption); /* 0x478870 */
char ch_FindFreeCell(struct D3SM *h, struct D3VECTOR *from, struct D3VECTOR *to,
                     int x, int z, int *px, int *pz, int max,
                     int flags); /* 0x4072a0, ch.h */

void cm_FightIntro(void); /* 0x4d1e00, the fight's intro: a random fight track and the cutscene "Kampf_Intro_Fluege" */
void cm_FightOutro(void); /* 0x4d1eb0, the outro: stops cm_FightAmbient and runs "Kampf_outro_flug" */
struct AICHAR *cm_NearestEnemy(
    struct AICHAR *c); /* 0x4d1f10, the enemy the fighter c goes for */
void snd_PlaySpecialTrack(char *name);   /* 0x4c23f0 */
extern int snd_MusicEnabled;             /* 0x6f2578 */
extern int sv_FrameMask;                 /* 0x760638 */
extern struct MSXTRACK *cm_FightAmbient; /* 0x6f0d4c */

float cm_ThreatAt(
    struct AICHAR *c, int a, int b,
    float
        limit); /* 0x4d2010, the threat at a height map vertex for the fighter c */

int cm_MostThreatenedCellNear(struct AICHAR *c, int cx, int cy, int r, int *ox,
                              int *oy);                     /* 0x4d22d0 */
char cm_CollectEscapeObject(struct D3OBJECT *o, void *ctx); /* 0x4d2450 */
struct D3OBJECT *cm_NearestEscapeObject(struct AICHAR *c);  /* 0x4d2490 */
char cm_CollectWareObject(struct D3OBJECT *o, void *ctx);   /* 0x4d2550 */
struct D3OBJECT *cm_NearestWareObject(struct AICHAR *c);    /* 0x4d25a0 */
char cm_CollectConquerPoint(struct D3OBJECT *o, void *ctx); /* 0x4d2650 */
struct D3OBJECT *cm_NearestConquerPoint(struct AICHAR *c);  /* 0x4d2680 */
extern int cm_PointCount;                                   /* 0x6f0d60 */
extern struct D3OBJECT *cm_PointList[];                     /* 0x930380 */

void cm_InitOrderChances(void);     /* 0x4d27a0 */
extern float cm_OrderChancesTbl[0xb4]; /* 0x9300a0 */

float *cm_OrderChancesFor(struct AICHAR *side); /* 0x4d2c00 */

float cm_OrderRating(struct AICHAR *c, int order); /* 0x4d2e30 */
void cm_GiveFightOrders(struct AICHAR *side);      /* 0x4d2f80 */

void cm_CarryOutOrder(struct CMMEMBERSTATE *rec, struct AICHAR *c); /* 0x4d3120 */
void cm_FallDownAction(struct CHACTION *a);                     /* 0x4d3300 */

int cm_CheckDeath(struct AICHAR *c); /* 0x4d3390 */

void cm_HitAction(struct CHACTION *a);           /* 0x4d3550 */
void cm_LayBombAction(struct CHACTION *ev);      /* 0x4d3980 */
void cm_ThrowBombAction(struct CHACTION *ev);    /* 0x4d3a30 */
void cm_CheerAction(struct CHACTION *ev);        /* 0x4d3ac0 */
void cm_PickUpAction(struct CHACTION *ev);       /* 0x4d3ae0 */
struct AICHAR *cm_CheckFightWinner(CMPARTY *rec); /* 0x4d3b30 */
int cm_LootStock(AIBLD *a, AIBLD *b, struct AICHAR *d,
                 struct AICHAR *t);             /* 0x4d3d10 */
int cm_FightRole(struct AIBLD *b);              /* 0x4d4050 */
int cm_LootList(int x, int y, int mode);        /* 0x4d4090 */
void cm_FightPortraits(int *ids, int x, int y); /* 0x4d4340 */
int cm_FightStartDialog(CMPARTY *a);             /* 0x4d4540 */
void cm_FightEndDialog(CMPARTY *a);              /* 0x4d4d70 */
int cm_CheckFight(CMPARTY *a);                   /* 0x4d60b0 */
void cm_FightFrame(struct CMMEMBERSTATE *r);        /* 0x4d6970 */
void cm_BuildFightUI(void);   /* 0x4d6a50 */
void cm_CloseFightUI(void);  /* 0x4d6b70 */
extern int d2_HelpX;     /* 0xfa5f00, d2's helper ints (include/d2.h) */
extern int d2_HelpY;     /* 0xfa5f04 */
extern int cm_SceneDeadline; /* 0x6f0d84 */
extern int cm_SceneTicks;    /* 0x6f0d80 */
extern int cm_SceneTimedOut; /* 0x6f0d88 */
extern int cm_FightTimeBar;  /* 0x60cb64 */
extern int cm_FightButton;   /* 0x60cb68 */
extern int cm_FightForm;     /* 0x6f0d64 */

extern int cm_TextBox;                /* 0x60d368 */
void cm_RunFight(CMPARTY *a);          /* 0x4d63e0, runs a fight record */
unsigned int cut_GetRandSeed(void);   /* 0x4e52c0 */
void cut_RandSeed(unsigned int seed); /* 0x4e52a0 */
char d3_SetLightSet(unsigned int set, float t, float scale,
                    char calc); /* 0x449de0 */
extern int cm_SceneDuration;    /* 0x60d364 */
extern int cm_FightFixedLight;  /* 0x6f244c */
void cm_SendPartyNote(struct AICHAR *a, CMPARTY *b, char *text,
                      char *extra); /* 0x4e48b0 */

void gm_ChangeBuildingCondition(struct AIBLD *b, int d); /* 0x50cad0 */

int d2_OpenForm(int x, int y, char *name); /* 0x4741f0 */
int d2_SetForm(int view, int n);               /* 0x475f70 */
int d2_GetWinObj(int view, int idx, int k);    /* 0x475b80 */
int io_PrintText(intptr_t fmt, ...);           /* 0x515960 */
int cm_MessageBox(
    intptr_t id,
    int flags); /* 0x4e5470, a message box for the text id with the flags (see cm.c) */
int gm_CartGoodsList(struct AIOBJ *c, struct AIGOODSLIST *out); /* 0x50aa00 */
extern struct D2WIN
    *d2_LastWindowPtr; /* 0x6ed980, window created last (d2.c) */

int cm_LootCarts(CMPARTY *a, AIBLD *b, struct AICHAR *d, float f); /* 0x4d3ea0 */
float gm_GoodsPrice(unsigned id, unsigned char p); /* 0x5089c0, a price */
int gm_CharCash(struct AICHAR *ch);           /* 0x509e60 */

void cm_RunCutOrders(CMMEMBERSTATE *rec); /* 0x4d76a0 */

/* the port's: the fight's shared simulation (docs/simulation.md, the fight between machines): every machine builds
   the fight when its party's run opens (cm_FightOpen) and steps it per tick alike (cm_FightTick) from the start
   dialog's end (cm_FightBegin) until a winner or the deadline. One fight at a time */
typedef enum {
  CM_FIGHT_NONE,    /* no fight built */
  CM_FIGHT_SETUP,   /* built, the start dialog's phase open */
  CM_FIGHT_RUNNING, /* the simulation steps */
  CM_FIGHT_OVER     /* decided: nothing more is taken */
} CMFIGHTPHASE;
#define CM_FIGHT_MEMBERS 16 /* CMPARTY.members */
#define CM_FIGHT_CARTS 3    /* CMPARTY.fight.carts */
#define CM_CART_WARES 3     /* the goods of a cart the scene shows as "WARE_0<n>" (cm_SetupFightScene) */
#define CM_FIGHT_WARES (CM_FIGHT_CARTS * CM_CART_WARES)
/* the port's: a good's holder in the fight (cmfight.c cm_WareHolder), where the original wrote AIOBJ.belongsTo */
typedef struct CMFIGHTWARE {
  int objId;
  int holder;
} CMFIGHTWARE;
typedef struct CMFIGHTSIM {
  CMFIGHTPHASE phase;
  int partyId;           /* the last fight built, kept after its end for its presentation */
  unsigned int clock;    /* the simulation's ticks since its start */
  unsigned int ordersAt; /* the clock of the computers' next orders (cm_GiveFightOrders) */
  int settled;           /* the start dialog settled it: no fight */
  int loot;              /* the start dialog's loot (cm_FightLootValue): -1 a refused offer */
  int nWares;
  CMFIGHTWARE wares[CM_FIGHT_WARES];
} CMFIGHTSIM;
/* the port's: what a fight booked, for netsum's fight table, by its party's record until another party takes the
   record (cmfight.c cm_FightOutcome): its winner, the start dialog's loot, each fighter's health carried back, the
   weapons lost and the end's choice and value */
typedef struct CMOUTCOME {
  int set; /* 0: none */
  int party;
  int winner;
  int loot;
  int nHealth;
  int health[2 * 32]; /* netId, the health added */
  int nLost;
  int lost[32]; /* netIds */
  int end;      /* the capture's choice, -1 none */
  int endValue; /* the loot, robbery or bounty the end booked */
} CMOUTCOME;
/* the port's: the end's outcome as every machine booked it (cm_FightFinish), which the end dialog shows on the
   members' machines: the bookings move the carts' and the stores' goods at once, where the original's dialog listed
   them before its owner's messages moved them */
#define CM_END_GOODS 48
typedef struct CMFIGHTEND {
  int booked;
  int choice; /* the capture: the attacker's (cm_MessageBox's n) or the computer's k; -1 none */
  int money;  /* the robbery's share of the defender's money */
  int nGoods; /* the robbery's goods: id, count */
  int goods[CM_END_GOODS][2];
  int nCart; /* the carts' goods before the end: id, count, holder (cm_WareHolder) */
  int cart[CM_END_GOODS][3];
} CMFIGHTEND;
/* a fight's walk map's cells at most: the original's bound of a scene's saved ground (ch.c ch_arGround1) */
#define CM_FIGHT_GROUND 65536
/* a bomb laid in a fight (cm_LayBomb); its object "ob_BOMBE" is the fight's View's */
typedef struct CMBOMB {
  int laid;          /* 0: a free slot */
  unsigned int time; /* the fight's clock when it was laid */
  float x, y, z;     /* where it lies */
} CMBOMB;
#ifndef WORLD_OPAQUE /* the sim's translation takes no record with a character by value */
/* the port's: a fight's state (docs/simulation.md, the fight between machines), the original's globals of its one
   fight; cmfight.c keeps one store per fight slot, the kept one and the idle one */
typedef struct CMFIGHT {
  CMFIGHTSIM sim;
  CMPARTY rec; /* the party record as the fight opened, its gone characters dropped */
  struct AICHAR fighters[32];
  CMMEMBERSTATE cuts[CM_FIGHT_MEMBERS]; /* the members' orders: the fight's own, apart from cm_MemberStates */
  unsigned int attacker, defender; /* the sides' leaders by their sideId (cm_SideId) */
  unsigned int winner;
  unsigned int rng;                   /* cm_CutRandom's generator while the fight's code runs */
  int nFlags; /* the flags the scene's dummies got (cm_PlaceFlagObjects), their objects the fight's View's */
  int holders[32]; /* by flag: the fighter who took it, his place in fighters plus 1, 0 none */
  CMBOMB bombs[32];
  float cellScale, defenseFactor;
  int paused, orderTicks, attackerRole, defenderRole;
  unsigned int autoAt[32];
  CMOUTCOME outcome;
  int groundSize; /* its walk map's size as built, 0 none */
  int ground[CM_FIGHT_GROUND]; /* its walk map's ground types as built (cm_FightGround) */
  CMFIGHTEND end;
} CMFIGHT;
/* the store selected: the fight whose code runs, else the one this machine shows, else the idle store */
extern CMFIGHT *cm_Fight;
/* the selected fight's sides' leaders and its winner, 0 none */
struct AICHAR *cm_FightAttacker(void);
struct AICHAR *cm_FightDefender(void);
struct AICHAR *cm_FightWinner(void);
int cm_FightSceneOf(const CMFIGHT *f); /* this machine's scene slot of the fight, -1 none (cmfight.c CMFIGHTVIEW) */
#endif
/* the members' fight records (orders), shared: the fight's own, apart from the cutscenes' cm_MemberStates */
/* nonzero inside the simulation's step: the fight's own messages (cut entries, fight commands, walks) are its
   effects, applied on this machine at the step's end, as every machine of the fight makes them (cm_FightQueue) */
extern int cm_FightLocal;
int cm_FightQueue(G17MSG *m);
void cm_FightFlush(void);
void cm_FightTick(void);
int cm_FightPauseArrived(const int *arg); /* CMSYS_FIGHT_PAUSE's handler: 0 when it is not for the fight */
int cm_FightIsShared(int partyId);        /* 1 while the party's fight is built */
/* the fight's shared run (cmscene.c cm_SharedKinds[CM_PARTY_FIGHT]), on every machine */
int cm_FightOpen(CMPARTY *a); /* its opening: 1 when it is built and asks its start dialog, 0 when it ended at once */
int cm_FightSettle(CMPARTY *a, const int *answers); /* the start dialog's end: 1 when settled (no fight) */
int cm_FightCaptures(CMPARTY *a); /* the fight's end asks its attacker what he does with the building taken */
/* the end dialog's bookings, from the run's generator; answer: the capture's (cm_MessageBox's value), -1 none */
void cm_FightFinish(CMPARTY *a, int answer);
/* the phases of a fight's run */
#define CM_FIGHT_PHASE_START 0   /* the start dialog */
#define CM_FIGHT_PHASE_RUN 1     /* the simulation */
#define CM_FIGHT_PHASE_CAPTURE 2 /* the end dialog's capture */
void cm_FightBegin(CMPARTY *a);                     /* the simulation runs from this tick */
int cm_FightBusy(const CMPARTY *a);                 /* 1 while its simulation has not ended */
void cm_FightClose(CMPARTY *a);                     /* its end: the health carried back, the scene left */
/* a fight's slot is free and none of a's fighters is in a fight built */
int cm_FightCanOpen(const CMPARTY *a);
/* a fight is built (its run open): no save then, as the original made none during a fight (docs/saves.md) */
int cm_FightsRunning(void);
void cm_FightResetAll(void); /* a new or loaded game */
void cm_FightMarkFought(struct AICHAR *c);         /* the fighter's character fought (AI_STANDING_FOUGHT) */
int cm_FightSelectParty(int id); /* the fight of the party id is selected: 1, else 0 */
void cm_FightSelectRest(void);   /* the fight this machine shows is selected */
/* a message of the party id's fight runs with its state, generator and scene: -1 for none, else the value for
   cm_FightLeaveParty, which ends it */
int cm_FightEnterParty(int id, int *scene);
void cm_FightLeaveParty(int was, int scene);
#define CM_FIGHTS 8 /* the fights at once: MAIN_NET_PLAYERS_MAX (cmfight.c) */
int cm_FightSelectSlot(int k, unsigned int *rng); /* netsum: the fight slot k is selected; 1 when built */
/* netsum: the thrown bomb i of the fight selected, its flight's object and target cell: 1, else 0 */
int cm_FightGrenade(int i, struct D3OBJECT **obj, int *x, int *y);
/* netsum: the flag i of the fight selected is a field ("sp_CONQUER"): 1 and its holder's netId, -1 none; else 0 */
int cm_FightField(int i, int *holder);
int *cm_FightGround(const struct D3SM *hmap); /* a fight's walk map's ground as built (ch_RestoreGround), else 0 */
void cm_FightActionCB(struct CHACTION *a);   /* a fight body's action callback, with its fight's state */
/* the fight's countdown in cm_SceneTick's periods (the original's cm_SceneDuration for it) */
#define CM_FIGHT_TIME 200
/* the fight's intro cutscene (cutscenes\kampf\Kampf_Intro_Fluege.esc) as it plays */
#define CM_FIGHT_INTRO_MS 20000
int cm_HumanPlaying(const struct AICHAR *c); /* cmscene.c: a human whose player plays */
void cm_AnswerParty(int id, int slot, int value, int mask); /* cmscene.c: an answer while the party's run is open */
void cm_AnswerDone(int id);   /* cmscene.c: this machine's player is done with the party's questions */
int cm_FightAsking(int id, int phase); /* cmscene.c: the fight's run asks in its phase */
/* cmscene.c: a question of the party id is open on this machine from cm_QuestionBegin (0: its run ended) to
   cm_QuestionEnd; the run's phase end closes its dialogs (cm_QuestionOpen 0 then) */
int cm_QuestionBegin(int id);
int cm_QuestionOpen(void);
void cm_QuestionEnd(void);
void cm_RunFightCommand(int cmd, CMFIGHTORDER *slot); /* message 0x55's command, without the sender's placement */
/* cm_SceneTick's period (cmscene.c tb_OpenFunction): a scene's countdown (cm_SceneDuration) counts these */
#define CM_SCENE_TICK_TICKS 0x46

extern int cm_ScenePartyRuns;                          /* 0x6f0d7c */
struct MSXTRACK *msx_PlayAmbient(char *name, int vol); /* 0x4243f0 */
void cm_FightLoop(struct CMMEMBERSTATE *a, int ctx);       /* 0x4d88c0 */

extern struct CHARACTER *cm_SceneChars[16]; /* 0x92ca80 */
extern unsigned int cm_FightStart; /* 0x6f0da4, fight start (d3_Time) */
void *d2_SetFont(int font);        /* 0x476030 */
void d2_DrawTextBox(int x, int y, int w, int h, D2SURF *surf, char *text,
                    unsigned int flags);      /* 0x46f1a0 */
extern int d2_TextDrawnW;                     /* 0x6ed968 */
extern int d2_TextDrawnH;                     /* 0x6ed96c */
void cm_ClearSceneChars(void);                /* 0x4d8b30 */
void cm_DrawFightTime(void);                  /* 0x4d8b50 */

int cm_DeleteChar(struct CHARACTER *a); /* 0x4e3250 */

void d2_SetObjFont(int obj, int font); /* 0x4760b0 */

/* ---- declarations of cut.c (joined) ---- */
/* Declarations of cut.c (the cutscene code 0x4d8c70..: council sessions, duels, executions; tag "cut_MainDuell()"). Names are ours. */

extern int
    cm_TallyYes; /* 0x6f0d6c, the "yes" pictures of the deposition tally */
extern int cm_TallyNo; /* 0x6f0d68, the "no" pictures of the deposition tally */
extern int
    cm_TallyAbstain; /* 0x6f0d70, the abstentions of the deposition tally */
struct LCAMOUNTROW;
void cm_StackPicture(struct LCAMOUNTROW *o);             /* 0x4d8c70 */
void cm_TallyStack(int b, int c);                        /* 0x4d8cb0 */

typedef struct
    G22ENT { /* 0x18 bytes, one participant of a session (amt_GetColumnOffices) */
  int unk00;
  int id; /* 0x04, character id */
  int unk08;
  int flag;         /* 0x0c */
  signed char kind; /* 0x10, 2 = candidate, 3 = voter */
  char pad[7];
} G22ENT;
extern struct D2PIC *d2_Pics;                                   /* 0x6ed918 */
struct SBBANK *cm_LoadVoiceBank(char *name, int a);             /* 0x4e3270 */
void cm_PlaySpecialTrack(char *a);                              /* 0x4e3620 */
int amt_GetColumnOffices(int col, int max, struct AMTOFFICE *out); /* 0x4e6fc0 */
void d2_SetViewEnabled(int view, int on);                       /* 0x475590 */
struct SBSAMPLE *cm_QueueVoice(int id, struct SBBANK *bank, char *text, int var,
                               unsigned int delay); /* 0x4e32d0 */
void cm_RunSceneTicks(int a);                        /* 0x4e3570 */
int amt_SendOfficeMessage(unsigned char a, struct AICHAR *b, struct AICHAR *c,
                          int d, unsigned char e); /* 0x4e6680 */
int cm_StartEventArg(char *name, char *cmd);       /* 0x4e2c30 */
void cm_WaitEvent(int a);                           /* 0x4e2c70 */
int cm_UnloadVoiceBank(
    struct SBBANK *
        a); /* 0x4e3290, drops the reference of the voice bank a (0 in the replay mode) */
void cm_WaitEventFull(int a);                        /* 0x4e2d40 */
void cm_EndSpecialTrack(void);                      /* 0x4e3640 */
void ai_CampaignStep(int a, void *b, int c, int d); /* 0x576040 */
void cm_RunCouncilSession(CMPARTY *a);               /* 0x4d8e20 */
extern int
    cm_DialogFrameFlags; /* 0x60d360, the frame wait of the dialogs (0x5309a0) */
/* the running scene's frame: a wait for an own message inside the scene draws these (cm_AwaitSlot) */
#define CM_SCENE_FRAME (cm_DialogFrameFlags | SV_FRAME_SCENE)
int cm_DialogTimer(int dlg, int a, int c); /* 0x4e53e0 */
struct AICHAR;
int ai_TrustedOfFour(unsigned char k, struct AICHAR *p, int *ids,
                     int *out); /* 0x4aad30, poker.c */
int amt_GetOffice(
    unsigned char i,
    struct AMTOFFICE
        *out); /* 0x4e6f30, amt.c (this unit calls it through amt_GetOfficeI) */
int amt_GetKind(int k, struct AMTKIND *out); /* 0x4e6f80 */

int cm_AskDeposeVote(struct AICHAR *a, struct AICHAR *b, struct AICHAR *c,
                     int *out); /* 0x4da9e0 */
int cm_AskElectVote(unsigned char office, struct AICHAR *b, int *ids,
                    int *click);                         /* 0x4dab50 */
void cm_SessionAskPlayer(CMMEMBERSTATE *r, void *ctx); /* 0x4dada0, ctx: the CMSESSIONREQ */

extern int cm_DuelOver;            /* 0x6f0d94 */
extern struct AICHAR *cm_DuelLeftPtr; /* 0x92bca4 */
extern unsigned char cm_DuelScore
    [2]; /* 0x6f0da8, the damage taken by the left / right duellist */
extern unsigned char
    cm_DuelLeftInsultWon; /* 0x6f0daa, the left duellist won the insult round */
extern unsigned char
    cm_DuelRightInsultWon; /* 0x6f0dab, the right duellist won the insult round */
extern unsigned char
    cm_DuelLeftRollWon; /* 0x6f0dac, the left duellist won the roll round */
extern unsigned char
    cm_DuelRightRollWon; /* 0x6f0dad, the right duellist won the roll round */
struct CMMEMBERSTATE *cm_MemberStateById(
    int id); /* 0x4e50e0, the member state cm_MemberStates whose memberId is id; 0 without */
void cm_WaitTicks(int a);                        /* 0x4e3420 */
void cm_SinkDownAction(struct CHACTION *a);     /* 0x4de4b0 */
int cm_DuelSinkDown(struct AICHAR *c, int dmg); /* 0x4de530 */
void cm_DuelRound(struct AICHAR *a, struct AICHAR *b);     /* 0x4de900 */
extern int cm_DuelVariantCount;                             /* 0x60d370 */
extern int cm_DuelVariantPos;                               /* 0x6f0db0 */
extern int cm_VariantsDuel[];                               /* 0x92bcc0 */
void gm_Shuffled(unsigned char n, int *out);                /* 0x505ca0 */
void cm_DuelInitVariants(int n);                            /* 0x4de5e0 */
int cm_DuelVariant(int n);                                  /* 0x4de610 */
void cm_DuelShotAction(struct CHACTION *a);                 /* 0x4de640 */
extern struct AICHAR *cm_DuelRightPtr;                         /* 0x92bca0 */
void cm_ResetMemberStates(CMPARTY *party);                        /* 0x4e36a0 */
char d3_SetFogSet(unsigned int a, unsigned int b, float t); /* 0x44a170 */
int cm_StartScript(
    char *
        name); /* 0x4e2bf0, loads the script name (evt_Load), runs it and returns its id */
struct SBSAMPLE *cm_PlayVoice(
    int id, struct SBBANK *bank, char *text,
    int var); /* 0x4e32b0, plays the voice sample of speaker id in bank (text, var pick the sample); 0 in the replay mode */
void cm_StopScript(int a);   /* 0x4e2d90 */
void cm_RunDuel(CMPARTY *m); /* 0x4ded10 */

int cm_DuelAftermath(CMPARTY *m);                  /* 0x4dfa20 */
void cm_DuelRoundDialog(CMMEMBERSTATE *r, CMPARTY *m); /* 0x4dfcb0 */
void cm_DuelChooseRound(
    CMMEMBERSTATE *,
    CMPARTY
        *); /* 0x4dfdd0, the duel round dialog of the party scene (r, the duel record m) */
void cm_DuelAskAI(CMMEMBERSTATE *r, void *ctx);      /* 0x4dff80 */
void cm_DuelAskPlayer(CMMEMBERSTATE *r, void *ctx);  /* 0x4dfff0, ctx: the party */
void cm_RunPictureShow(CMPARTY *m);              /* 0x4e0010 */

int cm_ExecutionAftermath(CMPARTY *m); /* 0x4e0040 */

void cm_CreateSceneSky(char *tex); /* 0x4e32f0 */
void cm_StartSceneRain(
    int a); /* 0x4e33d0, remembers the result of 0x413b30(a) in 0x6f0dbc */
void cm_StopSceneRain(void);      /* 0x4e33f0 */
void cm_DestroySceneSky(void);    /* 0x4e3390 */
void cm_RunExecution(CMPARTY *m); /* 0x4e01e0 */
int cm_CheckWedding(CMPARTY *m);  /* 0x4e0580 */
int cm_EndWedding(void *arg);    /* 0x4e06d0 */
int cm_RunSceneTicksOrClick(int ticks, int (*cb)(void *),
                            void *arg);                       /* 0x4e3490 */
int cm_WaitEventOrClick(int a, int (*cb)(void *), void *arg); /* 0x4e2cc0 */
void cm_RunWedding(CMPARTY *m);                                /* 0x4e0770 */

int cm_CheckBirth(CMPARTY *m); /* 0x4e0e90 */
extern struct D2INPUT
    *d2_FocusedInput;         /* 0x6ed9dc, the focused input (as d2.h / rt.h) */
extern int cm_TutorialActive; /* 0x6f2438 */
void snd_ClearQueue(void);    /* 0x4c01b0 */
void d2_CentreViewWindows(int view); /* 0x475600 */
void cm_RunBirth(CMPARTY *m);         /* 0x4e0f70 */
int cm_DeathSceneCheck(CMPARTY *m);   /* 0x4e1220 */
struct AICHAR;
void gm_ForfeitEstate(
    struct AICHAR *c, char *out,
    int flag); /* 0x506e70, the character c forfeits its estate after a lost fight; the announcement into out */
void ai_FamilyTreeWindow(int param_1, unsigned char param_2, intptr_t param_3,
                         int param_4); /* 0x5c4150 */
void cm_RunDeath(CMPARTY *m);           /* 0x4e1250 */

int gm_GetWorth(unsigned short id);       /* 0x50a640 */
void d2_SetObjEnabled(int obj, int on);   /* 0x475e40 */
void cm_SetViewEnabled(int view, int on); /* 0x4e2bd0 */
int cm_StopGroupScripts(void);            /* 0x4e2dc0 */
void cm_WaitGroupScripts(void);           /* 0x4e2e00 */
void snd_EndSpecialTrack(void);           /* 0x4c2480 */
extern struct D3TRAIN *cm_SceneRain;      /* 0x6f0dbc */
extern struct D3SKYLAYER
    *cm_SkyLayer; /* 0x6f0db4, the layer of cm_CreateSceneSky's sky */
extern struct D3SKY
    *cm_SceneSky; /* 0x6f0db8, the scene's sky (cm_CreateSceneSky) */
struct D3SKY;
struct D3SKYLAYER;
void d3sky_DeleteLayer(struct D3SKY *s, struct D3SKYLAYER *l); /* 0x45d800 */
void cm_ShowPartyTexts(CMPARTY *party);                          /* 0x4e37a0 */
struct D3SKY;
struct D3SKY *d3sky_Create(float horizon, float fogstart,
                           float fogscale); /* 0x45da30 */
/* d3sky_CreateLayer (0x45d880): declared in cm's head after d3.h (its D3TEXFLAGS parameter is passed by value) */
void d3sky_SetLayerSpeed(struct D3SKY *s, struct D3SKYLAYER *l,
                         float speed); /* 0x45d960 */
void d3sky_FadeLayer(struct D3SKY *s, struct D3SKYLAYER *l, unsigned char alpha,
                     float time);   /* 0x45d9a0 */
extern struct D2FADE *cm_SceneFade; /* 0x6f0da0, the fade 0x4e3060 started */
extern int cm_SceneDepth;           /* 0x6f0d9c, the scene nesting depth */
extern int
    cm_SceneEnterScript;  /* 0x60d36c, -1 or the object waited for (0x4284a0) */
extern int evt_LastId;    /* 0x5f8438 */
extern int d3t_CamMoving; /* 0x6310e4 */
struct CHARACTER *cm_CreateChar(char *name,
                                struct D3VECTOR *pos); /* 0x4e3230 */
void cm_RunBankruptcy(CMPARTY *m);                      /* 0x4e1700 */
int cm_CheckAuction(CMPARTY *m);                        /* 0x4e19a0 */

struct AIDEC;
int gv_GetTableRecord(int i, struct AIDEC *out); /* 0x4f2720 */
int sb_IsPlaying(struct SBSAMPLE *s);            /* 0x426f20 */
void msx_StopAmbient(struct MSXTRACK *t);        /* 0x4244b0 */

int gm_ConvertMoney(int a, unsigned char k);      /* 0x5085b0 */
int gm_PlayerFactor(int a, unsigned char k);      /* 0x5085f0 */
void cm_ShowObjectScene(struct AIBLD *o, int id); /* 0x4e2910 */

int d2_ClearSurface(struct D2SURF *surf); /* 0x4796c0 */
void d2_BlitPart(int sx, int sy, int w, int h, struct D2SURF *src, int x, int y,
                 struct D2SURF *dst);  /* 0x479480 */
void d2_ReleaseFade(struct D2FADE *f); /* 0x476860 */
struct D2FADE *d2_StartFade(int x, int y, int w, int h, char *name, int dur,
                            unsigned int flags); /* 0x4767d0 */
char d3_InflateScene(unsigned int flags);        /* 0x43deb0 */
extern unsigned int d3_SceneFlags;               /* 0x63349c */
extern unsigned int cm_SceneInflateFlags;        /* 0x6f0d98 */

char d3_LoadScene(char *name, void *f,
                  void (*progress)(int a, int i, int n)); /* 0x44be60 */
void d3fl_SetShift(struct D3FLMAP *map, unsigned char shift,
                   char light); /* 0x446dc0, d3_fl.c */
void d3if_Prerender(char map);  /* 0x447860 */

extern int cm_PartyTurn; /* 0x6f0d78 */

void cm_ExecCutscene(CMPARTY *party); /* 0x4e4060, runs the scene party m */
int cm_UpdateParties(
    void); /* 0x4e4060's caller: runs every done party within its hour (cm_ExecCutscene) */
/* the port's: the parties' decisions before their time, in the minute step on every machine (cmscene.c) */
void cm_DecideParties(void);
int cm_IsPartyMember(
    int id,
    CMPARTY *
        party); /* 0x4e4870, 1 when the character id is one of the scene party m's members and still exists */
void gm_AddTime(struct AITIME *c, int hours, int mins, int secs); /* 0x4fe140 */

void ai_DebugDumpPerson(
    struct AICHAR *c); /* 0x4e5bf0, the debug dump of a person */
struct CMPARTY *cm_FindPartyOfKind(
    int a,
    int b); /* 0x4e5050, the used party of the kind a with the thing b: its record, 0 without */
void cm_InitScenes(
    void); /* 0x4e5770, clears the party records and registers the 12 scene kinds */

extern unsigned int cut_RandomState; /* 0x92c4e0, the random seed of the scenes */
/* the generator cm_CutRandom draws from: cut_RandomState, a fight's own while its code runs (cmfight.c) */
extern unsigned int *cut_Random;
extern int cm_DialogStart;         /* 0x6f0dc0 */

extern int cm_DialogLength; /* 0x60d374 */

int d2_CreateRadioGroup(int n, ...); /* 0x46c490 */
void d2_RadioAdd(int g, int obj);    /* 0x46c560 */
void d2_RadioSelect(int g, int sel); /* 0x46c630 */
void d2_MenuNavigate(int g);         /* 0x46c6c0 */
void d2_RaiseViewWindows(int view);  /* 0x4741a0 */
void d2_RadioClear(int g);           /* 0x46c600 */
extern char cm_MessageBoxOpen;       /* 0x6f0dc4 */

extern CMKIND cm_KindsArr
    []; /* 0x92c500, the scene kind table (12 of 0x14 bytes): run, callbacks, flag, check */
void d3io_NoopCallback(void *t); /* 0x44ee40 */

extern char ai_CharKindNames[][24]; /* 0x60eae0, the names of the NPC kinds */

extern float cm_SpeedFactor; /* 0x5f1290 */
extern int ch_LowPoly;       /* 0x631064 */
extern int cm_StoredScene;    /* 0x925510 */
extern int cmscene_SavedGroupNo;  /* 0x92cac0 */
extern char cm_SceneState[]; /* 0x92c600, 0x480 bytes of scene state */
extern unsigned char d3_FogByDistance; /* 0x6334a5 */
extern char
    d2_TitleCopyArr[0x80]; /* 0xf8aae0, the d2 caption / status text buffer */
extern unsigned short cm_DisabledObjsArr[];  /* 0x92bee0 */
void d2_SetPointerSprite(int a, int pic); /* 0x476f80 */

/* copy of am.h's AI_ZERO (the headers do not compile together) */
/* The engine's clear (d3.h D3_ZERO; the original's was inline asm). */
#define AI_ZERO(dst, size) { memset((dst), 0, (size)); }

/* the same with a pointer variable or `&global` as the destination */
#define AI_ZERO_AT(var, size) { memset((void *)(var), 0, (size)); }

#endif
