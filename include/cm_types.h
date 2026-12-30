/* The message records of cm's rings cm_SendRing / cm_RxPoolArr (G17MSG) and cm_TxStates_tbl (G17STAT) and the
   network game record cm_GameNet (udp_types.h's UDPSERVER) and the crime record CRIME (ai_Crimes), for the units that declare them without the rest of cm.h:
   types only. cm.h includes it. */
#ifndef CM_TYPES_H
#define CM_TYPES_H
#include "ai_types.h"  /* AITIME, for CRIME */
#include "d3_types.h"  /* D3VECTOR, D3VECTOR4 */
#include "amt_types.h" /* AMTAPP, AMTMSG, for messages 0x44 / 0x45 */
#include "gv_types.h" /* GVDECMSG, GVMOVE, GVSHOTMSG, for messages 0x46 / 0x61 / 0x67 */
#include "cm_bomb.h"   /* CMBOMB, cm_Bombs */
#include "ahm_types.h" /* AHMORDER, AHMCREATEMSG, for messages 100 / 99 */
#include "udp_types.h" /* UDPSERVER: cm_NetGame (outside the pack(1) region below) */

#pragma pack(push, 1)
typedef struct G17B7 { /* 7 bytes, blocks copied as one */
  AISERMON
  sermon; /* 0x00, of the message 0x2d: the new sermon object's settings (cm_SendCreateSermon) */
} G17B7;
/* declpad_*: declarations not from the original, the prefix marks them. They keep VC6's declaration count
   (notes/vc6/declarations.md, period 64) where the byte match needs it; the declpad_size* ones also check a
   record's size and count 2 each. Removing or adding one moves unrelated functions: rebalance when you do. */
typedef char declpad_sizeG17B7[sizeof(G17B7) == 7 ? 1 : -1];

typedef struct
    G17OBJMSG { /* 0xf bytes, the data of message 0x2d (its handler 0x4c9740 creates an
                   object of kind 0x1b5 in the building owner) */
  int objectId; /* 0x00, the next object id (the original's server's; the port's counts on every machine) */
  int owner;    /* 0x04, the building's id */
  G17B7 value; /* 0x08, copied to the new object's +0x1c */
} G17OBJMSG;
typedef char declpad_sizeG17OBJMSG[sizeof(G17OBJMSG) == 0xf ? 1 : -1];

typedef struct
    G17GOTOMSG { /* 0x4d bytes, the data of message 0x35 (cm_SendChrGotoBuilding, its handler
                    0x4c9dc0 "cm_ExChrGotoBuilding") */
  int charId;             /* 0x00, the character sent ("sp_<id>") */
  int bldId;              /* 0x04, the building it goes to, -1: none */
  int objId;              /* 0x08, the object (room) in it, -1: none */
  unsigned char noObject; /* 0x0c, 1: no object given (objId -1) */
  char text
      [0x20]; /* 0x0d, (reasoned guess: an action name; every caller passes 0) */
  char reason[0x20]; /* 0x2d, why it goes ("Unfall", "Pest", "RndGeselle") */
} G17GOTOMSG;

typedef struct
    G17GATEMSG { /* 12 bytes, the data of message 0x36 (cm_SendChrUseGates, its handler
                    0x4ca8a0 cm_ExChrUseGates) */
  int charId; /* 0x00, the character ("sp_<id>") */
  int bldId;  /* 0x04, the building it is in */
  int objId;  /* 0x08, the room (object) it goes to */
} G17GATEMSG;

typedef struct
    G17HOMEMSG { /* 8 bytes, the data of message 0x39 (cm_SendBoss, its handler 0x4cab40
                    cm_ExSetHome) */
  int bldId;  /* 0x00, the building the character lives in from now */
  int charId; /* 0x04, the character */
} G17HOMEMSG;

typedef struct
    G17UPGRADEMSG { /* 8 bytes, the data of message 0x3a (sent by 0x4c54e0, its handler 0x4cac40
                       cm_ExGebUpgrade) */
  int bldId;     /* 0x00, the building upgraded */
  int nextObjId; /* 0x04, ai_NextObjectId from now, the original's server's; the port's counts on every machine */
} G17UPGRADEMSG;

typedef struct
    G17MODELMSG { /* 0x24 bytes, the data of message 0x3e (cm_SendCharModel, its handler 0x4cb4a0
                     cm_ExCharModel) */
  int charId;      /* 0x00, the character */
  char name[0x20]; /* 0x04, its new model ("stallbursche_MANN") */
} G17MODELMSG;

typedef struct
    G17SPAWNMSG { /* 0x26 bytes, the data of message 0x49 (sent by 0x4c59f0, its handler 0x4cba10
                     cm_ExSpawnCharacter) */
  int objectId; /* 0x00, the next object id (the original's server's; the port's counts on every machine) */
  unsigned char kind; /* 0x04, the kind of character */
  char pad05[2];
  int bldId; /* 0x07, the building it appears at (cm_ResolveId), -1: none */
  int objId; /* 0x0b, the room (object) in it, -1: none */
  unsigned char job;   /* 0x0f, gm_CreateCharacter's job (a6) */
  unsigned char title; /* 0x10, its title (a7) */
  unsigned char item;  /* 0x11, an item it holds, 0: none */
  int seed;            /* 0x12, util_Seed (timeGetTime() when not connected; the port's: cm.c cm_DrawSeed) */
  char text[0x10];     /* 0x16, a tag ("SPIONAGE"), not read by the handler */
} G17SPAWNMSG;

typedef struct
    G17CHATMSG { /* 0x80 bytes, the data of message 0x4b (cm_SendChat, its handler 0x4cbbd0
                    cm_ExChat) */
  int to[8];       /* 0x00, the netIds of the characters it is for */
  char text[0x60]; /* 0x20, the line ("$A" breaks lines) */
} G17CHATMSG;

typedef struct
    G17HIREMSG { /* 0x17 bytes, the data of message 0x3d (cm_SendHire, its handler
                    0x4cb250 creates the character) */
  int bldId;           /* 0x00, the building the character works in */
  int homeId;          /* 0x04, its home, -1: none (the applicant's own); the port sends -1 (cm_ExHire chooses) */
  unsigned char kind;  /* 0x08, the kind of character */
  int charId;          /* 0x09, the applicant taken over, -1: a new one; the port sends -1 (cm_ExHire chooses) */
  unsigned char title; /* 0x0d, gm_FindApplicant's title */
  unsigned char job;   /* 0x0e, gm_FindApplicant's job */
  int objectId; /* 0x0f, the next object id (the original's server's; the port's counts on every machine) */
  int seed;     /* 0x13, util_Seed (rand() when not connected; the port's: cm.c cm_DrawSeed) */
} G17HIREMSG;

typedef struct
    G17BUILDMSG { /* 0x40 bytes, the data of message 10 (cm_SendCreateBuilding, its handler
                     0x4c6b20 creates the building) */
  int objectId; /* 0x00, the next object id (the original's server's; the port's counts on every machine) */
  unsigned short kind; /* 0x04, the building kind (gm_CreateBuilding) */
  int owner;           /* 0x06, the owner character's id, -1: none */
  short flags;         /* 0x0a, the building's flags (AIBLD +0x5a) */
  int hasBlock; /* 0x0c, 1: block holds the building's 0x30 bytes at +0x65 */
  unsigned char block[0x30]; /* 0x10 */
} G17BUILDMSG;

typedef struct
    G17GOODSMSG { /* 0x1f bytes, the data of message 0x40 (cm_SendGoodsDelta, its handler 0x4cb730
                     adds the deltas to the goods record gm_FindGoods(town, item)) */
  unsigned char town; /* 0x00 (reguild: player), the town slot (ai_Towns) whose goods record it is */
  unsigned short item;  /* 0x01, GMSTOCK.item */
  int daily[3];         /* 0x03, the deltas of GMSTOCK.daily[0..2] */
  float demand;         /* 0x0f, the deltas of the floats of GMSTOCK */
  float currentDemand;  /* 0x13 */
  float demandCarry;            /* 0x17 */
  float price;          /* 0x1b */
} G17GOODSMSG;

typedef struct
    G17GEBMSG { /* 0x25 bytes, the data of message 0x4c (cm_RequestCreateGeb, its handler
                   0x4cbca0 "cm_ExCreateGeb" creates the building and loads its model) */
  int owner;    /* 0x00, the owner character's id */
  int objectId; /* 0x04, the next object id (the original's server's; the port's counts on every machine) */
  unsigned char kind; /* 0x08, the building kind */
  D3VECTOR4 pos;      /* 0x09, the position */
  D3VECTOR rot; /* 0x19, the rotation (d3_SetObjectRot); cm_RequestCreateGeb copies the three
                   floats as their bits */
} G17GEBMSG;
typedef char declpad_sizeG17GEBMSG[sizeof(G17GEBMSG) == 0x25 ? 1 : -1];

typedef struct
    CMFIGHTORDER { /* 0x2c bytes, a fighter's current order in its member's state (messages 0x50 / 0x51
                    copy one whole); also the fighter slot of a fight command (message 0x55,
                    G17FIGHTMSG.slot, cm_FighterAct: charId the fighter, state the command's
                    activity, stateArg the target, x / z the attacked place, turn a blow struck) */
  int charId; /* 0x00, the character's netId, -1 when free */
  int state; /* 0x04, 0 frees the slot (cm_ExFightOrder); message 0x51 updates only an entry
                in the same state */
  int orderSlot; /* 0x08, the send slot of the order message for the entry (cm_OrderAttack's
                    result), -1: none; cm_GetSlotState tells whether it is still pending */
  unsigned char
      stepSent; /* 0x0c, the order's first step is under way: the walk to its cell ordered, the throw's cell
                   fixed (cm_RunCutOrders); cleared before an order is copied in (cm_OrderAttack) */
  char pad0d[3];
  union { /* 0x10, by state */
    struct {
      int stateArg; /* 0x10, in state 2 message 0x51 also has to match it; in state 2 the netId of
                       the partner the fighter turns towards (cm_UpdateSceneChars), 0 for an
                       attack on a ground cell (cm_OrderAttack); in states 1 / 3 / 7 with x the
                       cell walked to (cm_RunCutOrders); a fight command's target */
      int x; /* 0x14, in state 2 the ground cell attacked (cm_OrderAttack: weapon kinds
                0x15e .. 0x176; where a pot or a bomb is thrown) */
      int z; /* 0x18 */
      unsigned char
          held; /* 0x1c, cm_OrderAttack sets it for the formation types 1 .. 3 (AICHAR.formation);
                   reasoned name: the fighter holds its place (it does not walk to its target,
                   cm_Attack) */
      unsigned char
          turn; /* 0x1d, in state 2: nonzero, the fighter turns towards stateArg (cm_UpdateSceneChars);
                   the target is in reach (cm_RunCutOrders); in a fight command a blow is
                   struck (a bomb thrown); 0x1e .. 0x1f unused */
    };
    char dummy
        [0x10]; /* 0x10, in states 4 / 6 the name of the dummy object gone to (cm_RunCutOrders), in
                   a fight command the escape dummy's name (cm_PlantEscapeFlag) */
  };
  union { /* 0x20, by state */
    struct {      /* state 2 and the fight command */
      int hit;          /* 0x20, the blow lands (the pot is laid) */
      int damage;       /* 0x24 */
      int targetHealth; /* 0x28, the target's new health (its AICHAR.healthOffset) */
    };
    struct {     /* state 4 */
      int cellX; /* 0x20, the cell walked to near the dummy */
      int cellZ; /* 0x24 */
    };
    struct { /* state 6 */
      unsigned char
          storeX; /* 0x20, the cell of the goods store walked to */
      unsigned char storeZ; /* 0x21 */
      unsigned char
          storeStep; /* 0x22, 0 to the dummy, 1 to the store, 2 back */
    };
  };
} CMFIGHTORDER;
typedef char declpad_sizeCMFIGHTORDER[sizeof(CMFIGHTORDER) == 0x2c ? 1 : -1];

