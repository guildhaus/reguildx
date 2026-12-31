/* The records and sizes an event's tail (he_tail.h) names. world.h includes it before HEEVENT, after AITIME. */
#ifndef HE_TAIL_TYPES_H
#define HE_TAIL_TYPES_H

/* the personnel book's applicant rows a worker hire asks for (AIMSG.hireRows, HEEVENT.workerHire.requests) */
#define HE_HIRE_ROWS 12

typedef struct
    G14MSG { /* an AI message, the argument of rmsg.c's callbacks (ai_RunMessage) */
  int id;              /* 0x00, a character id */
  unsigned short type; /* 0x04, 0..0x44, the table index; text 0x12e7 + type */
} G14MSG;

#endif
