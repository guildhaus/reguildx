/* The rubber band (SVBAND), the book (SVBOOK), the speech bubble record (SVBUBBLE) and the member list row
   (SVMEMBERROW) for the units that declare it without the rest of sv.h:
   types only. sv.h includes it. */
#ifndef SV_TYPES_H
#define SV_TYPES_H

typedef struct
    SVBAND { /* 0x14 bytes at 0x760440: the rubber band selection (sv_StartBand / sv_UpdateBand); the
                corners at 0x760444 are off the 16-byte alignment of a 16-byte common: the
                object starts with the active flag */
  int active; /* +0x00, sv_BandActive: 1 while the band is dragged */
  int x0,
      y0; /* +0x04, the corner where the band started (the mouse at the start, clamped to d3engine_ViewportInfo) */
  int x1, y1; /* +0x0c, the corner at the mouse (not ordered against x0 / y0) */
} SVBAND;

typedef struct
    SVBOOK { /* 0x274 bytes, an open book ("f3_sv:OpenBook", sv_OpenBook) */
  struct D3OBJECT *obj; /* +0x000, the book model shown */
  struct D3OBJECT *
      hidden; /* +0x004, the model found by name, hidden while its copy obj stands at the
                 scene object (0 = obj is the model itself) */
  char pad008[0x220];
  int views[16]; /* +0x228, the page views (d2_LoadView), npages of them */
  int btnNext;   /* +0x268, the forward button object (-1 = none) */
  int btnPrev;   /* +0x26c, the backward button object (-1 = none) */
  signed char
      page; /* +0x270, the first page shown (the left of the open pair) */
  signed char npages; /* +0x271 */
  unsigned char
      zbuffer; /* +0x272, d3d_ZEnabled at the opening (restored by the close) */
  char pad273;
} SVBOOK;

typedef struct
    SVBUBBLE { /* 0x10c bytes, a speech bubble over a character (sv_BubblesArray) */
  int text;    /* +0x000, the txt_Ptrs id shown when name is empty */
  int time;    /* +0x004, d3_Time when it was shown (freed 300 ms later) */
  struct CHARACTER *ch; /* +0x008, the character it belongs to, 0 = free */
  char name[0x100];     /* +0x00c, its own text, "" = the txt_Ptrs line */
} SVBUBBLE;

typedef struct
    SVMEMBERROW { /* 0x28 bytes, a row of the member list (32 rows at 0x75f280) */
  int check;      /* +0x00, the selection button (the character's portrait) */
  int frame;      /* +0x04, the frame picture 0x5dc */
  int icon
      [2];    /* +0x08, the two state pictures (sv_CharStateIcons), -1 = none */
  int chr;    /* +0x10, the character index, 0xffff = a free row */
  int text;   /* +0x14, the name / health text */
  int window; /* +0x18, the child window with the two bars, -1 = none */
  int cleared1c; /* +0x1c, cleared when the row is made (its use is open) */
  int selected;  /* +0x20, the character's selection at the last update */
  int pad24;
} SVMEMBERROW;

/* a screen's identity on the frame stack: the function whose loop runs the screen. Nothing calls it through this:
   sv_RunFrame and sv_PopTo only compare and keep it, so the functions of every signature share one key type */
typedef const void *SVSCREEN;

typedef struct
    SVFRAME { /* 8 bytes, an entry of the frame stack sv_Frames (sv.c sv_RunFrame: "MASTER()") */
  SVSCREEN cb; /* 0x00, the screen registered at this depth */
  char pad04[4];
} SVFRAME;

#endif
