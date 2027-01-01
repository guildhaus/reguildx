struct AITIME;
/* ai.h -- the AI unit (ai.c, 0x47d9e0..0x48e070; "ai_" strings: ai_CalcMeisterWache, ai_CalcAngriff,
   ai_CalcMeisterDiebe, ai_MeisterTrade, ai_MeisterCollectTrans, ai_MeisterTradeFernEinkauf ...). Original file name
   unknown. Names are ours except the ones taken from the strings; the layouts only hold the fields the AI code
   touches. Unified in round 21 from the headers of the round 19 / 20 files and in round 22 (ai2) from the views of
   the round 21 files (AIEN / AIS / AIENX / AISLX / AICHX / AIBLD / AIJOBX / AIBTYPEX / AIOBJT / AIWATCHW / AIINFOW
   are now fields of the types below). Where two files named the same field differently, an anonymous union keeps
   both names (one offset, one type). */
#ifndef AI_H
#define AI_H

#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif

#pragma pack(push, 1)
#include "ai_bld.h" /* AIBLD */

/* AIOBJPROTO: ai_types.h */

/* AIBLDPROTO: ai_bld.h */
#pragma pack(pop)

#include "ai_types.h" /* AITIME, AISTORE, AIOBJ */

#include "ai_char.h" /* AICHAR */
#include "world_ro.h"

typedef struct
    AIENTRY {  /* 0x58 bytes, ai_arEntries[32]: a good the workshop makes */
  int item;    /* 0x00, index into ai_ObjProtos */
  int slot[4]; /* 0x04, indices into ai_Slots */
  AIBLD *bld;  /* 0x14, where to buy it */
  void *store; /* 0x18 */
  union {
    int need1c; /* 0x1c */
    int unk1c;  /* 0x1c */
  };
  union {
    int need20; /* 0x20 */
    int unk20;  /* 0x20 */
  };
  float
      cost; /* 0x24, production cost per unit: materialCost + objectValue (ai_CalcEntryCost) */
  float
      materialCost; /* 0x28, cost of the needed goods per unit: their slot prices * need / batch */
  float objectValue; /* 0x2c, gm_ObjectValue(item) */
  float price;       /* 0x30, the good's sale price (gm_GoodsPrice) */
  float
      margin; /* 0x34, sort key and profit per unit: (price - cost) / AIOBJPROTO.workTime */
  int pending; /* 0x38, the pieces in production: the running jobs (he_FindEvent 0xb) add
                  their in / out amounts here while they add the same to AISLOT.pending */
  int amount; /* 0x3c, of the good in the workshop's store (gm_ListAmount 0x50aaf0,
                 gm_ListAmountById 0x50ab20; 0 = the store holds none) */
  int capacity; /* 0x40, how many more of the good the workshop's store can take
                   (gm_FreeCapacity 0x50ab80) */
  int sellAmount; /* 0x44, the units of the entry to sell this round (ai_MeisterTrade sets it from amount, 0 = none; the log "Verkauf von %li Einheiten") */
  int rank;       /* 0x48, position after sorting (0x21 until ranked) */
  int buyAmount; /* 0x4c, how many to buy (min of the entry's amount and its space) */
  int buyerCapacity; /* 0x50, the free capacity for the good in the buyer's store (gm_FreeCapacity of
                        the shop / market store, ai_BuildTradeOffers); caps buyAmount */
  unsigned int flags; /* 0x54 */
} AIENTRY;

typedef struct
    AISLOT { /* 0x40 bytes, ai_Slots[128]: a good the workshop needs */
  int item;  /* 0x00 */
  int entry; /* 0x04, index into ai_arEntries */
  union {
    AIBLD *unk08; /* 0x08, where to buy it */
    AIBLD *bld;   /* 0x08 */
  };
  void *store; /* 0x0c */
  int cleared10; /* 0x10, cleared with every new slot (ai_UpdateProduction, ai_FillSlotTable,
                    ai_BuildTradeOffers); no reader in the source (reasoned: unused) */
  int make;       /* 0x14, the pieces to make / buy now (clamped to capacity) */
  int sellAmount; /* 0x18, the units of the slot's good this round sells (set from amount, counted down as the sales go out) */
  float
      price; /* 0x1c, a price (gm_GoodsPrice, 90% for a good the workshop makes) */
  float
      saving; /* 0x20, sort key of the buy list: the base price (gm_ItemPrice) minus the
                 price here (<= 0: nothing to gain, the trade stops) */
  int pending; /* 0x24, the pieces already on their way (subtracted with amount from a need) */
  int amount;    /* 0x28, the pieces of the good in the workshop's store */
  int capacity;  /* 0x2c, the upper bound of pieces (make is clamped to it) */
  int rank;      /* 0x30, position after sorting (0x81 until ranked) */
  int buyAmount; /* 0x34, how many to buy: min (capacity, the entry's other store, budget / 4 / price) */
  int sellerAmount; /* 0x38, the pieces of the good in the seller's store (gm_ListAmountById of the
                       shop / workshop store, ai_BuildTradeOffers) */
  unsigned int flags; /* 0x3c */
} AISLOT;

