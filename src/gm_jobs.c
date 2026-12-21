/* gm_jobs.c -- the port's: the job groups of the building classes and of the title numbers, the original's switches
   in gm_BuildingJob (0x5048e0) and gm_TitleGroup (0x504ad0) as tables. One unit of the game and of server.dll, whose
   f3gmt.c each look up these, and the sim (src/zig/sim/world.zig) reads them in both. */
#include "ai_types.h"
#include "ai.h"

const unsigned char gm_BuildingJobs[GM_BUILDING_CLASSES] = {
    [gt_DIEBESGILDE] = 0xb, [gt_GELDLEIHE] = 9,   [gt_KIRCHE] = 7,     [gt_KRAEUTERLADEN] = 6,
    [gt_LAGERHAUS] = 8,     [gt_PARFUMERIE] = 5,  [gt_RAEUBERLAGER] = 0xc, [gt_SCHMIEDE] = 1,
    [gt_STADTWACHE] = 10,   [gt_STEINMETZ] = 2,   [gt_TISCHLER] = 3,   [gt_WIRTSHAUS] = 4,
    [gt_FRIEDHOF] = 0xd,    [gt_ZIGEUNERLAGER] = 0xe, [gt_SCHNEIDEREI] = 0xf,
};

/* six numbers a group, but three in the group 0x10 and none for the number 0x52 */
const unsigned char gm_TitleGroups[GM_TITLES] = {
    0,
    0xb,  0xb,  0xb,  0xb,  0xb,  0xb,  /* 1 .. 6 */
    9,    9,    9,    9,    9,    9,    /* 7 .. 12 */
    7,    7,    7,    7,    7,    7,    /* 13 .. 18 */
    6,    6,    6,    6,    6,    6,    /* 19 .. 24 */
    8,    8,    8,    8,    8,    8,    /* 25 .. 30 */
    0x10, 0x10, 0x10,                   /* 31 .. 33 */
    5,    5,    5,    5,    5,    5,    /* 34 .. 39 */
    0xc,  0xc,  0xc,  0xc,  0xc,  0xc,  /* 40 .. 45 */
    1,    1,    1,    1,    1,    1,    /* 46 .. 51 */
    10,   10,   10,   10,   10,   10,   /* 52 .. 57 */
    2,    2,    2,    2,    2,    2,    /* 58 .. 63 */
    3,    3,    3,    3,    3,    3,    /* 64 .. 69 */
    4,    4,    4,    4,    4,    4,    /* 70 .. 75 */
    0xd,  0xd,  0xd,  0xd,  0xd,  0xd,  /* 76 .. 81 */
    0,                                  /* 82 */
    0xe,  0xe,  0xe,  0xe,  0xe,  0xe,  /* 83 .. 88 */
    0xf,  0xf,  0xf,  0xf,  0xf,  0xf,  /* 89 .. 94 */
};
