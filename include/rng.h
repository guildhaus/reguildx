/* The C runtime's rand / srand, the port's own (src/rng.c): the same generator as the Microsoft C runtime's, so the
   numbers do not change, but its state can be read (the checksum log, netsum.c). */
#ifndef RNG_H
#define RNG_H

/* the calling thread's generator state: the value srand set, advanced by every rand */
unsigned int rng_State(void);

#endif
