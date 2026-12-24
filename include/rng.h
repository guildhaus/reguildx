/* The C runtime's rand / srand, the port's own (src/rng.c): the same generator as the Microsoft C runtime's, so the
   numbers do not change, but its state can be read (the checksum log, netsum.c). */
#ifndef RNG_H
#define RNG_H

/* the calling thread's generator state: the value srand set, advanced by every rand */
unsigned int rng_State(void);

/* The port's presentation generator: the same kind of generator with a state of its own, for the draws whose count
   follows the frames, the wall time or the audio rather than the game: the 3D scene's (the particle systems, rain,
   snow, sun rays, the sky's clouds, flickering lights and lamps, the ground's texture jitter),
   the sound's (the sample variants, the ambience, the music's track picks, the click comments) and the thunder's.
   Those took rand(), which the copy's own AI draws from too, so the frames moved the AI's numbers: a replay, which
   runs other frames than its recording (NODRAW, netrec.h), took other numbers and its AI decided otherwise. On their
   own generator they leave rand() to the game. Never seeded (state 1, then wherever the frames took it), not in the
   checksum log. */
int rng_PresRand(void);
/* util_Random / util_RandomF (tr.c) on the presentation generator: below n (0 for n == 0), and 0 .. 1 */
unsigned short rng_PresRandom(unsigned short n);
float rng_PresRandomF(void);
/* the presentation generator's state, for rng_ScopeBegin: a presentation step whose draws are made in callees shared
   with the game (the scripts each machine runs for its own display, evt.c) */
unsigned int *rng_PresState(void);

/* Between rng_ScopeBegin(state) and rng_ScopeEnd(what it returned) the calling thread's rand() draws from *state, a
   generator of the same kind: for a step with a generator of its own whose draws are made in callees shared with
   the game (the animals, anm.c: rd_PointsNear, the characters' walking in ch.c) */
unsigned int *rng_ScopeBegin(unsigned int *state);
void rng_ScopeEnd(unsigned int *prev);

/* The AI's streams (simrng.h, docs/zig-server.md phase 3): between rng_StreamBegin(part) and rng_StreamEnd(what it
   returned) rand(), util_Random and util_RandomF draw from the AI part's stream, and srand still seeds the thread's
   own generator. rng_StreamBegin(RNG_NO_STREAM) suspends a stream: rand() the thread's own, as a message's handler
   draws on arrival. A scope begun inside (rng_ScopeBegin: the animals, the scripts) takes rand() over until it
   ends, as it does outside a stream. */
#define RNG_NO_STREAM (-1)
typedef struct RNGSTREAM {
  unsigned int *scope;
  int stream;
} RNGSTREAM;
RNGSTREAM rng_StreamBegin(int stream);
void rng_StreamEnd(RNGSTREAM prev);
/* the stream rand() draws from now, RNG_NO_STREAM when it is a generator of rand()'s kind */
int rng_Stream(void);

#endif
