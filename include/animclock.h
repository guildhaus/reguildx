/* A shared body's animation clock stepped by the simulation (src/zig/world/anim_clock.zig, the port's; its export
   src/zig/sim/anim_c.zig): ch.c steps the clocks of a body in the town or in a fight in the engine's step of its model
   (d3_anim.c d3anim_Step), the root motion onto the body's place, which the engine's object follows; and the clock of
   its turn's path in the engine's step of the path (d3anim_StepPath). */
#ifndef ANIMCLOCK_H
#define ANIMCLOCK_H

#include "world.h" /* CHANIMCLOCK, CHARACTER */

/* steps ch's clock c by dt ticks at the engine's time now, its animation's frames' ticks, root places and angles at
   counts, moves and turns (stride bytes apart), its range first to last of nframes; *endFrame the frame an ended
   animation's root goes to, kept from slot to slot of a model. The root motion moves ch's place, and the engine
   object of ctx, the body, follows (ch_BodyMoved, ch_BodyTurned). Returns 0 playing, 1 ended (the root to *endFrame,
   the slot freed), 2 ended and kept in its slot */
int anim_StepClock(CHARACTER *ch, CHANIMCLOCK *c, const int *counts, const WVECTOR *moves, const WVECTOR *turns,
                   int stride, int first, int last, int nframes, int relative, unsigned int now, unsigned int dt,
                   int *endFrame, void *ctx);
/* the root motion from key frame from to to of the frames at moves and turns (stride bytes apart) onto ch's place,
   by the move and turn bits of flags; the engine object of ctx follows */
void anim_RootMotion(CHARACTER *ch, const WVECTOR *moves, const WVECTOR *turns, int stride, unsigned int flags,
                     int from, int to, void *ctx);
/* ch.c: the engine object of the body ctx takes the body's place, its angles */
void ch_BodyMoved(void *ctx);
void ch_BodyTurned(void *ctx);

/* steps a turn's path clock t by dt ticks, its keys' ticks at times (stride bytes apart), nkeys of them. Returns 0
   playing, 1 ended (the path to free), 2 ended and kept */
int anim_StepTurn(CHTURNCLOCK *t, const int *times, int stride, int nkeys, float dt, void *ctx);
/* ch.c's tangents of the path ctx names: the end's flattened, the first key's smoothed */
void ch_TurnEndTangents(void *ctx);
void ch_TurnTangents(void *ctx);

#endif