typedef struct
    G17FIGHTMSG { /* 0x51 bytes, the data of message 0x55 (cm_SendFightAction, its handler 0x4cc7b0
                     runs the command for the fighter slot) */
  int fight;      /* 0x00, the fight's id (the first int of its record) */
  unsigned char cmd; /* 0x04, the command 1 .. 7 */
  D3VECTOR pos;      /* 0x05, the position of the fighter's body */
  char pad11[4];
  D3VECTOR rot;    /* 0x15, its rotation */
  int health;      /* 0x21, the fighter's AICHAR.healthOffset */
  CMFIGHTORDER slot; /* 0x25 */
} G17FIGHTMSG;
typedef char declpad_sizeG17FIGHTMSG[sizeof(G17FIGHTMSG) == 0x51 ? 1 : -1];

typedef struct
    G17CHARMSG { /* 0x1a bytes, the data of message 0xb (cm_SendCreateCharacter, its handler 0x4c6bf0
                    calls gm_CreateCharacter with the fields) */
  int objectId; /* 0x00, the next object id (the original's server's; the port's counts on every machine) */
  unsigned char type; /* 0x04, the character type */
  int parent1; /* 0x05, the parents' ids, -1: none (f3gm.c passes two characters' netIds) */
  int parent2;        /* 0x09 */
  unsigned short age; /* 0x0d */
  int bldId; /* 0x0f, the building, -1: none (-2 .. -4: the last created, cm_ResolveId) */
  unsigned char job;   /* 0x13 */
  unsigned char title; /* 0x14 */
  unsigned char
      a8;   /* 0x15, gm_CreateCharacter's last argument (2 from f3gm.c) */
  int seed; /* 0x16, util_Seed (rand() when not connected; the port's: cm.c cm_DrawSeed) */
} G17CHARMSG;

typedef struct
    G17NAMEDCHARMSG { /* 0x39 bytes, the data of message 0xc (cm_SendCreateNamedCharacter, its handler 0x4c6cd0 creates
                         a named character with gm_CreateCharacter) */
  int objectId; /* 0x00, the next object id (the original's server's; the port's counts on every machine) */
  int parent1; /* 0x04, the parents' ids, -1: none */
  int parent2; /* 0x08 */
  unsigned short age; /* 0x0c */
  unsigned char job;  /* 0x0e */
  int crestPicture;          /* 0x0f, the new character's AICHAR.crestPicture */
  unsigned char a8;   /* 0x13, gm_CreateCharacter's last argument */
  unsigned char faith; /* 0x14, the new character's AICHAR.faith */
  char first[0x10];   /* 0x15, its first name */
  char family
      [0x10]; /* 0x25, its family name (also its player record's and its relatives[1]'s) */
  int seed; /* 0x35, rand() when not connected, the port's leaves it (the handler seeds with the misaligned dword
               at 0x12: crestPicture's top byte, a8, faith and first[0]) */
} G17NAMEDCHARMSG;
typedef char declpad_sizeG17NAMEDCHARMSG[sizeof(G17NAMEDCHARMSG) == 0x39 ? 1 : -1];

typedef struct
    G17TAKEOVERMSG { /* 8 bytes, the data of message 0xd (0x4c4770, its handler 0x4c6e10): gm_TakeOverCharacter */
  int taker;         /* 0x00, the character (netId) that takes over */
  int taken;         /* 0x04, the character taken over */
} G17TAKEOVERMSG;

typedef struct
    G17DELETEMSG { /* 2 bytes, the data of message 0xe (cm_SendDeleteObject, its handler 0x4c6ec0
                      removes the object id) */
  unsigned short objectId; /* 0x00 */
} G17DELETEMSG;

typedef struct
    G17MOVEGOODSMSG { /* 0x11 bytes, the data of message 0xf (cm_SendMoveGoods, its handler 0x4c6f60
                         moves goods / money from one id to another) */
  int from;     /* 0x00, -1: none */
  int to;       /* 0x04, -1: none */
  int objectId; /* 0x08, the next object id (the original's server's; the port's counts on every machine) */
  unsigned char town; /* 0x0c (reguild: player), the town slot (ai_Towns) whose money good moves, not a player */
  int amount;           /* 0x0d */
} G17MOVEGOODSMSG;

typedef struct
    G17SELLMSG { /* 0x17 bytes, the data of message 0x11 (cm_SendExSellObject, its handler 0x4c70b0
                    "cm_ExSellObjekt") */
  int buyer; /* 0x00, the id (building, object or character) the goods go to, -1: none */
  int seller;          /* 0x04, the id they come from, -1: none */
  unsigned short item; /* 0x08, the goods prototype */
  int objectId; /* 0x0a, the next object id (the original's server's; the port's counts on every machine) */
  unsigned char town; /* 0x0e (reguild: player), the town slot (ai_Towns) whose money good pays */
  int count;            /* 0x0f */
  int price;            /* 0x13, per unit, 0: no payment */
} G17SELLMSG;

typedef struct
    G17MAKEMSG { /* 0xe bytes, the data of message 0x12 (sent by 0x4c48e0, its handler 0x4c78c0
                    makes goods in a workshop object) */
  int objId; /* 0x00, the workshop object (kind 0x2a / 0x116), resolved by cm_ResolveId */
  unsigned short item; /* 0x04, the goods prototype made */
  int runs;     /* 0x06, the production runs asked for (AIGOOD.batch each) */
  int objectId; /* 0x0a, the next object id (the original's server's; the port's counts on every machine) */
} G17MAKEMSG;

typedef struct
    G17MOVEMSG { /* 12 bytes, the data of message 0x13 (sent by 0x4c4920, its handler 0x4c7c30
                    moves an object from one holder's list to another's) */
  int to;    /* 0x00, the new holder (building, object or character id) */
  int from;  /* 0x04, the holder whose list holds it */
  int objId; /* 0x08, the object moved (AIOBJ.objId) */
} G17MOVEMSG;

typedef struct
    G17REMOVEGOODSMSG { /* 6 bytes, the data of message 0x14 (cm_SendRemoveGoods, its handler 0x4c7d80
                           removes an item from a workshop's stock) */
  int objId;           /* 0x00, the workshop object (kind 0x2a / 0x116) */
  unsigned short item; /* 0x04, the goods prototype removed */
} G17REMOVEGOODSMSG;

typedef struct
    G17CREATEOBJMSG { /* 0x29 bytes, the data of message 0x15 (its handler 0x4c7e20 creates an
                         object of the item in the holder and copies its 0x1f-byte kind data) */
  int holder; /* 0x00, the holder id (gm_FindById: a building, an object or a character) */
  unsigned short item;       /* 0x04, the object prototype (gm_CreateObject) */
  unsigned char block[0x1f]; /* 0x06, the object's kind data (AIOBJ +0x1c) */
  int objectId; /* 0x25, the next object id (the original's server's; the port's counts on every machine) */
} G17CREATEOBJMSG;

typedef struct
    G17FIELDS { /* 0x7c bytes, a field block (0xa68c20, 0xa68ca0); the data of the messages
                   0x16 (deltas, its handler 0x4c7e90), 0x17 (values) and 0x18 */
  int id;          /* 0x00, the object (building, object or character id) */
  unsigned char n; /* 0x04, fields */
  unsigned char buf
      [0x77]; /* 0x05, per field: size (1, 2, 4), count, offset (short), values */
} G17FIELDS;

typedef struct
    G17SETFIELDMSG { /* 0x14 bytes, the data of message 0x19 (cm_SendSetField, its handler 0x4c8110
                        clears and sets bits of a field of an object) */
  int objId;  /* 0x00, the object (building, object or character id) */
  int offset; /* 0x04, the field's offset in it */
  int size;   /* 0x08, the field's size: 1, 2 or 4 bytes */
  int set;    /* 0x0c, the bits set */
  int clear;  /* 0x10, the bits cleared */
} G17SETFIELDMSG;

typedef struct
    G17FLOATDELTAMSG { /* 12 bytes, the data of message 0x1a (cm_SendFloatDelta, its handler
                          0x4c81d0 cm_ExFloatDelta adds delta to the field) */
  int id;              /* 0x00, the character's netId */
  int field;   /* 0x04, the float field's offset in the character record */
  float delta; /* 0x08, added to it */
} G17FLOATDELTAMSG;

typedef struct
    G17SETHEMSG { /* 0x4f bytes, the data of message 0x1d (cm_SendExSetHE, its handler
                    0x4c87a0 "cm_ExSetHE") */
  int id;         /* 0x00, the event's id (AIJOB.id) */
  AITIME start;       /* 0x04, AIJOB.start */
  AITIME end;         /* 0x12, AIJOB.end */
  AITIME workClock;     /* 0x20, AIJOB.workClock */
  unsigned char kind; /* 0x2e, AIJOB.kind */
  char name[0x20];    /* 0x2f, the kind's name (cm_EventNames) */
} G17SETHEMSG;

typedef struct
    G17KILLMSG { /* 8 bytes, the data of message 0x21 (cm_SendKillCharacter, its handler
                    0x4c8de0) */
  int netId; /* 0x00, the character to kill */
  int mode; /* 0x04, gm_KillSpieler's mode: 1 kills, 0 (gm_MayRemoveChar) keeps it */
} G17KILLMSG;

typedef struct
    G17RETIRECRIMEMSG { /* 8 bytes, the data of message 0x23 (cm_SendRetireCrime, its handler
                           0x4c9090) */
  int id;               /* 0x00, the crime record (CRIME.id) */
  int force; /* 0x04, gv_RetireCrime's force: 1 retires it even while it counts down */
} G17RETIRECRIMEMSG;