typedef struct AIINFO { /* given to ai_SendJobOrders */
  int type;             /* 0x00 */
  AICHAR *ch;           /* 0x04 */
  AIENTRY *e;           /* 0x08 */
  AIOBJ *b;             /* 0x0c */
  AIOBJ *c;             /* 0x10 */
  int n1;               /* 0x14 */
  int n2;               /* 0x18 */
  int z1;               /* 0x1c */
  int z2;               /* 0x20 */
} AIINFO;

typedef struct
    AIINFOP { /* an AIINFO with the shuffled entry indices behind it (one local) */
  union {
    struct {
      int type;   /* 0x00 */
      AICHAR *ch; /* 0x04 */
      AIENTRY *e; /* 0x08 */
      AIOBJ *b;   /* 0x0c */
      AIOBJ *c;   /* 0x10 */
      int n1;     /* 0x14 */
      int n2;     /* 0x18 */
      int z1;     /* 0x1c */
      int z2;     /* 0x20 */
    };
    AIINFO head; /* 0x00, the AIINFO ai_SendJobOrders takes */
  };
  int perm[32]; /* 0x24 */
} AIINFOP;

typedef struct
    AIWATCH { /* 0xb00 bytes at 0xf895a0, what the watched building's masters did */
  AIBLD *bld;    /* 0x000 */
  AIBLD *target; /* 0x004 */
  AICHAR *ch;    /* 0x008 */
  AICHAR *owner; /* 0x00c */
  int budget;    /* 0x010 */
  int n;         /* 0x014 */
  int nslots;    /* 0x018 */
  int nentries;  /* 0x01c */
  int cnt[4];    /* 0x020 */
  int pad030[4];
  AIENTRY ent[4];     /* 0x040 */
  AIENTRY entries[4]; /* 0x1a0 */
  AISLOT slots[16];   /* 0x300 */
  char pad700
      [0x400]; /* 0x700 .. 0xaff, no reader known (cm.c's daily clear covers 0xb00 bytes) */
} AIWATCH;


extern GMPLAYERVIEW gm_PlayerViews[AI_PLAYER_RECORDS]; /* the player records' view state, by their slots */
/* the port's: the original's switches of gm_TitleGroup and gm_BuildingJob as tables (gm_jobs.c, the game's and the
   server's), which the sim reads as well (src/zig/sim/world.zig) */
extern const unsigned char gm_TitleGroups[GM_TITLES];
extern const unsigned char gm_BuildingJobs[GM_BUILDING_CLASSES];

/* the port's: the event records are two pools, whose slots run on from one to the other (world.h he_EventAt,
   he_EventSlot). The shared kinds' records (he.h he_KindShared) take the first free of the HE_EVENTS of he_Evts, the
   World's, so that every machine has them in the same slots; the other kinds' records, which each machine makes, runs
   and frees its own way (its news boxes, its display), take theirs from the HE_LOCAL_EVENTS of he_LocalEvts (View),
   slots HE_EVENTS on (he.c he_FreeRecord) */
#define HE_EVENTS 0x400
#define HE_LOCAL_EVENTS 0x400
#define HE_ALL_EVENTS (HE_EVENTS + HE_LOCAL_EVENTS)
/* the kind of the event a job reference names (AICHAR.job), 0 for none and for one freed under its worker, as the
   original's freed slot read (he.c) */
