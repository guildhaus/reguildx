/* mov.c -- original file name unknown ("MOVIEWNDCLASS").
   Movie playback. The original built a DirectShow filter graph per movie and rendered it into a window of its own
   (MOV_FULL: a topmost full screen popup) or a given one; space / escape or the graph's EC_COMPLETE closed it.
   The movies now play in the game window (sdl3_PlayMovie, src/sdl3/sdl3_movie.c: pl_mpeg, SDL3's audio, the same
   keys): mov_Open only checks the file and records it, mov_Play plays it to its end. The window, position and
   flags of mov_Open are kept for the callers and not used: the movie is centred in the game window with its shape
   kept, the original's MOV_FILL (what the game passes) stretched it over the screen.
   Extent in GildeGold.exe (inferred, not proven): 0x422c90..0x423770.
   Functions are kept in their original order. Names are ours.
   unit of rea 8cef7d5b (src/game/mov.c); boundaries in decl/text.dcl */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "mov.h"
#include "sdl3_platform.h"

/* 0x422d60, resets the id counter (the original also initialized COM and forgot the window class); returns 1 */

int mov_Init(void) {
  mov_NxtId = 666;
  return 1;
}
/* 0x422d90, frees every movie of the list (the original then uninitialized COM) */

void mov_Exit(void) {
  while (mov_List)
    mov_Free(mov_List);
}
/* 0x422dc0, opens a movie file: the movie's id, 0 when the file does not open (the original also failed when its
   DirectShow graph could not be built) */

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
/* 0x423390, plays the movie in the game window until its end, space / escape or the window closed, then closes it
   (the original's own window was destroyed at the end, closing the movie); 1, 0 when no movie has that id */

int mov_Play(int id) {
  MOVIE *m;

  m = mov_Find(id);
  if (m == NULL)
    return 0;
  sdl3_PlayMovie(m->file);
  mov_Close(id);
  return 1;
}
/* 0x423530, frees the movie; returns 0 when no movie has that id */

int mov_Close(int id) {
  MOVIE *m;

  m = mov_Find(id);
  if (m) {
    mov_Free(m);
    return 1;
  }
  return 0;
}
/* 0x423660, allocates a zeroed MOVIE and appends it to mov_List; NULL when malloc fails */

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
/* 0x4236b0, unlinks the movie from mov_List and frees it */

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
/* 0x423720, finds the movie with the given id; NULL when there is none */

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

MOVIE *mov_List = 0; /* 0x6323a4 */
int mov_NxtId;       /* 0x14613fc */
