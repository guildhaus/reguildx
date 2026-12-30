/* The simulation's random generator (src/zig/world/simrng.zig, the port's; its state the World's simrng_Generators):
   seeded alike on every machine of a network game, for the draws every machine makes and whose results change the
   simulation state. simrng.zig's doc comment has the rule which draws take it; everything else stays on rand() /
   util_Random (src/rng.c). */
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

/* The AI's streams (simrng.zig Generators, docs/lockstep.md, the generators): one per part of the AI that runs on every
   machine, drawn inside its shared region (aishared.h) by rand(), util_Random and util_RandomF (src/rng.c, tr.c).
   simrng_Seed leaves them unseeded; simrng_AiBegin seeds one from the generator's state, read and not drawn. */
#define AI_PART_ROUND 0   /* the round's AI (main.c main_EndRound, main_RundenBeginn) */
#define AI_PART_CHARS 1   /* the character pass (ai.c ai_UpdateCharacters) */
#define AI_PART_MASTERS 2 /* the masters' evaluation (ai.c ai_RunSharedMasters) */
#define AI_PART_EVENTS 3  /* the shared events' handlers (he.c he_RunEvents, he_CreateEvent; he.h he_KindShared) */
#define AI_PARTS 4
void simrng_AiBegin(int part);
int simrng_AiRand(int part);
int simrng_AiRandom(int part, unsigned short n);
float simrng_AiRandomF(int part);
/* the stream folded to 32 bits (0 unseeded) and its draws (the checksum log) */
unsigned int simrng_AiState(int part);
unsigned int simrng_AiDraws(int part);
/* for a save game (ls.c); simrng_AiReset unseeds every stream (a save without them) */
void simrng_AiGet(int part, unsigned long long *state, unsigned long long *inc, unsigned int *draws,
                  unsigned int *seeded);
void simrng_AiSet(int part, unsigned long long state, unsigned long long inc, unsigned int draws, unsigned int seeded);
void simrng_AiReset(void);

/* The alchemist candidates' walk's generator (ahm_CandidateWalk.generator, ahm.c): simrng_WalkBegin seeds it from the
   generator's state, read and not drawn (a new game); simrng_WalkSeed from a save's seed word; simrng_WalkRandom
   draws below n, 0 for n == 0 */
void simrng_WalkBegin(void);
void simrng_WalkSeed(unsigned int seed);
int simrng_WalkRandom(unsigned short n);

#endif
