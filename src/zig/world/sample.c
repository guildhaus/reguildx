/* The C half of the sample World's tests (sample.zig): its records as C sees them through the written header. */
#include <string.h>
#include "sample.h"

void sample_FillFromC(int k) {
  SAMPLE *s = &sample_Table[k];

  s->id = 42;
  s->kind = SAMPLE_KIND_FEAST;
  strcpy(s->name, "abc");
  s->ratio = 1.5f;
  s->total = -5000000000ll;
  s->flags = 1 | 9 << 1;
  s->feast.food = 7;
  s->feast.music = 9;
  s->grid[1][2] = -3;
  s->partner = sample_SampleRef(&sample_Table[1]);
  sample_Count = 4;
}

int sample_CheckFromC(int k) {
  const SAMPLE *s = &sample_Table[k];

  return s->id == -7 && s->kind == SAMPLE_KIND_CART && s->cart.bldId == 420 && s->cart.escort == 2 &&
         s->grid[0][1] == 300 && s->total == 1ll << 40 && s->words[0] == 420;
}

SAMPLE *sample_Deref(SAMPLE_REF r) { return sample_SampleOf(r); }

SAMPLE_REF sample_RefOf(int k) { return sample_SampleRef(&sample_Table[k]); }

void sample_Retire(int k) { sample_SampleRetire(&sample_Table[k]); }
