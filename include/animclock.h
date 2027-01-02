/* A shared body's animation clock stepped by the simulation (src/zig/world/anim_clock.zig, the port's; its export
   src/zig/sim/anim_c.zig): ch.c steps the clocks of a body in the town or in a fight in the engine's step of its model
   (d3_anim.c d3anim_Step), the root motion onto the body's place, which the engine's object follows; and the clock of
   its turn's path in the engine's step of the path (d3anim_StepPath). */
#ifndef ANIMCLOCK_H
#define ANIMCLOCK_H

#include "world.h" /* CHANIMCLOCK, CHARACTER */

/* A clock's animation has its shape (its range, frames' ticks, root places and angles, whether it is relative) from
   the motion table, by ch's anim set and the name of the animation its slot plays (src/zig/world/motion.zig), never
   from the engine's cache; a name of 0 is the blend ch's record keeps, which its morph plays. The root motion moves
   ch's place, and the engine object of ctx, the body, follows (ch_BodyMoved, ch_BodyTurned). */
/* c's frames at the start of its animation name, by the flags it took from its slot; blendLength the ticks of a
   blend, 0 for another animation */
void anim_StartClock(CHARACTER *ch, CHANIMCLOCK *c, const char *name, int blendLength);
/* steps ch's clock c by dt ticks at the engine's time now; *endFrame the frame an ended animation's root goes to,
   kept from slot to slot of a model. Returns 0 playing, 1 ended (the root to *endFrame by anim_EndClock, the slot
   freed), 2 ended and kept in its slot; 1 where the table has no shape of its animation */
int anim_StepClock(CHARACTER *ch, CHANIMCLOCK *c, const char *name, unsigned int now, unsigned int dt, int *endFrame,
                   void *ctx);
/* the ended clock c's root motion to endFrame, where its animation is not relative */
void anim_EndClock(CHARACTER *ch, const CHANIMCLOCK *c, const char *name, int endFrame, void *ctx);
/* the root motion of ch's animation name, ended at frame, from frame 0 to it, where it is not relative and rootFlags
   (the slot's second flags word) move or turn it */
void anim_EndRoot(CHARACTER *ch, const char *name, unsigned int rootFlags, int frame, void *ctx);
/* the first frame of the range of ch's animation name, 0 none */
int anim_FirstFrame(const CHARACTER *ch, const char *name);
/* the ticks of the blend from ch's animation from at fromFrame into next's first frame, 0 where one has no shape */
int anim_BlendLength(const CHARACTER *ch, const char *from, int fromFrame, const char *next);
/* an animation as the engine's cache holds it, its frames' fields stride bytes apart */
typedef struct ANIMCACHED {
  const int *times, *counts;
  const WVECTOR *moves, *turns;
  int stride, first, last, nframes, relative;
} ANIMCACHED;
/* the first difference of the shape of ch's animation name from the cache's d; 0 none */
const char *anim_ShapeApart(const CHARACTER *ch, const char *name, const ANIMCACHED *d);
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
