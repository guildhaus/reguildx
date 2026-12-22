/* The C runtime's rand / srand, the port's own (src/rng.c): the same generator as the Microsoft C runtime's, so the
   numbers do not change, but its state can be read (the checksum log, netsum.c). */
#ifndef RNG_H
#define RNG_H

/* the calling thread's generator state: the value srand set, advanced by every rand */
unsigned int rng_State(void);

/* The port's presentation generator: the same kind of generator with a state of its own, for the draws whose count
   follows the frames, the wall time or the audio rather than the game: the 3D scene's (the particle systems, rain,
   snow, sun rays, the sky's clouds, flickering lights and lamps, the ground's texture jitter, the ambient animals),
   the sound's (the sample variants, the ambience, the music's track picks, the click comments) and the thunder's.
   Those took rand(), which the copy's own AI draws from too, so the frames moved the AI's numbers: a replay, which
   runs other frames than its recording (NODRAW, netrec.h), took other numbers and its AI decided otherwise. On their
   own generator they leave rand() to the game. Never seeded (state 1, then wherever the frames took it), not in the
   checksum log. */
int rng_PresRand(void);
/* util_Random / util_RandomF (tr.c) on the presentation generator: below n (0 for n == 0), and 0 .. 1 */
unsigned short rng_PresRandom(unsigned short n);
float rng_PresRandomF(void);

/* Between rng_PresBegin and rng_PresEnd (nestable) the calling thread's rand() draws from the presentation
   generator: for a presentation step whose draws are made in callees shared with the game (the ambient animals:
   rd_PointsNear, the characters' walking in ch.c). */
void rng_PresBegin(void);
void rng_PresEnd(void);

#endif
