/* sfx.c -- digital sound output (include/sfx.h): up to 16 outputs, each with a table of sample and stream handles,
   on SDL3's audio (src/sdl3/sdl3_sound.c: an output is a mixer, a sample a decoded file image, a stream a file
   decoded while it plays). The tables are the game's: a handle is valid while it is in its output's table. */
#include <string.h>
#include <windows.h>
#include "sfx.h"
#include "mem.h"
#include "sdl3_platform.h"

int sfx_Startup(void) {
  if (sfx_Initialized)
    return -1;
  sdl3_SoundStartup();
  sfx_Initialized = -1;
  return 0;
}

int sfx_Shutdown(void) {
  if (!sfx_Initialized)
    return -1;
  sfx_CloseAllStreams();
  sfx_ReleaseAllSamples();
  sfx_CloseAll();
  sdl3_SoundShutdown();
  sfx_Initialized = 0;
  return 0;
}

int sfx_SetMasterVolume(SFXDRIVER *d, int vol) {
  if (sfx_FindDriver(d) < 0 || vol < 0 || vol > 127)
    return -1;
  sdl3_SoundSetVolume(d->drv, vol);
  return 0;
}

int sfx_OpenDigOutput(SFXDRIVER **out, int channels, unsigned int bits, int rate) {
  SFXDRIVER *d;
  int i;

  (void)channels;
  (void)bits;
  *out = 0;
  if (!sfx_Initialized)
    return -1;
  i = sfx_FreeDriverSlot();
  if (i < 0)
    return -1;
  d = mem_Alloc(sizeof(SFXDRIVER), "sfx_OpenDigOutput");
  d->rate = rate;
  d->drv = sdl3_SoundOpen(rate);
  if (d->drv == 0) {
    mem_Free(d);
    return -1;
  }
  sfx_Drivers[i] = d;
  if (sfx_NumDrivers() == 1 && !sfx_NumSamples)
    sfx_SetNumSamples(SFX_SAMPLES);
  sfx_Samples[i] = mem_Alloc(sfx_NumSamples * sizeof(HSAMPLE), "sfx_OpenDigOutput");
  sfx_Streams[i] = mem_Alloc(sfx_NumSamples * sizeof(HSTREAM), "sfx_OpenDigOutput");
  memset(sfx_Samples[i], 0, sfx_NumSamples * sizeof(HSAMPLE));
  memset(sfx_Streams[i], 0, sfx_NumSamples * sizeof(HSTREAM));
  d->max = sfx_NumSamples;
  d->used = 0;
  *out = d;
  return 0;
}

int sfx_CloseDigOutput(SFXDRIVER *d) {
  int i;

  if (!sfx_Initialized)
    return -1;
  i = sfx_FindDriver(d);
  if (i < 0)
    return -1;
  /* the output's samples and streams with it */
  sdl3_SoundClose(d->drv);
  if (sfx_Samples[i]) {
    mem_Free(sfx_Samples[i]);
    sfx_Samples[i] = 0;
  }
  if (sfx_Streams[i]) {
    mem_Free(sfx_Streams[i]);
    sfx_Streams[i] = 0;
  }
  mem_Free(d);
  sfx_Drivers[i] = 0;
  return 0;
}

int sfx_CloseAll(void) {
  int ret = 0;
  int i;

  if (!sfx_Initialized)
    return -1;
  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i] && sfx_CloseDigOutput(sfx_Drivers[i]) == -1)
      ret = -1;
  return ret;
}

int sfx_Release(SFXDRIVER *d) {
  if (!sfx_Initialized || sfx_FindDriver(d) < 0 || !sdl3_SoundPause(d->drv, 1))
    return -1;
  return 0;
}

int sfx_ReleaseAll(void) {
  int ret = 0;
  int i;

  if (!sfx_Initialized)
    return -1;
  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i] && sfx_Release(sfx_Drivers[i]))
      ret = -1;
  return ret;
}

void sfx_Reacquire(SFXDRIVER *d, void *hwnd, unsigned int msg) {
  if (sfx_Initialized && msg >= WM_USER && sfx_FindDriver(d) >= 0)
    if (!sdl3_SoundPause(d->drv, 0))
      PostMessageA(hwnd, msg, (WPARAM)d, 0);
}

