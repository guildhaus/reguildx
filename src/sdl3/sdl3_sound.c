/* sdl3_sound.c -- the sound (sfx.c's outputs, samples and streams) on SDL3's audio (include/sdl3_platform.h).

   An output is a mixer on an SDL3 audio stream of the default playback device: 32-bit float stereo at the output's
   rate, filled by SDL3's callback (sdl3_SoundMix) with the output's playing samples and streams, each scaled by its
   volume and pan and the output's volume. SDL3 converts the mix to the device's format and mixes the outputs.

   - a sample is a file image (the sample banks' entries, sblib.c): a WAV (PCM or ADPCM, SDL3's loader) or an MP3
     (dr_mp3, third_party/dr_mp3), decoded and converted to the output's format when it is set
   - a stream is a file (the music and ambient tracks, msx.c): an MP3 decoded while it plays, through an SDL3 audio
     stream that converts it to the output's format (a seek table makes moving in it fast), or a WAV decoded whole

   One lock (sdl3_SoundLock) keeps the mixers' lists and voices: the callbacks take it, and so does every call that
   changes them. SDL3's own device and stream calls (open, close, pause) are made without it, since SDL3 holds a
   device's lock while it calls the callback. Decoding is done without it too, so the mixers do not wait on a file. */
#include <stdio.h>
#include "sdl3_internal.h"
#include "sdl3_platform.h"
#include "dr_mp3.h" /* .toolchain/dr_mp3 (tools/bootstrap) */

#define SDL3_SOUND_CHUNK 1024     /* frames mixed at a time */
#define SDL3_SOUND_SEEK_POINTS 4096 /* at most, one a second of an MP3 stream */

typedef struct SDL3SAMPLE {
  struct SDL3SOUND *out;
  struct SDL3SAMPLE *next; /* the output's samples */
  float *pcm;              /* stereo at the output's rate, NULL without a file */
  int frames;
  int pos; /* the next frame */
  int status;
  int loops; /* 0 for ever */
  int left;  /* the plays left, the current one included */
  int volume, pan;
} SDL3SAMPLE;

typedef struct SDL3STREAM {
  struct SDL3SOUND *out;
  struct SDL3STREAM *next; /* the output's streams */
  /* a WAV: decoded whole, as a sample's */
  float *pcm;
  int frames;
  int pos;
  /* an MP3: decoded while it plays and converted by conv */
  drmp3 *mp3;
  SDL_AudioStream *conv;
  drmp3_seek_point *seek;
  Uint64 outpos;  /* the output's frames since the start of the file (the position) */
  int rewound;    /* nothing decoded since the decoder went back to the start (an empty file does not loop) */
  int ended;      /* the decoder's end, the last loop: what conv holds is the rest */
  int length;     /* ms */
  int status;
  int loops, left;
  int volume, pan;
} SDL3STREAM;

typedef struct SDL3SOUND {
  SDL_AudioStream *dev; /* bound to the default playback device; its callback mixes */
  int rate;
  int volume;
  SDL3SAMPLE *samples;
  SDL3STREAM *streams;
  float mix[SDL3_SOUND_CHUNK * 2];
  float voice[SDL3_SOUND_CHUNK * 2]; /* a voice's frames before they are added */
  float dec[SDL3_SOUND_CHUNK * 2];   /* an MP3's decoded frames before conversion */
} SDL3SOUND;

static SDL_Mutex *sdl3_SoundLock = NULL;

/* the type or file name ends in "mp3" */
static int sdl3_IsMp3(const char *name) {
  size_t n = SDL_strlen(name);

  return n >= 3 && SDL_strcasecmp(name + n - 3, "mp3") == 0;
}

/* src's frames converted to the output's format: stereo float at rate; NULL on failure */
static float *sdl3_Convert(const SDL_AudioSpec *src, const void *data, int len, int rate, int *frames) {
  SDL_AudioSpec dst;
  Uint8 *out = NULL;
  int outlen = 0;

  dst.format = SDL_AUDIO_F32;
  dst.channels = 2;
  dst.freq = rate;
  if (!SDL_ConvertAudioSamples(src, data, len, &dst, &out, &outlen))
    return NULL;
  *frames = outlen / (int)(2 * sizeof(float));
  return (float *)out;
}

