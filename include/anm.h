struct CHARACTER;
struct D3SM;
struct D3OBJECT;
struct D3VECTOR;
/* Declarations of anm.c (0x4bb810..): animals (module tag "anm:animals", "DOG", "CAT", ..). Names are ours. */
#ifndef ANM_H
#define ANM_H
#include "d3_types.h" /* D3VECTOR */

#define ANM_MAX 32 /* the records of anm_Animals */

typedef struct ANMREC { /* an animal: the original's 0x124-byte record, but its body (anm.c anm_Bodies) and its
                           unused bytes */
  int kind;             /* 0..7 */
  int nPoints;          /* kind 2: collected coordinates, 3 per building; -1 = not yet */
  unsigned char remove; /* 1: to be removed (anm_RemoveAnimal) */
  unsigned char fading; /* the port's: 1 once its fade out is queued (anm_Update) */
  D3VECTOR pos;         /* where it was created */
  unsigned int birth;   /* the clock at its anm_NewAnimal (the port's: anm_Clock, the original's d3_Time) */
} ANMREC;

extern char anm_KindNames
    [8]
    [0x20]; /* 0x602688, "DOG", "CAT", "BIRD", "COW", "SHEEP", "CHICK", "PIG", "HORSE" */
extern int anm_NAnimals; /* 0x6f0734, the number of animals */
extern ANMREC anm_Animals[ANM_MAX]; /* 0x6f0738 */
extern int anm_Live;                /* the animals' records are used (anm_Alloc .. anm_Free) */
/* the port's: the body of the animal i, 0 for a free record */
struct CHARACTER *anm_Body(int i);
extern int anm_NextAnimal;         /* 0x6f073c, the animal updated next */
extern unsigned int anm_LastSpawn; /* 0x6f0740, the clock of the last spawn try (the port's: anm_Clock) */

/* views of other units (d3.h / ai.h do not compile here together) */
extern int d3_CurrentScene;                  /* 0x633444 */
extern volatile unsigned long d3_Time;       /* 0x6333cc */
char d3if_SelectScene(int index, char keep); /* 0x4478e0 */
#include "ai_types.h"                        /* AITIME */
int gm_ClockSeason(
    const AITIME *c); /* 0x4fe350, the season of the clock c (3: winter?) */
struct CHARACTER *
ch_Create(char *name,
          struct D3VECTOR *pos); /* 0x403390, ch.c: CHARACTER *, D3VECTOR * */
struct CHACTION *ch_AddAction(struct CHARACTER *ch, unsigned int type,
                              ...);  /* 0x40b2f0, ch.c */
int ch_Delete(struct CHARACTER *ch); /* 0x4028a0, ch.c: CHARACTER * */
void d3_PointToWorld(struct D3OBJECT *obj, struct D3VECTOR *in,
                     struct D3VECTOR *out); /* 0x458a20, d3.h: D3 types */
int d3_VecEqual(const struct D3VECTOR *a, const struct D3VECTOR *b,
                float eps);              /* 0x453e80, d3.h: D3VECTOR */
struct AIBLD *gm_BuildQuery(int n, ...); /* 0x501190, ai.h: AIBLD * */
struct AIBLD *gm_BuildNext(void);        /* 0x501030 */
int gm_IsCountrySite(const struct AIBLD *b);      /* 0x502520 */
void anm_Update(void);                   /* 0x4bb860, the animal step (the port's: per tick, sv_SimTick) */
int anm_Index(const struct CHARACTER *ch); /* the port's: ch's record, -1 when ch is not an animal's character */
/* the port's: rand() draws from the animals' generator until anm_RngEnd(what anm_RngBegin returned) */
unsigned int *anm_RngBegin(void);
void anm_RngEnd(unsigned int *prev);
/* the port's: the animals' generator state and clock (the checksum log, netsum.c) */
unsigned int anm_RngState(void);
unsigned int anm_ClockValue(void);
/* the port's: the animals' generator, clock and last spawn, their count, the next one stepped and their records, for
   a save game (ls.c), which holds their bodies with the others' */
typedef struct ANMSTATE {
  unsigned int rng, seeded, clock, lastSpawn;
  int count, next;
  ANMREC recs[ANM_MAX];
} ANMSTATE;
void anm_GetState(ANMSTATE *s);
void anm_SetState(const ANMSTATE *s);
/* the port's: the load's body of the animal i (ls.c ls_ReadBodies) */
void anm_SetBody(int i, struct CHARACTER *ch);
int ch_QueueAnim(struct CHARACTER *ch, char *name, int n); /* 0x4057a0, ch.c */
char d3_GetHeightAt(struct D3SM *h, struct D3VECTOR *pos, int *px, int *pz,
                    float *py);         /* 0x45f170, ch.h: D3SM *, D3VECTOR * */
extern struct D3SCENE *d3_DefaultScene; /* 0x5fb5b0 (as d3.h / lc.h) */

ANMREC *anm_NewAnimal(void);
void anm_RemoveAnimal(ANMREC *a);
void anm_UpdateBird(ANMREC *a);
void anm_CreateCat(ANMREC *a);
void anm_CreateDog(ANMREC *a);
void anm_CreateSheep(ANMREC *a);
void anm_CreateCow(ANMREC *a);
void anm_CreateAnimal(ANMREC *a, int kind);
void anm_UpdateCat(ANMREC *a);
void anm_UpdateSheep(ANMREC *a);

#include "rd.h"
struct D3VECTOR;

void anm_Alloc(
    void); /* 0x4bb810, allocates the animal list and resets the count */
void anm_Free(void); /* 0x4bb840, frees the animal list */

#endif
