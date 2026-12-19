/* The player's commands as inputs, the port's (src/pcmd.c, src/zig/pcmd.zig): a step towards deterministic lockstep.
   A converted command travels as one message that says what the player wants, the system message CMSYS_PLAYER_CMD
   (the server relays it unchanged, srv/cm.c cm_ExSysMessage), and every machine works out its effect in the
   handler (cm_ExSysMessage -> pcmd_Arrived), in the server's one order of messages, from the message and its own
   state. Before, the issuing machine worked out the effect and sent results (field deltas against its own copy of
   the state, money moves, relation deltas).

   The issuing machine applies nothing before its own message comes back (the relay echoes a sender's messages;
   offline cm_FlushSendQueue puts them straight into the receive list, so a single player game takes the same path).
   An issuing function returns the send slot (cm_QueueSend): the interface can wait for it (cm_GetSlotState) and
   shows the new state once the slot is no longer pending.

   The message: G17SYSMSG.arg[PCMD_ARG_KIND] the command (PCMD_*), arg[PCMD_ARG_ISSUER] the netId of the issuing
   player's character, then the command's arguments. Every value is checked by every machine.

   The converted commands:
     PCMD_LABOUR   a building's wage (AIBLD.wageRate, 50 .. 150) and working hours (AIBLD.workRate, 0 .. 4), the
                   personnel book (lcdom.c ai_PersonnelBook); was the field deltas 0x3d / 0x41 (CMMSG_FIELD_DELTAS) */
#ifndef PCMD_H
#define PCMD_H

struct AIBLD;
struct G17MSG;

#define PCMD_KEEP (-1) /* a requested setting that stays as it is */

enum { PCMD_LABOUR = 1 };

#define PCMD_ARG_KIND 0
#define PCMD_ARG_ISSUER 1
#define PCMD_ARG_FIRST 2 /* the command's first argument */

/* the personnel book's command: the wage and working hours of bld (PCMD_KEEP: unchanged); the send slot, -1: none */
int pcmd_SetLabour(struct AIBLD *bld, int wageRate, int workRate);

/* the handler of CMSYS_PLAYER_CMD (cm_ExSysMessage): runs the command on this machine; the slot state for the
   sender (CM_SLOT_DONE, CM_SLOT_REFUSED when the command does not apply) */
int pcmd_Arrived(const struct G17MSG *m);

/* src/zig/pcmd_c.zig: the commands' logic */
typedef struct PCMDLABOUR {
  int wageRate;
  int workRate;
} PCMDLABOUR;
/* *out = cur with the requested wage / working hours (PCMD_KEEP or below 0: unchanged; clamped to their ranges);
   returns the settings changed, 1 the wage, 2 the working hours */
int pcmd_ApplyLabour(const PCMDLABOUR *cur, int wageRate, int workRate, PCMDLABOUR *out);

#endif