void sfx_ReacquireAll(void *hwnd, unsigned int msg) {
  int i;

  if (sfx_Initialized)
    for (i = 0; i < SFX_DRIVERS; i++)
      if (sfx_Drivers[i])
        sfx_Reacquire(sfx_Drivers[i], hwnd, msg);
}

int sfx_SetNumSamples(int n) {
  if (!sfx_Initialized || sfx_NumDrivers() > 1)
    return -1;
  sfx_NumSamples = n;
  return 0;
}

int sfx_AllocSample(SFXDRIVER *d, HSAMPLE *out) {
  int i, k;

  if (!sfx_Initialized)
    return -1;
  i = sfx_FindDriver(d);
  if (i < 0)
    return -1;
  k = sfx_FreeSampleSlot(d);
  if (k < 0)
    return -1;
  *out = sdl3_SampleAlloc(d->drv);
  if (!*out)
    return -1;
  d->used++;
  sfx_Samples[i][k] = *out;
  return 0;
}

int sfx_SetSampleFile(HSAMPLE s, char *type, void *image, int size) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0 || !sdl3_SampleSetFile(s, type, image, size))
    return -1;
  return 0;
}

int sfx_ReleaseSample(HSAMPLE s) {
  int i, k;

  if (!sfx_Initialized)
    return -1;
  i = sfx_SampleDriver(s);
  if (i < 0)
    return -1;
  k = sfx_FindSample(s);
  if (k < 0)
    return -1;
  sdl3_SampleRelease(s);
  sfx_Samples[i][k] = 0;
  sfx_Drivers[i]->used--;
  return 0;
}

int sfx_ReleaseAllSamples(void) {
  int ret = 0;
  int i, k;

  if (!sfx_Initialized)
    return -1;
  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Samples[i][k] && sfx_ReleaseSample(sfx_Samples[i][k]) == -1)
          ret = -1;
  return ret;
}

int sfx_InitSample(HSAMPLE s) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleInit(s);
  return 0;
}

int sfx_StartSample(HSAMPLE s) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleStart(s);
  return 0;
}

int sfx_ResumeSample(HSAMPLE s) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleResume(s);
  return 0;
}

int sfx_EndSample(HSAMPLE s) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleEnd(s);
  return 0;
}

int sfx_SetSampleVolume(HSAMPLE s, int vol) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleSetVolume(s, vol);
  return 0;
}

int sfx_SetSamplePan(HSAMPLE s, int pan) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleSetPan(s, pan);
  return 0;
}

int sfx_SetSampleLoopCount(HSAMPLE s, int count) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  sdl3_SampleSetLoopCount(s, count);
  return 0;
}

int sfx_SampleStatus(HSAMPLE s) {
  if (!sfx_Initialized || sfx_FindSample(s) < 0)
    return -1;
  return sdl3_SampleStatus(s);
}

int sfx_OpenStream(SFXDRIVER *d, char *file, HSTREAM *out) {
  int i, k;

  if (!sfx_Initialized)
    return -1;
  i = sfx_FindDriver(d);
  if (i < 0)
    return -1;
  k = sfx_FreeStreamSlot(d);
  if (k < 0)
    return -1;
  *out = sdl3_StreamOpen(d->drv, file);
  if (!*out)
    return -1;
  sfx_Streams[i][k] = *out;
  d->used++;
  return 0;
}

int sfx_CloseStream(HSTREAM s) {
  int i, k;

  if (!sfx_Initialized)
    return -1;
  i = sfx_StreamDriver(s);
  if (i < 0)
    return -1;
  k = sfx_FindStream(s);
  if (k < 0)
    return -1;
  sdl3_StreamClose(s);
  sfx_Drivers[i]->used--;
  sfx_Streams[i][k] = 0;
  return 0;
}

int sfx_CloseAllStreams(void) {
  int ret = 0;
  int i, k;

  if (!sfx_Initialized)
    return -1;
  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Streams[i][k] && sfx_CloseStream(sfx_Streams[i][k]))
          ret = -1;
  return ret;
}