/* a WAV image decoded and converted to the output's format */
static float *sdl3_DecodeWav(const void *image, size_t size, int rate, int *frames) {
  SDL_IOStream *io;
  SDL_AudioSpec spec;
  Uint8 *buf = NULL;
  Uint32 len = 0;
  float *pcm;

  io = SDL_IOFromConstMem(image, size);
  if (io == NULL || !SDL_LoadWAV_IO(io, true, &spec, &buf, &len))
    return NULL;
  pcm = sdl3_Convert(&spec, buf, (int)len, rate, frames);
  SDL_free(buf);
  return pcm;
}

/* an MP3 image decoded and converted to the output's format */
static float *sdl3_DecodeMp3(const void *image, size_t size, int rate, int *frames) {
  drmp3_config cfg;
  drmp3_uint64 n = 0;
  SDL_AudioSpec spec;
  float *dec, *pcm = NULL;

  dec = drmp3_open_memory_and_read_pcm_frames_f32(image, size, &cfg, &n, NULL);
  if (dec == NULL)
    return NULL;
  if (n > 0 && n * cfg.channels * sizeof(float) <= (drmp3_uint64)SDL_MAX_SINT32) {
    spec.format = SDL_AUDIO_F32;
    spec.channels = (int)cfg.channels;
    spec.freq = (int)cfg.sampleRate;
    pcm = sdl3_Convert(&spec, dec, (int)(n * cfg.channels * sizeof(float)), rate, frames);
  }
  drmp3_free(dec, NULL);
  return pcm;
}

/* a file read whole (the game's ANSI path); NULL when it does not open */
static void *sdl3_ReadFile(const char *file, size_t *size) {
  FILE *f;
  long n;
  void *data = NULL;

  f = fopen(file, "rb");
  if (f == NULL)
    return NULL;
  if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0) {
    data = SDL_malloc((size_t)n);
    if (data != NULL && fread(data, 1, (size_t)n, f) != (size_t)n) {
      SDL_free(data);
      data = NULL;
    }
    *size = (size_t)n;
  }
  fclose(f);
  return data;
}

/* up to n frames of a decoded file into dst from *pos on, looping: at the end the file starts again while plays
   are left (*left, the current one included; loops 0: for ever); the frames read, fewer than n at its end */
static int sdl3_ReadPcm(const float *pcm, int frames, int *pos, int loops, int *left, float *dst, int n) {
  int got = 0, k;

  if (pcm == NULL || frames <= 0)
    return 0;
  while (got < n) {
    if (*pos >= frames) {
      if (loops != 0 && --*left <= 0) {
        *left = 0;
        break;
      }
      *pos = 0;
    }
    k = frames - *pos;
    if (k > n - got)
      k = n - got;
    SDL_memcpy(dst + got * 2, pcm + *pos * 2, (size_t)k * 2 * sizeof(float));
    got += k;
    *pos += k;
  }
  return got;
}

/* up to n frames of an MP3 stream in the output's format into dst, decoding as conv runs dry and looping as
   sdl3_ReadPcm; the frames read, fewer than n at its end */
static int sdl3_ReadMp3(SDL3STREAM *st, float *dst, int n) {
  int got = 0, k;
  drmp3_uint64 r;

  while (got < n) {
    k = SDL_GetAudioStreamData(st->conv, dst + got * 2, (n - got) * 2 * (int)sizeof(float));
    if (k > 0) {
      got += k / (int)(2 * sizeof(float));
      continue;
    }
    if (st->ended)
      break;
    r = drmp3_read_pcm_frames_f32(st->mp3, SDL3_SOUND_CHUNK * 2 / st->mp3->channels, st->out->dec);
    if (r > 0) {
      SDL_PutAudioStreamData(st->conv, st->out->dec, (int)(r * st->mp3->channels * sizeof(float)));
      st->rewound = 0;
    } else if (!st->rewound && (st->loops == 0 || --st->left > 0) && drmp3_seek_to_pcm_frame(st->mp3, 0))
      st->rewound = 1;
    else {
      st->left = 0;
      st->ended = 1;
      SDL_FlushAudioStream(st->conv); /* what the resampler held back */
    }
  }
  return got;
}