unsigned char he_JobKind(HEEVENT_REF job);
#ifndef WORLD_OPAQUE
_Static_assert(sizeof(he_Evts) == HE_EVENTS * sizeof(he_Evts[0]), "he_Evts"); /* the World's (world.h) */
_Static_assert(sizeof(he_LocalEvts) == HE_LOCAL_EVENTS * sizeof(he_LocalEvts[0]), "he_LocalEvts");
#endif
#define AI_MAX_CHARS 768     /* the port's: ai_Chars' entries */
#define AI_NO_CHAR 0xffff    /* a character id of none: a free slot, no owner, ai_PlayerId before a game */
#ifndef WORLD_OPAQUE
_Static_assert(sizeof(ai_Chars) == AI_MAX_CHARS * sizeof(ai_Chars[0]), "ai_Chars"); /* the World's (world.h) */
#endif
/* the port's: ai_ObjProtos' entries, the records of Data/A_Obj.dat (f3gmt.c gm_LoadTables) */
#define AI_OBJECT_TYPES 0x2dc
#define AI_MAX_OBJECTS 0x5008
extern AIOBJVIEW ai_ObjectViews[AI_MAX_OBJECTS];
#define AI_OBJ_VIEW(o) (&ai_ObjectViews[(o) - ai_Objects])
extern AIOBJLINKS ai_ObjectLinks[AI_MAX_OBJECTS];
#define AI_OBJ_LINKS(o) (&ai_ObjectLinks[(o) - ai_Objects])
/* the port's: the head of each character's goods inventory (a G8 object list of item ids, linked by
   AI_OBJ_LINKS(o)->next: gm_Query finds a prototype kind in it, gm_SumSlotAmounts sums a need slot over it), by the
   character's place in ai_Chars; the original's AICHAR +0x178 */
extern struct AIOBJ *ai_CharObjects[AI_MAX_CHARS];
struct AIOBJ **ai_CharObjectList(const struct AICHAR *c);
#define AI_CHAR_OBJECTS(c) (*ai_CharObjectList(c))
/* the port's: each character's body (ch.h), a View pointer to a World body: its group is the building the character
   was sent to (f3gm.c 0x4fbd10), its obj the body; by the character's place in ai_Chars, the original's AICHAR +0x184.
   AI_SCENE(c) is the body of c, a character or a copy of one (a fighter's, cmfight.c cm_FighterScene, or another's
   with a body of its own, ai_SceneCopy) */
extern struct CHARACTER *ai_CharScenes[AI_MAX_CHARS];
struct CHARACTER **ai_SceneRef(const struct AICHAR *c);
/* the copy has a body of its own from now on, at first its character from's, until ai_SceneCopy(copy, 0) */
void ai_SceneCopy(const struct AICHAR *copy, const struct AICHAR *from);
#define AI_SCENE(c) (*ai_SceneRef(c))
/* the port's: whether this machine's player has the character selected, a View mark of the windows and the fight's
   clicks, by the character's place in ai_Chars, the original's AICHAR +0x188. AI_SELECTED(c) is the mark of c, a
   character or a fighter copy (cmfight.c cm_FighterSelected); another copy has none */
extern unsigned char ai_CharSelected[AI_MAX_CHARS];
unsigned char *ai_SelectedRef(const struct AICHAR *c);
#define AI_SELECTED(c) (*ai_SelectedRef(c))
extern int f3gm_ObjectCount; /* 0x6f1bdc, the object instances in use (gm_CreateObject, gm_RemoveObject) */
extern int ai_NSlots; /* 0xf86a28 */
extern int ai_NEntries_pt7;        /* 0xf86a2c */
extern AISLOT ai_Slots[128];   /* 0xf86a40 */
extern AIENTRY ai_arEntries[32]; /* 0xf88a40 */
extern AIWATCH ai_Watch;       /* 0xf895a0 */
extern const unsigned int ai_BuildingTypeMasks
    [6]; /* 0x5eed70, lcmap.c: bit masks of building classes (three 64 bit masks) */
extern float ai_DifficultyValue;    /* 0x5fef04 */
extern float ai_DifficultyScale;    /* 0x5fef08 */
extern unsigned char ai_NumPlayers; /* 0x62489c, the number of players */
extern char ai_AmbushSpots[8][32]; /* 0x625720, "sp_AUFLAUERLEGEN_NORDEN" ... */
extern AICHAR *ai_FeudRival; /* 0x6f0468, the rival at war of the character the AI runs now (ai_StepFeud), else 0 */
extern int
    ai_TradeMsgCount; /* 0x6f046c, the trade messages sent since the last reset */
/* 0x6f1bc5 (reguild: ai_OwnPlayer), the home town's slot of ai_Towns (the town records of init_LoadCityINI: its
   currency, laws and goods): not a player; never set but by a load, 0 in every game and the same on every machine */