typedef struct
    G17PROOFMSG { /* 8 bytes, the data of message 0x24 (cm_SendProofExecuted, its handler
                     0x4c90d0) */
  int id; /* 0x00, the crime record (CRIME.id) */
  int netId; /* 0x04, the character's netId the proof is paired with (ai_Evidence) */
} G17PROOFMSG;

typedef struct
    G17DROPEVIDENCEMSG { /* 12 bytes, the data of message 0x25 (cm_SendDropEvidence, its handler
                            0x4c9110) */
  int id; /* 0x00, the crime record (CRIME.id) whose proof is dropped */
  int netId; /* 0x04, the character's netId the proof is paired with (ai_Evidence) */
  int value; /* 0x08, unread by the handler; 0 at its only call (he_AllocBlackmail) */
} G17DROPEVIDENCEMSG;

typedef struct
    CRIME { /* 0x2d bytes, a crime record of ai_Crimes (message 0x22, "cm_ExAddStraftat"; saved by gv_WriteCrimes) */
  int id;   /* 0x00, ai_NextCrimeId at the record's creation, -1 when free */
  AITIME time; /* 0x04, the game time of the crime (ai_Time_rec) */
  int victim;  /* 0x12, the victim's netId ("opfer") */
  int culprit; /* 0x16, the culprit's netId ("taeter"), -1 when free */
  short count; /* 0x1a, counts down to the record's retirement (0x4f37e0) */
  unsigned char
      law; /* 0x1c, the AI decision (law) record broken (gv_GetTableRecord) */
  int v1d; /* 0x1d */
  int place; /* 0x21, the object id of the scene (ord_AddGridAmount), -1 for none */
  unsigned int
      state; /* 0x25, 0 free, 1 open, above 1 handed over (a job id; unsigned: gv_SendCrimes, gv_FindAccused) */
  int seed;  /* 0x29, a random seed (util_Seed when there is no place) */
} CRIME;
typedef char cm_AssertCRIME[sizeof(CRIME) == 0x2d ? 1 : -1];

typedef struct
    G17SKILLMSG { /* 12 bytes, the data of message 0x5d (cm_SendAddSkill sends, the handler 0x4ccc20
                     applies it) */
  int charId;     /* 0x00, the character (gm_FindChar) */
  int skill;      /* 0x04, the index into AICHAR.skills, 0 .. 4 */
  int delta;      /* 0x08, added to the skill (the sum clamped to 0 .. 252) */
} G17SKILLMSG;

typedef struct
    G17SPYMSG { /* 0x24 bytes, the data of message 0x5e (cm_SendSpyReport, its handler
                   0x4ccce0 sets the job record 0xca of building bldId from rep) */
  int objId; /* 0x00, the object id the original's server takes as ai_NextObjectId (the sender leaves it; the
                port's counts on every machine) */
  int bldId;       /* 0x04, the building the report is about (AIBLD.id) */
  HESPYREPORT rep; /* 0x08, the report */
} G17SPYMSG;

typedef struct
    G17FIGHTORDERMSG { /* 0x34 bytes, the data of messages 0x50 / 0x51 (cm_SendFightOrder / cm_SendFightOrderUpdate
                        send, the handlers 0x4cc1b0 / 0x4cc270 store the entry) */
  int memberId; /* 0x00, the member whose state (CMMEMBERSTATE.memberId) holds it */
  CMFIGHTORDER entry; /* 0x04, the character's order, copied whole */
  int fightId; /* 0x30, the sender's *cm_RunningParty (-1: none); the receiver drops a message
                  whose fight is not its player's AICHAR.partyId */
} G17FIGHTORDERMSG;
typedef char declpad_sizeG17FIGHTORDERMSG[sizeof(G17FIGHTORDERMSG) == 0x34 ? 1 : -1];

typedef struct
    CMMEMBERSTATE { /* 0x35c bytes, cm_MemberStates[16]: a party member's state in the running party (a fight's
                       orders, a council member's vote, a duel's round), received whole by cm_ExMemberState */
  int fresh; /* 0x00, set 1 by cm_ResetMemberStates, cleared at the host's cutscene end; no reader known, the
                name a reasoned guess */
  int ready;      /* 0x04, "Ready" in cm_ExMemberState's trace */
  int valid;      /* 0x08, "Valid" */
  int textShown;  /* 0x0c, its text is printed (cm_ShowPartyTexts); cleared when the state is received */
  int memberId;   /* 0x10, the member's netId (CMPARTY.members), "PlayerId" in the trace */
  char text
      [0x80]; /* 0x14, in a session: the member's answer text (shown by 0x4e37a0, cleared by the member callbacks) */
  union {
    CMFIGHTORDER entries[16]; /* 0x94, of a fight */
    struct
    { /* 0x94, of a council session (the member callbacks cm_SessionAskPlayer / cm_SessionAskAI,
         cm_RunCouncilSession counts them) */
      int answer; /* 0x94, mode 1: 0 yes, 1 no, 2 abstain; mode 2: the netId voted for; -1 none */
      union {
        int click; /* 0x98, how it was given (1 / 2 pick the remark texts) */
        float
            amount; /* 0x98, of a trial's plea: the amount the plan record takes as unk0c */
      };
      int observer; /* 0x9c, 1: a present member without a vote (no answer is asked) */
    } session;
    struct { /* 0x94, of a duel (cm_DuelRound, cut_MainDuell) */
      unsigned char
          round; /* 0x94, the round the player chose: 2 insult, 3 roll, 4 pistol shot */
    } duel;
  };
  int result; /* 0x354, the fight's result: 0 settled (the loot sent), 1 not (cm_FightResult) */
  int lootValue; /* 0x358, the loot value of a settled fight (cm_FightResult, cm_FightLootValue) */
} CMMEMBERSTATE;
typedef char cm_AssertCMMEMBERSTATE[sizeof(CMMEMBERSTATE) == 0x35c ? 1 : -1];

typedef struct
    CMAUCTION { /* 0x50 bytes, the state of an auction (cm_RunAuction) that 0x4e3830 hands to the
                   bidders' callbacks (cm_AuctionAskPlayer the player, cm_AuctionAskAI a computer character) */
  int bids
      [8]; /* 0x00, a bidder's bid of the last round; 0 none yet, -1 out (not found, no bid) */
  int price; /* 0x20, the price asked: the start price, then the best bid (+ 0x20 after a round) */
  int bidders[8];  /* 0x24, the bidders' netIds (CMPARTY.members), -1 unused */
  int building;    /* 0x44, the building's id (CMPARTY.auction.building) */
  int bidderCount; /* 0x48, the number of bidders (CMPARTY.used) */
  int roundsLeft;  /* 0x4c, the rounds counter, 10 down to 6 (a computer bidder's limit grows with it) */
} CMAUCTION;
typedef char cm_AssertCMAUCTION[sizeof(CMAUCTION) == 0x50 ? 1 : -1];

typedef struct
    CMSESSIONREQ { /* 0x1c bytes, the request of a council session vote that 0x4e3830 hands to the
                      member callbacks (cm_SessionAskPlayer) */
  int mode;        /* 0x00, 1: deposition, 2: election */
  unsigned char office; /* 0x04, the office's index (AMTOFFICE.office) */
  char pad05[3];
  int kind; /* 0x08, the office kind */
  int candidates
      [4]; /* 0x0c, mode 1: the holder and the challenger, mode 2: the applicants (-1 none) */
} CMSESSIONREQ;
typedef char cm_AssertCMSESSIONREQ[sizeof(CMSESSIONREQ) == 0x1c ? 1 : -1];

typedef struct
    G17MEMBERSTATEMSG { /* 8 bytes, the data of message 0x26 ("cm_ExMemberState", handler 0x4c9170; the
                   record itself follows as the joined long message cm_LongMessage_arr) */
  int memberId; /* 0x00, the member whose state (CMMEMBERSTATE.memberId) it is */
  int fightId; /* 0x04, the party it belongs to (*cm_RunningParty) */
} G17MEMBERSTATEMSG;

typedef struct
    G17PARTYMSG { /* 8 bytes, the data of message 0x2a (cm_SendLeaveParty, its handler 0x4c9400) */
  int partyId;    /* 0x00, the scene party record (cm_PartyById) */
  int member;     /* 0x04, the member's netId (cm_RemovePartyMember) */
} G17PARTYMSG;

typedef struct
    G17PARTYIDMSG { /* 4 bytes, the data of message 0x58 (cm_SendCancelParty, its handler
                       0x4cc980 ends the group cm_PartyById finds) */
  int partyId; /* 0x00, the scene party record (cm_PartyById) */
} G17PARTYIDMSG;

typedef struct
    G17CUTREADYMSG { /* 0x48 bytes, the data of message 0x59 (cm_SendCutsceneReady, its check
                        0x4c69c0 and handler 0x4cca10): the party and its 16 members */
  int partyId;     /* 0x00, the scene party record (cm_PartyById), -1: none */
  int members[16]; /* 0x04, the members' netIds, -1: none */
} G17CUTREADYMSG;

typedef struct
    G17APDELTAMSG { /* 8 bytes, the data of message 0x5a (cm_SendApDelta, its handler
                     0x4ccaa0 adds delta to the character's +0x194, clamped 0..0x32) */
  int charId; /* 0x00, the character */
  int delta;  /* 0x04, added to its +0x194 */
} G17APDELTAMSG;

typedef struct
    G17HELDROUNDSMSG { /* 12 bytes, the data of message 0x5b (cm_SendHeldRounds, its handler
                          0x4ccb10 adds delta to the character's heldRounds +0x1b1, clamped
                          0..0xff, and passes all to amt_ClearOfficesIfAll) */
  int charId; /* 0x00, the character */
  int delta;  /* 0x04, added to its heldRounds */
  int all;    /* 0x08, amt_ClearOfficesIfAll's all */
} G17HELDROUNDSMSG;

typedef struct
    G17REMOVEMSG { /* 12 bytes, the data of message 0x2b (handler 0x4c9450) */
  int holder; /* 0x00, the id of the building, character or object holding it (gm_FindById) */
  int objId; /* 0x04, of a building: the id of its object whose list holds it (gm_Query key 1),
                -1: the building's own object list */
  int entry; /* 0x08, what gm_RemoveOwned removes */
} G17REMOVEMSG;

typedef struct
    G17PLANTMSG { /* 0x11 bytes, the data of message 0x2c (handler 0x4c9520): a plant of a building's
                     vegetation map (rd.h G15PLANT) */
  int id;         /* 0x00, the plant id (veg_NextId) the original's server wrote; the port's counts on every machine */
  int bldId;      /* 0x04, the building */
  unsigned char x;     /* 0x08, cell */
  unsigned char z;     /* 0x09 */
  unsigned short type; /* 0x0a, G15TREE.id */
  unsigned char fall;  /* 0x0c, veg_SetPlant's fall model */
  int fallId; /* 0x0d, G15PLANT.fallId: set with fall, else the fall model to undo (-1 none) */
} G17PLANTMSG;

