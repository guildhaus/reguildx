/* What src/zig/sim/world.zig and boundary.zig see of C: the game state's records (include/ai.h, include/amt.h), the
   town slots (include/f3gm.h), the messages (include/cm.h), the news (include/he.h), the store window's orders
   (include/lc.h), the mission types and the game's end (include/mission.h), the network trace (include/netsum.h) and
   the test player's switch of its setups (include/testplay.h), translated by the build (b.addTranslateC) for the
   game's target with the C half's include path. */
#include "ai.h"
#include "amt.h"
#include "cm.h"
#include "f3gm.h"
#include "he.h"
#include "lc.h"
#include "mission.h"
#include "netsum.h"
#include "testplay.h"
/* of include/sv.h, which pulls in windows.h: the move of the job command (cmd/job_move.zig) */
struct HEEVENT;
void sv_SetJobHere(int c, struct HEEVENT *g);