/* a voice's frames added to the mix, scaled by its volume and pan and the output's volume (0..127 each) */
static void sdl3_AddVoice(SDL3SOUND *out, int n, int volume, int pan) {
  float g, l, r;
  int i;

  g = (float)volume * (float)out->volume / (127.0f * 127.0f);
  l = pan <= 64 ? g : g * (float)(127 - pan) / 63.0f;
  r = pan >= 64 ? g : g * (float)pan / 64.0f;
  for (i = 0; i < n; i++) {
    out->mix[i * 2] += out->voice[i * 2] * l;
    out->mix[i * 2 + 1] += out->voice[i * 2 + 1] * r;
  }
}

/* SDL3's callback of an output: the frames it asks for mixed from the playing samples and streams */
static void SDLCALL sdl3_SoundMix(void *userdata, SDL_AudioStream *stream, int additional, int total) {
  SDL3SOUND *out = userdata;
  SDL3SAMPLE *s;
  SDL3STREAM *st;
  int frames, n, got, i;

  (void)total;
  frames = additional / (int)(2 * sizeof(float));
  while (frames > 0) {
    n = frames < SDL3_SOUND_CHUNK ? frames : SDL3_SOUND_CHUNK;
    SDL_memset(out->mix, 0, (size_t)n * 2 * sizeof(float));
    SDL_LockMutex(sdl3_SoundLock);
    for (s = out->samples; s != NULL; s = s->next) {
      if (s->status != SDL3_SOUND_PLAYING)
        continue;
      got = sdl3_ReadPcm(s->pcm, s->frames, &s->pos, s->loops, &s->left, out->voice, n);
      sdl3_AddVoice(out, got, s->volume, s->pan);
      if (got < n)
        s->status = SDL3_SOUND_DONE;
    }
    for (st = out->streams; st != NULL; st = st->next) {
      if (st->status != SDL3_SOUND_PLAYING)
        continue;
      if (st->mp3 != NULL) {
        got = sdl3_ReadMp3(st, out->voice, n);
        st->outpos += (Uint64)got;
      } else
        got = sdl3_ReadPcm(st->pcm, st->frames, &st->pos, st->loops, &st->left, out->voice, n);
      sdl3_AddVoice(out, got, st->volume, st->pan);
      if (got < n)
        st->status = SDL3_SOUND_DONE;
    }
    SDL_UnlockMutex(sdl3_SoundLock);
    for (i = 0; i < n * 2; i++) {
      if (out->mix[i] > 1.0f)
        out->mix[i] = 1.0f;
      else if (out->mix[i] < -1.0f)
        out->mix[i] = -1.0f;
    }
    SDL_PutAudioStreamData(stream, out->mix, n * 2 * (int)sizeof(float));
    frames -= n;
  }
}

int sdl3_SoundStartup(void) {
  /* many of the banks' IMA ADPCM WAVs end in a partial block, and a few (the menu click "MausclickLinks_s_01") are
     shorter than one: SDL3 drops such a block by default, leaving them clipped or silent, so they are decoded to
     the frame (dropframe) and cut where their fact chunk says they end, as Miles played them */
  SDL_SetHint(SDL_HINT_WAVE_TRUNCATION, "dropframe");
  SDL_SetHint(SDL_HINT_WAVE_FACT_CHUNK, "truncate");
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    return 0;
  sdl3_SoundLock = SDL_CreateMutex();
  if (sdl3_SoundLock == NULL) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return 0;
  }
  return 1;
}

