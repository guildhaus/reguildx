/* The office record of amt_Offices (the World's, world.h), the office kind record (amt_Kinds) and the candidate
   entry of the candidate lists (amt_GetOfficeCandidates), for the units that declare the table without the rest of
   amt.h: types only. amt.h includes it. */
#ifndef AMT_TYPES_H
#define AMT_TYPES_H

#include "world.h" /* AMTOFFICE, the World's */

typedef struct
    AMTKIND { /* 0x18 bytes, a kind of office (the table 0x60ed58, 30 records) */
  int id;     /* 0x00, the kind */
  int col;    /* 0x04, the column of the rate table */
  unsigned char level; /* 0x08 */
  char pad09[3];
  int salary; /* 0x0c */
  int twoHolders; /* 0x10, the office takes two persons */
  float
      friendship; /* 0x14, the friendship value amt_Rating adds or takes off (5.0 .. 12.0) */
} AMTKIND;

typedef struct
    AMTCAND { /* 12 bytes: a kind of office, its rate for a character, its level */
  int kind;
  float rate;
  unsigned char level;
  char pad09[3];
} AMTCAND;

#pragma pack(push, 1)
typedef struct
    AMTAPP { /* an application: the person, the office(s) and the kind (7 bytes), the
                data of message 0x44 (cm_SendApplication, amt_ApplyForOffice) */
  int id;               /* 0x00, the character's netId */
  unsigned char office1, office2; /* 0x04, the first office and the second (0xff: none) */
  unsigned char kind;   /* 0x06, the office kind */
} AMTAPP;
typedef struct
    AMTMSG { /* the office message of amt_SendOfficeMessage (0x4e6680): 15 bytes, the data
                of message 0x45 (cm_SendOfficeRecord) */
  unsigned char
      office; /* 0x00, the office (compared with AMTOFFICE.office as a byte) */
  int owner;  /* 0x01, the new owner's netId or -1 */
  unsigned char state; /* 0x05, the office's new state */
  unsigned char code;  /* 0x06, the code (0xff: none; amt_CheckOfficeMessage) */
  int second; /* 0x07, the second character's netId or -1 (announced to the new owner) */
  char pad[4]; /* 0x0b */
} AMTMSG;
typedef struct
    AMTTRADE { /* the swap message (10 bytes), the data of message 0x5c (cm_SendTradeMessage,
                  amt_SendOfficeSwap) */
  int id;             /* 0x00, the requester's netId */
  unsigned char office1, office2; /* 0x04, the two offices (AMTOFFICE.office) */
  int apPrice;                    /* 0x06, the AP the requester pays, 6 (amt_ExecuteSwapMessage) */
} AMTTRADE;
#pragma pack(pop)

#endif
