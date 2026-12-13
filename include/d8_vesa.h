/* d8_vesa.h -- the display layer on Direct3D 8 (src/tl/d8_vesa.c). Needs the DirectX 8.1 SDK's <d3d8.h> and
   <d3dx8.h>. */
#ifndef D8_VESA_H
#define D8_VESA_H
#include <windows.h>
#include <d3d8.h>
#include <d3dx8.h>

typedef struct D8ADAPTER { /* one per adapter of d8_Adapters */
  D3DADAPTER_IDENTIFIER8 id; /* the dialog lists Description, Driver and DriverVersion */
  D3DCAPS8 caps;             /* the HAL's */
  UINT nModes;
  D3DDISPLAYMODE *modes; /* RefreshRate holds the depth format d8_EnumAdapters chose */
} D8ADAPTER;

typedef struct D8LINEVERTEX { /* D3DFVF_XYZRHW | D3DFVF_DIFFUSE */
  float x, y, z, rhw;
  DWORD color;
} D8LINEVERTEX;

#define dd_MAX_LINES 32 /* the vertex buffer holds 64 vertices */

extern LPDIRECT3D8 d8_D3D;
extern LPDIRECT3DDEVICE8 d8_Device;

extern ULONG d8_RefCount;                     /* the result of the last Release */
extern D3DDEVTYPE d8_DevType;
extern HWND d8_DevWindow;
extern D3DCAPS8 d8_D3DCaps;                   /* the device's (MaxActiveLights at least 8) */
extern D3DPRESENT_PARAMETERS d8_PresParams;
extern D3DDISPLAYMODE d8_DisplayMode;

void d8_FreeAdapters(void);
void d8_RemoveAdapter(UINT i);
UINT d8_EnumAdapters(UINT w, UINT h, unsigned char windowed);
int __cdecl d8_CompareModes(const void *a, const void *b);
UINT d8_FormatBits(D3DFORMAT fmt);
char d8_CreateDevice(HWND wnd, int (*pick)(UINT n, D3DDISPLAYMODE *modes), unsigned char windowed,
                     unsigned char triple);
char d8_DeviceDialog(int unused, HWND parent);
BOOL CALLBACK d8_DlgProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp);
char *d8_FormatName(D3DFORMAT fmt);
char *dd_GuidToString(GUID *guid, char *s);
char *d8_ModeToString(D3DDISPLAYMODE *mode, char *s);
char d8_LoadSettings(int *adapter, D3DDISPLAYMODE *mode);
char dd_StringToGuid(char *s, GUID *guid);
char d8_StringToMode(char *s, D3DDISPLAYMODE *mode);
void dd_Exit(void);
void dd_BeginLines(void);
void dd_Line(int x0, int y0, int x1, int y1, DWORD color);
void dd_EndLines(void);
void d8_InvalidateObjects(void);
char d8_Reset(void);
void d8_SetGamma(float *offset, float *gain, float *gamma);
void d8_ApplyGamma(void);
void d8_RestoreObjects(void);
HRESULT d8_TestCooperativeLevel(void);
DWORD dd_RGB(unsigned char r, unsigned char g, unsigned char b);
void dd_SplitRGB(DWORD c, unsigned char *r, unsigned char *g, unsigned char *b);
void dd_Flip(void);

#endif
