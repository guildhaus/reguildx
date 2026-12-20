/* The player's commands as inputs, the port's (src/zig/sim/: command.zig the commands and their message,
   apply.zig their effect, sim_c.zig these exports): a step towards deterministic lockstep.
   A converted command travels as one message that says what the player wants, the system message CMSYS_PLAYER_CMD
   (the server relays it unchanged, srv/cm.c cm_ExSysMessage), and every machine works out its effect in the
   handler (cm_ExSysMessage -> pcmd_Arrived), in the server's one order of messages, from the message and its own
   state. A command applies only to what its issuer holds (apply.zig: the owner, for the name the master).

   The issuing machine applies nothing before its own message comes back (the relay echoes a sender's messages;
   offline cm_FlushSendQueue puts them straight into the receive list, so a single player game takes the same path).
   An issuing function returns the send slot (cm_QueueSend): the interface can wait for it (cm_GetSlotState) and
   shows the new state once the slot is no longer pending.

   The converted commands:
     PCMD_LABOUR   a building's wage (AIBLD.wageRate, 50 .. 150) and its workers' treatment (AIBLD.workRate,
                   0 .. 4), the personnel book (lcdom.c ai_PersonnelBook); was the field deltas 0x3d / 0x41
                   (CMMSG_FIELD_DELTAS)
     PCMD_RENAME_BUILDING  a building's name (AIBLD.name), by its master (AIBLD.masterId), at most 16 bytes of
                   Windows-1252 without control characters, the building window (lcdom.c ai_BuildingWindow); was the
                   field values at 5 (CMMSG_FIELD_VALUES) */
#ifndef PCMD_H
#define PCMD_H

struct AIBLD;
struct G17SYSMSG;

#define PCMD_KEEP (-1) /* a requested setting that stays as it is */

/* the personnel book's command: the wage and the workers' treatment of bld (PCMD_KEEP: unchanged); the send slot,
   -1: none */
int pcmd_SetLabour(struct AIBLD *bld, int wageRate, int workRate);

/* the building window's command: bld's new name (0-terminated; at most 16 bytes, no control characters); the send
   slot, -1: none (also for a name that is not one) */
int pcmd_RenameBuilding(struct AIBLD *bld, const char *name);

/* the handler of CMSYS_PLAYER_CMD (cm_ExSysMessage), with the message's G17MSG.sys: runs the command on this
   machine; the slot state for the sender (CM_SLOT_DONE, CM_SLOT_REFUSED when the command does not apply) */
int pcmd_Arrived(const struct G17SYSMSG *m);

#endif
