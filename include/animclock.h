/* A shared body's animation clock stepped by the simulation (src/zig/world/anim_clock.zig, the port's; its export
   src/zig/sim/anim_c.zig): ch.c steps the clocks of a body in the town or in a fight in the engine's step of its model
   (d3_anim.c d3anim_Step), and moves the root by the engine's functions where the clock asks for it; and the clock of
   its turn's path in the engine's step of the path (d3anim_StepPath). */
#ifndef ANIMCLOCK_H
#define ANIMCLOCK_H

#include "world.h" /* CHANIMCLOCK */

/* steps c by dt ticks at the engine's time now, its animation's frames' ticks at counts (stride bytes apart), its
   range first to last of nframes; *endFrame the frame an ended animation's root goes to, kept from slot to slot of a
   model. Returns 0 playing, 1 ended (the root to *endFrame, the slot freed), 2 ended and kept in its slot */
int anim_StepClock(CHANIMCLOCK *c, const int *counts, int stride, int first, int last, int nframes, int relative,
                   unsigned int now, unsigned int dt, int *endFrame, void *ctx);

/* steps a turn's path clock t by dt ticks, its keys' ticks at times (stride bytes apart), nkeys of them. Returns 0
   playing, 1 ended (the path to free), 2 ended and kept */
int anim_StepTurn(CHTURNCLOCK *t, const int *times, int stride, int nkeys, float dt, void *ctx);
/* ch.c's tangents of the path ctx names: the end's flattened, the first key's smoothed */
void ch_TurnEndTangents(void *ctx);
void ch_TurnTangents(void *ctx);

/* ch.c's root motion for the step, on the engine's object and slot ctx names, with c's clock */
void ch_ClockRootMotion(void *ctx, CHANIMCLOCK *c, int from, int to);
void ch_ClockRootPosAt(void *ctx, const CHANIMCLOCK *c, int frame, int sub, WVECTOR *out);
void ch_ClockMotionTo(void *ctx, CHANIMCLOCK *c, int sub, int frame);

#endif
