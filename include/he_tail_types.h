/* The records and sizes an event's tail (he_tail.h) names. world.h includes it before HEEVENT, after AITIME. */
#ifndef HE_TAIL_TYPES_H
#define HE_TAIL_TYPES_H

#include "d3_types.h" /* D3VECTOR */

/* the personnel book's applicant rows a worker hire asks for (AIMSG.hireRows, HEEVENT.workerHireRequests) */
#define HE_HIRE_ROWS 12

#pragma pack(push, 1)
typedef struct
    AITRIALAT { /* 15 bytes at the tail's +0x18 of the trial event 0x2c (HEEVENT.trialAt): the clock
                   follows the kind byte unaligned, at +0x19 (the original's pack(1) words) */
  signed char
      kind; /* +0x0, the trial kind compared between the pending trials (CMPARTY.offerKind of its party) */
  AITIME
  clock; /* +0x1, the trial's clock: now + 0x18 units, its hour 0xa and minute 0 (the trial's day,
            ai_FillTrialTab) */
} AITRIALAT;
#pragma pack(pop)

typedef struct
    G14MSG { /* an AI message, the argument of rmsg.c's callbacks (ai_RunMessage) */
  int id;              /* 0x00, a character id */
  unsigned short type; /* 0x04, 0..0x44, the table index; text 0x12e7 + type */
} G14MSG;

typedef struct HEWALKSLOT {
  int chr;    /* 0x0, the walking character's netId (gm_FindChar), -1 free */
  int target; /* 0x4, the building it walks to (gm_FindById's building) */
  unsigned char stage; /* 0x8, the walk's stage counter */
  unsigned char
      state; /* 0x9, flags: 1 counted, 4 done, 0x10 played, 0x20 a character with +0x1f0, 0x40 held */
  unsigned char
      step; /* 0xa, the step through ai_lpBuildings (a random ai_RandomStrides entry) */
  unsigned char bldIndex; /* 0xb, the ai_lpBuildings index of the building */
  unsigned char holdHour; /* 0xc, the hour the character was held at, 0xff none (@original: signed, so
                             he_StepWalk's test of the sign-extended byte for 0xff never held) */
  unsigned char pad[3];
} HEWALKSLOT;

#endif
