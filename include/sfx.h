/* sfx.h -- digital sound output (sfx.c): up to 16 outputs, each with a table of samples and streams, on SDL3's audio
   (src/sdl3/sdl3_sound.c). msx.c and sblib.c play through it. Names are ours. */
#ifndef SFX_H
#define SFX_H

#define SFX_DRIVERS 16
#define SFX_SAMPLES 64 /* samples and streams per output unless sfx_SetNumSamples set another number */

/* the statuses sfx_SampleStatus / sfx_StreamStatus give (sdl3_platform.h's SDL3_SOUND_*) */
#define SFX_DONE 2
#define SFX_PLAYING 4
#define SFX_STOPPED 8

typedef void *HDIGDRIVER; /* struct SDL3SOUND * */
typedef void *HSAMPLE;    /* struct SDL3SAMPLE * */
typedef void *HSTREAM;    /* struct SDL3STREAM * */

typedef struct SFXDRIVER { /* one per open output */
  HDIGDRIVER drv;
  int rate; /* Hz */
  int used; /* samples and streams allocated */
  int max;  /* entries in sfx_Samples[i] and sfx_Streams[i] */
} SFXDRIVER;

extern SFXDRIVER *sfx_Drivers[SFX_DRIVERS];
extern HSAMPLE *sfx_Samples[SFX_DRIVERS];
extern HSTREAM *sfx_Streams[SFX_DRIVERS];
extern int sfx_Initialized;
extern int sfx_NumSamples; /* samples per output */

/* starts SDL3's audio once; 0, -1 if already up */
int sfx_Startup(void);
/* closes all streams, samples and outputs and shuts the audio down; 0, -1 if not up */
int sfx_Shutdown(void);
/* master volume 0..127 of the registered output d; 0, -1 */
int sfx_SetMasterVolume(SFXDRIVER *d, int vol);
/* opens an output at rate Hz (channels and bits are the game's request: the mix is stereo float) and its slots;
   *out, 0, -1 */
int sfx_OpenDigOutput(SFXDRIVER **out, int channels, unsigned int bits, int rate);
/* closes the registered output d with its sample and stream tables; 0, -1 */
int sfx_CloseDigOutput(SFXDRIVER *d);
/* closes every open output; 0, -1 */
int sfx_CloseAll(void);
/* pauses the registered output d (the game inactive); 0, -1 */
int sfx_Release(SFXDRIVER *d);
/* pauses every open output; 0, -1 */
int sfx_ReleaseAll(void);
/* resumes d, posting msg to hwnd (d in wparam) to try again when it cannot */
void sfx_Reacquire(SFXDRIVER *d, void *hwnd, unsigned int msg);
/* resumes every open output, posting msg */
void sfx_ReacquireAll(void *hwnd, unsigned int msg);
/* sample slots per output while at most one output is open; 0, -1 */
int sfx_SetNumSamples(int n);
/* allocates a sample in a free slot of the registered d and counts it used; *out, 0, -1 */
int sfx_AllocSample(SFXDRIVER *d, HSAMPLE *out);
/* sets the registered sample s to a file image of the type's extension (".wav", ".mp3"); 0, -1 */
int sfx_SetSampleFile(HSAMPLE s, char *type, void *image, int size);
/* releases the registered sample s and frees its slot and count; 0, -1 */
int sfx_ReleaseSample(HSAMPLE s);
/* releases every sample of every open output; 0, -1 */
int sfx_ReleaseAllSamples(void);
/* the registered sample s back to its defaults, without a file; 0, -1 */
int sfx_InitSample(HSAMPLE s);
/* starts the registered sample s; 0, -1 */
int sfx_StartSample(HSAMPLE s);
/* resumes the registered sample s; 0, -1 */
int sfx_ResumeSample(HSAMPLE s);
/* ends the registered sample s; 0, -1 */
int sfx_EndSample(HSAMPLE s);
/* sets the volume (0..127) of the registered sample s; 0, -1 */
int sfx_SetSampleVolume(HSAMPLE s, int vol);
/* sets the pan (0..127, 64 centred) of the registered sample s; 0, -1 */
int sfx_SetSamplePan(HSAMPLE s, int pan);
/* sets the loop count (0 for ever) of the registered sample s; 0, -1 */
int sfx_SetSampleLoopCount(HSAMPLE s, int count);
/* the status (SFX_*) of the registered sample s, -1 if not registered */
int sfx_SampleStatus(HSAMPLE s);
/* opens the stream file on the registered d in a free slot and counts it; *out, 0, -1 */
int sfx_OpenStream(SFXDRIVER *d, char *file, HSTREAM *out);
/* closes the registered stream s and frees its slot and count; 0, -1 */
int sfx_CloseStream(HSTREAM s);
/* closes every stream of every open output; 0, -1 */
int sfx_CloseAllStreams(void);
/* starts the registered stream s from its start; 0, -1 */
int sfx_StartStream(HSTREAM s);
/* pauses (pause != 0) or resumes the registered stream s; 0, -1 */
int sfx_PauseStream(HSTREAM s, int pause);
/* sets the volume of the registered stream s; 0, -1 */
int sfx_SetStreamVolume(HSTREAM s, int vol);
/* sets the loop count (0 for ever) of the registered stream s; 0, -1 */
int sfx_SetStreamLoopCount(HSTREAM s, int count);
/* seeks the registered stream s to ms; 0, -1 */
int sfx_SetStreamPos(HSTREAM s, int ms);
/* the status (SFX_*) of the registered stream s, -1 if not registered */
int sfx_StreamStatus(HSTREAM s);
/* reads the position of the registered stream s in ms; 0, -1 */
int sfx_GetStreamPos(HSTREAM s, int *ms);
/* reads the length of the registered stream s in ms; 0, -1 */
int sfx_GetStreamLength(HSTREAM s, int *ms);
/* the first free output slot, -1 if all 16 are used */
int sfx_FreeDriverSlot(void);
/* the slot of the output d, -1 if not open */
int sfx_FindDriver(SFXDRIVER *d);
/* a free sample slot of d's table while d is not full, else -1 */
int sfx_FreeSampleSlot(SFXDRIVER *d);
/* a free stream slot of d's table while d is not full, else -1 */
int sfx_FreeStreamSlot(SFXDRIVER *d);
/* the slot of the sample s in its output, -1 */
int sfx_FindSample(HSAMPLE s);
/* the slot of the stream s in its output, -1 */
int sfx_FindStream(HSTREAM s);
/* the slot of the output that holds the sample s, -1 */
int sfx_SampleDriver(HSAMPLE s);
/* the slot of the output that holds the stream s, -1 */
int sfx_StreamDriver(HSTREAM s);
/* the number of open outputs */
int sfx_NumDrivers(void);
/* the sound timer's highest delay, msx's debug message: SDL3's mixer has no timer of its own, 0 */
int sfx_TimerHighestDelay(void);

#endif
