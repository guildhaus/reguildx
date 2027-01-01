/* Declarations of mission.c (0x4b39f0..): missions ("Auftraege"). Names are ours. */
#ifndef MISSION_H
#define MISSION_H

#include "am.h"

#include "world.h" /* MISSION, ai_Missions, ai_MissionMode */
typedef struct
    G13TYPE { /* 0x1c bytes, ai_MissionTypes[48], the mission types */
  int type;   /* 0x00 */
  int kind;   /* 0x04, 0..5 */
  int text;   /* 0x08, text id */
  int offerSpeech; /* 0x0c, the nn of the offer speech "_AUFTRAEGE_VERGABE_HS_nn" (the dialog
                      that shows the mission and asks; ai_MissionOfferDialog / ai_MissionInfoDialog) */
  int speech; /* 0x10, the speech number nn (_AUFTRAEGE_ERFOLG_HS_nn) */
  int goal; /* 0x14, the goal amount a condition compares against (count, sum, percent or minutes) */
  int threshold; /* 0x18, the condition's second amount: the skill level each of the five
                    skills must reach (types 4 / 9 / 29), the minutes a timed condition must
                    hold (the other timed readers); -1: unused */
} G13TYPE;

#define AI_MISSION_TYPES 48
extern G13TYPE ai_MissionTypes[AI_MISSION_TYPES]; /* 0x601f88 */

/* ai_MissionMode without missions */
#define AI_MISSION_MODE_NONE (-1)
/* ai_MissionPartner without a mission done */
#define AI_MISSION_PARTNER_NONE (-1)
/* the kind of the network's one mission of all players (ai_MissionMode 5, ai_MissionCompleteDialog); the single
   player's choice of the next mission (ai_ChooseMissionFrom) offers the kinds below it */
#define AI_MISSION_KIND_SHARED 5
/* the network's next mission after a mission of another mode is of the next kind, offered below this one
   (ai_MissionNextDialog) */
#define AI_MISSION_NEXT_BELOW 4
/* the choice at a mission's end (pcmd.h pcmd_MissionEnd): the next mission, none, or none and the game's end */
#define AI_MISSION_END_NEXT 1
#define AI_MISSION_END_NONE 2
#define AI_MISSION_END_QUIT 3
/* pcmd_MissionEnd's type of a next mission drawn from its kind */
#define AI_MISSION_TYPE_DRAWN 0
/* ai_ChooseMissionFrom's choice of no mission and its cancel, which quits the game */
#define AI_MISSION_CHOICE_NONE 0
#define AI_MISSION_CHOICE_QUIT 0xff

int ai_ClearMissions(void);                              /* 0x4b39f0 */
MISSION *ai_FindOwnerMission(struct AICHAR *c);           /* 0x4b3a50 */
void ai_RestartMission(struct AICHAR *c);                /* 0x4b3a90 */
G13TYPE *ai_GetMissionType(int type);                    /* 0x4b3ae0 */
int ai_HasMission(int owner);                            /* 0x4b3b10 */
int ai_CountMissionTypes(int kind);                      /* 0x4b3b40 */
G13TYPE *ai_FindMissionType(int kind, G13TYPE *after);   /* 0x4b3b70 */
MISSION *ai_NewMission(int owner, int type, int x);       /* 0x4b3ca0 */

/* declared in other units' headers before (moved to the owner) */
extern int ai_GameOver;                             /* 0x6f259c */
extern int ai_MissionPartner;                       /* 0x6248a0 */
int ai_CountMissionEvent(struct AICHAR *c, int ev); /* 0x4b44e0 */
int ai_IsMissionFulfilled(
    MISSION *
        m); /* 0x4b4f00, 1 if mission m is fulfilled (the condition of its type) */
extern int sv_FrameMask; /* 0x760638 */

int ai_ChooseMission(void); /* 0x4b4040, the mission choice */
void ai_MissionCompleteSequence(
    int id); /* 0x4b62a0, the completion sequence of mission id */
#endif
