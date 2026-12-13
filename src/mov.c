/* mov.c -- movie playback in the game window (sdl3_PlayMovie, src/sdl3/sdl3_movie.c): mov_Open checks the file
   and records it, mov_Play plays it to its end. mov_Open's window, position and flags are the callers' and not
   used: the movie is centred in the game window with its shape kept. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "mov.h"
#include "sdl3_platform.h"

int mov_Init(void) {
  mov_NxtId = 666;
  return 1;
}

void mov_Exit(void) {
  while (mov_List)
    mov_Free(mov_List);
}

/* the movie's id, 0 when the file does not open */
int mov_Open(char *file, HWND hwnd, HINSTANCE hinst, int x, int y, int w, int h,
             unsigned int flags) {
  FILE *f;
  MOVIE *m;

  (void)hwnd;
  (void)hinst;
  (void)x;
  (void)y;
  (void)w;
  (void)h;
  f = fopen(file, "rb");
  if (f == NULL)
    return 0;
  fclose(f);
  if (strlen(file) >= sizeof(m->file))
    return 0;
  m = mov_Alloc();
  if (m == NULL)
    return 0;
  strcpy(m->file, file);
  m->flags = flags;
  m->id = mov_NxtId++;
  return m->id;
}

int mov_Play(int id) {
  MOVIE *m;

  m = mov_Find(id);
  if (m == NULL)
    return 0;
  sdl3_PlayMovie(m->file);
  mov_Close(id);
  return 1;
}

int mov_Close(int id) {
  MOVIE *m;

  m = mov_Find(id);
  if (m) {
    mov_Free(m);
    return 1;
  }
  return 0;
}

MOVIE *mov_Alloc(void) {
  MOVIE *m, *p;

  m = malloc(sizeof(MOVIE));
  if (m) {
    memset(m, 0, sizeof(MOVIE));
    if (mov_List) {
      for (p = mov_List; p->next; p = p->next)
        ;
      p->next = m;
      m->prev = p;
      return m;
    }
    mov_List = m;
  }
  return m;
}

void mov_Free(MOVIE *m) {
  if (!m)
    return;
  if (m->prev) {
    if (m->next) {
      m->next->prev = m->prev;
      m->prev->next = m->next;
    } else
      m->prev->next = NULL;
  } else if (m->next) {
    m->next->prev = NULL;
    mov_List = m->next;
  } else
    mov_List = NULL;
  free(m);
}

MOVIE *mov_Find(int id) {
  MOVIE *m = mov_List, *found = NULL;

  if (m != NULL) {
    do {
      if (m->id == id)
        break;
      m = m->next;
    } while (m != NULL);
    found = m;
  }
  return found;
}

MOVIE *mov_List = 0;
int mov_NxtId;