extern WORLD_RO unsigned char ai_TownSlot WORLD_RO_SYMBOL(ai_TownSlot);
extern AIBLD_REF ai_MarketRef; /* 0x6f1bc8, the market building (gm_BuildQuery(1, 5, 10)) */
#define ai_MarketBuilding() ai_BuildingOf(ai_MarketRef)
/* 0x6f1bf8 (reguild: ai_PlayerChar), the town's character "STADT" (init_InitTown), owner of the town's buildings and
   heir of the heirless: not a player, the same on every machine (the city file and the saves carry it) */
extern AICHAR *WORLD_RO ai_TownChar WORLD_RO_SYMBOL(ai_TownChar);
extern struct AIBLD
    *ai_PlayerBuilding; /* 0x6f2308, the building the player is in: an AIBLD */
extern struct AIBLD *
    ai_FallbackBuilding; /* 0x6f230c, the second current building, used when 0x6f2308 is 0 */
extern int
    ai_CurrentPlayer; /* 0x6f2590, the player index whose turn the local round loop simulates */
extern int ai_Difficulty;    /* 0x6f23fc, the game difficulty 0 .. 4 */
extern AISTORE gm_Offers_xx7[];  /* 0x7e4b20 */
extern const char *cm_FieldObject; /* 0xa68d2c */
extern int
    ai_TradeMsgOff; /* 0xf86a24, read-only in every source: nonzero suppresses the trade
                       message and its count (never set in this build) */
extern AIOBJ *ai_Carts
    [16]; /* 0xf89540, the master's kind-0x1d cart objects without a running
             job (ai_CalcMeisterFernhaendler fills them, ai_CountCarts counts them) */
typedef struct
    AIUPDATE { /* 0x18 bytes, the per-frame character update cycle (ai_UpdateInfo): the save
                  writes and reads it as one block (ls.c, vfs_fwrite at 0x5191ad) */
  int start; /* 0x00, the character index the per-frame update share starts at */
  AITIME last; /* 0x04, the game time of the last per-frame AI update */
  float
      carry; /* 0x14, the fractional character count carried to the next frame */
} AIUPDATE;
extern AIUPDATE ai_UpdateInfo; /* 0xf89580 */
extern int ai_WpnList2
    [10]; /* 0xf8a0a0, goods ids of the second weapon list (0-terminated; ends before 0xf8a0c8) */
extern AICHAR
    *ai_MasterLogged;   /* 0xf8a0c8, the master whose decisions are logged */
extern int ai_CountCarts; /* 0xf8a0cc, how many of ai_Carts are set (0 .. 16) */
extern int ai_WpnList
    []; /* 0xf8a0e0, goods ids of the first weapon list (0-terminated) */
extern int
    ai_NetPlayer; /* 0x1460af4, the player index this client runs (the host sets it, cm.c message type 7) */

/* this unit, in address order */
int ai_Init(void);            /* 0x47d9e0 */
void ai_UpdateDesires(void);    /* 0x47da80 */
void ai_GrowDesires(AICHAR *c); /* 0x47dab0 */
int ai_WorkLimit(void); /* 0x47dd00, the AI's work limit from the rating */
int ai_WorkLoad(void);  /* 0x47dd30, the current AI work load */
int ai_WorksForMaster(const AICHAR *c);  /* 0x47dd70 */
AICHAR *ai_StepFeud(AICHAR *c); /* 0x47ddf0 */
void ai_MasterUpdate(AICHAR *c);   /* 0x47e360 */
void ai_UpdateCharacters(void);    /* 0x47e560 */
void ai_ResetJob(AICHAR *c);       /* 0x47e940 */
/* 0x47e990 for every master, the port's: the masters of the owned businesses, which run on every machine, in the
   masters' shared region at the minute's message point (cm.c cm_ExTime) */
void ai_RunSharedMasters(void);
int ai_MasterRuns(const AICHAR *c);
int ai_BuildingRunsMasters(const AIBLD *b);
/* the production settings (lcmap.c, ai_bld.h AIPRODSETTING) */
AIPRODSETTING *ai_FindSetting(int id);                               /* 0x5a84b0 */
void *ai_ProdSetting(AIBLD *bld);                                /* 0x5a8560 */
void ai_FillSettingWeights(const AIBLD *bld, AIPRODSETTING *rec);          /* 0x5a83b0 */
void ai_SpreadSettingWeight(AIPRODSETTING *rec, int good, unsigned char weight);
int ai_SettingView(const AIBLD *bld, AIPRODSETTING *view);
void ai_PlanSlots(AICHAR *ch, AIOBJ *b);         /* 0x47ec20 */
void ai_SendRemoveEmptyGoods(AIOBJ *stall);      /* 0x47ed60 */
void ai_EvaluateProduction(AICHAR *ch);          /* 0x47edb0 */
void ai_EvaluateProductionFlags(AICHAR *ch);     /* 0x47f700 */
void ai_EvaluateProductionCategory2(AICHAR *ch); /* 0x4801f0 */
void ai_CalcMeisterWache(AICHAR *ch); /* 0x480e70, the guard master */
int ai_CalcAngriff(AICHAR *ch,
                   int n); /* 0x4817a0, spy on a building, attack it */