void sdl3_SoundShutdown(void) {
  if (sdl3_SoundLock == NULL)
    return;
  SDL_DestroyMutex(sdl3_SoundLock);
  sdl3_SoundLock = NULL;
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

SDL3SOUND *sdl3_SoundOpen(int rate) {
  SDL3SOUND *out;
  SDL_AudioSpec spec;

  if (sdl3_SoundLock == NULL || rate <= 0)
    return NULL;
  out = SDL_calloc(1, sizeof(*out));
  if (out == NULL)
    return NULL;
  out->rate = rate;
  out->volume = 127;
  spec.format = SDL_AUDIO_F32;
  spec.channels = 2;
  spec.freq = rate;
  out->dev = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, sdl3_SoundMix, out);
  if (out->dev == NULL) {
    SDL_free(out);
    return NULL;
  }
  SDL_ResumeAudioStreamDevice(out->dev);
  return out;
}

static void sdl3_FreeStream(SDL3STREAM *st) {
  if (st->mp3 != NULL) {
    drmp3_uninit(st->mp3);
    SDL_free(st->mp3);
  }
  if (st->conv != NULL)
    SDL_DestroyAudioStream(st->conv);
  SDL_free(st->seek);
  SDL_free(st->pcm);
  SDL_free(st);
}

void sdl3_SoundClose(SDL3SOUND *out) {
  SDL3SAMPLE *s;
  SDL3STREAM *st;

  /* the device stream first: its callback does not run after it */
  SDL_DestroyAudioStream(out->dev);
  while ((s = out->samples) != NULL) {
    out->samples = s->next;
    SDL_free(s->pcm);
    SDL_free(s);
  }
  while ((st = out->streams) != NULL) {
    out->streams = st->next;
    sdl3_FreeStream(st);
  }
  SDL_free(out);
}

void sdl3_SoundSetVolume(SDL3SOUND *out, int vol) {
  SDL_LockMutex(sdl3_SoundLock);
  out->volume = vol;
  SDL_UnlockMutex(sdl3_SoundLock);
}

int sdl3_SoundPause(SDL3SOUND *out, int pause) {
  if (pause)
    return SDL_PauseAudioStreamDevice(out->dev) ? 1 : 0;
  return SDL_ResumeAudioStreamDevice(out->dev) ? 1 : 0;
}

SDL3SAMPLE *sdl3_SampleAlloc(SDL3SOUND *out) {
  SDL3SAMPLE *s;

  s = SDL_calloc(1, sizeof(*s));
  if (s == NULL)
    return NULL;
  s->out = out;
  s->status = SDL3_SOUND_DONE;
  s->volume = 127;
  s->pan = 64;
  s->loops = s->left = 1;
  SDL_LockMutex(sdl3_SoundLock);
  s->next = out->samples;
  out->samples = s;
  SDL_UnlockMutex(sdl3_SoundLock);
  return s;
}

void sdl3_SampleRelease(SDL3SAMPLE *s) {
  SDL3SAMPLE **p;

  SDL_LockMutex(sdl3_SoundLock);
  for (p = &s->out->samples; *p != NULL; p = &(*p)->next)
    if (*p == s) {
      *p = s->next;
      break;
    }
  SDL_UnlockMutex(sdl3_SoundLock);
  SDL_free(s->pcm);
  SDL_free(s);
}

void sdl3_SampleInit(SDL3SAMPLE *s) {
  float *old;

  SDL_LockMutex(sdl3_SoundLock);
  old = s->pcm;
  s->pcm = NULL;
  s->frames = s->pos = 0;
  s->status = SDL3_SOUND_DONE;
  s->volume = 127;
  s->pan = 64;
  s->loops = s->left = 1;
  SDL_UnlockMutex(sdl3_SoundLock);
  SDL_free(old);
}

int sdl3_SampleSetFile(SDL3SAMPLE *s, const char *type, const void *image, int size) {
  float *pcm, *old;
  int frames = 0;

  if (image == NULL || size <= 0)
    return 0;
  if (type != NULL && sdl3_IsMp3(type))
    pcm = sdl3_DecodeMp3(image, (size_t)size, s->out->rate, &frames);
  else
    pcm = sdl3_DecodeWav(image, (size_t)size, s->out->rate, &frames);
  if (pcm == NULL)
    return 0;
  SDL_LockMutex(sdl3_SoundLock);
  old = s->pcm;
  s->pcm = pcm;
  s->frames = frames;
  s->pos = 0;
  s->status = SDL3_SOUND_DONE;
  SDL_UnlockMutex(sdl3_SoundLock);
  SDL_free(old);
  return 1;
}

