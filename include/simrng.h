/* The simulation's random generator (src/zig/simrng.zig, the port's): seeded alike on every machine of a network
   game, for the draws every machine makes and whose results change the simulation state. simrng.zig's doc comment
   has the rule which draws take it; everything else stays on rand() / util_Random (src/rng.c). */
#ifndef SIMRNG_H
#define SIMRNG_H

/* seeds the generator (the mission mode message's seed, CMSYS_MISSION_MODE) */
void simrng_Seed(unsigned int seed);
/* a number below n, 0 for n == 0 (as util_Random) */
int simrng_Random(unsigned short n);
/* a float in [0, 1) (as util_RandomF, which may give 1.0 too) */
float simrng_RandomF(void);
/* the state folded to 32 bits, and the draws since the seed (the checksum log, netsum.c) */
unsigned int simrng_State(void);
unsigned int simrng_Draws(void);
/* the whole state and the draws, for a save game (ls.c): taken and set again, the generator goes on as it was */
void simrng_Get(unsigned long long *state, unsigned long long *inc, unsigned int *draws);
void simrng_Set(unsigned long long state, unsigned long long inc, unsigned int draws);

#endif