typedef struct
    G17WALKMSG { /* 16 bytes, the data of message 0x2e (cm_SendChrWalkTo, its handler
                    0x4c97c0) */
  int netId; /* 0x00, the character ("sp_<netId>") */
  int x;     /* 0x04, the cell (ch_AddAction 0x2d) */
  int z;     /* 0x08 */
  int scene; /* 0x0c, the scene it walks in (0: the town); the port's: its key (init_SceneKey), not its slot */
} G17WALKMSG;

typedef struct
    G17CHRPLACEMSG { /* 0x81 bytes, the data of messages 0x2f / 0x30 (cm_RequestChrMove,
                        cm_RequestChrMoveToUniverse; their handlers 0x4c9830 / 0x4c99b0) */
  int netId;         /* 0x00, the character ("sp_<netId>") */
  int bldId;         /* 0x04, the building it goes to (-1: none) */
  int objId;         /* 0x08, the object there (-1: none) */
  char name
      [0x75]; /* 0x0c, the object's name (d3_FindObject 0x160), "" for none */
} G17CHRPLACEMSG;

typedef struct
    G17SYSMSG { /* 0x81 bytes, the data of message 0x20 (the system message, 0x4c4db0; its handler
                   cm_ExSysMessage 0x4c89b0) */
  unsigned char kind; /* 0x00, 0..0x14 */
  int arg[0x20]; /* 0x01, the int arguments (unaligned); kinds 6 and 9 read the low byte of arg[0],
                    kind 3 the game clock (an AITIME) from arg, kind 15 the save slot from arg[0]
                    and its name from arg[1] on */
} G17SYSMSG;
typedef char declpad_sizeG17SYSMSG[sizeof(G17SYSMSG) == 0x81 ? 1 : -1];

typedef struct
    G17RELMSG { /* 0x18 bytes, the data of message 0x1b (cm_SendRelations, its handler 0x4c8240) */
  int from;     /* 0x00, the character (netId) whose relation changes */
  int to;       /* 0x04, the character (netId) it is towards */
  int delta;    /* 0x08, added to f3gmt_Relations_tbl[from][to] (kinds 0..2) */
  int kind; /* 0x0c, 0..2 add delta (1 also to the memory, 2 clears it), 3 scales the
               memory of everyone towards `to`, 4 drifts all relations */
  float scale; /* 0x10, ai_DifficultyScale (kind 3) */
  unsigned int
      level; /* 0x14, (int)ai_DifficultyValue: the drift's strength (kind 4) */
} G17RELMSG;

typedef struct
    G17TABLEMSG { /* 12 bytes, the data of message 0x54 (cm_SendTableRequest, its check 0x4c6870 and
                     handler 0x4cc510) */
  int op;         /* 0x00, 'join', 'leav' or 'cler' */
  int charId;     /* 0x04, the character that takes or leaves a seat */
  int bldId;      /* 0x08, the building whose table (object kind 0x12d) it is */
} G17TABLEMSG;

typedef struct
    G17ROUTEMSG { /* 8 bytes, the data of message 0x68 (cm_SendSetRoute, its handler 0x4cd220); the route
                     points (rt.h RTPOINT, 0x40 bytes each) follow as the joined long message cm_LongMessage_arr */
  int objId;      /* 0x00, the cart (AIOBJ.objId, gm_FindObjectInst) */
  int count;      /* 0x04, the points */
} G17ROUTEMSG;

typedef struct
    CMLOBBYPLAYER { /* 0x57 bytes, a player of the network lobby: the 8 records of cm_LobbyPlayersArr,
                       sent whole by the lobby messages of type 0x5f (kinds 2 and 4) */
  int id; /* 0x00, the player's net id (cm_LobbyPlayerId for this player), 0: a free record */
  int ready; /* 0x04, 1: ready to start (kind 1; cm_LobbyAllReady counts them) */
  char pad08[2];        /* 0x08, no user seen */
  unsigned char status; /* 0x0a, 0x10 as INIT_PLAYER.status of a new profile */
  unsigned char
      job; /* 0x0b, the profession (INIT_PLAYER.job, the profile key "Beruf") */
  int coat; /* 0x0c, the coat of arms index (INIT_PLAYER.coat - 0x59a, "Wappen") */
  unsigned char sex;     /* 0x10, 0 male / 1 female ("Geschlecht") */
  unsigned char faith;   /* 0x11, "Glauben" */
  char firstName[0x10];  /* 0x12, "Name" */
  char familyName[0x10]; /* 0x22, "Familienname" */
  int reserved;          /* 0x32, -1 for a new player; no reader seen */
  unsigned char talents
      [5]; /* 0x36, 0x5a 0x46 0x78 0x46 0x5a for a new player (a reasoned guess: the
              five talents of INIT_PLAYER.talents) */
  char pad3b[0x1c]; /* 0x3b, no user seen */
} CMLOBBYPLAYER;
typedef char cm_AssertCMLOBBYPLAYER[sizeof(CMLOBBYPLAYER) == 0x57 ? 1 : -1];

typedef struct
    G17LOBBYCHAT { /* 0x48 bytes, a lobby chat line (message 0x5f kind 6) */
  int from;        /* 0x00, the sender's id */
  int to;          /* 0x04, the receiver's id, 0: everybody */
  char text[0x40]; /* 0x08 */
} G17LOBBYCHAT;

typedef struct
    G17LOBBYMSG { /* 0x5b bytes, the data of message 0x5f (the network lobby; its handler 0x4cd870) */
  int kind; /* 0x00, 0 the player list, 1 ready, 2 join, 3 leave, 4 a changed player, 5 (0x4cd820), 6 chat */
  union {
    unsigned int list
        [9]; /* 0x04, kind 0: the count, then the eight player ids (cm_LobbyLst) */
    struct G17LOBBYSTATE {
      int id;    /* 0x04, the player */
      int value; /* 0x08, kind 1: the ready flag (CMLOBBYPLAYER.ready); kind 3: 1 sets cm_LobbyClosed */
    } state; /* 0x04, kinds 1 and 3: copied whole over the player's record head */
    CMLOBBYPLAYER player; /* 0x04, kinds 2, 4 and 5: the player's record */
    G17LOBBYCHAT chat;    /* 0x04, kind 6 (cm_LobbySendChat) */
  };
} G17LOBBYMSG;

typedef struct
    G17HELLOMSG { /* 0x1c bytes, the data of message 3 (cm_SendHello, cm_WaitHello) */
  unsigned int magic; /* 0x00, 0xa03ef57c */
  int lobbyId; /* 0x04, the lobby record id of this player (cm_LobbyPlayerId), 0 in the request */
  int value;   /* 0x08, the second hello value (cm_LobbyHelloValue) */
  /* the port's (include/ver.h): the sender's build and game data; the session refuses a game whose differ from the
     host's, the answer echoes them */
  unsigned long long build; /* 0x0c */
  unsigned long long data;  /* 0x14 */
} G17HELLOMSG;

typedef struct
    G17LOADSIZEMSG { /* 4 bytes, the data of message 8 (cm_SendLoadSize, its handler 0x4c6a90) */
  int size; /* 0x00, the size of the load buffer mem_Alloc gets (cm_dwLoadSize) */
} G17LOADSIZEMSG;

typedef struct
    G17CHARIDMSG { /* 4 bytes, the data of the messages that carry one character id: 0x31
                      (cm_SendChrStop, its handler 0x4c9c10 stops the actions of "sp_<charId>"),
                      0x43 (cm_SendSkillsChanged, its handler 0x4cb850 shows its building
                      objects), 0x4d (cm_SendCharHalt, its handler 0x4cbff0) and 0x57
                      (cm_SendChrDelete, its handler 0x4cc920 deletes the scene character) */
  int charId; /* 0x00, the character */
} G17CHARIDMSG;

typedef struct
    G17CHARCLEARMSG { /* 12 bytes, the data of message 0x47 (cm_SendCharClear, its handler
                         0x4cb940 "cm_ExChangePlayerHe" moves the character out of its group) */
  int charId; /* 0x00, the character's netId */
  struct AIOBJ *
      room; /* 0x04, the room sv_MoveToGroup gets, 0: none (every sender sends 0: a pointer
               in a wire record, meaningful only on the sending machine) */
  int spare; /* 0x08, not read; every caller sends 0 */
} G17CHARCLEARMSG;

typedef struct
    G17SETJOBMSG { /* 5 bytes, the data of message 0x48 (cm_SendSetJob sends, its handler
                      0x4cb9b0 gives the character the job) */
  int charId;        /* 0x00, the character (gm_FindChar) */
  unsigned char job; /* 0x04, gm_SetJob's job */
} G17SETJOBMSG;

typedef struct
    G17OBJIDMSG { /* 4 bytes, the data of message 0x4a (cm_SendFreeObject, its handler 0x4cbb90
                     frees the object gm_FindObjectInst finds) */
  int objId; /* 0x00, the object's id (AIOBJ.objId) */
} G17OBJIDMSG;

typedef struct
    G17OBJCELLMSG { /* 0x30 bytes, the data of message 0x4e (cm_SendObjCell sends; its handler
                       0x4cc050 walks person data[0] to the cell, or the action 0x3a) */
  char name[0x18];  /* 0x00, the person's object name ("sp_<id>") */
  int x;            /* 0x18, the cell (ch_AddAction's arguments) */
  int z;            /* 0x1c */
  char name2[0x10]; /* 0x20, a second object to find there, "" for none */
} G17OBJCELLMSG;

typedef struct
    G17SCRIPTMSG { /* 0x14 bytes, the data of message 0x53 (cm_SendScriptMessage): a script
                      command, lc.c's dark corner sends {'buy ', the player, the building, the
                      offer, the price} and he.c's meeting {'cler', 0, the building, ...} */
  int op;    /* 0x00, the four-character command, 'cler' / 'buy ' (MSB first) */
  int netId; /* 0x04, the character the command names (gm_FindChar) */
  int bldId; /* 0x08, the building */
  int offer; /* 0x0c, the offer (a crime id, the dark corner's AIOBJ.corner.recs) the command takes */
  int price; /* 0x10, the price (ai_ShowPurchaseNews) */
} G17SCRIPTMSG;

typedef struct
    G17CARTSTATEMSG { /* 8 bytes, the data of message 0x33 (cm_SendCartState, its handler 0x4c9d00
                         adds the action 0x38 with state to the cart "sp_<cartId>") */
  int cartId; /* 0x00, the cart's object id */
  int state;  /* 0x04, 0 stopped, 1 on the road */
} G17CARTSTATEMSG;

typedef struct
    G17STAGEMSG { /* 12 bytes, the data of message 0x34 (cm_SendPlaceOnStage, its handler
                     0x4c9d80 calls gm_PlaceOnStage with the fields) */
  int charId; /* 0x00, the character */
  int bldId;  /* 0x04, the building */
  int objId;  /* 0x08, the object (room) in it, -1: none */
} G17STAGEMSG;