void ai_CalcMeisterDiebe(AICHAR *ch);   /* 0x481ef0, the thieves' master */
void ai_CalcMeisterRaeuber(AICHAR *ch); /* 0x482f00, the robber master */
void ai_CalcMeisterBank(
    AICHAR *ch); /* 0x4836a0, the bank master's money balance */
void ai_CalcMeisterFernhaendler(AICHAR *ch);               /* 0x483a60 */
void ai_StartBuildingWork(AICHAR *ch);                     /* 0x483d30 */
void ai_EndWorkerPose(AICHAR *ch);                         /* 0x483ee0 */
void ai_EvaluateProductionGraveyard(AICHAR *c);            /* 0x483fc0 */
void ai_EvaluateProductionGypsies(AICHAR *c);              /* 0x484a60 */
void ai_UpdateProduction(AICHAR *ch, AIOBJ *a, AIOBJ *b);  /* 0x4854f0 */
void ai_FillSlotTable(AICHAR *ch, AIOBJ *obj);             /* 0x486190 */
void ai_BuildTradeOffers(AICHAR *ch, AIOBJ *store, int f); /* 0x4864b0 */
void ai_CalcEntryCost(AIENTRY *e);                         /* 0x487040 */
int ai_HasMaterials(AICHAR *ch, AIENTRY *e, int f);        /* 0x487180 */
int ai_StartProduction(AICHAR *ch, AIENTRY *e);            /* 0x487410 */
void ai_AddEquipmentNeeds(AICHAR *ch, AIOBJ *obj, int v);  /* 0x487780 */
void ai_UpdateStaff(AICHAR *ch);                           /* 0x487b40 */
void ai_OfferGrave(AICHAR *ch);                            /* 0x487ea0 */
void ai_BuyUpgrade(AICHAR *ch);                            /* 0x487fb0 */
void ai_BuySlots(AIOBJ *b, AICHAR *ch, int n);             /* 0x4884b0 */
void ai_BuyCapacity(AIOBJ *b, AICHAR *ch, int n);          /* 0x488740 */
void ai_FreeJobCharacters(AICHAR *ch, int n);              /* 0x4888c0 */
void ai_SendJobOrders(AIINFO *info);                       /* 0x4889f0 */
int ai_CheckFreeThieves(
    AICHAR *ch); /* 0x489300, a thief master: free characters, what they know */
int ai_CheckFreeStaff(
    AICHAR *
        ch); /* 0x489480, a three-skill master: free characters (job none / 4 / 0x8c) */
void ai_SendFreeThieves(AICHAR *ch); /* 0x489660, sends the free thieves out */
void ai_SendFreeSpies(AICHAR *ch);   /* 0x489870, sends the free spies out */
void ai_MeisterBewaffnen(
    AICHAR *ch, AIOBJ *obj); /* 0x489a70, hands a weapon out of a slot */
void ai_MeisterCollectTrans(AICHAR *ch); /* 0x489cb0, finds / buys the carts */
void ai_UnloadCarts(AICHAR *c);          /* 0x48a380 */
int ai_MeisterTrade(AICHAR *ch,
                    AIOBJ *b); /* 0x48a4d0, a master's cart trades */
int ai_MeisterTradeAllgemein(AICHAR *ch, AIOBJ *b); /* 0x48bc80 */
int ai_MeisterTradeFernEinkauf(
    AICHAR *ch, AIOBJ *obj); /* 0x48d010, the long-distance buyer */
int ai_MeisterTradeFernEinkauf2(
    AICHAR *ch, AIOBJ *obj); /* 0x48d810, its variant that sells entry 0 first
                                (same log strings) */

