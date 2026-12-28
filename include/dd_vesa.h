/* dd_vesa.h -- DirectDraw display layer (D:\develop\Units\dd_vesa\Dd_vesa.c, 0x41bdd0..0x41ebc0).
   Names in quotes come from the leaked D3DCHECK texts ("dd_DD", "dd_FrontBuffer", "dd_BackBuffer",
   "dd_BitPlanes", "d3d_EnumDeviceCallback"); the rest are ours.
   Needs <windows.h>, <ddraw.h> and <d3d.h> first. The TL has no DirectDraw (src/tl/d8_vesa.c is its display layer):
   its units see the declarations without DirectDraw or DirectX 6 types only. */
#ifndef DD_VESA_H
#define DD_VESA_H
#include <windows.h> /* Win32 types */
#include <d3d.h>     /* Direct3D / DirectDraw types */

#include "dd_vesa_types.h" /* D3DCARDINFO, D3DCARD */

#ifndef REGUILD_TARGET_tl
extern LPDIRECTDRAW4 dd_DD;                /* 0x631204 */
extern LPDIRECTDRAWSURFACE4 dd_BackBuffer; /* 0x631208 */
#endif
extern int dd_Page;                        /* 0x63120c, toggled by every flip */
#ifndef REGUILD_TARGET_tl
extern LPDIRECTDRAWSURFACE4 dd_FrontBuffer; /* 0x631210 */
#endif
extern int dd_BitPlanes;     /* 0x63121c */
extern char dd_HasMMX;       /* 0x631220 */
extern char dd_Cleared;      /* 0x631222 */
extern char dd_ZCleared;     /* 0x631223 */
extern char dd_Has800x600;   /* 0x631225 */
extern char dd_Has1024x768;  /* 0x631226 */
extern char dd_Has1152x864;  /* 0x631227 */

extern ULONG ddvesa_RefCount;            /* 0x146356c, result of the last Release */
extern unsigned char dd_bGShift; /* 0x1463578 */
extern unsigned char dd_ShiftR; /* 0x1463579 */
#ifndef DATA_VIEWS_H
extern unsigned char dd_GLoss_abi2; /* 0x1463581 */
#endif
extern int ddv_Pitch;          /* 0x1463588, of dd_lpSurface in bytes */
extern void *dd_lpSurface;      /* 0x1463590, locked drawing surface */
extern int dd_HVal;         /* 0x1463594 */
extern int dd_WVar;          /* 0x1463598 */
extern unsigned int dd_BMaskVar; /* 0x146359c */
extern unsigned int
    dd_PixelFormat; /* 0x14635a4, colour format code 888 - RLoss*100 - GLoss*10 - BLoss (888 / 565 / 555) */
extern int ddvesa_Mode_val;                       /* 0x14635ac, 3: fullscreen with page flipping */
#ifndef REGUILD_TARGET_tl
extern D3DCARD d3d_DevsTbl[8];            /* 0x14635e0 */
#endif
extern unsigned int dd_dwRMask;             /* 0x1464fa4 */
extern int d3d_NumDevs_cnt;                /* 0x1464fa8 */
extern unsigned int ddvesa_MaskG;             /* 0x1464fb0 */
extern unsigned char dd_bShiftB;           /* 0x1464fbc */
extern unsigned char ddv_BLoss;            /* 0x1464fc4 */
extern unsigned char dd_RLoss_apu7;            /* 0x14650e4 */
extern int dd_StridePixelsVal;      /* 0x14661a0 */

char dd_Restore(void); /* 0x41bdd0 */
void dd_Exit(void);    /* 0x41be00 */
#ifndef REGUILD_TARGET_tl
HRESULT WINAPI d3d_EnumDeviceCallback(GUID *guid, LPSTR desc, LPSTR name,
                                      LPD3DDEVICEDESC hw, LPD3DDEVICEDESC hel,
                                      LPVOID ctx); /* 0x41c460 */
#endif
char *dd_GuidToString(GUID *guid, char *s);        /* 0x41c6f0 */
char dd_StringToGuid(char *s, GUID *guid);         /* 0x41c760 */
#ifndef REGUILD_TARGET_tl
void dd_DeviceDialog(int bpp, int unused, HWND parent, char flag,
                     LPDIRECT3D3 d3d3);                        /* 0x41cf60 */
#endif
char dd_Init(int mode, int bpp, HWND parent, int unk);         /* 0x41cfb0 */
void dd_SetClipRect(int left, int top, int right, int bottom); /* 0x41d190 */
char dd_CheckModes(int mode, int bpp, HWND parent, int c); /* 0x41d230 */
char dd_SetMode(int xres, int yres, int bpp, int mode, HWND wnd, int notused,
                char triple);                    /* 0x41d2e0 */
#ifndef REGUILD_TARGET_tl
void *dd_LockSurfaceFlags(LPDIRECTDRAWSURFACE4 surf,
                          DWORD flags); /* 0x41de30 */
#endif
char dd_Lock(void);                     /* 0x41dec0 */
char dd_LockNoWait(void);               /* 0x41df80 */
void dd_Unlock(void);                   /* 0x41e050 */
#ifndef REGUILD_TARGET_tl
char dd_FillSurface(LPDIRECTDRAWSURFACE4 surf, RECT *rect,
                    DWORD color); /* 0x41e0a0 */
#endif
void dd_Clear(RECT *rect, int r, int g,
              int b); /* 0x41e100, NULL = everything */
void dd_Flip(void);   /* 0x41e390 */
DWORD dd_RGB(unsigned char r, unsigned char g, unsigned char b); /* 0x41e670 */
void dd_SplitRGB(DWORD c, unsigned char *r, unsigned char *g,
                 unsigned char *b);                            /* 0x41e6d0 */
#ifndef REGUILD_TARGET_tl
void dd_ReleaseSurface(LPDIRECTDRAWSURFACE4 surf);             /* 0x41e720 */
void dd_UnlockSurface(LPDIRECTDRAWSURFACE4 surf);              /* 0x41e740 */
#endif
#ifdef REGUILD_TARGET_tl
void dd_Line(int x0, int y0, int x1, int y1, DWORD color);     /* src/tl/d8_vesa.c's (d8_vesa.h) */
#else
void dd_Line(int x0, int y0, int x1, int y1, int color);       /* 0x41e8f0 */
#endif
void dd_MakeColorTables(DWORD rmask, DWORD gmask, DWORD bmask,
                        DWORD *tab); /* 0x41ea20 */
#ifndef REGUILD_TARGET_tl
char dd_SetSurfaceName(LPDIRECTDRAWSURFACE4 surf, char *data,
                       char unk); /* 0x41eb00 */
#endif
#endif
