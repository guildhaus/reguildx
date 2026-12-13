/* mov.h -- movie playback in the game window (sdl3_PlayMovie). */
#ifndef MOV_H
#define MOV_H
#include <windows.h>

/* mov_Open's flags, as the callers pass them; kept in MOVIE, not used */
#define MOV_CENTER 0x01
#define MOV_FILL 0x02
#define MOV_ASPECT 0x04
#define MOV_NOTIFY 0x08
#define MOV_FULL 0x80
#define MOV_OWNWND 0x100

typedef struct MOVIE {
  struct MOVIE *prev;
  struct MOVIE *next;
  int id;
  unsigned int flags;
  char file[MAX_PATH];
} MOVIE;

extern MOVIE *mov_List;
extern int mov_NxtId;

int mov_Init(void);
void mov_Exit(void);
int mov_Open(char *file, HWND hwnd, HINSTANCE hinst, int x, int y, int w, int h,
             unsigned int flags); /* returns the id */
int mov_Play(int id);
int mov_Close(int id);
MOVIE *mov_Alloc(void);
void mov_Free(MOVIE *m);
MOVIE *mov_Find(int id);

#endif
