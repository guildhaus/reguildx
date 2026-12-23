/* rand / srand of the game exe: the Microsoft C runtime's generator,
   unchanged (a linear congruential generator per thread, state 1 until srand, 15-bit results), so every number the
   game draws stays the same, but its state is readable (rng_State: the checksum log, netsum.c).

   They replace the C runtime's for every caller in the exe: mingw's stdlib.h declares both without dllimport, so
   the calls bind to these definitions and the runtime's import is never pulled in. server.dll keeps the runtime's
   (a module of its own; its server thread had its own generator state before as well). */
#include <stdlib.h>
#include "rng.h"

/* per thread like the runtime's: the game thread's numbers do not move when another thread draws */
static _Thread_local unsigned int rng_Holdrand = 1;
static _Thread_local unsigned int *rng_Scope; /* rng_ScopeBegin's state, 0 for the thread's own */

void __cdecl srand(unsigned int seed) { rng_Holdrand = seed; }

int __cdecl rand(void) {
  unsigned int *s = rng_Scope != 0 ? rng_Scope : &rng_Holdrand;

  *s = *s * 214013u + 2531011u;
  return (int)((*s >> 16) & 0x7fff);
}

unsigned int rng_State(void) { return rng_Holdrand; }

static unsigned int rng_PresHoldrand = 1; /* the port's presentation generator (rng.h) */

int rng_PresRand(void) {
  rng_PresHoldrand = rng_PresHoldrand * 214013u + 2531011u;
  return (int)((rng_PresHoldrand >> 16) & 0x7fff);
}

unsigned short rng_PresRandom(unsigned short n) { return n ? (unsigned short)(rng_PresRand() % n) : 0; }

float rng_PresRandomF(void) { return (float)rng_PresRand() / RAND_MAX; }

unsigned int *rng_PresState(void) { return &rng_PresHoldrand; }

unsigned int *rng_ScopeBegin(unsigned int *state) {
  unsigned int *prev = rng_Scope;

  rng_Scope = state;
  return prev;
}

void rng_ScopeEnd(unsigned int *prev) { rng_Scope = prev; }
