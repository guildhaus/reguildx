/* What src/zig/sim/world.zig and boundary.zig see of C: the game state's records (include/ai.h, include/amt.h), the
   player slots (include/f3gm.h), the messages (include/cm.h), the news (include/he.h), the network trace
   (include/netsum.h) and the test player's switch of its setups (include/testplay.h), translated by
   the build (b.addTranslateC) for the game's target with the C half's include path and macros. */
#include "ai.h"
#include "amt.h"
#include "cm.h"
#include "f3gm.h"
#include "he.h"
#include "netsum.h"
#include "testplay.h"
