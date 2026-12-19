/* The C runtime's rand / srand, the port's own (src/rng.c): the same generator as the Microsoft C runtime's, so the
   numbers do not change, but its state can be read (the checksum log, netsum.c). */
#ifndef RNG_H
#define RNG_H

/* the calling thread's generator state: the value srand set, advanced by every rand */
unsigned int rng_State(void);

/* the port's presentation generator: the same kind of generator with a state of its own, for the draws of the 3D
   scene's rendering (the particle systems' steps, the flickering lights). Those ran in every drawn frame and took
   rand(), which the copy's own AI draws from too, so the drawing changed the AI's numbers; on their own generator
   they leave rand() to the simulation, and a copy may leave out the drawing (a fast replay, NODRAW, netrec.h)
   without changing its course. Never seeded (state 1, then wherever the frames took it), not in the checksum log. */
int rng_PresRand(void);

#endif