typedef struct
    G17ANIMMSG { /* 0x35 bytes, the data of message 0x37 (cm_SendChrAnim, its handler 0x4caa20
                    queues the animation name on the character "sp_<charId>" count times) */
  int charId;          /* 0x00, the character */
  char name[0x30];     /* 0x04, the animation name (0x2f characters copied) */
  unsigned char count; /* 0x34, ch_QueueAnim's n */
} G17ANIMMSG;

typedef struct
    G17OWNERMSG { /* 12 bytes, the data of message 0x38 (cm_SendOwnership, its handler
                     0x4caaa0 hands the building to the owner with the master, gm_AssignBuilding) */
  int bldId;    /* 0x00, the building */
  int masterId; /* 0x04, the master character, -1: none */
  int ownerId;  /* 0x08, the owner character, -1: none */
} G17OWNERMSG;

typedef struct
    G17BLDMSG { /* 4 bytes, the data of the messages that carry one building id: 0x3b
                   (cm_SendBuildingDestroyed, its handler 0x4cb100 removes the building) and
                   0x42 (cm_SendUpdateSmoke, its handler 0x4cb7f0 restarts its chimney smoke) */
  int bldId; /* 0x00, the building */
} G17BLDMSG;

typedef struct
    G17HANDOVERMSG { /* 0x10 bytes, the data of message 0x3c (cm_SendHandOverCrimes, its handler
                        0x4cb210 passes them to gv_HandOverCrimes) */
  int owner;   /* 0x00, the owner of the evidence */
  int culprit; /* 0x04, the character the crimes are against */
  int state; /* 0x08, the state handed over (with hand), the state reopened (without) */
  int hand; /* 0x0c, 1: hand the evidence over, 0: reopen every crime in state */
} G17HANDOVERMSG;

typedef struct
    G17MASTERMSG { /* 8 bytes, the data of message 0x65 (cm_SendMasterChange, its handler
                      0x4cd130 sets the party's host, CMPARTY.host, to the character) */
  int partyId;  /* 0x00, the party */
  int masterId; /* 0x04, the netId of its new master */
} G17MASTERMSG;

typedef struct
    G17EFFECTMSG { /* 8 bytes, the data of message 0x66: 'nCTa' reserves an effect, 'nCTd'
                      stops it (its handler 0x4cd180 calls gv_ReserveEffect / gv_StopEffect) */
  int tag;      /* 0x00, 'nCTa' (0x6154436e) or 'nCTd' (0x6454436e) */
  int effectId; /* 0x04, the effect (gv_RequestEffectLoad sends the building's id) */
} G17EFFECTMSG;

typedef struct
    CMNEWPARTYMSG { /* 8 bytes, the data of message 0x27 (its handler cm_ExNewParty) */
  int partyId; /* 0x00, the id the new scene party gets (the original's server's ai_NextPartyId; the port's leaves it
                  unset, every machine counts its own) */
  int seed;    /* 0x04, the party's random seed (CMPARTY.seed; the port's: cm.c cm_DrawSeed) */
} CMNEWPARTYMSG;
typedef struct
    CMWALKPATHMSG { /* 0x24 bytes, the data of message 0x4f (its handler cm_ExWalkPath; no sender in
                       the sources, the path cells of a walk) */
  char name[0x18]; /* 0x00, the character's object name ("sp_<id>") */
  int from;        /* 0x18, the first cell written */
  int to; /* 0x1c, the cell past the path (the action's new path length) */
  unsigned char cells[4]; /* 0x20, up to two cells, x and z bytes each */
} CMWALKPATHMSG;
typedef struct
    CMPOSMSG { /* 0x10 bytes read, the data of message 0x32 (its handler cm_ExChrSetPos) */
  int charId;   /* 0x00, the character */
  D3VECTOR pos; /* 0x04, its new position (ch_SetPos) */
} CMPOSMSG;

/* the message types (G17MSG.type, NETPKT.type): the index of cm_Handlers / cm_Checks, named after the handlers.
   These constants are #defines, not enums: enum constants enter VC6's symbol table and change its register choices
   in unrelated functions (ai.c, rt.c, tutchap.c ..), which breaks the byte match */
#define CMMSG_NONE 0x00
#define CMMSG_GROUP_OK 0x01  /* cm_CheckGroup marks a group whose checks all passed with it (both ends) */
#define CMMSG_REFUSED 0x02  /* a message refused: a failed group, the server's answer to a rejected message */
#define CMMSG_HELLO 0x03  /* G17HELLOMSG, the first message to the server and its answer */
#define CMMSG_NETFLAGS 0x04  /* the server's CM_NET_* bits for cm_NetFlags (data[0]) */
#define CMMSG_GROUP_BEGIN 0x05  /* the messages up to CMMSG_GROUP_END run together or not at all (cm_CheckGroup) */
#define CMMSG_GROUP_END 0x06
#define CMMSG_SPLIT 0x07  /* a further part of a split message (cm_QueueSplit, G17MSG.next7) */
#define CMMSG_LOAD_SIZE 0x08  /* the save game's size; CM_BLOCK-byte CMMSG_LOAD_BLOCKs follow */
#define CMMSG_LOAD_BLOCK 0x09
#define CMMSG_CREATE_BUILDING 0x0a
#define CMMSG_CREATE_CHARACTER 0x0b
#define CMMSG_CREATE_NAMED_CHARACTER 0x0c
#define CMMSG_TAKE_OVER_CHARACTER 0x0d
#define CMMSG_DELETE_OBJECT 0x0e
#define CMMSG_MOVE_GOODS 0x0f
#define CMMSG_MOVE_GOODS_UNCHECKED 0x10
#define CMMSG_SELL_OBJEKT 0x11
#define CMMSG_MAKE_GOODS 0x12
#define CMMSG_MOVE_OBJECT 0x13
#define CMMSG_REMOVE_GOODS 0x14
#define CMMSG_CREATE_OBJECT 0x15
#define CMMSG_FIELD_DELTAS 0x16
#define CMMSG_FIELD_VALUES 0x17
#define CMMSG_DESIRE_DELTAS 0x18
#define CMMSG_SET_FIELD 0x19
#define CMMSG_FLOAT_DELTA 0x1a
#define CMMSG_RELATIONS 0x1b
#define CMMSG_LONG_MESSAGE 0x1c
#define CMMSG_SET_HE 0x1d
#define CMMSG_TIME 0x1e  /* the server's game clock, one per game minute */
#define CMMSG_GAME_OVER 0x1f
#define CMMSG_SYS 0x20  /* G17SYSMSG, the system message: its kind is a CMSYS_* */
#define CMMSG_KILL_CHARACTER 0x21
#define CMMSG_ADD_STRAFTAT 0x22
#define CMMSG_RETIRE_CRIME 0x23
#define CMMSG_PROOF_EXECUTED 0x24
#define CMMSG_DROP_EVIDENCE 0x25
#define CMMSG_MEMBER_STATE 0x26
#define CMMSG_NEW_PARTY 0x27
#define CMMSG_ALLOC_CUTSCENE 0x28 /* reserved: nothing sends it, refused (cm.c cm_ExRefused) */
#define CMMSG_ADD_PARTY_MEMBER 0x29 /* reserved: nothing sends it, refused (cm.c cm_ExRefused) */
#define CMMSG_LEAVE_PARTY 0x2a
#define CMMSG_REMOVE_OWNED 0x2b
#define CMMSG_SET_PLANT 0x2c
#define CMMSG_CREATE_SERMON 0x2d
#define CMMSG_CHR_WALK_TO 0x2e
#define CMMSG_CHR_WALK_TO_DUMMY 0x2f
#define CMMSG_CHR_MOVE_TO_UNIVERSE 0x30
#define CMMSG_CHR_STOP 0x31
#define CMMSG_CHR_SET_POS 0x32
#define CMMSG_CART_STATE 0x33
#define CMMSG_PLACE_ON_STAGE 0x34
#define CMMSG_CHR_GOTO_BUILDING 0x35
#define CMMSG_CHR_USE_GATES 0x36
#define CMMSG_CHR_ANIM 0x37
#define CMMSG_OWNERSHIP 0x38
#define CMMSG_SET_HOME 0x39
#define CMMSG_GEB_UPGRADE 0x3a
#define CMMSG_BUILDING_DESTROYED 0x3b
#define CMMSG_HAND_OVER_CRIMES 0x3c
#define CMMSG_HIRE 0x3d
#define CMMSG_CHAR_MODEL 0x3e
#define CMMSG_GOODS_RECORD 0x3f
#define CMMSG_GOODS_DELTA 0x40
#define CMMSG_LOAD_STATISTICS 0x41
#define CMMSG_UPDATE_SMOKE 0x42
#define CMMSG_SKILLS_CHANGED 0x43
#define CMMSG_APPLICATION 0x44
#define CMMSG_OFFICE_MESSAGE 0x45
#define CMMSG_DECISION_VALUE 0x46
#define CMMSG_CHANGE_PLAYER_HE 0x47
#define CMMSG_SET_JOB 0x48
#define CMMSG_SPAWN_CHARACTER 0x49
#define CMMSG_FREE_OBJECT 0x4a
#define CMMSG_CHAT 0x4b
#define CMMSG_CREATE_GEB 0x4c
#define CMMSG_CHAR_HALT 0x4d
#define CMMSG_OBJ_CELL 0x4e
#define CMMSG_WALK_PATH 0x4f
#define CMMSG_FIGHT_ORDER 0x50
#define CMMSG_FIGHT_ORDER_UPDATE 0x51
#define CMMSG_DAMAGE 0x52 /* reserved: nothing sends it, refused (cm.c cm_ExRefused) */
#define CMMSG_DARK_CORNER 0x53
#define CMMSG_TABLE_REQUEST 0x54
#define CMMSG_FIGHT_COMMAND 0x55
#define CMMSG_MESSAGE_RECORD 0x56
#define CMMSG_CHR_DELETE 0x57
#define CMMSG_CANCEL_PARTY 0x58
#define CMMSG_CUTSCENE_READY 0x59
#define CMMSG_AP_DELTA 0x5a
#define CMMSG_HELD_ROUNDS 0x5b
#define CMMSG_OFFICE_SWAP 0x5c
#define CMMSG_ADD_SKILL 0x5d
#define CMMSG_SPY_REPORT 0x5e
#define CMMSG_LOBBY 0x5f  /* G17LOBBYMSG, its kind is a CMLOBBY_* */
#define CMMSG_GRAVE_ORDER 0x60
#define CMMSG_GRAVE_MOVE 0x61
#define CMMSG_RAISE_DEAD 0x62
#define CMMSG_CREATE_ALCHEMIST 0x63
#define CMMSG_ALCHEMIST_ORDER 0x64
#define CMMSG_MASTER_CHANGE 0x65
#define CMMSG_EFFECT 0x66
#define CMMSG_SHOTS 0x67
#define CMMSG_SET_ROUTE 0x68
#define CMMSG_CLEAR_ROUTE 0x69
#define CMMSG_COUNT 0x6a  /* net.h's NET_TYPES */

