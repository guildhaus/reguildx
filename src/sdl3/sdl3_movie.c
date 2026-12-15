/* sdl3_movie.c -- the movies (mov.c's mov_Play: the intro's logos, intro.mpg, outro.mpg) in the game window.

   pl_mpeg (third_party/pl_mpeg) decodes the MPEG-1 system stream (MPEG-1 video, MP2 audio):
   - the video is shown by the display layer (dd_PresentImage) as the game's frames are: kept in its shape and
     centred, black bars around it, scaled sharply. The Direct3D device exists for both the intro (played after
     main_OpenScreen) and the outro
   - the audio goes to an SDL3 audio stream on the default playback device
   - the clock is the wall clock: pl_mpeg decodes up to the time since the start, the audio a lead ahead of it
   - Space or Escape skips the movie; closing the window skips it and quits
   The window's events go on to the game as in sv_PumpMessages (sdl3_HandleEvent), but no presses or mouse movement:
   a key that skips the movie is not the game's (the releases go on, so the game sees no key stuck down). */
#include <stdio.h> /* pl_mpeg.h names FILE */
#include "sdl3_internal.h"
#include "sdl3_platform.h"
#include "dd_image.h"
#include "pl_mpeg.h" /* .toolchain/pl_mpeg (tools/bootstrap) */

extern int main_QuitProgram;

#define SDL3_MOVIE_LEAD 0.1 /* seconds of audio decoded ahead of the video */

typedef struct SDL3MOVIE {
  SDL_AudioStream *audio;
  unsigned char *bgra; /* a frame, top-down, B G R A */
  int w, h;
} SDL3MOVIE;

/* the event goes to the game (sdl3_HandleEvent): not a press, a mouse movement or the wheel */
static int sdl3_MovieForGame(const SDL_Event *e) {
  return e->type != SDL_EVENT_KEY_DOWN && e->type != SDL_EVENT_MOUSE_BUTTON_DOWN &&
         e->type != SDL_EVENT_MOUSE_MOTION && e->type != SDL_EVENT_MOUSE_WHEEL;
}

static void sdl3_MovieVideo(plm_t *plm, plm_frame_t *frame, void *user) {
  SDL3MOVIE *mv = user;

  (void)plm;
  if ((int)frame->width != mv->w || (int)frame->height != mv->h)
    return;
  plm_frame_to_bgra(frame, mv->bgra, mv->w * 4);
  dd_PresentImage(mv->bgra, mv->w, mv->h, mv->w * 4);
}

static void sdl3_MovieAudio(plm_t *plm, plm_samples_t *samples, void *user) {
  SDL3MOVIE *mv = user;

  (void)plm;
  if (mv->audio != NULL)
    SDL_PutAudioStreamData(mv->audio, samples->interleaved, samples->count * 2 * (int)sizeof(float));
}

int sdl3_PlayMovie(const char *file) {
  SDL3MOVIE mv;
  SDL_AudioSpec spec;
  SDL_Event e;
  plm_t *plm;
  Uint64 last, now;
  double dt;
  int skipped = 0, audio_init = 0;

  if (sdl3_Window == NULL)
    return 0;
  plm = plm_create_with_filename(file);
  if (plm == NULL)
    return 0;
  if (!plm_probe(plm, 5000 * 1024) || plm_get_num_video_streams(plm) == 0) {
    plm_destroy(plm);
    return 0;
  }
  SDL_zero(mv);
  mv.w = plm_get_width(plm);
  mv.h = plm_get_height(plm);
  mv.bgra = SDL_calloc((size_t)mv.w * mv.h, 4);
  if (mv.bgra == NULL) {
    plm_destroy(plm);
    return 0;
  }

  if (plm_get_num_audio_streams(plm) > 0 && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    audio_init = 1;
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = plm_get_samplerate(plm);
    mv.audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
  }
  plm_set_video_decode_callback(plm, sdl3_MovieVideo, &mv);
  if (mv.audio != NULL) {
    plm_set_audio_decode_callback(plm, sdl3_MovieAudio, &mv);
    plm_set_audio_lead_time(plm, SDL3_MOVIE_LEAD);
    SDL_ResumeAudioStreamDevice(mv.audio);
  } else
    plm_set_audio_enabled(plm, 0);

  /* a key pressed before the movie does not skip it */
  SDL_PumpEvents();
  SDL_FlushEvents(SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP);
  SDL_HideCursor();
  last = SDL_GetTicksNS();
  while (!plm_has_ended(plm) && !skipped) {
    while (SDL_PollEvent(&e)) {
      if (sdl3_MovieForGame(&e))
        sdl3_HandleEvent(&e);
      if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
          (e.key.key == SDLK_SPACE || e.key.key == SDLK_ESCAPE))
        skipped = 1;
    }
    if (main_QuitProgram)
      skipped = 1;
    now = SDL_GetTicksNS();
    dt = (double)(now - last) / 1e9;
    last = now;
    if (dt > 0.25) /* the window held (moved, sized): the movie paused rather than decoded in a burst */
      dt = 0.25;
    if (!skipped)
      plm_decode(plm, dt);
    SDL_Delay(2);
  }
  /* to its end: the audio still queued played out */
  while (!skipped && mv.audio != NULL && SDL_GetAudioStreamQueued(mv.audio) > 0) {
    while (SDL_PollEvent(&e))
      if (sdl3_MovieForGame(&e))
        sdl3_HandleEvent(&e);
    if (main_QuitProgram)
      break;
    SDL_Delay(5);
  }
  SDL_ShowCursor();
  if (mv.audio != NULL)
    SDL_DestroyAudioStream(mv.audio);
  if (audio_init)
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  SDL_free(mv.bgra);
  dd_FreeImage();
  plm_destroy(plm);
  /* the last frame cleared, as the movie window's end uncovered the game window */
  sdl3_ClearFrame();
  return 1;
}