void sdl3_SampleStart(SDL3SAMPLE *s) {
  SDL_LockMutex(sdl3_SoundLock);
  if (s->pcm != NULL) {
    s->pos = 0;
    s->left = s->loops;
    s->status = SDL3_SOUND_PLAYING;
  }
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_SampleResume(SDL3SAMPLE *s) {
  SDL_LockMutex(sdl3_SoundLock);
  if (s->status == SDL3_SOUND_STOPPED)
    s->status = SDL3_SOUND_PLAYING;
  else if (s->status == SDL3_SOUND_DONE && s->pcm != NULL) {
    s->pos = 0;
    s->left = s->loops;
    s->status = SDL3_SOUND_PLAYING;
  }
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_SampleEnd(SDL3SAMPLE *s) {
  SDL_LockMutex(sdl3_SoundLock);
  s->status = SDL3_SOUND_DONE;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_SampleSetVolume(SDL3SAMPLE *s, int vol) {
  SDL_LockMutex(sdl3_SoundLock);
  s->volume = vol;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_SampleSetPan(SDL3SAMPLE *s, int pan) {
  SDL_LockMutex(sdl3_SoundLock);
  s->pan = pan < 0 ? 0 : pan > 127 ? 127 : pan;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_SampleSetLoopCount(SDL3SAMPLE *s, int count) {
  SDL_LockMutex(sdl3_SoundLock);
  s->loops = s->left = count;
  SDL_UnlockMutex(sdl3_SoundLock);
}

int sdl3_SampleStatus(SDL3SAMPLE *s) {
  int status;

  SDL_LockMutex(sdl3_SoundLock);
  status = s->status;
  SDL_UnlockMutex(sdl3_SoundLock);
  return status;
}

/* the MP3 file opened for decoding while it plays, its length and a seek table taken */
static int sdl3_OpenMp3(SDL3STREAM *st, const char *file) {
  SDL_AudioSpec src, dst;
  drmp3_uint64 frames;
  drmp3_uint32 points;

  st->mp3 = SDL_calloc(1, sizeof(*st->mp3));
  if (st->mp3 == NULL)
    return 0;
  if (!drmp3_init_file(st->mp3, file, NULL)) {
    SDL_free(st->mp3);
    st->mp3 = NULL;
    return 0;
  }
  if (st->mp3->channels < 1 || st->mp3->channels > 2 || st->mp3->sampleRate == 0)
    return 0;
  frames = drmp3_get_pcm_frame_count(st->mp3);
  st->length = (int)(frames * 1000 / st->mp3->sampleRate);
  points = (drmp3_uint32)(frames / st->mp3->sampleRate) + 1;
  if (points > SDL3_SOUND_SEEK_POINTS)
    points = SDL3_SOUND_SEEK_POINTS;
  st->seek = SDL_malloc(points * sizeof(*st->seek));
  if (st->seek != NULL && drmp3_calculate_seek_points(st->mp3, &points, st->seek))
    drmp3_bind_seek_table(st->mp3, points, st->seek);
  drmp3_seek_to_pcm_frame(st->mp3, 0);
  src.format = SDL_AUDIO_F32;
  src.channels = (int)st->mp3->channels;
  src.freq = (int)st->mp3->sampleRate;
  dst.format = SDL_AUDIO_F32;
  dst.channels = 2;
  dst.freq = st->out->rate;
  st->conv = SDL_CreateAudioStream(&src, &dst);
  st->rewound = 1;
  return st->conv != NULL;
}

SDL3STREAM *sdl3_StreamOpen(SDL3SOUND *out, const char *file) {
  SDL3STREAM *st;
  void *data;
  size_t size = 0;
  int ok;

  st = SDL_calloc(1, sizeof(*st));
  if (st == NULL)
    return NULL;
  st->out = out;
  if (sdl3_IsMp3(file))
    ok = sdl3_OpenMp3(st, file);
  else {
    data = sdl3_ReadFile(file, &size);
    st->pcm = data != NULL ? sdl3_DecodeWav(data, size, out->rate, &st->frames) : NULL;
    SDL_free(data);
    st->length = (int)((Sint64)st->frames * 1000 / out->rate);
    ok = st->pcm != NULL;
  }
  if (!ok) {
    sdl3_FreeStream(st);
    return NULL;
  }
  st->status = SDL3_SOUND_STOPPED;
  st->volume = 127;
  st->pan = 64;
  st->loops = st->left = 1;
  SDL_LockMutex(sdl3_SoundLock);
  st->next = out->streams;
  out->streams = st;
  SDL_UnlockMutex(sdl3_SoundLock);
  return st;
}

void sdl3_StreamClose(SDL3STREAM *st) {
  SDL3STREAM **p;

  SDL_LockMutex(sdl3_SoundLock);
  for (p = &st->out->streams; *p != NULL; p = &(*p)->next)
    if (*p == st) {
      *p = st->next;
      break;
    }
  SDL_UnlockMutex(sdl3_SoundLock);
  sdl3_FreeStream(st);
}

/* moved to ms from the start (under the lock) */
static void sdl3_StreamSeek(SDL3STREAM *st, int ms) {
  Uint64 frame;

  if (ms < 0)
    ms = 0;
  if (st->length > 0 && ms > st->length)
    ms = st->length;
  if (st->mp3 != NULL) {
    frame = (Uint64)ms * st->mp3->sampleRate / 1000;
    drmp3_seek_to_pcm_frame(st->mp3, frame);
    SDL_ClearAudioStream(st->conv);
    st->outpos = (Uint64)ms * (Uint64)st->out->rate / 1000;
    st->rewound = frame == 0;
    st->ended = 0;
  } else
    st->pos = (int)((Sint64)ms * st->out->rate / 1000);
}

void sdl3_StreamStart(SDL3STREAM *st) {
  SDL_LockMutex(sdl3_SoundLock);
  sdl3_StreamSeek(st, 0);
  st->left = st->loops;
  st->status = SDL3_SOUND_PLAYING;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_StreamPause(SDL3STREAM *st, int pause) {
  SDL_LockMutex(sdl3_SoundLock);
  if (pause && st->status == SDL3_SOUND_PLAYING)
    st->status = SDL3_SOUND_STOPPED;
  else if (!pause && st->status == SDL3_SOUND_STOPPED)
    st->status = SDL3_SOUND_PLAYING;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_StreamSetVolume(SDL3STREAM *st, int vol) {
  SDL_LockMutex(sdl3_SoundLock);
  st->volume = vol;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_StreamSetLoopCount(SDL3STREAM *st, int count) {
  SDL_LockMutex(sdl3_SoundLock);
  st->loops = st->left = count;
  SDL_UnlockMutex(sdl3_SoundLock);
}

void sdl3_StreamSetPos(SDL3STREAM *st, int ms) {
  SDL_LockMutex(sdl3_SoundLock);
  sdl3_StreamSeek(st, ms);
  if (st->status == SDL3_SOUND_DONE)
    st->status = SDL3_SOUND_STOPPED;
  SDL_UnlockMutex(sdl3_SoundLock);
}

int sdl3_StreamStatus(SDL3STREAM *st) {
  int status;

  SDL_LockMutex(sdl3_SoundLock);
  status = st->status;
  SDL_UnlockMutex(sdl3_SoundLock);
  return status;
}

int sdl3_StreamPos(SDL3STREAM *st) {
  int ms;

  SDL_LockMutex(sdl3_SoundLock);
  if (st->status == SDL3_SOUND_DONE)
    ms = st->length;
  else if (st->mp3 != NULL) {
    ms = (int)(st->outpos * 1000 / (Uint64)st->out->rate);
    if (st->length > 0 && ms >= st->length) /* looping: the position wraps where the file started again */
      ms = st->loops == 1 ? st->length : ms % st->length;
  } else
    ms = (int)((Sint64)st->pos * 1000 / st->out->rate);
  SDL_UnlockMutex(sdl3_SoundLock);
  return ms;
}

int sdl3_StreamLength(SDL3STREAM *st) { return st->length; }