/* the int arguments of a system message as cm_SendExSysMessage sends them (0x7c bytes; G17SYSMSG.arg has one more) */
#define CMSYS_ARGS 0x1f

/* the kinds of the system message CMMSG_SYS (G17SYSMSG.kind, data[0]; cm_SendExSysMessage, cm_ExSysMessage) */
/* the payload (G17SYSMSG: arg[n] the ints, b the first byte) of each kind is noted with it; the struct cannot get a
   named view: any member added to its union changes VC6's code for unrelated functions (like an enum) */
/* 0, the original's weather (a seed), is gone: every machine rolls the day's weather in place (main.c main_EndRound) */
#define CMSYS_END_ROUND 1  /* sent when a round's turn is done; no kind of the handler */
#define CMSYS_DAY_END 2  /* the server's day end: arg[0] 1 makes the receiver CM_NET_MASTER, 0 CM_NET_NOT_MASTER */
#define CMSYS_CLOCK 3  /* sets the game clock: time */
/* the port's: a loaded single player game's place in its minute, after the time (netrec.h netrec_MinuteUnits) */
#define CMSYS_CLOCK_UNITS 4
#define CMSYS_BUILDING_SCENE 4  /* shows a building's scene: arg[CMSYS_SCENE_BLD] the building, arg[CMSYS_SCENE_OBJ] its room */
#define CMSYS_SCENE_BLD 0
#define CMSYS_SCENE_OBJ 1
#define CMSYS_SEED 5  /* seeds rand(): arg[0] (the original's yearly history; none sent) */
#define CMSYS_NUM_PLAYERS 6  /* ai_NumPlayers: b */
#define CMSYS_NET_PLAYER 7  /* ai_NetPlayer, the player index of the receiver (the server's, by connection) */
#define CMSYS_NET_PLAYER_INDEX 0
#define CMSYS_NET_PLAYER_FLAGS 1 /* the port's: the game's flags CM_GAME_*, the host's, the same for every machine */
#define CM_GAME_TEST_SETUPS 1    /* the test player's setups apply (testplay.h tp_SetupsOn) */
#define CM_GAME_EXACT_POSITIONS 2 /* netsum hashes the positions by their bits (netsum.h netsum_ExactPositions) */
#define CMSYS_MISSION_PARTNER 8  /* takes ai_MissionPartner: arg[0] the partner's netId */
#define CMSYS_MISSION_MODE 9  /* ai_MissionMode (b) and its seed arg[CMSYS_MISSION_SEED] */
#define CMSYS_MISSION_SEED 1
#define CMSYS_MISSION_END 10  /* ends the mission with ai_MissionPartner: arg[CMSYS_MISSION_PARTNER_ID] the partner, \
                                 arg[CMSYS_MISSION_GAME_OVER] 1 ends the game, arg[CMSYS_MISSION_NEXT] the next mission */
#define CMSYS_MISSION_PARTNER_ID 0
#define CMSYS_MISSION_GAME_OVER 4
#define CMSYS_MISSION_NEXT 8
#define CMSYS_REBUILD_HMAP 12  /* rebuilds the default scene's height map */
#define CMSYS_BANNERS 13  /* colours the banners of the character arg[0] */
#define CMSYS_SYNC 14  /* sv_NetworkSyncWait: the server holds each until every connection sent one */
#define CMSYS_SAVE_REQUEST 15  /* asks for a save: save */
#define CMSYS_SAVE_ACK 16  /* answers it: arg[CMSYS_SAVE_ACK_CHAR] the player's netId, arg[CMSYS_SAVE_ACK_HASH] its save header's hash */
#define CMSYS_SAVE_ACK_CHAR 0
#define CMSYS_SAVE_ACK_HASH 1
#define CMSYS_PARTY_NOTICE 17  /* reserved: an older recording's scene party notice (CMCUTTYPEMSG), refused */
#define CMSYS_SPEED 18  /* the game speed 0 .. 4: arg[0] */
#define CM_SPEED_LEVELS 5  /* cm_SpeedTicks's */
#define CM_SPEED_DEFAULT 2 /* the level the server's clock starts at */
#define CMSYS_PLAYER_LEFT 19  /* cm_LeftPlayerId: arg[CMSYS_PLAYER_LEFT_CHAR] */
#define CMSYS_PLAYER_LEFT_CHAR 0 /* the leaver's character, its netId */
/* the port's: CMSYS_PLAYER_LEFT_CHAR of the session's own for a connection lost in the game, which knows no netId: the
   sender's (its player index's) human character, ai_HomeChars */
#define CMSYS_PLAYER_LEFT_LOST (-2)
#define CMSYS_ELECTION 20  /* a pending election (hmt_SetPendingElection): arg[0] */
#define CMSYS_PLAYER_CMD 0x41   /* the port's: a player's command as an input, run by every machine (include/pcmd.h) */
#define CMSYS_TURN_DONE 0x42    /* the port's LOCKSTEP (netrec.h): the sender used the last turn's ticks; the server
                                   takes it and relays none */
#define CMSYS_TURN 0x43         /* the port's LOCKSTEP, the server's: a turn's start, the inputs before it run there */
#define CMSYS_TURN_TICKS 0      /* the turn's ticks of the game's time base */
#define CMSYS_TURN_INDEX 1      /* the turn in its minute, from 0 (without a minute: since the clock stopped) */
#define CMSYS_TURN_COUNT 2      /* the minute's turns */
/* single player's (src/zig/server/session.zig Solo): the minute's clock units before the turn and those a tick of
   it adds (netrec_MinuteUnits); 0 in a network game and in a turn without a minute */
#define CMSYS_TURN_UNITS 3
#define CMSYS_TURN_SECONDS 4
/* the turns the server keeps in flight beyond the next (docs/lockstep.md, turns); 0 in single player */
#define CMSYS_TURN_LOOKAHEAD 5
#define CMSYS_TURN_IDLE 0       /* CMSYS_TURN_COUNT of a turn without a minute: the start's and the day end's, while
                                   the server's clock stands */
/* the port's single player on the in-process session (docs/network.md, the in-process transport), to the server,
   which takes it and relays none: its clock as the game runs it, sent when it changes (netrec.c) */
#define CMSYS_SOLO_CLOCK 0x44
#define CMSYS_SOLO_CLOCK_SECONDS 0      /* the game seconds a clock update adds (sv_ClockSeconds), 0: it stands */
#define CMSYS_SOLO_CLOCK_UPDATE_TICKS 1 /* the ticks between two clock updates (SV_CLOCK_TICKS) */
#define CMSYS_SOLO_CLOCK_DAY_END 2      /* 1: the day ends at 23:00; 0: the clock runs on past it (the tutorial) */
/* the port's: a scene party's shared changes, which the original made in place on one machine (cmscene.c, the
   parties' shared lifetime) */
#define CMSYS_PARTY_POSTPONE 0x45 /* the owner moves the party's time: arg[CMSYS_PARTY_AT] the new one */
#define CMSYS_PARTY_END 0x46      /* reserved: an older recording's party end, refused */
#define CMSYS_PARTY_ID 0          /* the party's id */
#define CMSYS_PARTY_AT 1          /* CMSYS_PARTY_POSTPONE's AITIME, from this arg on */
/* reserved: an older recording's fight member ready, refused; a fight starts in its shared run (cmscene.c) */
#define CMSYS_FIGHT_READY 0x47
/* the port's: the single player's pause key in a fight (DIK_SPACE), arg[CMSYS_PARTY_ID]: the fight's simulation stops
   and goes on at a turn, as in a replay (cm_FightLoop) */
#define CMSYS_FIGHT_PAUSE 0x48
/* the port's desync check (docs/lockstep.md): every game's hash of its state at a minute's message point
   (netsum.h's total), to the server, which takes it and relays none; the session compares the players' hashes of a
   minute (src/zig/server/session.zig) */
#define CMSYS_STATE_HASH 0x49
#define CMSYS_HASH_YEAR 0 /* the minute: ai_Time_rec's year, hour and min */
#define CMSYS_HASH_HOUR 1
#define CMSYS_HASH_MIN 2
#define CMSYS_HASH_LOW 3 /* the hash's low 32 bits */
#define CMSYS_HASH_HIGH 4
/* the server's: the players' hashes of the minute CMSYS_HASH_YEAR .. CMSYS_HASH_MIN differ from it on, or agree again
   there after they differed */
#define CMSYS_DESYNC 0x4a
#define CMSYS_DESYNC_APART 3 /* 1: they differ, 0: they agree again */
/* the port's: a new single player game's seed, arg[0]: its game sends it and seeds rand() and the simulation's
   generator when it comes back (f3init.c init_SetupNewGame), so that a recording holds it (netrec.h). A network
   game's seed comes with CMSYS_MISSION_MODE */
#define CMSYS_GAME_SEED 0x4b
/* the port's: an AP event, which only an older save's message queues hold: its load registers it (ls.c
   ls_TakeQueuedApEvents), no machine sends one and its arrival does nothing. The number is not given to another */
#define CMSYS_AP_EVENT 0x4c
#define CMSYS_AP_KEY 0
#define CMSYS_AP_INCOME 1
#define CMSYS_AP_COST 2
#define CMSYS_AP_NAME 3 /* the name's bytes from this arg on (HEAPEVENT.name) */
/* the port's: a player's answer to a party's shared run (cmscene.c cm_SendPartyInput), after CMSYS_PARTY_ID: the
   bits CMSYS_ANSWER_MASK of the answer slot CMSYS_ANSWER_SLOT become CMSYS_ANSWER_VALUE's */
#define CMSYS_PARTY_ANSWER 0x4d
#define CMSYS_ANSWER_SLOT 1
#define CMSYS_ANSWER_VALUE 2
#define CMSYS_ANSWER_MASK 3
/* 1 + the answer slot whose human is done with the run's questions, 0 none (and CMSYS_ANSWER_SLOT may be -1) */
#define CMSYS_ANSWER_DONE 4
/* the run's phase the input answers: one that arrives after it is dropped */
#define CMSYS_ANSWER_PHASE 5

/* cm_NetFlags, this client's role in the network game: the server ORs them in with CMMSG_NETFLAGS, the day end
   (CMSYS_DAY_END) swaps CM_NET_MASTER and CM_NET_NOT_MASTER */
#define CM_NET_HOST 0x01  /* the host: it uploads the save game / city to the server (the server's SRV_LOADER) */
#define CM_NET_JOINED 0x02 /* another player: it receives the game */
#define CM_NET_STARTED 0x04 /* every side has the game: it starts */
/* CM_NET_MASTER runs the shared simulation (day end incomes, events, history, elections) for everybody; the server
   makes the host it at the start and its first connection at every day end */
