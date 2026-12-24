/* rand / srand of the game exe: the Microsoft C runtime's generator,
   unchanged (a linear congruential generator per thread, state 1 until srand, 15-bit results), so every number the
   game draws stays the same, but its state is readable (rng_State: the checksum log, netsum.c). Inside an AI
   stream (rng_StreamBegin, the port's) rand() draws from that stream instead.

   They replace the C runtime's for every caller in the exe: mingw's stdlib.h declares both without dllimport, so
   the calls bind to these definitions and the runtime's import is never pulled in. server.dll keeps the runtime's
   (a module of its own; its server thread had its own generator state before as well). */
#include <stdlib.h>
#include "rng.h"
#include "simrng.h"

/* per thread like the runtime's: the game thread's numbers do not move when another thread draws */
static _Thread_local unsigned int rng_Holdrand = 1;
static _Thread_local unsigned int *rng_Scope; /* rng_ScopeBegin's state, 0 for the thread's own */
static _Thread_local int rng_StreamPart = RNG_NO_STREAM; /* rng_StreamBegin's AI part */

void __cdecl srand(unsigned int seed) { rng_Holdrand = seed; }

int __cdecl rand(void) {
  unsigned int *s = rng_Scope != 0 ? rng_Scope : &rng_Holdrand;

  if (rng_Scope == 0 && rng_StreamPart != RNG_NO_STREAM)
    return simrng_AiRand(rng_StreamPart);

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

RNGSTREAM rng_StreamBegin(int stream) {
  RNGSTREAM prev;

  prev.scope = rng_Scope;
  prev.stream = rng_StreamPart;
  rng_Scope = 0;
  rng_StreamPart = stream;
  return prev;
}

void rng_StreamEnd(RNGSTREAM prev) {
  rng_Scope = prev.scope;
  rng_StreamPart = prev.stream;
}

int rng_Stream(void) { return rng_Scope == 0 ? rng_StreamPart : RNG_NO_STREAM; }
