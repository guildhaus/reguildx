/* dd_vesa.h -- DirectDraw display layer (D:\develop\Units\dd_vesa\Dd_vesa.c, 0x41bdd0..0x41ebc0): the functions of
   it the game's units call, which src/d8_vesa.c defines on Direct3D 8 (d8_vesa.h). */
#ifndef DD_VESA_H
#define DD_VESA_H
#include <windows.h> /* Win32 types */

void dd_Exit(void);    /* 0x41be00 */
void dd_Flip(void);   /* 0x41e390 */
DWORD dd_RGB(unsigned char r, unsigned char g, unsigned char b); /* 0x41e670 */
void dd_SplitRGB(DWORD c, unsigned char *r, unsigned char *g,
                 unsigned char *b);                            /* 0x41e6d0 */
void dd_Line(int x0, int y0, int x1, int y1, DWORD color);     /* src/d8_vesa.c's (d8_vesa.h) */
#endif
