/* cm.c -- The parts of src/cm.c that server.dll uses: the size of a message by its type and the game speeds. */
#include "cm.h"

/* server:0x1000b9d0, the size in bytes of the game message m by its type: fixed per type, the lists 0x16 / 0x17 a 0x15-byte
   head and data[4] records of w * h + 4 bytes, 0x18 a head and data[4] records of 5, 0x20 by its kind byte data[0];
   0x91 (the whole G17MSG body) for any other type. One return per type, as the original: its jump table has an
   entry per type (0x67 direct entries), which VC6 builds only when the cases are distinct statements */

int cm_MessageSize(G17MSG *m) {
  unsigned char *p;
  int n, k;
  int i;

  switch (m->type) {
  case CMMSG_HELLO:
    return 0x1c;
  case CMMSG_MOVE_OBJECT:
    return 0x1c;
  case CMMSG_FLOAT_DELTA:
    return 0x1c;
  case CMMSG_DROP_EVIDENCE:
    return 0x1c;
  case CMMSG_REMOVE_OWNED:
    return 0x1c;
  case CMMSG_PLACE_ON_STAGE:
    return 0x1c;
  case CMMSG_CHR_USE_GATES:
    return 0x1c;
  case CMMSG_OWNERSHIP:
    return 0x1c;
  case CMMSG_CHANGE_PLAYER_HE:
    return 0x1c;
  case CMMSG_DAMAGE:
    return 0x1c;
  case CMMSG_TABLE_REQUEST:
    return 0x1c;
  case CMMSG_HELD_ROUNDS:
    return 0x1c;
  case CMMSG_ADD_SKILL:
    return 0x1c;
  case CMMSG_NETFLAGS:
    return 0x11;
  case CMMSG_LOAD_SIZE:
    return 0x14;
  case CMMSG_LONG_MESSAGE:
    return 0x14;
  case CMMSG_ALLOC_CUTSCENE:
    return 0x14;
  case CMMSG_CHR_STOP:
    return 0x14;
  case CMMSG_BUILDING_DESTROYED:
    return 0x14;
  case CMMSG_UPDATE_SMOKE:
    return 0x14;
  case CMMSG_SKILLS_CHANGED:
    return 0x14;
  case CMMSG_FREE_OBJECT:
    return 0x14;
  case CMMSG_CHAR_HALT:
    return 0x14;
  case CMMSG_CHR_DELETE:
    return 0x14;
  case CMMSG_CANCEL_PARTY:
    return 0x14;
  case CMMSG_CLEAR_ROUTE:
    return 0x14;
  case CMMSG_CREATE_BUILDING:
    return 0x50;
  case CMMSG_CREATE_CHARACTER:
    return 0x2a;
  case CMMSG_CREATE_NAMED_CHARACTER:
    return 0x49;
  case CMMSG_MOVE_GOODS:
    return 0x21;
  case CMMSG_SET_PLANT:
    return 0x21;
  case CMMSG_SELL_OBJEKT:
    return 0x27;
  case CMMSG_HIRE:
    return 0x27;
  case CMMSG_MAKE_GOODS:
    return 0x1e;
  case CMMSG_TIME:
    return 0x1e;
  case CMMSG_REMOVE_GOODS:
    return 0x16;
  case CMMSG_CREATE_OBJECT:
    return 0x39;
  case CMMSG_FIELD_DELTAS:
  case CMMSG_FIELD_VALUES:
    /* @original 0x16 (deltas) and 0x17 (values) set up their head each on its own; the two arms compile
       alike and VC6 merged them, leaving a dead cmp dl,0x16 */
    if (m->type == CMMSG_FIELD_DELTAS) {
      n = 0x15;
      p = m->fields.buf;
    } else {
      n = 0x15;
      p = m->fields.buf;
    }
    for (i = m->fields.n; i > 0; i--) {
      k = p[1] * p[0] + 4;
      n += k;
      p += k;
    }
    return n;
  case CMMSG_MOOD_DELTAS:
    return m->data[4] * 5 + 0x15;
  case CMMSG_SET_FIELD:
    return 0x24;
  case CMMSG_DARK_CORNER:
    return 0x24;
  case CMMSG_SET_HE:
    return 0x5f;
  case CMMSG_SYS:
    return m->data[0] != CMSYS_SYNC ? 0x8d : 0x11;
  case CMMSG_ADD_STRAFTAT:
    return 0x3d;
  case CMMSG_TAKE_OVER_CHARACTER:
    return 0x18;
  case CMMSG_KILL_CHARACTER:
    return 0x18;
  case CMMSG_RETIRE_CRIME:
    return 0x18;
  case CMMSG_PROOF_EXECUTED:
    return 0x18;
  case CMMSG_CUT_INFO:
    return 0x18;
  case CMMSG_NEW_PARTY:
    return 0x18;
  case CMMSG_ADD_PARTY_MEMBER:
    return 0x18;
  case CMMSG_LEAVE_PARTY:
    return 0x18;
  case CMMSG_CART_STATE:
    return 0x18;
  case CMMSG_SET_HOME:
    return 0x18;
  case CMMSG_GEB_UPGRADE:
    return 0x18;
  case CMMSG_MONEY_DELTA:
    return 0x18;
  case CMMSG_EFFECT:
    return 0x18;
  case CMMSG_SET_ROUTE:
    return 0x18;
  case CMMSG_CREATE_SERMON:
    return 0x1f;
  case CMMSG_OFFICE_MESSAGE:
    return 0x1f;
  case CMMSG_CHR_WALK_TO:
    return 0x20;
  case CMMSG_HAND_OVER_CRIMES:
    return 0x20;
  case CMMSG_CHR_WALK_TO_DUMMY:
    return 0x3c;
  case CMMSG_CHR_MOVE_TO_UNIVERSE:
    return 0x3c;
  case CMMSG_CHR_SET_POS:
    return 0x34; /* the server's message 0x32 is 4 bytes longer */
  case CMMSG_CHR_GOTO_BUILDING:
    return 0x5d;
  case CMMSG_CHR_ANIM:
    return 0x45;
  case CMMSG_CHAR_MODEL:
    return 0x34;
  case CMMSG_WALK_PATH:
    return 0x34;
  case CMMSG_SPY_REPORT:
    return 0x34;
  case CMMSG_CREATE_ALCHEMIST:
    return 0x34;
  case CMMSG_GOODS_DELTA:
    return 0x2f;
  case CMMSG_GRAVE_ORDER:
    return 0x2f;
  case CMMSG_LOAD_STATISTICS:
    return 0x4a;
  case CMMSG_APPLICATION:
    return 0x17;
  case CMMSG_DECISION_VALUE:
    return 0x19;
  case CMMSG_SET_JOB:
    return 0x15;
  case CMMSG_SPAWN_CHARACTER:
    return 0x36;
  case CMMSG_CHAT:
    return 0x90;
  case CMMSG_SHOTS:
    return 0x90;
  case CMMSG_CREATE_GEB:
    return 0x35;
  case CMMSG_OBJ_CELL:
    return 0x40;
  case CMMSG_CUT_ENTRY:
    return 0x44;
  case CMMSG_CUT_ENTRY_UPDATE:
    return 0x44;
  case CMMSG_FIGHT_COMMAND:
    return 0x61;
  case CMMSG_MESSAGE_RECORD:
    return 0x38;
  case CMMSG_OFFICE_SWAP:
    return 0x1a;
  case CMMSG_GRAVE_MOVE:
    return 0x29;
  case CMMSG_RAISE_DEAD:
    return 0x29;
  case CMMSG_RELATIONS:
    return 0x28;
  case CMMSG_ALCHEMIST_ORDER:
    return 0x28;
  case CMMSG_LOBBY:
    return 0x80;
  }
  return 0x91;
}

const int cm_SpeedTicks[] = {1155, 937, 770, 577, 385}; /* server:0x10024738, the five speeds */
int cm_SpeedTick = 770;                                    /* server:0x1002a528 */
