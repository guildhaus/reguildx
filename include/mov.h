/* mov.c -- movie playback (the original's through DirectShow, "MOVIEWNDCLASS"), original file name unknown.
   Extent in GildeGold.exe (inferred): 0x422c90..0x423770. Names are ours. The movies play in the game window
   (sdl3_PlayMovie); the original's window procedure (0x422c90), event query (0x4234a0), COM release (0x423560) and
   window lookup (0x423740) have nothing left to do and are gone. */
#ifndef UNK_422C90_H
#define UNK_422C90_H
#include <windows.h> /* Win32 types */

#define MOV_CENTER 0x01  /* mov_Open flags: center in the window */
#define MOV_FILL 0x02    /* use the whole client area */
#define MOV_ASPECT 0x04  /* keep the video's aspect ratio */
#define MOV_NOTIFY 0x08  /* send WM_GRAPHNOTIFY to the window */
#define MOV_FULL 0x80    /* own window: full screen popup */
#define MOV_OWNWND 0x100 /* own window: mov_Play runs a message loop */

typedef struct MOVIE { /* the original's was 0x148 bytes (the DirectShow interfaces), doubly linked at mov_List */
  struct MOVIE *prev;
  struct MOVIE *next;
  int id;
  unsigned int flags;
  char file[0x104];
} MOVIE;

extern MOVIE *mov_List; /* 0x6323a4 */
extern int mov_NxtId;   /* 0x14613fc */

int mov_Init(void); /* 0x422d60 */
void mov_Exit(void); /* 0x422d90 */
int mov_Open(char *file, HWND hwnd, HINSTANCE hinst, int x, int y, int w, int h,
             unsigned int flags); /* 0x422dc0, returns the id */
int mov_Play(int id);             /* 0x423390 */
int mov_Close(int id);            /* 0x423530 */
MOVIE *mov_Alloc(void);           /* 0x423660 */
void mov_Free(MOVIE *m);          /* 0x4236b0 */
MOVIE *mov_Find(int id);          /* 0x423720 */

#endif