int sfx_StartStream(HSTREAM s) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  sdl3_StreamStart(s);
  return 0;
}

int sfx_PauseStream(HSTREAM s, int pause) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  sdl3_StreamPause(s, pause);
  return 0;
}

int sfx_SetStreamVolume(HSTREAM s, int vol) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  sdl3_StreamSetVolume(s, vol);
  return 0;
}

int sfx_SetStreamLoopCount(HSTREAM s, int count) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  sdl3_StreamSetLoopCount(s, count);
  return 0;
}

int sfx_SetStreamPos(HSTREAM s, int ms) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  sdl3_StreamSetPos(s, ms);
  return 0;
}

int sfx_StreamStatus(HSTREAM s) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  return sdl3_StreamStatus(s);
}

int sfx_GetStreamPos(HSTREAM s, int *ms) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  *ms = sdl3_StreamPos(s);
  return 0;
}

int sfx_GetStreamLength(HSTREAM s, int *ms) {
  if (!sfx_Initialized || sfx_FindStream(s) < 0)
    return -1;
  *ms = sdl3_StreamLength(s);
  return 0;
}

int sfx_FreeDriverSlot(void) {
  int i;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (!sfx_Drivers[i])
      return i;
  return -1;
}

int sfx_FindDriver(SFXDRIVER *d) {
  int i;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i] == d)
      return i;
  return -1;
}

int sfx_FreeSampleSlot(SFXDRIVER *d) {
  int i, k;

  i = sfx_FindDriver(d);
  if (i >= 0 && d->used < d->max)
    for (k = 0; k < d->max; k++)
      if (!sfx_Samples[i][k])
        return k;
  return -1;
}

int sfx_FreeStreamSlot(SFXDRIVER *d) {
  int i, k;

  i = sfx_FindDriver(d);
  if (i >= 0 && d->used < d->max)
    for (k = 0; k < d->max; k++)
      if (!sfx_Streams[i][k])
        return k;
  return -1;
}

int sfx_FindSample(HSAMPLE s) {
  int i, k;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Samples[i][k] == s)
          return k;
  return -1;
}

int sfx_FindStream(HSTREAM s) {
  int i, k;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Streams[i][k] == s)
          return k;
  return -1;
}

int sfx_SampleDriver(HSAMPLE s) {
  int i, k;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Samples[i][k] == s)
          return i;
  return -1;
}

int sfx_StreamDriver(HSTREAM s) {
  int i, k;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      for (k = 0; k < sfx_Drivers[i]->max; k++)
        if (sfx_Streams[i][k] == s)
          return i;
  return -1;
}

#ifdef REGUILD_TARGET_tl /* the TL's version of this unit */
extern int gm_GoodBld[732]; /* f3gm's */
/* removed by /OPT:REF, not in the image: one of round 92's minimal functions for the /OPT:ICF survivors
   (notes/tl-layout-deferred.md). LINK sorts every loaded code COMDAT, the removed ones included, by (raw size,
   relocations) and keeps the first copy of each fold group, so what the TL's units lost decides which copies the
   image keeps. What this unit lost there is unknown: name, body and place are ours
   (between sfx_StreamDriver and sfx_NumDrivers), the minimum that has the fitted key (16, 1):
   1 into f3gm's gm_GoodBld (a DIR32 each) */
void icf_sfx_1(int *p, int a) {
  gm_GoodBld[0] = a;
}
#endif
int sfx_NumDrivers(void) {
  int i;
  int n = 0;

  for (i = 0; i < SFX_DRIVERS; i++)
    if (sfx_Drivers[i])
      n++;
  return n;
}

int sfx_TimerHighestDelay(void) { return 0; }

SFXDRIVER *sfx_Drivers[SFX_DRIVERS] = {0};
HSAMPLE *sfx_Samples[SFX_DRIVERS] = {0};
HSTREAM *sfx_Streams[SFX_DRIVERS] = {0};
int sfx_Initialized = 0;
int sfx_NumSamples = 0;
