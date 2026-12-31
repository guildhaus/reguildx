/* The job record of f3gm.c's table 0x61a688 (gm_GetJobTalents returns it by value), for the units that use it
   without the rest of f3gm.h: types only. f3gm.h includes it. */
#ifndef F3GM_TYPES_H
#define F3GM_TYPES_H

typedef struct JOBTALENTS { /* 6 bytes, one per job at 0x61a688 */
  unsigned char skills
      [5]; /* 0x0, the five skill bytes a character of the job starts with (0x507690 ages them into a new character's +0x80..+0x84, the player profile copies them into its talents) */
  unsigned char
      rank; /* 0x5, 1..4 in the table: a guess from the values and the rank byte +0xd */
} JOBTALENTS;

typedef struct
    GMHANDOUT { /* 12 bytes, gm_HandOutMoney's out record (he_RunChurchService's local) */
  int count;    /* 0x0, the number of characters paid */
  int sum;      /* 0x4, the sum paid (the caller takes it from the owner) */
  struct AICHAR *
      partner; /* 0x8, the partner the relation is sent to, 0: none (the church service's hired preacher) */
} GMHANDOUT;

typedef struct
    GMHEAD { /* 0x44 bytes, a head record (gm_CharNameRecord's tables 0x6118a8 .. 0x617398) */
  int key; /* 0x00, the job / title id the record belongs to, 0 = the end of a table */
  char
      name[0x30]; /* 0x04, the model name, "<name>_<suffix>" (bergmann3_MANN) */
  int heads
      [4]; /* 0x34, the icon numbers of the four heads, 0xff = not resolved yet (gm_ResolveHeadIcons) */
} GMHEAD;

typedef struct
    GMINCOME { /* 0x38 bytes, a character's incomes (0x4fa4b0 clears it, the kind functions fill the first free entry) */
  unsigned char
      kind[6]; /* 0x00, the income kind of each entry (1 .. 5), 0 = free */
  char pad06[2];
  int amount[6]; /* 0x08, the amount */
  int rate[6]; /* 0x20, the rate in percent it was computed with (AIDEC.cur) */
} GMINCOME;

#include "ai_types.h"

#include "ai_bld.h" /* AIBTYPE (ai_BTypes) */

/* an event of the kind 0x23 (he_FindEvent(1, 0, 0x23)) as gm_BuildingEvents / gm_CreditEvents read it */

/* the character statistics gm_CharStatistics (0x91b500, 0x68 bytes) as gm_CountCharacters (0x4fdfd0) fills
   them: per age bucket (gm_CharAge / 10, clamped to 0 .. 7) the count and the average health / base health */
typedef struct GMCHARSTATS {
  int count;       /* 0x00, the living persons of kind < 10 */
  int ageCount[8]; /* 0x04, the persons per age bucket */
  float
      underAge; /* 0x24, the share of the persons under age (gm_IsUnderAge), in percent */
  float health
      [8]; /* 0x28, per age bucket: gm_CharacterHealth summed, then in percent of baseHealth */
  float baseHealth
      [8]; /* 0x48, per age bucket: gm_CharacterBaseHealth summed, then the average */
} GMCHARSTATS;

/* a disease kind's record (12 bytes, ten of them at 0x617850, gm_GetDisease copies one out): kinds 1 .. 9 are the
   bit fields of a character's word +0x2c (gm_CatchDisease) */
typedef struct GMDISEASE {
  int kind;   /* 0x00, the record's own kind (0 .. 9) */
  float cost; /* 0x04, the health a catch costs per point of severity */
  int range;  /* 0x08, the severity is util_Random(range) */
} GMDISEASE;

/* a point of a town's yearly inhabitants (ten of them per town in gm_TownInhabitants, the city file's
   "Einwohner_%i", increasing years until the first that is not; gm_UpdateMarket interpolates between them by month) */
typedef struct GMPOINT {
  int year;
  int value;
} GMPOINT;

#define GM_TOWNS 4 /* the port's: ai_Towns's entries */
/* a player's line of the ranking gm_RankPlayers fills (0x24 bytes; the names from its log format 0x61ac40) */
typedef struct GMRANK {
  unsigned short id; /* 0x00, the character index */
  short pad02;
  int worth; /* 0x04, "vermoegen": gm_GetWorth, at least 1 */
  float
      worthShare; /* 0x08, "vermoegen_trend": worth / the highest worth of the ranked */
  float title;  /* 0x0c, the character's level / 9 */
  float office; /* 0x10, "amt": the kind levels of its two jobs / 13 */
  float
      reputation; /* 0x14, "ansehen": the mean liking of the other players and townsmen / 100 */
  float talents; /* 0x18, "talente": the sum of the five skills / 1260 */
  float sum;     /* 0x1c, the weighted sum of the five values */
  int points;    /* 0x20, sum * the highest worth / 10000 */
} GMRANK;

#pragma pack(push, 1)
/* the calendar record gm_ClockToDate fills (10 bytes) */
typedef struct GMDATE {
  signed char
      day; /* 0x0, the day of the month: 1 from gm_ClockToDate, gm_BirthDate /
              gm_DeathDate pick it (the character info panel prints it signed) */
  signed char month;  /* 0x1, the first month of the season: season * 3 + 1 */
  short year;         /* 0x2, day + 0x578 */
  unsigned char hour; /* 0x4 */
  unsigned char min;  /* 0x5 */
  int sec;            /* 0x6, the clock's seconds field (unaligned) */
} GMDATE;
#pragma pack(pop)

typedef struct
    RTNODE { /* 0x34 bytes, a node of the research tree layout gm_TreeNodes (f3gmt.c,
                0x76fde0; gm_LayoutTree fills it, the tree window draws it) */
  int id, p1, p2;           /* 0x00, the item and its two parents */
  unsigned short rank, pad; /* 0x0c */
  int x, y, z;              /* 0x10 */
  int l
      [5]; /* 0x1c, l[2] (0x24) the node's button object, -1: none (the lc units' tree
              windows find the clicked node by it) */
  unsigned char flag; /* 0x30 */
} RTNODE;

#endif