#define CM_NET_MASTER 0x08
#define CM_NET_NOT_MASTER 0x10 /* set together with clearing CM_NET_MASTER */

#define CM_SENDER_SERVER 0xff /* G17MSG.sender of a message the server makes */
#define CM_UNSEQUENCED (-1)   /* G17MSG.idx / NETPKT.idx of a message outside the send ring (no sequence check) */
#define CM_BLOCK 0x80         /* the bytes of a load block / split message part (G17MSG.data) */

/* the send slots: a queued message's slot in cm_SendRing / cm_TxStates_tbl (the handle cm_QueueSend returns) */
#define CM_SEND_SLOTS 0x8000 /* a power of two: the sequence number & (CM_SEND_SLOTS - 1) is the slot */
#define CM_RX_RECORDS 0x2000 /* the receive records of cm_RxPoolArr (the server's SRVCLIENT.rxPool / txPool) */
/* G17STAT.state, what became of a sent message (cm_GetSlotState) */
#define CM_SLOT_NONE (-1)  /* cm_GetSlotState: no such slot */
#define CM_SLOT_PENDING 0  /* sent, its answer has not come yet */
#define CM_SLOT_DONE 1     /* run (also an idle slot) */
#define CM_SLOT_REFUSED 2  /* refused: its check failed or the server rejected it */

#define CM_HELLO_MAGIC 0xa03ef57c /* G17HELLOMSG.magic */
#define CM_HELLO_HOST 1           /* G17HELLOMSG.value in the answer: the first connection (SRV_HOST) */
#define CM_HELLO_JOINED 2         /* the others */
#define CM_HELLO_OTHER_VERSION 3  /* the port's: a game whose build or game data differ from the host's; it is closed */

/* the kinds of the lobby message CMMSG_LOBBY (G17LOBBYMSG.kind; cm_ExLobby, lb_ExLobbyServerCommand) */
#define CMLOBBY_LIST 0  /* the ids of the players in the lobby */
#define CMLOBBY_READY 1  /* a player's ready flag */
#define CMLOBBY_JOIN 2  /* a player joins with its record */
#define CMLOBBY_LEAVE 3  /* a player leaves (value 1: the host, the lobby closes) */
#define CMLOBBY_CHANGED 4  /* a player's changed record */
#define CMLOBBY_REQUEST 5  /* asks for a player's record */
#define CMLOBBY_CHAT 6

typedef struct
    G17MSG { /* 0x99 bytes, a game message (its head is net.h's NETPKT) */
  unsigned char type;  /* 0x00 */
  unsigned short size; /* 0x01, cm_MessageSize */
  unsigned char
      sender; /* 0x03, 0 when sent; the parts of one split message match by it and by seq
                 (reasoned guess: the sender's slot, filled in by the server). The port's server fills in the
                 sender's player index (ai_NetPlayer's) in the game, CM_SENDER_SERVER in its own messages */
  int idx;          /* 0x04, its slot in the send ring */
  unsigned int seq; /* 0x08 */
  unsigned int
      next7; /* 0x0c, seq of the next part of a split message (type 7), 0: none */
  union {
    unsigned char data[0x81]; /* 0x10 */
    G17HELLOMSG hello;        /* 0x10, message 3 */
    G17LOADSIZEMSG load;      /* 0x10, message 8 */
    G17CHARIDMSG stop;        /* 0x10, message 0x31 */
    G17CHARIDMSG halt;        /* 0x10, message 0x4d */
    G17CHARIDMSG chrDelete;   /* 0x10, message 0x57 */
    G17CARTSTATEMSG cart;     /* 0x10, message 0x33 */
    G17STAGEMSG stage;        /* 0x10, message 0x34 */
    G17ANIMMSG anim;          /* 0x10, message 0x37 */
    G17OWNERMSG owner;        /* 0x10, message 0x38 */
    G17BLDMSG destroy;        /* 0x10, message 0x3b */
    G17HANDOVERMSG handOver;  /* 0x10, message 0x3c */
    G17MASTERMSG master;      /* 0x10, message 0x65 */
    G17EFFECTMSG effect;      /* 0x10, message 0x66 */
    unsigned short
        splitLen; /* 0x10, in the first part of a split message (type 7 chain): the length
                     of the whole, its bytes follow at data + 2 */
    G17BUILDMSG build;     /* 0x10, message 10 */
    G17OBJMSG obj;         /* 0x10, message 0x2d */
    G17GOTOMSG go;         /* 0x10, message 0x35 */
    G17GATEMSG gate;       /* 0x10, message 0x36 */
    G17HOMEMSG home;       /* 0x10, message 0x39 */
    G17UPGRADEMSG upgrade; /* 0x10, message 0x3a */
    G17MODELMSG model;     /* 0x10, message 0x3e */
    G17BLDMSG smoke;       /* 0x10, message 0x42 */
    G17CHARIDMSG skills;   /* 0x10, message 0x43 */
    AMTAPP app;            /* 0x10, message 0x44 */
    AMTMSG office;         /* 0x10, message 0x45 */
    AMTTRADE trade;        /* 0x10, message 0x5c */
    GVDECMSG decision;     /* 0x10, message 0x46 */
    GVMOVE graveMove;      /* 0x10, message 0x61 (cm_SendGraveMove) */
    GVSHOTMSG
    shots; /* 0x10, message 0x67 (cm_SendShots; cm_ExShots starts it) */
    ORDINITMSG
    record; /* 0x10, message 0x56 (0x4c5e80's, no sender in the port): ord.c's message record */
    G17CHARCLEARMSG clear;         /* 0x10, message 0x47 */
    G17SETJOBMSG setJob;           /* 0x10, message 0x48 */
    G17OBJIDMSG freeObject;        /* 0x10, message 0x4a */
    G17OBJCELLMSG objCell;         /* 0x10, message 0x4e */
    G17SCRIPTMSG script;           /* 0x10, message 0x53 */
    G17SPAWNMSG spawn;             /* 0x10, message 0x49 */
    G17CHATMSG chat;               /* 0x10, message 0x4b */
    G17CHARMSG chr;                /* 0x10, message 0xb */
    G17NAMEDCHARMSG named;         /* 0x10, message 0xc */
    G17TAKEOVERMSG takeover;       /* 0x10, message 0xd */
    G17DELETEMSG del;              /* 0x10, message 0xe */
    G17MOVEGOODSMSG moveGoods;     /* 0x10, message 0xf */
    G17SELLMSG sell;               /* 0x10, message 0x11 */
    G17MAKEMSG make;               /* 0x10, message 0x12 */
    G17MOVEMSG move;               /* 0x10, message 0x13 */
    G17REMOVEGOODSMSG removeGoods; /* 0x10, message 0x14 */
    G17CREATEOBJMSG createObj;     /* 0x10, message 0x15 */
    G17FIELDS fields;              /* 0x10, messages 0x16 / 0x17 / 0x18 */
    G17SETFIELDMSG setField;       /* 0x10, message 0x19 */
    G17FLOATDELTAMSG floatDelta;   /* 0x10, message 0x1a */
    int nextEventId; /* 0x10, message 0x1c: the next event id (ai_EventId) the original's client adopts from the
                        server (the port's counts on every machine); its long message is in cm_LongMessage_arr */
    G17SETHEMSG setHE;               /* 0x10, message 0x1d */
    AITIME time;                     /* 0x10, message 0x1e */
    G17KILLMSG kill;                 /* 0x10, message 0x21 */
    G17RETIRECRIMEMSG retireCrime;   /* 0x10, message 0x23 */
    G17PROOFMSG proof;               /* 0x10, message 0x24 */
    G17DROPEVIDENCEMSG dropEvidence; /* 0x10, message 0x25 */
    G17HIREMSG hire;                 /* 0x10, message 0x3d */
    G17GOODSMSG
    goods; /* 0x10, message 0x40; the record of message 0x3f begins with the same player /
              item head (the whole goods record follows it) */
    G17GEBMSG geb;               /* 0x10, message 0x4c */
    G17RELMSG rel;               /* 0x10, message 0x1b */
    G17SYSMSG sys;               /* 0x10, message 0x20 */
    CRIME crime;                 /* 0x10, message 0x22 */
    G17MEMBERSTATEMSG cut;               /* 0x10, message 0x26 */
    G17FIGHTORDERMSG cutEntry;     /* 0x10, messages 0x50 / 0x51 */
    G17SKILLMSG skill;           /* 0x10, message 0x5d */
    G17SPYMSG spy;               /* 0x10, message 0x5e */
    G17PARTYMSG leaveParty;      /* 0x10, message 0x2a */
    G17PARTYIDMSG cancelParty;   /* 0x10, message 0x58 */
    G17CUTREADYMSG ready;        /* 0x10, message 0x59 */
    G17APDELTAMSG apDelta;           /* 0x10, message 0x5a */
    G17HELDROUNDSMSG heldRounds; /* 0x10, message 0x5b */
    G17REMOVEMSG remove;         /* 0x10, message 0x2b */
    G17PLANTMSG plant;           /* 0x10, message 0x2c */
    G17WALKMSG walk;             /* 0x10, message 0x2e */
    G17CHRPLACEMSG place;        /* 0x10, messages 0x2f / 0x30 */
    G17TABLEMSG table;           /* 0x10, message 0x54 */
    G17FIGHTMSG fight;           /* 0x10, message 0x55 */
    G17ROUTEMSG route;           /* 0x10, messages 0x68 / 0x69 */
    G17LOBBYMSG lobby;           /* 0x10, message 0x5f */
    CMNEWPARTYMSG newParty;      /* 0x10, message 0x27 */
    CMPOSMSG chrPos;             /* 0x10, message 0x32 */
    CMWALKPATHMSG walkPath;      /* 0x10, message 0x4f */
    GVORDER graveOrder;          /* 0x10, message 0x60 (cm_SendGraveOrder) */
    GVRAISE raiseDead;           /* 0x10, message 0x62 (cm_SendRaiseDead) */
    AHMCREATEMSG ahmCreate;      /* 0x10, message 99 (ahm_CreateAlchemist) */
    AHMORDER ahmOrder; /* 0x10, message 100 (the alchemist commands) */
  };
  union {
    struct G17MSG *prev; /* 0x91 */
    int prevIdx; /* 0x91, its record index while saved (ls_WriteMessageQueues; -1: none) */
  };
  union {
    struct G17MSG *next; /* 0x95 */
    int nextIdx;         /* 0x95, the same */
  };
} G17MSG;
typedef char declpad_sizeG17MSG[sizeof(G17MSG) == 0x99 ? 1 : -1];

