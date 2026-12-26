/* he_grave.h: the public prototypes and extern declarations of unit he_grave: split from he_b */
#ifndef HE_GRAVE_H
#define HE_GRAVE_H

struct AICHAR;

/* the port's: a graveyard worker's pose ends and his lazing bit (AICHAR.flags1b4 bit 0, svgrave.c ai_EndCharExtra) is
   set to lazy; by message where his job is alike on every machine (ai.c ai_JobShared) */
void he_GraveWorkerPose(struct AICHAR *ch, int lazy);

#endif