/* callees outside this unit */
struct G15TREE *veg_FindType(int type); /* 0x4bc5a0 */
struct G15PLANT *
veg_FindPlantId(struct G15PLANT *p,
                int id); /* 0x4bc670, the plant record with the id (rd.c) */
void cm_BeginFieldBlock(const void *o,
                        int id); /* 0x4c3ba0, starts a message about o */
int cm_AddFieldDelta(unsigned char size, unsigned char n, unsigned short field,
                     const void *v); /* 0x4c3c00, adds a field */
int cm_AddFieldValues(unsigned char size, unsigned char n, unsigned short field,
                      void *v);                             /* 0x4c3d00 */
void cm_BeginGroup(const char *s);                          /* 0x4c4540 */
int cm_EndGroup(const char *s);                             /* 0x4c4580 */
int cm_SendMoveGoods(int from, int to, unsigned char town, int amount); /* 0x4c47e0 */
int cm_SendExSellObject(int buyer, int seller, int item, int count, unsigned char town,
                        int price); /* 0x4c4880, cm.c */
int cm_SendFieldDeltas(void);   /* 0x4c49a0, sends the message */
int cm_SendRelations(int subject, int viewer, int delta, int kind); /* 0x4c4b00 */
struct AIMSG;
int cm_SendLongMessage(struct AIMSG *msg); /* 0x4c4b70 */
struct AIWEAPON;
struct AIWEAPON *ai_FindWeaponRecord(int id); /* 0x4cd9d0 */
struct GVYARD;
struct GVENTRY;
int gv_EntryIndex(const struct GVYARD *g, const struct GVENTRY *e);           /* 0x4ef6b0 */
int ord_GetGridCell(struct D3VECTOR *p, int *x, int *y);          /* 0x4f8300 */
void gm_AddTime(struct AITIME *c, int hours, int mins, int secs); /* 0x4fe140 */
void gm_SetTime(
    struct AITIME *c, unsigned char hour, unsigned char min,
    unsigned char
        sec); /* 0x4fe1e0, f3gm.c: sets the time of day of the clock c */
int gm_MinutesBetween(const AITIME *a,
                      const AITIME *b); /* 0x4fe280, minutes between two times */
struct AIOBJ *gm_FindObjectInst(int id); /* 0x4fe980 */
int gm_FindById(struct AIBLD **bld, struct AIOBJ **obj, struct AICHAR **chr,
                int id);          /* 0x4fea50 */
struct AIOBJ *gm_QueryNext(void); /* 0x4ffcc0, next of gm_Query */
struct AIOBJ *gm_Query(void *list, int n,
                       ...);               /* 0x4ffe90, n (key, value) pairs */
struct AIOBJ *gm_FindMarketObject(int id); /* 0x500ec0 */
struct AIBLD *gm_BuildNext(void);          /* 0x501030, next of gm_BuildQuery */
struct AIBLD *
gm_BuildQuery(int n,
              ...); /* 0x501190, n (key, value) filters; key 6 takes no value */
int gm_BuildingClass(
    int type); /* 0x501d80, the class 0 .. 9 of ai_BldProtos[type].kind: kinds 1 .. 0x20 index the byte table 0x501e14 and jump through 0x501dec (1..9), anything else is 0; ai.c dispatches its master / workshop logic on it, f3init.c's init_Betrieb stocks the classes 1 / 4 */
struct AIBLD *gm_FindBuildingById(int id);           /* 0x502020 */
struct AICHAR *gm_FindChar(int id);                  /* 0x505df0 */
int gm_CharLevel(unsigned short id, int again);      /* 0x505e60, f3gm.c */
struct AIPLAYERREC *gm_PlayerRecord(const struct AICHAR *ch);    /* 0x506430 */
GMPLAYERVIEW *gm_PlayerView(const struct AICHAR *ch); /* the view state of ch's player record, 0 none */
float gm_ItemPrice(int item, unsigned char n);       /* 0x5087f0 */
float gm_GoodsPrice(unsigned id, unsigned char p);   /* 0x5089c0, a price */
int gm_EquipmentValue(const struct AIBLD *b, int condition);   /* 0x509b10 */
int gm_ListAmount(struct AIOBJ *l, struct AIOBJ *o); /* 0x50aaf0 */
float gm_Liking(unsigned subject, unsigned viewer, int c);      /* 0x50c550 */
struct HEEVENT *he_NextEvent(void);       /* 0x53e300, next of he_FindEvent */
struct HEEVENT *he_FindEvent(int n, ...); /* 0x53e400, n (key, value) pairs */

#endif