typedef struct
    G17STAT { /* 10 bytes, cm_TxStates_tbl[]: the state of a sent message */
  unsigned char state; /* 0x00, 0 sent, 1 free, 2 failed */
  unsigned char
      kind; /* 0x01, what value holds: 0 nothing, 1 a character, 2 a building */
  int idx;  /* 0x02 */
  union {   /* 0x06, what the message made (kind): */
    void *ref; /* its record at run time (cm_GetSlotValue) */
    int value; /* the record's id while saved (ls_RefsToIds / ls_IdsToRefs,
                  ls_FixupAfterLoad; port-side: 4 bytes in the save game) */
  };
} G17STAT;
#pragma pack(pop)

typedef struct
    CMJOIN { /* 0x30 bytes at 0x9367a0 (cm_JoinChar, after the 8 records of
                cm_LobbyPlayersArr): the character of a joined saved game, from its LSHDR
                (main_JoinNetworkGame) */
  char text1[0x10]; /* 0x00, LSHDR.charText1 */
  char text2[0x10]; /* 0x10, LSHDR.charText2 */
  int char164;      /* 0x20 */
  int char09;       /* 0x24 */
  int char0c;       /* 0x28 */
  int char54;       /* 0x2c */
} CMJOIN;

#define CM_PARTY_RECORDS 96 /* cm_Parties_arr */
#define CM_PARTY_FIGHT 3    /* the scene party kind of a fight (cmscene.c cm_RegisterSceneKind, cm_RunFight) */
#define CM_PARTY_DUEL 4     /* a duel's (cm_RunDuel) */
#define CM_PARTY_WEDDING 6  /* a wedding's (cm_RunWedding) */
#define CM_SCENE_KINDS 12   /* cm_KindsArr */
/* CMPARTY.flags */
#define CM_PARTYF_PENDING 1       /* a pending run at the round's start (the council's, ai_RunPendingParties) */
#define CM_PARTYF_HOST_RUNS 2     /* the host's machine runs its cutscene */
#define CM_PARTYF_RUNNING 4       /* its cutscene runs (cm_ExecCutscene) */
#define CM_PARTYF_AT_BUILDING 0x10 /* it takes place at its building targetId */
#define CM_PARTYF_CINEMASCOPE 0x20 /* the letterbox and the form the texts go to */
#define CM_PARTYF_NO_PANEL 0x40   /* the panel stays off (cm_ExecCutscene sets it under sv_FrameMask 0x200000) */
#define CM_PARTYF_INVITED 0x80    /* the members join by readiness, not asked (cm_CutsceneReady) */
/* CMPARTY.fight.flags: what led to the fight */
#define CM_FIGHT_AMBUSH 1  /* robbers ambush carts (he_RunAmbush) */
#define CM_FIGHT_ASSAULT 2 /* raiders attack a building (he_RunAttack, he_RunRaid) */
#define CM_FIGHT_PATROL 4  /* a country patrol meets robbers (he_RunCountryPatrol) */
#define CM_FIGHT_IN_TOWN 8 /* with CM_FIGHT_AMBUSH: the carts are in the town */
/* the scene party records (0x925520, 96 of 0x114 bytes: +0 id (-1 free), +8 kind, +0x14 the thing, +0x26 flags, +0x30 used);
   a fight is one too (cm_RunFight's record, cm_FightRecord) */
typedef struct CMPARTY {
  int id;
  int runsHere; /* 0x04, 1: this machine runs the party's cutscene once its hour has come (cm_UpdateParties; an
                   invitation accepted, he_c.c); this machine's own */
  unsigned char kind; /* 0x08 */
  char pad09[3];
  int host; /* 0x0c, the netId of the player's character who holds it (gv_PassSentence, he.c);
               of a fight the player whose fight it is (cm_FightOwner) */
  char pad10[4];
  int targetId; /* 0x14, what the party is about, -1 none: of a fight the defender's building (its type picks
                   the scenario, its role the defender voices), of an auction or a bankruptcy the building sold, of a
                   sale (kind 11) the object, of a party at a building that one (CM_PARTYF_AT_BUILDING) */
  AITIME time;         /* 0x18, when it takes place (ai_Time_rec plus some hours) */
  unsigned char flags; /* 0x26, CM_PARTYF_* */
  char pad27;
  int ready; /* 0x28, 0 until the ready message 0x59 arrives (cm_ExCutsceneReady), then 1: no more ready
                check before its time (cm_UpdateParties) */
  int form; /* 0x2c, the form the local run prints the members' texts in (d2_SetForm); this machine's own */
  unsigned char
      used; /* 0x30, the number of members[] (cm_AddPartyMember: at most 16) */
  unsigned char
      b31; /* 0x31, 8 when the party copied in left it 0 (cm_AllocParty) */
  char pad32[2];
  int members
      [16]; /* 0x34, the members' netIds (-1 for one removed, cm_RemovePartyMember); of a fight
               the leading characters, [0] the attacker (cm_FightAttacker), [1] the defender
               (cm_FightDefender); cm_MemberStates[i] is the member state of members[i] */
  unsigned char
      offerKind; /* 0x74, of a wedding party (he.c's offer event): the offer's kind (AIJOB.trialAt.kind) */
  char pad75[3];
  unsigned int
      seed; /* 0x78, the random seed the scene runs with (cut_RandSeed) */
  union {
    struct {
      signed char
          variant; /* 0x7c, written by gv_PassSentence with a random 0 .. 4; read signed (movsx: cm_RunDuel, cm_RunExecution) */
      unsigned char
          quiet; /* 0x7d, of an execution: 1, the aftermath sends no notes (cm_ExecutionAftermath;
                    ai_CommandExecution sets it, gv_PassSentence clears it) */
    };
    int eventId; /* 0x7c, of a wedding party: the id of the offer event (AIJOB.id) that made it */
    int crimeState; /* 0x7c, of a trial: the state its crimes were handed over in (cm_CheckTrial opens them
                       again with cm_SendHandOverCrimes) */
    struct {        /* 0x7c, of an auction (kind 10, cm_RunAuction) */
      int building; /* 0x7c, the id of the building auctioned (gm_BuildQuery 1, 1) */
      int price;  /* 0x80, the start price */
      int zero84; /* 0x84, only seen written 0 by he.c's auction event (he_RunLeaseAuction), no reader known */
    } auction;
    struct
    { /* 0x7c, of a fight (kind 3, posted by he.c's raid / ambush events; cm_RunFight,
         cm_SetupFightScene, cm_FightRecord) */
      unsigned char
          flags; /* 0x7c, CM_FIGHT_*: what led to the fight; picks the scenario, voices and aftermath */
      char pad7d[3];
      int defenders
          [16]; /* 0x80, the netIds of the defending fighters (up to six living characters whose
                   building, AICHAR.workplace, is the one raided), -1: none */
      int attackers
          [16]; /* 0xc0, the netIds of the attacking fighters (up to six raiders), -1: none */
      int carts
          [3]; /* 0x100, the objIds of the carts in the fight (an ambush raids them, he_RunAmbush),
                  -1: none */
      int attackerBld; /* 0x10c, the id of the attackers' start building: its role picks the attacker
                          voices */
      int escort; /* 0x110, the carts' escort: the arming kind ai_ArmGateGuards keeps (0 none,
                     1 .. 3); the AI side of a won raid takes the loot when random 0 .. 4 is above it */
    } fight;
  };
} CMPARTY;
typedef char cm_AssertCMPARTY[sizeof(CMPARTY) == 0x114 ? 1 : -1];

/* a member's ask callback of a scene kind: his record and 0x4e3830's context, which is the kind's own
   (CMSESSIONREQ *, AIPLAN *, CMAUCTION *, the party ..) */
typedef void (*CMASK)(CMMEMBERSTATE *r, void *ctx);

/* a scene kind (cm_KindsArr, 0x92c500, 12 of 0x14 bytes, filled by cm_RegisterSceneKind) */
typedef struct CMKIND {
  void (*run)(CMPARTY *party); /* 0x00, the scene (cm_ExecCutscene) */
  CMASK askPlayer;            /* 0x04, asks a player's character (kind 6), 0x4e3830 */
  CMASK askComputer;          /* 0x08, asks a computer member (cm_SessionAskAI, cm_AuctionAskAI, cm_DuelAskAI) */
  signed char
      allAtOnce; /* 0x0c, 1: 0x4e3830 asks the members all at once, 0: one after the other */
  char pad0d[3];
  int (*check)(CMPARTY *party); /* 0x10, 0 cancels the party (cm_UpdateParties), 0: none */
} CMKIND;
typedef char cm_AssertCMKIND[sizeof(CMKIND) == 0x14 ? 1 : -1];

typedef struct
    AIWEAPON { /* 0x5c bytes, the 10 weapon records ai_WeaponRecords (ai_FindWeaponRecord) */
  int id; /* 0x00, the goods item */
  unsigned char
      accuracy; /* 0x04, the hit chance in percent of the fighter's skills[3] (cm_Attack) */
  unsigned char
      dmgMin; /* 0x05, the least damage (the bomb adds a random part below dmgMax - dmgMin) */
  unsigned char dmgMax; /* 0x06, the most damage */
  unsigned char
      ranged; /* 0x07, 1: a thrown or shot weapon (0x174 / 0x176 / 0x15e / 0x160; the fight setup
                 places such fighters at the FERN dummies, cm_PlaceFighters reads the ids) */
  unsigned char unk08; /* 0x08, 1 (2 for the item 0x174); no reader found */
  unsigned char
      speed; /* 0x09, times 2/7 the fighter's CHARACTER.walkSpeed (cm_AddFighter) */
  unsigned char
      unk0a; /* 0x0a, 1 for the stabbing / cutting weapons 0x154 / 0x156 / 0x158 and the fists;
                no reader found */
  char pad0b;
  float
      range; /* 0x0c, the farthest a hit reaches (cm_HitAction: the hitter's distance to the
                victim's body) */
  unsigned char unk10; /* 0x10, 2 / 5 / 10 by weapon; no reader found */
  char anim
      [0x43]; /* 0x11, the hitter's animation (copied to the hit action's name) */
  int unitName; /* 0x54, the name of a fighter with the weapon (TXT_K_EINHEITEN + n: "Dolch-Stecher" ..; an
                   argument of the poison dagger's news) */
  int kind; /* 0x58, 1 / 2: used up with the item (cm_CharWeapon refuses an item with nothing left) */
} AIWEAPON;
typedef char cm_AssertAIWEAPON[sizeof(AIWEAPON) == 0x5c ? 1 : -1];
/* the uses of a weapon item of AIWEAPON.kind 1 (shots: pistol, crossbow) and kind 2 (throws: bomb, pot grenade), as
   gm_CreateObject gives them and every fight resets them (cm_AddFighter) */
#define AI_WEAPON_SHOTS 15
#define AI_WEAPON_THROWS 6
/* AIWEAPON.kind of the weapons used up with the item: shots (pistol, crossbow) and throws (bomb, pot grenade) */
#define AI_WEAPON_KIND_SHOTS 1
#define AI_WEAPON_KIND_THROWS 2

#endif
